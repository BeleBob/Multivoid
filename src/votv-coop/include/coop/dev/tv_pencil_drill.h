// coop/dev/tv_pencil_drill.h -- [dev] two shared-world births are the host's (`[dev] tv_pencil_drill=tv|paper`, BOTH
// peers; slot 1 is the client under test; coop/world/spawn_authority's TV spawner row, coop/props/prop_drop_intent's
// drawable paper birth). The host judges and says `rig: VERDICT tvpencil PASS|FAIL|INVALID`.
//   tv: slot 1 spawns a prop_tvSpawner_C; its begin play must be refused at the script gate and the spawner must stand.
//     Red tv_pencil_tv_row_off: the row is left out, the spawner mints its TV and ends itself (FAIL).
//   paper: slot 1 spawns a prop_paper_drawable_C; the birth must reach the host as a drop intent and the host's copy
//     must stand there. Red tv_pencil_paper_off: the birth is dropped at the client (FAIL).
// Both arms MUTATE the world. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::tv_pencil_drill {

void Tick(coop::net::Session* session);
void OnDisconnect();

}  // namespace coop::dev::tv_pencil_drill
