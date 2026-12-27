// coop/dev/garbage_gun_drill.cpp -- see coop/dev/garbage_gun_drill.h.

#include "coop/dev/garbage_gun_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/dev/drill_hand.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "coop/props/garbage_gun_sync.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace coop::dev::garbage_gun_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace GG = coop::garbage_gun_sync;
using ue_wrap::FVector;

constexpr const char* kTag  = "garbage_gun";
constexpr const char* kHead = "[GARBAGE-GUN] ";
constexpr const char* kChat = "garbgun ";
constexpr const wchar_t* kGunClass = L"prop_garbageGun_C";
constexpr const wchar_t* kClump    = L"prop_garbageClump_C";
constexpr float    kNearMadeCm = 1500.f;  // a freshly made clump, near the start the lane reported
constexpr uint64_t kBoundMs    = 120000;

enum class Arm : uint8_t { Off, Run };
Arm Mode() {
    static const Arm a = [] {
        const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::garbage_gun_drill);
        return v == "run" ? Arm::Run : Arm::Off;
    }();
    return a;
}

enum class Step : uint8_t {
    Wait, HostWaitShot, HostWaitMade, HostWaitSeen,
    ClientTake, ClientHeld, ClientFire, ClientWaitMade, ClientWaitMirror, Done,
};
Step g_step = Step::Wait;
uint64_t g_stepMs = 0;
GG::DrillStats g_base{};
std::vector<void*> g_before;
float g_madeX = 0.f, g_madeY = 0.f, g_madeZ = 0.f;

void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
bool Expired() { return g_stepMs && ::GetTickCount64() - g_stepMs > kBoundMs; }
void* Me() { return coop::players::Registry::Get().Local(); }
bool Heard(const char* s) { return DC::SeenHas(std::string(kChat) + s); }
void Say(const std::string& line) { DC::Say(std::string(kChat) + line); }

std::vector<void*> Clumps() {
    std::vector<void*> v;
    for (void* o : R::FindObjectsByClass(kClump))
        if (o && R::IsLive(o) && R::ClassOf(o) && R::NameEquals(R::NameOf(R::ClassOf(o)), kClump)) v.push_back(o);
    return v;
}
bool Has(const std::vector<void*>& v, void* p) { return std::find(v.begin(), v.end(), p) != v.end(); }
float Dist(const FVector& a, const FVector& b) {
    const float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void HostEnd(RV::Outcome o, const std::string& why) {
    if (o == RV::Outcome::Pass) UE_LOGI("%shost: %s", kHead, why.c_str());
    else UE_LOGW("%shost: %s", kHead, why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
    if (o != RV::Outcome::Pass) Say("host done");
    g_step = Step::Done;
}

void ClientEnd(RV::Outcome o, const std::string& why) {
    if (o == RV::Outcome::Pass) UE_LOGI("%sclient: %s", kHead, why.c_str());
    else UE_LOGW("%sclient: %s", kHead, why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
    if (o != RV::Outcome::Pass) Say("c1 fail " + why);
    g_step = Step::Done;
}

bool CallUse(void* gun, void* player) {
    void* const fn = gun ? R::FindDispatchFunctionCached(R::ClassOf(gun), L"playerHandUse_LMB") : nullptr;
    if (!fn) return false;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<void*>(L"player", player) && ue_wrap::Call(gun, f);
}

// The list_props row a garbage gun carries, from its class default object's `name`; "garbagegun" when unread.
std::wstring GunRow() {
    void* const cdo = R::FindClassDefaultObject(kGunClass);
    static R::InstanceOffset sName(L"name");
    const int32_t off = cdo ? sName.Of(cdo) : -1;
    if (off >= 0) {
        const R::FName& n = *reinterpret_cast<const R::FName*>(static_cast<const uint8_t*>(cdo) + off);
        std::wstring s = R::ToString(n);
        if (!s.empty() && s != L"None") return s;
    }
    return L"garbagegun";
}

void HostTick(coop::net::Session& s) {
    std::string rest;
    if (g_step != Step::Wait && DC::SeenRestOf(std::string(kChat) + "c1 fail ", &rest)) {
        UE_LOGI("%shost: the client ended the run: %s", kHead, rest.c_str());
        g_step = Step::Done;
        return;
    }
    switch (g_step) {
    case Step::Wait: {
        if (!Me() || !coop::host_world_settle::Settled() || !s.IsSlotWorldReady(1) || !Heard("c1 ready")) return;
        g_base = GG::Stats();
        Say("host ready");
        UE_LOGI("%shost: ready", kHead);
        Next(Step::HostWaitShot);
        return;
    }
    case Step::HostWaitShot: {
        if (Heard("c1 fired")) {
            UE_LOGI("%shost: the client fired its garbage gun", kHead);
            Next(Step::HostWaitMade);
            return;
        }
        if (Expired()) HostEnd(RV::Outcome::Invalid, "the client never fired its garbage gun");
        return;
    }
    case Step::HostWaitMade: {
        const GG::DrillStats now = GG::Stats();
        if (now.hostSpawnFailed > g_base.hostSpawnFailed)
            return HostEnd(RV::Outcome::Fail, "the host could not make the client's clump");
        if (now.hostRefusedReach > g_base.hostRefusedReach)
            return HostEnd(RV::Outcome::Fail, "the host refused the client's clump as not within reach");
        if (now.hostRefusedGap > g_base.hostRefusedGap)
            return HostEnd(RV::Outcome::Fail, "the host refused the client's clump as too soon");
        if (now.hostMade > g_base.hostMade) {
            const FVector made{now.lastMadeX, now.lastMadeY, now.lastMadeZ};
            ue_wrap::FVector at{};
            for (void* o : Clumps()) {
                if (!E::TryGetActorLocation(o, at) || Dist(at, made) > kNearMadeCm) continue;
                g_madeX = made.X;
                g_madeY = made.Y;
                g_madeZ = made.Z;
                char line[96];
                std::snprintf(line, sizeof(line), "host made %.0f %.0f %.0f", made.X, made.Y, made.Z);
                Say(line);
                UE_LOGI("%shost: made the client's clump at (%.0f, %.0f, %.0f)", kHead, made.X, made.Y, made.Z);
                Next(Step::HostWaitSeen);
                return;
            }
        }
        if (Expired()) HostEnd(RV::Outcome::Invalid, "the host never made the client's clump");
        return;
    }
    case Step::HostWaitSeen: {
        if (Heard("c1 saw"))
            return HostEnd(RV::Outcome::Pass,
                           "the client's garbage gun clump was removed on the client and made by the host, and the host's clump reached the client");
        if (Heard("c1 no-mirror")) {
            UE_LOGI("%shost: the client did not see the host's clump", kHead);
            g_step = Step::Done;
            return;
        }
        if (Expired()) HostEnd(RV::Outcome::Invalid, "the client never reported seeing the host's clump");
        return;
    }
    default:
        return;
    }
}

void ClientTick(coop::net::Session& s) {
    (void)s;
    if (g_step != Step::Wait && Heard("host done")) {
        UE_LOGI("%sclient: the host ended the run", kHead);
        g_step = Step::Done;
        return;
    }
    switch (g_step) {
    case Step::Wait: {
        if (!Me() || !coop::net_pump::HasAnnouncedWorldReady()) return;
        Say("c1 ready");
        UE_LOGI("%sclient: ready", kHead);
        Next(Step::ClientTake);
        return;
    }
    case Step::ClientTake: {
        if (!ue_wrap::item_spawn::LoadedClass(kGunClass))
            return ClientEnd(RV::Outcome::Invalid, "the garbage gun class did not load");
        const std::wstring row = GunRow();
        if (!coop::dev::drill_hand::TakeIntoHandNow(row.c_str(), kGunClass))
            return ClientEnd(RV::Outcome::Invalid, "the hand could not take the garbage gun");
        Next(Step::ClientHeld);
        return;
    }
    case Step::ClientHeld: {
        void* const hand = coop::hand_item::LocalHandActor();
        const bool held = hand && R::ClassNameOf(hand) == kGunClass;
        if (held && GG::Stats().watchLive && Heard("host ready")) {
            g_before = Clumps();
            g_base = GG::Stats();
            Next(Step::ClientFire);
            return;
        }
        if (Expired())
            return ClientEnd(RV::Outcome::Invalid,
                             "the hand never held the garbage gun, the use watch never went live, or the host never said it was ready");
        return;
    }
    case Step::ClientFire: {
        void* const player = Me();
        void* const hand = coop::hand_item::LocalHandActor();
        if (!player || !hand || R::ClassNameOf(hand) != kGunClass)
            return ClientEnd(RV::Outcome::Invalid, "the garbage gun left the hand before its use");
        if (!CallUse(hand, player))
            return ClientEnd(RV::Outcome::Invalid, "the garbage gun's left use did not run");
        const GG::DrillStats now = GG::Stats();
        void* left = nullptr;
        for (void* o : Clumps())
            if (!Has(g_before, o)) {
                left = o;
                break;
            }
        if (now.clientSendFailed > g_base.clientSendFailed)
            return ClientEnd(RV::Outcome::Fail, "the client could not send its GarbageShot");
        if (now.clientShots > g_base.clientShots && now.clientRemoved > g_base.clientRemoved && !left) {
            UE_LOGI("%sclient: its clump went to the host and is gone here", kHead);
            Say("c1 fired");
            Next(Step::ClientWaitMade);
            return;
        }
        if (left) return ClientEnd(RV::Outcome::Fail, "the client's own clump stayed after its use");
        return ClientEnd(RV::Outcome::Invalid, "the garbage gun's use made no clump");
    }
    case Step::ClientWaitMade: {
        std::string rest;
        if (DC::SeenRestOf(std::string(kChat) + "host made ", &rest)) {
            float x = 0.f, y = 0.f, z = 0.f;
            if (std::sscanf(rest.c_str(), "%f %f %f", &x, &y, &z) == 3) {
                g_madeX = x;
                g_madeY = y;
                g_madeZ = z;
                UE_LOGI("%sclient: the host made the clump at (%.0f, %.0f, %.0f)", kHead, x, y, z);
                Next(Step::ClientWaitMirror);
                return;
            }
        }
        if (Expired()) ClientEnd(RV::Outcome::Invalid, "the host never said it made the clump");
        return;
    }
    case Step::ClientWaitMirror: {
        const FVector made{g_madeX, g_madeY, g_madeZ};
        ue_wrap::FVector at{};
        for (void* o : Clumps()) {
            if (Has(g_before, o) || !E::TryGetActorLocation(o, at)) continue;
            if (Dist(at, made) > kNearMadeCm) continue;
            UE_LOGI("%sclient: saw the host's clump", kHead);
            Say("c1 saw");
            g_step = Step::Done;
            return;
        }
        if (Expired()) {
            Say("c1 no-mirror");
            ClientEnd(RV::Outcome::Invalid, "the host's clump did not reach the client within the bound");
        }
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (Mode() == Arm::Off || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    DC::SeenHas(kChat);  // arms the chat history so a line said later is never missed
    if (s->role() == coop::net::Role::Host) HostTick(*s);
    else if (coop::players::Registry::Get().LocalPeerId() == 1) ClientTick(*s);
}

void OnDisconnect() {
    g_step = Step::Wait;
    g_stepMs = 0;
    g_base = GG::DrillStats{};
    g_before.clear();
    g_madeX = g_madeY = g_madeZ = 0.f;
}

}  // namespace coop::dev::garbage_gun_drill
