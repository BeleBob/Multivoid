// coop/dev/rozital_hole_drill.cpp -- see coop/dev/rozital_hole_drill.h.

#include "coop/dev/rozital_hole_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/rozital_hole_sync.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_pawn.h"
#include "ue_wrap/world/keyed_objects.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::rozital_hole_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace RH = coop::rozital_hole_sync;
namespace RV = coop::rig_verdict;
namespace WI = ue_wrap::world_instances;

constexpr const char* kVerdict = "rozital_hole";
constexpr const char* kHead    = "[RH-DRILL] ";
constexpr const wchar_t* kCtrlClass = L"event_bottomHoleController_C";
constexpr const wchar_t* kCtrlPath  = L"/Game/objects/event_bottomHoleController.event_bottomHoleController_C";
constexpr uint64_t kOpenMs  = 20000;    // the controller's spawn to its overlap on the host
constexpr uint64_t kBoundMs = 240000;   // any wait; past it the run says INVALID

bool On() {
    static const bool on = coop::config::ResolveFlag(::coop::config_registry::rows::rozital_hole_drill);
    return on;
}

enum class Step : uint8_t { Arm, Open, Seen, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
ue_wrap::CachedObjRef g_ctrl;   // HOST: the controller this drill spawned

void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    if (void* const c = g_ctrl.Get()) E::DestroyActor(c);
    g_ctrl.Reset();
    Next(Step::Done);
}

void* ControllerClass() {
    void* cls = ue_wrap::object_index::ClassByName(kCtrlClass);
    if (!cls) cls = R::FindObject(kCtrlClass, L"BlueprintGeneratedClass");
    if (!cls) cls = ue_wrap::asset_load::LoadObjectByPath(kCtrlPath);
    return cls;
}

void HostTick(coop::net::Session* s) {
    if (InStep() > kBoundMs) return HostEnds(RV::Outcome::Invalid, "a wait ran past its bound");
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) return;
        if (!ue_wrap::keyed_objects::Resolve(L"holeGrate") || !ue_wrap::keyed_objects::Resolve(L"holeFence"))
            return HostEnds(RV::Outcome::Invalid, "this world has no holeGrate/holeFence keyed actors");
        if (RH::dev::FenceMobility() == 2)
            return HostEnds(RV::Outcome::Invalid, "the host's hole is already open before the drill");
        if (RH::dev::FenceMobility() < 0)
            return HostEnds(RV::Outcome::Invalid, "the holeFence StaticMesh mobility is unreadable on the host");
        void* const body = coop::players::Registry::Get().Local();
        ue_wrap::FVector at{};
        if (!body || !E::TryGetActorLocation(body, at))
            return HostEnds(RV::Outcome::Invalid, "the host's player is not in the world");
        void* const cls = ControllerClass();
        if (!cls) return HostEnds(RV::Outcome::Invalid, "event_bottomHoleController_C could not be resolved");
        void* const c = E::BeginDeferredSpawn(cls, at, ue_wrap::FRotator{});
        if (!c || !E::FinishDeferredSpawn(c, at, ue_wrap::FRotator{}))
            return HostEnds(RV::Outcome::Invalid, "event_bottomHoleController_C did not spawn");
        g_ctrl.Set(c);
        UE_LOGI("%shost: a controller stands on the host's player at (%.0f,%.0f,%.0f)", kHead, at.X, at.Y, at.Z);
        Next(Step::Open);
        return;
    }
    case Step::Open:
        // The host's own game opened the hole. With the lane on, the controller's cue leaves before the prompt (one
        // ordered lane), so slot 1 has the mirror when it reads; with the red arm on, slot 1 is asked at once.
        if (!RH::dev::GrateAlive() && RH::dev::FenceMobility() == 2) {
            if (RH::dev::LaneActive() && RH::dev::AtCuesSent() == 0) return;
            UE_LOGI("%shost: the hole opened on the host -- asking slot 1", kHead);
            DC::Say(W("opened"));
            Next(Step::Seen);
            return;
        }
        if (InStep() > kOpenMs)
            return HostEnds(RV::Outcome::Invalid, "the controller's overlap never opened the hole on the host");
        return;
    case Step::Seen: {
        std::string rest;
        if (!DC::SeenRestOf(W("c1 seen "), &rest)) return;
        int ctrl = -1, grate = -1, mob = -1;
        if (std::sscanf(rest.c_str(), "%d %d %d", &ctrl, &grate, &mob) != 3)
            return HostEnds(RV::Outcome::Invalid, "slot 1's report could not be read: '" + rest + "'");
        char why[240];
        std::snprintf(why, sizeof(why), "slot 1 holds %d controller(s), holeGrate %s, holeFence StaticMesh mobility %d",
                      ctrl, grate ? "standing" : "gone", mob);
        HostEnds(ctrl == 1 && grate == 0 && mob == 2 ? RV::Outcome::Pass : RV::Outcome::Fail, why);
        return;
    }
    default:
        return;
    }
}

void ClientTick(uint8_t me) {
    if (me != 1) return;
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        DC::Say(W("c1 ready"));
        Next(Step::Seen);
        return;
    case Step::Seen: {
        if (!DC::SeenHas(W("opened"))) return;
        void* found[8];
        const int ctrl = WI::Find(kCtrlClass, found, 8);
        const int grate = ue_wrap::keyed_objects::Resolve(L"holeGrate") ? 1 : 0;
        const int mob = RH::dev::FenceMobility();
        const std::string seen = std::to_string(ctrl) + " " + std::to_string(grate) + " " + std::to_string(mob);
        UE_LOGI("%sclient: controllers, holeGrate standing, holeFence mobility = %s", kHead, seen.c_str());
        DC::Say(W("c1 seen ") + seen);
        Next(Step::Done);
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = ::GetTickCount64();
    if (s->role() == coop::net::Role::Host) {
        HostTick(s);
    } else if (s->connected()) {
        ClientTick(coop::players::Registry::Get().LocalPeerId());
    }
}

void OnDisconnect() {
    if (g_step == Step::Done) return;
    g_step = Step::Arm;
    g_stepMs = 0;
    g_ctrl.Reset();
}

}  // namespace coop::dev::rozital_hole_drill
