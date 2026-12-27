// coop/dev/agrav_drill.cpp -- see coop/dev/agrav_drill.h.

#include "coop/dev/agrav_drill.h"

#include "coffee_drill_detail.h"  // SpawnProp: a prop_C named by a row

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_marker.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/agrav_sync.h"

#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_attach.h"
#include "ue_wrap/engine/engine_pawn.h"
#include "ue_wrap/engine/engine_physics.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>

namespace coop::dev::agrav_drill {
namespace {

namespace N  = coop::net;
namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace EL = coop::element;
namespace DM = coop::dev::drill_marker;
namespace AS = coop::agrav_sync;
namespace CD = coop::dev::coffee_drill::detail;
namespace RV = coop::rig_verdict;

constexpr const char* kTag = "agrav";
constexpr const char* kHead = "[AGRAV-DRILL] ";
constexpr uint32_t kSlot = 1;
constexpr uint32_t kClientReady = 1, kHaveCopy = 2, kLifted = 3, kDropped = 4, kShown = 5, kShowEnded = 6;
constexpr uint64_t kStartBoundMs = 180000;   // a peer or its world never came
constexpr uint64_t kStageBoundMs = 60000;    // the staged prop never took an element id or reached the client
constexpr uint64_t kAckBoundMs = 30000;      // the client's answer never came (the client's own wait fails first)
constexpr uint64_t kClientWaitMs = 10000;    // the client saw no effect of the host's step
constexpr float kAheadCm = 150.f;
constexpr float kLiftCmPerSec = 50.f;

bool g_started = false;
uint64_t g_startMs = 0;
uint64_t g_stepMs = 0;
uint32_t g_tokenBase = 0, g_tokenRead = 0;

void Fact(const char* fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    UE_LOGI("%s%s", kHead, buf);
}

void End(RV::Outcome o, const char* fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    RV::Say(kTag, o, "%s", buf);
    Fact("verdict said: %s", buf);
}

uint64_t Now() { return ::GetTickCount64(); }

bool NextToken(uint32_t& out) {
    if (g_tokenBase + g_tokenRead >= DM::Count(DM::Tag::kAgrav)) return false;
    out = DM::TokenAt(DM::Tag::kAgrav, g_tokenBase + g_tokenRead++);
    return true;
}

bool SeenToken(uint32_t want) {
    uint32_t t = 0;
    while (NextToken(t))
        if (t == want) return true;
    return false;
}

uint32_t EidOf(void* actor) {
    if (!actor || !R::IsLive(actor)) return 0;
    const EL::ElementId e = EL::Registry::Get().EidForActor(actor);
    return e == EL::kInvalidId ? 0u : static_cast<uint32_t>(e);
}

void* CopyOf(uint32_t eid) { return eid ? EL::LivePropActor(static_cast<EL::ElementId>(eid)) : nullptr; }
void* RootOf(void* actor) { return actor ? E::RootComponentOf(actor) : nullptr; }

// ---- the host ----
enum class H : uint8_t { WaitReady, WaitEid, WaitCopy, Lift, WaitLift, Drop, WaitDrop, Show, WaitShow, ShowEnd, WaitShowEnd, Done };
H g_h = H::WaitReady;
void* g_cup = nullptr;
uint32_t g_eid = 0;
ue_wrap::FVector g_showAt{};

void HGo(H h) {
    g_h = h;
    g_stepMs = Now();
}

void HostTick(N::Session& s) {
    switch (g_h) {
    case H::WaitReady: {
        if (!coop::host_world_settle::Settled() || !s.IsSlotWorldReady(static_cast<int>(kSlot))) {
            if (Now() - g_startMs > kStartBoundMs) {
                End(RV::Outcome::Invalid, "the host's world or slot 1 never became ready");
                HGo(H::Done);
            }
            return;
        }
        if (!SeenToken(kClientReady)) {
            if (Now() - g_startMs > kStartBoundMs) {
                End(RV::Outcome::Invalid, "the client never said it was ready");
                HGo(H::Done);
            }
            return;
        }
        void* const me = coop::players::Registry::Get().Local();
        ue_wrap::FVector at{}, fwd{};
        if (!me || !E::TryGetActorLocation(me, at)) {
            End(RV::Outcome::Invalid, "the host's player or place does not read");
            HGo(H::Done);
            return;
        }
        fwd = E::GetActorForwardVector(me);
        g_cup = CD::SpawnProp(L"prop_C", {at.X + fwd.X * kAheadCm, at.Y + fwd.Y * kAheadCm, at.Z + 20.f}, L"cup");
        g_showAt = at;
        if (!g_cup || !R::IsLive(g_cup)) {
            End(RV::Outcome::Invalid, "the staged cup did not spawn");
            HGo(H::Done);
            return;
        }
        Fact("the host staged a cup before its player");
        HGo(H::WaitEid);
        return;
    }
    case H::WaitEid: {
        const uint32_t eid = EidOf(g_cup);
        if (!eid) {
            if (Now() - g_stepMs > kStageBoundMs) {
                End(RV::Outcome::Invalid, "the staged cup never took an element id");
                HGo(H::Done);
            }
            return;
        }
        g_eid = eid;
        if (!DM::SendToSlot(s, static_cast<int>(kSlot), DM::Tag::kAgrav, g_eid)) {
            End(RV::Outcome::Invalid, "the staged cup's element id could not be sent");
            HGo(H::Done);
            return;
        }
        Fact("the staged cup is eid %u", g_eid);
        HGo(H::WaitCopy);
        return;
    }
    case H::WaitCopy:
        if (!SeenToken(kHaveCopy)) {
            if (Now() - g_stepMs > kStageBoundMs) {
                End(RV::Outcome::Invalid, "the client never held a copy of the staged cup");
                HGo(H::Done);
            }
            return;
        }
        Fact("the client holds a copy of eid %u", g_eid);
        HGo(H::Lift);
        return;
    case H::Lift:
        AS::dev::TellLift(g_eid, kLiftCmPerSec);
        Fact("told the lane a %.0f cm/s lift of eid %u", kLiftCmPerSec, g_eid);
        HGo(H::WaitLift);
        return;
    case H::WaitLift:
        if (!SeenToken(kLifted)) {
            if (Now() - g_stepMs > kAckBoundMs) {
                End(RV::Outcome::Invalid, "the client never judged its copy at the lift");
                HGo(H::Done);
            }
            return;
        }
        HGo(H::Drop);
        return;
    case H::Drop:
        AS::dev::TellDrop(g_eid);
        Fact("told the lane the drop of eid %u", g_eid);
        HGo(H::WaitDrop);
        return;
    case H::WaitDrop:
        if (!SeenToken(kDropped)) {
            if (Now() - g_stepMs > kAckBoundMs) {
                End(RV::Outcome::Invalid, "the client never judged its copy at the drop");
                HGo(H::Done);
            }
            return;
        }
        HGo(H::Show);
        return;
    case H::Show:
        AS::dev::TellShow(true, g_showAt.X, g_showAt.Y, g_showAt.Z);
        Fact("told the lane the float's show begins at (%.0f,%.0f,%.0f)", g_showAt.X, g_showAt.Y, g_showAt.Z);
        HGo(H::WaitShow);
        return;
    case H::WaitShow:
        if (!SeenToken(kShown)) {
            if (Now() - g_stepMs > kAckBoundMs) {
                End(RV::Outcome::Invalid, "the client never judged the float's show");
                HGo(H::Done);
            }
            return;
        }
        HGo(H::ShowEnd);
        return;
    case H::ShowEnd:
        AS::dev::TellShow(false, g_showAt.X, g_showAt.Y, g_showAt.Z);
        Fact("told the lane the float's show ends");
        HGo(H::WaitShowEnd);
        return;
    case H::WaitShowEnd:
        if (!SeenToken(kShowEnded)) {
            if (Now() - g_stepMs > kAckBoundMs) {
                End(RV::Outcome::Invalid, "the client never judged the float's show's end");
                HGo(H::Done);
            }
            return;
        }
        Fact("the host told %u lifted and %u dropped row(s)", AS::dev::RowsLifted(), AS::dev::RowsDropped());
        End(RV::Outcome::Pass, "the client's copy lost gravity at the host's lift and took it back at the drop, and its own "
                               "trigger copy showed the float and ended it");
        HGo(H::Done);
        return;
    case H::Done:
        return;
    }
}

// ---- the client ----
enum class C : uint8_t { WaitReady, WaitEid, WaitCopy, WaitLift, WaitDrop, WaitShow, WaitShowEnd, Done };
C g_c = C::WaitReady;
uint32_t g_cEid = 0;
uint64_t g_applied0 = 0, g_cues0 = 0;

void CGo(C c) {
    g_c = c;
    g_stepMs = Now();
}

void ClientFail(const char* fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    End(RV::Outcome::Fail, "on this client: %s", buf);
    CGo(C::Done);
}

void ClientTick(N::Session& s) {
    switch (g_c) {
    case C::WaitReady: {
        if (!s.connected() || !coop::net_pump::HasAnnouncedWorldReady()) {
            if (Now() - g_startMs > kStartBoundMs) {
                End(RV::Outcome::Invalid, "this client's world never announced itself");
                CGo(C::Done);
            }
            return;
        }
        DM::Send(s, DM::Tag::kAgrav, kClientReady);
        Fact("client ready");
        CGo(C::WaitEid);
        return;
    }
    case C::WaitEid: {
        uint32_t t = 0;
        while (NextToken(t)) {
            if (t != 0) {
                g_cEid = t;
                Fact("the host staged eid %u", g_cEid);
                CGo(C::WaitCopy);
                return;
            }
        }
        if (Now() - g_stepMs > kStageBoundMs) {
            End(RV::Outcome::Invalid, "the host never named its staged prop");
            CGo(C::Done);
        }
        return;
    }
    case C::WaitCopy: {
        void* const copy = CopyOf(g_cEid);
        void* const root = RootOf(copy);
        if (!root || !E::IsPrimitiveComponent(root)) {
            if (Now() - g_stepMs > kStageBoundMs) {
                End(RV::Outcome::Invalid, "this client never held a copy of eid %u", g_cEid);
                CGo(C::Done);
            }
            return;
        }
        DM::Send(s, DM::Tag::kAgrav, kHaveCopy);
        CGo(C::WaitLift);
        return;
    }
    case C::WaitLift: {
        void* const copy = CopyOf(g_cEid);
        void* const root = RootOf(copy);
        const bool lifted = root && E::IsPrimitiveComponent(root) && !E::IsComponentGravityEnabled(root) &&
                            AS::dev::Applied() > g_applied0 && AS::dev::HeldCopies() > 0;
        if (lifted) {
            Fact("this copy's gravity is off and the lane holds it (applied %u)", AS::dev::Applied());
            DM::Send(s, DM::Tag::kAgrav, kLifted);
            CGo(C::WaitDrop);
            return;
        }
        if (Now() - g_stepMs > kClientWaitMs) {
            ClientFail("the host's lift never reached this copy (applied %u, held %u, gravity %d)", AS::dev::Applied(),
                       AS::dev::HeldCopies(), root ? E::IsComponentGravityEnabled(root) : -1);
        }
        return;
    }
    case C::WaitDrop: {
        void* const copy = CopyOf(g_cEid);
        void* const root = RootOf(copy);
        const bool dropped = root && E::IsPrimitiveComponent(root) && E::IsComponentGravityEnabled(root) &&
                             AS::dev::HeldCopies() == 0 && AS::dev::Applied() >= g_applied0 + 2;
        if (dropped) {
            Fact("this copy's gravity is back and no lift is held");
            DM::Send(s, DM::Tag::kAgrav, kDropped);
            CGo(C::WaitShow);
            return;
        }
        if (Now() - g_stepMs > kClientWaitMs) {
            ClientFail("the host's drop never reached this copy (applied %u, held %u, gravity %d)", AS::dev::Applied(),
                       AS::dev::HeldCopies(), root ? E::IsComponentGravityEnabled(root) : -1);
        }
        return;
    }
    case C::WaitShow: {
        if (AS::dev::CuesShown() > g_cues0 && AS::dev::ShowHere()) {
            Fact("this client shows the float on its own trigger copy (cues %u)", AS::dev::CuesShown());
            DM::Send(s, DM::Tag::kAgrav, kShown);
            CGo(C::WaitShowEnd);
            return;
        }
        if (Now() - g_stepMs > kClientWaitMs) {
            ClientFail("the host's float show never reached this client (cues %u, trigger %d)", AS::dev::CuesShown(),
                       AS::dev::ShowHere() ? 1 : 0);
        }
        return;
    }
    case C::WaitShowEnd: {
        if (AS::dev::CuesShown() >= g_cues0 + 2) {
            Fact("this client ended the float's show (cues %u)", AS::dev::CuesShown());
            DM::Send(s, DM::Tag::kAgrav, kShowEnded);
            CGo(C::Done);
            return;
        }
        if (Now() - g_stepMs > kClientWaitMs) {
            ClientFail("the host's float show never ended on this client (cues %u)", AS::dev::CuesShown());
        }
        return;
    }
    case C::Done:
        return;
    }
}

}  // namespace

void Tick(N::Session* session) {
    static const bool s_on = coop::config::ResolveFlag(coop::config_registry::rows::agrav_drill);
    if (!s_on || !session || !session->running() || !session->connected()) return;
    if (!g_started) {
        g_started = true;
        g_startMs = g_stepMs = Now();
        DM::Enable();
        g_tokenBase = DM::Count(DM::Tag::kAgrav);
        g_tokenRead = 0;
        g_h = H::WaitReady;
        g_c = C::WaitReady;
        g_eid = 0;
        g_cEid = 0;
        g_cup = nullptr;
        g_applied0 = AS::dev::Applied();
        g_cues0 = AS::dev::CuesShown();
    }
    if (session->role() == N::Role::Host) {
        if (g_h != H::Done) HostTick(*session);
        return;
    }
    if (coop::players::Registry::Get().LocalPeerId() != kSlot) return;
    if (g_c != C::Done) ClientTick(*session);
}

void OnDisconnect() {
    if (g_cup && R::IsLive(g_cup)) E::DestroyActor(g_cup);
    g_cup = nullptr;
    g_started = false;
    g_startMs = g_stepMs = 0;
    g_tokenBase = g_tokenRead = 0;
    g_eid = 0;
    g_cEid = 0;
    g_h = H::WaitReady;
    g_c = C::WaitReady;
}

}  // namespace coop::dev::agrav_drill
