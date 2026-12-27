// coop/dev/dreambase_drill.cpp -- see coop/dev/dreambase_drill.h.

#include "coop/dev/dreambase_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/event_fire_sync.h"

#include "ue_wrap/core/log.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace coop::dev::dreambase_drill {
namespace {

namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace E  = ue_wrap::engine;
namespace WI = ue_wrap::world_instances;
using ue_wrap::FVector;

constexpr const char* kVerdict = "dreambase";
constexpr const char* kHead    = "[DREAMBASE-DRILL] ";
constexpr const wchar_t* kDreamClass = L"dreamer_dreambase_C";
constexpr int kMaxMarkers  = 16;
constexpr float kMatchCm   = 200.f;      // the client's marker stands at the host's place (rounding allowed)
constexpr uint64_t kSettleMs = 4000;     // the host's word to the client's read
constexpr uint64_t kSpawnMs  = 20000;    // the host's event to its marker
constexpr uint64_t kBoundMs  = 300000;   // any wait; past it the run says INVALID

enum class Mode : uint8_t { Off, Run, Two };
Mode GetMode() {
    static const Mode m = [] {
        const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::dreambase_drill);
        return v == "run" ? Mode::Run : v == "two" ? Mode::Two : Mode::Off;
    }();
    return m;
}
bool On() { return GetMode() != Mode::Off; }
bool ThreePeers() { return GetMode() == Mode::Run; }

enum class Step : uint8_t { Arm, Fire, Wait, Join, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
void* g_before[kMaxMarkers] = {};
int g_nBefore = 0;
FVector g_at{};
bool g_liveOk = false;
std::string g_said;

std::string W(const char* s) { return std::string(kHead) + s; }
void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
bool Heard(const std::string& s) { return DC::SeenHas(W(s.c_str())); }

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void Snap() {
    g_nBefore = WI::Find(kDreamClass, g_before, kMaxMarkers);
}

bool InBefore(void* obj) {
    for (int i = 0; i < g_nBefore; ++i)
        if (g_before[i] == obj) return true;
    return false;
}

// A live marker of kDreamClass, optionally one not present at the snapshot, and its place.
bool Marker(FVector& at, bool newOnly) {
    void* found[kMaxMarkers];
    const int n = WI::Find(kDreamClass, found, kMaxMarkers);
    for (int i = 0; i < n; ++i) {
        if (!found[i] || (newOnly && InBefore(found[i]))) continue;
        if (E::TryGetActorLocation(found[i], at)) return true;
    }
    return false;
}

bool SamePlace(const FVector& a, int x, int y, int z) {
    const float dx = a.X - static_cast<float>(x), dy = a.Y - static_cast<float>(y), dz = a.Z - static_cast<float>(z);
    return dx * dx + dy * dy + dz * dz <= kMatchCm * kMatchCm;
}

std::string Place(const FVector& at) {
    return "(" + std::to_string(static_cast<int>(std::lround(at.X))) + "," +
           std::to_string(static_cast<int>(std::lround(at.Y))) + "," +
           std::to_string(static_cast<int>(std::lround(at.Z))) + ")";
}

// The ints of a line the peer said after `head`; false when it did not come whole.
bool Said(const std::string& head, int* v, int n) {
    std::string s;
    if (!DC::SeenRestOf(W(head.c_str()), &s)) return false;
    const char* p = s.c_str();
    for (int i = 0; i < n; ++i) {
        int used = 0;
        if (std::sscanf(p, "%d%n", &v[i], &used) != 1) return false;
        p += used;
    }
    return true;
}

bool JudgeLine(const char* head, const char* leg, const FVector& at, bool& ok) {
    int v[4] = {};
    if (!Said(head, v, 4)) return false;
    if (v[0] != 1) {
        ok = false;
        g_said += std::string(leg) + " showed no marker; ";
        return true;
    }
    ok = SamePlace(at, v[1], v[2], v[3]);
    g_said += std::string(leg) + " showed a marker at (" + std::to_string(v[1]) + "," + std::to_string(v[2]) + "," +
              std::to_string(v[3]) + ")" + (ok ? " at the host's place; " : " NOT at the host's place; ");
    return true;
}

void HostTick(coop::net::Session* s) {
    switch (g_step) {
    case Step::Arm:
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !Heard("c1 ready")) return;
        Snap();
        if (!coop::event_fire_sync::HostFire(coop::event_fire_sync::FireKind::RunEvent, L"dreambase", L"None"))
            return HostEnds(RV::Outcome::Invalid, "the host's dreambase event was refused");
        Next(Step::Fire);
        return;
    case Step::Fire:
        if (!Marker(g_at, true)) {
            if (InStep() > kSpawnMs) HostEnds(RV::Outcome::Invalid, "the host's event made no dreamer_dreambase_C");
            return;
        }
        UE_LOGI("%shost: dreamer_dreambase_C appeared at %s", kHead, Place(g_at).c_str());
        DC::Say(W("host fired"));
        Next(Step::Wait);
        return;
    case Step::Wait: {
        bool ok = false;
        if (!JudgeLine("c1 seen ", "slot 1", g_at, ok)) return;
        g_liveOk = ok;
        if (!ThreePeers()) return HostEnds(ok ? RV::Outcome::Pass : RV::Outcome::Fail, g_said);
        if (!ok) return HostEnds(RV::Outcome::Fail, g_said);
        Next(Step::Join);
        return;
    }
    case Step::Join: {
        bool ok = false;
        if (!JudgeLine("c2 join ", "the joiner", g_at, ok)) return;
        HostEnds(g_liveOk && ok ? RV::Outcome::Pass : RV::Outcome::Fail, g_said);
        return;
    }
    default:
        return;
    }
}

void ClientTick(uint8_t me) {
    if (me == 2) {
        if (!ThreePeers()) return;
        if (g_step == Step::Arm) {
            if (!coop::net_pump::HasAnnouncedWorldReady()) return;
            Next(Step::Wait);
            return;
        }
        if (g_step != Step::Wait || InStep() < kSettleMs) return;
        FVector at{};
        const bool have = Marker(at, false);
        UE_LOGI("%sclient: joiner marker %d", kHead, have ? 1 : 0);
        DC::Say(W("c2 join ") + (have ? "1 " + std::to_string(static_cast<int>(std::lround(at.X))) + " " +
                                          std::to_string(static_cast<int>(std::lround(at.Y))) + " " +
                                          std::to_string(static_cast<int>(std::lround(at.Z)))
                                : std::string("0 0 0 0")));
        Next(Step::Done);
        return;
    }
    if (me != 1) return;
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        Snap();
        DC::Say(W("c1 ready"));
        Next(Step::Wait);
        return;
    case Step::Wait:
        if (!Heard("host fired")) return;
        Next(Step::Fire);
        return;
    case Step::Fire: {
        if (InStep() < kSettleMs) return;
        FVector at{};
        const bool have = Marker(at, true);
        UE_LOGI("%sclient: marker %d", kHead, have ? 1 : 0);
        DC::Say(W("c1 seen ") + (have ? "1 " + std::to_string(static_cast<int>(std::lround(at.X))) + " " +
                                          std::to_string(static_cast<int>(std::lround(at.Y))) + " " +
                                          std::to_string(static_cast<int>(std::lround(at.Z)))
                                : std::string("0 0 0 0")));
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
        if (InStep() > kBoundMs) return HostEnds(RV::Outcome::Invalid, "a wait ran past its bound");
        if (coop::host_world_settle::Settled()) HostTick(s);
    } else if (s->connected() && coop::net_pump::HasAnnouncedWorldReady()) {
        ClientTick(coop::players::Registry::Get().LocalPeerId());
    }
}

void OnDisconnect() {
    if (!On()) return;
    g_step = Step::Arm;
    g_stepMs = 0;
    g_nBefore = 0;
    g_liveOk = false;
    g_said.clear();
}

}  // namespace coop::dev::dreambase_drill
