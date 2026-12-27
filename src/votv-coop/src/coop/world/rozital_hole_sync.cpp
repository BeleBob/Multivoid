// coop/world/rozital_hole_sync.cpp -- see coop/world/rozital_hole_sync.h.

#include "coop/world/rozital_hole_sync.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/protocol.h"
#include "coop/net/session.h"
#include "coop/world/event_cue_sync.h"  // RefusalsOff: the event cue drill's refusal red arm

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_component.h"
#include "ue_wrap/engine/engine_pawn.h"
#include "ue_wrap/engine/world_identity.h"
#include "ue_wrap/facts/function_row.h"
#include "ue_wrap/world/keyed_objects.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace coop::rozital_hole_sync {
namespace {

namespace N  = coop::net;
namespace R  = ue_wrap::reflection;
namespace sg = ue_wrap::script_gate;
namespace E  = ue_wrap::engine;
namespace OI = ue_wrap::object_index;
namespace WI = ue_wrap::world_instances;
using ue_wrap::FVector;

constexpr const wchar_t* kCtrlClass = L"event_bottomHoleController_C";
constexpr const wchar_t* kCtrlPath  = L"/Game/objects/event_bottomHoleController.event_bottomHoleController_C";
UE_FACT_FN(kRowOverlap, "rozital_hole_sync", L"event_bottomHoleController_C",
           L"BndEvt__event_bottomHoleController_Box_K2Node_ComponentBoundEvent_0_ComponentBeginOverlapSignature__DelegateSignature",
           Declared);
constexpr int kTag = 0x525A484C;   // 'RZHL'
constexpr uint8_t kMovable = 2;    // EComponentMobility::Movable
constexpr float kMatchCm = 200.f;
constexpr uint64_t kRetryMs = 20000;

std::atomic<N::Session*> g_session{nullptr};
bool g_watchTried = false;
bool g_listening = false;
void* g_cls = nullptr;             // the controller's class, as the object index names it
bool g_hostFired = false;          // HOST: its overlap fired in this world, even with no client here
void* g_firedWorld = nullptr;      // HOST: the world g_hostFired belongs to
FVector g_pendingAt{};
bool g_hasPendingAt = false;
uint64_t g_pendingUntil = 0;
uint32_t g_sent = 0, g_sentAt = 0, g_spawned = 0, g_applied = 0, g_refused = 0;
std::vector<ue_wrap::CachedObjRef> g_mirrors;  // CLIENT: the controllers this lane spawned, ended at a session's end

bool Off() {
    static const bool off = coop::config::ResolveFlag(::coop::config_registry::rows::rozital_hole_off);  // [dev] red
    return off;
}

N::Session* Running() {
    N::Session* const s = g_session.load(std::memory_order_acquire);
    return s && s->running() ? s : nullptr;
}
bool IsHost()   { N::Session* s = Running(); return s && s->role() == N::Role::Host; }
bool IsClient() { N::Session* s = Running(); return s && s->role() == N::Role::Client; }

// HOST: the overlap fired in THIS world; a world that reloaded starts unopened.
bool HostFiredNow() {
    return g_hostFired && g_firedWorld && g_firedWorld == ue_wrap::world_identity::CurrentWorld();
}

// HOST: the controllers the engine announced and this lane has not sent yet. The index names a class as it gets its first
// instance, before that instance's own birth is reported.
struct Born { void* obj; R::SlotId index; };
std::vector<Born> g_born;

void OnClassAppeared(void*, void* cls, void*) {
    if (R::NameEquals(R::NameOf(cls), kCtrlClass)) g_cls = cls;
}
void OnClassGone(void*, void* cls) {
    if (g_cls == cls) g_cls = nullptr;
}
void OnCreated(void*, void* obj, void* cls, int32_t) {
    if (cls && cls == g_cls && IsHost()) g_born.push_back({obj, R::SlotOf(obj)});
}

bool Near(const FVector& a, const FVector& b) {
    const float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return dx * dx + dy * dy + dz * dz <= kMatchCm * kMatchCm;
}

bool Finite(const N::EventCuePayload& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

void* FindCtrl(FVector* outAt = nullptr) {
    void* found[4];
    const int n = WI::Find(kCtrlClass, found, 4);
    for (int i = 0; i < n; ++i) {
        if (!found[i] || !R::IsLive(found[i])) continue;
        if (outAt && !E::TryGetActorLocation(found[i], *outAt)) continue;
        return found[i];
    }
    return nullptr;
}

void* GetObjectFromKey(const wchar_t* key) {
    void* out = ue_wrap::keyed_objects::Resolve(key);
    return out && R::IsLive(out) ? out : nullptr;
}

void* Field(void* obj, const wchar_t* name) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    if (off < 0) return nullptr;
    void* v = nullptr;
    std::memcpy(&v, static_cast<const uint8_t*>(obj) + off, sizeof(v));
    return v && R::IsLive(v) ? v : nullptr;
}

// The holeFence's StaticMesh component, null when the keyed actor or its mesh is not here.
void* FenceMesh() {
    void* const fence = GetObjectFromKey(L"holeFence");
    return fence ? Field(fence, L"StaticMesh") : nullptr;
}

int MobilityOf(void* component) {
    const int32_t off = component ? R::FindPropertyOffset(R::ClassOf(component), L"Mobility") : -1;
    return off >= 0 ? static_cast<int>(*(static_cast<const uint8_t*>(component) + off)) : -1;
}

void* ControllerClass() {
    void* cls = OI::ClassByName(kCtrlClass);
    if (!cls) cls = R::FindObject(kCtrlClass, L"BlueprintGeneratedClass");
    if (!cls) cls = ue_wrap::asset_load::LoadObjectByPath(kCtrlPath);
    return cls;
}

void Send(N::Session& s, uint32_t cueId, const FVector& at, int slot) {
    if (Off()) return;
    N::EventCuePayload p{};
    p.cueId = cueId;
    p.x = at.X;
    p.y = at.Y;
    p.z = at.Z;
    const bool ok = slot < 0 ? s.SendReliable(N::ReliableKind::EventCue, &p, sizeof(p))
                             : s.SendReliableToSlot(slot, N::ReliableKind::EventCue, &p, sizeof(p));
    if (!ok) return;
    ++g_sent;
    if (cueId == kCueRozitalHoleAt) ++g_sentAt;
}

bool SpawnOrMatch(const FVector& at) {
    FVector cur{};
    if (FindCtrl(&cur) && Near(cur, at)) return true;
    void* const cls = ControllerClass();
    if (!cls) return false;
    void* const actor = E::BeginDeferredSpawn(cls, at, ue_wrap::FRotator{});
    if (!actor) return false;
    if (!E::FinishDeferredSpawn(actor, at, ue_wrap::FRotator{})) return false;
    g_mirrors.emplace_back();
    g_mirrors.back().Set(actor);
    ++g_spawned;
    UE_LOGI("rozital_hole: client spawned event_bottomHoleController_C at (%.0f,%.0f,%.0f)", at.X, at.Y, at.Z);
    return true;
}

// Mirror the non-prop side effects of the overlap: destroy holeGrate and set holeFence's StaticMesh Movable.
void ApplyHoleOpen() {
    bool didAny = false;
    if (void* const grate = GetObjectFromKey(L"holeGrate")) {
        if (E::DestroyActor(grate)) {
            didAny = true;
            UE_LOGI("rozital_hole: client destroyed holeGrate");
        }
    }
    if (void* const mesh = FenceMesh()) {
        if (E::SetComponentMobility(mesh, kMovable)) {
            didAny = true;
            UE_LOGI("rozital_hole: client set the holeFence StaticMesh Movable");
        }
    }
    if (didAny) ++g_applied;
}

// HOST: each new controller is sent once it can be read; a default object or one already gone is dropped.
void SendBorn(N::Session& s) {
    if (!g_listening)
        g_listening = OI::AddListener({nullptr, &OnCreated, nullptr, &OnClassAppeared, &OnClassGone});
    if (g_born.empty()) return;
    std::vector<Born> born;
    born.swap(g_born);
    for (const Born& b : born) {
        if (!R::IsLiveAt(b.obj, b.index)) continue;
        if (R::SlotFlags(b.index.index) & R::slot_flags::NotYetReadable) {
            g_born.push_back(b);
            continue;
        }
        FVector at{};
        if (!s.connected() || !WI::IsTakeable(b.obj, b.index.index, true, ue_wrap::world_identity::CurrentWorld()) ||
            !E::TryGetActorLocation(b.obj, at))
            continue;
        Send(s, kCueRozitalHoleAt, at, -1);
        UE_LOGI("rozital_hole: host controller appeared at (%.0f,%.0f,%.0f) -- EventCue sent", at.X, at.Y, at.Z);
    }
}

sg::Verdict OnOverlapPre(const sg::Call& c) {
    if (c.tag != kTag || !IsClient() || Off() || coop::event_cue_sync::RefusalsOff()) return sg::Verdict::Run;
    if (++g_refused <= 2)
        UE_LOGI("rozital_hole: client's own overlap is refused -- the beacons and the grate prop ride the prop lane");
    return sg::Verdict::Cancel;
}

void OnOverlapPost(const sg::Call& c) {
    N::Session* const s = Running();
    if (c.tag != kTag || Off() || !s || s->role() != N::Role::Host || !c.object) return;
    g_hostFired = true;   // with no client here too: SendJoin tells the next one
    g_firedWorld = ue_wrap::world_identity::CurrentWorld();
    FVector at{};
    if (!s->connected() || !E::TryGetActorLocation(c.object, at)) return;
    Send(*s, kCueRozitalHoleFire, at, -1);
    UE_LOGI("rozital_hole: host's overlap fired at (%.0f,%.0f,%.0f) -- EventCue sent", at.X, at.Y, at.Z);
}

}  // namespace

void Install(N::Session* session) {
    g_session.store(session, std::memory_order_release);
    if (Off() || g_watchTried) return;
    g_watchTried = true;
    if (sg::WatchName(kRowOverlap, kTag, &OnOverlapPre, &OnOverlapPost))
        UE_LOGI("rozital_hole: the watch on event_bottomHoleController_C's overlap is registered");
    else
        UE_LOGE("rozital_hole_sync: the watch on %ls::%ls was refused", (kRowOverlap).Class(), (kRowOverlap).Name());
}

void Tick() {
    if (Off()) return;
    N::Session* const s = Running();
    if (!s) return;
    const uint64_t now = ::GetTickCount64();
    if (s->role() == N::Role::Host) {
        SendBorn(*s);
    } else if (s->role() == N::Role::Client && g_hasPendingAt) {
        if (SpawnOrMatch(g_pendingAt) || now > g_pendingUntil) g_hasPendingAt = false;
    }
}

bool OnCue(const N::EventCuePayload& p) {
    if (p.cueId != kCueRozitalHoleAt && p.cueId != kCueRozitalHoleFire) return false;
    if (Off() || !IsClient() || !Finite(p)) return true;
    const FVector at{p.x, p.y, p.z};
    if (p.cueId == kCueRozitalHoleAt) {
        if (!SpawnOrMatch(at)) {
            g_pendingAt = at;
            g_hasPendingAt = true;
            g_pendingUntil = ::GetTickCount64() + kRetryMs;
        }
    } else {
        ApplyHoleOpen();
    }
    return true;
}

void SendJoin(int slot) {
    N::Session* const s = Running();
    if (Off() || !s || s->role() != N::Role::Host) return;
    FVector at{};
    const bool fired = HostFiredNow();
    if (FindCtrl(&at)) {
        Send(*s, kCueRozitalHoleAt, at, slot);
        if (fired) Send(*s, kCueRozitalHoleFire, at, slot);
        UE_LOGI("rozital_hole: sent the controller state to slot %d (fired=%d)", slot, fired ? 1 : 0);
    } else if (fired) {
        Send(*s, kCueRozitalHoleFire, FVector{}, slot);
        UE_LOGI("rozital_hole: sent the opened hole to slot %d (the controller is gone)", slot);
    }
}

void OnDisconnect(coop::subsystems::DisconnectEdge edge) {
    if (g_sent || g_spawned || g_applied || g_refused)
        UE_LOGI("rozital_hole: session end -- sent %u, spawned %u, applied %u, refused %u",
                g_sent, g_spawned, g_applied, g_refused);
    g_sent = g_sentAt = g_spawned = g_applied = g_refused = 0;
    g_born.clear();
    g_hasPendingAt = false;
    if (edge == coop::subsystems::DisconnectEdge::LastPeerLeft) return;  // HOST: its world keeps the hole for the next joiner
    // A client's mirrors are this lane's own spawned actors: they do not outlive the session into single player, where the
    // mirror's box would open the hole on its own.
    for (ue_wrap::CachedObjRef& m : g_mirrors)
        if (void* const p = m.Get()) E::DestroyActor(p);
    g_mirrors.clear();
    g_hostFired = false;
    g_firedWorld = nullptr;
    g_session.store(nullptr, std::memory_order_release);
}

namespace dev {

int FenceMobility() { return MobilityOf(FenceMesh()); }
bool GrateAlive() { return GetObjectFromKey(L"holeGrate") != nullptr; }
bool LaneActive() { return !Off(); }
uint32_t AtCuesSent() { return g_sentAt; }

}  // namespace dev

}  // namespace coop::rozital_hole_sync
