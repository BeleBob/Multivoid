// coop/creatures/creature_hit.h -- what a creature is, for the code that judges a hit on a player.
//
// The one place that knows it: an actor is a creature when the element registry names it an Npc element, or a prop of a
// parked family (the murder kerfur) -- the real creature on the host, its mirror on a client. coop/player/player_damage
// asks it for the caller of a hit and delivers only a hit whose creature's family is parked
// (coop/creatures/npc_mirror_brain.h): that family's mirror makes no hit of its own, so the host's hit is the only one. A
// family whose mirror still hits keeps today's pair of hits and is never delivered. Game thread.

#pragma once

namespace coop::creature_hit {

// Is `actor` a creature (npc_mirror_brain::CarriesFamily of its element). False for null and for an actor with no
// element.
bool IsCreature(void* actor);

// Is `actor` a creature of a parked family (npc_mirror_brain::IsParkedClass of its class), a walking mannequin, which
// crosses as a prop with its copy's damage timer off, the Thunder Wisp's zap, which its parked mirror never makes, a
// laser (the angry bunny's or a dodecahedron's), whose copy never shoots on a client, a Firetank, whose copy's flame is
// refused, the Grays' controller, whose punch the host serves to the player a Gray reached (coop/creatures/hunt_gray)
// and which a client's copy never makes, the Killer Birch, whose mirror never ticks (coop/creatures/birch_sync), or a
// Rozital's shot, whose shooters fire none on a client?
bool IsDelivered(void* actor);

// Is `actor` a laser, the angry bunny's (doohickeyLazer_red_C) or a dodecahedron's (doohickeyLazer_C)?
bool IsLaser(void* actor);

// Is `actor` a Rozital's shot (tentacleBallShot_C, with kavotiaShot_C under it)? Its shooters, the scouts' balls and the
// Hole's guards, fire none on a client, so a client shot copy is a beam and the host's shot is the only hit.
bool IsRozitalShot(void* actor);

}  // namespace coop::creature_hit
