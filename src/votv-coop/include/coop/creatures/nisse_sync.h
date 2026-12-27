// coop/creatures/nisse_sync.h -- the Christmas tree's acts are the host's: the Nisse and the gifts.
//
// The Christmas tree (prop_xmastree_C) mints three Nisse (tomtenisse_C) beside itself in its `woken`, when its player
// slept through midnight; bedEvent_C runs it on each machine for that machine's own player, so each player's Nisse
// were their own and the host's reached no one. Its tick also calls `spawnGifts` when its player sleeps through
// midnight, which spawns four prop_xmasgift_C props, so each peer's sleeper got only its own. HOST: the tree and the
// vengeful soul (nisse_soul_C) are catch sources, the Nisse cross as world-actor mirrors and the host's gift boxes
// cross as props. CLIENT: its tree's `woken` is cancelled and, when its own player slept through midnight, asked of
// the host (AnomalyAsk op 2); its `spawnGifts` is cancelled and asked of the host (AnomalyAsk op 3, the tree's
// place), and the host runs its tree's `woken` (marking its night) or `spawnGifts` once per sender a day. A client's
// swing at a Nisse is a hit intent (coop/creatures/hit_target_creature). Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
}  // namespace coop::net

namespace coop::nisse_sync {

inline constexpr const wchar_t* kNisseClass = L"tomtenisse_C";

void Install(coop::net::Session* session);

// The watch, retried until registered. Game thread, once a tick.
void Tick();

// HOST: a client's player woke with its tree's night marked (AnomalyAsk op 2).
void OnWokenAsk(uint8_t senderSlot);

// HOST: a client's tree was to spawn its gifts at the placed tree (AnomalyAsk op 3).
void OnGiftsAsk(uint8_t senderSlot, float x, float y, float z);

void OnDisconnect();

namespace dev {   // called only from src/coop/dev/ (the xmas gifts drill); inert unless called
uint32_t GiftAsks();   // CLIENT: AnomalyAsk op 3 asks the session took for sending
uint32_t GiftRuns();   // HOST: spawnGifts calls made for a client's ask
}  // namespace dev

}  // namespace coop::nisse_sync
