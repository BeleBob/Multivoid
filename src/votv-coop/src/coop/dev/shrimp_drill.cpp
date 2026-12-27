// coop/dev/shrimp_drill.cpp -- see coop/dev/shrimp_drill.h.

#include "coop/dev/shrimp_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/props/shrimp_eater_authority.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/actors/prop_flags.h"
#include "ue_wrap/actors/save_record.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_singleton.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace coop::dev::shrimp_drill {
namespace {

namespace R   = ue_wrap::reflection;
namespace E   = ue_wrap::engine;
namespace DC  = coop::dev::drill_chat;
namespace RV  = coop::rig_verdict;
namespace SR  = ue_wrap::save_record;
namespace SEA = coop::shrimp_eater_authority;

constexpr const char* kVerdict = "shrimp_drill";
constexpr const char* kHead    = "[SHRIMP-DRILL] ";
constexpr const wchar_t* kMasterClass = L"shrimpEaterMaster_C";
constexpr const wchar_t* kShrimpClass = L"prop_food_shrimp_C";
constexpr float kNearCm    = 200.f;      // the first shrimp, beside slot 1's eye
constexpr float kSeenCm    = 15000.f;    // in slot 1's view, past the lane's 100 m near check
constexpr float kAllowedCm = 40000.f;    // past the lane's 300 m view
constexpr uint64_t kViewSettleMs  = 1200;  // two of the lane's 500 ms view reads after the shrimp stands
constexpr uint64_t kAllowSettleMs = 1000;  // one read that must not mark the far shrimp
constexpr uint64_t kBoundMs       = 240000;

enum class Arm : uint8_t { Off, Run };
Arm Mode() {
    static const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::shrimp_drill);
    static const Arm arm = v == "run" ? Arm::Run : Arm::Off;
    return arm;
}

int g_step = 0;
constexpr int kDone = 99;
uint64_t g_stepMs = 0, g_startMs = 0;

// HOST
void* g_master = nullptr;
int32_t g_shrimpsOff = -1;
bool g_savedArr = false;
std::vector<void*> g_origShrimps;
bool g_savedLast = false;
ue_wrap::FVector g_origLast{};
std::vector<void*> g_spawned;

void Next(int s) { g_step = s; g_stepMs = ::GetTickCount64(); }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const char* s) { return std::string(kHead) + s; }
bool Heard(const char* s) { return DC::SeenHas(W(s)); }
void Tell(const char* s) {
    UE_LOGI("%ssays: %s", kHead, s);
    DC::Say(W(s));
}
void* Me() { return coop::players::Registry::Get().Local(); }

void Pin(void* /*ctx*/, void* actor) { ue_wrap::prop::WriteFrozen(actor, true); }

bool LiveMaster(void*& out) {
    for (void* m : R::FindObjectsByClass(kMasterClass)) {
        if (m && R::IsLive(m) && !R::NameStartsWith(R::NameOf(m), L"Default__")) { out = m; return true; }
    }
    return false;
}

bool CallEat(void* master) {
    if (!master || !R::IsLive(master)) return false;
    void* const fn = R::FindFunction(R::ClassOf(master), L"eat");
    if (!fn) return false;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && ue_wrap::Call(master, f);
}

bool SetLastLoc(void* master, const ue_wrap::FVector& at) {
    const int32_t off = master ? R::FindPropertyOffset(R::ClassOf(master), L"lastloc") : -1;
    if (off < 0) return false;
    std::memcpy(static_cast<uint8_t*>(master) + off, &at, sizeof(at));
    return true;
}

bool PutShrimps(void* gm, void* one) {
    return gm && g_shrimpsOff >= 0 && SR::ReplaceArray(gm, g_shrimpsOff, &one, 1, sizeof(void*));
}

void* SpawnShrimp(const ue_wrap::FVector& at) {
    void* const a = ue_wrap::item_spawn::Spawn(kShrimpClass, at, &Pin, nullptr);
    if (a) g_spawned.push_back(a);
    return a;
}

void Restore() {
    void* const gm = ue_wrap::world_singleton::Gamemode();
    if (gm && g_shrimpsOff >= 0 && g_savedArr)
        SR::ReplaceArray(gm, g_shrimpsOff, g_origShrimps.empty() ? nullptr : g_origShrimps.data(),
                         static_cast<int32_t>(g_origShrimps.size()), sizeof(void*));
    g_savedArr = false;
    if (g_master && R::IsLive(g_master) && g_savedLast) SetLastLoc(g_master, g_origLast);
    g_savedLast = false;
    for (void* a : g_spawned)
        if (a && R::IsLive(a)) E::DestroyActor(a);
    g_spawned.clear();
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost %s: %s", kHead, o == RV::Outcome::Pass ? "PASS" : o == RV::Outcome::Fail ? "FAIL" : "INVALID",
            why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Restore();
    g_master = nullptr;
    g_shrimpsOff = -1;
    Next(kDone);
}

bool Slot1EyeAim(ue_wrap::FVector& eye, ue_wrap::FVector& aim) {
    coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
    if (!rp || !rp->valid() || !rp->HasPose() || !rp->TryGetEyePosition(eye)) return false;
    aim = rp->GetLatestAimDirection();
    const float len = std::sqrt(aim.X * aim.X + aim.Y * aim.Y + aim.Z * aim.Z);
    if (len < 0.5f) return false;
    aim.X /= len; aim.Y /= len; aim.Z /= len;
    return true;
}

bool At(void* actor, ue_wrap::FVector& out) {
    return actor && R::IsLive(actor) && E::TryGetActorLocation(actor, out);
}

std::string Fmt(const char* what, const SEA::DrillStats& a, const SEA::DrillStats& b) {
    char buf[220];
    std::snprintf(buf, sizeof(buf), "%s: refused client %u near %u seen %u, allowed %u (delta %u %u %u %u)", what,
                  a.clientRefused, a.hostNear, a.hostSeen, a.hostAllowed,
                  b.clientRefused - a.clientRefused, b.hostNear - a.hostNear, b.hostSeen - a.hostSeen,
                  b.hostAllowed - a.hostAllowed);
    return buf;
}

bool Delta(const SEA::DrillStats& a, const SEA::DrillStats& b, uint32_t nearD, uint32_t seenD, uint32_t allowD) {
    return b.clientRefused == a.clientRefused && b.hostNear == a.hostNear + nearD &&
           b.hostSeen == a.hostSeen + seenD && b.hostAllowed == a.hostAllowed + allowD;
}

// HOST: one eat call with the last spot and the array set; judges the gate's delta for the leg.
bool CallAndJudge(const char* leg, void* shrimp, const ue_wrap::FVector& at, uint32_t nearD, uint32_t seenD,
                  uint32_t allowD, std::string& why) {
    if (!SetLastLoc(g_master, at)) { why = std::string(leg) + ": lastloc did not resolve"; return false; }
    if (!PutShrimps(ue_wrap::world_singleton::Gamemode(), shrimp)) {
        why = std::string(leg) + ": gamemode.shrimps could not be set";
        return false;
    }
    const SEA::DrillStats before = SEA::Stats();
    if (!CallEat(g_master)) { why = std::string(leg) + ": eat did not resolve"; return false; }
    const SEA::DrillStats after = SEA::Stats();
    if (!Delta(before, after, nearD, seenD, allowD)) { why = Fmt(leg, before, after); return false; }
    UE_LOGI("%s%s ok -- %s", kHead, leg, Fmt(leg, before, after).c_str());
    return true;
}

void StageShrimp(void* shrimp, const ue_wrap::FVector& pos) {
    SetLastLoc(g_master, pos);
    PutShrimps(ue_wrap::world_singleton::Gamemode(), shrimp);
}

void HostTick(coop::net::Session* s) {
    switch (g_step) {
    case 0: {
        if (!Me() || !coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !Heard("c1 ready")) return;
        if (!SEA::Stats().watchLive) return;
        if (!g_master) {
            void* master = nullptr;
            if (!LiveMaster(master)) return;
            void* const gm = ue_wrap::world_singleton::Gamemode();
            if (!gm) { HostEnds(RV::Outcome::Invalid, "the gamemode is not resolved"); return; }
            const int32_t off = R::FindPropertyOffset(R::ClassOf(gm), L"shrimps");
            if (off < 0) { HostEnds(RV::Outcome::Invalid, "gamemode.shrimps did not resolve"); return; }
            const SR::Arr cur = SR::ReadArr(gm, off);
            if (cur.num < 0 || cur.num > 4096) {
                HostEnds(RV::Outcome::Invalid, "gamemode.shrimps has an implausible count");
                return;
            }
            std::vector<void*> orig;
            orig.reserve(static_cast<size_t>(cur.num));
            for (int32_t i = 0; i < cur.num; ++i) {
                void* p = nullptr;
                std::memcpy(&p, cur.data + static_cast<size_t>(i) * sizeof(void*), sizeof(p));
                orig.push_back(p);
            }
            const int32_t lastOff = R::FindPropertyOffset(R::ClassOf(master), L"lastloc");
            if (lastOff < 0) { HostEnds(RV::Outcome::Invalid, "lastloc did not resolve"); return; }
            std::memcpy(&g_origLast, static_cast<const uint8_t*>(master) + lastOff, sizeof(g_origLast));
            g_master = master;
            g_shrimpsOff = off;
            g_origShrimps = orig;
            g_savedArr = true;
            g_savedLast = true;
        }
        Tell("host client");
        return Next(1);
    }
    case 1: {
        if (!Heard("c1 client ")) return;
        std::string rest;
        if (!DC::SeenRestOf(W("c1 client "), &rest)) return;
        if (rest == "1") {
            UE_LOGI("%shost: the client's own eat was refused", kHead);
            return Next(2);
        }
        if (rest == "0") return HostEnds(RV::Outcome::Fail, "the client's own eat was not refused");
        if (rest == "-1") return HostEnds(RV::Outcome::Invalid, "the client could not call its own eat");
        return HostEnds(RV::Outcome::Invalid, "the client's word did not parse: " + rest);
    }
    case 2: {
        ue_wrap::FVector eye{}, aim{};
        if (!Slot1EyeAim(eye, aim)) return;
        const ue_wrap::FVector at{eye.X + kNearCm, eye.Y, eye.Z};
        void* const shrimp = SpawnShrimp(at);
        if (!shrimp) return HostEnds(RV::Outcome::Invalid, "the near shrimp could not be spawned");
        ue_wrap::FVector pos{};
        if (!At(shrimp, pos)) return HostEnds(RV::Outcome::Invalid, "the near shrimp's place could not be read");
        std::string why;
        if (!CallAndJudge("near", shrimp, pos, 1, 0, 0, why)) return HostEnds(RV::Outcome::Fail, why);
        return Next(3);
    }
    case 3: {
        ue_wrap::FVector eye{}, aim{};
        if (!Slot1EyeAim(eye, aim)) return;
        const ue_wrap::FVector at{eye.X + aim.X * kSeenCm, eye.Y + aim.Y * kSeenCm, eye.Z + aim.Z * kSeenCm};
        void* const shrimp = SpawnShrimp(at);
        if (!shrimp) return HostEnds(RV::Outcome::Invalid, "the seen shrimp could not be spawned");
        ue_wrap::FVector pos{};
        if (!At(shrimp, pos)) return HostEnds(RV::Outcome::Invalid, "the seen shrimp's place could not be read");
        StageShrimp(shrimp, pos);
        return Next(4);
    }
    case 4: {
        if (InStep() < kViewSettleMs) return;
        const SEA::DrillStats before = SEA::Stats();
        if (!CallEat(g_master)) return HostEnds(RV::Outcome::Invalid, "eat did not resolve");
        const SEA::DrillStats after = SEA::Stats();
        if (!Delta(before, after, 0, 1, 0)) return HostEnds(RV::Outcome::Fail, Fmt("seen", before, after));
        UE_LOGI("%sseen ok -- %s", kHead, Fmt("seen", before, after).c_str());
        return Next(5);
    }
    case 5: {
        ue_wrap::FVector eye{}, aim{};
        if (!Slot1EyeAim(eye, aim)) return;
        const ue_wrap::FVector at{eye.X + aim.X * kAllowedCm, eye.Y + aim.Y * kAllowedCm, eye.Z + aim.Z * kAllowedCm};
        void* const shrimp = SpawnShrimp(at);
        if (!shrimp) return HostEnds(RV::Outcome::Invalid, "the far shrimp could not be spawned");
        ue_wrap::FVector pos{};
        if (!At(shrimp, pos)) return HostEnds(RV::Outcome::Invalid, "the far shrimp's place could not be read");
        StageShrimp(shrimp, pos);
        return Next(6);
    }
    case 6: {
        if (InStep() < kAllowSettleMs) return;
        const SEA::DrillStats before = SEA::Stats();
        if (!CallEat(g_master)) return HostEnds(RV::Outcome::Invalid, "eat did not resolve");
        const SEA::DrillStats after = SEA::Stats();
        if (!Delta(before, after, 0, 0, 1)) return HostEnds(RV::Outcome::Fail, Fmt("allowed", before, after));
        UE_LOGI("%sallowed ok -- %s", kHead, Fmt("allowed", before, after).c_str());
        return HostEnds(RV::Outcome::Pass,
                        "the client's eat was refused; the host's was refused near and seen, and let through far");
    }
    default:
        return;
    }
}

void ClientTick() {
    switch (g_step) {
    case 0:
        if (!Me() || !coop::net_pump::HasAnnouncedWorldReady()) return;
        if (!SEA::Stats().watchLive) return;
        Tell("c1 ready");
        return Next(1);
    case 1: {
        if (!Heard("host client")) return;
        void* master = nullptr;
        if (!LiveMaster(master)) { Tell("c1 client -1"); return Next(kDone); }
        const SEA::DrillStats before = SEA::Stats();
        if (!CallEat(master)) { Tell("c1 client -1"); return Next(kDone); }
        const SEA::DrillStats after = SEA::Stats();
        Tell(after.clientRefused > before.clientRefused ? "c1 client 1" : "c1 client 0");
        return Next(kDone);
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (Mode() == Arm::Off || !s || !s->running() || !s->connected() || g_step == kDone) return;
    Heard("arm");   // arms the chat record so a line said later is never missed
    if (!g_startMs) g_startMs = ::GetTickCount64();
    if (s->role() == coop::net::Role::Host) {
        if (::GetTickCount64() - g_startMs > kBoundMs) return HostEnds(RV::Outcome::Invalid, "the drill ran past its bound");
        if (coop::host_world_settle::Settled()) HostTick(s);
    } else if (coop::players::Registry::Get().LocalPeerId() == 1) {
        ClientTick();
    }
}

void OnDisconnect() {
    if (Mode() == Arm::Off) return;
    g_step = 0;
    g_stepMs = 0;
    g_startMs = 0;
    g_master = nullptr;
    g_shrimpsOff = -1;
    g_savedArr = false;
    g_origShrimps.clear();
    g_savedLast = false;
    g_spawned.clear();
}

}  // namespace coop::dev::shrimp_drill
