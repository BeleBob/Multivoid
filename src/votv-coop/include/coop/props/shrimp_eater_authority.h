// coop/props/shrimp_eater_authority.h -- the Arirals eat a shrimp no player is near or watching.
//
// shrimpEaterMaster_C's `eat`, every 15 s, takes the shrimp nearest the last one it ate and, unless player 0 is within
// 100 m of that spot or the shrimp was rendered in the last 5 s, plays the eat sound, leaves an empty pack and destroys
// the shrimp. Every peer ran its own against its own player: a client's eat destroyed the shrimp for everyone through
// the prop destroy seam, and its empty pack stayed on that client. CLIENT: its `eat` is refused. HOST: its `eat` is
// also refused for a shrimp a client's player is within 100 m of, or had in view in the last 5 s, read twice a second
// from that player's streamed eye and aim; the host's player stays the game's own check. Game thread.

#pragma once

#include <cstdint>

namespace coop::net { class Session; }

namespace coop::shrimp_eater_authority {

void Install(coop::net::Session* session);

// The watch, retried until registered, and the host's view reads. Game thread, once per pump tick.
void Tick();

void OnDisconnect();

// [dev] The shrimp drill's view of what the gate decided, counted since the session began.
struct DrillStats {
    uint32_t clientRefused = 0;  // a client's eat cancelled
    uint32_t hostNear = 0;       // the host's eat cancelled: a client's player within 100 m of the last spot
    uint32_t hostSeen = 0;       // the host's eat cancelled: a client's player had the shrimp in view
    uint32_t hostAllowed = 0;    // the host's eat let through by this lane
    bool watchLive = false;      // the eat watch is registered and live
};
DrillStats Stats();

}  // namespace coop::shrimp_eater_authority
