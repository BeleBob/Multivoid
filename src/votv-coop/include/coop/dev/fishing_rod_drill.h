// coop/dev/fishing_rod_drill.h -- the fishing rod's line on every player (coop/props/fishing_sync).
// fishing_rod_drill=run on BOTH peers: slot 1 holds a fishing rod, casts a line and reels it in; the host's mirror of
// that hand must carry the line while cast and let it go on the reel-in. The host says `rig: VERDICT fishing-rod
// PASS|FAIL|INVALID`; a bound only says INVALID. Red fishing_rod_off on the host: the host takes no ask about a client's
// rod, so its mirror carries no line (FAIL). Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::fishing_rod_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::fishing_rod_drill
