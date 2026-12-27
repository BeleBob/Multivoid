// coop/dev/echo_drill.cpp -- see coop/dev/echo_drill.h.

#include "coop/dev/echo_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/session/rig_verdict.h"
#include "coop/voice/echo_canceller.h"
#include "coop/voice/voice_capture.h"
#include "ue_wrap/core/log.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace coop::dev::echo_drill {
namespace {

namespace CF = coop::config;
namespace CR = ::coop::config_registry;
namespace RV = coop::rig_verdict;
namespace V  = coop::voice;

constexpr const char* kTag = "echo";
constexpr int kRate = 48000;
constexpr int kFrame = V::EchoCanceller::kSamples;   // 20 ms
constexpr int kFrameMs = 1000 * kFrame / kRate;
constexpr int kLearnFrames = 4000 / kFrameMs;         // 4 s of learning
constexpr int kEchoFrames = 2000 / kFrameMs;          // 2 s measured
constexpr int kTalkFrames = 2000 / kFrameMs;          // 2 s of the voice with the speakers silent
constexpr int kHeadFrames = 6000 / kFrameMs;          // 6 s in headphones
constexpr int kSkip = 5;                              // frames left out at each edge of a measured window
constexpr float kNoiseFloor = 45.f;                   // uniform int16 noise, the microphone's own floor
constexpr double kMinEchoDb = 12.0;                   // e1
constexpr double kMaxVoiceDb = 2.0;                   // e3
constexpr double kMaxHeadDb = 2.5;                    // e4
constexpr uint64_t kSpareMs = 120000;                 // over the rooms' own length: the INVALID bound

// A room: the echo path from the stereo speakers to the mono microphone, and the frames of each part. `headphones` is the
// room with no echo path: the speakers play and the microphone hears only the voice.
struct Room {
    const char* name;
    bool headphones;
    int delayMs;
    float gain;
    float reflection;
    int reflectionMs;
    int frames;
    int measureFrom;
    int measureTo;
    int voiceFrom;
    int voiceTo;
    int delayMinMs;
    int delayMaxMs;
    uint32_t seed;
};

const Room kRooms[] = {
    {"wire", false, 2, 0.60f, 0.15f, 18, kLearnFrames + kEchoFrames + kTalkFrames,
     kLearnFrames, kLearnFrames + kEchoFrames, kLearnFrames + kEchoFrames, kLearnFrames + kEchoFrames + kTalkFrames, 0, 100,
     0xEC01u},
    {"bluetooth", false, 230, 0.50f, 0.10f, 40, kLearnFrames + kEchoFrames,
     kLearnFrames, kLearnFrames + kEchoFrames, 0, 0, 150, 350, 0xEC02u},
    {"headphones", true, 0, 0.0f, 0.0f, 0, kHeadFrames,
     kHeadFrames / 2, kHeadFrames, 0, 0, -1, -1, 0xEC03u},
};
constexpr int kRoomCount = sizeof(kRooms) / sizeof(kRooms[0]);

struct Rng {
    std::mt19937 g;
    explicit Rng(uint32_t seed) : g(seed) {}
    float Signed() { return static_cast<float>(g() >> 8) / static_cast<float>(1 << 23) - 1.f; }
};

// Speech-like pink noise: short phrases with syllable modulation, peak-normalised, written at `at`.
void Talk(std::vector<float>& out, size_t at, int samples, uint32_t seed, float amp) {
    Rng r(seed);
    std::vector<float> v(static_cast<size_t>(samples));
    float b0 = 0.f, b1 = 0.f, b2 = 0.f, lp = 0.f, peak = 0.f;
    int segAt = 0;
    bool on = true;
    float sylPhase = 0.f, sylRate = 4.2f;
    for (int i = 0; i < samples; ++i) {
        if (i >= segAt) {
            on = !on;
            const int len = on ? (kRate * (250 + static_cast<int>(r.g() % 450))) / 1000
                               : (kRate * (120 + static_cast<int>(r.g() % 280))) / 1000;
            segAt = i + len;
            if (on) {
                sylRate = 3.5f + static_cast<float>(r.g() % 25) / 10.f;
                sylPhase = static_cast<float>(r.g() % 100) / 100.f * 6.2831853f;
            }
        }
        const float w = r.Signed();
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        lp += 0.25f * (b0 + b1 + b2 + w * 0.1848f - lp);
        const float syll = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(sylPhase));
        sylPhase += 6.2831853f * sylRate / kRate;
        v[static_cast<size_t>(i)] = on ? lp * syll : 0.f;
        if (on) peak = std::max(peak, std::fabs(v[static_cast<size_t>(i)]));
    }
    const float scale = peak > 0.f ? amp / peak : 0.f;
    for (int i = 0; i < samples; ++i) out[at + static_cast<size_t>(i)] = v[static_cast<size_t>(i)] * scale;
}

struct Clip {
    std::vector<int16_t> mic;
    std::vector<float> ref;    // interleaved stereo
    std::vector<float> inRms;  // per frame, int16 units
};

void MakeClip(const Room& room, Clip& clip) {
    const int samples = room.frames * kFrame;
    clip.mic.assign(static_cast<size_t>(samples), 0);
    clip.ref.assign(static_cast<size_t>(samples) * 2, 0.f);
    clip.inRms.assign(static_cast<size_t>(room.frames), 0.f);
    std::vector<float> farL(static_cast<size_t>(samples), 0.f);
    std::vector<float> farR(static_cast<size_t>(samples), 0.f);
    std::vector<float> near(static_cast<size_t>(samples), 0.f);
    const int farFrames = room.headphones ? room.frames : room.measureTo;
    Talk(farL, 0, farFrames * kFrame, room.seed * 7 + 1, 0.5f);
    Talk(farR, 0, farFrames * kFrame, room.seed * 7 + 2, 0.5f);
    if (room.headphones) {
        Talk(near, 0, samples, room.seed * 7 + 3, 0.25f);
    } else if (room.voiceTo > room.voiceFrom) {
        Talk(near, static_cast<size_t>(room.voiceFrom) * kFrame, (room.voiceTo - room.voiceFrom) * kFrame,
             room.seed * 7 + 3, 0.25f);
    }
    std::vector<float> farMono(static_cast<size_t>(samples), 0.f);
    float lp = 0.f;
    for (int i = 0; i < samples; ++i) {
        lp += 0.25f * (0.5f * (farL[static_cast<size_t>(i)] + farR[static_cast<size_t>(i)]) - lp);
        farMono[static_cast<size_t>(i)] = lp;
    }
    const int delaySamples = room.delayMs * kRate / 1000;
    const int reflSamples = room.reflectionMs * kRate / 1000;
    for (int i = 0; i < samples; ++i) {
        float echo = 0.f;
        if (!room.headphones) {
            if (i >= delaySamples) echo += room.gain * farMono[static_cast<size_t>(i - delaySamples)];
            if (i >= delaySamples + reflSamples) echo += room.reflection * farMono[static_cast<size_t>(i - delaySamples - reflSamples)];
        }
        uint32_t h = static_cast<uint32_t>(i) * 2654435761u + room.seed * 97u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        const float floor = (static_cast<float>(h & 0xffffu) / 32768.f - 1.f) * kNoiseFloor / 32768.f;
        const float m = echo + near[static_cast<size_t>(i)] + floor;
        clip.mic[static_cast<size_t>(i)] = static_cast<int16_t>(std::lrint(std::clamp(m, -1.f, 1.f) * 32767.f));
        clip.ref[static_cast<size_t>(2) * i] = farL[static_cast<size_t>(i)];
        clip.ref[static_cast<size_t>(2) * i + 1] = farR[static_cast<size_t>(i)];
    }
    for (int f = 0; f < room.frames; ++f) {
        double sum = 0.0;
        for (int i = 0; i < kFrame; ++i) {
            const double x = clip.mic[static_cast<size_t>(f) * kFrame + i];
            sum += x * x;
        }
        clip.inRms[static_cast<size_t>(f)] = static_cast<float>(std::sqrt(sum / kFrame));
    }
}

struct State {
    std::unique_ptr<V::Capture> capture;
    std::vector<float> inRms;
    int room = 0;
    int frames = 0;
    size_t judged = 0;
    double measureIn = 0.0, measureOut = 0.0;
    double voiceIn = 0.0, voiceOut = 0.0;
    uint64_t deadlineMs = 0;
    bool red = false;
    bool started = false;
    bool done = false;
    std::string summary;
};
State g;

uint64_t NowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

double Db(double outSum, double inSum) {
    return 10.0 * std::log10(std::max(outSum, 1e-12) / std::max(inSum, 1e-12));
}

void Finish(RV::Outcome outcome, const char* fmt, ...) {
    char what[384];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(what, sizeof(what), fmt, args);
    va_end(args);
    if (g.capture) {
        g.capture->Stop();
        g.capture.reset();
    }
    g.done = true;
    RV::Say(kTag, outcome, "%s", what);
}

bool BeginRoom(int index) {
    const Room& room = kRooms[index];
    Clip clip;
    MakeClip(room, clip);
    g.inRms = std::move(clip.inRms);
    g.frames = room.frames;
    g.judged = 0;
    g.measureIn = g.measureOut = g.voiceIn = g.voiceOut = 0.0;

    V::CaptureConfig cfg;
    cfg.testTone = true;
    cfg.noiseSuppression = false;
    cfg.echoCancellation = !g.red;
    cfg.testSamples = std::move(clip.mic);
    cfg.echoReference = std::move(clip.ref);
    g.capture = std::make_unique<V::Capture>();
    if (!g.capture->Start(cfg)) {
        g.capture->Stop();
        g.capture.reset();
        Finish(RV::Outcome::Invalid, "the capture did not start for room %s", room.name);
        return false;
    }
    if (!g.red && !g.capture->EchoRunning()) {
        g.capture->Stop();
        g.capture.reset();
        Finish(RV::Outcome::Invalid, "the echo canceller did not start for room %s", room.name);
        return false;
    }
    UE_LOGI("[ECHO-DRILL] room %s: %d frames, echo cancellation %s", room.name, room.frames,
            g.red ? "off (the red arm)" : "on");
    return true;
}

void JudgeRoom(const Room& room, int delayMs) {
    const double measureDb = Db(g.measureOut, g.measureIn);
    char line[192];
    if (room.headphones) {
        if (std::fabs(measureDb) > kMaxHeadDb)
            return Finish(RV::Outcome::Fail, "e4: in headphones the voice changed by %+.2f dB (bound %.1f)", measureDb,
                          kMaxHeadDb);
        if (delayMs >= 0)
            return Finish(RV::Outcome::Fail, "e4: in headphones no echo was there, and a delay of %d ms was reported",
                          delayMs);
        UE_LOGI("[ECHO-DRILL] %s: e4 voice %+.2f dB (bound %.1f), no delay found", room.name, measureDb, kMaxHeadDb);
        std::snprintf(line, sizeof(line), "%s voice %+.1f dB, no delay", room.name, measureDb);
        g.summary += line;
        return;
    }
    const double down = -measureDb;
    if (down < kMinEchoDb)
        return Finish(RV::Outcome::Fail, "e1: the echo of %s is %.2f dB down only (bound %.1f)", room.name, down,
                      kMinEchoDb);
    if (delayMs < room.delayMinMs || delayMs > room.delayMaxMs)
        return Finish(RV::Outcome::Fail, "e2: %s reported a delay of %d ms (expected %d to %d)", room.name, delayMs,
                      room.delayMinMs, room.delayMaxMs);
    if (room.voiceTo > room.voiceFrom) {
        const double voiceDb = Db(g.voiceOut, g.voiceIn);
        if (std::fabs(voiceDb) > kMaxVoiceDb)
            return Finish(RV::Outcome::Fail, "e3: with the speakers silent the voice of %s changed by %+.2f dB (bound %.1f)",
                          room.name, voiceDb, kMaxVoiceDb);
        UE_LOGI("[ECHO-DRILL] %s: e1 echo %.2f dB down, e2 delay %d ms, e3 voice %+.2f dB", room.name, down, delayMs,
                voiceDb);
        std::snprintf(line, sizeof(line), "%s echo %.1f dB down, delay %d ms, voice %+.1f dB; ", room.name, down, delayMs,
                      voiceDb);
    } else {
        UE_LOGI("[ECHO-DRILL] %s: e1 echo %.2f dB down, e2 delay %d ms", room.name, down, delayMs);
        std::snprintf(line, sizeof(line), "%s echo %.1f dB down, delay %d ms; ", room.name, down, delayMs);
    }
    g.summary += line;
}

void Start() {
    g.started = true;
    g.room = 0;
    g.summary.clear();
    g.red = CF::ResolveEnum(CR::rows::echo_drill_red) == "bypass";
    uint64_t totalMs = 0;
    for (const Room& room : kRooms) totalMs += static_cast<uint64_t>(room.frames) * kFrameMs;
    g.deadlineMs = NowMs() + totalMs + kSpareMs;
    UE_LOGI("[ECHO-DRILL] three made-up rooms, echo cancellation %s, %llu ms of clip",
            g.red ? "off (the red arm)" : "on", static_cast<unsigned long long>(totalMs));
}

}  // namespace

void Tick() {
    static const bool on = CF::ResolveFlag(CR::rows::echo_drill);
    if (!on || g.done) return;
    if (!g.started) Start();
    if (!g.capture) {
        if (!BeginRoom(g.room)) return;
    }
    g.capture->TickTone();
    const std::vector<V::TestFrame>& record = g.capture->TestRecord();
    const Room& room = kRooms[g.room];
    while (g.judged < record.size() && static_cast<int>(g.judged) < g.frames) {
        const int f = static_cast<int>(g.judged++);
        const double in = g.inRms[static_cast<size_t>(f)];
        const double out = record[static_cast<size_t>(f)].outRms;
        if (f >= room.measureFrom + kSkip && f < room.measureTo - kSkip) {
            g.measureIn += in * in;
            g.measureOut += out * out;
        }
        if (room.voiceTo > room.voiceFrom && f >= room.voiceFrom + kSkip && f < room.voiceTo - kSkip) {
            g.voiceIn += in * in;
            g.voiceOut += out * out;
        }
    }
    if (g.judged < static_cast<size_t>(g.frames)) {
        if (NowMs() > g.deadlineMs)
            Finish(RV::Outcome::Invalid, "room %s was not played to its end in time: %zu of %d frames", room.name, g.judged,
                   g.frames);
        return;
    }
    const int delayMs = g.capture->EchoDelayMs();
    g.capture->Stop();
    g.capture.reset();
    JudgeRoom(room, delayMs);
    if (g.done) return;
    ++g.room;
    if (g.room >= kRoomCount) Finish(RV::Outcome::Pass, "%s", g.summary.c_str());
}

}  // namespace coop::dev::echo_drill
