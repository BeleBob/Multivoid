// coop/world/rozital_hole_sync.h -- event_bottomHoleController_C and its grate/fence opening on every peer.
//
// On overlap, event_bottomHoleController_C spawns prop_rozitalBeacon_C actors and a static grate prop
// (both ride the prop lane), destroys holeGrate, and sets holeFence's StaticMesh mobility to Movable.
//   HOST   -- hears each event_bottomHoleController_C birth (EventCue 182) and watches the overlap
//             trigger (EventCue 183). SendJoin replays a live controller, and the opened state.
//   CLIENT -- refuses its own overlap (no second beacons or grate prop); spawns the mirror controller
//             on 182 and destroys holeGrate, setting holeFence's StaticMesh Movable, on 183.
//   RED    -- the [dev] rozital_hole_off row silences both sides, as before the lane.

#pragma once

#include "coop/session/disconnect_edge.h"

#include <cstdint>

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::rozital_hole_sync {

inline constexpr uint32_t kCueRozitalHoleAt   = 182;  // x, y, z = the controller's world location
inline constexpr uint32_t kCueRozitalHoleFire = 183;  // x, y, z = the host's overlap fired

void Install(coop::net::Session* session);
void Tick();
bool OnCue(const coop::net::EventCuePayload& p);
void SendJoin(int slot);
void OnDisconnect(coop::subsystems::DisconnectEdge edge);

// [dev], the drill's reads: the holeFence's StaticMesh mobility (0 Static, 1 Stationary, 2 Movable; -1 unread), whether
// holeGrate stands, whether the lane is on (its red arm is off), and how many controller cues this host has sent.
namespace dev {
int      FenceMobility();
bool     GrateAlive();
bool     LaneActive();
uint32_t AtCuesSent();
}  // namespace dev

}  // namespace coop::rozital_hole_sync
