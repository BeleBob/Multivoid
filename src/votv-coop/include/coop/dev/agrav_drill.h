// coop/dev/agrav_drill.h -- [dev] the Ariral float's lift, drop and show on one client (coop/world/agrav_sync).
//
// Set `agrav_drill` on the host and ONE client (slot 1). The host stages a cup before its player, sends its element id, and
// tells the lane a lift at 50 cm/s, a drop, then the show's begin and end at the host. The client's copy must lose gravity
// for the lift and take it back at the drop, and the client's own trigger copy must show the float and end it. Each peer
// says `rig: VERDICT agrav PASS|FAIL|INVALID` (the host judges PASS); a client's wait that sees no effect says FAIL, and a
// bound only says INVALID. Reds on the host: agrav_sync_off (no AgravState rows) and agrav_show_off (no float cues).
// It MUTATES the world. Game thread.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::agrav_drill {

// Advance this peer's steps. Every gameplay tick in a world. Game thread. A latched flag read when off.
void Tick(coop::net::Session* session);
// The session ended: back to the first step.
void OnDisconnect();

}  // namespace coop::dev::agrav_drill
