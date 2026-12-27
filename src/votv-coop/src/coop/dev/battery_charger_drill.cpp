// coop/dev/battery_charger_drill.cpp -- see coop/dev/battery_charger_drill.h.

#include "coop/dev/battery_charger_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/dev/drill_hand.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/actors/inventory.h"
#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/actors/prop_use.h"
#include "ue_wrap/core/fname_utils.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace coop::dev::battery_charger_drill {
namespace {

namespace DC  = coop::dev::drill_chat;
namespace E   = ue_wrap::engine;
namespace INV = ue_wrap::inventory;
namespace R   = ue_wrap::reflection;
namespace RV  = coop::rig_verdict;
using ue_wrap::FVector;

constexpr const char* kVerdict = "battery_charger";
constexpr const char* kHead    = "[BCHG-DRILL] ";
constexpr uint64_t kBoundMs    = 180000;  // a host wait; past it INVALID unless a client's fail line came
constexpr uint64_t kSeedMs     = 30000;   // a client waiting for the host's seeded row; past it fail
constexpr uint64_t kClientMs   = 20000;   // another client wait; past it the client sends its fail line
constexpr uint64_t kSettleMs   = 4000;    // a message seen, then how long the copies get to agree before FAIL
constexpr float kSeed0 = 25.f, kSeed1 = 40.f, kPutCharge = 10.f, kTolerance = 5.f;
constexpr int kSlot0 = 0, kSlot1 = 1, kSlotPut = 2;
constexpr int32_t kSeedPlugged = 2;
constexpr uint8_t kActionUse = 4;

enum class Step : uint8_t {
    Arm,
    HostSpawn, HostSeed, HostWaitSynced, HostWaitPut, HostWaitTake,
    ClientWaitSeed, ClientWaitPutGo, ClientWaitPutDone, ClientWaitTakeGo, ClientWaitTakeDone,
    Done,
};
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
uint64_t g_seenMs = 0;
void* g_charger = nullptr;
int g_inventoryBefore = -1;
bool g_pressed = false;

bool On() {
    static const bool on = coop::config::ResolveEnum(coop::config_registry::rows::battery_charger_drill) == "run";
    return on;
}
uint64_t Now() { return ::GetTickCount64(); }
void Next(Step s) { g_step = s; g_stepMs = 0; g_seenMs = 0; }
bool Expired() { return g_stepMs && Now() - g_stepMs > kBoundMs; }
bool ClientExpired() {
    return g_stepMs && Now() - g_stepMs > (g_step == Step::ClientWaitSeed ? kSeedMs : kClientMs);
}
std::string W(const std::string& s) { return std::string(kHead) + s; }

int32_t FieldOff(void* o, const wchar_t* name) { return o ? R::FindPropertyOffset(R::ClassOf(o), name) : -1; }
bool ReadFloat(void* o, const wchar_t* name, float& out) {
    const int32_t off = FieldOff(o, name);
    if (off < 0) return false;
    std::memcpy(&out, static_cast<uint8_t*>(o) + off, sizeof(out));
    return true;
}
bool WriteFloat(void* o, const wchar_t* name, float v) {
    const int32_t off = FieldOff(o, name);
    if (off < 0) return false;
    std::memcpy(static_cast<uint8_t*>(o) + off, &v, sizeof(v));
    return true;
}
bool ReadInt(void* o, const wchar_t* name, int32_t& out) {
    const int32_t off = FieldOff(o, name);
    if (off < 0) return false;
    std::memcpy(&out, static_cast<uint8_t*>(o) + off, sizeof(out));
    return true;
}
bool WriteInt(void* o, const wchar_t* name, int32_t v) {
    const int32_t off = FieldOff(o, name);
    if (off < 0) return false;
    std::memcpy(static_cast<uint8_t*>(o) + off, &v, sizeof(v));
    return true;
}
bool ReadBool(void* o, const wchar_t* name, bool& out) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!o || !R::FindBoolProperty(R::ClassOf(o), name, off, mask) || off < 0 || !mask) return false;
    out = (*(static_cast<const uint8_t*>(o) + off) & mask) != 0;
    return true;
}
bool WriteBool(void* o, const wchar_t* name, bool v) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!o || !R::FindBoolProperty(R::ClassOf(o), name, off, mask) || off < 0 || !mask) return false;
    uint8_t& b = *(static_cast<uint8_t*>(o) + off);
    b = v ? static_cast<uint8_t>(b | mask) : static_cast<uint8_t>(b & ~mask);
    return true;
}

struct ChargerRead {
    float slot[4] = {-1.f, -1.f, -1.f, -1.f};
    int32_t plugged = -1;
    bool powered = false;
    bool ok = false;
};
ChargerRead ReadCharger(void* ch) {
    ChargerRead r;
    r.ok = ch && R::IsLive(ch) && ReadFloat(ch, L"b1", r.slot[0]) && ReadFloat(ch, L"b2", r.slot[1]) &&
           ReadFloat(ch, L"b3", r.slot[2]) && ReadFloat(ch, L"b4", r.slot[3]) && ReadInt(ch, L"plugged", r.plugged) &&
           ReadBool(ch, L"powered", r.powered);
    return r;
}
bool MatchSeed(const ChargerRead& r) {
    return r.ok && std::fabs(r.slot[kSlot0] - kSeed0) <= kTolerance && std::fabs(r.slot[kSlot1] - kSeed1) <= kTolerance &&
           r.slot[kSlotPut] < -0.5f && r.slot[3] < -0.5f && r.plugged == kSeedPlugged && r.powered;
}
bool MatchPut(const ChargerRead& r) {
    return r.ok && r.slot[kSlotPut] > kPutCharge - 2.f && r.slot[kSlotPut] <= 100.f && r.plugged == kSeedPlugged + 1;
}
bool MatchTake(const ChargerRead& r) {
    return r.ok && r.slot[kSlotPut] < -0.5f && r.plugged == kSeedPlugged;
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost %s: %s", kHead, o == RV::Outcome::Pass ? "PASS" : o == RV::Outcome::Fail ? "FAIL" : "INVALID", why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}
void ClientFail(const std::string& why) {
    UE_LOGE("%sclient fail: %s", kHead, why.c_str());
    DC::Say(W("c1 fail " + why));
    Next(Step::Done);
}

void* FindCharger() {
    if (g_charger && R::IsLive(g_charger)) return g_charger;
    void* best = nullptr;
    float bestD2 = 1e12f;
    void* const me = coop::players::Registry::Get().Local();
    FVector here{};
    const bool hasHere = me && E::TryGetActorLocation(me, here);
    for (void* o : R::FindObjectsByClass(L"prop_batteryCharger_C")) {
        if (!o || !R::IsLive(o) || R::NameStartsWith(R::NameOf(o), L"Default__")) continue;
        if (!hasHere) return o;
        FVector at{};
        if (!E::TryGetActorLocation(o, at)) continue;
        const float dx = at.X - here.X, dy = at.Y - here.Y, dz = at.Z - here.Z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < bestD2) { bestD2 = d2; best = o; }
    }
    g_charger = best;
    return best;
}

int CountAccumulators() {
    const R::FName names[1] = {ue_wrap::fname_utils::StringToFName(L"batt_a")};
    return static_cast<int>(INV::ItemsNamed(names, 1).size());
}

bool PrepareBattery(float charge) {
    if (!coop::dev::drill_hand::TakeIntoHandNow(L"batt_a", L"prop_batts_acc_C")) return false;
    void* const hand = coop::hand_item::LocalHandActor();
    if (!hand || R::ClassNameOf(hand) != L"prop_batts_acc_C") return false;
    return WriteFloat(hand, L"energy", charge);
}

bool PressCharger(void* ch, int slot) {
    void* const me = coop::players::Registry::Get().Local();
    FVector at{};
    if (!ch || !me || !WriteInt(ch, L"lookingAt", slot) || !E::TryGetActorLocation(ch, at)) return false;
    return ue_wrap::prop_use::CallActionOptionIndex(ch, me, nullptr, at, kActionUse, nullptr);
}

void HostTick(coop::net::Session* s) {
    std::string rest;
    if (DC::SeenRestOf(W("c1 fail "), &rest)) return HostEnds(RV::Outcome::Fail, "slot 1: " + rest);
    if (!g_stepMs) g_stepMs = Now();
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never got ready");
            return;
        }
        g_stepMs = Now();
        Next(Step::HostSpawn);
        return;
    }
    case Step::HostSpawn: {
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
        FVector at{};
        if (!rp || !rp->valid() || !rp->HasPose() || !rp->TryGetLocation(at)) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1's puppet never took a pose");
            return;
        }
        FVector f = E::GetActorForwardVector(rp->GetActor());
        const float len = std::sqrt(f.X * f.X + f.Y * f.Y);
        if (len > 0.1f) { f.X /= len; f.Y /= len; } else { f.X = 1.f; f.Y = 0.f; }
        const FVector spot{at.X + f.X * 150.f, at.Y + f.Y * 150.f, at.Z + 20.f};
        g_charger = ue_wrap::item_spawn::Spawn(L"prop_batteryCharger_C", spot);
        if (!g_charger) return HostEnds(RV::Outcome::Invalid, "the battery charger did not spawn");
        UE_LOGI("%shost: spawned the battery charger before slot 1", kHead);
        Next(Step::HostSeed);
        return;
    }
    case Step::HostSeed: {
        void* const ch = g_charger;
        const bool seeded = ch && WriteFloat(ch, L"b1", kSeed0) && WriteFloat(ch, L"b2", kSeed1) &&
                            WriteFloat(ch, L"b3", -1.f) && WriteFloat(ch, L"b4", -1.f) &&
                            WriteInt(ch, L"plugged", kSeedPlugged) && WriteBool(ch, L"powered", true);
        if (!seeded) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "the charger's fields did not resolve");
            return;
        }
        UE_LOGI("%shost: seeded slots %.0f/%.0f/-1/-1, plugged %d, powered", kHead, kSeed0, kSeed1, kSeedPlugged);
        DC::Say(W("host seeded"));
        Next(Step::HostWaitSynced);
        return;
    }
    case Step::HostWaitSynced: {
        if (!DC::SeenHas(W("c1 synced"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never reported the host's seeded row");
            return;
        }
        DC::Say(W("put go"));
        Next(Step::HostWaitPut);
        return;
    }
    case Step::HostWaitPut: {
        const ChargerRead r = ReadCharger(g_charger);
        if (!DC::SeenHas(W("c1 put done"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never reported its put");
            return;
        }
        if (!g_seenMs) g_seenMs = Now();
        if (MatchPut(r)) {
            UE_LOGI("%shost: slot 2 took %.1f, plugged %d", kHead, r.slot[kSlotPut], r.plugged);
            DC::Say(W("take go"));
            Next(Step::HostWaitTake);
            return;
        }
        if (Now() - g_seenMs > kSettleMs)
            return HostEnds(RV::Outcome::Fail, "slot 1 put its battery and the host's slot 2 did not take it");
        if (Expired()) HostEnds(RV::Outcome::Invalid, "the host's slot 2 never read after slot 1's put");
        return;
    }
    case Step::HostWaitTake: {
        const ChargerRead r = ReadCharger(g_charger);
        if (!DC::SeenHas(W("c1 take done"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never reported its take");
            return;
        }
        if (!g_seenMs) g_seenMs = Now();
        if (MatchTake(r)) return HostEnds(RV::Outcome::Pass, "the host took slot 1's put and take, and every copy agrees");
        if (Now() - g_seenMs > kSettleMs)
            return HostEnds(RV::Outcome::Fail, "slot 1 took its battery and the host's slot 2 did not empty");
        if (Expired()) HostEnds(RV::Outcome::Invalid, "the host's slot 2 never emptied after slot 1's take");
        return;
    }
    default:
        return;
    }
}

void ClientTick(coop::net::Session* s, uint8_t me) {
    if (me != 1) return;
    if (!g_stepMs) g_stepMs = Now();
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        DC::Say(W("c1 ready"));
        Next(Step::ClientWaitSeed);
        return;
    case Step::ClientWaitSeed: {
        if (!DC::SeenHas(W("host seeded"))) {
            if (ClientExpired()) ClientFail("the host never said it seeded the charger");
            return;
        }
        void* const ch = FindCharger();
        if (!MatchSeed(ReadCharger(ch))) {
            if (ClientExpired()) ClientFail("the host's seeded charger row did not reach this copy");
            return;
        }
        UE_LOGI("%sclient: the seeded charger row reached its copy", kHead);
        DC::Say(W("c1 synced"));
        Next(Step::ClientWaitPutGo);
        return;
    }
    case Step::ClientWaitPutGo: {
        if (!DC::SeenHas(W("put go"))) {
            if (ClientExpired()) ClientFail("the host never said to put");
            return;
        }
        void* const ch = FindCharger();
        if (!ch) {
            if (ClientExpired()) ClientFail("this client has no charger copy");
            return;
        }
        if (!g_pressed) {
            if (!PrepareBattery(kPutCharge)) {
                if (ClientExpired()) ClientFail("the hand did not take the battery at charge 10");
                return;
            }
            if (!PressCharger(ch, kSlotPut)) {
                if (ClientExpired()) ClientFail("the charger's action 4 did not run");
                return;
            }
            g_pressed = true;
            UE_LOGI("%sclient: put a battery at %.0f into slot %d", kHead, kPutCharge, kSlotPut);
        }
        if (!MatchPut(ReadCharger(ch))) {
            if (ClientExpired()) ClientFail("this copy's slot 2 never took the battery");
            return;
        }
        DC::Say(W("c1 put done"));
        Next(Step::ClientWaitTakeGo);
        return;
    }
    case Step::ClientWaitTakeGo: {
        if (!DC::SeenHas(W("take go"))) {
            if (ClientExpired()) ClientFail("the host never said to take");
            return;
        }
        void* const ch = FindCharger();
        if (!ch) {
            if (ClientExpired()) ClientFail("this client's charger copy is gone");
            return;
        }
        g_inventoryBefore = CountAccumulators();
        if (!PressCharger(ch, kSlotPut)) {
            if (ClientExpired()) ClientFail("the take press did not run");
            return;
        }
        g_seenMs = 0;
        UE_LOGI("%sclient: asks to take slot %d (accumulators before %d)", kHead, kSlotPut, g_inventoryBefore);
        Next(Step::ClientWaitTakeDone);
        return;
    }
    case Step::ClientWaitTakeDone: {
        const ChargerRead r = ReadCharger(FindCharger());
        const bool stored = CountAccumulators() > g_inventoryBefore;
        if (MatchTake(r) && stored) {
            UE_LOGI("%sclient: slot %d emptied here and the battery is in the inventory (%d -> %d)", kHead, kSlotPut,
                    g_inventoryBefore, CountAccumulators());
            DC::Say(W("c1 take done"));
            return Next(Step::Done);
        }
        if (ClientExpired()) ClientFail("the take did not empty slot 2 and deliver its battery here");
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = Now();
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick(s, coop::players::Registry::Get().LocalPeerId());
}

void OnDisconnect() {
    if (g_step == Step::Done) return;
    g_step = Step::Arm;
    g_stepMs = 0;
    g_seenMs = 0;
    g_charger = nullptr;
    g_inventoryBefore = -1;
    g_pressed = false;
}

}  // namespace coop::dev::battery_charger_drill
