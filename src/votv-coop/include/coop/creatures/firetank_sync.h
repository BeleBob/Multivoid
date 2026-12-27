// coop/creatures/firetank_sync.h -- the Firetank's flame shows on every player's machine.
//
// firetank_C crosses as a world-actor mirror whose drive, sight and fire are refused on a client
// (coop/world/spawn_authority), so its flamethrower (a flamethrower_C actor it holds) never lit there. The flame's
// Activate(bNewActive) shows its effect and its loop and switches on its tick, whose traces set alight what it
// touches; the host's burn of a client's body reaches that client as its own ignite (coop/player/player_damage).
// HOST: a flamethrower's Activate is sent with the Firetank's place (EventCue 201 on, 202 off). CLIENT: the copy's
// flame shows or stops its effect and its loop, its tick left off, so it burns nothing here. Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::firetank_sync {

// The EventCue ids; the cue registry's ids are append-only.
inline constexpr uint32_t kCueFlameOn = 201;    // the Firetank's place
inline constexpr uint32_t kCueFlameOff = 202;   // the Firetank's place

void Install(coop::net::Session* session);

// The watch, retried until registered. Game thread, once a tick.
void Tick();

// A client's receiver: true when the cue was this lane's.
bool OnCue(const coop::net::EventCuePayload& p);

void OnDisconnect();

// [dev], for the seventh week drill: host cues sent, client cues shown, and whether the host's watch is live.
uint32_t DevSentCount();
uint32_t DevShownCount();
bool DevWatchLive();

// [dev], for the drill: whether the Firetank `tank`'s flame effect and loop components read active. Game thread.
bool DevFlameActive(void* tank, bool& effect, bool& loop);

}  // namespace coop::firetank_sync
