// ue_wrap/actors/wisp_zap.cpp -- see ue_wrap/actors/wisp_zap.h.
//
// No class pointer is kept across calls: hoelUfoAttack_C is a Blueprint class and dies with its world (a class looked
// up again through the object index answers a new listing). IsZap caches only its last class with the listing id it was
// found under, as the other lanes do, and SpawnShow resolves both classes on every spawn.

#include "ue_wrap/actors/wisp_zap.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/engine/engine.h"

#include <cstdint>
#include <cstring>

namespace ue_wrap::wisp_zap {
namespace {

namespace OI = object_index;
namespace R  = reflection;

// The zap's class as the object index lists it now, or null while it is not loaded. A class unloaded and loaded again
// (even at the same address) answers another listing id, so a stale one is never handed out.
void* LoadedZapClass() {
    static void* s_cls = nullptr;
    static uint64_t s_listing = 0;
    if (!s_cls || OI::ClassListingId(s_cls) != s_listing) {
        s_cls = OI::ClassByName(kZapClass);
        s_listing = s_cls ? OI::ClassListingId(s_cls) : 0;
    }
    return s_cls;
}

struct TargetWrite {
    void*   point;
    int32_t offset;
};

void SetTarget(void* ctx, void* zap) {
    const auto* const w = static_cast<const TargetWrite*>(ctx);
    std::memcpy(static_cast<char*>(zap) + w->offset, &w->point, sizeof(void*));
}

}  // namespace

bool IsZap(void* obj) {
    if (!obj) return false;
    void* const cls = LoadedZapClass();
    if (!cls) return false;
    void* const objCls = R::ClassOf(obj);
    return objCls && R::IsDescendantOfAny(objCls, &cls, 1);
}

void* SpawnShow(const FVector& from, const FVector& to) {
    // Resolved on every spawn: the class may have unloaded and loaded again with the world, so no pointer outlives it.
    void* const cls = item_spawn::LoadedClass(kZapClass);
    void* const pointCls = item_spawn::LoadedClass(L"TargetPoint");
    if (!cls || !pointCls) return nullptr;
    const int32_t offTarget = R::FindPropertyOffset(cls, L"target");
    if (offTarget < 0) {
        static uint64_t s_failListing = 0;
        const uint64_t listing = OI::ClassListingId(cls);
        if (listing != s_failListing) {
            s_failListing = listing;
            UE_LOGE("wisp_zap: hoelUfoAttack_C's target did not resolve");
        }
        return nullptr;
    }
    void* const point = engine::SpawnActor(pointCls, to);
    if (!point) return nullptr;
    engine::SetActorLifeSpan(point, 3.f);
    TargetWrite write{point, offTarget};
    return engine::SpawnActor(cls, from, false, &SetTarget, &write);
}

}  // namespace ue_wrap::wisp_zap
