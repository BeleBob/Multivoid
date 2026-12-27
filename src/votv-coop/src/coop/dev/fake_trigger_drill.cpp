// coop/dev/fake_trigger_drill.cpp -- see coop/dev/fake_trigger_drill.h.

#include "coop/dev/fake_trigger_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/director/director.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/desk/dish.h"
#include "ue_wrap/devices/serverbox.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

namespace coop::dev::fake_trigger_drill {
namespace {

namespace E  = ue_wrap::engine;
namespace R  = ue_wrap::reflection;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace SB = ue_wrap::serverbox;

constexpr const char* kVerdict = "faketrigger";
constexpr const char* kHead    = "[FAKETRIG-DRILL] ";
constexpr uint64_t kBodyMs     = 3000;     // at the trigger, until its body stands there on the host too
constexpr uint64_t kAnswerMs   = 4000;     // the ask, the host's break and its rows
constexpr uint64_t kBoundMs    = 240000;   // any wait; past it the run says INVALID
constexpr int kWalkS           = 150;

bool On() {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::fake_trigger_drill) == "run";
    return on;
}

enum class Step : uint8_t { Arm, Walk, Stand, Await, Answer, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
std::shared_ptr<coop::director::BackgroundWalk> g_walk;   // CLIENT
void*   g_trigger = nullptr;                                   // CLIENT: its own trigger
int32_t g_dish = -1;                                           // the trigger's dish index (HOST: the one slot 1 named)

void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
bool Expired() { return g_stepMs && ::GetTickCount64() - g_stepMs > kBoundMs; }
uint64_t Since() { return ::GetTickCount64() - g_stepMs; }

void* Field(void* obj, const wchar_t* name) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    void* v = nullptr;
    if (off >= 0) std::memcpy(&v, static_cast<const uint8_t*>(obj) + off, sizeof(v));
    return v && R::IsLive(v) ? v : nullptr;
}

int32_t DishIndex(void* dish) {
    const int32_t off = dish ? R::FindPropertyOffset(R::ClassOf(dish), L"index") : -1;
    int32_t v = -1;
    if (off >= 0) std::memcpy(&v, static_cast<const uint8_t*>(dish) + off, sizeof(v));
    return v;
}

// Every trigger_fakeLmaos_C instance is walked: the map holds more than one, handed out in no order the two peers
// share. The client picks its own trigger as the trigger of the smallest dish index (a tie broken by location). The
// trigger's dish is per player (the scare is each player's own): a rig run had the client's at dish 0 where the host's
// copy of the same level trigger named dish 19, so the client names its dish and the host arms that dish by index.
struct Pick {
    void*   trig = nullptr;
    int32_t dish = -1;
    ue_wrap::FVector at{};
};

bool LowerAt(const ue_wrap::FVector& a, const ue_wrap::FVector& b) {
    if (a.X != b.X) return a.X < b.X;
    if (a.Y != b.Y) return a.Y < b.Y;
    return a.Z < b.Z;
}

void PickVisit(void* ctx, void* obj) {
    auto* const p = static_cast<Pick*>(ctx);
    if (!obj || !R::IsLive(obj)) return;
    void* const dish = Field(obj, L"dish");
    const int32_t idx = DishIndex(dish);
    if (idx < 0) return;
    ue_wrap::FVector at{};
    if (!E::TryGetActorLocation(obj, at)) return;
    if (p->trig && (idx > p->dish || (idx == p->dish && !LowerAt(at, p->at)))) return;
    p->trig = obj;
    p->dish = idx;
    p->at = at;
}

Pick PickTrigger() {
    Pick p;
    ue_wrap::world_instances::ForEach(L"trigger_fakeLmaos_C", &PickVisit, &p);
    return p;
}

// The dish whose authored index is `index`, or null: the gamemode's dish list is index-sorted by that field, and the
// field is read back to tell a stale array position from the dish named.
void* DishOfIndex(int32_t index) {
    if (index < 0 || !ue_wrap::dish::EnsureResolved() || !ue_wrap::dish::EnsureServerResolved()) return nullptr;
    void* const byPos = ue_wrap::dish::DishByIndex(index);
    if (byPos && R::IsLive(byPos) && ue_wrap::dish::ReadIndex(byPos) == index) return byPos;
    const int32_t n = ue_wrap::dish::Count();
    for (int32_t i = 0; i < n; ++i) {
        void* const d = ue_wrap::dish::DishByIndex(i);
        if (d && R::IsLive(d) && ue_wrap::dish::ReadIndex(d) == index) return d;
    }
    return nullptr;
}

float Calibration(int32_t index) {
    ue_wrap::dish::DishCalibration rows[64];
    const int32_t n = ue_wrap::dish::ReadCalibrations(rows, 64);
    for (int32_t i = 0; i < n; ++i)
        if (rows[i].index == index) return rows[i].value;
    return -1.f;
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void HostTick(coop::net::Session* s) {
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(std::string(kHead) + "c1 ready")) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never got ready");
            return;
        }
        std::string rest;
        const int32_t dish = DC::SeenRestOf(std::string(kHead) + "c1 ready dish ", &rest) ? std::atoi(rest.c_str()) : -1;
        void* const server = Field(DishOfIndex(dish), L"server");
        if (!server) return HostEnds(RV::Outcome::Invalid, "slot 1's trigger named no dish the host has a server for");
        g_dish = dish;
        if (SB::ReadIsBroken(server)) SB::CallFix(server);
        if (Calibration(g_dish) == 0.f) ue_wrap::dish::WriteCalibration(g_dish, 0.5f);
        UE_LOGI("%shost: dish %d's server fixed (%d), calibration %.2f", kHead, g_dish, SB::ReadIsBroken(server) ? 0 : 1,
                Calibration(g_dish));
        DC::Say(std::string(kHead) + "host armed dish " + std::to_string(g_dish));
        Next(Step::Await);
        return;
    }
    case Step::Await:
        if (DC::SeenHas(std::string(kHead) + "c1 walk failed")) return HostEnds(RV::Outcome::Invalid, "slot 1 never reached the trigger");
        if (DC::SeenHas(std::string(kHead) + "c1 ran")) { Next(Step::Answer); return; }
        if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never ran the trigger");
        return;
    case Step::Answer: {
        if (Since() < kAnswerMs) return;
        void* const server = Field(DishOfIndex(g_dish), L"server");
        const bool broken = server && SB::ReadIsBroken(server);
        const float cal = Calibration(g_dish);
        return HostEnds(broken && cal == 0.f ? RV::Outcome::Pass : RV::Outcome::Fail,
                        "dish " + std::to_string(g_dish) + ": the host's server broken=" + std::to_string(broken ? 1 : 0) +
                            ", calibration " + std::to_string(cal));
    }
    default:
        return;
    }
}

void ClientTick(uint8_t me) {
    if (me != 1) return;
    switch (g_step) {
    case Step::Arm: {
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        const Pick p = PickTrigger();
        if (!p.trig) {
            DC::Say(std::string(kHead) + "c1 ready no trigger");
            Next(Step::Done);
            return;
        }
        g_trigger = p.trig;
        g_dish = p.dish;
        DC::Say(std::string(kHead) + "c1 ready dish " + std::to_string(p.dish));
        Next(Step::Walk);
        return;
    }
    case Step::Walk: {
        if (!g_walk) {
            if (!DC::SeenHas(std::string(kHead) + "host armed")) return;
            ue_wrap::FVector at{};
            if (!g_trigger || !E::TryGetActorLocation(g_trigger, at)) {
                DC::Say(std::string(kHead) + "c1 walk failed");
                Next(Step::Done);
                return;
            }
            g_walk = coop::director::StartBackgroundWalk(at, 300.f, kWalkS);
            UE_LOGI("%sclient: walking to dish %d's trigger at (%.0f, %.0f, %.0f)", kHead, g_dish, at.X, at.Y, at.Z);
            return;
        }
        const int st = g_walk->state.load();
        if (st == 0) return;
        if (st != 1) {
            DC::Say(std::string(kHead) + "c1 walk failed");
            Next(Step::Done);
            return;
        }
        Next(Step::Stand);
        return;
    }
    case Step::Stand: {
        if (Since() < kBodyMs) return;
        void* const trig = g_trigger;
        ue_wrap::ParamFrame f(trig ? R::FindDispatchFunctionCached(R::ClassOf(trig), L"runTrigger") : nullptr);
        const bool ran = f.valid() && f.Set<void*>(L"owner", coop::players::Registry::Get().Local()) &&
                         f.Set<int32_t>(L"index", 0) && ue_wrap::Call(trig, f);
        UE_LOGI("%sclient: the trigger's runTrigger (ran=%d)", kHead, ran ? 1 : 0);
        DC::Say(std::string(kHead) + (ran ? "c1 ran" : "c1 walk failed"));
        Next(Step::Done);
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = ::GetTickCount64();   // the first step's bound starts at the first connected tick
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick(coop::players::Registry::Get().LocalPeerId());
}

void OnDisconnect() {
    if (!On()) return;
    if (g_walk) coop::director::CancelBackgroundWalk(*g_walk);
    g_walk.reset();
    g_step = Step::Arm;
    g_stepMs = 0;
    g_trigger = nullptr;
    g_dish = -1;
}

}  // namespace coop::dev::fake_trigger_drill
