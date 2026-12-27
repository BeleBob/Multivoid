// coop/dev/seat_sync_drill.h -- [dev] a seat its player sits on is that player's to sync (coop/props/rdrone_sync).
// seat_sync_drill=run on BOTH peers (host and slot 1): the host spawns a prop_seat_C beside slot 1's puppet and writes
// its element id; slot 1 finds its mirror, sits on it with the game's own sit, and must have the seat's drive granted
// while it sits (prop syncer reason Ride). The host says `rig: VERDICT seat_sync PASS|FAIL|INVALID`; a bound passing
// says INVALID. Red: seat_claim_off (CLIENT) skips the claim, so the client reports no syncing entry and the drill
// must FAIL. Lines tagged [SEAT-SYNC-DRILL]. Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::seat_sync_drill {

// Advances this peer's steps; a latched enum read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over, the seat and sit box forgotten.
void OnDisconnect();

}  // namespace coop::dev::seat_sync_drill
