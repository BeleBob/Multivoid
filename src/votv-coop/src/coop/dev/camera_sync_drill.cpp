// coop/dev/camera_sync_drill.cpp -- see coop/dev/camera_sync_drill.h.

#include "coop/dev/camera_sync_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/interactables/camera_aim_sync.h"
#include "coop/interactables/camera_screen_sync.h"
#include "coop/interactables/camera_watch_sync.h"
#include "coop/interactables/interactable_sync.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/join_progress.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "harness/autotest/peer_signal.h"

#include "ue_wrap/core/asset_load.h"
#include "ue_wrap/core/cached_obj_ref.h"
#include "ue_wrap/core/field_io.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/devices/security_camera.h"
#include "ue_wrap/engine/engine.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::camera_sync_drill {
namespace {

namespace E  = ue_wrap::engine;
namespace R  = ue_wrap::reflection;
namespace PS = harness::autotest::peer_signal;
namespace RV = coop::rig_verdict;
namespace sc = ue_wrap::security_camera;
using ue_wrap::FVector;

constexpr const char* kTag  = "camera-sync";
constexpr const char* kHead = "[CAMERA-SYNC-DRILL] ";
constexpr const wchar_t* kCameraPath  = L"/Game/objects/prop_camera_bad.prop_camera_bad_C";
constexpr float    kBesideCm  = 150.f;
constexpr uint64_t kBoundMs   = 120000;   // a setup wait (world ready, the camera, its key): INVALID past it
constexpr uint64_t kSyncMs    = 20000;    // a sync wait (a mark, a bit, the targets, the name): FAIL/INVALID past it
constexpr float    kAimTol    = 0.05f;
constexpr float    kAim1X = 12.f, kAim1Y = 7.f, kAim1Zoom = 3.f;    // the client's turn
constexpr float    kAim2X = 20.f, kAim2Y = 9.f, kAim2Zoom = 5.f;    // the host's turn after it
constexpr wchar_t  kClientName[] = L"CAM_DRILL_CLIENT";
constexpr wchar_t  kHostName[]   = L"CAM_DRILL_HOST";

bool On() {
    static const bool on = coop::config::ResolveEnum(coop::config_registry::rows::camera_sync_drill) == "run";
    return on;
}

enum class HStep : uint8_t { Start, Spawn, WaitFound, WatchAsk, AimAsk, AimWait, NameAsk, HostNameWait, Done };
enum class CStep : uint8_t { Start, Key, Found, WatchAsk, WatchApply, AimAsk, AimHost, NameAsk, HostName, Done };
HStep g_h = HStep::Start;
CStep g_c = CStep::Start;
uint64_t g_at = 0;
bool g_began = false;
std::wstring g_key;
ue_wrap::CachedObjRef g_cam;   // HOST: the camera it spawned; CLIENT: its copy

void GoH(HStep s) { g_h = s; g_at = ::GetTickCount64(); }
void GoC(CStep s) { g_c = s; g_at = ::GetTickCount64(); }
bool HostExpired() { return ::GetTickCount64() - g_at > kBoundMs; }
bool SyncExpired() { return ::GetTickCount64() - g_at > kSyncMs; }

void HostSay(RV::Outcome o, const std::string& why) {
    UE_LOGI("%s%s", kHead, why.c_str());
    RV::Say(kTag, o, "%s", why.c_str());
    GoH(HStep::Done);
}

std::string Narrow(const std::wstring& w) { return std::string(w.begin(), w.end()); }
std::wstring Widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

bool PeekIs(const char* name, const char* want) {
    std::string v;
    return PS::Peek(name, v) && v == want;
}

bool ReadAim(void* cam, float& x, float& y, float& zoom) { return coop::camera_aim_sync::DevReadAim(cam, x, y, zoom); }
bool AimIs(void* cam, float x, float y, float zoom) {
    float cx = 0.f, cy = 0.f, cz = 0.f;
    return ReadAim(cam, cx, cy, cz) && std::fabs(cx - x) <= kAimTol && std::fabs(cy - y) <= kAimTol &&
           std::fabs(cz - zoom) <= kAimTol;
}
bool ReadName(void* cam, std::wstring& out) {
    const int32_t off = cam ? R::FindPropertyOffset(R::ClassOf(cam), L"cameraName") : -1;
    if (off < 0) return false;
    out = ue_wrap::field_io::ReadFStringAt(cam, off);
    return true;
}
bool Named(void* cam, const wchar_t* want) {
    std::wstring n;
    return ReadName(cam, n) && n == want;
}

// HOST: spawns the camera beside its player, once it reads a place.
bool Spawn(void* me) {
    FVector at{};
    if (!E::TryGetActorLocation(me, at)) return false;
    const FVector fwd = E::GetActorForwardVector(me);
    const FVector origin{at.X + fwd.X * kBesideCm, at.Y + fwd.Y * kBesideCm, at.Z + 30.f};
    void* const cls = ue_wrap::asset_load::LoadObjectByPath(kCameraPath);
    if (!cls) { HostSay(RV::Outcome::Invalid, "prop_camera_bad_C did not load"); return false; }
    const ue_wrap::FRotator rot{0.f, 0.f, 0.f};
    void* const cam = E::BeginDeferredSpawn(cls, origin, rot);
    if (!cam || !E::FinishDeferredSpawn(cam, origin, rot)) {
        HostSay(RV::Outcome::Invalid, "the host's camera did not spawn");
        return false;
    }
    g_cam.Set(cam);
    return true;
}

void HostTick(coop::net::Session& s) {
    switch (g_h) {
    case HStep::Start: {
        if (!g_began) {
            g_began = true;
            if (!PS::Begin(kTag)) { GoH(HStep::Done); return; }
            g_at = ::GetTickCount64();
        }
        if (!coop::host_world_settle::Settled() || !s.IsSlotWorldReady(1) || !PeekIs("cam_ready", "1")) {
            if (HostExpired()) HostSay(RV::Outcome::Invalid, "the host's world or slot 1 never came ready");
            return;
        }
        void* const me = coop::players::Registry::Get().Local();
        if (!me) return;
        if (!Spawn(me)) return;
        GoH(HStep::Spawn);
        return;
    }
    case HStep::Spawn: {
        void* const cam = g_cam.Get();
        if (!cam) { HostSay(RV::Outcome::Invalid, "the host's camera died before it had a key"); return; }
        const std::wstring key = coop::interactable_sync::CameraKeyOf(cam);
        if (key.empty()) {
            if (HostExpired()) HostSay(RV::Outcome::Invalid, "the host's camera carries no usable key");
            return;
        }
        g_key = key;
        PS::Mark("cam_key", Narrow(key));
        UE_LOGI("%scamera key=%ls", kHead, key.c_str());
        GoH(HStep::WaitFound);
        return;
    }
    case HStep::WaitFound: {
        if (PeekIs("cam_fail", "1")) { HostSay(RV::Outcome::Invalid, "slot 1 never found the camera"); return; }
        if (!PeekIs("cam_found", "1")) {
            if (HostExpired()) HostSay(RV::Outcome::Invalid, "slot 1 never found the camera");
            return;
        }
        PS::Mark("cam_watch_ask", "1");
        GoH(HStep::WatchAsk);
        return;
    }
    case HStep::WatchAsk: {
        if (PeekIs("cam_watch_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 never read the host's watched light"); return; }
        if (!PeekIs("cam_watch_ok", "1")) {
            if (SyncExpired()) HostSay(RV::Outcome::Invalid, "slot 1's watch word never came");
            return;
        }
        void* const cam = g_cam.Get();
        bool watched = false;
        if (!cam || !sc::ReadWatched(cam, watched) || !watched) {
            HostSay(RV::Outcome::Fail, "the host's camera is not watched after slot 1's report");
            return;
        }
        PS::Mark("cam_aim_ask", "1");
        GoH(HStep::AimAsk);
        return;
    }
    case HStep::AimAsk: {
        if (PeekIs("cam_aim_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 could not turn the camera"); return; }
        if (!PeekIs("cam_aim_sent", "1")) {
            if (SyncExpired()) HostSay(RV::Outcome::Invalid, "slot 1's aim word never came");
            return;
        }
        void* const cam = g_cam.Get();
        if (!cam) { HostSay(RV::Outcome::Invalid, "the host's camera died"); return; }
        if (!AimIs(cam, kAim1X, kAim1Y, kAim1Zoom)) {
            // The ask rides the next camera_aim_sync tick; a bound here means it never landed.
            if (SyncExpired()) HostSay(RV::Outcome::Fail, "the host's camera never took slot 1's turn");
            return;
        }
        if (!coop::camera_aim_sync::DevTurn(cam, kAim2X, kAim2Y, kAim2Zoom)) {
            HostSay(RV::Outcome::Invalid, "the host's own turn did not run");
            return;
        }
        PS::Mark("cam_aim_host", "1");
        GoH(HStep::AimWait);
        return;
    }
    case HStep::AimWait: {
        if (PeekIs("cam_aim_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 never took the host's turn"); return; }
        if (!PeekIs("cam_aim_ok", "1")) {
            if (SyncExpired()) HostSay(RV::Outcome::Invalid, "slot 1's aim answer never came");
            return;
        }
        void* const cam = g_cam.Get();
        if (!cam || !AimIs(cam, kAim2X, kAim2Y, kAim2Zoom)) {
            HostSay(RV::Outcome::Fail, "the host's camera does not hold its own turn");
            return;
        }
        PS::Mark("cam_name_ask", "1");
        GoH(HStep::NameAsk);
        return;
    }
    case HStep::NameAsk: {
        if (PeekIs("cam_name_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 could not rename the camera"); return; }
        if (!PeekIs("cam_name_ok", "1")) {
            if (SyncExpired()) HostSay(RV::Outcome::Invalid, "slot 1's name word never came");
            return;
        }
        void* const cam = g_cam.Get();
        if (!cam) { HostSay(RV::Outcome::Invalid, "the host's camera died"); return; }
        if (!Named(cam, kClientName)) {
            if (SyncExpired()) HostSay(RV::Outcome::Fail, "the host's camera never took slot 1's name");
            return;
        }
        if (!coop::camera_screen_sync::DevRename(cam, kHostName)) {
            HostSay(RV::Outcome::Invalid, "the host's own rename did not go out");
            return;
        }
        PS::Mark("cam_name_host", "1");
        GoH(HStep::HostNameWait);
        return;
    }
    case HStep::HostNameWait: {
        if (PeekIs("cam_name_host_fail", "1")) { HostSay(RV::Outcome::Fail, "slot 1 never took the host's name"); return; }
        if (!PeekIs("cam_name_host_ok", "1")) {
            if (SyncExpired()) HostSay(RV::Outcome::Invalid, "slot 1's rename answer never came");
            return;
        }
        HostSay(RV::Outcome::Pass,
                "the camera was watched, turned both ways and named both ways: the host's state reached slot 1, and "
                "slot 1's reached the host");
        return;
    }
    default:
        return;
    }
}

void ClientTick(coop::net::Session& s) {
    switch (g_c) {
    case CStep::Start: {
        if (!g_began) {
            g_began = true;
            if (!PS::Begin(kTag)) { GoC(CStep::Done); return; }
        }
        if (!coop::net_pump::HasAnnouncedWorldReady() ||
            coop::join_progress::CurrentPhase() != coop::join_progress::Phase::Idle)
            return;
        if (coop::players::Registry::Get().LocalPeerId() != 1) { GoC(CStep::Done); return; }
        PS::Mark("cam_ready", "1");
        GoC(CStep::Key);
        return;
    }
    case CStep::Key: {
        std::string k;
        if (!PS::Peek("cam_key", k)) {
            if (HostExpired()) GoC(CStep::Done);
            return;
        }
        g_key = Widen(k);
        GoC(CStep::Found);
        return;
    }
    case CStep::Found: {
        void* const cam = g_key.empty() ? nullptr : coop::interactable_sync::FindCamera(g_key);
        if (!cam) {
            if (HostExpired()) { PS::Mark("cam_fail", "1"); GoC(CStep::Done); }
            return;
        }
        g_cam.Set(cam);
        UE_LOGI("%scamera key=%ls found", kHead, g_key.c_str());
        PS::Mark("cam_found", "1");
        GoC(CStep::WatchAsk);
        return;
    }
    case CStep::WatchAsk: {
        if (!PeekIs("cam_watch_ask", "1")) return;
        coop::camera_watch_sync::DevForceLocalWatch(g_key);
        GoC(CStep::WatchApply);
        return;
    }
    case CStep::WatchApply: {
        void* const cam = g_cam.Get();
        bool watched = false;
        if (cam && sc::ReadWatched(cam, watched) && watched) {
            PS::Mark("cam_watch_ok", "1");
            GoC(CStep::AimAsk);
            return;
        }
        if (SyncExpired()) {
            UE_LOGW("%sslot 1's camera never read the host's watched light", kHead);
            PS::Mark("cam_watch_fail", "1");
            GoC(CStep::Done);
        }
        return;
    }
    case CStep::AimAsk: {
        if (!PeekIs("cam_aim_ask", "1")) return;
        void* const cam = g_cam.Get();
        if (!cam || !coop::camera_aim_sync::DevTurn(cam, kAim1X, kAim1Y, kAim1Zoom)) {
            PS::Mark("cam_aim_fail", "1");
            GoC(CStep::Done);
            return;
        }
        PS::Mark("cam_aim_sent", "1");
        GoC(CStep::AimHost);
        return;
    }
    case CStep::AimHost: {
        if (!PeekIs("cam_aim_host", "1")) {
            if (SyncExpired()) GoC(CStep::Done);
            return;
        }
        void* const cam = g_cam.Get();
        if (cam && AimIs(cam, kAim2X, kAim2Y, kAim2Zoom)) {
            PS::Mark("cam_aim_ok", "1");
            GoC(CStep::NameAsk);
            return;
        }
        if (SyncExpired()) {
            UE_LOGW("%sslot 1's camera never took the host's turn", kHead);
            PS::Mark("cam_aim_fail", "1");
            GoC(CStep::Done);
        }
        return;
    }
    case CStep::NameAsk: {
        if (!PeekIs("cam_name_ask", "1")) return;
        void* const cam = g_cam.Get();
        if (!cam || !coop::camera_screen_sync::DevRename(cam, kClientName)) {
            PS::Mark("cam_name_fail", "1");
            GoC(CStep::Done);
            return;
        }
        PS::Mark("cam_name_ok", "1");
        GoC(CStep::HostName);
        return;
    }
    case CStep::HostName: {
        if (!PeekIs("cam_name_host", "1")) return;
        void* const cam = g_cam.Get();
        if (cam && Named(cam, kHostName)) {
            PS::Mark("cam_name_host_ok", "1");
            GoC(CStep::Done);
            return;
        }
        if (SyncExpired()) {
            UE_LOGW("%sslot 1's camera never took the host's name", kHead);
            PS::Mark("cam_name_host_fail", "1");
            GoC(CStep::Done);
        }
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* session) {
    if (!On() || !session || !session->running() || g_h == HStep::Done || g_c == CStep::Done) return;
    if (session->role() == coop::net::Role::Host) HostTick(*session);
    else ClientTick(*session);
}

void OnDisconnect() {
    if (!On()) return;
    g_h = HStep::Start;
    g_c = CStep::Start;
    g_at = 0;
    g_began = false;
    g_key.clear();
    g_cam.Reset();
}

}  // namespace coop::dev::camera_sync_drill
