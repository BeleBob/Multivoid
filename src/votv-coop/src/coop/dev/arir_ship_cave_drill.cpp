// coop/dev/arir_ship_cave_drill.cpp -- see coop/dev/arir_ship_cave_drill.h.
//
// Every step waits on an event: a marker the other peer sent behind the lane's own message (one ordered stream), or the
// join window's own edge. A bound only says INVALID; a FAIL is said where it is known.

#include "coop/dev/arir_ship_cave_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_marker.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/props/prop_snapshot.h"
#include "coop/save/join_window_baseline.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/arir_ship_sync.h"
#include "coop/world/cave_rock_sync.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_component.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::arir_ship_cave_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DM = coop::dev::drill_marker;
namespace RV = coop::rig_verdict;

constexpr const char* kTag  = "ariral-ship-cave";
constexpr const char* kHead = "[ARIR-SHIP-CAVE-DRILL] ";
constexpr const wchar_t* kShipClass    = L"arirShipAppear_C";
constexpr const wchar_t* kSpawnerClass = L"antibreatherSPawner_C";
constexpr uint64_t kBoundMs = 90000;
constexpr uint64_t kCaveOpenSettleMs = 1000;
constexpr uint64_t kCaveCloseSettleMs = 1500;

enum class Arm : uint8_t { Off, Ship, Cave, Join };

// Words under tag kArirShipCave. HOST to slot 1: kEnded, kGo (the lane's message is ahead of it). Slot 1 to HOST:
// kEnded, kReady (the cave arm's rock is open here), its ship read, its cave read and its join read.
constexpr uint32_t kEnded = 1, kGo = 2, kReady = 3, kShipOn = 4, kShipOff = 5, kCaveClosed = 6, kCaveOpen = 7,
                   kJoinGood = 8, kJoinBad = 9;

coop::net::Session* g_session = nullptr;
bool g_started = false, g_ended = false, g_host = false;
uint32_t g_markBase = 0;
uint32_t g_shipBase = 0, g_shipJoinBase = 0, g_caveJoinBase = 0;
int g_step = 0;
uint64_t g_stepAt = 0;

Arm CurrentArm() {
    static const Arm arm = [] {
        const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::arir_ship_cave_drill);
        return v == "ship" ? Arm::Ship : v == "cave" ? Arm::Cave : v == "join" ? Arm::Join : Arm::Off;
    }();
    return arm;
}

uint64_t Now() { return ::GetTickCount64(); }
void Go(int step) { g_step = step; g_stepAt = Now(); }

void Fact(const char* fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    UE_LOGI("%s%c %s", kHead, g_host ? 'H' : 'C', buf);
}

void Say(uint32_t word) {
    if (g_host) DM::SendToSlot(*g_session, 1, DM::Tag::kArirShipCave, word);
    else DM::Send(*g_session, DM::Tag::kArirShipCave, word);
}

void End(RV::Outcome o, const char* fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    RV::Say(kTag, o, "%s", buf);
    if (g_session) Say(kEnded);
    g_ended = true;
}

bool Late(const char* what) {
    if (Now() - g_stepAt <= kBoundMs) return false;
    End(RV::Outcome::Invalid, "%s did not come within %llu s", what, static_cast<unsigned long long>(kBoundMs / 1000));
    return true;
}

uint32_t PeerWord(uint32_t lo, uint32_t hi) {
    const uint32_t n = DM::Count(DM::Tag::kArirShipCave) - g_markBase;
    for (uint32_t k = 0; k < n; ++k) {
        const uint32_t w = DM::TokenAt(DM::Tag::kArirShipCave, g_markBase + k);
        if (w >= lo && w <= hi) return w;
    }
    return 0;
}

bool Live(void* o) { return o && R::IsLive(o) && !R::NameStartsWith(R::NameOf(o), L"Default__"); }

void* FirstOf(const wchar_t* cls) {
    void* found[8] = {};
    const int32_t n = ue_wrap::world_instances::Find(cls, found, 8);
    for (int32_t i = 0; i < n; ++i)
        if (Live(found[i])) return found[i];
    return nullptr;
}

bool ShipVisible(void* ship) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!ship || !R::FindBoolProperty(R::ClassOf(ship), L"visible", off, mask)) return false;
    return (static_cast<const uint8_t*>(ship)[off] & mask) != 0;
}

bool TriggerShip(void* ship) {
    ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(ship), L"runTrigger"));
    return f.valid() && f.Set<void*>(L"owner", ship) && f.Set<int32_t>(L"index", 0) && ue_wrap::Call(ship, f);
}

void* Rock(void* spawner) {
    const int32_t off = spawner ? R::FindPropertyOffset(R::ClassOf(spawner), L"blockRock") : -1;
    if (off < 0) return nullptr;
    void* const c = *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(spawner) + off);
    return c && R::IsLive(c) ? c : nullptr;
}

bool CaveClosed(void* spawner, bool& out) {
    void* const rock = Rock(spawner);
    int32_t off = -1;
    uint8_t mask = 0;
    if (!rock || !R::FindBoolProperty(R::ClassOf(rock), L"bVisible", off, mask)) return false;
    out = (static_cast<const uint8_t*>(rock)[off] & mask) != 0;
    return true;
}

bool SetCave(void* spawner, bool closed) {
    void* const rock = Rock(spawner);
    if (!rock || !E::SetComponentVisible(rock, closed, true)) return false;
    ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(rock), L"SetCollisionEnabled"));
    return f.valid() && f.Set<uint8_t>(L"NewType", closed ? 3 : 0) && ue_wrap::Call(rock, f);
}

bool ReadyForNonJoin(coop::net::Session& s) {
    return s.IsSlotWorldReady(1) && coop::prop_snapshot::IsBracketClosed(1) &&
           !coop::join_window_baseline::IsLateWindowOpen(1);
}

// ---- HOST ----
void HostTick(coop::net::Session& s) {
    const Arm arm = CurrentArm();
    switch (g_step) {
    case 0:
        if (arm == Arm::Join) {
            if (s.IsSlotWorldReady(1)) return End(RV::Outcome::Invalid, "slot 1 was in the world before the states were set");
            void* const ship = FirstOf(kShipClass);
            void* const sp = FirstOf(kSpawnerClass);
            if (!ship || !sp) return End(RV::Outcome::Invalid, "no Ariral ship or Antibreather spawner stands here");
            if (!TriggerShip(ship) || !SetCave(sp, true))
                return End(RV::Outcome::Invalid, "the ship's trigger or the cave's rock did not run");
            Fact("the ship is up and the cave is shut before the join");
        }
        return Go(1);
    case 1: {
        if (!ReadyForNonJoin(s)) return;
        if (arm == Arm::Ship) {
            void* const ship = FirstOf(kShipClass);
            if (!ship) return End(RV::Outcome::Invalid, "no Ariral ship stands in the host's world");
            if (!TriggerShip(ship)) return End(RV::Outcome::Invalid, "the ship's trigger did not run");
            if (coop::arir_ship_sync::DevSentCount() == g_shipBase)
                return End(RV::Outcome::Fail, "the host's ship trigger sent no EventCue");
            Fact("the ship's trigger ran (visible=%d)", ShipVisible(ship) ? 1 : 0);
            Say(kGo);
            return Go(4);
        }
        if (arm == Arm::Cave) {
            if (!PeerWord(kReady, kReady)) return void(Late("slot 1's ready word"));
            void* const sp = FirstOf(kSpawnerClass);
            if (!sp) return End(RV::Outcome::Invalid, "no Antibreather spawner stands in the host's world");
            if (!SetCave(sp, false)) return End(RV::Outcome::Invalid, "the cave's rock did not open here");
            Fact("the cave's rock is open on the host");
            return Go(2);
        }
        if (coop::arir_ship_sync::DevJoinSentCount() == g_shipJoinBase)
            return End(RV::Outcome::Fail, "the join sent no Ariral ship cue");
        if (coop::cave_rock_sync::DevJoinSentCount() == g_caveJoinBase)
            return End(RV::Outcome::Fail, "the join sent no cave rock state");
        void* const ship = FirstOf(kShipClass);
        void* const sp = FirstOf(kSpawnerClass);
        if (!ship || !sp || !ShipVisible(ship)) return End(RV::Outcome::Invalid, "the host's ship or cave is not set");
        bool closed = false;
        if (!CaveClosed(sp, closed) || !closed) return End(RV::Outcome::Invalid, "the host's cave rock is not shut");
        Say(kGo);
        return Go(4);
    }
    case 2:
        if (Now() - g_stepAt < kCaveOpenSettleMs) return;
        {
            void* const sp = FirstOf(kSpawnerClass);
            if (!sp || !SetCave(sp, true)) return End(RV::Outcome::Invalid, "the cave's rock did not shut here");
            Fact("the cave's rock is shut on the host");
        }
        return Go(3);
    case 3:
        if (Now() - g_stepAt < kCaveCloseSettleMs) return;
        Say(kGo);
        return Go(4);
    case 4: {
        if (arm == Arm::Ship) {
            const uint32_t w = PeerWord(kShipOn, kShipOff);
            if (!w) return void(Late("slot 1's ship read"));
            if (w != kShipOn) return End(RV::Outcome::Fail, "the host's ship was raised and slot 1's copy is hidden");
            return End(RV::Outcome::Pass, "the host's ship was raised and slot 1's copy is visible");
        }
        if (arm == Arm::Cave) {
            const uint32_t w = PeerWord(kCaveClosed, kCaveOpen);
            if (!w) return void(Late("slot 1's cave read"));
            if (w != kCaveClosed) return End(RV::Outcome::Fail, "the host's rock is shut and slot 1's rock is open");
            return End(RV::Outcome::Pass, "the host's rock is shut and slot 1's rock is shut");
        }
        const uint32_t w = PeerWord(kJoinGood, kJoinBad);
        if (!w) return void(Late("slot 1's join read"));
        if (w != kJoinGood) return End(RV::Outcome::Fail, "the joiner lacks the host's ship or cave rock");
        return End(RV::Outcome::Pass, "the joiner got the host's ship and cave rock");
    }
    default:
        return;
    }
}

// ---- CLIENT (slot 1) ----
void ClientTick(coop::net::Session&) {
    const Arm arm = CurrentArm();
    switch (g_step) {
    case 0:
        if (!coop::net_pump::HasAnnouncedWorldReady() || coop::join_progress::CurrentPhase() != coop::join_progress::Phase::Idle)
            return;
        if (arm == Arm::Cave) {
            void* const sp = FirstOf(kSpawnerClass);
            if (!sp) return End(RV::Outcome::Invalid, "no Antibreather spawner stands here");
            if (!SetCave(sp, false)) return End(RV::Outcome::Invalid, "the cave's rock did not open here");
            Say(kReady);
            Fact("the cave's rock is open here -- ready");
            return Go(2);
        }
        return Go(1);
    case 1: {
        if (!PeerWord(kGo, kGo)) return void(Late("the host's go word"));
        if (arm == Arm::Ship) {
            void* const ship = FirstOf(kShipClass);
            if (!ship) return End(RV::Outcome::Invalid, "no Ariral ship stands here");
            const bool vis = ShipVisible(ship);
            Fact("its ship reads visible=%d", vis ? 1 : 0);
            Say(vis ? kShipOn : kShipOff);
            return Go(9);
        }
        void* const ship = FirstOf(kShipClass);
        void* const sp = FirstOf(kSpawnerClass);
        if (!ship || !sp) return End(RV::Outcome::Invalid, "no Ariral ship or Antibreather spawner stands here");
        bool closed = false;
        const bool vis = ShipVisible(ship);
        const bool okClosed = CaveClosed(sp, closed);
        const bool good = vis && okClosed && closed;
        Fact("after the join its ship visible=%d and its rock closed=%d", vis ? 1 : 0, okClosed && closed ? 1 : 0);
        Say(good ? kJoinGood : kJoinBad);
        return Go(9);
    }
    case 2: {
        if (!PeerWord(kGo, kGo)) return void(Late("the host's go word"));
        void* const sp = FirstOf(kSpawnerClass);
        if (!sp) return End(RV::Outcome::Invalid, "the Antibreather spawner vanished");
        bool closed = false;
        if (!CaveClosed(sp, closed)) return End(RV::Outcome::Invalid, "the cave's rock does not read here");
        Fact("its cave rock reads closed=%d", closed ? 1 : 0);
        Say(closed ? kCaveClosed : kCaveOpen);
        return Go(9);
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (!session || CurrentArm() == Arm::Off) return;
    g_session = session;
    if (!g_started) {
        g_started = true;
        g_host = session->role() == coop::net::Role::Host;
        DM::Enable();
        g_markBase = DM::Count(DM::Tag::kArirShipCave);
        g_shipBase = coop::arir_ship_sync::DevSentCount();
        g_shipJoinBase = coop::arir_ship_sync::DevJoinSentCount();
        g_caveJoinBase = coop::cave_rock_sync::DevJoinSentCount();
        Go(0);
    }
    if (g_ended) return;
    if (PeerWord(kEnded, kEnded)) {
        Fact("the other peer said its verdict -- this one stops");
        g_ended = true;
        return;
    }
    if (g_host) HostTick(*session);
    else if (coop::players::Registry::Get().LocalPeerId() == 1) ClientTick(*session);
}

void OnDisconnect() {
    g_session = nullptr;
    g_started = false;
    g_ended = false;
    g_host = false;
    g_markBase = 0;
    g_shipBase = 0;
    g_shipJoinBase = 0;
    g_caveJoinBase = 0;
    g_step = 0;
    g_stepAt = 0;
}

}  // namespace coop::dev::arir_ship_cave_drill
