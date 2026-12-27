// coop/dev/tv_pencil_drill.cpp -- see coop/dev/tv_pencil_drill.h.

#include "coop/dev/tv_pencil_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/props/prop_drop_intent.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "coop/world/spawn_authority.h"

#include "ue_wrap/core/class_resolve.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/world/world_instances.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::tv_pencil_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace CR = ue_wrap::class_resolve;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;

constexpr const char* kVerdict = "tvpencil";
constexpr const char* kHead    = "[TVPENCIL-DRILL] ";
constexpr const wchar_t* kTvSpawner     = L"prop_tvSpawner_C";
constexpr const wchar_t* kDrawablePaper = L"prop_paper_drawable_C";
constexpr const char* kTvTag = "tvSpawner.ReceiveBeginPlay";
constexpr uint64_t kBoundMs = 90000;
constexpr uint32_t kSettleTicks = 5;

enum class Arm : uint8_t { Off, Tv, Paper };

Arm CurrentArm() {
    static const Arm arm = [] {
        const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::tv_pencil_drill);
        return v == "tv" ? Arm::Tv : v == "paper" ? Arm::Paper : Arm::Off;
    }();
    return arm;
}

enum class Step : uint8_t {
    Start,       // host: wait the client's here line; client: wait for its world ready
    WaitGo,      // client: wait for the host's go
    Spawned,     // client: the birth is spawned; settle (tv) or wait on the birth lane (paper)
    WaitReport,  // host: wait for the client's word
    WaitHost,    // host: the client's paper went; wait for the host's own copy
    Done
};

Step g_step = Step::Start;
uint64_t g_stepMs = 0;
uint32_t g_ticks = 0;
bool g_saidHere = false;
bool g_sawQueued = false;
void* g_spawned = nullptr;
uint64_t g_refusedBefore = 0;
uint32_t g_intentsBefore = 0;
int g_paperBase = -1;

uint64_t Now() { return ::GetTickCount64(); }
void Next(Step s) { g_step = s; g_stepMs = Now(); g_ticks = 0; }
bool Expired() { return g_stepMs && Now() - g_stepMs > kBoundMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

void* PropClass(const wchar_t* cls) {
    if (void* loaded = R::FindClass(cls)) return loaded;
    return CR::ResolveClass(cls, CR::AnyFamily(), CR::Load::Immediate).cls;
}

int CountClass(const wchar_t* cls) {
    void* found[64];
    return ue_wrap::world_instances::Find(cls, found, 64);
}

bool SpotAhead(ue_wrap::FVector& at) {
    void* const me = coop::players::Registry::Get().Local();
    if (!me || !E::TryGetActorLocation(me, at)) return false;
    at.X += 200.f;
    return true;
}

// ---- HOST ----
void HostTick() {
    if (g_step == Step::Start) {
        if (!coop::host_world_settle::Settled()) return;
        std::string rest;
        if (!DC::SeenRestOf(W("c1 here "), &rest)) {
            if (Expired()) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported here");
                Next(Step::Done);
            }
            return;
        }
        if (CurrentArm() == Arm::Paper) {
            if (!PropClass(kDrawablePaper)) {
                RV::Say(kVerdict, RV::Outcome::Invalid, "the drawable paper's class did not resolve on the host");
                Next(Step::Done);
                return;
            }
            g_paperBase = CountClass(kDrawablePaper);
            UE_LOGI("%shost: %d drawable paper(s) stand before the client's birth", kHead, g_paperBase);
        }
        DC::Say(W("h1 go 1"));
        Next(Step::WaitReport);
        return;
    }
    if (g_step == Step::WaitReport) {
        std::string rest;
        if (DC::SeenRestOf(W("c1 invalid "), &rest)) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "client: %s", rest.c_str());
            Next(Step::Done);
            return;
        }
        if (CurrentArm() == Arm::Tv) {
            if (DC::SeenRestOf(W("c1 tv "), &rest)) {
                unsigned long refused = 0, alive = 0;
                if (std::sscanf(rest.c_str(), "refused=%lu alive=%lu", &refused, &alive) == 2) {
                    RV::Say(kVerdict, refused >= 1 ? RV::Outcome::Pass : RV::Outcome::Fail,
                            "slot 1 spawned the TV spawner: its begin play was refused %lu time(s), the spawner %s; want a "
                            "refusal and the spawner standing", refused, alive ? "stands" : "ended itself");
                } else {
                    RV::Say(kVerdict, RV::Outcome::Invalid, "the client's report did not read: %s", rest.c_str());
                }
                Next(Step::Done);
                return;
            }
        } else if (CurrentArm() == Arm::Paper) {
            if (DC::SeenRestOf(W("c1 paper dropped "), &rest)) {
                RV::Say(kVerdict, RV::Outcome::Fail, "slot 1's drawable paper was dropped at the client and reached no host");
                Next(Step::Done);
                return;
            }
            if (DC::SeenRestOf(W("c1 paper sent "), &rest)) {
                const int now = CountClass(kDrawablePaper);
                if (now > g_paperBase) {
                    RV::Say(kVerdict, RV::Outcome::Pass, "slot 1's drawable paper was made by the host here (%d -> %d)",
                            g_paperBase, now);
                    Next(Step::Done);
                } else {
                    Next(Step::WaitHost);
                }
                return;
            }
        }
        if (Expired()) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the client never reported its birth");
            Next(Step::Done);
        }
        return;
    }
    if (g_step == Step::WaitHost) {
        const int now = CountClass(kDrawablePaper);
        if (now > g_paperBase) {
            RV::Say(kVerdict, RV::Outcome::Pass, "slot 1's drawable paper was made by the host here (%d -> %d)", g_paperBase,
                    now);
            Next(Step::Done);
            return;
        }
        if (Expired()) {
            RV::Say(kVerdict, RV::Outcome::Invalid, "the host never held the client's drawable paper");
            Next(Step::Done);
        }
    }
}

// ---- CLIENT (slot 1) ----
void ClientTick(uint8_t me) {
    if (me != 1) return;
    if (g_step == Step::Start) {
        if (!coop::net_pump::HasAnnouncedWorldReady() ||
            coop::join_progress::CurrentPhase() != coop::join_progress::Phase::Idle)
            return;
        if (!g_saidHere) {
            g_saidHere = true;
            DC::Say(W("c1 here 1"));
        }
        Next(Step::WaitGo);
        return;
    }
    if (g_step == Step::WaitGo) {
        std::string rest;
        if (!DC::SeenRestOf(W("h1 go "), &rest)) {
            if (Expired()) Next(Step::Done);
            return;
        }
        ue_wrap::FVector at{};
        if (CurrentArm() == Arm::Tv) {
            void* const cls = PropClass(kTvSpawner);
            if (!cls || !SpotAhead(at)) {
                DC::Say(W("c1 invalid the TV spawner's class or a spot ahead did not resolve"));
                Next(Step::Done);
                return;
            }
            g_refusedBefore = coop::spawn_authority::RefusalCount(kTvTag);
            g_spawned = E::SpawnActor(cls, at);
            if (!g_spawned) {
                DC::Say(W("c1 invalid the TV spawner did not spawn"));
                Next(Step::Done);
                return;
            }
            Next(Step::Spawned);
            return;
        }
        void* const cls = PropClass(kDrawablePaper);
        if (!cls || !SpotAhead(at)) {
            DC::Say(W("c1 invalid the drawable paper's class or a spot ahead did not resolve"));
            Next(Step::Done);
            return;
        }
        g_intentsBefore = coop::prop_drop_intent::dev::IntentsSent();
        g_sawQueued = false;
        g_spawned = E::SpawnActor(cls, at);
        if (!g_spawned) {
            DC::Say(W("c1 invalid the drawable paper did not spawn"));
            Next(Step::Done);
            return;
        }
        g_sawQueued = coop::prop_drop_intent::StateOf(g_spawned) == coop::prop_drop_intent::ThrowState::Queued;
        Next(Step::Spawned);
        return;
    }
    if (g_step == Step::Spawned) {
        if (CurrentArm() == Arm::Tv) {
            if (++g_ticks < kSettleTicks) return;
            const unsigned long refused =
                static_cast<unsigned long>(coop::spawn_authority::RefusalCount(kTvTag) - g_refusedBefore);
            const unsigned long alive = (g_spawned && R::IsLive(g_spawned)) ? 1UL : 0UL;
            UE_LOGI("%sclient: the TV spawner spawned; refusals +%lu, alive=%lu", kHead, refused, alive);
            DC::Say(W("c1 tv refused=") + std::to_string(refused) + " alive=" + std::to_string(alive));
            if (g_spawned && R::IsLive(g_spawned)) E::DestroyActor(g_spawned);
            g_spawned = nullptr;
            Next(Step::Done);
            return;
        }
        const auto st = g_spawned ? coop::prop_drop_intent::StateOf(g_spawned)
                                  : coop::prop_drop_intent::ThrowState::None;
        if (st == coop::prop_drop_intent::ThrowState::Queued) g_sawQueued = true;
        const bool sent = coop::prop_drop_intent::dev::IntentsSent() != g_intentsBefore ||
                          st == coop::prop_drop_intent::ThrowState::Sent;
        if (sent) {
            UE_LOGI("%sclient: the drawable paper's birth went to the host", kHead);
            DC::Say(W("c1 paper sent 1"));
            Next(Step::Done);
            return;
        }
        if (st == coop::prop_drop_intent::ThrowState::None) {
            if (!g_sawQueued) {
                DC::Say(W("c1 invalid the spawn entered no birth lane"));
                Next(Step::Done);
                return;
            }
            UE_LOGI("%sclient: the drawable paper's birth was dropped here", kHead);
            DC::Say(W("c1 paper dropped 1"));
            Next(Step::Done);
            return;
        }
        if (Expired()) {
            DC::Say(W("c1 invalid the drawable paper's birth never settled"));
            Next(Step::Done);
        }
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (CurrentArm() == Arm::Off || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = Now();   // the first step's bound starts at the first connected tick
    if (s->role() == coop::net::Role::Host)
        HostTick();
    else
        ClientTick(coop::players::Registry::Get().LocalPeerId());
}

void OnDisconnect() {
    if (g_step == Step::Done) return;
    g_step = Step::Start;
    g_stepMs = 0;
    g_ticks = 0;
    g_saidHere = false;
    g_sawQueued = false;
    g_spawned = nullptr;
    g_refusedBefore = 0;
    g_intentsBefore = 0;
    g_paperBase = -1;
}

}  // namespace coop::dev::tv_pencil_drill
