// coop/world/hole_sync.h -- the Hole Repair (rozitalHole) on every player's machine.
//
// The event spawns event_bottomHoleController_C on the host alone, a save actor whose box (by the main computer) opens
// the Hole: the bottom room (holeBottom_C), the device and its four beacons (props, on the prop lanes), the patrol
// controller, whose guards (kavotia_C, the NPC lane) and Igetis (igetis_C, the world-actor lane) cross as its spawns,
// inert on a client (coop/world/spawn_authority). A joiner loads the controller and the room from its save.
// HOST: its room at the room's birth and to a joiner (EventCue 201), and to a joiner whether its controller stands (202).
// CLIENT: the controller's box refused; a room made at 201 where it has none; its own controller ended when the join's
// 202 says the host has none. A Rozital shot's hit on this player is refused (the host's is delivered).

#pragma once

#include "coop/session/disconnect_edge.h"

#include <cstdint>

// The guards. A guard's sense and its charge trace from its head to its target and give up on a hit, which a puppet's
// body is, so the host's guards did not take a client for their target. HOST: a guard that sensed nobody, while the
// Igetis is not visited, is handed the nearest client's body within 50 m, and a client's body within 5 m of the Igetis
// visits it; a guard's trace while it targets a client's body reads clear; each shot goes out (203 its rotation, 204
// its place) and one whose line crosses a client's body is that client's addDamage (coop/player/player_hit); the
// Igetis's montage start goes out (205). CLIENT: a shot's copy fires for its beam with its point damage a thousandth;
// the Igetis's copy plays the montage at 205. Game thread.

namespace coop::net {
class Session;
struct EventCuePayload;
}  // namespace coop::net

namespace coop::hole_sync {

// The EventCue id; the cue registry's ids are append-only.
inline constexpr uint32_t kCueHoleRoom = 201;    // the bottom room's place
inline constexpr uint32_t kCueHoleLive = 202;    // x = 1 the host's controller stands, 0 it has none
inline constexpr uint32_t kCueShotRot = 203;     // a guard's shot: x, y, z = its pitch, yaw, roll
inline constexpr uint32_t kCueShotAt = 204;      // a guard's shot: its place, after its rotation
inline constexpr uint32_t kCueIgetisPlay = 205;  // the Igetis's montage starts (its place)

void Install(coop::net::Session* session);

// The watches, hooks and the host's room and shot sends, retried until registered. Game thread, once a tick.
void Tick();

// A client's receiver: true when the cue was this lane's.
bool OnCue(const coop::net::EventCuePayload& p);

// HOST: the rooms and whether the controller stands, to a joiner at its world-ready (coop/session/connect_replay).
void SendJoin(int slot);

// The session edge: a host whose last client left keeps its world's hooks and state.
void OnDisconnect(coop::subsystems::DisconnectEdge edge);

// [dev], the drill's reads: whether the lane is on (its red arm is off), and whether this host has sent a room's place.
namespace dev {
bool LaneActive();
bool RoomCueSent();
}  // namespace dev

}  // namespace coop::hole_sync
