// coop/dev/arir_gun_drill.h -- [dev] an arir gun's opening, shot and closing on every player (row arir_gun_drill;
// coop/props/arir_gun_sync).
//
// Set on the host and ONE client, with VOTVCOOP_CAN_DIR on both. Slot 1 takes an arir gun into its hand, opens it, fires
// three shots and closes it; the host's copy of the gun must open, fire each shot and close. Red: arir_gun_off on every
// peer. Ends on `rig: VERDICT arir-gun PASS|FAIL|INVALID`. It MUTATES the world.
#pragma once

#include <windows.h>

namespace coop::dev::arir_gun_drill {

DWORD WINAPI Thread(LPVOID arg);

}  // namespace coop::dev::arir_gun_drill
