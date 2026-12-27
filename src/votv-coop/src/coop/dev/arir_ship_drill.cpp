// coop/dev/arir_ship_drill.cpp -- see coop/dev/arir_ship_drill.h.

#include "coop/dev/arir_ship_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/arir_ship_sync.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace coop::dev::arir_ship_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;

constexpr const char* kVerdict = "arir_ship";
constexpr const char* kHead    = "[ARIRSHIP] ";
constexpr const wchar_t* kShipClass    = L"arirShip_C";
constexpr const wchar_t* kTriggerClass = L"trigger_eventt_arirShip_C";
constexpr const wchar_t* kAppearClass  = L"arirShipAppear_C";
constexpr float kPlaceTolCm = 300.f;    // the mirror stands at the host's place
constexpr float kYawTolDeg  = 15.f;     // and turns as the host's does
constexpr uint64_t kShipMs  = 10000;    // the host's trigger spawns the ship within this
constexpr uint64_t kReportMs = 20000;   // slot 1's report after the host's word
constexpr uint64_t kBoundMs  = 120000;  // any wait; past it, INVALID
constexpr int kMaxShips = 8;

enum class Step : uint8_t { Arm, WaitShip, Seen, Observe, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
uint64_t g_fromMs = 0;        // CLIENT: when the host's word came
void* g_base[kMaxShips];      // ships standing before the drill
int g_baseN = 0;
uint32_t g_baseReplays = 0;   // CLIENT: the counters before the drill
uint32_t g_baseRan = 0;
float g_hostPlace[4] = {};    // CLIENT: the host's ship place and yaw
bool g_haveHost = false;
bool g_shipSeen = false;      // CLIENT: a new ship stood in this world
float g_shipPlace[4] = {};    // CLIENT: its place and yaw

bool On() {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::arir_ship_drill) == "run";
    return on;
}
void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); g_fromMs = 0; }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

bool Live(void* o) { return o && R::IsLive(o) && !R::NameStartsWith(R::NameOf(o), L"Default__"); }

void* FirstOf(const wchar_t* cls) {
    for (void* o : R::FindObjectsByClass(cls))
        if (Live(o)) return o;
    return nullptr;
}

void Ships(void** out, int& n) {
    n = 0;
    for (void* o : R::FindObjectsByClass(kShipClass))
        if (Live(o) && n < kMaxShips) out[n++] = o;
}

bool IsBase(void* o) {
    for (int i = 0; i < g_baseN; ++i)
        if (g_base[i] == o) return true;
    return false;
}

void* NewShip() {
    for (void* o : R::FindObjectsByClass(kShipClass))
        if (Live(o) && !IsBase(o)) return o;
    return nullptr;
}

bool ReadPlace(void* actor, float* out) {   // x, y, z, yaw
    ue_wrap::FVector at{};
    ue_wrap::FRotator rot{};
    if (!actor || !E::TryGetActorLocation(actor, at) || !E::TryGetActorRotation(actor, rot)) return false;
    out[0] = at.X; out[1] = at.Y; out[2] = at.Z; out[3] = rot.Yaw;
    return true;
}

float Dist3(const float* a, const float* b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

float YawApart(float a, float b) {
    const float d = std::fmod(std::fabs(a - b), 360.f);
    return d > 180.f ? 360.f - d : d;
}

bool Fire(void* obj) {
    void* const fn = obj ? R::FindDispatchFunctionCached(R::ClassOf(obj), L"runTrigger") : nullptr;
    ue_wrap::ParamFrame f(fn);
    return obj && fn && f.valid() && ue_wrap::Call(obj, f);
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void HostTick(coop::net::Session* s) {
    if (InStep() > kBoundMs) return HostEnds(RV::Outcome::Invalid, "the drill's wait ran out");
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) return;
        void* const trigger = FirstOf(kTriggerClass);
        void* const appear = FirstOf(kAppearClass);
        if (!trigger) return HostEnds(RV::Outcome::Invalid, "no trigger_eventt_arirShip_C in this world");
        if (!appear) return HostEnds(RV::Outcome::Invalid, "no arirShipAppear_C in this world");
        g_baseN = 0;
        Ships(g_base, g_baseN);
        const bool shipRan = Fire(trigger);
        const bool appearRan = Fire(appear);
        UE_LOGI("%shost: trigger_eventt_arirShip_C ran=%d, arirShipAppear_C ran=%d", kHead,
                shipRan ? 1 : 0, appearRan ? 1 : 0);
        if (!shipRan) return HostEnds(RV::Outcome::Invalid, "trigger_eventt_arirShip_C::runTrigger could not be called");
        if (!appearRan) return HostEnds(RV::Outcome::Invalid, "arirShipAppear_C::runTrigger could not be called");
        Next(Step::WaitShip);
        return;
    }
    case Step::WaitShip: {
        void* const ship = NewShip();
        if (!ship) {
            if (InStep() > kShipMs) return HostEnds(RV::Outcome::Invalid, "the story trigger spawned no arirShip_C");
            return;
        }
        float p[4] = {};
        if (!ReadPlace(ship, p)) return;   // not placed yet, read again
        char buf[96];
        std::snprintf(buf, sizeof buf, "host %.1f %.1f %.1f %.1f", p[0], p[1], p[2], p[3]);
        DC::Say(W(buf));
        UE_LOGI("%shost: arirShip_C at (%.0f,%.0f,%.0f) yaw %.0f -- slot 1 told to look", kHead, p[0], p[1], p[2], p[3]);
        Next(Step::Seen);
        return;
    }
    case Step::Seen: {
        std::string rest;
        if (!DC::SeenRestOf(W("c1 seen "), &rest)) {
            if (InStep() > kReportMs) return HostEnds(RV::Outcome::Invalid, "slot 1 never reported");
            return;
        }
        char ship[16] = "", yaw[16] = "";
        int replay = 0, ran = 0;
        if (std::sscanf(rest.c_str(), "ship=%15s yaw=%15s replay=%d ran=%d", ship, yaw, &replay, &ran) != 4)
            return HostEnds(RV::Outcome::Invalid, "slot 1 said '" + rest + "'");
        const bool shipOk = std::string(ship) != "none" && std::string(yaw) != "none" &&
                            std::atof(ship) <= kPlaceTolCm && std::atof(yaw) <= kYawTolDeg;
        const bool replayOk = replay >= 1 && ran >= 1;
        if (!shipOk) return HostEnds(RV::Outcome::Fail, "slot 1 saw no ship at the host's place and turn (" + rest + ")");
        if (!replayOk) return HostEnds(RV::Outcome::Fail, "slot 1 did not replay arirShipAppear_C::runTrigger (" + rest + ")");
        return HostEnds(RV::Outcome::Pass, "slot 1 saw the ship and replayed the arrival cue (" + rest + ")");
    }
    default:
        return;
    }
}

void ClientReport() {
    char buf[160];
    const uint32_t replays = coop::arir_ship_sync::DevReplays() - g_baseReplays;
    const uint32_t ran = coop::arir_ship_sync::DevReplayRan() - g_baseRan;
    if (!g_shipSeen || !g_haveHost) {
        std::snprintf(buf, sizeof buf, "ship=none yaw=none replay=%u ran=%u", replays, ran);
    } else {
        std::snprintf(buf, sizeof buf, "ship=%.0f yaw=%.0f replay=%u ran=%u",
                      Dist3(g_shipPlace, g_hostPlace), YawApart(g_shipPlace[3], g_hostPlace[3]), replays, ran);
    }
    DC::Say(kHead + std::string("c1 seen ") + buf);
    UE_LOGI("%sclient: %s", kHead, buf);
    Next(Step::Done);
}

void ClientTick() {
    if (InStep() > kBoundMs) return Next(Step::Done);
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        if (coop::players::Registry::Get().LocalPeerId() != 1) return Next(Step::Done);
        g_baseN = 0;
        Ships(g_base, g_baseN);
        g_baseReplays = coop::arir_ship_sync::DevReplays();
        g_baseRan = coop::arir_ship_sync::DevReplayRan();
        DC::Say(W("c1 ready"));
        Next(Step::Observe);
        return;
    case Step::Observe: {
        if (!g_shipSeen) {
            void* const ship = NewShip();
            if (ship && ReadPlace(ship, g_shipPlace)) {
                g_shipSeen = true;
                UE_LOGI("%sclient: a new arirShip_C at (%.0f,%.0f,%.0f) yaw %.0f", kHead,
                        g_shipPlace[0], g_shipPlace[1], g_shipPlace[2], g_shipPlace[3]);
            }
        }
        if (!g_haveHost) {
            std::string rest;
            if (DC::SeenRestOf(W("host "), &rest) &&
                std::sscanf(rest.c_str(), "%f %f %f %f", &g_hostPlace[0], &g_hostPlace[1],
                            &g_hostPlace[2], &g_hostPlace[3]) == 4) {
                g_haveHost = true;
                g_fromMs = ::GetTickCount64();
                UE_LOGI("%sclient: the host's ship at (%.0f,%.0f,%.0f) yaw %.0f", kHead,
                        g_hostPlace[0], g_hostPlace[1], g_hostPlace[2], g_hostPlace[3]);
            }
        }
        if (!g_haveHost) return;
        const uint32_t replays = coop::arir_ship_sync::DevReplays() - g_baseReplays;
        const uint32_t ran = coop::arir_ship_sync::DevReplayRan() - g_baseRan;
        if (g_shipSeen && replays >= 1 && ran >= 1) return ClientReport();
        if (g_fromMs && ::GetTickCount64() - g_fromMs > kShipMs) return ClientReport();
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = ::GetTickCount64();
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick();
}

void OnDisconnect() {
    if (!On()) return;
    Next(Step::Arm);
    g_stepMs = 0;
    g_baseN = 0;
    g_haveHost = false;
    g_shipSeen = false;
    g_fromMs = 0;
}

}  // namespace coop::dev::arir_ship_drill
