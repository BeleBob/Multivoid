// coop/dev/car_charger_drill.h -- [dev] the car battery charger's clips and a loose ATV battery's charge reach every player
// (coop/interactables/car_charger_sync). Row car_charger_drill, reds car_charger_send_off, car_charger_intent_off. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::car_charger_drill {

void Tick(coop::net::Session* session);
void OnDisconnect();

}  // namespace coop::dev::car_charger_drill
