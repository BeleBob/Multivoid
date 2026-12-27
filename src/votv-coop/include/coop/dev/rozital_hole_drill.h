// coop/dev/rozital_hole_drill.h -- the rozital hole's controller, grate and fence on a client (coop/world/rozital_hole_sync).
// rozital_hole_drill=1 on BOTH peers. The host spawns an event_bottomHoleController_C on its own player, whose box
// overlaps and opens the hole. Slot 1 must hold the mirrored controller, have lost holeGrate and read holeFence's
// StaticMesh Movable. The host says `rig: VERDICT rozital_hole PASS|FAIL|INVALID`; a bound says INVALID.
// Red: rozital_hole_off. Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::rozital_hole_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::rozital_hole_drill
