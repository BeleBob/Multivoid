// coop/dev/battery_charger_drill.h -- [dev] the battery charger's four slots are the host's
// (coop/interactables/battery_charger_sync). battery_charger_drill=run on the host and slot 1: the host spawns a
// battery charger before slot 1's puppet and seeds its four slots (b1=25, b2=40, b3/b4 empty, plugged=2, powered);
// slot 1 waits for its copy to take the host's row, puts a battery of charge 10 into the empty slot 2 through the
// charger's own action 4, and takes it out again. The host must take both and every copy must agree. The host says
// `rig: VERDICT battery_charger PASS|FAIL|INVALID`; a bound passing says INVALID. Red battery_charger_sync_off: the
// lane is off, so the host's copies never take the client's put (FAIL). Lines tagged [BCHG-DRILL].

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::battery_charger_drill {

// Per frame. A latched read when the drill is off.
void Tick(coop::net::Session* session);

void OnDisconnect();

}  // namespace coop::dev::battery_charger_drill
