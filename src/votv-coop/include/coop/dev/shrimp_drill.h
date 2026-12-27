// coop/dev/shrimp_drill.h -- [dev] the Arirals' shrimp eater leaves a shrimp a client's player is near or watching
// (coop/props/shrimp_eater_authority).
//
// shrimp_drill=run on the host and slot 1: the client calls its own eat (refused); the host's eat is called with its last spot
// beside slot 1 (refused as near), with a shrimp 150 m ahead of slot 1's aim (refused as seen), and with a shrimp 400 m off
// (let through). Red: shrimp_eater_off. The host says `rig: VERDICT shrimp_drill PASS|FAIL|INVALID`; a bound only says
// INVALID. Lines tagged [SHRIMP-DRILL]. Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::shrimp_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* session);

// The session ended: the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::shrimp_drill
