// coop/dev/prop_blast_drill.h -- [dev] a shared prop's own blast on a client is asked of the host (the prop_blast_drill
// row, on the host and one client).
//   HOST   -- spawns a bomb barrel beside slot 1's puppet and waits for it to be expressed; its capture must then make
//             the client's requested blast once.
//   CLIENT -- breaks its mirror of that barrel; the blast must reach the host and be applied here once, never dissolved
//             with no request.
// Each peer says `rig: VERDICT prop_blast PASS|FAIL|INVALID`: PASS once its own half saw its one blast, FAIL when it saw
// a second or none by the bound, INVALID when a stage could not be set.
// Red: prop_blast_off on the client: its prop's blast is dissolved with no request, so the drill must FAIL.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::prop_blast_drill {

// Game thread, once per pump tick; a single latched read when off.
void Tick(coop::net::Session* session);

// Back to the first step.
void OnDisconnect();

}  // namespace coop::dev::prop_blast_drill
