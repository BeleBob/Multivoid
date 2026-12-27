// coop/world/arir_ship_sync.h -- the Ariral ship story event's arrival cue on every player's machine. The host watches
// arirShipAppear_C::runTrigger and sends EventCue 182; each client replays it on its own level-placed trigger, and its
// own un-replayed run is refused. The ship itself (arirShip_C) crosses on the world-actor lane
// (coop/world/world_actor_sync, the allowlist in ue_wrap/core/sdk_profile_names.h). Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::arir_ship_sync {

inline constexpr uint32_t kCueArirShipAppear = 182;  // x, y, z of arirShipAppear_C::runTrigger

// Store the session; the watch on arirShipAppear_C::runTrigger is registered once per process. Called every pump tick.
void Install(coop::net::Session* session);

// A client's receiver: true when the cue was this lane's.
bool OnCue(const coop::net::EventCuePayload& p);

void OnDisconnect();

// [dev] The replays this client ran, and how many of those calls dispatched, since the process began (the drill's read).
uint32_t DevReplays();
uint32_t DevReplayRan();

}  // namespace coop::arir_ship_sync
