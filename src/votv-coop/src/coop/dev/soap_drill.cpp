// coop/dev/soap_drill.cpp -- see coop/dev/soap_drill.h.

#include "coop/dev/soap_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/props/soap_sync.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/actors/prop_use.h"
#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace coop::dev::soap_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace EL = coop::element;
namespace PU = ue_wrap::prop_use;
namespace HB = coop::hand_item;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace SS = coop::soap_sync;

constexpr const char* kVerdict = "soap";
constexpr const char* kHead    = "[SOAP-DRILL] ";
constexpr const wchar_t* kSoapPath   = L"/Game/objects/prop_food_soap.prop_food_soap_C";
constexpr const wchar_t* kSpongePath = L"/Game/objects/prop_sponge.prop_sponge_C";
constexpr const wchar_t* kSpongeCls  = L"prop_sponge_C";
constexpr int32_t kSoapStart = 5;
constexpr uint64_t kBoundMs = 90000;

enum class Step : uint8_t {
    Start,       // host: wait for the client's here line; client: wait for its world ready
    HostSpawn,   // host: find slot 1's body, spawn the bar, wait its element id, say h1 soap
    ClientFind,  // client: wait h1 soap, find its copy, hold a dry sponge, say c1 ready
    ReadyGo,     // host: wait c1 ready and a sponge in slot 1's hand, say h2 go; client: wait h2 go, use the bar
    HostWaitUse, // host: wait c1 used; an ask sent is required
    HostTake,    // host: wait its own use taken or the ask refused; its bar must read 4
    HostOwnUse,  // host: hold a sponge, use its own bar on it; its bar must read 3, say h3 host
    ClientSaw,   // client: wait h3 host and its copy's count changed, say c1 saw
    HostVerdict, // host: judge slot 1's read of the host's count
    Done
};

Step g_step = Step::Start;
uint64_t g_stepMs = 0;
bool g_saidHere = false;
void* g_soap = nullptr;
void* g_hand = nullptr;
uint32_t g_eid = 0;
int32_t g_hostStart = 0;
int32_t g_clientSeen = 0;
int32_t g_hostAfter = 0;
uint32_t g_askedBefore = 0;
uint32_t g_takenBefore = 0;
uint32_t g_refusedBefore = 0;

uint64_t Now() { return ::GetTickCount64(); }
void Next(Step s) { g_step = s; g_stepMs = Now(); }
bool Expired() { return g_stepMs && Now() - g_stepMs > kBoundMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

R::InstanceOffset s_amount{L"soapAmount"};
bool WriteI32(int32_t v, void* obj) {
    const int32_t off = obj ? s_amount.Of(obj) : -1;
    if (off < 0) return false;
    std::memcpy(static_cast<uint8_t*>(obj) + off, &v, sizeof(v));
    return true;
}
bool WriteF32(float v, void* obj) {
    const int32_t off = obj ? s_amount.Of(obj) : -1;
    if (off < 0) return false;
    std::memcpy(static_cast<uint8_t*>(obj) + off, &v, sizeof(v));
    return true;
}

// The bar's five uses, written on the deferred actor before its BeginPlay and the birth record see it.
void BeforeSoap(void* /*ctx*/, void* actor) { WriteI32(kSoapStart, actor); }

void* FindBarByEid() {
    return EL::LiveActorOfType(static_cast<EL::ElementId>(g_eid), EL::ElementType::Prop);
}

// A fresh sponge in `player`'s hand, its soap dry; `hand` is the hand actor the game uses for the item.
bool HoldDrySponge(void* player, void** hand) {
    void* const cls = ue_wrap::asset_load::LoadObjectByPath(kSpongePath);
    ue_wrap::FVector at{};
    if (!cls || !player || !E::TryGetActorLocation(player, at)) return false;
    void* const sponge = E::SpawnActor(cls, {at.X, at.Y, at.Z + 60.f});
    bool collected = false;
    if (!sponge || !E::CallMainPlayerHoldObject(player, sponge, collected) || !collected) return false;
    void* const ha = HB::LocalHandActor();
    if (!ha || !WriteF32(0.f, ha)) return false;
    *hand = ha;
    return true;
}

// The bar's own use on the held sponge, with the parameters the game's use key passes (player, holdObject).
bool UseSoapOnSponge(void* bar, void* player, void* hand) {
    void* const fn = bar && player && hand ? R::FindDispatchFunctionCached(R::ClassOf(bar), L"playerUsedOn") : nullptr;
    ue_wrap::ParamFrame f(fn);
    return f.valid() && f.Set<void*>(L"player", player) && f.Set<void*>(L"holdObject", hand) && ue_wrap::Call(bar, f);
}

// ---- HOST ----
void HostTick() {
    switch (g_step) {
    case Step::Start: {
        if (!coop::host_world_settle::Settled()) return;
        std::string rest;
        if (!DC::SeenRestOf(W("c1 here "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported here");
                Next(Step::Done);
            }
            return;
        }
        Next(Step::HostSpawn);
        return;
    }
    case Step::HostSpawn: {
        if (!g_soap) {
            coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(1);
            void* const body = rp && rp->valid() ? rp->GetActor() : nullptr;
            void* const cls = ue_wrap::asset_load::LoadObjectByPath(kSoapPath);
            ue_wrap::FVector at{};
            if (!cls || !body || !E::TryGetActorLocation(body, at)) {
                if (Expired()) {
                    RV::Say(kVerdict, RV::Outcome::Invalid, "slot 1's body or the soap bar's class never resolved");
                    Next(Step::Done);
                }
                return;
            }
            at.X += 100.f;
            g_soap = E::SpawnActor(cls, at, false, &BeforeSoap, nullptr);
            if (!g_soap) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the soap bar did not spawn");
                Next(Step::Done);
                return;
            }
            UE_LOGI("%shost: the soap bar spawned at (%.0f, %.0f, %.0f)", kHead, at.X, at.Y, at.Z);
        }
        const EL::ElementId eid = EL::Registry::Get().EidForActor(g_soap);
        if (eid == EL::kInvalidId) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host's soap bar never got an element id");
                Next(Step::Done);
            }
            return;
        }
        int32_t amount = 0;
        if (!PU::ReadSoapAmount(g_soap, amount) || amount < 3) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host's soap bar reads %d uses, want 3 or more", amount);
            Next(Step::Done);
            return;
        }
        g_hostStart = amount;
        g_eid = static_cast<uint32_t>(eid);
        UE_LOGI("%shost: soap bar eid %u reads %d uses", kHead, g_eid, g_hostStart);
        DC::Say(W("h1 soap ") + std::to_string(g_eid) + " " + std::to_string(g_hostStart));
        Next(Step::ReadyGo);
        return;
    }
    case Step::ReadyGo: {
        std::string rest;
        if (!DC::SeenRestOf(W("c1 ready "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported its sponge in hand");
                Next(Step::Done);
            }
            return;
        }
        if (!HB::HeldClassIsA(1, kSpongeCls)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host never saw a sponge in slot 1's hand");
                Next(Step::Done);
            }
            return;
        }
        g_takenBefore = SS::dev::Taken();
        g_refusedBefore = SS::dev::Refused();
        DC::Say(W("h2 go 1"));
        Next(Step::HostWaitUse);
        return;
    }
    case Step::HostWaitUse: {
        std::string rest;
        if (DC::SeenRestOf(W("c1 invalid "), &rest)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "client: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (!DC::SeenRestOf(W("c1 used "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported its use");
                Next(Step::Done);
            }
            return;
        }
        unsigned long asked = 0, amt = 0;
        if (std::sscanf(rest.c_str(), "asked=%lu amount=%lu", &asked, &amt) != 2) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the client's report did not read: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (asked == 0) {
            RV::Say(kVerdict, RV::Outcome::Fail,
                    "slot 1's use took from its own copy alone (%lu uses here) and sent no SoapUseAsk", amt);
            Next(Step::Done);
            return;
        }
        Next(Step::HostTake);
        return;
    }
    case Step::HostTake: {
        if (SS::dev::Refused() > g_refusedBefore) {
            RV::Say(kVerdict, RV::Outcome::Fail, "the host refused slot 1's ask (bar %d, sponge in hand %d)",
                    g_hostStart, HB::HeldClassIsA(1, kSpongeCls) ? 1 : 0);
            Next(Step::Done);
            return;
        }
        if (SS::dev::Taken() <= g_takenBefore) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host took no use of slot 1's ask");
                Next(Step::Done);
            }
            return;
        }
        int32_t amount = 0;
        if (!R::IsLive(g_soap) || !PU::ReadSoapAmount(g_soap, amount)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host's soap bar is gone or unread after slot 1's ask");
            Next(Step::Done);
            return;
        }
        if (amount != g_hostStart - 1) {
            RV::Say(kVerdict, RV::Outcome::Fail, "the host's soap bar reads %d uses after slot 1's use, want %d", amount,
                    g_hostStart - 1);
            Next(Step::Done);
            return;
        }
        UE_LOGI("%shost: took slot 1's use, the bar reads %d uses", kHead, amount);
        Next(Step::HostOwnUse);
        return;
    }
    case Step::HostOwnUse: {
        void* const me = coop::players::Registry::Get().Local();
        if (!g_hand) {
            if (!HoldDrySponge(me, &g_hand)) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host could not hold a dry sponge");
                Next(Step::Done);
            }
            return;
        }
        int32_t before = 0;
        if (!PU::ReadSoapAmount(g_soap, before)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host's soap bar reads nothing before its own use");
            Next(Step::Done);
            return;
        }
        if (!UseSoapOnSponge(g_soap, me, g_hand)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host's own use of the soap bar did not dispatch");
            Next(Step::Done);
            return;
        }
        int32_t after = 0;
        if (!PU::ReadSoapAmount(g_soap, after) || after != before - 1) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host's own use read %d uses before and %d after", before, after);
            Next(Step::Done);
            return;
        }
        g_hostAfter = after;
        UE_LOGI("%shost: used its own bar, it reads %d uses", kHead, g_hostAfter);
        DC::Say(W("h3 host ") + std::to_string(g_hostAfter));
        Next(Step::HostVerdict);
        return;
    }
    case Step::HostVerdict: {
        std::string rest;
        if (DC::SeenRestOf(W("c1 invalid "), &rest)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "client: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (!DC::SeenRestOf(W("c1 saw "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported its copy's count");
                Next(Step::Done);
            }
            return;
        }
        unsigned long saw = 0;
        if (std::sscanf(rest.c_str(), "%lu", &saw) != 1) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the client's read did not parse: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        RV::Say(kVerdict, saw == static_cast<unsigned long>(g_hostAfter) ? RV::Outcome::Pass : RV::Outcome::Fail,
                "the host took slot 1's use (bar %d -> %d) and its own use (bar -> %d); slot 1's copy reads %lu (want %d)",
                g_hostStart, g_hostStart - 1, g_hostAfter, saw, g_hostAfter);
        Next(Step::Done);
        return;
    }
    default:
        return;
    }
}

// ---- CLIENT (slot 1) ----
void ClientTick(uint8_t me) {
    if (me != 1) return;
    switch (g_step) {
    case Step::Start: {
        if (!coop::net_pump::HasAnnouncedWorldReady() ||
            coop::join_progress::CurrentPhase() != coop::join_progress::Phase::Idle)
            return;
        if (!g_saidHere) {
            g_saidHere = true;
            DC::Say(W("c1 here 1"));
        }
        Next(Step::ClientFind);
        return;
    }
    case Step::ClientFind: {
        if (!g_eid) {
            std::string rest;
            if (!DC::SeenRestOf(W("h1 soap "), &rest)) {
                if (Expired()) Next(Step::Done);
                return;
            }
            unsigned long eid = 0, amount = 0;
            if (std::sscanf(rest.c_str(), "%lu %lu", &eid, &amount) != 2 || eid == 0) {
                DC::Say(W("c1 invalid the host's soap line did not read"));
                Next(Step::Done);
                return;
            }
            g_eid = static_cast<uint32_t>(eid);
            g_hostStart = static_cast<int32_t>(amount);
        }
        void* const bar = FindBarByEid();
        int32_t amount = 0;
        if (!bar || !PU::ReadSoapAmount(bar, amount) || amount != g_hostStart) {
            if (Expired()) {
                DC::Say(W("c1 invalid this client's soap bar never read the host's count"));
                Next(Step::Done);
            }
            return;
        }
        void* const pl = coop::players::Registry::Get().Local();
        if (!pl || !HoldDrySponge(pl, &g_hand)) {
            DC::Say(W("c1 invalid this client could not hold a dry sponge"));
            Next(Step::Done);
            return;
        }
        UE_LOGI("%sclient: soap bar eid %u reads %d uses, a dry sponge in hand", kHead, g_eid, amount);
        DC::Say(W("c1 ready 1"));
        Next(Step::ReadyGo);
        return;
    }
    case Step::ReadyGo: {
        std::string rest;
        if (!DC::SeenRestOf(W("h2 go "), &rest)) {
            if (Expired()) Next(Step::Done);
            return;
        }
        void* const bar = FindBarByEid();
        void* const pl = coop::players::Registry::Get().Local();
        int32_t before = 0;
        if (!bar || !pl || !g_hand || !PU::ReadSoapAmount(bar, before) || before != g_hostStart) {
            DC::Say(W("c1 invalid the soap bar or the hand was not ready for the use"));
            Next(Step::Done);
            return;
        }
        g_askedBefore = SS::dev::Asked();
        if (!UseSoapOnSponge(bar, pl, g_hand)) {
            DC::Say(W("c1 invalid the soap bar's playerUsedOn did not dispatch"));
            Next(Step::Done);
            return;
        }
        int32_t after = 0;
        if (!PU::ReadSoapAmount(bar, after) || after != before - 1) {
            DC::Say(W("c1 invalid this client's use took no use from its own copy"));
            Next(Step::Done);
            return;
        }
        g_clientSeen = after;
        const unsigned long asked = static_cast<unsigned long>(SS::dev::Asked() - g_askedBefore);
        UE_LOGI("%sclient: used the soap bar, %d uses left here, asked %lu", kHead, after, asked);
        DC::Say(W("c1 used asked=") + std::to_string(asked) + " amount=" + std::to_string(after));
        Next(Step::ClientSaw);
        return;
    }
    case Step::ClientSaw: {
        std::string rest;
        if (!DC::SeenRestOf(W("h3 host "), &rest)) {
            if (Expired()) {
                DC::Say(W("c1 invalid the host never said its own use went"));
                Next(Step::Done);
            }
            return;
        }
        void* const bar = FindBarByEid();
        int32_t amount = 0;
        if (!bar || !PU::ReadSoapAmount(bar, amount)) {
            DC::Say(W("c1 invalid this client's soap bar is gone or unread after the host's use"));
            Next(Step::Done);
            return;
        }
        if (amount == g_clientSeen) {
            if (Expired()) {
                DC::Say(W("c1 invalid the host's count never reached this client's copy"));
                Next(Step::Done);
            }
            return;
        }
        UE_LOGI("%sclient: its copy now reads %d uses", kHead, amount);
        DC::Say(W("c1 saw ") + std::to_string(amount));
        Next(Step::Done);
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::soap_drill) == "on";
    if (!on || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = Now();
    if (s->role() == coop::net::Role::Host)
        HostTick();
    else
        ClientTick(coop::players::Registry::Get().LocalPeerId());
}

void OnDisconnect() {
    if (g_step == Step::Done) return;
    g_step = Step::Start;
    g_stepMs = 0;
    g_saidHere = false;
    g_soap = nullptr;
    g_hand = nullptr;
    g_eid = 0;
    g_hostStart = 0;
    g_clientSeen = 0;
    g_hostAfter = 0;
    g_askedBefore = 0;
    g_takenBefore = 0;
    g_refusedBefore = 0;
}

}  // namespace coop::dev::soap_drill
