// coop/dev/hole_repair_drill.h -- the Hole Repair's room, guards and Igetis on a client (coop/world/hole_sync).
// hole_repair_drill=1 on BOTH peers. The host spawns an event_bottomHoleController_C on its own player, whose box opens
// the Hole. Slot 1 must hold the bottom room at the host's place, the host's guards and the Igetis. The host says
// `rig: VERDICT hole_repair PASS|FAIL|INVALID`; a bound says INVALID. Red: hole_repair_off. Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::hole_repair_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::hole_repair_drill
