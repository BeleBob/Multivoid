// coop/dev/soap_drill.h -- [dev] a soap bar's uses are the host's (`[dev] soap_drill=on`, BOTH peers; slot 1 the client
// under test; coop/props/soap_sync). The host lays a soap bar of 5 uses by slot 1's body; slot 1 holds a dry sponge and
// uses the bar on it; the host must take the use (its bar 5 -> 4) and send the count; the host then uses its own bar on
// a sponge and slot 1's copy must read the host's 3. The host says `rig: VERDICT soap PASS|FAIL|INVALID`.
// Red soap_ask_off: the client's ask is not sent, its copy keeps its own count and the host's bar stays whole (FAIL).
// The run MUTATES the world. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::soap_drill {

void Tick(coop::net::Session* session);
void OnDisconnect();

}  // namespace coop::dev::soap_drill
