// coop/dev/doll_sync_drill.cpp -- see coop/dev/doll_sync_drill.h.

#include "coop/dev/doll_sync_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/props/doll_sync.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "harness/autotest/peer_signal.h"

#include "ue_wrap/core/log.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::doll_sync_drill {
namespace {

namespace PS = harness::autotest::peer_signal;
namespace RD = coop::doll_sync;
namespace RV = coop::rig_verdict;
namespace E  = ue_wrap::engine;

constexpr const char* kTag  = "doll-sync";
constexpr const char* kHead = "[DOLL-SYNC-DRILL] ";
constexpr uint64_t kBoundMs  = 120000;  // a setup wait (world ready, the doll, its id): INVALID past it
constexpr uint64_t kClientMs = 12000;   // CLIENT: its copy must take the host's place within this
constexpr uint64_t kHostMs   = 20000;   // HOST: past the client's wait, so its FAIL is read before this
constexpr float kMoveCm      = 300.f;   // HOST: how far it moves its doll for slot 1 to take
constexpr float kTargetTolCm = 150.f;   // CLIENT: its copy within this of the host's place
constexpr float kDragTolCm   = 100.f;   // HOST: its doll within this of slot 1's drag point
constexpr float kMoveMinCm   = 100.f;   // HOST: the drag must move its doll at least this far
constexpr float kDragOffsetX = 120.f;   // CLIENT: its drag point beside its own body
constexpr float kDragOffsetZ = 40.f;
constexpr float kFarFromP1Cm = 200.f;   // CLIENT: its drag point at least this far off the host's place
constexpr float kNudgeX      = 250.f;

bool On() {
    static const bool on = coop::config::ResolveEnum(coop::config_registry::rows::doll_sync_drill) == "run";
    return on;
}

enum class Step : uint8_t {
    Start, HostFind, HostWaitA, HostDrag, HostWaitB,
    ClientFind, ClientWaitA, ClientWaitDrag, ClientDrag, Done
};
Step g_step = Step::Start;
uint64_t g_at = 0;
bool g_began = false;
std::wstring g_key;
ue_wrap::FVector g_p1{}, g_h0{};

void Go(Step s) { g_step = s; g_at = ::GetTickCount64(); }
bool Expired(uint64_t bound) { return ::GetTickCount64() - g_at > bound; }

std::string Narrow(const std::wstring& w) {
    std::string s;
    s.reserve(w.size());
    for (wchar_t c : w) s.push_back(static_cast<char>(c & 0xFF));
    return s;
}
std::wstring Widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
std::string Tri(float x, float y, float z) {
    char b[128];
    std::snprintf(b, sizeof(b), "%.2f %.2f %.2f", x, y, z);
    return b;
}
bool Parse3(const std::string& s, float& x, float& y, float& z) {
    return std::sscanf(s.c_str(), "%f %f %f", &x, &y, &z) == 3;
}
bool PeekIs(const char* name, const char* want) {
    std::string v;
    return PS::Peek(name, v) && v == want;
}

void HostSay(RV::Outcome o, const std::string& why) {
    UE_LOGI("%s%s", kHead, why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
    Go(Step::Done);
}

void HostTick(coop::net::Session& s) {
    switch (g_step) {
    case Step::Start: {
        if (!g_began) {
            g_began = true;
            if (!PS::Begin(kTag)) { Go(Step::Done); return; }
            g_at = ::GetTickCount64();
        }
        if (!coop::host_world_settle::Settled() || !s.IsSlotWorldReady(1) || !PeekIs("dl_ready", "1")) {
            if (Expired(kBoundMs)) HostSay(RV::Outcome::Invalid, "the host's world or slot 1 never came ready");
            return;
        }
        Go(Step::HostFind);
        return;
    }
    case Step::HostFind: {
        std::wstring key;
        void* const d = RD::DevEnsureDollHost(key);
        if (!d || key.empty()) {
            HostSay(RV::Outcome::Invalid, "the host has no ragdoll_bunnydoll_C and could not make one");
            return;
        }
        ue_wrap::FVector at{};
        ue_wrap::FRotator rot{};
        if (!RD::DevReadPlace(d, at, rot)) {
            HostSay(RV::Outcome::Invalid, "the host's bunny doll has no place to read");
            return;
        }
        g_key = key;
        g_p1 = ue_wrap::FVector{at.X + kMoveCm, at.Y, at.Z};
        PS::Mark("dl_key", Narrow(key));
        PS::Mark("dl_p1", Tri(g_p1.X, g_p1.Y, g_p1.Z));
        if (!RD::DevSetPlaceHost(d, g_p1, rot)) {
            HostSay(RV::Outcome::Invalid, "the host could not move its doll");
            return;
        }
        Go(Step::HostWaitA);
        return;
    }
    case Step::HostWaitA: {
        if (PeekIs("dl_a_fail", "1")) {
            HostSay(RV::Outcome::Fail, "slot 1 never took the host's doll place");
            return;
        }
        if (!PeekIs("dl_a_ok", "1")) {
            if (Expired(kHostMs)) HostSay(RV::Outcome::Invalid, "slot 1's pose word never came");
            return;
        }
        Go(Step::HostDrag);
        return;
    }
    case Step::HostDrag: {
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        ue_wrap::FVector body{};
        if (!rp || !rp->valid() || !rp->GetActor() || !E::TryGetActorLocation(rp->GetActor(), body)) {
            HostSay(RV::Outcome::Invalid, "slot 1's puppet is not placed on the host");
            return;
        }
        void* const d = RD::DevFindByKey(g_key);
        ue_wrap::FRotator rot{};
        if (!d || !RD::DevReadPlace(d, g_h0, rot)) {
            HostSay(RV::Outcome::Invalid, "the host's doll went before the drag");
            return;
        }
        PS::Mark("dl_drag", "1");
        Go(Step::HostWaitB);
        return;
    }
    case Step::HostWaitB: {
        if (PeekIs("dl_b_fail", "1")) {
            HostSay(RV::Outcome::Fail, "slot 1 could not drag its doll");
            return;
        }
        std::string text;
        if (PS::Peek("dl_b_sent", text)) {
            float x = 0.f, y = 0.f, z = 0.f;
            if (Parse3(text, x, y, z)) {
                void* const d = RD::DevFindByKey(g_key);
                ue_wrap::FVector at{};
                ue_wrap::FRotator rot{};
                if (d && RD::DevReadPlace(d, at, rot)) {
                    const float mx = at.X - g_h0.X, my = at.Y - g_h0.Y, mz = at.Z - g_h0.Z;
                    const float dx = at.X - x, dy = at.Y - y, dz = at.Z - z;
                    if (mx * mx + my * my + mz * mz >= kMoveMinCm * kMoveMinCm &&
                        dx * dx + dy * dy + dz * dz <= kDragTolCm * kDragTolCm) {
                        HostSay(RV::Outcome::Pass,
                                "the host's doll reached slot 1, and slot 1's drag moved the host's");
                        return;
                    }
                }
            }
            if (Expired(kHostMs)) HostSay(RV::Outcome::Fail, "the host never took slot 1's drag on its doll");
            return;
        }
        if (Expired(kHostMs)) HostSay(RV::Outcome::Invalid, "slot 1's drag word never came");
        return;
    }
    default:
        return;
    }
}

void ClientTick(coop::net::Session& s) {
    (void)s;
    switch (g_step) {
    case Step::Start: {
        if (!g_began) {
            g_began = true;
            if (!PS::Begin(kTag)) { Go(Step::Done); return; }
            g_at = ::GetTickCount64();
        }
        if (!coop::net_pump::HasAnnouncedWorldReady() ||
            coop::join_progress::CurrentPhase() != coop::join_progress::Phase::Idle)
            return;
        if (coop::players::Registry::Get().LocalPeerId() != 1) { Go(Step::Done); return; }
        PS::Mark("dl_ready", "1");
        Go(Step::ClientFind);
        return;
    }
    case Step::ClientFind: {
        std::string keyText, p1Text;
        if (!PS::Peek("dl_key", keyText) || !PS::Peek("dl_p1", p1Text)) {
            if (Expired(kBoundMs)) Go(Step::Done);
            return;
        }
        float x = 0.f, y = 0.f, z = 0.f;
        if (!Parse3(p1Text, x, y, z)) {
            if (Expired(kBoundMs)) Go(Step::Done);
            return;
        }
        g_key = Widen(keyText);
        g_p1 = ue_wrap::FVector{x, y, z};
        Go(Step::ClientWaitA);
        return;
    }
    case Step::ClientWaitA: {
        void* const d = RD::DevFindByKey(g_key);
        ue_wrap::FVector at{};
        ue_wrap::FRotator rot{};
        if (d && RD::DevReadPlace(d, at, rot)) {
            const float dx = at.X - g_p1.X, dy = at.Y - g_p1.Y, dz = at.Z - g_p1.Z;
            if (dx * dx + dy * dy + dz * dz <= kTargetTolCm * kTargetTolCm) {
                PS::Mark("dl_a_ok", "1");
                Go(Step::ClientWaitDrag);
                return;
            }
        }
        if (Expired(kClientMs)) {
            UE_LOGW("%sslot 1's copy of the doll never took the host's place", kHead);
            PS::Mark("dl_a_fail", "1");
            Go(Step::Done);
        }
        return;
    }
    case Step::ClientWaitDrag: {
        if (!PeekIs("dl_drag", "1")) {
            if (Expired(kHostMs)) Go(Step::Done);
            return;
        }
        Go(Step::ClientDrag);
        return;
    }
    case Step::ClientDrag: {
        void* const d = RD::DevFindByKey(g_key);
        ue_wrap::FVector at{};
        ue_wrap::FRotator rot{};
        if (!d || !RD::DevReadPlace(d, at, rot)) {
            PS::Mark("dl_b_fail", "1");
            Go(Step::Done);
            return;
        }
        void* const me = coop::players::Registry::Get().Local();
        ue_wrap::FVector body{};
        if (!me || !E::TryGetActorLocation(me, body)) {
            PS::Mark("dl_b_fail", "1");
            Go(Step::Done);
            return;
        }
        ue_wrap::FVector p2{body.X + kDragOffsetX, body.Y, body.Z + kDragOffsetZ};
        const float ox = p2.X - g_p1.X, oy = p2.Y - g_p1.Y, oz = p2.Z - g_p1.Z;
        if (ox * ox + oy * oy + oz * oz < kFarFromP1Cm * kFarFromP1Cm)
            p2.X += p2.X >= g_p1.X ? kNudgeX : -kNudgeX;  // off the host's place, away from it
        if (!RD::DevDragTo(d, p2, rot)) {
            PS::Mark("dl_b_fail", "1");
            Go(Step::Done);
            return;
        }
        PS::Mark("dl_b_sent", Tri(p2.X, p2.Y, p2.Z));
        Go(Step::Done);
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (!On() || !session || !session->running() || g_step == Step::Done) return;
    if (session->role() == coop::net::Role::Host) HostTick(*session);
    else ClientTick(*session);
}

void OnDisconnect() {
    if (!On()) return;
    g_step = Step::Start;
    g_at = 0;
    g_began = false;
    g_key.clear();
    g_p1 = ue_wrap::FVector{};
    g_h0 = ue_wrap::FVector{};
}

}  // namespace coop::dev::doll_sync_drill
