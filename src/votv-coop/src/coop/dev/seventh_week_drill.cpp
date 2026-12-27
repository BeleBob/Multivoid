// coop/dev/seventh_week_drill.cpp -- see coop/dev/seventh_week_drill.h.

#include "coop/dev/seventh_week_drill.h"

#include "harness/autotest.h"  // IsClientRole
#include "harness/autotest/peer_signal.h"
#include "harness/session_runtime.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/creatures/firetank_sync.h"
#include "coop/creatures/gray_sync.h"
#include "coop/creatures/served_player.h"
#include "coop/net/session.h"
#include "coop/player/player_damage.h"
#include "coop/player/player_hit.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/event_cue_sync.h"
#include "coop/world/event_fire_sync.h"
#include "coop/world/world_actor_sync.h"

#include "ue_wrap/actors/vitals.h"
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
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace coop::dev::seventh_week_drill {
namespace {

namespace E  = ue_wrap::engine;
namespace PS = harness::autotest::peer_signal;
namespace R  = ue_wrap::reflection;
namespace RV = coop::rig_verdict;

constexpr const char* kTag        = "seventh_week";
constexpr int         kStepSec    = 120;
constexpr int         kEventSec   = 25;
constexpr int         kEventTries = 3;
constexpr int         kFiretankSec = 240;
constexpr int         kJudgeSec   = 30;
constexpr int         kGraySec    = 120;
constexpr int         kZapSec     = 60;
constexpr float       kAtCm       = 300.f;
constexpr const wchar_t* kSphereFn =
    L"BndEvt__grayTest_Sphere_K2Node_ComponentBoundEvent_0_ComponentBeginOverlapSignature__DelegateSignature";

bool Red() {
    static const bool s = coop::config::ResolveFlag(coop::config_registry::rows::seventh_week_off);
    return s;
}

template <class Fn>
void OnGT(Fn&& fn) {
    if (ue_wrap::game_thread::RunAndWait([&fn](std::atomic<int>& d) { fn(); d.store(1); }) != 1)
        UE_LOGE("seventh-week-drill: a game-thread task faulted -- what it was to read stays unread");
}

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

void* HostGray() {
    void* found[16];
    const int32_t n = ue_wrap::world_instances::Find(L"grayTest_C", found, 16);
    for (int32_t i = 0; i < n; ++i)
        if (found[i] && R::IsLive(found[i])) return found[i];
    return nullptr;
}

void* HostController() {
    void* found[2];
    const int32_t n = ue_wrap::world_instances::Find(L"grayEventController_C", found, 2);
    for (int32_t i = 0; i < n; ++i)
        if (found[i] && R::IsLive(found[i])) return found[i];
    return nullptr;
}

int ClientGrayCount() {
    void* found[16];
    const int32_t n = ue_wrap::world_instances::Find(L"grayTest_C", found, 16);
    int live = 0;
    for (int32_t i = 0; i < n; ++i)
        if (found[i] && R::IsLive(found[i])) ++live;
    return live;
}

void* ClientFiretankNear(float hx, float hy, float hz) {
    void* found[16];
    const int32_t n = ue_wrap::world_instances::Find(L"firetank_C", found, 16);
    for (int32_t i = 0; i < n; ++i) {
        void* const o = found[i];
        ue_wrap::FVector at{};
        if (!o || !R::IsLive(o) || !coop::world_actor_sync::IsMirroredActor(o) || !E::TryGetActorLocation(o, at)) continue;
        const float dx = at.X - hx, dy = at.Y - hy, dz = at.Z - hz;
        if (dx * dx + dy * dy + dz * dz <= kAtCm * kAtCm) return o;
    }
    return nullptr;
}

void* Field(void* obj, const wchar_t* name) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    if (off < 0) return nullptr;
    void* v = nullptr;
    std::memcpy(&v, static_cast<const uint8_t*>(obj) + off, sizeof(v));
    return v && R::IsLive(v) ? v : nullptr;
}

void* FlameOf(void* tank) {
    void* flame = Field(tank, L"flamethrowerComponent");
    if (flame && R::ClassNameOf(flame).find(L"ChildActorComponent") != std::wstring::npos)
        flame = Field(flame, L"ChildActor");
    return flame;
}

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

bool TouchGray(void* gray, void* puppet) {
    void* const fn = gray ? R::FindDispatchFunctionCached(R::ClassOf(gray), kSphereFn) : nullptr;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<void*>(L"OtherActor", puppet) && ue_wrap::Call(gray, f);
}

bool CallFlameActivate(void* flame, bool on) {
    void* const fn = flame ? R::FindDispatchFunctionCached(R::ClassOf(flame), L"Activate") : nullptr;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<bool>(L"bNewActive", on) && ue_wrap::Call(flame, f);
}

void HostEnd(RV::Outcome o, const std::string& why) {
    UE_LOGI("seventh-week-drill: host: %s", why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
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

    // ---- Grays at the transformer ----
    if (!coop::event_fire_sync::HostFire(coop::event_fire_sync::FireKind::RunEvent, L"graysforest", L"None")) {
        PS::Mark("grays", "none");
        HostEnd(RV::Outcome::Invalid, "the dev fire of graysforest was refused");
        return;
    }
    if (!WaitGT("the graysforest event's Grays and controller", kGraySec,
                [] { return HostGray() != nullptr && HostController() != nullptr; }, true)) {
        PS::Mark("grays", "none");
        HostEnd(RV::Outcome::Invalid, "the graysforest event made no Gray and controller on the host");
        return;
    }
    const bool served = WaitGT("the Grays' controller served slot 1", kZapSec, [] {
        void* const c = HostController();
        return c && coop::served_player::ServedSlot(c) == 1 && coop::gray_sync::DevWatchLive();
    }, true);
    const bool hostZapped = served && WaitGT("the graysforest event's ATV zap on the host", kZapSec, [] {
        return coop::gray_sync::DevZapped() == 1;
    }, true);
    if (!served || !hostZapped) {
        PS::Mark("grays", "none");
        HostEnd(RV::Outcome::Invalid, !served ? "the Grays' controller never served slot 1"
                                              : "the graysforest event never zapped the host's ATV");
        return;
    }
    PS::Mark("grays", "ok");

    std::string word;
    if (!PS::AwaitText("mirror", word, kJudgeSec + kStepSec)) return;
    const bool mirrorOk = word == "ok";

    PS::Mark("zapped", "1");
    if (!PS::AwaitText("zapres", word, kZapSec)) return;
    const bool zapOk = word == "ok";

    float healthBefore = -1.f;
    OnGT([&] { ue_wrap::vitals::Read(ue_wrap::vitals::Field::Health, &healthBefore); });
    bool touched = false;
    OnGT([&] {
        void* const gray = HostGray();
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        void* const puppet = rp && rp->valid() ? rp->GetActor() : nullptr;
        touched = gray && puppet && TouchGray(gray, puppet);
    });
    if (!touched) {
        PS::Mark("touch", "none");
        HostEnd(RV::Outcome::Invalid, "a Gray's sphere could not be run on the host");
        return;
    }
    PS::Mark("touch", "1");
    if (!PS::AwaitText("touchres", word, kJudgeSec + kStepSec)) return;
    const bool touchOk = word == "ok";
    ::Sleep(1000);
    float healthAfter = -1.f;
    OnGT([&] { ue_wrap::vitals::Read(ue_wrap::vitals::Field::Health, &healthAfter); });
    const bool hostUnhurt = healthBefore >= 0.f && healthAfter >= 0.f && healthAfter + 0.01f >= healthBefore;

    // ---- The Firetank and its flame ----
    bool tank = false;
    for (int attempt = 0; attempt < kEventTries && !tank; ++attempt) {
        if (!coop::event_fire_sync::HostFire(coop::event_fire_sync::FireKind::RunEvent, L"graystank", L"None")) break;
        tank = WaitGT("the graystank event's tank saucer", kEventSec, [] { return HostTank() != nullptr; }, true);
    }
    if (!tank) {
        PS::Mark("firetank", "none");
        HostEnd(RV::Outcome::Invalid, "the graystank event made no tank saucer on the host");
        return;
    }
    if (!DeployTank()) {
        PS::Mark("firetank", "none");
        HostEnd(RV::Outcome::Invalid, "the tank saucer could not be force-deployed on the host");
        return;
    }
    if (!WaitGT("the tank saucer's firetank", kFiretankSec, [] { return HostFiretank() != nullptr; }, true)) {
        PS::Mark("firetank", "none");
        HostEnd(RV::Outcome::Invalid, "the tank saucer's crate minted no firetank");
        return;
    }
    float fx = 0.f, fy = 0.f, fz = 0.f;
    bool readLoc = false;
    OnGT([&] {
        ue_wrap::FVector at{};
        void* const t = HostFiretank();
        readLoc = t && E::TryGetActorLocation(t, at);
        if (readLoc) { fx = at.X; fy = at.Y; fz = at.Z; }
    });
    if (!readLoc) {
        PS::Mark("firetank", "none");
        HostEnd(RV::Outcome::Invalid, "the host's firetank place could not be read");
        return;
    }
    char line[96];
    std::snprintf(line, sizeof line, "%.1f %.1f %.1f", fx, fy, fz);
    PS::Mark("firetank", line);
    if (!PS::AwaitText("tankres", word, kJudgeSec + kStepSec)) return;
    const bool tankOk = word == "ok";

    bool flameOk = false;
    OnGT([&] { flameOk = FlameOf(HostFiretank()) != nullptr; });
    if (!Red()) {
        if (!flameOk) {
            PS::Mark("flame_on", "none");
            HostEnd(RV::Outcome::Invalid, "the host's firetank holds no flame actor");
            return;
        }
        if (!WaitGT("the Firetank flame watch", kJudgeSec, [] { return coop::firetank_sync::DevWatchLive(); }, true)) {
            PS::Mark("flame_on", "none");
            HostEnd(RV::Outcome::Invalid, "the flamethrower watch never came up");
            return;
        }
    }

    const uint32_t sentBefore = coop::firetank_sync::DevSentCount();
    bool onCall = false;
    OnGT([&] { onCall = CallFlameActivate(FlameOf(HostFiretank()), true); });
    if (!onCall) {
        PS::Mark("flame_on", "none");
        HostEnd(RV::Outcome::Invalid, "the Firetank's flame Activate(true) did not run on the host");
        return;
    }
    PS::Mark("flame_on", "1");
    if (!PS::AwaitText("flame_on_res", word, kJudgeSec)) return;
    const bool flameOnOk = word == "ok" && coop::firetank_sync::DevSentCount() > sentBefore;

    bool offCall = false;
    OnGT([&] { offCall = CallFlameActivate(FlameOf(HostFiretank()), false); });
    if (!offCall) {
        PS::Mark("flame_off", "none");
        HostEnd(RV::Outcome::Invalid, "the Firetank's flame Activate(false) did not run on the host");
        return;
    }
    PS::Mark("flame_off", "1");
    if (!PS::AwaitText("flame_off_res", word, kJudgeSec)) return;
    const bool flameOffOk = word == "ok" && coop::firetank_sync::DevSentCount() >= sentBefore + 2;

    const uint32_t deliveredBefore = coop::player_damage::DeliveredCount();
    bool igniteSent = false;
    OnGT([&] {
        void* const flame = FlameOf(HostFiretank());
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        void* const puppet = rp && rp->valid() ? rp->GetActor() : nullptr;
        igniteSent = flame && puppet && coop::player_damage::DebugIgnitePuppet(flame, puppet, 20.f);
    });
    if (!igniteSent) {
        PS::Mark("ignite", "none");
        HostEnd(RV::Outcome::Invalid, "the flame's ignite could not be sent to the client");
        return;
    }
    PS::Mark("ignite", "1");
    if (!PS::AwaitText("ignite_res", word, kJudgeSec + kStepSec)) return;
    const bool igniteOk = word == "ok" && coop::player_damage::DeliveredCount() > deliveredBefore;

    const bool all = mirrorOk && zapOk && touchOk && hostUnhurt && tankOk && flameOnOk && flameOffOk && igniteOk;
    if (all) {
        HostEnd(RV::Outcome::Pass,
                "the client took the Gray mirror and its ATV zap, the Gray knock-down was the client's, the host stood, "
                "the Firetank's flame showed and its ignite reached the client");
    } else {
        char why[320];
        std::snprintf(why, sizeof why,
                      "mirror=%d zap=%d touch=%d host_unhurt=%d firetank=%d flame_on=%d flame_off=%d ignite=%d",
                      mirrorOk ? 1 : 0, zapOk ? 1 : 0, touchOk ? 1 : 0, hostUnhurt ? 1 : 0, tankOk ? 1 : 0,
                      flameOnOk ? 1 : 0, flameOffOk ? 1 : 0, igniteOk ? 1 : 0);
        HostEnd(RV::Outcome::Fail, why);
    }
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
    if (!PS::AwaitText("grays", word, kStepSec + kGraySec)) return;
    if (word != "ok") return;
    const bool mirror = WaitGT("the host's Gray copies", kJudgeSec, [] { return ClientGrayCount() > 0; }, true);
    PS::Mark("mirror", mirror ? "ok" : "no");
    if (!PS::AwaitText("zapped", word, kZapSec)) return;
    const bool zap = WaitGT("the host's zapped ATV", 15, [] { return coop::gray_sync::DevZapped() == 1; }, true);
    PS::Mark("zapres", zap ? "ok" : "no");
    if (!PS::AwaitText("touch", word, kJudgeSec + kStepSec)) return;
    if (word != "1") return;
    uint32_t appliedBefore = 0;
    OnGT([&] { appliedBefore = coop::player_hit::AppliedCount(); });
    const bool touch = WaitGT("the delivered knock-down", 20,
                              [&] { return coop::player_hit::AppliedCount() > appliedBefore; }, true);
    PS::Mark("touchres", touch ? "ok" : "no");
    uint32_t appliedAfterTouch = 0;
    OnGT([&] { appliedAfterTouch = coop::player_hit::AppliedCount(); });

    if (!PS::AwaitText("firetank", word, kFiretankSec + kStepSec)) return;
    if (word == "none") return;
    float hx = 0.f, hy = 0.f, hz = 0.f;
    if (std::sscanf(word.c_str(), "%f %f %f", &hx, &hy, &hz) != 3) {
        UE_LOGE("seventh-week-drill: CLIENT the host's firetank line did not parse");
        return;
    }
    const bool tank = WaitGT("the host's Firetank mirror", kJudgeSec,
                             [=] { return ClientFiretankNear(hx, hy, hz) != nullptr; }, true);
    PS::Mark("tankres", tank ? "ok" : "no");

    unsigned seenOnBefore = 0;
    uint32_t shownBefore = 0;
    OnGT([&] {
        seenOnBefore = coop::event_cue_sync::SeenOf(coop::firetank_sync::kCueFlameOn).count;
        shownBefore = coop::firetank_sync::DevShownCount();
    });
    if (!PS::AwaitText("flame_on", word, kJudgeSec)) return;
    if (word != "1") return;
    const bool flameOn = WaitGT("the host's flame on cue", 15, [=] {
        bool eff = false, loop = false;
        void* const t = ClientFiretankNear(hx, hy, hz);
        return t && coop::event_cue_sync::SeenOf(coop::firetank_sync::kCueFlameOn).count > seenOnBefore &&
               coop::firetank_sync::DevShownCount() > shownBefore &&
               coop::firetank_sync::DevFlameActive(t, eff, loop) && eff && loop;
    }, true);
    PS::Mark("flame_on_res", flameOn ? "ok" : "no");

    unsigned seenOffBefore = 0;
    uint32_t shownBeforeOff = 0;
    OnGT([&] {
        seenOffBefore = coop::event_cue_sync::SeenOf(coop::firetank_sync::kCueFlameOff).count;
        shownBeforeOff = coop::firetank_sync::DevShownCount();
    });
    if (!PS::AwaitText("flame_off", word, kJudgeSec)) return;
    if (word != "1") return;
    const bool flameOff = WaitGT("the host's flame off cue", 15, [=] {
        bool eff = true, loop = true;
        void* const t = ClientFiretankNear(hx, hy, hz);
        return t && coop::event_cue_sync::SeenOf(coop::firetank_sync::kCueFlameOff).count > seenOffBefore &&
               coop::firetank_sync::DevShownCount() > shownBeforeOff &&
               coop::firetank_sync::DevFlameActive(t, eff, loop) && !eff && !loop;
    }, true);
    PS::Mark("flame_off_res", flameOff ? "ok" : "no");

    if (!PS::AwaitText("ignite", word, kJudgeSec)) return;
    if (word != "1") return;
    const bool ignite = WaitGT("the delivered ignite", 20,
                               [&] { return coop::player_hit::AppliedCount() > appliedAfterTouch; }, true);
    PS::Mark("ignite_res", ignite ? "ok" : "no");
}

}  // namespace

DWORD WINAPI Thread(LPVOID /*arg*/) {
    if (!PS::Begin(kTag)) return 0;
    if (harness::autotest::IsClientRole()) RunClient();
    else RunHost();
    return 0;
}

}  // namespace coop::dev::seventh_week_drill
