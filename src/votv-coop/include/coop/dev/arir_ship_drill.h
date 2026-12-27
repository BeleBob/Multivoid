// coop/dev/arir_ship_drill.h -- [dev] the Ariral ship story event reaches every player (coop/world/arir_ship_sync,
// coop/world/world_actor_sync). Row arir_ship_drill, reds arir_ship_send_off, arir_ship_birth_off. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::arir_ship_drill {

void Tick(coop::net::Session* session);
void OnDisconnect();

}  // namespace coop::dev::arir_ship_drill
