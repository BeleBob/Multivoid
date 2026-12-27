// coop/world/arir_ship_sync.cpp -- see coop/world/arir_ship_sync.h.

#include "coop/world/arir_ship_sync.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/net_clock.h"
#include "coop/net/protocol.h"
#include "coop/net/session.h"
#include "coop/world/spawn_authority.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/facts/function_row.h"

#include <atomic>
#include <cmath>
#include <cstdint>

namespace coop::arir_ship_sync {
namespace {

namespace N  = coop::net;
namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace sg = ue_wrap::script_gate;

constexpr const wchar_t* kShipClass = L"arirShipAppear_C";
UE_FACT_FN(kRowAppear, "arir_ship_sync", L"arirShipAppear_C", L"appear", Declared);
// The arrival trigger, and the fade's end: runTrigger plays the arrival (its timeline, light and particles) and the box
// calls it; forward, the fade's end mails the sixteen OUTSIDE emails, which the host's own end already sends to every
// inbox.
UE_FACT_FN(kRowAppearRun, "arir_ship_sync", L"arirShipAppear_C", L"runTrigger", Declared);
UE_FACT_FN(kRowFadeEnd, "arir_ship_sync", L"arirShipAppear_C", L"a__FinishedFunc", Declared);
constexpr int kTag = 0x41525300;        // 'ARS' -- appear post, and the lane's own tag
constexpr int kTagFadeEnd = 0x41525301;
constexpr int kTagRun = 0x41525302;     // runTrigger pre and post
constexpr float kNearCm = 500.f;        // a cue's place to this copy's ship
constexpr uint64_t kSameRunMs = 250;    // a runTrigger whose appear already sent its cue sends none

std::atomic<N::Session*> g_session{nullptr};
std::atomic<uint32_t> g_sent{0};
std::atomic<uint32_t> g_joinSent{0};
std::atomic<uint32_t> g_replays{0};
std::atomic<uint32_t> g_ran{0};
bool g_watchTried = false;
bool g_replaying = false;   // CLIENT: this lane's own runTrigger replay
int g_refused = 0;          // CLIENT: its own runTrigger calls refused
void* g_lastCueActor = nullptr;   // HOST: the last actor the lane sent a cue for
uint64_t g_lastCueMs = 0;

bool SendOff() {
    static const bool s_off = coop::config::ResolveFlag(::coop::config_registry::rows::arir_ship_cave_ship_off);
    return s_off;
}

bool StorySendOff() {
    static const bool s_off = coop::config::ResolveFlag(::coop::config_registry::rows::arir_ship_send_off);
    return s_off;
}

N::Session* Running() {
    N::Session* const s = g_session.load(std::memory_order_acquire);
    return s && s->running() ? s : nullptr;
}

bool Visible(void* ship) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!ship || !R::FindBoolProperty(R::ClassOf(ship), L"visible", off, mask)) return false;
    return (static_cast<const uint8_t*>(ship)[off] & mask) != 0;
}

bool Cue(void* ship, N::EventCuePayload& p) {
    ue_wrap::FVector at{};
    if (!E::TryGetActorLocation(ship, at) || !std::isfinite(at.X) || !std::isfinite(at.Y) || !std::isfinite(at.Z))
        return false;
    p = N::EventCuePayload{};
    p.cueId = kCueArirShip;
    p.x = at.X;
    p.y = at.Y;
    p.z = at.Z;
    return true;
}

// HOST: the ship's cue, once. `how` names the call that ran for the log.
void SendLive(void* ship, const char* how) {
    N::Session* const s = Running();
    if (!s || s->role() != N::Role::Host || !ship) return;
    N::EventCuePayload p;
    if (!Cue(ship, p)) return;
    g_lastCueActor = ship;
    g_lastCueMs = N::NowMs();
    if (SendOff() || StorySendOff()) {
        UE_LOGI("arir_ship: the Ariral ship %s at (%.0f,%.0f,%.0f) -- red arm: EventCue not sent", how, p.x, p.y, p.z);
        return;
    }
    const bool sent = s->connected() && s->SendReliable(N::ReliableKind::EventCue, &p, sizeof(p));
    if (sent) g_sent.fetch_add(1, std::memory_order_relaxed);
    UE_LOGI("arir_ship: the Ariral ship %s at (%.0f,%.0f,%.0f) -- %s", how, p.x, p.y, p.z,
            sent ? "EventCue sent" : "no peer to send it to");
}

// HOST: appear(true) ran. When the event box calls appear directly this is the only call; inside runTrigger the run's
// own post sends the cue once instead.
void OnPost(const sg::Call& call) {
    if (call.tag != kTag || g_replaying) return;
    N::Session* const s = Running();
    if (!s || s->role() != N::Role::Host || !Visible(call.object)) return;
    const bool inRun = g_lastCueActor == call.object && N::NowMs() - g_lastCueMs < kSameRunMs;
    if (inRun) return;
    SendLive(call.object, "appeared");
}

// HOST: the arrival trigger ran: its cue is sent once. CLIENT: an own runTrigger that is not this lane's replay is
// refused; the host's cue replays it here.
sg::Verdict OnRunPre(const sg::Call& call) {
    if (call.tag != kTagRun) return sg::Verdict::Run;
    N::Session* const s = Running();
    if (!s || s->role() != N::Role::Client || g_replaying) return sg::Verdict::Run;
    if (++g_refused == 1 || (g_refused & (g_refused - 1)) == 0)
        UE_LOGI("arir_ship: CLIENT refused its own arirShipAppear_C::runTrigger -- the host's cue replays it (%d)",
                g_refused);
    return sg::Verdict::Cancel;
}

void OnRunPost(const sg::Call& call) {
    if (call.tag != kTagRun) return;
    N::Session* const s = Running();
    if (!s || s->role() != N::Role::Host || !s->connected() || !call.object) return;
    if (g_lastCueActor == call.object && N::NowMs() - g_lastCueMs < kSameRunMs) return;
    SendLive(call.object, "ran");
}

// A client's copy fades in and out as the host's does, but its fade's end mails nothing: the host's mails reach every
// inbox, and a client's own emails are never sent, so they stayed in its inbox beside the host's.
sg::Verdict OnFadeEndPre(const sg::Call& call) {
    if (call.tag != kTagFadeEnd) return sg::Verdict::Run;
    return coop::spawn_authority::IsActiveClientSession() ? sg::Verdict::Cancel : sg::Verdict::Run;
}

// CLIENT: the copy nearest the cue's place, or the only one standing here; null for none.
void* ShipNear(const ue_wrap::FVector& at) {
    void* best = nullptr;
    void* only = nullptr;
    int n = 0;
    float bestD = kNearCm * kNearCm;
    for (void* o : R::FindObjectsByClass(kShipClass)) {
        if (!o || !R::IsLive(o) || R::NameStartsWith(R::NameOf(o), L"Default__")) continue;
        ++n;
        only = o;
        ue_wrap::FVector pos{};
        if (!E::TryGetActorLocation(o, pos)) continue;
        const float d = (pos.X - at.X) * (pos.X - at.X) + (pos.Y - at.Y) * (pos.Y - at.Y) + (pos.Z - at.Z) * (pos.Z - at.Z);
        if (d <= bestD) {
            bestD = d;
            best = o;
        }
    }
    return best ? best : (n == 1 ? only : nullptr);
}

// CLIENT: the host's arrival replayed here, as the game's own trigger runs it: runTrigger(owner, 0), its timeline,
// light and particles; the copy's own tick then fades it for this player when they look.
void ReplayShip(const ue_wrap::FVector& at) {
    void* const ship = ShipNear(at);
    if (!ship) {
        UE_LOGW("arir_ship: the host's Ariral ship appeared, and this copy has none -- not shown");
        return;
    }
    if (Visible(ship)) return;
    ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(ship), L"runTrigger"));
    if (!f.valid()) {
        UE_LOGW("arir_ship: this copy's arirShipAppear_C::runTrigger could not be framed -- not shown");
        return;
    }
    g_replaying = true;
    const bool ran = f.Set<void*>(L"owner", ship) && f.Set<int32_t>(L"index", 0) && ue_wrap::Call(ship, f);
    g_replaying = false;
    g_replays.fetch_add(1, std::memory_order_relaxed);
    if (ran) g_ran.fetch_add(1, std::memory_order_relaxed);
    UE_LOGI("arir_ship: the host's Ariral ship appears here too (ran=%d)", ran ? 1 : 0);
}

}  // namespace

void Install(N::Session* session) {
    g_session.store(session, std::memory_order_release);
    if (g_watchTried) return;
    g_watchTried = true;
    // A refusal is final for this game build: one attempt, the outcome said once.
    if (sg::WatchName(kRowAppearRun, kTagRun, &OnRunPre, &OnRunPost))
        UE_LOGI("arir_ship: the watch on arirShipAppear_C.runTrigger is registered");
    else
        UE_LOGE("arir_ship: the watch on arirShipAppear_C.runTrigger was refused -- the host's ship is not told");
    if (sg::WatchName(kRowAppear, kTag, nullptr, &OnPost))
        UE_LOGI("arir_ship: the watch on arirShipAppear_C.appear is registered");
    else
        UE_LOGE("arir_ship: the watch on arirShipAppear_C.appear was refused -- the host's ship is not told");
    if (sg::WatchName(kRowFadeEnd, kTagFadeEnd, &OnFadeEndPre, nullptr))
        UE_LOGI("arir_ship: the watch on arirShipAppear_C.a__FinishedFunc is registered");
    else
        UE_LOGE("arir_ship: the watch on arirShipAppear_C.a__FinishedFunc was refused -- a client's end may mail");
}

bool OnCue(const N::EventCuePayload& p) {
    if (p.cueId != kCueArirShip) return false;
    N::Session* const s = g_session.load(std::memory_order_acquire);
    if (!s || s->role() != N::Role::Client) return true;
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return true;
    ReplayShip(ue_wrap::FVector{p.x, p.y, p.z});
    return true;
}

void SendJoin(int slot) {
    N::Session* const s = g_session.load(std::memory_order_acquire);
    if (!s || s->role() != N::Role::Host) return;
    if (SendOff()) {
        UE_LOGI("arir_ship: red arm -- the join's cue is not sent");
        return;
    }
    for (void* o : R::FindObjectsByClass(kShipClass)) {
        if (!o || !R::IsLive(o) || R::NameStartsWith(R::NameOf(o), L"Default__") || !Visible(o)) continue;
        N::EventCuePayload p;
        if (Cue(o, p) && s->SendReliableToSlot(slot, N::ReliableKind::EventCue, &p, sizeof(p)))
            g_joinSent.fetch_add(1, std::memory_order_relaxed);
    }
}

void OnDisconnect() {
    g_replaying = false;
    g_refused = 0;
    g_lastCueActor = nullptr;
    g_lastCueMs = 0;
    g_session.store(nullptr, std::memory_order_release);
}

uint32_t DevSentCount() { return g_sent.load(std::memory_order_relaxed); }
uint32_t DevJoinSentCount() { return g_joinSent.load(std::memory_order_relaxed); }
uint32_t DevReplays() { return g_replays.load(std::memory_order_relaxed); }
uint32_t DevReplayRan() { return g_ran.load(std::memory_order_relaxed); }

}  // namespace coop::arir_ship_sync
