// coop/dev/rdrone_sync_drill.h -- [dev] a remote drone is the host's, and a physgun's held prop its player's to sync
// (coop/props/rdrone_sync).
//
// The host and ONE client, the same rdrone_sync_drill=run on both, VOTVCOOP_CAN_DIR on both. The world must hold a
// prop_rdrone_C (else INVALID). The host sets the drone's switch and energy and slot 1's copy must take them, on and
// off; then slot 1 queues a flight ask (its move's sums) and the host must run it on its drone; then the host spawns a
// prop beside slot 1, slot 1 holds it through a prop_physgun_C's `objectPickup` and the host must grant the claim. The
// host says `rig: VERDICT rdrone-sync`; a bound says INVALID. Reds: rdrone_sync_off on the host (its state is not sent
// and its asks are not run) and rdrone_sync_tool_off on slot 1 (its physgun's held prop is not claimed); the host
// FAILs. Game thread.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::rdrone_sync_drill {

// Per pump tick; a latched string compare when off.
void Tick(coop::net::Session* session);

// Back to the first step for a new session.
void OnDisconnect();

}  // namespace coop::dev::rdrone_sync_drill
