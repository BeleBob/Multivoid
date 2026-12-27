// coop/dev/rdrone_sync_drill.cpp -- see coop/dev/rdrone_sync_drill.h.

#include "coop/dev/rdrone_sync_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/props/rdrone_sync.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "harness/autotest/peer_signal.h"

#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace coop::dev::rdrone_sync_drill {
namespace {

namespace EL = coop::element;
namespace PS = harness::autotest::peer_signal;
namespace R  = ue_wrap::reflection;
namespace RD = coop::rdrone_sync;
namespace RV = coop::rig_verdict;

constexpr const char* kTag  = "rdrone-sync";
constexpr const char* kHead = "[RDRONE-SYNC-DRILL] ";
constexpr const wchar_t* kDroneClass = L"prop_rdrone_C";
constexpr uint64_t kBoundMs = 120000;   // a setup wait (world ready, the drone, its id): INVALID past it
constexpr uint64_t kSyncMs  = 15000;    // a sync wait (a mark, a state, an ask run): FAIL/INVALID past it
constexpr float kEnergy1 = 42.5f, kEnergy2 = 17.f;
constexpr float kTol = 0.1f;

bool On() {
    static const bool on = coop::config::ResolveEnum(coop::config_registry::rows::rdrone_sync_drill) == "run";
    return on;
}

enum class Step : uint8_t { Start, FindDrone, WaitFound, State1, WaitState1, State2, WaitState2, Move, WaitMove, Done };
Step g_step = Step::Start;
uint64_t g_at = 0;
bool g_began = false;
uint32_t g_eid = 0;
uint32_t g_moves0 = 0;
ue_wrap::CachedObjRef g_drone;

void Go(Step s) { g_step = s; g_at = ::GetTickCount64(); }
bool Expired(uint64_t bound) { return ::GetTickCount64() - g_at > bound; }

void HostSay(RV::Outcome o, const std::string& why) {
    UE_LOGI("%s%s", kHead, why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
    Go(Step::Done);
}

bool PeekIs(const char* name, const char* want) {
    std::string v;
    return PS::Peek(name, v) && v == want;
}

uint32_t EidOf(void* drone) {
    const EL::ElementId eid = EL::Registry::Get().EidForActor(drone);
    return eid == EL::kInvalidId ? 0u : static_cast<uint32_t>(eid);
}

bool ReadState(void* drone, float& energy, bool& active) { return RD::DevReadState(drone, energy, active); }
bool StateIs(void* drone, bool wantActive, float wantEnergy) {
    float e = 0.f;
    bool a = false;
    return ReadState(drone, e, a) && a == wantActive && std::fabs(e - wantEnergy) <= kTol;
}

void HostTick(coop::net::Session& s) {
    switch (g_step) {
    case Step::Start: {
        if (!g_began) {
            g_began = true;
            if (!PS::Begin(kTag)) { Go(Step::Done); return; }
            g_at = ::GetTickCount64();
        }
        if (!coop::host_world_settle::Settled() || !s.IsSlotWorldReady(1) || !PeekIs("rd_ready", "1")) {
            if (Expired(kBoundMs)) HostSay(RV::Outcome::Invalid, "the host's world or slot 1 never came ready");
            return;
        }
        Go(Step::FindDrone);
        return;
    }
    case Step::FindDrone: {
        void* found[8];
        const int n = ue_wrap::world_instances::Find(kDroneClass, found, 8);
        void* drone = nullptr;
        float e = 0.f;
        bool a = false;
        for (int i = 0; i < n; ++i)
            if (found[i] && R::IsLive(found[i]) && ReadState(found[i], e, a)) { drone = found[i]; break; }
        if (!drone) {
            HostSay(RV::Outcome::Invalid, "the world holds no prop_rdrone_C (the drill needs one in the world)");
            return;
        }
        g_drone.Set(drone);
        g_eid = EidOf(drone);
        if (!g_eid) {
            HostSay(RV::Outcome::Invalid, "the host's prop_rdrone_C has no element id");
            return;
        }
        char id[24];
        std::snprintf(id, sizeof(id), "%u", g_eid);
        PS::Mark("rd_eid", id);
        Go(Step::WaitFound);
        return;
    }
    case Step::WaitFound: {
        if (PeekIs("rd_notfound", "1")) { HostSay(RV::Outcome::Invalid, "slot 1 found no drone of that element id"); return; }
        if (!PeekIs("rd_found", "1")) {
            if (Expired(kBoundMs)) HostSay(RV::Outcome::Invalid, "slot 1 never found the drone");
            return;
        }
        Go(Step::State1);
        return;
    }
    case Step::State1: {
        void* const drone = g_drone.Get();
        if (!drone || !RD::DevSetState(drone, true, kEnergy1)) {
            HostSay(RV::Outcome::Invalid, "the host could not set the drone's state");
            return;
        }
        PS::Mark("rd_state1", "1");
        Go(Step::WaitState1);
        return;
    }
    case Step::WaitState1: {
        if (PeekIs("rd_state1_fail", "1")) {
            HostSay(RV::Outcome::Fail, "slot 1 never took the host's drone switch and energy");
            return;
        }
        if (!PeekIs("rd_state1_ok", "1")) {
            if (Expired(kSyncMs)) HostSay(RV::Outcome::Invalid, "slot 1's state word never came");
            return;
        }
        Go(Step::State2);
        return;
    }
    case Step::State2: {
        void* const drone = g_drone.Get();
        if (!drone || !RD::DevSetState(drone, false, kEnergy2)) {
            HostSay(RV::Outcome::Invalid, "the host could not set the drone's state");
            return;
        }
        PS::Mark("rd_state2", "1");
        Go(Step::WaitState2);
        return;
    }
    case Step::WaitState2: {
        if (PeekIs("rd_state2_fail", "1")) {
            HostSay(RV::Outcome::Fail, "slot 1 never took the host's drone switch and energy (off)");
            return;
        }
        if (!PeekIs("rd_state2_ok", "1")) {
            if (Expired(kSyncMs)) HostSay(RV::Outcome::Invalid, "slot 1's second state word never came");
            return;
        }
        Go(Step::Move);
        return;
    }
    case Step::Move: {
        g_moves0 = RD::DevMovesRun();
        PS::Mark("rd_move", "1");
        Go(Step::WaitMove);
        return;
    }
    case Step::WaitMove: {
        if (PeekIs("rd_move_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 could not queue its flight ask"); return; }
        if (PeekIs("rd_move_sent", "1") && RD::DevMovesRun() > g_moves0) {
            HostSay(RV::Outcome::Pass,
                    "the host's drone state reached slot 1, and slot 1's flight ask ran on the host's drone");
            return;
        }
        if (PeekIs("rd_move_sent", "1") && Expired(kSyncMs)) {
            HostSay(RV::Outcome::Fail, "the host never ran slot 1's flight ask on its drone");
            return;
        }
        if (Expired(kSyncMs)) HostSay(RV::Outcome::Invalid, "slot 1's flight word never came");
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
        PS::Mark("rd_ready", "1");
        Go(Step::FindDrone);
        return;
    }
    case Step::FindDrone: {
        std::string id;
        if (!PS::Peek("rd_eid", id)) {
            if (Expired(kBoundMs)) Go(Step::Done);
            return;
        }
        g_eid = static_cast<uint32_t>(std::strtoul(id.c_str(), nullptr, 10));
        if (!g_eid) { Go(Step::Done); return; }
        Go(Step::WaitFound);
        return;
    }
    case Step::WaitFound: {
        void* const drone = EL::LiveActorOfType(static_cast<EL::ElementId>(g_eid), EL::ElementType::Prop);
        float e = 0.f;
        bool a = false;
        if (drone && R::IsLive(drone) && ReadState(drone, e, a)) {
            g_drone.Set(drone);
            PS::Mark("rd_found", "1");
            Go(Step::WaitState1);
            return;
        }
        if (Expired(kBoundMs)) {
            PS::Mark("rd_notfound", "1");
            Go(Step::Done);
        }
        return;
    }
    case Step::WaitState1: {
        if (!PeekIs("rd_state1", "1")) return;
        void* const drone = g_drone.Get();
        if (drone && StateIs(drone, true, kEnergy1)) {
            PS::Mark("rd_state1_ok", "1");
            Go(Step::WaitState2);
            return;
        }
        if (Expired(kSyncMs)) {
            UE_LOGW("%sslot 1's drone did not take the host's switch and energy", kHead);
            PS::Mark("rd_state1_fail", "1");
            Go(Step::Done);
        }
        return;
    }
    case Step::WaitState2: {
        if (!PeekIs("rd_state2", "1")) return;
        void* const drone = g_drone.Get();
        if (drone && StateIs(drone, false, kEnergy2)) {
            PS::Mark("rd_state2_ok", "1");
            Go(Step::WaitMove);
            return;
        }
        if (Expired(kSyncMs)) {
            UE_LOGW("%sslot 1's drone did not take the host's switch and energy (off)", kHead);
            PS::Mark("rd_state2_fail", "1");
            Go(Step::Done);
        }
        return;
    }
    case Step::WaitMove: {
        if (!PeekIs("rd_move", "1")) return;
        void* const drone = g_drone.Get();
        if (!drone || !RD::DevQueueMove(drone, 100.f, 0.f, 100.f)) {
            PS::Mark("rd_move_fail", "1");
            Go(Step::Done);
            return;
        }
        PS::Mark("rd_move_sent", "1");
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
    g_eid = 0;
    g_moves0 = 0;
    g_drone.Reset();
}

}  // namespace coop::dev::rdrone_sync_drill
