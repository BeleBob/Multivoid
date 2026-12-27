// coop/dev/alien_prank_drill.h -- [dev] the hillRoller and alienJump prank spawners on every peer
// (coop/world/alien_prank_sync): row alien_prank_drill, on every peer with VOTVCOOP_CAN_DIR not required.
//
//   run:  the host spawns a hillRollerSpawner_C and an alienJump_C beside itself; slot 1 must hold one cutout copy of each at
//         the host's places and turns, its own overlap call must be refused, and both copies must go when the host fires
//         their overlaps (EventCue 185).
//   join: slot 2, joining after the host's spawners exist, must be sent both by SendJoin and hold the same copies.
// The host says `rig: VERDICT alien-prank PASS|FAIL|INVALID`; a bound says INVALID. Red: alien_prank_sync_off.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::alien_prank_drill {

// Game thread, once per pump tick; a latched enum read when off.
void Tick(coop::net::Session* session);

// Back to the first step.
void OnDisconnect();

}  // namespace coop::dev::alien_prank_drill
