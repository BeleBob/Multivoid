// coop/dev/xmas_gifts_drill.cpp -- see coop/dev/xmas_gifts_drill.h.

#include "coop/dev/xmas_gifts_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/creatures/nisse_sync.h"
#include "coop/dev/drill_chat.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/core/call.h"
#include "ue_wrap/core/class_resolve.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::xmas_gifts_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace EL = coop::element;
namespace CR = ue_wrap::class_resolve;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace NS = coop::nisse_sync;

constexpr const char* kVerdict = "xmas-gifts";
constexpr const char* kHead    = "[XMAS-GIFTS-DRILL] ";
constexpr const wchar_t* kTreeClass = L"prop_xmastree_C";
constexpr const wchar_t* kGiftClass = L"prop_xmasgift_C";
constexpr uint64_t kBoundMs = 90000;

enum class Step : uint8_t {
    Start,      // host: wait the client's here line; client: wait for its world ready
    HostSpawn,  // host: spawn the tree, wait its element id, say h1 tree
    WaitTree,   // client: wait h1 tree, find its copy, call spawnGifts, say c1 called
    WaitCalled, // host: wait c1 called; an ask is required and no local gift on the client
    WaitHost,   // host: wait its own spawnGifts run
    WaitGifts,  // host: wait its new prop_xmasgift_C gifts
    Done
};

Step g_step = Step::Start;
uint64_t g_stepMs = 0;
bool g_saidHere = false;
void* g_tree = nullptr;
uint32_t g_eid = 0;
int g_before = 0;
uint32_t g_runsBefore = 0;
int g_localBefore = 0;
uint32_t g_asksBefore = 0;

uint64_t Now() { return ::GetTickCount64(); }
void Next(Step s) { g_step = s; g_stepMs = Now(); }
bool Expired() { return g_stepMs && Now() - g_stepMs > kBoundMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

int CountGifts() {
    int n = 0;
    for (void* o : R::FindObjectsByClass(kGiftClass))
        if (o && R::IsLive(o) && !R::NameStartsWith(R::NameOf(o), L"Default__")) ++n;
    return n;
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
        if (!g_tree) {
            void* const me = coop::players::Registry::Get().Local();
            void* const cls = CR::ResolveClass(kTreeClass, CR::AnyFamily(), CR::Load::Immediate).cls;
            ue_wrap::FVector at{};
            if (!cls || !me || !E::TryGetActorLocation(me, at)) {
                if (Expired()) {
                    RV::Say(kVerdict, RV::Outcome::Invalid, "the Christmas tree's class or the host's place did not resolve");
                    Next(Step::Done);
                }
                return;
            }
            at.X += 150.f;
            g_tree = E::SpawnActor(cls, at);
            if (!g_tree) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the Christmas tree did not spawn");
                Next(Step::Done);
                return;
            }
            UE_LOGI("%shost: the Christmas tree spawned at (%.0f, %.0f, %.0f)", kHead, at.X, at.Y, at.Z);
        }
        const EL::ElementId eid = EL::Registry::Get().EidForActor(g_tree);
        if (eid == EL::kInvalidId) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host's Christmas tree never got an element id");
                Next(Step::Done);
            }
            return;
        }
        g_eid = static_cast<uint32_t>(eid);
        g_before = CountGifts();
        g_runsBefore = NS::dev::GiftRuns();
        UE_LOGI("%shost: tree eid %u, %d gift prop(s) before slot 1's call", kHead, g_eid, g_before);
        DC::Say(W("h1 tree ") + std::to_string(g_eid));
        Next(Step::WaitCalled);
        return;
    }
    case Step::WaitCalled: {
        std::string rest;
        if (DC::SeenRestOf(W("c1 invalid "), &rest)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "client: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (!DC::SeenRestOf(W("c1 called "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported its spawnGifts call");
                Next(Step::Done);
            }
            return;
        }
        unsigned long local = 0, asked = 0;
        if (std::sscanf(rest.c_str(), "local=%lu asked=%lu", &local, &asked) != 2) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the client's report did not read: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (asked == 0) {
            RV::Say(kVerdict, RV::Outcome::Fail,
                    "slot 1's tree spawned %lu gift(s) locally and sent no gift ask to the host", local);
            Next(Step::Done);
            return;
        }
        if (local != 0) {
            RV::Say(kVerdict, RV::Outcome::Fail,
                    "slot 1's tree spawned %lu gift(s) locally beside its ask", local);
            Next(Step::Done);
            return;
        }
        Next(Step::WaitHost);
        return;
    }
    case Step::WaitHost: {
        if (NS::dev::GiftRuns() <= g_runsBefore) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the host never ran spawnGifts for slot 1's ask");
                Next(Step::Done);
            }
            return;
        }
        Next(Step::WaitGifts);
        return;
    }
    case Step::WaitGifts: {
        const int now = CountGifts();
        if (now > g_before) {
            RV::Say(kVerdict, RV::Outcome::Pass,
                    "slot 1's tree's spawnGifts was the host's: the host made its gifts (%d -> %d), none locally on slot 1",
                    g_before, now);
            Next(Step::Done);
            return;
        }
        if (Expired()) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host ran spawnGifts and no prop_xmasgift_C appeared (%d before)",
                    g_before);
            Next(Step::Done);
        }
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
        Next(Step::WaitTree);
        return;
    }
    case Step::WaitTree: {
        if (!g_eid) {
            std::string rest;
            if (!DC::SeenRestOf(W("h1 tree "), &rest)) {
                if (Expired()) Next(Step::Done);
                return;
            }
            unsigned long eid = 0;
            if (std::sscanf(rest.c_str(), "%lu", &eid) != 1 || eid == 0) {
                DC::Say(W("c1 invalid the host's tree line did not read"));
                Next(Step::Done);
                return;
            }
            g_eid = static_cast<uint32_t>(eid);
        }
        void* const tree = EL::LivePropActor(static_cast<EL::ElementId>(g_eid));
        if (!tree) {
            if (Expired()) {
                DC::Say(W("c1 invalid the host's Christmas tree never reached this client"));
                Next(Step::Done);
            }
            return;
        }
        g_tree = tree;
        g_localBefore = CountGifts();
        g_asksBefore = NS::dev::GiftAsks();
        void* const fn = R::FindDispatchFunctionCached(R::ClassOf(tree), L"spawnGifts");
        ue_wrap::ParamFrame f(fn);
        if (!fn || !f.valid() || !ue_wrap::Call(tree, f)) {
            DC::Say(W("c1 invalid the Christmas tree's spawnGifts did not dispatch"));
            Next(Step::Done);
            return;
        }
        const unsigned long local = static_cast<unsigned long>(CountGifts() - g_localBefore);
        const unsigned long asked = static_cast<unsigned long>(NS::dev::GiftAsks() - g_asksBefore);
        UE_LOGI("%sclient: spawnGifts called on the tree, local gifts +%lu, asks +%lu", kHead, local, asked);
        DC::Say(W("c1 called local=") + std::to_string(local) + " asked=" + std::to_string(asked));
        Next(Step::Done);
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::xmas_gifts_drill) == "on";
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
    g_tree = nullptr;
    g_eid = 0;
    g_before = 0;
    g_runsBefore = 0;
    g_localBefore = 0;
    g_asksBefore = 0;
}

}  // namespace coop::dev::xmas_gifts_drill
