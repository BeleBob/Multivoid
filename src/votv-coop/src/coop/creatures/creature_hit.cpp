// coop/creatures/creature_hit.cpp -- see coop/creatures/creature_hit.h.

#include "coop/creatures/creature_hit.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"  // laser_hit_off: the laser drill's red
#include "coop/creatures/hunt_gray.h"
#include "coop/creatures/npc_mirror_brain.h"
#include "coop/element/element.h"
#include "coop/element/registry.h"

#include "ue_wrap/actors/ambient_creature.h"
#include "ue_wrap/core/reflection.h"

namespace coop::creature_hit {

namespace R  = ue_wrap::reflection;
namespace EL = coop::element;

bool IsCreature(void* actor) {
    if (!actor) return false;
    const EL::Registry& reg = EL::Registry::Get();
    const EL::ElementId eid = reg.EidForActor(actor);
    if (eid == EL::kInvalidId) return false;
    const EL::Element* el = reg.Get(eid);
    return el && coop::npc_mirror_brain::CarriesFamily(*el);  // an Npc, or a family's own prop
}

bool IsLaser(void* actor) {
    if (!actor) return false;
    const std::wstring cls = R::ClassNameOf(actor);
    return cls == L"doohickeyLazer_red_C" || cls == L"doohickeyLazer_C";
}

bool IsRozitalShot(void* actor) {
    int hops = 0;
    for (void* cls = actor ? R::ClassOf(actor) : nullptr; cls && hops < 4; cls = R::SuperStructOf(cls), ++hops)
        if (R::ToString(R::NameOf(cls)) == L"tentacleBallShot_C") return true;
    return false;
}

bool IsDelivered(void* actor) {
    if (ue_wrap::ambient_creature::IsWalker(actor)) return true;  // a prop, not an Npc, and its copy's timers are off
    // A Firetank, a world-actor mirror on a client whose drive, sight and flame are refused (coop/world/spawn_authority).
    if (actor && R::ClassNameOf(actor) == L"firetank_C") return true;
    // The Grays' controller, whose punch the host serves to the player a gray reached (coop/creatures/hunt_gray): a
    // client's copy never makes it.
    if (coop::hunt_gray::IsController(actor)) return true;
    // The Killer Birch, a world-actor mirror on a client whose tick is parked (coop/creatures/birch_sync).
    if (actor && R::ClassNameOf(actor) == L"birch_C") return true;
    // The Thunder Wisp's zap, which its mirror on a client never makes (its tick is parked there).
    if (actor && R::ClassNameOf(actor) == L"hoelUfoAttack_C") return true;
    if (IsRozitalShot(actor)) return true;
    // A laser, the angry bunny's or a dodecahedron's: its begin play, where it shoots, is refused on a client
    // (coop/world/spawn_authority), so the host's laser is the only hit.
    // [dev] laser_hit_off, the laser drill's red: undelivered, as before.
    static const bool laserOff = coop::config::ResolveFlag(coop::config_registry::rows::laser_hit_off);
    if (!laserOff && IsLaser(actor)) return true;
    return IsCreature(actor) && coop::npc_mirror_brain::IsParkedClass(R::ClassOf(actor));
}

}  // namespace coop::creature_hit
