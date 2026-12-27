// coop/dev/fishing_rod_drill.cpp -- see coop/dev/fishing_rod_drill.h.

#include "coop/dev/fishing_rod_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/dev/drill_hand.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"
#include "ue_wrap/core/class_resolve.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_pawn.h"

#include <windows.h>

#include <cstdint>
#include <string>

namespace coop::dev::fishing_rod_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace E  = ue_wrap::engine;
namespace HI = coop::hand_item;
namespace CR = ue_wrap::class_resolve;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;

constexpr const char* kVerdict   = "fishing-rod";
constexpr const char* kHead      = "[FISHROD-DRILL] ";
constexpr uint64_t kBoundMs      = 60000;   // any wait: past it, the arm cannot decide
constexpr const wchar_t* kRod    = L"prop_fishingRod_C";
constexpr const wchar_t* kLine   = L"fishingRodString_C";
constexpr const wchar_t* kRodRow = L"fishingrod";   // list_props' row name the hand's write keeps

bool On() {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::fishing_rod_drill) == "run";
    return on;
}

enum class Step : uint8_t { Arm, Rod, CastWait, ReelWait, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;

void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); }
bool Expired() { return g_stepMs && ::GetTickCount64() - g_stepMs > kBoundMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

bool IsClass(void* o, const wchar_t* cls) {
    return o && R::IsLive(o) && R::NameEquals(R::NameOf(R::ClassOf(o)), cls);
}
template <class T>
T* Field(void* o, const wchar_t* name) {
    const int32_t off = o ? R::FindPropertyOffset(R::ClassOf(o), name) : -1;
    return off >= 0 ? reinterpret_cast<T*>(static_cast<char*>(o) + off) : nullptr;
}

// HOST: the mirror of slot 1's hand and the line actor on its rod, null while no line is out.
bool MirrorRod() { return IsClass(HI::MirrorActorForSlot(1), kRod); }
void* MirrorLine() {
    void* const rod = HI::MirrorActorForSlot(1);
    if (!IsClass(rod, kRod)) return nullptr;
    void* const* const p = Field<void*>(rod, L"string");
    void* const line = p ? *p : nullptr;
    return line && R::IsLive(line) ? line : nullptr;
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void HostTick(coop::net::Session* s) {
    if (g_step != Step::Arm) {
        std::string why;
        if (DC::SeenRestOf(W("c1 invalid "), &why)) {
            HostEnds(RV::Outcome::Invalid, "the client: " + why);
            return;
        }
    }
    switch (g_step) {
    case Step::Arm:
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1 never came ready");
            return;
        }
        if (!HI::HeldClassIs(1, kRod) || !MirrorRod()) {
            if (Expired()) HostEnds(RV::Outcome::Invalid, "slot 1's rod never stood on its hand mirror here");
            return;
        }
        if (!CR::ResolveClass(kLine, CR::AnyFamily(), CR::Load::Immediate).cls) {
            HostEnds(RV::Outcome::Invalid, "the fishing line class does not load on the host");
            return;
        }
        DC::Say(W("go cast"));
        Next(Step::CastWait);
        return;
    case Step::CastWait:
        if (!MirrorLine()) {
            if (Expired()) HostEnds(RV::Outcome::Fail, "the host's mirror of slot 1's rod never carried a line");
            return;
        }
        DC::Say(W("go reel"));
        Next(Step::ReelWait);
        return;
    case Step::ReelWait:
        if (MirrorLine()) {
            if (Expired()) HostEnds(RV::Outcome::Fail, "the host's mirror of slot 1's rod kept its line after the reel-in");
            return;
        }
        HostEnds(RV::Outcome::Pass, "slot 1's cast line reached the host's mirror of its rod, and the reel-in let it go");
        return;
    default:
        return;
    }
}

void* LocalRod() {
    void* const rod = HI::LocalHandActor();
    return IsClass(rod, kRod) ? rod : nullptr;
}

// CLIENT: a line actor on its own rod, as a cast leaves it; the lane reads the rod's `string` and tells the host.
bool CastHere() {
    void* const rod = LocalRod();
    if (!rod) return false;
    void* const cls = CR::ResolveClass(kLine, CR::AnyFamily(), CR::Load::Immediate).cls;
    if (!cls) return false;
    ue_wrap::FVector at{};
    if (!E::TryGetActorLocation(rod, at)) return false;
    const ue_wrap::FRotator rot{};
    void* const line = E::BeginDeferredSpawn(cls, at, rot, 0);
    if (!line) return false;
    if (ue_wrap::FVector* v = Field<ue_wrap::FVector>(line, L"vel")) *v = ue_wrap::FVector{1500.f, 0.f, 0.f};
    if (void** r = Field<void*>(line, L"rod")) *r = rod;
    if (!E::FinishDeferredSpawn(line, at, rot)) return false;
    if (float* len = Field<float>(rod, L"length")) *len = 2000.f;
    if (void** sp = Field<void*>(rod, L"string")) *sp = line;
    return true;
}

// CLIENT: the reel-in: the rod's line gone, its `string` cleared; the lane tells the host.
void ReelHere() {
    void* const rod = LocalRod();
    void* line = nullptr;
    if (rod)
        if (void** sp = Field<void*>(rod, L"string")) { line = *sp; *sp = nullptr; }
    if (line && R::IsLive(line)) E::DestroyActor(line);
}

void ClientTick() {
    if (coop::players::Registry::Get().LocalPeerId() != 1) return;
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        DC::Say(W("c1 ready"));
        Next(Step::Rod);
        return;
    case Step::Rod:
        if (!LocalRod()) {
            if (coop::dev::drill_hand::TakeIntoHandNow(kRodRow, kRod)) return;
            if (Expired()) { DC::Say(W("c1 invalid the rod did not come into the hand")); Next(Step::Done); }
            return;
        }
        if (!DC::SeenHas(W("go cast"))) {
            if (Expired()) { DC::Say(W("c1 invalid the host never said go cast")); Next(Step::Done); }
            return;
        }
        if (!CastHere()) { DC::Say(W("c1 invalid the line could not be cast here")); Next(Step::Done); return; }
        DC::Say(W("c1 cast"));
        Next(Step::CastWait);
        return;
    case Step::CastWait:
        if (!DC::SeenHas(W("go reel"))) {
            if (Expired()) { DC::Say(W("c1 invalid the host never said go reel")); Next(Step::Done); }
            return;
        }
        ReelHere();
        DC::Say(W("c1 reel"));
        Next(Step::Done);
        return;
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = ::GetTickCount64();
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick();
}

void OnDisconnect() {
    if (g_step == Step::Done) return;
    g_step = Step::Arm;
    g_stepMs = 0;
}

}  // namespace coop::dev::fishing_rod_drill
