// coop/props/rdrone_sync.h -- the remote drone is the host's: where it flies, whether it is on, and its energy; and a
// ridden sled, a seat, a swing seat or a paddle is its sitter's to sync, granted by the host.
//
// prop_rdrone_C hovers by its own tick while `active` and drains its `energy`; the laptop's app flies it through
// `move()`. A client refuses the drone's tick, asks its summed flight (RdroneAsk) and switch press of the host, and
// takes the host's switch and energy (RdroneState), shown through the drone's own `upd`; the host claims a running
// drone's drive and sends every drone to a joiner. prop_sled_C's tick pushes the rider's keys: the rider's machine
// claims it through the prop syncer (`Ride`) while it rides, the host granting it. A swivel seat (`prop_seat_C`), a
// swing seat (`prop_sitSwingSeat_C`) and a prop a player paddles from (a `prop_paddle_C` in hand) are claimed the
// same way while the player sits on them. [dev] seat_claim_off skips the seat and paddle claim, the red of
// coop/dev/seat_sync_drill. Game thread.
#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct RdroneStatePayload;
struct RdroneAskPayload;
}  // namespace coop::net

namespace coop::rdrone_sync {

// Keep the session and register the watches on the drone and the sled. Idempotent.
void Install(coop::net::Session* session);

// Settles the watches; CLIENT: sends the summed flight asks; every peer: claims the sled and seat its player rides. Per frame.
void Tick();

// HOST, at a joiner's world-ready edge: every drone's state, to that slot.
void SendJoinSnapshotForSlot(int slot);

// HOST: a client's ask, its length checked by the dispatcher.
void OnAsk(int senderSlot, const coop::net::RdroneAskPayload& p);

// CLIENT: the host's state, its length checked by the dispatcher.
void OnState(const coop::net::RdroneStatePayload& p);

// CLIENT (coop/props/remote_prop): a prop copy was bound to element id `eid`; a state held for it is applied.
void OnBound(uint32_t eid, void* actor);

// CLIENT: the world changed under the session: the states held, the asks summed and the ridden sled go.
void OnClientWorldReady();

// Session end.
void OnDisconnect();

}  // namespace coop::rdrone_sync
