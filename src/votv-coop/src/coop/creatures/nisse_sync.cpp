// coop/creatures/nisse_sync.cpp -- see coop/creatures/nisse_sync.h.
//
// 0.9.0n. prop_xmastree_C::ReceiveTick marks `sleptThroughMidnight` while its player sleeps past midnight and, on a
// slept-through midnight, calls spawnGifts (four prop_xmasgift_C gifts). prop_xmastree_C::woken (bedEvent_C's wake,
// cig_C) returns unless that mark is set, clears it, checks the gamemode's time, returns if a nisse_soul_C stands,
// then mints three tomtenisse_C beside the tree (one with `gift`, one `blu`) and runs fillBoots.

#include "coop/creatures/nisse_sync.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/protocol.h"
#include "coop/net/session.h"
#include "coop/world/anomaly_ask.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/facts/function_row.h"
#include "ue_wrap/world/daynightcycle.h"
#include "ue_wrap/world/world_instances.h"

#include <atomic>
#include <cstdint>

namespace coop::nisse_sync {
namespace {

namespace N   = coop::net;
namespace R   = ue_wrap::reflection;
namespace sg  = ue_wrap::script_gate;
namespace DNC = ue_wrap::daynightcycle;

UE_FACT_FN(kRowWoken, "nisse_sync", L"prop_xmastree_C", L"woken", Declared);
// The tree is the one class the build gives spawnGifts to (the any-class reference table), and a name watch on it
// carries no class in the row; the callback filters by the tree's class.
UE_FACT_FN(kRowSpawnGifts, "nisse_sync", nullptr, L"spawnGifts", AnyClass);

constexpr const wchar_t* kTreeClass = L"prop_xmastree_C";
constexpr int kTagWoken = 0x4E495357;   // 'NISW'
constexpr int kTagGifts = 0x4E495358;   // 'NISX'

std::atomic<N::Session*> g_session{nullptr};
bool g_wokenWatched = false, g_giftsWatched = false;
uint32_t g_giftAsks = 0, g_giftRuns = 0;   // [dev] the xmas gifts drill's counters
int32_t g_lastAskDay = -1;
bool g_haveAskDay = false;
int32_t g_lastGiftDay[N::kMaxPeers] = {};
bool g_haveGiftDay[N::kMaxPeers] = {};

bool IsClient() {
    N::Session* const s = g_session.load(std::memory_order_acquire);
    return s && s->role() == N::Role::Client;
}

// The day number the save's savedtime keeps (on a client, the host's sample writes it); -1 when unread.
int32_t SavedDay() {
    int32_t h = 0, m = 0, d = -1;
    return DNC::ReadSavedTime(h, m, d) ? d : -1;
}

// [dev] the xmas gifts drill's red arm: the client's tree spawns its gifts locally, as before the fix.
bool GiftAskOff() {
    static const bool on = coop::config::ResolveFlag(::coop::config_registry::rows::xmas_gift_ask_off);
    return on;
}

// The tree's night mark: its byte and mask, or false.
bool Mark(void* tree, uint8_t*& byte, uint8_t& mask) {
    int32_t off = -1;
    if (!tree || !R::FindBoolProperty(R::ClassOf(tree), L"sleptThroughMidnight", off, mask)) return false;
    byte = static_cast<uint8_t*>(tree) + off;
    return true;
}

// CLIENT: the tree's wake is the host's; a marked night is asked of it.
sg::Verdict OnWokenPre(const sg::Call& call) {
    if (call.tag != kTagWoken || !IsClient()) return sg::Verdict::Run;
    uint8_t* byte = nullptr;
    uint8_t mask = 0;
    if (Mark(call.object, byte, mask) && (*byte & mask)) {
        *byte = static_cast<uint8_t>(*byte & ~mask);
        const bool sent = coop::anomaly_ask::Send(N::kAnomalyAskNisseWoken, 0.f, 0.f, 0.f);
        UE_LOGI("nisse: this client's player woke through midnight with the tree up -- asked of the host (sent=%d)",
                sent ? 1 : 0);
    }
    return sg::Verdict::Cancel;
}

// CLIENT: the tree's gift spawn is the host's; the tree at its place is asked of it once a day.
sg::Verdict OnGiftsPre(const sg::Call& call) {
    if (call.tag != kTagGifts || !call.object || !IsClient()) return sg::Verdict::Run;
    if (!R::NameEquals(R::NameOf(R::ClassOf(call.object)), kTreeClass)) return sg::Verdict::Run;
    if (GiftAskOff()) return sg::Verdict::Run;   // [dev] red: the local tree spawns its own gifts
    const int32_t day = SavedDay();
    if (day >= 0 && g_haveAskDay && day == g_lastAskDay) return sg::Verdict::Cancel;
    if (day >= 0) {
        g_lastAskDay = day;
        g_haveAskDay = true;
    }
    ue_wrap::FVector at{};
    const bool have = ue_wrap::engine::TryGetActorLocation(call.object, at);
    const float x = have ? at.X : 0.f, y = have ? at.Y : 0.f, z = have ? at.Z : 0.f;
    const bool sent = coop::anomaly_ask::Send(N::kAnomalyAskXmasGifts, x, y, z);
    if (sent) ++g_giftAsks;
    UE_LOGI("nisse: this client's tree called spawnGifts on a slept-through midnight -- asked of the host at "
            "(%.0f,%.0f,%.0f) (sent=%d)", x, y, z, sent ? 1 : 0);
    return sg::Verdict::Cancel;
}

}  // namespace

void Install(N::Session* session) { g_session.store(session, std::memory_order_release); }

void Tick() {
    N::Session* const s = g_session.load(std::memory_order_acquire);
    if (!s || !s->running()) return;
    if (!g_wokenWatched && (g_wokenWatched = sg::WatchName(kRowWoken, kTagWoken, &OnWokenPre, nullptr)))
        UE_LOGI("nisse: the Christmas tree's wake is watched");
    if (!g_giftsWatched && (g_giftsWatched = sg::WatchName(kRowSpawnGifts, kTagGifts, &OnGiftsPre, nullptr)))
        UE_LOGI("nisse: the Christmas tree's gift spawn is watched");
}

void OnWokenAsk(uint8_t slot) {
    void* tree[1];
    if (ue_wrap::world_instances::Find(kTreeClass, tree, 1) < 1 || !tree[0] || !R::IsLive(tree[0])) {
        UE_LOGW("nisse: slot %u woke through midnight -- refused: no Christmas tree stands here", slot);
        return;
    }
    uint8_t* byte = nullptr;
    uint8_t mask = 0;
    if (!Mark(tree[0], byte, mask)) return;
    *byte = static_cast<uint8_t>(*byte | mask);
    ue_wrap::ParamFrame pf(R::FindDispatchFunction(R::ClassOf(tree[0]), L"woken", nullptr));
    const bool ran = pf.valid() && ue_wrap::Call(tree[0], pf);
    UE_LOGI("nisse: slot %u woke through midnight -- the host's tree woke (ran=%d)", slot, ran ? 1 : 0);
}

void OnGiftsAsk(uint8_t slot, float x, float y, float z) {
    if (slot >= N::kMaxPeers) return;
    void* trees[8];
    const int n = ue_wrap::world_instances::Find(kTreeClass, trees, 8);
    void* best = nullptr;
    float bestD = 0.f;
    for (int i = 0; i < n; ++i) {
        if (!trees[i] || !R::IsLive(trees[i])) continue;
        ue_wrap::FVector at{};
        float d = 0.f;
        if (ue_wrap::engine::TryGetActorLocation(trees[i], at)) {
            const float dx = at.X - x, dy = at.Y - y, dz = at.Z - z;
            d = dx * dx + dy * dy + dz * dz;
        }
        if (!best || d < bestD) {
            best = trees[i];
            bestD = d;
        }
    }
    if (!best) {
        UE_LOGW("nisse: slot %u's tree asked for its gifts -- refused: no Christmas tree stands here", slot);
        return;
    }
    const int32_t day = SavedDay();
    if (day >= 0) {
        if (g_haveGiftDay[slot] && g_lastGiftDay[slot] == day) {
            UE_LOGW("nisse: slot %u's tree asked for its gifts again on day %d -- refused", slot, day);
            return;
        }
        g_lastGiftDay[slot] = day;
        g_haveGiftDay[slot] = true;
    }
    ue_wrap::ParamFrame pf(R::FindDispatchFunction(R::ClassOf(best), L"spawnGifts", nullptr));
    const bool ran = pf.valid() && ue_wrap::Call(best, pf);
    ++g_giftRuns;
    UE_LOGI("nisse: slot %u's tree asked for its gifts -- the host's spawnGifts ran=%d", slot, ran ? 1 : 0);
}

void OnDisconnect() {
    g_giftAsks = g_giftRuns = 0;
    g_lastAskDay = -1;
    g_haveAskDay = false;
    for (int i = 0; i < static_cast<int>(N::kMaxPeers); ++i) {
        g_lastGiftDay[i] = 0;
        g_haveGiftDay[i] = false;
    }
    g_session.store(nullptr, std::memory_order_release);
}

namespace dev {
uint32_t GiftAsks() { return g_giftAsks; }
uint32_t GiftRuns() { return g_giftRuns; }
}  // namespace dev

}  // namespace coop::nisse_sync
