// coop/dev/hole_repair_drill.cpp -- see coop/dev/hole_repair_drill.h.

#include "coop/dev/hole_repair_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/creatures/npc_sync.h"
#include "coop/creatures/npc_world_enum.h"
#include "coop/dev/drill_chat.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/hole_sync.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_pawn.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::hole_repair_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace HS = coop::hole_sync;
namespace RV = coop::rig_verdict;
namespace WI = ue_wrap::world_instances;
namespace EL = coop::element;

constexpr const char* kVerdict = "hole_repair";
constexpr const char* kHead    = "[HR-DRILL] ";
constexpr const wchar_t* kCtrlClass = L"event_bottomHoleController_C";
constexpr const wchar_t* kCtrlPath  = L"/Game/objects/event_bottomHoleController.event_bottomHoleController_C";
constexpr const wchar_t* kRoom      = L"holeBottom_C";
constexpr const wchar_t* kGuard     = L"kavotia_C";
constexpr const wchar_t* kIgetis    = L"igetis_C";
constexpr uint64_t kOpenMs  = 20000;   // the controller's spawn to its room, guards and Igetis on the host
constexpr uint64_t kSettleMs = 5000;   // a client's read: the longest it waits for its copies after the host's word
constexpr uint64_t kBoundMs = 240000;  // any wait; past it the run says INVALID

bool On() {
    static const bool on = coop::config::ResolveFlag(::coop::config_registry::rows::hole_repair_drill);
    return on;
}

enum class Step : uint8_t { Arm, Open, Seen, Confirm, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
ue_wrap::CachedObjRef g_ctrl;   // HOST: the controller this drill spawned
float g_room[3] = {};           // HOST: its room's place, as sent to slot 1
int   g_guards = 0;             // HOST: its guards at that line
float g_hostRoom[3] = {};       // CLIENT: the room's place the host named
int   g_hostGuards = 0;         // CLIENT: the guard count the host named

void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const std::string& s) { return std::string(kHead) + s; }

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

// HOST: the Hole is open here once the room stands, every guard is enrolled with its spawn sent, and the Igetis is
// enrolled. `guards` is how many guards stand here.
bool HostOpen(void*& room, int& guards) {
    if (coop::npc_world_enum::PendingExSpawnCount() != 0) return false;
    void* rooms[4];
    if (WI::Find(kRoom, rooms, 4) <= 0 || !rooms[0] || !R::IsLive(rooms[0])) return false;
    void* found[64];
    const int n = WI::Find(kGuard, found, 64);
    if (n <= 0) return false;
    for (int i = 0; i < n; ++i)
        if (!found[i] || !R::IsLive(found[i]) ||
            coop::npc_sync::GetNpcIdForActor(found[i]) == EL::kInvalidId)
            return false;
    void* ig[1];
    if (WI::Find(kIgetis, ig, 1) <= 0 || !ig[0] || !R::IsLive(ig[0])) return false;
    if (coop::element::Registry::Get().EidForActor(ig[0]) == EL::kInvalidId) return false;
    room = rooms[0];
    guards = n;
    return true;
}

// CLIENT: the bottom room's place against the host's, the guards, and the Igetis.
void ClientRead(int& roomNear, int& guards, int& igetis) {
    roomNear = 0;
    void* rooms[8];
    const int rn = WI::Find(kRoom, rooms, 8);
    for (int i = 0; i < rn; ++i) {
        ue_wrap::FVector at{};
        if (!rooms[i] || !R::IsLive(rooms[i]) || !E::TryGetActorLocation(rooms[i], at)) continue;
        const float dx = at.X - g_hostRoom[0], dy = at.Y - g_hostRoom[1], dz = at.Z - g_hostRoom[2];
        if (dx * dx + dy * dy + dz * dz <= 500.f * 500.f) {
            roomNear = 1;
            break;
        }
    }
    void* found[64];
    guards = WI::Find(kGuard, found, 64);
    void* ig[1];
    igetis = WI::Find(kIgetis, ig, 1) > 0 && ig[0] && R::IsLive(ig[0]) ? 1 : 0;
}

void HostTick(coop::net::Session* s) {
    if (InStep() > kBoundMs) return HostEnds(RV::Outcome::Invalid, "a wait ran past its bound");
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) return;
        void* there[1];
        if (WI::Find(kRoom, there, 1) > 0 || WI::Find(kGuard, there, 1) > 0 || WI::Find(kIgetis, there, 1) > 0)
            return HostEnds(RV::Outcome::Invalid, "the Hole is already open in this world before the drill");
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
    case Step::Open: {
        void* room = nullptr;
        int guards = 0;
        if (!HostOpen(room, guards)) {
            if (InStep() > kOpenMs)
                return HostEnds(RV::Outcome::Invalid, "the controller's box opened no room, guards or Igetis on the host");
            return;
        }
        // With the lane on, the room's cue leaves before the prompt (one ordered lane), so slot 1 has the room when it
        // reads; with the red arm on, slot 1 is asked at once.
        if (HS::dev::LaneActive() && !HS::dev::RoomCueSent()) return;
        ue_wrap::FVector at{};
        if (!E::TryGetActorLocation(room, at)) return HostEnds(RV::Outcome::Invalid, "the host's room place is unread");
        g_room[0] = at.X;
        g_room[1] = at.Y;
        g_room[2] = at.Z;
        g_guards = guards;
        char line[120];
        std::snprintf(line, sizeof(line), "opened %.2f %.2f %.2f %d", at.X, at.Y, at.Z, guards);
        UE_LOGI("%shost: the Hole is open on the host -- room at (%.0f,%.0f,%.0f), %d guard(s); asking slot 1", kHead,
                at.X, at.Y, at.Z, guards);
        DC::Say(W(line));
        Next(Step::Seen);
        return;
    }
    case Step::Seen: {
        std::string rest;
        if (!DC::SeenRestOf(W("c1 seen "), &rest)) return;
        int roomNear = -1, guards = -1, igetis = -1;
        if (std::sscanf(rest.c_str(), "%d %d %d", &roomNear, &guards, &igetis) != 3)
            return HostEnds(RV::Outcome::Invalid, "slot 1's report could not be read: '" + rest + "'");
        const bool guardsOk = g_guards >= 64 ? guards >= 64 : guards == g_guards;
        char why[240];
        std::snprintf(why, sizeof(why), "slot 1 holds the bottom room near the host's %s, %d of the host's %d guard(s), Igetis %s",
                      roomNear ? "yes" : "NO", guards, g_guards, igetis ? "yes" : "NO");
        HostEnds(roomNear == 1 && guardsOk && igetis == 1 ? RV::Outcome::Pass : RV::Outcome::Fail, why);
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
        std::string rest;
        if (!DC::SeenRestOf(W("opened "), &rest)) return;
        if (std::sscanf(rest.c_str(), "%f %f %f %d", &g_hostRoom[0], &g_hostRoom[1], &g_hostRoom[2], &g_hostGuards) != 4)
            UE_LOGW("%sclient: the host's room line could not be read: '%s'", kHead, rest.c_str());
        Next(Step::Confirm);   // the settle starts at the host's word
        return;
    }
    case Step::Confirm: {
        int roomNear = 0, guards = 0, igetis = 0;
        ClientRead(roomNear, guards, igetis);
        const bool guardsOk = g_hostGuards >= 64 ? guards >= 64 : guards == g_hostGuards;
        if (!(roomNear == 1 && guardsOk && igetis == 1) && InStep() < kSettleMs) return;
        const std::string seen = std::to_string(roomNear) + " " + std::to_string(guards) + " " + std::to_string(igetis);
        UE_LOGI("%sclient: room near host, guards, Igetis = %s (host named %d guards)", kHead, seen.c_str(), g_hostGuards);
        DC::Say(W("c1 seen " + seen));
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
    g_guards = 0;
    g_hostGuards = 0;
}

}  // namespace coop::dev::hole_repair_drill
