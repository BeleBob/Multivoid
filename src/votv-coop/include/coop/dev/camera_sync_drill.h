// coop/dev/camera_sync_drill.h -- [dev] a security camera's watched light, aim and name are the host's on every peer
// (coop/interactables/camera_watch_sync, camera_aim_sync, camera_screen_sync).
//
// The host and ONE client, the same camera_sync_drill=run on both, VOTVCOOP_CAN_DIR on both. The host spawns a
// prop_camera_bad_C beside its player and gives slot 1 its key. Then, in turn: slot 1 reports the camera watched and
// both copies' spec bit must be on; slot 1 turns the camera and the host's copy must take its targets, then the host
// turns it and slot 1's copy must take the host's; slot 1 renames it and the host's camera must take the name, then the
// host renames it and slot 1's copy must take the host's name. The host says `rig: VERDICT camera-sync`, on a bound
// INVALID. Red: camera_sync_off on the host (the lanes take no client's report, turn or rename), the host FAILs.
// Game thread.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::camera_sync_drill {

// Per pump tick; a latched string compare when off.
void Tick(coop::net::Session* session);

// Back to the first step for a new session.
void OnDisconnect();

}  // namespace coop::dev::camera_sync_drill
