// coop/dev/repeater_voice_drill.cpp -- see coop/dev/repeater_voice_drill.h.

#include "coop/dev/repeater_voice_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/roster.h"
#include "coop/props/prop_element_tracker.h"
#include "coop/session/rig_verdict.h"
#include "coop/voice/repeater_voice.h"
#include "coop/voice/voice_chat.h"
#include "coop/voice/voice_engine_play.h"
#include "coop/voice/voice_playback.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_pawn.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <string>

namespace coop::dev::repeater_voice_drill {
namespace {

namespace CFG = coop::config;
namespace CR  = coop::config_registry;
namespace EL  = coop::element;
namespace E   = ue_wrap::engine;
namespace R   = ue_wrap::reflection;
namespace RV  = coop::rig_verdict;
namespace VC  = coop::voice_chat;
namespace VR  = coop::voice::repeater_voice;

constexpr const char* kHead = "[REPEATER-VOICE-DRILL] ";
constexpr int kFrames = 20;                 // 400 ms of the test tone's 20 ms frames
constexpr uint64_t kStepBoundMs = 20000;    // a step that has not ended in this long says INVALID
constexpr uint64_t kPlayBoundMs = 5000;     // the clip's half-second start and its frames

enum class Arm : uint8_t { Off, On, Red };
enum class Step : uint8_t { WaitVoice, Spawn, Watch, Burst, WaitBurst, Play, Done };

Arm TheArm() {
    static const Arm a = [] {
        const std::string v = CFG::ResolveEnum(CR::rows::repeater_voice_drill);
        return v == "on" ? Arm::On : v == "red" ? Arm::Red : Arm::Off;
    }();
    return a;
}

bool g_over = false;
Step g_step = Step::WaitVoice;
uint64_t g_stepAt = 0;
void* g_rep = nullptr;
uint32_t g_eid = 0;
bool g_playBegan = false;
uint32_t g_playedBase = 0;
uint64_t g_engineBase = 0;

uint64_t Now() { return ::GetTickCount64(); }

void DropRepeater();

void Say(RV::Outcome o, const char* fmt, ...) {
    if (g_over) return;
    g_over = true;
    g_step = Step::Done;
    char text[380];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    RV::Say("repeater-voice", o, "%s", text);
    DropRepeater();
}

void Enter(Step s) {
    g_step = s;
    g_stepAt = Now();
}

void DropRepeater() {
    if (g_eid) VR::DevClear(g_eid);
    if (g_rep && R::IsLive(g_rep)) E::DestroyActor(g_rep);
    g_rep = nullptr;
    g_eid = 0;
    g_playBegan = false;
    g_playedBase = 0;
    g_engineBase = 0;
}

void Tick(bool host) {
    if (g_over) return;
    if (!host) return;
    if (!g_stepAt) g_stepAt = Now();
    if (Now() - g_stepAt > kStepBoundMs) {
        Say(g_step == Step::Play ? RV::Outcome::Fail : RV::Outcome::Invalid, "a step (%d) took over %llu ms",
            static_cast<int>(g_step), static_cast<unsigned long long>(kStepBoundMs));
        return;
    }
    switch (g_step) {
    case Step::WaitVoice:
        if (!coop::players::Registry::Get().Local()) return;
        if (!CFG::ResolveFlag(CR::rows::voice_test_tone)) {
            Say(RV::Outcome::Invalid, "voice.test_tone=1 is required: the drill sends no microphone");
            return;
        }
        if (!VC::Enabled()) return;
        Enter(Step::Spawn);
        return;
    case Step::Spawn: {
        void* const me = coop::players::Registry::Get().Local();
        ue_wrap::FVector at{};
        if (!me || !E::TryGetActorLocation(me, at)) return;
        void* const rep = ue_wrap::item_spawn::Spawn(L"prop_micRepeater_C", {at.X, at.Y, at.Z + 20.f});
        if (!rep) return;
        coop::prop_element_tracker::MarkPropElement(rep, std::wstring(), R::ClassNameOf(rep),
                                                    coop::prop_element_tracker::EnrollSource::kExpressSeam);
        const EL::ElementId eid = EL::Registry::Get().EidForActor(rep);
        if (eid == EL::kInvalidId) {
            E::DestroyActor(rep);
            Say(RV::Outcome::Invalid, "the spawned mic repeater got no element id");
            return;
        }
        g_rep = rep;
        g_eid = static_cast<uint32_t>(eid);
        UE_LOGI("%sthe mic repeater %p spawned, eid %u", kHead, rep, g_eid);
        Enter(Step::Watch);
        return;
    }
    case Step::Watch:
        if (!VR::DevWatchLive()) return;
        VR::DevRecordStart(g_eid);
        VC::DrillBurst(kFrames, coop::voice::Burst::Talk);
        Enter(Step::Burst);
        return;
    case Step::Burst:
        if (Now() < g_stepAt) return;
        Enter(Step::WaitBurst);
        return;
    case Step::WaitBurst: {
        const VR::Counts c = VR::DevCounts();
        if (c.recorded < static_cast<uint32_t>(kFrames)) {
            if (VC::DrillBurstIdle()) {
                Say(RV::Outcome::Invalid, "the tone's burst ended and the clip kept %u of %d frames", c.recorded, kFrames);
                return;
            }
            return;
        }
        VR::DevRecordStop();
        Enter(Step::Play);
        return;
    }
    case Step::Play: {
        if (!g_playBegan) {
            g_playBegan = true;
            g_playedBase = VC::DrillCountsOf(coop::voice::kRepeaterChannelBase).otherFrames;
            g_engineBase = coop::voice::engine_play::StatusOf(coop::voice::kRepeaterChannelBase).framesAppended;
            VR::DevPlay(g_eid);
            UE_LOGI("%sthe clip of %u frames played from eid %u", kHead, VR::DevCounts().recorded, g_eid);
            return;
        }
        const VR::Counts c = VR::DevCounts();
        const coop::voice::SlotCounts now = VC::DrillCountsOf(coop::voice::kRepeaterChannelBase);
        const uint64_t playedHere = now.otherFrames - g_playedBase;
        const uint64_t eng = coop::voice::engine_play::StatusOf(coop::voice::kRepeaterChannelBase).framesAppended - g_engineBase;
        if (c.playedClip < static_cast<uint32_t>(kFrames)) {
            if (Now() - g_stepAt > kPlayBoundMs) {
                const Arm arm = TheArm();
                Say(RV::Outcome::Fail,
                    "the clip fed %u of %d frames to the playback in %llu ms (playback counted %llu, engine %llu)%s", c.playedClip,
                    kFrames, static_cast<unsigned long long>(kPlayBoundMs), static_cast<unsigned long long>(playedHere),
                    static_cast<unsigned long long>(eng), arm == Arm::Red ? " -- the red arm: the clip was not played" : "");
                return;
            }
            return;
        }
        if (playedHere < static_cast<uint32_t>(kFrames) ||
            (VC::ThroughGame() && eng < static_cast<uint32_t>(kFrames))) {
            Say(RV::Outcome::Fail, "the clip's frames did not reach the output: playback counted %llu, engine %llu of %d",
                static_cast<unsigned long long>(playedHere), static_cast<unsigned long long>(eng), kFrames);
            return;
        }
        Say(RV::Outcome::Pass, "the clip of %u frames was recorded from the voice and played from the repeater (%llu frames at the playback%s)",
            c.recorded, static_cast<unsigned long long>(playedHere), VC::ThroughGame() ? ", through the game's sound" : "");
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (TheArm() == Arm::Off || !session || !session->running()) return;
    if (!coop::roster::LocalIsHost()) return;
    Tick(true);
}

void OnDisconnect() {
    DropRepeater();
    if (TheArm() != Arm::Off) {
        g_over = false;
        Enter(Step::WaitVoice);
    }
}

}  // namespace coop::dev::repeater_voice_drill
