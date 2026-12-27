// coop/world/arir_ship_sync.h -- the Ariral ship story event reaches every player.
//
// arirShipAppear_C is a level-placed trigger: the arirShip event's box (TB_event_arirAppear) runs its runTrigger (or its
// appear(true)), which fades the ship in, plays its arrival timeline, light and particles and lights its radar point;
// its own tick fades it out once the player looks at it, and its timeline's end mails. trigger_eventt_arirShip_C's
// runTrigger spawns arirShip_C, whose begin play is the warp-in show and ends it. HOST: a post watch on runTrigger
// (and on appear, when not inside a runTrigger) sends one EventCue when the ship comes up, and to a joiner while it is
// up; arirShip_C crosses on the world-actor lane (ue_wrap/core/sdk_profile_names.h's allowlist, the host's birth
// catch). CLIENT: its own un-replayed runTrigger is refused; the cue replays runTrigger on its own copy, and the copy's
// own tick then ends it for that player when that player looks, as the game does for whoever sees it. Its fade's end is
// refused, since the host's end mails every inbox. This is the day-13 signal-lab ship (arirShipAppear_C), not the radio
// tower's arirShip_tower_C (coop/world/arir_tower_ship_sync). Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::arir_ship_sync {

// The EventCue id of the ship's appearance; the cue registry's ids are append-only.
inline constexpr uint32_t kCueArirShip = 211;

// Store the session and register the watches once. Idempotent; called at each session start.
void Install(coop::net::Session* session);

// A client's receiver: true when the cue was the ship's (handled or not).
bool OnCue(const coop::net::EventCuePayload& p);

// HOST: the ship's appearance to a joiner at its ready edge, while it is up.
void SendJoin(int slot);

// Drop the session pointer at teardown.
void OnDisconnect();

// [dev] How many live cues and join cues the host sent, and how many replays the client ran (and how many of those
// dispatched), for the drills. Any thread.
uint32_t DevSentCount();
uint32_t DevJoinSentCount();
uint32_t DevReplays();
uint32_t DevReplayRan();

}  // namespace coop::arir_ship_sync
