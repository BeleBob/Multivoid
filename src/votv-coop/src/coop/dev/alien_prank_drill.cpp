// coop/dev/alien_prank_drill.cpp -- see coop/dev/alien_prank_drill.h.

#include "coop/dev/alien_prank_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/alien_prank_sync.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace coop::dev::alien_prank_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace N  = coop::net;

constexpr const char* kHead    = "[ALIEN-PRANK-DRILL] ";
constexpr const char* kVerdict = "alien-prank";
constexpr const wchar_t* kHillClass = L"hillRollerSpawner_C";
constexpr const wchar_t* kJumpClass = L"alienJump_C";
constexpr const wchar_t* kHillPath  = L"/Game/objects/hillRollerSpawner.hillRollerSpawner_C";
constexpr const wchar_t* kJumpPath  = L"/Game/objects/alienJump.alienJump_C";
constexpr const wchar_t* kOverlapFn =
    L"BndEvt__hillRollerSpawner_Box_K2Node_ComponentBoundEvent_1_ComponentBeginOverlapSignature__DelegateSignature";
constexpr float kSpawnCm = 500.f;     // the host's spawners stand this far from it
constexpr float kNearCm  = 200.f;     // a client's copy is looked for this near the host's place
constexpr float kSameCm  = 50.f;      // a copy's place against the host's
constexpr float kTurnDeg = 5.f;       // a copy's turn against the host's
constexpr uint64_t kWaitMs   = 4000;  // a client's wait for the copies / for their end, from the host's event
constexpr uint64_t kBoundMs  = 240000;

enum class Arm : uint8_t { Off, Run, Join };
enum class Step : uint8_t { Arm, Spawned, Seen, Fired, Done };

Arm Mode() {
    static const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::alien_prank_drill);
    static const Arm a = v == "run" ? Arm::Run : v == "join" ? Arm::Join : Arm::Off;
    return a;
}
uint8_t TargetSlot() { return Mode() == Arm::Join ? 2 : 1; }
bool On() { return Mode() != Arm::Off; }

struct Pose {
    ue_wrap::FVector at{};
    ue_wrap::FRotator rot{};
};

Step g_step = Step::Arm;
uint64_t g_startedMs = 0;
uint64_t g_stepMs = 0;
void* g_actor[2] = {};       // HOST: the spawned hillRollerSpawner_C and alienJump_C
Pose g_expect[2] = {};       // HOST: their pose; CLIENT: the places the host's line named
bool g_placed = false;       // HOST: the placed line was said

uint64_t Now() { return ::GetTickCount64(); }
std::string W(const char* s) { return std::string(kHead) + s; }
std::string W(const std::string& s) { return std::string(kHead) + s; }
std::string Line(const char* tail) { return "c" + std::to_string(TargetSlot()) + " " + tail; }

float Dist(const ue_wrap::FVector& a, const ue_wrap::FVector& b) {
    const float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

float Turn(float a, float b) {
    float d = a - b;
    while (d > 180.f) d -= 360.f;
    while (d < -180.f) d += 360.f;
    return std::fabs(d);
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    g_step = Step::Done;
}

bool SpawnOne(const wchar_t* clsName, const wchar_t* path, const ue_wrap::FVector& at, const ue_wrap::FRotator& rot,
              void*& actor, Pose& pose) {
    void* cls = R::FindObject(clsName, L"BlueprintGeneratedClass");
    if (!cls) cls = ue_wrap::asset_load::LoadObjectByPath(path);
    if (!cls) return false;
    void* const a = E::BeginDeferredSpawn(cls, at, rot, 1);
    if (!a || !E::FinishDeferredSpawn(a, at, rot)) return false;
    if (!E::TryGetActorLocation(a, pose.at) || !E::TryGetActorRotation(a, pose.rot)) {
        E::DestroyActor(a);
        return false;
    }
    actor = a;
    return true;
}

bool CallOverlap(void* actor, void* other) {
    if (!actor || !R::IsLive(actor) || !other) return false;
    ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(actor), kOverlapFn));
    return f.valid() && f.Set<void*>(L"OtherActor", other) && ue_wrap::Call(actor, f);
}

struct Near {
    int count = 0;
    void* actor = nullptr;
    ue_wrap::FVector at{};
    ue_wrap::FRotator rot{};
};

Near LookNear(const wchar_t* cls, const ue_wrap::FVector& at, float within) {
    Near n;
    for (void* o : R::FindObjectsByClass(cls)) {
        if (!o || !R::IsLive(o) || R::NameStartsWith(R::NameOf(o), L"Default__")) continue;
        ue_wrap::FVector pos{};
        if (!E::TryGetActorLocation(o, pos)) continue;
        if (Dist(pos, at) > within) continue;
        ++n.count;
        if (!n.actor) {
            n.actor = o;
            n.at = pos;
            if (!E::TryGetActorRotation(o, n.rot)) n.actor = nullptr;
        }
    }
    return n;
}

bool HostSpawn() {
    void* const me = coop::players::Registry::Get().Local();
    ue_wrap::FVector meAt{};
    if (!me || !E::TryGetActorLocation(me, meAt)) return false;
    const ue_wrap::FVector hillAt{meAt.X + kSpawnCm, meAt.Y + 200.f, meAt.Z};
    const ue_wrap::FVector jumpAt{meAt.X - kSpawnCm, meAt.Y - 200.f, meAt.Z};
    if (!SpawnOne(kHillClass, kHillPath, hillAt, ue_wrap::FRotator{0.f, 30.f, 0.f}, g_actor[0], g_expect[0])) return false;
    if (!SpawnOne(kJumpClass, kJumpPath, jumpAt, ue_wrap::FRotator{0.f, -45.f, 0.f}, g_actor[1], g_expect[1])) {
        if (g_actor[0] && R::IsLive(g_actor[0])) E::DestroyActor(g_actor[0]);
        g_actor[0] = nullptr;
        return false;
    }
    UE_LOGI("%shost: spawned hillRollerSpawner_C and alienJump_C", kHead);
    return true;
}

bool GrabHostPose(Pose out[2]) {
    for (int i = 0; i < 2; ++i) {
        if (!g_actor[i] || !R::IsLive(g_actor[i])) return false;
        if (!E::TryGetActorLocation(g_actor[i], out[i].at) || !E::TryGetActorRotation(g_actor[i], out[i].rot)) return false;
    }
    return true;
}

void HostTick(N::Session* s) {
    if (g_step == Step::Done) return;
    if (Now() - g_startedMs > kBoundMs) return HostEnds(RV::Outcome::Invalid, "a wait ran past its bound");
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !coop::players::Registry::Get().Local()) return;
        if (!HostSpawn()) return HostEnds(RV::Outcome::Invalid, "the host's prank spawners could not be spawned");
        g_step = Step::Spawned;
        return;
    }
    case Step::Spawned: {
        if (!g_placed) {
            const bool targetReady = DC::SeenHas(W(Line("ready"))) ||
                                     (Mode() == Arm::Join && s->IsSlotWorldReady(TargetSlot()));
            if (!targetReady) return;
            char placed[192];
            std::snprintf(placed, sizeof(placed), "%shost placed %.1f %.1f %.1f %.1f %.1f %.1f", kHead,
                          g_expect[0].at.X, g_expect[0].at.Y, g_expect[0].at.Z,
                          g_expect[1].at.X, g_expect[1].at.Y, g_expect[1].at.Z);
            DC::Say(placed);
            g_placed = true;
            return;
        }
        std::string rest;
        if (!DC::SeenRestOf(W(Line("seen ")), &rest)) return;
        int nh = -1, nj = -1, called = 0;
        unsigned refused = 0;
        float hx = 0, hy = 0, hz = 0, hp = 0, hyaw = 0, hroll = 0;
        float jx = 0, jy = 0, jz = 0, jp = 0, jyaw = 0, jroll = 0;
        if (std::sscanf(rest.c_str(), "%d %d %f %f %f %f %f %f %f %f %f %f %f %f %d %u", &nh, &nj, &hx, &hy, &hz,
                        &hp, &hyaw, &hroll, &jx, &jy, &jz, &jp, &jyaw, &jroll, &called, &refused) != 16)
            return HostEnds(RV::Outcome::Invalid, "the client's seen line did not come whole");
        if (nh != 1 || nj != 1) {
            char why[384];
            std::snprintf(why, sizeof(why), "slot %d held %d hillRollerSpawner_C and %d alienJump_C copies near the host's places",
                          TargetSlot(), nh, nj);
            return HostEnds(RV::Outcome::Fail, why);
        }
        Pose live[2];
        if (!GrabHostPose(live))
            return HostEnds(RV::Outcome::Invalid, "the host's spawners went before their copies were judged");
        const float dh = Dist(ue_wrap::FVector{hx, hy, hz}, live[0].at);
        const float dj = Dist(ue_wrap::FVector{jx, jy, jz}, live[1].at);
        const float th = Turn(hyaw, live[0].rot.Yaw), tj = Turn(jyaw, live[1].rot.Yaw);
        const float ph = Turn(hp, live[0].rot.Pitch), pj = Turn(jp, live[1].rot.Pitch);
        const float rh = Turn(hroll, live[0].rot.Roll), rj = Turn(jroll, live[1].rot.Roll);
        char why[384];
        if (dh > kSameCm || dj > kSameCm || th > kTurnDeg || tj > kTurnDeg || ph > kTurnDeg || pj > kTurnDeg ||
            rh > kTurnDeg || rj > kTurnDeg) {
            std::snprintf(why, sizeof(why),
                          "slot %d's copies stand %.0f and %.0f cm from the host's (turn %.0f/%.0f/%.0f, %.0f/%.0f/%.0f)",
                          TargetSlot(), dh, dj, ph, th, rh, pj, tj, rj);
            return HostEnds(RV::Outcome::Fail, why);
        }
        if (!called)
            return HostEnds(RV::Outcome::Invalid, "the client's own overlap call could not be made");
        if (refused == 0)
            return HostEnds(RV::Outcome::Fail, "the client's own overlap call ran and was not refused");
        void* const me = coop::players::Registry::Get().Local();
        if (!CallOverlap(g_actor[0], me) || !CallOverlap(g_actor[1], me))
            return HostEnds(RV::Outcome::Invalid, "the host's overlap call could not be made");
        DC::Say(W("host fired"));
        g_step = Step::Fired;
        return;
    }
    case Step::Fired: {
        std::string rest;
        if (!DC::SeenRestOf(W(Line("gone ")), &rest)) return;
        int nh = -1, nj = -1;
        if (std::sscanf(rest.c_str(), "%d %d", &nh, &nj) != 2)
            return HostEnds(RV::Outcome::Invalid, "the client's gone line did not come whole");
        const bool ok = nh == 0 && nj == 0;
        char why[384];
        std::snprintf(why, sizeof(why),
                      "slot %d held both copies at the host's places and turns, refused its own overlap, and held %d hillRollerSpawner_C and %d alienJump_C after the host's fire",
                      TargetSlot(), nh, nj);
        return HostEnds(ok ? RV::Outcome::Pass : RV::Outcome::Fail, why);
    }
    default:
        return;
    }
}

bool ParseHostLine(float at[6]) {
    std::string rest;
    if (!DC::SeenRestOf(W("host placed "), &rest)) return false;
    return std::sscanf(rest.c_str(), "%f %f %f %f %f %f", &at[0], &at[1], &at[2], &at[3], &at[4], &at[5]) == 6;
}

void ClientTick(uint8_t slot) {
    if (g_step == Step::Done) return;
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        DC::Say(W(Line("ready")));
        g_step = Step::Spawned;
        g_stepMs = 0;
        return;
    case Step::Spawned: {
        float coords[6] = {};
        if (g_stepMs == 0) {
            if (!ParseHostLine(coords)) return;
            g_expect[0].at = ue_wrap::FVector{coords[0], coords[1], coords[2]};
            g_expect[1].at = ue_wrap::FVector{coords[3], coords[4], coords[5]};
            g_stepMs = Now();
            return;
        }
        const Near hill = LookNear(kHillClass, g_expect[0].at, kNearCm);
        const Near jump = LookNear(kJumpClass, g_expect[1].at, kNearCm);
        const bool present = hill.count == 1 && jump.count == 1 && hill.actor && jump.actor;
        if (!present && Now() - g_stepMs < kWaitMs) return;
        int called = 0;
        unsigned refused = 0;
        if (present) {
            const unsigned before = coop::alien_prank_sync::DevRefused();
            void* const me = coop::players::Registry::Get().Local();
            called = CallOverlap(hill.actor, me) ? 1 : 0;
            refused = coop::alien_prank_sync::DevRefused() - before;
        }
        char line[256];
        std::snprintf(line, sizeof(line),
                      "%s%d %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %d %u", W(Line("seen ")).c_str(),
                      hill.count, jump.count, hill.at.X, hill.at.Y, hill.at.Z, hill.rot.Pitch, hill.rot.Yaw, hill.rot.Roll,
                      jump.at.X, jump.at.Y, jump.at.Z, jump.rot.Pitch, jump.rot.Yaw, jump.rot.Roll, called, refused);
        DC::Say(line);
        UE_LOGI("%sclient %u: seen hill %d, jump %d, own overlap called %d refused %u", kHead, slot, hill.count, jump.count,
                called, refused);
        g_step = Step::Seen;
        g_stepMs = 0;
        return;
    }
    case Step::Seen:
        if (!DC::SeenHas(W("host fired"))) return;
        g_stepMs = Now();
        g_step = Step::Fired;
        return;
    case Step::Fired: {
        const Near hill = LookNear(kHillClass, g_expect[0].at, kNearCm);
        const Near jump = LookNear(kJumpClass, g_expect[1].at, kNearCm);
        if ((hill.count > 0 || jump.count > 0) && Now() - g_stepMs < kWaitMs) return;
        DC::Say(W(Line("gone ")) + std::to_string(hill.count) + " " + std::to_string(jump.count));
        UE_LOGI("%sclient %u: after the host's fire hill %d, jump %d", kHead, slot, hill.count, jump.count);
        g_step = Step::Done;
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(N::Session* session) {
    if (!On() || !session || !session->running() || !session->connected() || g_step == Step::Done) return;
    if (!g_startedMs) g_startedMs = Now();
    if (session->role() == N::Role::Host) HostTick(session);
    else if (coop::players::Registry::Get().LocalPeerId() == TargetSlot()) ClientTick(TargetSlot());
}

void OnDisconnect() {
    if (!On()) return;
    g_step = Step::Arm;
    g_startedMs = 0;
    g_stepMs = 0;
    g_actor[0] = g_actor[1] = nullptr;
    g_expect[0] = g_expect[1] = {};
    g_placed = false;
}

}  // namespace coop::dev::alien_prank_drill
