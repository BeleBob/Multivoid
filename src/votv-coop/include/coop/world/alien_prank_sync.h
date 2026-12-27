// coop/world/alien_prank_sync.h -- hillRollerSpawner_C and alienJump_C cutouts on every peer.
//
// Both prank spawners display a paperalien rig, play an outsideAlien-* sound on Box overlap, and
// spawn prop_C/prop_food_C (which ride the prop lane).
//   HOST   -- hears each hillRollerSpawner_C / alienJump_C birth from the object index (EventCue 182 rot, 183/184 at)
//             and watches their Box overlaps (EventCue 185 fire). SendJoin replays live spawners.
//   CLIENT -- refuses local Box overlap and spawn() (no duplicate props); spawns the cutout copy
//             on 159/160 and plays the matching outsideAlien-* audio cue on 161.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::alien_prank_sync {

inline constexpr uint32_t kCueAlienPrankRot  = 182;  // x = pitch, y = yaw, z = roll (sent before At)
inline constexpr uint32_t kCueHillRollerAt   = 183;  // x, y, z = hillRollerSpawner_C location
inline constexpr uint32_t kCueAlienJumpAt    = 184;  // x, y, z = alienJump_C location
inline constexpr uint32_t kCueAlienPrankFire = 185;  // x, y, z = overlap fired location

void Install(coop::net::Session* session);
void Tick();
bool OnCue(const coop::net::EventCuePayload& p);
void SendJoin(int slot);
void OnDisconnect();

// [dev] How many of a client's own overlap/spawn calls the lane refused, for the drill. Any thread.
unsigned DevRefused();

}  // namespace coop::alien_prank_sync
