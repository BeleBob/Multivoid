// coop/dev/doll_sync_drill.h -- [dev] the Store's bunny doll is the host's on every peer (coop/props/doll_sync).
//
// The host and ONE client, the same doll_sync_drill=run on both, VOTVCOOP_CAN_DIR on both. The host takes a live
// ragdoll_bunnydoll_C of its world (and makes one beside its player when the world holds none), moves it 3 m, and slot 1's
// copy of that key must be there; then slot 1 puts its copy near itself and asks the host to take it there as a drag,
// and the host's doll must move to that place. The host says `rig: VERDICT doll-sync`; a bound says INVALID. Red:
// doll_sync_off on the host (its places and join set are not sent and its drags are not taken), the host FAILs.
// Game thread.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::doll_sync_drill {

// Per pump tick; a latched enum read when off.
void Tick(coop::net::Session* session);

// Back to the first step for a new session.
void OnDisconnect();

}  // namespace coop::dev::doll_sync_drill
