// coop/world/saltpile_sync.h -- salt piles spawned by the salt event appear on every peer.
//
// saltpile_C derives from actor_save_C (no BeginPlay, no Tick). Its only function is dropHeart(),
// which spawns a goregib_o prop_C at the pile's heart component and hides the heart. Because
// runEvent("salt") is host-only (kNoReplayRows) and no lane carries saltpile_C, clients never saw
// the piles.
//   HOST   -- hears each saltpile_C's birth from the object index and sends its rotation and
//             location (EventCue 188 then 189); watches dropHeart and relays EventCue 190 so
//             clients hide the heart (the dropped goregib_o prop rides the prop lane). SendJoin
//             replays live piles (and hidden-heart state) to a joiner.
//   CLIENT -- refuses local dropHeart so no duplicate goregib_o prop spawns; spawns a mirror
//             saltpile_C at the host's transform on cue 189 (unless one is already within 50 cm)
//             and hides its heart component on cue 190. Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::saltpile_sync {

// Append-only EventCue ids.
inline constexpr uint32_t kCueSaltPileRot       = 188;  // x = pitch, y = yaw, z = roll (sent before At)
inline constexpr uint32_t kCueSaltPileAt        = 189;  // x, y, z = world location; spawns copy if absent
inline constexpr uint32_t kCueSaltPileDropHeart = 190;  // x, y, z = world location; hides heart component

void Install(coop::net::Session* session);

// Sends the host's new piles, retries queued client spawns. Game thread.
void Tick();

// Client receiver: true when the cue belongs to this lane.
bool OnCue(const coop::net::EventCuePayload& p);

// HOST: replays all live saltpiles to a joining slot at world-ready. Game thread.
void SendJoin(int slot);

void OnDisconnect();

}  // namespace coop::saltpile_sync
