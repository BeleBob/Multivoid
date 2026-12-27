// coop/dev/arir_ship_cave_drill.h -- [dev] the signal-lab Ariral ship and the Antibreather cave's rock are the host's
// (row arir_ship_cave_drill, every peer; coop/world/arir_ship_sync, coop/world/cave_rock_sync). Slot 1 is the client
// under test; the host judges and says `rig: VERDICT ariral-ship-cave PASS|FAIL|INVALID`.
//   ship: the host runs arirShipAppear_C's own trigger; slot 1's copy must become visible. Red:
//     arir_ship_cave_ship_off on the host (the cue is not sent: FAIL).
//   cave: slot 1 opens its own rock first, the host then opens and shuts its rock; slot 1's copy must end shut. Red:
//     arir_ship_cave_cave_off on the host (the state is not sent: FAIL).
//   join: the host sets the ship up and the cave shut before slot 1 is in the world; a joiner must get both. Reds:
//     either host red above.
// The ship, cave and join arms MUTATE the world. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::arir_ship_cave_drill {

void Tick(coop::net::Session* session);

// Back to the first step, the peer words cleared.
void OnDisconnect();

}  // namespace coop::dev::arir_ship_cave_drill
