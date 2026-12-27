// coop/dev/graystank_drill.cpp -- see coop/dev/graystank_drill.h.

#include "coop/dev/graystank_drill.h"

#include "harness/autotest.h"  // IsClientRole
#include "harness/autotest/peer_signal.h"
#include "harness/session_runtime.h"

#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/event_fire_sync.h"
#include "coop/world/world_actor_sync.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/game_thread.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <atomic>
#include <cstdio>
#include <string>

namespace coop::dev::graystank_drill {
namespace {

namespace E  = ue_wrap::engine;
namespace PS = harness::autotest::peer_signal;
namespace R  = ue_wrap::reflection;
namespace RV = coop::rig_verdict;

constexpr const char* kTag         = "graystank";
constexpr int         kStepSec     = 120;  // a bound on the other peer's step: INVALID only
constexpr int         kEventSec    = 25;   // one graystank fire to its tank saucer
constexpr int         kEventTries  = 3;    // fires tried before the event is judged to have made none
constexpr int         kCopySec     = 60;   // the client's wait for the host's tank saucer copy
constexpr int         kFiretankSec = 240;  // the tank saucer's crate, its fall and its opening
constexpr int         kJudgeSec    = 30;   // the mirror's arrival after the host's word
constexpr float       kAtCm        = 300.f;  // the client's mirror stands this near the host's firetank

template <class Fn>
void OnGT(Fn&& fn) {
    if (ue_wrap::game_thread::RunAndWait([&fn](std::atomic<int>& d) { fn(); d.store(1); }) != 1)
        UE_LOGE("graystank-drill: a game-thread task faulted -- what it was to read stays unread");
}

// Poll `pred` on the game thread every 100 ms for at most `seconds`. With `judged`, a miss is the caller's to judge.
template <class Pred>
bool WaitGT(const char* what, int seconds, Pred pred, bool judged = false) {
    return PS::WaitFor(what, seconds, [&] {
        bool ok = false;
        OnGT([&] { ok = pred(); });
        return ok;
    }, !judged);
}

void* FirstOf(const wchar_t* cls, bool mirror) {
    void* found[16];
    const int32_t n = ue_wrap::world_instances::Find(cls, found, 16);
    for (int32_t i = 0; i < n; ++i) {
        void* const o = found[i];
        if (!o || !R::IsLive(o)) continue;
        if (coop::world_actor_sync::IsMirroredActor(o) != mirror) continue;
        return o;
    }
    return nullptr;
}

void* HostTank() { return FirstOf(L"ufoDropper_tank_C", false); }
void* HostFiretank() { return FirstOf(L"firetank_C", false); }
void* ClientTank() { return FirstOf(L"ufoDropper_tank_C", true); }

int ReadHidden(void* obj) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!obj || !R::FindBoolProperty(R::ClassOf(obj), L"bHidden", off, mask) || off < 0) return -1;
    return (static_cast<const uint8_t*>(obj)[off] & mask) ? 1 : 0;
}

bool ClientTankShown() {
    void* const tank = ClientTank();
    return tank && ReadHidden(tank) == 0 && E::IsActorTickEnabled(tank);   // flyover_sync's deploy shows it and turns its tick on
}

bool ClientFiretankNear(float hx, float hy, float hz) {
    void* found[16];
    const int32_t n = ue_wrap::world_instances::Find(L"firetank_C", found, 16);
    for (int32_t i = 0; i < n; ++i) {
        void* const o = found[i];
        ue_wrap::FVector at{};
        if (!o || !R::IsLive(o) || !coop::world_actor_sync::IsMirroredActor(o) || !E::TryGetActorLocation(o, at)) continue;
        const float dx = at.X - hx, dy = at.Y - hy, dz = at.Z - hz;
        if (dx * dx + dy * dy + dz * dz <= kAtCm * kAtCm) return true;
    }
    return false;
}

// HOST: the tank saucer's own deploy, as its box's overlap or a debug one runs it.
bool DeployTank() {
    bool ran = false;
    OnGT([&] {
        void* const tank = HostTank();
        void* const fn = tank ? R::FindDispatchFunctionCached(R::ClassOf(tank), L"forceDeploy") : nullptr;
        ue_wrap::ParamFrame f(fn);
        ran = f.valid() && ue_wrap::Call(tank, f);
    });
    return ran;
}

void RunHost() {
    if (!WaitGT("the host's world settled and the object index caught up", 360, [] {
            return coop::players::Registry::Get().Local() && coop::host_world_settle::Settled() &&
                   ue_wrap::object_index::IsSeeded() && ue_wrap::object_index::Backlog() == 0;
        }))
        return;
    if (!PS::Await("client_ready", 480)) return;
    if (!WaitGT("the client's slot world-ready", kStepSec,
                [] { return harness::session_runtime::Session().IsSlotWorldReady(1); }))
        return;
    bool saucer = false;
    for (int attempt = 0; attempt < kEventTries && !saucer; ++attempt) {
        if (!coop::event_fire_sync::HostFire(coop::event_fire_sync::FireKind::RunEvent, L"graystank", L"None")) break;
        saucer = WaitGT("the graystank event's tank saucer", kEventSec, [] { return HostTank() != nullptr; }, true);
    }
    if (!saucer) {
        RV::Say(kTag, RV::Outcome::Invalid, "the graystank event made no tank saucer on the host");
        PS::Mark("saucer", "none");
        return;
    }
    PS::Mark("saucer", "ok");
    std::string copy;
    if (!PS::AwaitText("copy", copy, kCopySec + kStepSec)) return;
    if (copy != "ok") {
        UE_LOGI("graystank-drill: HOST the client has judged");
        return;
    }
    if (!DeployTank()) {
        RV::Say(kTag, RV::Outcome::Invalid, "the tank saucer could not be force-deployed on the host");
        PS::Mark("firetank", "none");
        return;
    }
    if (!WaitGT("the tank saucer's firetank", kFiretankSec, [] { return HostFiretank() != nullptr; }, true)) {
        RV::Say(kTag, RV::Outcome::Invalid, "the tank saucer's crate minted no firetank within %d s", kFiretankSec);
        PS::Mark("firetank", "none");
        return;
    }
    float x = 0.f, y = 0.f, z = 0.f;
    bool read = false;
    OnGT([&] {
        void* const tank = HostFiretank();
        ue_wrap::FVector at{};
        read = tank && E::TryGetActorLocation(tank, at);
        if (read) { x = at.X; y = at.Y; z = at.Z; }
    });
    if (!read) {
        RV::Say(kTag, RV::Outcome::Invalid, "the host's firetank place could not be read");
        PS::Mark("firetank", "none");
        return;
    }
    char line[96];
    std::snprintf(line, sizeof(line), "%.1f %.1f %.1f", x, y, z);
    PS::Mark("firetank", line);
    std::string seen;
    if (!PS::AwaitText("seen", seen, kJudgeSec + kStepSec)) return;
    if (seen == "ok")
        RV::Say(kTag, RV::Outcome::Pass, "the host's graystank tank saucer deployed on the client and its firetank stood at the host's place");
    else
        UE_LOGI("graystank-drill: HOST the client has judged");
}

void RunClient() {
    if (!WaitGT("this client's join complete", 480, [] {
            return harness::session_runtime::Session().connected() && coop::net_pump::HasAnnouncedWorldReady() &&
                   coop::join_progress::CurrentPhase() == coop::join_progress::Phase::Idle &&
                   coop::players::Registry::Get().Local() != nullptr;
        }))
        return;
    PS::Mark("client_ready");
    std::string word;
    if (!PS::AwaitText("saucer", word, kStepSec + kEventSec * kEventTries)) return;
    if (word != "ok") return;
    if (!WaitGT("the host's tank saucer copy", kCopySec, [] { return ClientTank() != nullptr; }, true)) {
        RV::Say(kTag, RV::Outcome::Fail, "the host's tank saucer did not reach this client");
        PS::Mark("copy", "-");
        return;
    }
    PS::Mark("copy", "ok");
    if (!PS::AwaitText("firetank", word, kFiretankSec + kStepSec)) return;
    if (word == "none") return;
    float hx = 0.f, hy = 0.f, hz = 0.f;
    if (std::sscanf(word.c_str(), "%f %f %f", &hx, &hy, &hz) != 3) {
        UE_LOGE("graystank-drill: CLIENT the host's firetank line did not parse");
        return;
    }
    if (!WaitGT("the tank saucer shown and its firetank mirrored", kJudgeSec, [=] {
            return ClientTankShown() && ClientFiretankNear(hx, hy, hz);
        }, true)) {
        bool shown = false, mirroredNear = false;
        OnGT([&] {
            shown = ClientTankShown();
            mirroredNear = ClientFiretankNear(hx, hy, hz);
        });
        RV::Say(kTag, RV::Outcome::Fail,
                "on this client the tank saucer was shown %d and the firetank's mirror stood near the host's (%.0f,%.0f,%.0f) %d",
                shown ? 1 : 0, hx, hy, hz, mirroredNear ? 1 : 0);
        PS::Mark("seen", "-");
        return;
    }
    PS::Mark("seen", "ok");
}

}  // namespace

DWORD WINAPI Thread(LPVOID /*arg*/) {
    if (!PS::Begin(kTag)) return 0;
    if (harness::autotest::IsClientRole()) RunClient();
    else RunHost();
    return 0;
}

}  // namespace coop::dev::graystank_drill
