// coop/dev/seventh_week_drill.h -- [dev] the seventh week's Grays, Firetank and invasion (row seventh_week_drill;
// coop/creatures/gray_sync, coop/creatures/firetank_sync, coop/player/player_damage).
//
// Set on the host and ONE client, with VOTVCOOP_CAN_DIR on both. The host fires graysforest, waits until its Grays'
// controller serves the client and its ATV is zapped, touches a Gray with the client's puppet (the client's knock-down
// must be delivered and the host must not fall), then fires graystank, force-deploys its tank saucer, switches its
// Firetank's flame on and off and ignites the client. Red: seventh_week_off on every peer. Ends on `rig: VERDICT
// seventh_week PASS|FAIL|INVALID`. It MUTATES the world.
#pragma once

#include <windows.h>

namespace coop::dev::seventh_week_drill {

DWORD WINAPI Thread(LPVOID arg);

}  // namespace coop::dev::seventh_week_drill
