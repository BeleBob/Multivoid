// coop/dev/dreambase_drill.h -- [dev] the host's dreamer_dreambase_C marker is on every player (coop/world/dreambase_sync).
//
// dreambase_drill=run on EVERY peer (host, slot 1, and slot 2 joining last): the host fires runEvent("dreambase"), whose
// dreamer_dreambase_C marker the lane sends at its birth; slot 1 and the late joiner must each show a marker at the
// host's place. dreambase_drill=two is the two-peer arm (host and slot 1 only). The host says `rig: VERDICT dreambase
// PASS|FAIL|INVALID`; a bound only says INVALID. Red dreambase_off (every peer). Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::dreambase_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::dreambase_drill
