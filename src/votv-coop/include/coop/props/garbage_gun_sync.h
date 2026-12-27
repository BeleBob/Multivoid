// coop/props/garbage_gun_sync.h -- a garbage gun's clump is made by the host.
//
// The garbage gun's left use (prop_garbageGun_C.playerHandUse_LMB) spawns a prop_garbageClump_C at the shooter's camera and
// throws it along the camera's forward. The clump has no key, so a client's lay landed on its own machine alone: the host
// never saw it and no other peer got one. Here a client's use is watched at the script gate: the clump it made is read for
// its start and speed, sent to the host (GarbageShot) and removed on that client; the host checks the sender's body is
// within 6 m of the start and the sender's 150 ms gap, makes the clump, and its birth crosses as any clump's does
// (clump_birth). The host's own use is the game's. A joiner sees the host's clumps as any clump of the host's world.
// Game thread.

#pragma once

#include <cstdint>

namespace coop::net {
class Session;
struct GarbageShotPayload;
}  // namespace coop::net

namespace coop::garbage_gun_sync {

// Watch the gun's left use and cache the session. Idempotent. Game thread.
void Install(coop::net::Session* session);

// HOST: a client's shot, checked by the dispatch. The sender's body must stand within 6 m of the clump's start; a
// sender's shots are at least 150 ms apart. Game thread.
void OnGarbageShot(int senderSlot, const coop::net::GarbageShotPayload& p);

// Session end: the watch stays registered; the per-session counts and the per-slot gap go.
void OnDisconnect();

// [dev] The garbage gun drill's view of what the lane did, counted since the session began.
struct DrillStats {
    uint32_t clientShots = 0;       // a client's use whose clump went to the host
    uint32_t clientRemoved = 0;     // ... and whose local clump was removed
    uint32_t clientSendFailed = 0;  // ... whose GarbageShot could not be sent
    uint32_t hostMade = 0;          // the host's clump made from a client's shot
    uint32_t hostRefusedReach = 0;  // the host refused a shot whose start was beyond 6 m of the sender's body
    uint32_t hostRefusedGap = 0;    // the host refused a shot inside the sender's 150 ms gap
    uint32_t hostSpawnFailed = 0;   // the host could not make the clump
    bool watchLive = false;         // the use watch is registered and live
    float lastMadeX = 0.f, lastMadeY = 0.f, lastMadeZ = 0.f;  // the last clump the host made, at its start
};
DrillStats Stats();

}  // namespace coop::garbage_gun_sync
