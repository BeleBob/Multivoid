// coop/dev/salt_drill.cpp -- see coop/dev/salt_drill.h.

#include "coop/dev/salt_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace coop::dev::salt_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;

constexpr const char* kVerdict = "salt_drill";
constexpr const char* kHead    = "[SALT-DRILL] ";
constexpr const wchar_t* kSaltClass = L"saltpile_C";
constexpr const wchar_t* kSaltPath  = L"/Game/objects/saltpile.saltpile_C";
constexpr float kMatchCm = 50.f;
constexpr int kRotDeg = 2;
constexpr float kOffsetX = 150.f, kOffsetZ = 30.f;
constexpr uint64_t kSettleMs = 500;     // a refused client dropHeart leaves the heart visible
constexpr uint64_t kMirrorMs = 15000;   // from the host's word to a mirror on the client
constexpr uint64_t kLaneMs = 5000;      // from the host's dropHeart word to the client's hidden heart
constexpr uint64_t kBoundMs = 240000;   // any wait; past it, INVALID

enum class Arm : uint8_t { Off, Run, Join };
Arm Mode() {
    static const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::salt_drill);
    static const Arm arm = v == "run" ? Arm::Run : v == "join" ? Arm::Join : Arm::Off;
    return arm;
}
int Slot() { return Mode() == Arm::Join ? 2 : 1; }   // the client that reports

int g_step = 0;
constexpr int kDone = 99;
uint64_t g_stepMs = 0, g_startMs = 0, g_waitMs = 0;
void* g_pile = nullptr;             // HOST: the pile this drill spawned
bool g_dropCalled = false;          // HOST join: dropHeart was called on it
void* g_mirror = nullptr;           // CLIENT: the copy this drill judges
int g_dist = 0, g_drot = 0, g_before = 0;
ue_wrap::FVector g_at{};            // CLIENT: the host's pile place
ue_wrap::FRotator g_rot{};          // CLIENT: the host's rotation

void Next(int s) { g_step = s; g_stepMs = ::GetTickCount64(); }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const std::string& s) { return std::string(kHead) + s; }
std::string Line(const char* s) { return "c" + std::to_string(Slot()) + " " + s; }
bool Heard(const std::string& s) { return DC::SeenHas(W(s)); }
void Tell(const std::string& s) {
    UE_LOGI("%ssays: %s", kHead, s.c_str());
    DC::Say(W(s));
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    if (g_pile && R::IsLive(g_pile)) E::DestroyActor(g_pile);
    g_pile = nullptr;
    Next(kDone);
}

int Cm(float v) { return static_cast<int>(std::lround(v)); }
int Deg(float v) { return static_cast<int>(std::lround(v)); }

float AngDiff(float a, float b) {
    float d = std::fmod(a - b, 360.f);
    if (d > 180.f) d -= 360.f;
    if (d < -180.f) d += 360.f;
    return std::fabs(d);
}
float RotDiff(const ue_wrap::FRotator& a, const ue_wrap::FRotator& b) {
    const float p = AngDiff(a.Pitch, b.Pitch), y = AngDiff(a.Yaw, b.Yaw), r = AngDiff(a.Roll, b.Roll);
    return p > y ? (p > r ? p : r) : (y > r ? y : r);
}

void* HeartComponent(void* pile) {
    const int32_t off = pile ? R::FindPropertyOffset(R::ClassOf(pile), L"heart") : -1;
    if (off < 0) return nullptr;
    void* comp = nullptr;
    std::memcpy(&comp, static_cast<const uint8_t*>(pile) + off, sizeof(comp));
    return comp && R::IsLive(comp) ? comp : nullptr;
}

bool HeartHidden(void* pile) {
    void* const heart = HeartComponent(pile);
    if (!heart) return false;
    int32_t off = -1;
    uint8_t mask = 0;
    if (!R::FindBoolProperty(R::ClassOf(heart), L"bHiddenInGame", off, mask)) return false;
    return (static_cast<const uint8_t*>(heart)[off] & mask) != 0;
}

bool CallDropHeart(void* pile) {
    if (!pile || !R::IsLive(pile)) return false;
    void* const fn = R::FindFunction(R::ClassOf(pile), L"dropHeart");
    if (!fn) return false;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && ue_wrap::Call(pile, f);
}

void* FindPileNear(const ue_wrap::FVector& at) {
    void* found[64];
    const int n = ue_wrap::world_instances::Find(kSaltClass, found, 64);
    for (int i = 0; i < n; ++i) {
        ue_wrap::FVector pos{};
        if (!found[i] || !R::IsLive(found[i]) || !E::TryGetActorLocation(found[i], pos)) continue;
        const float dx = pos.X - at.X, dy = pos.Y - at.Y, dz = pos.Z - at.Z;
        if (dx * dx + dy * dy + dz * dz <= kMatchCm * kMatchCm) return found[i];
    }
    return nullptr;
}

void* Me() { return coop::players::Registry::Get().Local(); }

bool SpawnHostPile() {
    void* cls = ue_wrap::object_index::ClassByName(kSaltClass);
    if (!cls) cls = ue_wrap::asset_load::LoadObjectByPath(kSaltPath);
    ue_wrap::FVector at{};
    if (!cls || !Me() || !E::TryGetActorLocation(Me(), at)) return false;
    at.X += kOffsetX;
    at.Z += kOffsetZ;
    const ue_wrap::FRotator rot{3.f, 35.f, 7.f};
    void* const a = E::BeginDeferredSpawn(cls, at, rot, 1);
    if (!a || !E::FinishDeferredSpawn(a, at, rot)) return false;
    g_pile = a;
    return true;
}

bool PileWord(const char* head, std::string& text) {
    ue_wrap::FVector at{};
    ue_wrap::FRotator rot{};
    if (!g_pile || !R::IsLive(g_pile) || !E::TryGetActorLocation(g_pile, at) || !E::TryGetActorRotation(g_pile, rot))
        return false;
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%d %d %d %d %d %d", Cm(at.X), Cm(at.Y), Cm(at.Z), Deg(rot.Pitch), Deg(rot.Yaw),
                  Deg(rot.Roll));
    text = std::string(head) + buf;
    return true;
}

bool Said(const std::string& head, int* v, int n) {
    std::string s;
    if (!DC::SeenRestOf(W(head), &s)) return false;
    const char* p = s.c_str();
    for (int i = 0; i < n; ++i) {
        int used = 0;
        if (std::sscanf(p, "%d%n", &v[i], &used) != 1) return false;
        p += used;
    }
    return true;
}

void HostTick(coop::net::Session* s) {
    const bool join = Mode() == Arm::Join;
    switch (g_step) {
    case 0:
        if (!Me() || !coop::host_world_settle::Settled()) return;
        if (!join && (!s->IsSlotWorldReady(Slot()) || !Heard(Line("ready")))) return;
        if (!g_pile && !SpawnHostPile()) return HostEnds(RV::Outcome::Invalid, "the host's saltpile_C could not be spawned");
        if (!HeartComponent(g_pile)) return;
        if (join) return Next(1);
        {
            std::string word;
            if (!PileWord("host at ", word)) return HostEnds(RV::Outcome::Invalid, "the host's pile cannot be read");
            Tell(word);
        }
        return Next(1);
    case 1:
        if (join) {
            if (!g_pile || !R::IsLive(g_pile)) return HostEnds(RV::Outcome::Invalid, "the host's pile went before its heart hid");
            if (!g_dropCalled) {
                if (!CallDropHeart(g_pile)) return HostEnds(RV::Outcome::Invalid, "the host's dropHeart did not resolve");
                g_dropCalled = true;
            }
            if (!HeartHidden(g_pile) || !s->IsSlotWorldReady(Slot())) return;
            std::string word;
            if (!PileWord("host join ", word)) return HostEnds(RV::Outcome::Invalid, "the host's pile cannot be read");
            Tell(word);
            return Next(2);
        }
        {
            if (!Heard(Line("found "))) return;
            int v[4] = {0, 0, 0, 0};
            if (!Said(Line("found "), v, 4)) return HostEnds(RV::Outcome::Invalid, "the client's found line did not come whole");
            if (v[0] > Cm(kMatchCm) || v[1] > kRotDeg || v[2] != 0 || v[3] != 0) {
                char why[160];
                std::snprintf(why, sizeof(why), "slot %d's mirror %d cm off, %d deg turned, heart hidden %d then %d",
                              Slot(), v[0], v[1], v[2], v[3]);
                return HostEnds(RV::Outcome::Fail, why);
            }
            if (!CallDropHeart(g_pile)) return HostEnds(RV::Outcome::Invalid, "the host's dropHeart did not resolve");
            Tell("host heart");
            return Next(2);
        }
    case 2:
        if (join) {
            if (!Heard(Line("found "))) return;
            int v[3] = {0, 0, 0};
            if (!Said(Line("found "), v, 3)) return HostEnds(RV::Outcome::Invalid, "the client's found line did not come whole");
            char why[170];
            std::snprintf(why, sizeof(why), "slot %d's join mirror %d cm off, %d deg turned, heart hidden %d",
                          Slot(), v[0], v[1], v[2]);
            const bool ok = v[0] <= Cm(kMatchCm) && v[1] <= kRotDeg && v[2] == 1;
            return HostEnds(ok ? RV::Outcome::Pass : RV::Outcome::Fail, why);
        }
        {
            if (!Heard(Line("heart "))) return;
            int h = -1;
            if (!Said(Line("heart "), &h, 1) || (h != 0 && h != 1)) return HostEnds(RV::Outcome::Invalid, "the client's heart line did not come whole");
            char why[200];
            std::snprintf(why, sizeof(why),
                          "slot %d's mirror matched within %d cm and %d deg, its own dropHeart stayed refused, and the host's hid its heart: %s",
                          Slot(), Cm(kMatchCm), kRotDeg, h == 1 ? "yes" : "no");
            return HostEnds(h == 1 ? RV::Outcome::Pass : RV::Outcome::Fail, why);
        }
    default:
        return;
    }
}

void ClientTick() {
    const bool join = Mode() == Arm::Join;
    switch (g_step) {
    case 0:
        if (!Me()) return;
        if (!join) Tell(Line("ready"));
        return Next(1);
    case 1: {
        std::string line;
        if (!DC::SeenRestOf(W(join ? "host join " : "host at "), &line)) return;
        int v[6] = {0, 0, 0, 0, 0, 0};
        if (std::sscanf(line.c_str(), "%d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6)
            return Next(kDone);
        g_at = ue_wrap::FVector{static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
        g_rot = ue_wrap::FRotator{static_cast<float>(v[3]), static_cast<float>(v[4]), static_cast<float>(v[5])};
        g_waitMs = ::GetTickCount64();
        return Next(2);
    }
    case 2: {
        void* const pile = FindPileNear(g_at);
        if (!pile) {
            if (::GetTickCount64() - g_waitMs < kMirrorMs) return;
            Tell(Line("found ") + (join ? "9999 999 0" : "9999 999 0 0"));
            return Next(kDone);
        }
        g_mirror = pile;
        ue_wrap::FVector pos{};
        ue_wrap::FRotator rot{};
        if (!E::TryGetActorLocation(pile, pos) || !E::TryGetActorRotation(pile, rot)) return;
        const float dx = pos.X - g_at.X, dy = pos.Y - g_at.Y, dz = pos.Z - g_at.Z;
        g_dist = Cm(std::sqrt(dx * dx + dy * dy + dz * dz));
        g_drot = Deg(RotDiff(rot, g_rot));
        if (join) {
            Tell(Line("found ") + std::to_string(g_dist) + " " + std::to_string(g_drot) + " " + (HeartHidden(pile) ? "1" : "0"));
            if (R::IsLive(pile)) E::DestroyActor(pile);
            g_mirror = nullptr;
            return Next(kDone);
        }
        g_before = HeartHidden(pile) ? 1 : 0;
        if (!CallDropHeart(pile)) return Next(kDone);
        return Next(3);
    }
    case 3:
        if (InStep() < kSettleMs) return;
        {
            void* const pile = g_mirror && R::IsLive(g_mirror) ? g_mirror : FindPileNear(g_at);
            const int after = pile && HeartHidden(pile) ? 1 : 0;
            Tell(Line("found ") + std::to_string(g_dist) + " " + std::to_string(g_drot) + " " + std::to_string(g_before) + " " +
                 std::to_string(after));
            return Next(4);
        }
    case 4:
        if (!Heard("host heart")) return;
        g_waitMs = ::GetTickCount64();
        return Next(5);
    case 5: {
        void* const pile = g_mirror && R::IsLive(g_mirror) ? g_mirror : nullptr;
        const bool hidden = pile && HeartHidden(pile);
        if (!hidden && ::GetTickCount64() - g_waitMs < kLaneMs) return;
        Tell(Line("heart ") + (hidden ? "1" : "0"));
        if (pile && R::IsLive(pile)) E::DestroyActor(pile);
        g_mirror = nullptr;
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
    } else if (coop::players::Registry::Get().LocalPeerId() == Slot() && coop::net_pump::HasAnnouncedWorldReady()) {
        ClientTick();
    }
}

void OnDisconnect() {
    if (Mode() == Arm::Off) return;
    g_step = 0;
    g_stepMs = 0;
    g_startMs = 0;
    g_waitMs = 0;
    g_pile = nullptr;
    g_dropCalled = false;
    g_mirror = nullptr;
    g_dist = g_drot = g_before = 0;
}

}  // namespace coop::dev::salt_drill
