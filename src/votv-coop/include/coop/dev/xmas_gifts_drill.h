// coop/dev/xmas_gifts_drill.h -- [dev] the Christmas tree's gift spawn is the host's (`[dev] xmas_gifts_drill=on`,
// BOTH peers; slot 1 the client under test; coop/creatures/nisse_sync, AnomalyAsk op 3). The host lays a
// prop_xmastree_C; slot 1 calls its copy's spawnGifts, which must be refused there and asked of the host; the host's
// spawnGifts must make prop_xmasgift_C gifts on the host and none locally on slot 1. The host says
// `rig: VERDICT xmas-gifts PASS|FAIL|INVALID`. Red xmas_gift_ask_off: slot 1's own tree spawns its gifts locally (FAIL).
// The run MUTATES the world. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::xmas_gifts_drill {

void Tick(coop::net::Session* session);
void OnDisconnect();

}  // namespace coop::dev::xmas_gifts_drill
