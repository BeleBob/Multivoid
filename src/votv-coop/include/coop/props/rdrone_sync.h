// coop/props/rdrone_sync.h -- the remote drone is the host's: where it flies, whether it is on, and its energy; a ridden
// sled, a seat, a swing seat or a paddle is its sitter's to sync, and a physgun's held prop its holder's, granted by the
// host. The drone (prop_rdrone_C) hovers by its own tick while `active`, drains its `energy` and is flown through
// `move(forward, rot, up)` by the laptop's app; a client refuses its tick, asks the summed flight (RdroneAsk) and
// switch press of the host, and takes the host's switch and energy (RdroneState) through the drone's own `upd`; the
// host claims a running drone's drive and sends every drone to a joiner. prop_sled_C's tick pushes the rider's keys:
// the rider's machine claims it through the prop syncer (reason Ride) while it rides. A swivel seat (prop_seat_C), a
// swing seat (prop_sitSwingSeat_C) and a prop a player paddles from (prop_paddle_C in hand) are claimed the same way
// while the player sits on them; a prop a physgun holds (`objectPickup`) is that player's to sync (reason Tool).
// [dev] seat_claim_off skips the seat and paddle claim, the red of coop/dev/seat_sync_drill. Game thread.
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

// Settles the watches; CLIENT: sends the summed flight asks; every peer: claims the sled and seat its player rides,
// the prop its physgun holds and the prop its paddle moves. Per frame.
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

// [dev] the drone sync drill's hands: read a drone's energy and switch; the host writes both and publishes the state;
// a client queues a flight ask as its own `move` would; how many flight asks this host has run; a gun's held prop
// (`objectPickup` set to `prop`, then the hold claim as ClaimHeld would make it).
bool DevReadState(void* drone, float& energy, bool& active);
bool DevSetState(void* drone, bool active, float energy);
bool DevQueueMove(void* drone, float forward, float rot, float up);
uint32_t DevMovesRun();
bool DevHoldGun(void* gun, void* prop);

}  // namespace coop::rdrone_sync
