// coop/dev/seat_sync_drill.cpp -- see coop/dev/seat_sync_drill.h.

#include "coop/dev/seat_sync_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/dev/drill_props.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/net_clock.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/props/prop_drive_host.h"
#include "coop/props/prop_syncer.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/class_resolve.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/devices/atv_passenger_seat.h"
#include "ue_wrap/engine/engine.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace coop::dev::seat_sync_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace EL = coop::element;
namespace CR = ue_wrap::class_resolve;
namespace DP = coop::dev::drill_props;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace SB = ue_wrap::atv_passenger_seat;

constexpr const char* kVerdict = "seat_sync";
constexpr const char* kHead    = "[SEAT-SYNC-DRILL] ";
constexpr uint64_t kBoundMs    = 180000;   // any wait; past it the run says INVALID
constexpr uint64_t kSitRetryMs = 1000;     // between the game's own sit tries while the seat settles
constexpr uint32_t kSitTries   = 8;        // the game's own sit may refuse a seat still moving on its drop
constexpr uint64_t kClaimWaitMs = 5000;    // CLIENT: how long the granted entry may take to reach Syncing

bool On() {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::seat_sync_drill) == "run";
    return on;
}

enum class Step : uint8_t { Arm, HostWaitSeat, HostWaitReport, ClientWaitSeat, ClientSit, ClientWaitGrant, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
uint64_t g_markMs = 0;
ue_wrap::CachedObjRef g_seat;
ue_wrap::CachedObjRef g_box;
uint32_t g_eid = 0;
uint32_t g_sitTries = 0;
bool g_seated = false;
bool g_reported = false;

void Next(Step s) { g_step = s; g_stepMs = coop::net::NowMs(); g_markMs = 0; }
bool Expired() { return g_stepMs && coop::net::NowMs() - g_stepMs > kBoundMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

bool IsSeatClass(void* seat) {
    for (void* c = R::ClassOf(seat); c; c = R::SuperStructOf(c))
        if (R::NameEquals(R::NameOf(c), L"prop_seat_C")) return true;
    return false;
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    DC::Say(W("host end"));
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void ClientClean() {
    void* const me = coop::players::Registry::Get().Local();
    if (me && g_seated) {
        void* on = nullptr;
        if (E::ReadMainPlayerSittingOn(me, on) && on == g_seat.Get()) SB::Unsit(me);
        g_seated = false;
    }
    void* const box = g_box.Get();
    if (box && R::IsLive(box)) E::DestroyActor(box);
    g_box.Reset();
}

void ClientFail(const char* why) {
    UE_LOGW("%sclient: %s", kHead, why);
    DC::Say(W("c1 fail"));
    ClientClean();
    Next(Step::Done);
}

void HostTick(coop::net::Session* s) {
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 wait"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never announced its world");
            return;
        }
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        void* const puppet = rp && rp->valid() && rp->HasPose() ? rp->GetActor() : nullptr;
        if (!puppet) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1's puppet never stood");
            return;
        }
        if (!g_seat.Get()) {
            const CR::Resolved r = CR::ResolveClass(L"prop_seat_C", CR::AnyFamily(), CR::Load::Immediate);
            if (r.state != CR::ClassState::Found || !r.cls) {
                if (Expired()) HostEnds(RV::Outcome::Invalid, "prop_seat_C did not resolve");
                return;
            }
            void* const me = coop::players::Registry::Get().Local();
            ue_wrap::FVector at{};
            if (!me || !E::TryGetActorLocation(puppet, at)) {
                if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1's puppet did not read a place");
                return;
            }
            static const float kAway[][2] = {{80.f, 0.f}, {0.f, 80.f}, {-80.f, 0.f}, {0.f, -80.f}, {0.f, 0.f}};
            void* seat = nullptr;
            for (const auto& o : kAway) {
                float floorZ = 0.f;
                const DP::Drop d = DP::DropOnFloor(me, r.cls, nullptr, at.X + o[0], at.Y + o[1], at.Z, 400.f, 20.f, 40.f,
                                                   &seat, &floorZ);
                if (d == DP::Drop::Spawned) break;
                seat = nullptr;
                if (d == DP::Drop::SpawnFailed) break;
            }
            if (!seat) {
                if (Expired()) HostEnds(RV::Outcome::Invalid, "the seat did not spawn beside slot 1's puppet");
                return;
            }
            g_seat.Set(seat);
        }
        const EL::ElementId eid = EL::Registry::Get().EidForActor(g_seat.Get());
        if (eid == EL::kInvalidId) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "the seat never got an element id");
            return;
        }
        g_eid = static_cast<uint32_t>(eid);
        UE_LOGI("%shost: prop_seat_C eid %u spawned beside slot 1's puppet", kHead, g_eid);
        DC::Say(W("host seat eid=") + std::to_string(g_eid));
        Next(Step::HostWaitSeat);
        return;
    }
    case Step::HostWaitSeat: {
        if (DC::SeenHas(W("c1 fail"))) return HostEnds(RV::Outcome::Invalid, "slot 1 could not stage its seat");
        if (!DC::SeenHas(W("c1 seated"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never sat on the seat");
            return;
        }
        UE_LOGI("%shost: slot 1 sat on seat eid %u; go", kHead, g_eid);
        DC::Say(W("host go read"));
        Next(Step::HostWaitReport);
        return;
    }
    case Step::HostWaitReport: {
        if (DC::SeenHas(W("c1 fail"))) return HostEnds(RV::Outcome::Invalid, "slot 1 could not stage its seat");
        std::string rest;
        if (!DC::SeenRestOf(W("c1 claim state="), &rest)) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never reported its claim state");
            return;
        }
        const long read = std::strtol(rest.c_str(), nullptr, 10);
        void* const seat = g_seat.Get();
        const uint8_t syncer = coop::prop_drive_host::ClientSyncerOf(g_eid);
        const bool driven = seat && coop::prop_drive_host::IsDriven(seat);
        UE_LOGI("%shost: slot 1 claim state=%ld, host syncer=%u, driven=%d", kHead, read, static_cast<unsigned>(syncer),
                driven ? 1 : 0);
        if (read == 2 && syncer == 1)
            return HostEnds(RV::Outcome::Pass, "slot 1 sat on the seat and its claim was granted (syncer 1)");
        return HostEnds(RV::Outcome::Fail, "slot 1's claim was not granted: state=" + std::to_string(read) +
                                               ", host syncer=" + std::to_string(static_cast<unsigned>(syncer)));
    }
    default:
        return;
    }
}

void ClientTick() {
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        DC::Say(W("c1 wait"));
        Next(Step::ClientWaitSeat);
        return;
    case Step::ClientWaitSeat: {
        if (DC::SeenHas(W("host end"))) return Next(Step::Done);
        std::string rest;
        if (!DC::SeenRestOf(W("host seat eid="), &rest)) {
            if (Expired()) ClientFail("the host's seat eid never came");
            return;
        }
        const unsigned long eid = std::strtoul(rest.c_str(), nullptr, 10);
        void* const seat = eid ? EL::LiveActorOfType(static_cast<EL::ElementId>(eid), EL::ElementType::Prop) : nullptr;
        if (!seat) {
            if (Expired()) ClientFail("the seat mirror never bound here");
            return;
        }
        if (!IsSeatClass(seat)) {
            ClientFail("the bound actor is no prop_seat_C");
            return;
        }
        g_seat.Set(seat);
        g_eid = static_cast<uint32_t>(eid);
        UE_LOGI("%sclient: seat mirror eid %u bound", kHead, g_eid);
        Next(Step::ClientSit);
        return;
    }
    case Step::ClientSit: {
        if (DC::SeenHas(W("host end"))) {
            ClientClean();
            return Next(Step::Done);
        }
        void* const me = coop::players::Registry::Get().Local();
        void* const seat = g_seat.Get();
        if (!me || !seat) {
            ClientFail("the local player or the seat went");
            return;
        }
        if (!g_box.Get()) {
            ue_wrap::FVector at{};
            if (!E::TryGetActorLocation(seat, at)) {
                if (Expired()) ClientFail("the seat's place did not read");
                return;
            }
            void* const box = SB::SpawnSitBox(seat, {at.X, at.Y, at.Z + 40.f}, {});
            if (!box) {
                if (Expired()) ClientFail("the sit box did not spawn on the seat");
                return;
            }
            g_box.Set(box);
        }
        const uint64_t now = coop::net::NowMs();
        if (now - g_markMs < kSitRetryMs) {
            if (Expired()) ClientFail("the sit tries ran past the bound");
            return;
        }
        g_markMs = now;
        ++g_sitTries;
        const bool called = SB::Sit(me, seat, g_box.Get());
        void* on = nullptr;
        const bool seated = called && E::ReadMainPlayerSittingOn(me, on) && on == seat;
        UE_LOGI("%sclient: sit try %u/%u called=%d seated=%d", kHead, g_sitTries, kSitTries, called ? 1 : 0,
                seated ? 1 : 0);
        if (seated) {
            g_seated = true;
            DC::Say(W("c1 seated"));
            Next(Step::ClientWaitGrant);
            return;
        }
        if (g_sitTries >= kSitTries || Expired()) ClientFail("the game's own sit did not take on the seat");
        return;
    }
    case Step::ClientWaitGrant: {
        if (DC::SeenHas(W("host end"))) {
            ClientClean();
            return Next(Step::Done);
        }
        const coop::prop_syncer::dev::EntryView view = coop::prop_syncer::dev::EntryOf(g_eid);
        const int state = static_cast<int>(view.state);
        if (!g_reported) {
            const uint64_t now = coop::net::NowMs();
            if (state == static_cast<int>(coop::prop_syncer::dev::EntryState::Syncing) || now - g_stepMs >= kClaimWaitMs) {
                g_reported = true;
                UE_LOGI("%sclient: seat eid %u claim entry state=%d, gen=%u", kHead, g_eid, state,
                        static_cast<unsigned>(view.gen));
                DC::Say(W("c1 claim state=") + std::to_string(state));
            }
        }
        if (Expired()) {
            ClientClean();
            Next(Step::Done);
        }
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = coop::net::NowMs();
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick();
}

void OnDisconnect() {
    g_seat.Reset();
    g_box.Reset();
    g_eid = 0;
    g_sitTries = 0;
    g_seated = false;
    g_reported = false;
    if (g_step == Step::Done) return;
    g_step = Step::Arm;
    g_stepMs = 0;
    g_markMs = 0;
}

}  // namespace coop::dev::seat_sync_drill
