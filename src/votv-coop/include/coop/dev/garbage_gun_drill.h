// coop/dev/garbage_gun_drill.h -- [dev] a client's garbage gun clump is made by the host (coop/props/garbage_gun_sync).
//
// garbage_gun_drill=run on host and slot 1: slot 1 takes the garbage gun into its hand and calls its left use; its own
// clump must be gone from the client and the host must make the clump, which must reach the client. Red
// garbage_gun_off on both: the client's clump stays and the drill must say FAIL. The host says `rig: VERDICT garbage_gun
// PASS|FAIL|INVALID`; a bound says INVALID. Lines tagged [GARBAGE-GUN]. Dev layer.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::garbage_gun_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* session);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::garbage_gun_drill
