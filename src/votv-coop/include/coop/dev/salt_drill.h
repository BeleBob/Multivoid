// coop/dev/salt_drill.h -- [dev] the salt event's piles and their dropped heart on every peer (coop/world/saltpile_sync).
//
// salt_drill=run (host and slot 1): the host spawns a saltpile_C at a chosen place and rotation; slot 1 must have the
// mirror within 50 cm at the same rotation, its own dropHeart must be refused (its heart stays visible), and the host's
// dropHeart then hides slot 1's heart. salt_drill=join (host and slot 2): the host spawns the pile and drops its heart
// before slot 2 joins; slot 2 must get the pile with its heart hidden at its ready edge. Red: salt_sync_off. The host says
// `rig: VERDICT salt_drill PASS|FAIL|INVALID`; a bound only says INVALID. Lines tagged [SALT-DRILL]. Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::salt_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* session);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::salt_drill
