// ue_wrap/actors/creature_look.cpp -- see ue_wrap/actors/creature_look.h.

#include "ue_wrap/actors/creature_look.h"

#include "ue_wrap/actors/creature_body.h"
#include "ue_wrap/core/kismet_timer.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/sdk_profile.h"
#include "ue_wrap/engine/engine_skel_physics.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>

namespace ue_wrap::creature_look {
namespace {

namespace P = profile;
namespace R = reflection;

constexpr const wchar_t* kBallAnimClass = L"tentacleBall_prot_Skeleton_AnimBlueprint1_C";

// A wait of `lo` to `hi` seconds, as the graphs roll it.
float Wait(float lo, float hi) {
    static std::minstd_rand s_rng{std::random_device{}()};
    return std::uniform_real_distribution<float>(lo, hi)(s_rng);
}

// Says a timer step failed, once per step. False, so a step's failure reads `return Failed(...)`.
bool Failed(const char* step) {
    static const char* said[16] = {};
    static int count = 0;
    for (int i = 0; i < count; ++i)
        if (std::strcmp(said[i], step) == 0) return false;
    if (count < 16) said[count++] = step;
    UE_LOGW("creature_look: %s did not run on a mirror -- said once", step);
    return false;
}

void* LiveAt(void* base, size_t off) {
    void* const v = base ? *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(base) + off) : nullptr;
    return v && R::IsLive(v) ? v : nullptr;
}

}  // namespace

bool ApplyGray(void* gray) {
    if (!gray || !R::IsLive(gray)) return false;
    bool ok = creature_body::AttachMesh(gray, L"SpringArm", {});
    if (!kismet_timer::Set(gray, L"sound", Wait(5.f, 10.f), true)) ok = Failed("the Gray's hum timer");
    return ok;
}

bool ApplyTentacleBall(void* ball) {
    if (!ball || !R::IsLive(ball)) return false;
    bool ok = creature_body::AttachMesh(ball, L"SpringArm", {});
    ok = creature_body::KeepAnim(ball, kBallAnimClass) && ok;
    if (!kismet_timer::Set(ball, L"goTalk", Wait(15.f, 30.f), false)) ok = Failed("the scout ball's chatter timer");
    return ok;
}

bool MeshOnArm(void* character) {
    if (!character || !R::IsLive(character)) return false;
    void* const mesh = LiveAt(character, P::off::ACharacter_Mesh);
    void* const arm = creature_body::ComponentOf(character, L"SpringArm");
    return mesh && arm && engine::GetComponentAttachParent(mesh) == arm;
}

}  // namespace ue_wrap::creature_look
