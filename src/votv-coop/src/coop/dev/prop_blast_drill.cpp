// coop/dev/prop_blast_drill.cpp -- see coop/dev/prop_blast_drill.h.

#include "coop/dev/prop_blast_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/props/prop_element_tracker.h"
#include "coop/props/prop_lifecycle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/explosion_sync.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cstdint>

namespace coop::dev::prop_blast_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace OI = ue_wrap::object_index;
namespace ES = coop::explosion_sync;
namespace RV = coop::rig_verdict;

constexpr const char* kTag = "prop_blast";
constexpr const wchar_t* kBarrelClass = L"prop_bombBarrel_C";
constexpr const wchar_t* kBarrelPath  = L"/Game/objects/prop_bombBarrel.prop_bombBarrel_C";
constexpr uint64_t kPollMs   = 250;
constexpr uint64_t kStageMs  = 60000;
constexpr uint64_t kBlastMs  = 15000;
constexpr float    kNearCm   = 1500.f;
constexpr float    kSpawnCm  = 200.f;
constexpr float    kSpawnLift = 20.f;

enum class Step : uint8_t { Stage, WaitBlast, Done };

struct Run {
    Step step = Step::Stage;
    uint64_t at = 0, nextLook = 0;
    ue_wrap::CachedObjRef barrel;   // HOST: the barrel it spawned
    ES::Counters base{};            // the counters before the client broke its mirror
    uint32_t eid = 0;               // HOST: the spawned barrel's element id
};
Run g_run;

bool On() {
    static const bool s = coop::config::ResolveFlag(::coop::config_registry::rows::prop_blast_drill);
    return s;
}

uint64_t Now() { return ::GetTickCount64(); }

void Finish(RV::Outcome outcome, const char* what) {
    RV::Say(kTag, outcome, "%s", what);
    UE_LOGI("[PROP-BLAST-DRILL] %s: %s",
            outcome == RV::Outcome::Pass ? "PASS" : outcome == RV::Outcome::Fail ? "FAIL" : "INVALID", what);
    g_run.step = Step::Done;
}

void NextStep(Step step) {
    g_run.step = step;
    g_run.at = Now();
}

void HostTick(coop::net::Session& s) {
    const uint64_t now = Now();
    switch (g_run.step) {
    case Step::Stage: {
        if (!s.IsSlotWorldReady(1)) {
            if (!g_run.at) g_run.at = now;
            else if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "slot 1 was never world-ready");
            return;
        }
        if (!g_run.at) g_run.at = now;
        if (void* barrel = g_run.barrel.Get()) {
            const auto eid = coop::prop_element_tracker::GetPropElementIdForActor(barrel);
            if (eid != coop::element::kInvalidId) {
                g_run.eid = static_cast<uint32_t>(eid);
                g_run.base = ES::GetCounters();
                UE_LOGI("[PROP-BLAST-DRILL] host: the bomb barrel stands (eid=%u) before slot 1's puppet", g_run.eid);
                NextStep(Step::WaitBlast);
                return;
            }
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "the barrel was never expressed to the clients");
            return;
        }
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        ue_wrap::FVector at{};
        if (!rp || !rp->valid() || !rp->GetActor() || !E::TryGetActorLocation(rp->GetActor(), at)) {
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "slot 1's puppet never stood");
            return;
        }
        void* cls = OI::ClassByName(kBarrelClass);
        if (!cls) cls = ue_wrap::asset_load::LoadObjectByPath(kBarrelPath);
        if (!cls) {
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "prop_bombBarrel_C is neither loaded nor loadable");
            return;
        }
        const ue_wrap::FVector fwd = E::GetActorForwardVector(rp->GetActor());
        const ue_wrap::FVector loc{at.X + fwd.X * kSpawnCm, at.Y + fwd.Y * kSpawnCm, at.Z + kSpawnLift};
        void* const barrel = E::SpawnActor(cls, loc);
        if (!barrel) {
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "the bomb barrel did not spawn");
            return;
        }
        g_run.barrel.Set(barrel);
        coop::prop_lifecycle::ExpressSpawnedProp(barrel);
        UE_LOGI("[PROP-BLAST-DRILL] host: spawned a bomb barrel before slot 1's puppet");
        return;
    }
    case Step::WaitBlast: {
        const ES::Counters c = ES::GetCounters();
        const uint32_t got = c.captured - g_run.base.captured;
        if (got > 1) return Finish(RV::Outcome::Fail, "more than one blast was captured");
        if (got == 1) return Finish(RV::Outcome::Pass, "the client's prop blast was captured once");
        if (now - g_run.at > kBlastMs) return Finish(RV::Outcome::Fail, "no blast was captured within the bound");
        return;
    }
    default:
        return;
    }
}

void* FindMirrorBarrel(const ue_wrap::FVector& from) {
    void* cls = OI::ClassByName(kBarrelClass);
    if (!cls) return nullptr;
    struct Pick {
        ue_wrap::FVector from;
        float bestD2;
        void* best;
    };
    Pick pick{from, kNearCm * kNearCm, nullptr};
    OI::ForEachInstance(
        cls,
        [](void* c, void* obj, int32_t) {
            auto* const p = static_cast<Pick*>(c);
            if (!obj || !R::IsLive(obj)) return;
            const coop::element::ElementId eid = coop::element::Registry::Get().EidForActor(obj);
            const coop::element::Element* const el =
                eid != coop::element::kInvalidId ? coop::element::Registry::Get().Get(eid) : nullptr;
            if (!el || !el->IsMirror() || el->GetType() != coop::element::ElementType::Prop) return;
            ue_wrap::FVector at{};
            if (!E::TryGetActorLocation(obj, at)) return;
            const float dx = at.X - p->from.X, dy = at.Y - p->from.Y, dz = at.Z - p->from.Z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < p->bestD2) {
                p->bestD2 = d2;
                p->best = obj;
            }
        },
        &pick);
    return pick.best;
}

bool BreakBarrel(void* barrel) {
    void* const fn = R::FindFunction(R::ClassOf(barrel), L"broken");
    return fn && R::CallFunction(barrel, fn, nullptr);
}

void ClientTick(coop::net::Session& s) {
    (void)s;
    const uint64_t now = Now();
    switch (g_run.step) {
    case Step::Stage: {
        if (!coop::net_pump::IsWorldSettled()) {
            if (!g_run.at) g_run.at = now;
            else if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "the client world was never settled");
            return;
        }
        if (!g_run.at) g_run.at = now;
        void* const local = coop::players::Registry::Get().Local();
        ue_wrap::FVector at{};
        if (!local || !E::TryGetActorLocation(local, at)) {
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "the local player's place did not read");
            return;
        }
        void* const barrel = FindMirrorBarrel(at);
        if (!barrel) {
            if (now - g_run.at > kStageMs) Finish(RV::Outcome::Invalid, "no mirror bomb barrel stood near the player");
            return;
        }
        g_run.base = ES::GetCounters();
        if (!BreakBarrel(barrel)) {
            Finish(RV::Outcome::Invalid, "the mirror barrel's broken() did not run");
            return;
        }
        UE_LOGI("[PROP-BLAST-DRILL] client: broke its mirror bomb barrel");
        NextStep(Step::WaitBlast);
        return;
    }
    case Step::WaitBlast: {
        const ES::Counters c = ES::GetCounters();
        if (c.dissolved > g_run.base.dissolved)
            return Finish(RV::Outcome::Fail, "the client dissolved its prop's blast with no request to the host");
        const uint32_t applied = (c.applied[0] - g_run.base.applied[0]) + (c.applied[1] - g_run.base.applied[1]) +
                                 (c.applied[2] - g_run.base.applied[2]);
        if (applied > 1) return Finish(RV::Outcome::Fail, "more than one blast was applied here");
        if (applied == 1) return Finish(RV::Outcome::Pass, "the host's blast was applied here once");
        if (now - g_run.at > kBlastMs) return Finish(RV::Outcome::Fail, "no blast from the host was applied within the bound");
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (!On() || !session || !session->connected()) return;
    const uint64_t now = Now();
    if (now < g_run.nextLook) return;
    g_run.nextLook = now + kPollMs;
    if (session->role() == coop::net::Role::Host) HostTick(*session);
    else if (session->role() == coop::net::Role::Client) ClientTick(*session);
}

void OnDisconnect() {
    if (void* b = g_run.barrel.Get()) E::DestroyActor(b);
    g_run = Run{};
}

}  // namespace coop::dev::prop_blast_drill
