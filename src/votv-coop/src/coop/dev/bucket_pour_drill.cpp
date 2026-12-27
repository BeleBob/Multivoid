// coop/dev/bucket_pour_drill.cpp -- the pour and fill arms of the bucket drill's stage: see coop/dev/bucket_pour_drill.h.
//
// pour: the host stages a full bucket before slot 1's puppet with the bucket drill's stage (StageBegin, StageStep, StageSay). Slot 1
// approaches and holds it; the host says go, slot 1 spawns one prop_sponge_bucketPour_C beside the bucket it holds, and the lane
// (coop/props/bucket_pour) sends its birth to the host and removes it here. The host's own counters and its bucket's water at the
// event decide: the host spawned one blob and its bucket lost water; a refused ask (the red pour) is a FAIL.
//
// fill: the host spawns a waterVolume_C and an empty prop_bucket_C on level floor beside slot 1's puppet, cancels the bucket's own
// tick (a drill watch on prop_bucket_C ReceiveTick, so the host's copy stays empty) and marks its row. Slot 1 waits for that row,
// writes its copy a rise as the game's tick would, and the pin (coop/props/bucket_fill) asks the host; the host judges the rise by
// its own copy's water volume, writes it and sends its row back. The client's copy's match with the host's at that row, and the
// host's FillApplied, decide; a rise that asks nothing (the red fill) is a FAIL at the client's bound.

#include "coop/dev/bucket_pour_drill.h"

#include "bucket_drill_detail.h"
#include "coop/dev/director/aimed_grab.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/dev/drill_ground.h"
#include "coop/net/session.h"
#include "coop/player/roster.h"
#include "coop/props/bucket_pour.h"
#include "coop/props/bucket_sync.h"
#include "coop/props/prop_drive_host.h"
#include "coop/props/remote_prop.h"

#include "ue_wrap/actors/bucket.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/class_resolve.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/facts/function_row.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace coop::dev::bucket_pour_drill {

UE_FACT_FN(kRowFillTick, "dev.bucket_pour_drill", L"prop_bucket_C", L"ReceiveTick", Declared);
constexpr int kTagFillTick = 0x42504631;   // 'BPF1'

namespace {

namespace D   = coop::dev::bucket_drill::detail;
namespace B   = ue_wrap::bucket;
namespace BPr = coop::bucket_pour;
namespace BS  = coop::bucket_sync;
namespace CR  = ue_wrap::class_resolve;
namespace DG  = coop::dev::drill_ground;
namespace E   = ue_wrap::engine;
namespace R   = ue_wrap::reflection;
namespace sg  = ue_wrap::script_gate;

constexpr int   kFillWaitTicks = 600;   // a rise on the client's copy that asks nothing by then is a FAIL, not a bound
constexpr float kFillRiseCm = 2.f;      // the local rise the fill leg writes on the client's copy, as a tick's fill would
constexpr float kFillEps = 0.5f;
constexpr float kWaterSurfaceAboveFloorCm = 80.f;   // the spawned volume's depth_w above the bucket's floor
constexpr float kWaterExtentCm = 300.f;

enum class Arm : uint8_t { Off, Pour, Fill };

Arm ArmOf() {
    static const Arm a = [] {
        const std::string v = coop::config::ResolveEnum(::coop::config_registry::rows::bucket_pour_drill);
        if (v == "pour") return Arm::Pour;
        if (v == "fill") return Arm::Fill;
        return Arm::Off;
    }();
    return a;
}

const char* ArmName(Arm a) {
    switch (a) {
    case Arm::Pour: return "pour";
    case Arm::Fill: return "fill";
    default: return "off";
    }
}

// A bound or a precondition read, said through the shared drill's INVALID with a formatted reason.
void InvalidF(const char* fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    D::Invalid(buf);
}

struct Pour {
    bool begun = false;
    int ph = 0, cph = 0;
    int eid = 0;
    float h0 = 0.f;
    unsigned baseSpawned = 0, baseRefused = 0, baseAsked = 0;
    std::shared_ptr<coop::director::AimedGrab> grab;   // CLIENT: the player's own grab of the bucket
} g_pour;

struct Fill {
    int ph = 0, cph = 0;
    int eid = 0;
    uint32_t seq1 = 0;
    float h0 = 0.f;
    unsigned long long baseApplied = 0, baseRefused = 0;
    unsigned baseAsked = 0;
    int calm = 0, waitTicks = 0;
    int hostCenti = 0;
    ue_wrap::CachedObjRef bucket;
} g_fill;

ue_wrap::CachedObjRef g_cancel;   // HOST: the fill leg's bucket, whose own tick the drill's watch cancels
bool g_watchTried = false, g_watchDead = false;
bool g_armed = false;

// HOST: prop_bucket_C ReceiveTick, cancelled for the fill leg's bucket alone so it stays empty for the fill ask to judge.
sg::Verdict OnFillTickPre(const sg::Call& c) {
    if (c.object && c.object == g_cancel.Get()) return sg::Verdict::Cancel;
    return sg::Verdict::Run;
}

bool WatchFillTick() {
    if (g_watchDead) return false;
    if (!g_watchTried) {
        g_watchTried = true;
        if (!sg::WatchName(kRowFillTick, kTagFillTick, &OnFillTickPre, nullptr) ||
            !sg::NameWatchLive(kRowFillTick, kTagFillTick)) {
            g_watchDead = true;
            return false;
        }
    }
    if (!sg::NameWatchLive(kRowFillTick, kTagFillTick)) {
        g_watchDead = true;
        return false;
    }
    return true;
}

void* PtrProp(void* obj, const wchar_t* name) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    void* p = nullptr;
    if (off >= 0) std::memcpy(&p, static_cast<const char*>(obj) + off, sizeof(p));
    return p && R::IsLive(p) ? p : nullptr;
}

bool WriteFloatProp(void* obj, const wchar_t* name, float v) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    if (off < 0) return false;
    std::memcpy(static_cast<char*>(obj) + off, &v, sizeof(v));
    return true;
}

bool WriteVecProp(void* obj, const wchar_t* name, const ue_wrap::FVector& v) {
    const int32_t off = obj ? R::FindPropertyOffset(R::ClassOf(obj), name) : -1;
    if (off < 0) return false;
    std::memcpy(static_cast<char*>(obj) + off, &v, sizeof(v));
    return true;
}

// HOST: the fill bucket by the stage's element id, found in this world; the staged one comes first.
void* FillBucket(int eid) {
    if (void* const b = D::LiveProp(eid)) return b;
    void* const s = D::StageBucket(0);
    return s && D::EidOf(s) == eid ? s : nullptr;
}

// ================================================================ pour ====================================================

void PourHost(coop::net::Session& s) {
    Pour& a = g_pour;
    switch (a.ph) {
    case 0: {
        if (!a.begun) {
            D::Spec sp;
            sp.plains = 1;
            D::StageBegin(sp);
            a.begun = true;
        }
        if (!D::StageStep(s)) return;
        a.ph = 1;
        D::Go();
        return;
    }
    case 1: {
        if (!D::StageSay()) return;
        void* const b = D::StageBucket(0);
        B::Plain p;
        if (!b || !B::ReadPlain(b, p)) return D::Invalid("the staged bucket cannot be read");
        a.eid = D::EidOf(b);
        if (!a.eid) return D::Invalid("the staged bucket has no element id");
        a.h0 = p.height;
        D::Fact("pour: the staged bucket eid=%d holds %.2f of %.2f cm", a.eid, static_cast<double>(p.height),
                static_cast<double>(p.maxHeight));
        a.ph = 2;
        D::Go();
        return;
    }
    case 2: {
        if (!D::Seen("c-held")) {
            D::Late("the client never said it holds its bucket");
            return;
        }
        void* const b = FillBucket(a.eid);
        B::Plain p;
        if (!b || !B::ReadPlain(b, p)) return D::Invalid("the host's bucket cannot be read once the client holds it");
        if (!coop::remote_prop::IsDrivenBy(b, D::kSlot) &&
            coop::prop_drive_host::ClientSyncerOf(static_cast<uint32_t>(a.eid)) != D::kSlot) {
            D::Late("the host's copy of the bucket is not driven by slot 1");
            return;
        }
        a.h0 = p.height;
        if (!(p.height >= 2.f)) return InvalidF("the held bucket holds %.2f cm: nothing can be poured", static_cast<double>(p.height));
        const BPr::Counts c = BPr::GetCounts();
        a.baseSpawned = c.spawned;
        a.baseRefused = c.refused;
        D::Say("go1");
        a.ph = 3;
        D::Go();
        return;
    }
    case 3: {
        const BPr::Counts c = BPr::GetCounts();
        const unsigned spawned = c.spawned - a.baseSpawned;
        const unsigned refused = c.refused - a.baseRefused;
        if (refused) {
            D::Fail("the host refused the client's pour (%u refused, %u spawned)", refused, spawned);
            return;
        }
        if (!spawned) {
            D::Late("the host never spawned the client's pour blob");
            return;
        }
        if (spawned != 1) {
            D::Fail("the host spawned %u blobs for one client blob", spawned);
            return;
        }
        void* const b = FillBucket(a.eid);
        B::Plain p;
        if (!b || !B::ReadPlain(b, p)) return D::Invalid("the host's bucket cannot be read after the pour");
        if (!(p.height < a.h0 - kFillEps)) {
            D::Fail("the host spawned the client's pour blob but its bucket's water did not drop (%.2f -> %.2f cm)",
                    static_cast<double>(a.h0), static_cast<double>(p.height));
            return;
        }
        D::Fact("pour: the host spawned the client's blob and its bucket's water dropped %.2f -> %.2f cm",
                static_cast<double>(a.h0), static_cast<double>(p.height));
        a.ph = 4;
        D::Go();
        return;
    }
    default: {
        std::string rest;
        int v[1] = {};
        if (!D::Rest("c-poured ", &rest)) {
            D::Late("the client never said its pour blob left its world");
            return;
        }
        if (!D::ParseInts(rest, 1, v)) return D::Invalid("the client's poured line could not be read");
        if (v[0] != 0) return D::Fail("the client's own pour blob stayed in its world (%d live)", v[0]);
        return D::Pass("pour: the client's blob was asked of the host and removed here, the host spawned it and drained its "
                       "bucket by it");
    }
    }
}

void PourClient() {
    Pour& a = g_pour;
    void* const me = D::Local();
    if (!me) return;
    switch (a.cph) {
    case 0: {
        if (!D::ClientBindStage(1, 0)) return;
        void* const b = D::ClientBucket(0);
        if (!b) return D::Invalid("this client's copy of the staged bucket is gone");
        if (D::Approach(me, b) <= 0) return;
        a.grab = std::make_shared<coop::director::AimedGrab>(me, b);
        a.cph = 1;
        D::Go();
        return;
    }
    case 1: {
        if (!a.grab) return D::Invalid("the bucket grab was not started");
        const coop::director::GrabState st = a.grab->Tick();
        if (st == coop::director::GrabState::Working) return;
        if (st == coop::director::GrabState::Failed)
            return InvalidF("the client's grab of the bucket failed: %s", a.grab->Why());
        void* const b = D::ClientBucket(0);
        if (!b || !E::IsMainPlayerGrabbing(me, b)) return D::Invalid("the player does not hold the bucket after its grab");
        B::Plain p;
        if (!B::ReadPlain(b, p)) return D::Invalid("the grabbed bucket cannot be read");
        a.grab.reset();
        a.baseAsked = BPr::GetCounts().asked;
        D::Say("c-held");
        a.cph = 2;
        D::Go();
        return;
    }
    case 2: {
        if (!D::Seen("go1")) {
            D::Late("the host never said go");
            return;
        }
        void* const b = D::ClientBucket(0);
        ue_wrap::FVector at{};
        if (!b || !E::TryGetActorLocation(b, at)) return D::Invalid("the grabbed bucket's place did not read");
        void* const blob = D::SpawnAt(L"prop_sponge_bucketPour", at.X, at.Y + 20.f, at.Z + 10.f);
        if (!blob) return D::Invalid("prop_sponge_bucketPour_C did not spawn");
        D::Fact("pour: this client spawned a pour blob beside its grabbed bucket at (%.0f,%.0f,%.0f)", at.X, at.Y, at.Z);
        a.cph = 3;
        D::Go();
        return;
    }
    default: {
        if (BPr::GetCounts().asked <= a.baseAsked) {
            D::Late("the client's pour blob was never asked of the host (the birth watch is dead?)");
            return;
        }
        const int live = static_cast<int>(D::LiveOf(L"prop_sponge_bucketPour_C").size());
        D::Say("c-poured " + D::Ints({live}));
        D::Finish();
        return;
    }
    }
}

// ================================================================ fill ====================================================

void FillHost(coop::net::Session& s) {
    Fill& a = g_fill;
    switch (a.ph) {
    case 0: {
        if (!D::HostMayStart(s)) return;
        void* const pup = D::Puppet();
        void* const me = D::Local();
        if (!pup || !me) {
            D::Late("the client's puppet never stood");
            return;
        }
        ue_wrap::FVector at{};
        if (!E::TryGetActorLocation(pup, at)) return D::Invalid("the client's puppet location did not read");
        const ue_wrap::FVector fwd = E::GetActorForwardVector(pup);
        const float len = std::hypot(fwd.X, fwd.Y);
        const ue_wrap::FVector near{at.X + (len > 1e-3f ? fwd.X / len : 1.f) * 70.f,
                                    at.Y + (len > 1e-3f ? fwd.Y / len : 0.f) * 70.f, at.Z};
        ue_wrap::FVector spot{};
        if (!DG::ClearFloorAt(me, near, 60.f, "bucket_pour fill", spot))
            return D::Invalid("no clear floor beside the client's puppet for the fill bucket");
        const CR::Resolved rc = CR::ResolveClass(L"waterVolume_C", CR::AnyFamily(), CR::Load::Immediate);
        if (!rc.cls) return D::Invalid("the waterVolume_C class does not resolve here");
        void* const vol = E::SpawnActor(rc.cls, {spot.X, spot.Y, spot.Z});
        if (!vol) return D::Invalid("the waterVolume_C did not spawn");
        if (!WriteFloatProp(vol, L"depth_w", spot.Z + kWaterSurfaceAboveFloorCm))
            return D::Invalid("the waterVolume_C has no depth_w property");
        void* const box = PtrProp(vol, L"Box");
        const ue_wrap::FVector ext{kWaterExtentCm, kWaterExtentCm, kWaterExtentCm};
        if (!box || !WriteVecProp(box, L"BoxExtent", ext))
            return D::Invalid("the waterVolume_C has no Box with a BoxExtent property");
        const CR::Resolved rb = CR::ResolveClass(L"prop_bucket_C", CR::AnyFamily(), CR::Load::Immediate);
        if (!rb.cls) return D::Invalid("the prop_bucket_C class does not resolve here");
        if (!WatchFillTick()) return D::Invalid("the gate took no watch on prop_bucket_C ReceiveTick");
        void* const b = E::SpawnActor(rb.cls, {spot.X, spot.Y, spot.Z + 2.f});
        if (!b) return D::Invalid("prop_bucket_C did not spawn");
        g_cancel.Set(b);
        a.bucket.Set(b);
        D::Fact("fill: the host spawned a waterVolume_C and an empty prop_bucket_C at (%.0f,%.0f,%.0f) beside the puppet, "
                "its own tick cancelled", spot.X, spot.Y, spot.Z);
        a.ph = 1;
        D::Go();
        return;
    }
    case 1: {
        void* const b = a.bucket.Get();
        if (!b) return D::Invalid("the fill drill's bucket died before it stood");
        if (!WatchFillTick()) return D::Invalid("the drill's watch on prop_bucket_C ReceiveTick died");
        if (!D::Calm(b, a.calm)) {
            D::Late("the fill bucket never came to rest");
            return;
        }
        B::Plain p;
        if (!B::ReadPlain(b, p)) return D::Invalid("the fill bucket cannot be read");
        if (!(p.height < p.maxHeight - kFillEps))
            return InvalidF("the fill bucket already holds %.2f of %.2f cm: its own tick ran", static_cast<double>(p.height),
                            static_cast<double>(p.maxHeight));
        ue_wrap::FRotator rot{};
        if (!E::TryGetActorRotation(b, rot)) return D::Invalid("the fill bucket's pose did not read");
        const float upZ = std::cos(rot.Pitch * 0.0174532925f) * std::cos(rot.Roll * 0.0174532925f);
        if (!(upZ > 0.95f)) return InvalidF("the fill bucket did not stand upright (up %.2f)", static_cast<double>(upZ));
        const int eid = D::EidOf(b);
        if (!eid) {
            D::Late("the fill bucket never got an element id");
            return;
        }
        const uint32_t seq = BS::MarkDirty(b);
        if (!seq) {
            D::Late("the fill bucket's row could not be marked");
            return;
        }
        a.eid = eid;
        a.seq1 = seq;
        a.h0 = p.height;
        a.baseApplied = BS::CountOf(BS::Count::FillApplied);
        a.baseRefused = BS::CountOf(BS::Count::FillRefused);
        D::Say("fill-stage " + D::Ints({eid, static_cast<int>(seq), D::Centi(p.height)}));
        D::Fact("fill: the bucket eid=%d stands in the spawned water volume, water %.2f of %.2f cm, its row %u marked", eid,
                static_cast<double>(p.height), static_cast<double>(p.maxHeight), seq);
        a.ph = 2;
        D::Go();
        return;
    }
    case 2: {
        std::string rest;
        if (!D::Rest("c-rise ", &rest)) {
            D::Late("the client never said its copy took the rise");
            return;
        }
        int v[1] = {};
        if (!D::ParseInts(rest, 1, v)) return D::Invalid("the client's rise line could not be read");
        D::Fact("fill: the client's copy rose to %.2f cm against the host's row %.2f cm", v[0] / 100.0, a.h0);
        a.ph = 3;
        D::Go();
        return;
    }
    case 3: {
        const unsigned long long applied = BS::CountOf(BS::Count::FillApplied) - a.baseApplied;
        const unsigned long long refused = BS::CountOf(BS::Count::FillRefused) - a.baseRefused;
        if (refused) {
            D::Fail("the host refused the client's fill (%llu refused, %llu applied)", refused, applied);
            return;
        }
        if (!applied) {
            D::Late("the host never judged the client's fill");
            return;
        }
        void* const b = a.bucket.Get();
        B::Plain p;
        if (!b || !B::ReadPlain(b, p)) return D::Invalid("the fill bucket cannot be read after its fill");
        if (!(p.height > a.h0 + kFillEps))
            return D::Fail("the host took the client's fill but its bucket stayed at %.2f cm", static_cast<double>(p.height));
        const uint32_t seq2 = BS::dev::CommitSeq(static_cast<uint32_t>(a.eid));
        if (!seq2) return D::Invalid("the host's fill row carries no seq");
        a.hostCenti = D::Centi(p.height);
        D::Say("fill-row " + D::Ints({a.eid, static_cast<int>(seq2), a.hostCenti}));
        D::Fact("fill: the host wrote %.2f cm on its copy, row %u", static_cast<double>(p.height), seq2);
        a.ph = 4;
        D::Go();
        return;
    }
    default: {
        std::string rest;
        int v[1] = {};
        if (!D::Rest("c-match ", &rest)) {
            D::Late("the client never said what its copy read at the fill's row");
            return;
        }
        if (!D::ParseInts(rest, 1, v)) return D::Invalid("the client's match line could not be read");
        if (v[0] != a.hostCenti)
            return D::Fail("the client's copy reads %.2f cm at the fill's row, the host's reads %.2f cm", v[0] / 100.0,
                           a.hostCenti / 100.0);
        return D::Pass("fill: the host judged the client's own fill by its own water, wrote the level it allows, and its row "
                       "reached the client's copy");
    }
    }
}

void FillClient() {
    Fill& a = g_fill;
    switch (a.cph) {
    case 0: {
        if (!D::ClientMayStart()) return;
        std::string rest;
        if (!D::Rest("fill-stage ", &rest)) {
            D::Late("the host's fill stage line never came");
            return;
        }
        int v[3] = {};
        if (!D::ParseInts(rest, 3, v)) return D::Invalid("the host's fill stage line could not be read");
        a.eid = v[0];
        a.seq1 = static_cast<uint32_t>(v[1]);
        a.h0 = v[2] / 100.f;
        a.cph = 1;
        D::Go();
        return;
    }
    case 1: {
        void* const copy = D::LiveProp(a.eid);
        if (!copy) {
            D::Late("this client's copy of the fill bucket never stood");
            return;
        }
        if (BS::dev::AppliedSeq(static_cast<uint32_t>(a.eid)) < a.seq1) {
            D::Late("this client's copy never got the host's first row");
            return;
        }
        B::Plain p;
        if (!B::ReadPlain(copy, p)) return D::Invalid("this client's fill bucket cannot be read");
        const float rise = p.height + kFillRiseCm;
        if (!B::WritePlain(copy, rise, p.soap, p.alcoholP, p.alcohol, p.alcReady))
            return D::Invalid("the rise could not be written on this client's copy");
        a.baseAsked = BS::CountOf(BS::Count::FillAsked);
        a.waitTicks = 0;
        D::Fact("fill: this client wrote a rise on its copy, %.2f -> %.2f cm", static_cast<double>(p.height),
                static_cast<double>(rise));
        D::Say("c-rise " + D::Ints({D::Centi(rise)}));
        a.cph = 2;
        D::Go();
        return;
    }
    case 2: {
        if (BS::CountOf(BS::Count::FillAsked) > a.baseAsked) {
            a.cph = 3;
            D::Go();
            return;
        }
        if (++a.waitTicks > kFillWaitTicks)
            return D::Fail("the client's copy took water and asked the host nothing for %d ticks: the fill ask never went", kFillWaitTicks);
        return;
    }
    default: {
        std::string rest;
        if (!D::Rest("fill-row ", &rest)) {
            D::Late("the host's fill row never came");
            return;
        }
        int v[3] = {};
        if (!D::ParseInts(rest, 3, v)) return D::Invalid("the host's fill row could not be read");
        if (BS::dev::AppliedSeq(static_cast<uint32_t>(v[0])) < static_cast<uint32_t>(v[1])) {
            D::Late("the host's fill row never reached this client's copy");
            return;
        }
        void* const copy = D::LiveProp(a.eid);
        B::Plain p;
        if (!copy || !B::ReadPlain(copy, p)) return D::Invalid("this client's fill bucket cannot be read at the fill's row");
        D::Say("c-match " + D::Ints({D::Centi(p.height)}));
        D::Finish();
        return;
    }
    }
}

void ResetAll() {
    g_pour = Pour{};
    g_fill = Fill{};
    g_cancel.Reset();
    g_armed = false;
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (!session) return;
    const Arm arm = ArmOf();
    if (arm == Arm::Off || D::Ended()) return;
    if (!g_armed) {
        g_armed = true;
        coop::dev::drill_chat::SeenHas("bkd ");   // the first read starts the chat history
    }
    D::NameVerdict(ArmName(arm));
    if (arm == Arm::Pour) {
        if (coop::roster::LocalIsHost()) PourHost(*session);
        else PourClient();
        return;
    }
    if (coop::roster::LocalIsHost()) FillHost(*session);
    else FillClient();
}

void OnDisconnect() {
    static_cast<void>(0);
    D::Reset();          // the shared stage, client copies, walks and the path's chats
    ResetAll();
    g_watchTried = g_watchDead = false;
}

}  // namespace coop::dev::bucket_pour_drill
