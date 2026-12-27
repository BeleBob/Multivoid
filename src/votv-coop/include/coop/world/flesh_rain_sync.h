// coop/world/flesh_rain_sync.h -- the flesh rain is the host's roll, and it rains on every player.
//
// The day cycle rolls the rain on each machine's own hour pulse (ue_wrap/world/flesh_rain), so a client would see a rain
// the others do not. A client refuses every rain its own game begins, and the host's rain is the one that falls.
// HOST: a rain's begin play sends EventCue kCueFleshRain to every client whose world is ready, and begins a rain for each
// of them who stands beyond 150 m (a rain's reach) of the host and of every client already rained on; its camera reads
// answer that client's puppet (coop/creatures/served_player), and its 2D sounds are not heard on the host. A client
// within that reach shares the rain over it. The clumps are born on the host and cross on the clump lane
// (coop/props/clump_birth). A client who leaves ends the rain begun for it.
// CLIENT: the cue begins a rain with no clumps, which plays the intro there: the event on, the sounds and the shake.
// A player who joins during a rain gets the cue at its world-ready edge and the clumps that fall, but no rain of its own.
// The join's post-snapshot settle leaves the host's mirrors out of its count (coop/session/world_load_episode), so the
// joiner streams its pose while the rain falls. Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::flesh_rain_sync {

inline constexpr uint32_t kCueFleshRain = 169;  // no place: the intro plays at the receiver's own camera

void Install(coop::net::Session* session);
bool OnCue(const coop::net::EventCuePayload& p);
void SendJoin(int slot);     // HOST: a joiner whose world is ready
void OnPeerLeft(int slot);   // HOST: before served_player drops the leaver's records
void OnDisconnect();

uint32_t DevPlayed();   // [dev] the cues this client played, since the process began

}  // namespace coop::flesh_rain_sync
