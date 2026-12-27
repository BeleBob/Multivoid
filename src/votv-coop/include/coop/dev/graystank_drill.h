// coop/dev/graystank_drill.h -- [dev] the graystank event's tank saucer and firetank reach every player (row graystank_drill;
// coop/world/flyover_sync, coop/world/world_actor_sync).
//
// Set on the host and ONE client, with VOTVCOOP_CAN_DIR on both. The host fires the graystank event, force-deploys its tank
// saucer (ufoDropper_tank_C) and tells the client where the firetank_C its crate mints stands; the client must have the
// saucer's copy shown and the firetank's mirror there. Red: graystank_off on both peers. Ends on `rig: VERDICT graystank
// PASS|FAIL|INVALID`. It MUTATES the world.
#pragma once

#include <windows.h>

namespace coop::dev::graystank_drill {

DWORD WINAPI Thread(LPVOID arg);

}  // namespace coop::dev::graystank_drill
