// coop/player/remote_player_tail.cpp -- the aim direction and head-anchor queries of RemotePlayer
// (remote_player.cpp). See coop/player/remote_player.h.

#include "coop/player/remote_player.h"
#include "coop/config/config.h"
#include "coop/config/config_registry.h"

#include "coop/dev/atv_riders_arm.h"
#include "coop/dev/puppet_head_probe.h"
#include "coop/player/client_model.h"
#include "coop/player/local_body.h"
#include "coop/player/skin_registry.h"
#include "coop/player/skin_effects.h"
#include "coop/player/players_registry.h"
#include "coop/player/puppet_seat.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/engine/engine.h"
#include "ue_wrap/engine/engine_hurt_flash.h"
#include "ue_wrap/engine/world_identity.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/actors/puppet.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/sdk_profile.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace coop {

namespace E = ue_wrap::engine;

namespace {

// steady_clock millis, as remote_player.cpp's local helper.
uint64_t NowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// The same convention as the head look: yaw = the wire yaw + the head-yaw delta, pitch = the controller pitch; the unit
// forward is (cp cos y, cp sin y, sin p).
ue_wrap::FVector AimForward(float yaw, float headYawDelta, float pitch) {
    constexpr float kDeg2Rad = 0.01745329252f;
    const float yawRad   = (yaw + headYawDelta) * kDeg2Rad;
    const float pitchRad = pitch * kDeg2Rad;
    const float cp = std::cos(pitchRad);
    return { cp * std::cos(yawRad), cp * std::sin(yawRad), std::sin(pitchRad) };
}

// How far the game lowers a crouched player's camera under its upright place over the capsule's centre (mainPlayer's
// crouchRoot, 0 upright and -45 crouched). A player who gets up from a fall is crouched until they press the key.
constexpr float kCrouchedEyeDropCm = 45.f;

}  // namespace

// The same convention as the head look: yaw = the wire yaw + the head-yaw delta, pitch = the controller pitch; the unit
// forward is (cp cos y, cp sin y, sin p).
ue_wrap::FVector RemotePlayer::GetSyncedAimDirection() const {
    return AimForward(curYaw_, curHeadYawDelta_, curPitch_);
}

ue_wrap::FVector RemotePlayer::GetLatestAimDirection() const {
    return AimForward(targetYaw_, targetHeadYawDelta_, targetPitch_);
}

bool RemotePlayer::TryGetEyePosition(ue_wrap::FVector& out) const {
    out = {};
    if (!valid()) return false;
    // The puppet's own camera component first: the point its game traces from. A component whose world location did not
    // read answers the exact origin, which no camera is at.
    ue_wrap::FVector cam{};
    if (E::ReadMainPlayerCameraLocation(actor_, cam) && !(cam.X == 0.f && cam.Y == 0.f && cam.Z == 0.f) &&
        std::isfinite(cam.X) && std::isfinite(cam.Y) && std::isfinite(cam.Z)) {
        out = cam;
        // The puppet's own body never crouches, so its camera stands at the upright height over a centre that has sunk.
        if (Crouched()) out.Z -= kCrouchedEyeDropCm;
        return true;
    }
    // Else the head bone as it is: no nameplate lift, no filter -- a point the sender's eye can be measured against.
    ue_wrap::FVector bone{};
    if (!TryReadHeadBone(bone) || !std::isfinite(bone.X) || !std::isfinite(bone.Y) || !std::isfinite(bone.Z)) return false;
    out = bone;
    return true;
}

bool RemotePlayer::TryGetHeadPosition(ue_wrap::FVector& out) const {
    const auto finite = [](const ue_wrap::FVector& v) { return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z); };
    if (TryReadHeadBone(out) && finite(out)) return true;
    if (!TryGetLocation(out) || !finite(out)) return false;
    out.Z += 65.f;   // the capsule's centre to a standing head
    return true;
}

bool RemotePlayer::TryGetHeadAnchor(ue_wrap::FVector& out) const {
    out = {};
    if (!valid()) return false;
    // The anchor is the head bone (TryReadHeadBone; a bone-less mesh anchors at the component transform), lifted above
    // the skull. The per-frame anim jitter is smoothed below.
    ue_wrap::FVector raw{};
    const bool haveBone = TryReadHeadBone(raw);
    if (haveBone) {
        raw.Z += coop::plate_lift::kBaseCm;
    } else {
        // The transient fallback (a dying component, the pre-first-anim tick): the actor pivot. With
        // neither readable there is no anchor.
        if (!TryGetLocation(raw)) return false;
        raw.Z += 30.f;
    }
    // Smoothing: X and Y pass through raw (the plate must track walking with zero lag), and only Z,
    // where the jitter lives (head bob, crouch blends, the flop), runs through a ~70 ms low-pass.
    // dt is real elapsed time, so several same-tick callers advance the filter once; a
    // teleport-sized jump or the first sample snaps.
    const uint64_t now = NowMs();
    const float dz = raw.Z - headAnchorZ_;
    constexpr float kSnapZCm = 200.f;
    // The snap test routes NaN: a NaN bone read must fall into the snap branch (healed the tick the
    // raw turns finite), not the advance branch, which would poison the anchor forever, since NaN
    // fails every comparison.
    if (headAnchorAtMs_ == 0 || !(dz >= -kSnapZCm && dz <= kSnapZCm)) {
        headAnchorZ_ = raw.Z;
    } else if (now > headAnchorAtMs_) {
        const float dtMs = static_cast<float>(now - headAnchorAtMs_);
        headAnchorZ_ += dz * (1.f - std::exp(-dtMs / 70.f));
    }
    headAnchorAtMs_ = now;
    out = {raw.X, raw.Y, headAnchorZ_};
    return true;
}

bool RemotePlayer::TryGetPlateAnchor(ue_wrap::FVector& out, ue_wrap::FVector* headPoint) const {
    if (!TryGetHeadAnchor(out)) return false;
    if (headPoint) *headPoint = out;
    out.Z += coop::plate_lift::LiftCm(plateWorn_) - coop::plate_lift::kBaseCm;
    return true;
}

void RemotePlayer::SetNickname(std::wstring name) { nickname_ = std::move(name); }

}  // namespace coop
