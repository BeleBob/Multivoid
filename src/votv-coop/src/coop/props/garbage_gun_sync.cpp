// coop/props/garbage_gun_sync.cpp -- see coop/props/garbage_gun_sync.h.

#include "coop/props/garbage_gun_sync.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/protocol.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_attach.h"
#include "ue_wrap/engine/engine_pawn.h"
#include "ue_wrap/engine/engine_physics.h"
#include "ue_wrap/facts/function_row.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <unordered_set>

namespace coop::garbage_gun_sync {
namespace {

namespace N  = coop::net;
namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace sg = ue_wrap::script_gate;

UE_FACT_FN(kRowGarbageShot, "garbage_gun_sync", L"prop_garbageGun_C", L"playerHandUse_LMB", Declared);
constexpr int kTag = 0x47415231;   // 'GAR1'
constexpr const wchar_t* kClump = L"prop_garbageClump_C";
constexpr float kReach = 600.f;    // the clump starts within 6 m of the shooter's body
constexpr uint64_t kGapMs = 150;   // a sender's shots are at least this far apart

std::atomic<N::Session*> g_session{nullptr};
bool g_watched = false;
bool g_armed = false;   // a client's use ran its pre, so g_before holds the clumps before it
std::unordered_set<void*> g_before;
uint64_t g_shotAt[N::kMaxPeers] = {};
uint32_t g_clientShots = 0, g_clientRemoved = 0, g_clientSendFailed = 0;
uint32_t g_hostMade = 0, g_hostRefusedReach = 0, g_hostRefusedGap = 0, g_hostSpawnFailed = 0;
float g_lastMadeX = 0.f, g_lastMadeY = 0.f, g_lastMadeZ = 0.f;

uint64_t Now() { return ::GetTickCount64(); }

N::Session* SessionNow() { return g_session.load(std::memory_order_acquire); }

bool ClientNow() {
    N::Session* const s = SessionNow();
    return s && s->connected() && s->role() == N::Role::Client;
}

// [dev] red arm of the garbage gun drill: the lane does nothing, as before it existed.
bool Off() {
    static const bool s = coop::config::ResolveFlag(::coop::config_registry::rows::garbage_gun_off);
    return s;
}

// Only a clump of the leaf class: a leaves or concrete clump is no gun's.
void ListClumps(std::unordered_set<void*>& out) {
    out.clear();
    for (void* o : R::FindObjectsByClass(kClump))
        if (o && R::IsLive(o) && R::ClassOf(o) && R::NameEquals(R::NameOf(R::ClassOf(o)), kClump)) out.insert(o);
}

sg::Verdict OnShotPre(const sg::Call& c) {
    if (c.tag != kTag || Off() || !ClientNow()) return sg::Verdict::Run;
    ListClumps(g_before);
    g_armed = true;
    return sg::Verdict::Run;
}

// CLIENT: the clump its use made goes to the host, and this copy of it goes.
void OnShotPost(const sg::Call& c) {
    if (c.tag != kTag || !g_armed) return;
    g_armed = false;
    N::Session* const s = SessionNow();
    if (Off() || !s || !s->connected() || s->role() != N::Role::Client) {
        g_before.clear();
        return;
    }
    std::unordered_set<void*> now;
    ListClumps(now);
    for (void* o : now) {
        if (g_before.count(o)) continue;
        ue_wrap::FVector at{};
        if (!E::TryGetActorLocation(o, at)) continue;
        const ue_wrap::FVector v = E::GetActorVelocity(o);
        N::GarbageShotPayload p{};
        p.locX = at.X;
        p.locY = at.Y;
        p.locZ = at.Z;
        p.velX = v.X;
        p.velY = v.Y;
        p.velZ = v.Z;
        const bool sent = s->SendReliable(N::ReliableKind::GarbageShot, &p, sizeof(p));
        if (sent) ++g_clientShots;
        else ++g_clientSendFailed;
        if (E::DestroyActor(o)) ++g_clientRemoved;
        UE_LOGI("garbage_gun_sync: CLIENT its garbage gun's clump at (%.0f, %.0f, %.0f) -- %s", at.X, at.Y, at.Z,
                sent ? "asked of the host" : "the send failed");
        break;
    }
    g_before.clear();
}

void ResetStats() {
    g_clientShots = g_clientRemoved = g_clientSendFailed = 0;
    g_hostMade = g_hostRefusedReach = g_hostRefusedGap = g_hostSpawnFailed = 0;
    g_lastMadeX = g_lastMadeY = g_lastMadeZ = 0.f;
}

}  // namespace

void Install(N::Session* session) {
    g_session.store(session, std::memory_order_release);
    g_before.clear();
    g_armed = false;
    for (uint64_t& t : g_shotAt) t = 0;
    ResetStats();
    if (g_watched) return;
    g_watched = true;
    if (!sg::WatchName(kRowGarbageShot, kTag, &OnShotPre, &OnShotPost))
        UE_LOGE("garbage_gun_sync: the watch on a garbage gun's use was refused -- a client's clump stays its own");
}

void OnGarbageShot(int senderSlot, const N::GarbageShotPayload& p) {
    N::Session* const s = SessionNow();
    if (!s || !s->running() || s->role() != N::Role::Host || senderSlot < 1 ||
        senderSlot >= static_cast<int>(N::kMaxPeers))
        return;
    if (Off()) return;
    const float f[] = {p.locX, p.locY, p.locZ, p.velX, p.velY, p.velZ};
    for (float x : f)
        if (!std::isfinite(x) || std::fabs(x) > N::kMaxCoord) return;
    coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(static_cast<uint8_t>(senderSlot));
    ue_wrap::FVector body{};
    const bool inReach = rp && rp->valid() && rp->HasPose() && E::TryGetActorLocation(rp->GetActor(), body) &&
                         (p.locX - body.X) * (p.locX - body.X) + (p.locY - body.Y) * (p.locY - body.Y) +
                                 (p.locZ - body.Z) * (p.locZ - body.Z) <= kReach * kReach;
    const uint64_t now = Now();
    if (!inReach || (g_shotAt[senderSlot] && now < g_shotAt[senderSlot] + kGapMs)) {
        if (inReach) ++g_hostRefusedGap;
        else ++g_hostRefusedReach;
        UE_LOGI("garbage_gun_sync: HOST refused slot %d's clump (%s)", senderSlot, inReach ? "too soon" : "not within reach");
        return;
    }
    g_shotAt[senderSlot] = now;
    void* const cls = ue_wrap::item_spawn::LoadedClass(kClump);
    const ue_wrap::FVector at{p.locX, p.locY, p.locZ};
    void* const a = cls ? E::BeginDeferredSpawn(cls, at, ue_wrap::FRotator{}) : nullptr;
    if (!a) {
        ++g_hostSpawnFailed;
        return;
    }
    // The gun's own spawn marks its clump convertible before it finishes.
    int32_t off = -1;
    uint8_t mask = 0;
    if (R::FindBoolProperty(R::ClassOf(a), L"canConvert", off, mask) && off >= 0) *(static_cast<uint8_t*>(a) + off) |= mask;
    if (!E::FinishDeferredSpawn(a, at, ue_wrap::FRotator{})) {
        ++g_hostSpawnFailed;
        return;
    }
    void* const root = E::RootComponentOf(a);
    const bool thrown = root && E::SetComponentLinearVelocity(root, p.velX, p.velY, p.velZ);
    ++g_hostMade;
    g_lastMadeX = at.X;
    g_lastMadeY = at.Y;
    g_lastMadeZ = at.Z;
    UE_LOGI("garbage_gun_sync: HOST made slot %d's clump at (%.0f, %.0f, %.0f) (thrown=%d)", senderSlot, p.locX, p.locY,
            p.locZ, thrown ? 1 : 0);
}

void OnDisconnect() {
    g_before.clear();
    g_armed = false;
    for (uint64_t& t : g_shotAt) t = 0;
    ResetStats();
}

DrillStats Stats() {
    DrillStats d;
    d.clientShots = g_clientShots;
    d.clientRemoved = g_clientRemoved;
    d.clientSendFailed = g_clientSendFailed;
    d.hostMade = g_hostMade;
    d.hostRefusedReach = g_hostRefusedReach;
    d.hostRefusedGap = g_hostRefusedGap;
    d.hostSpawnFailed = g_hostSpawnFailed;
    d.watchLive = sg::NameWatchLive(kRowGarbageShot, kTag);
    d.lastMadeX = g_lastMadeX;
    d.lastMadeY = g_lastMadeY;
    d.lastMadeZ = g_lastMadeZ;
    return d;
}

}  // namespace coop::garbage_gun_sync
