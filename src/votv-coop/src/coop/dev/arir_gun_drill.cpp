// coop/dev/arir_gun_drill.cpp -- see coop/dev/arir_gun_drill.h.

#include "coop/dev/arir_gun_drill.h"

#include "harness/autotest.h"  // IsClientRole
#include "harness/autotest/peer_signal.h"
#include "harness/session_runtime.h"

#include "coop/dev/drill_hand.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "coop/props/arir_gun_sync.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/game_thread.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/facts/function_row.h"

#include <atomic>
#include <cstring>
#include <string>

namespace coop::dev::arir_gun_drill {
namespace {

namespace PS = harness::autotest::peer_signal;
namespace R  = ue_wrap::reflection;
namespace RV = coop::rig_verdict;
namespace sg = ue_wrap::script_gate;

constexpr const char* kTag      = "arir-gun";
constexpr int         kStepSec  = 120;  // a bound on the other peer's step: INVALID only
constexpr int         kJudgeSec = 20;   // the other machine's copy to catch up, then it is judged
constexpr int         kShots    = 3;    // the shots slot 1 fires and the host's copy must fire too
constexpr const wchar_t* kItem  = L"arirGun";
constexpr const wchar_t* kClass = L"prop_arirGun_C";

UE_FACT_FN(kRowDrillShot, "dev.arir_gun_drill", L"arirGun_shoot_C", L"ReceiveBeginPlay", Declared);
constexpr int kTagDrillShot = 0x41524401;   // 'ARD' + 1
std::atomic<void*> g_hostGun{nullptr};
std::atomic<uint32_t> g_hostShots{0};

template <class Fn>
void OnGT(Fn&& fn) {
    if (ue_wrap::game_thread::RunAndWait([&fn](std::atomic<int>& d) { fn(); d.store(1); }) != 1)
        UE_LOGE("arir-gun-drill: a game-thread task faulted -- what it was to read stays unread");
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

bool IsGun(void* o) {
    if (!o || !R::IsLive(o)) return false;
    for (void* c = R::ClassOf(o); c; c = R::SuperStructOf(c))
        if (R::NameEquals(R::NameOf(c), kClass)) return true;
    return false;
}

int ReadOpened(void* gun) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!gun || !R::FindBoolProperty(R::ClassOf(gun), L"opened", off, mask) || off < 0) return -1;
    return (static_cast<const uint8_t*>(gun)[off] & mask) ? 1 : 0;
}

bool SetReloadZero(void* gun) {
    const int32_t off = gun ? R::FindPropertyOffset(R::ClassOf(gun), L"reload") : -1;
    if (off < 0) return false;
    *reinterpret_cast<float*>(static_cast<uint8_t*>(gun) + off) = 0.f;
    return true;
}

bool CallAction4(void* gun, void* player) {
    void* const fn = gun ? R::FindDispatchFunctionCached(R::ClassOf(gun), L"actionOptionIndex") : nullptr;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<void*>(L"player", player) && f.Set<uint8_t>(L"action", 4) && ue_wrap::Call(gun, f);
}

bool CallLmb(void* gun, void* player) {
    void* const fn = gun ? R::FindDispatchFunctionCached(R::ClassOf(gun), L"playerHandUse_LMB") : nullptr;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<void*>(L"player", player) && ue_wrap::Call(gun, f);
}

void* HostGun() { return coop::hand_item::MirrorActorForSlot(1); }

// The host's copy of the gun fires a beam: its shot's ReceiveBeginPlay post, with `gun` the host's copy.
void OnDrillShotPost(const sg::Call& c) {
    if (c.tag != kTagDrillShot || !c.object) return;
    const int32_t off = R::FindPropertyOffset(R::ClassOf(c.object), L"gun");
    void* gun = nullptr;
    if (off >= 0) std::memcpy(&gun, static_cast<const uint8_t*>(c.object) + off, sizeof(gun));
    if (gun && gun == g_hostGun.load(std::memory_order_acquire)) g_hostShots.fetch_add(1, std::memory_order_relaxed);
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
    bool watched = false;
    OnGT([&] { watched = sg::WatchName(kRowDrillShot, kTagDrillShot, nullptr, &OnDrillShotPost); });
    if (!watched) {
        RV::Say(kTag, RV::Outcome::Invalid, "the drill's watch on the arir gun's shot was refused");
        PS::Mark("open", "fail");
        return;
    }
    std::string word;
    if (!PS::AwaitText("held", word, kStepSec + 60)) return;
    if (word != "ok") {
        RV::Say(kTag, RV::Outcome::Invalid, "slot 1's hand did not take the arir gun");
        PS::Mark("open", "fail");
        return;
    }
    if (!WaitGT("the host's copy of slot 1's arir gun", 30, [] { return IsGun(HostGun()); }, true)) {
        RV::Say(kTag, RV::Outcome::Invalid, "the host never held a copy of slot 1's arir gun");
        PS::Mark("open", "fail");
        return;
    }
    OnGT([&] { g_hostGun.store(HostGun(), std::memory_order_release); });
    PS::Mark("open", "go");
    if (!PS::AwaitText("opened", word, kStepSec)) return;
    if (word != "ok") {
        RV::Say(kTag, RV::Outcome::Invalid, "slot 1's arir gun did not open on its own machine");
        return;
    }
    if (!WaitGT("the host's copy of slot 1's arir gun to open", kJudgeSec, [] {
            void* const gun = HostGun();
            return IsGun(gun) && ReadOpened(gun) == 1;
        }, true)) {
        RV::Say(kTag, RV::Outcome::Fail, "the host's copy of slot 1's arir gun did not open");
        PS::Mark("fire", "fail");
        return;
    }
    g_hostShots.store(0, std::memory_order_relaxed);
    PS::Mark("fire", "go");
    if (!PS::AwaitText("fired", word, kStepSec * 2)) return;
    if (word != "ok") {
        RV::Say(kTag, RV::Outcome::Invalid, "slot 1's arir gun fired no shot on its own machine");
        return;
    }
    if (!WaitGT("the host's copy to fire every shot", kJudgeSec, [] {
            return static_cast<int>(g_hostShots.load(std::memory_order_relaxed)) >= kShots;
        }, true)) {
        const int got = static_cast<int>(g_hostShots.load(std::memory_order_relaxed));
        RV::Say(kTag, RV::Outcome::Fail, "the host's copy of slot 1's arir gun fired %d of %d shots", got, kShots);
        PS::Mark("close", "fail");
        return;
    }
    PS::Mark("close", "go");
    if (!PS::AwaitText("closed", word, kStepSec)) return;
    if (word != "ok") {
        RV::Say(kTag, RV::Outcome::Invalid, "slot 1's arir gun did not close on its own machine");
        return;
    }
    if (!WaitGT("the host's copy of slot 1's arir gun to close", kJudgeSec, [] {
            void* const gun = HostGun();
            return IsGun(gun) && ReadOpened(gun) == 0;
        }, true)) {
        RV::Say(kTag, RV::Outcome::Fail, "the host's copy of slot 1's arir gun did not close");
        return;
    }
    RV::Say(kTag, RV::Outcome::Pass, "the host's copy of slot 1's arir gun opened, fired %d shot(s) and closed", kShots);
}

void RunClient() {
    if (!WaitGT("this client's join complete", 480, [] {
            return harness::session_runtime::Session().connected() && coop::net_pump::HasAnnouncedWorldReady() &&
                   coop::join_progress::CurrentPhase() == coop::join_progress::Phase::Idle &&
                   coop::players::Registry::Get().Local() != nullptr;
        }))
        return;
    PS::Mark("client_ready");
    bool took = false;
    OnGT([&] { took = coop::dev::drill_hand::TakeIntoHandNow(kItem, kClass, nullptr, kItem); });
    if (!took || !WaitGT("the arir gun in this hand", 30, [] { return IsGun(coop::hand_item::LocalHandActor()); }, true)) {
        RV::Say(kTag, RV::Outcome::Invalid, "the arir gun did not come into slot 1's hand");
        PS::Mark("held", "fail");
        return;
    }
    PS::Mark("held", "ok");
    std::string word;
    if (!PS::AwaitText("open", word, kStepSec)) return;
    if (word != "go") return;
    bool acted = false;
    OnGT([&] {
        void* const gun = coop::hand_item::LocalHandActor();
        acted = IsGun(gun) && CallAction4(gun, coop::players::Registry::Get().Local());
    });
    if (!acted || !WaitGT("the arir gun to open here", 10, [] {
            void* const gun = coop::hand_item::LocalHandActor();
            return IsGun(gun) && ReadOpened(gun) == 1;
        }, true)) {
        RV::Say(kTag, RV::Outcome::Invalid, "the arir gun did not open on its holder");
        PS::Mark("opened", "fail");
        return;
    }
    PS::Mark("opened", "ok");
    if (!PS::AwaitText("fire", word, kStepSec + kJudgeSec)) return;
    if (word != "go") return;
    for (int i = 0; i < kShots; ++i) {
        uint32_t sentBefore = 0;
        bool fired = false;
        OnGT([&] {
            sentBefore = coop::arir_gun_sync::GetCounts().sent;
            void* const gun = coop::hand_item::LocalHandActor();
            void* const me = coop::players::Registry::Get().Local();
            fired = IsGun(gun) && me && SetReloadZero(gun) && CallLmb(gun, me);
        });
        const bool sent = fired && WaitGT("the arir gun's shot to go out", 10, [&] {
            return coop::arir_gun_sync::GetCounts().sent > sentBefore;
        }, true);
        if (!sent) {
            RV::Say(kTag, RV::Outcome::Invalid, "shot %d made no arir gun shot on its holder", i + 1);
            PS::Mark("fired", "fail");
            return;
        }
        ::Sleep(250);   // one shot at a time on the wire
    }
    PS::Mark("fired", "ok");
    if (!PS::AwaitText("close", word, kStepSec + kJudgeSec)) return;
    if (word != "go") return;
    acted = false;
    OnGT([&] {
        void* const gun = coop::hand_item::LocalHandActor();
        acted = IsGun(gun) && CallAction4(gun, coop::players::Registry::Get().Local());
    });
    if (!acted || !WaitGT("the arir gun to close here", 10, [] {
            void* const gun = coop::hand_item::LocalHandActor();
            return IsGun(gun) && ReadOpened(gun) == 0;
        }, true)) {
        RV::Say(kTag, RV::Outcome::Invalid, "the arir gun did not close on its holder");
        PS::Mark("closed", "fail");
        return;
    }
    PS::Mark("closed", "ok");
}

}  // namespace

DWORD WINAPI Thread(LPVOID /*arg*/) {
    if (!PS::Begin(kTag)) return 0;
    if (harness::autotest::IsClientRole()) RunClient();
    else RunHost();
    return 0;
}

}  // namespace coop::dev::arir_gun_drill
