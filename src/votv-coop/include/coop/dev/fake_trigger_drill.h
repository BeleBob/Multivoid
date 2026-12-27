// coop/dev/fake_trigger_drill.h -- a client's fakeGrays trigger breaks the host's server (coop/interactables/serverbox_sync).
// fake_trigger_drill=run on BOTH peers: slot 1 picks its own trigger (the trigger_fakeLmaos_C of the smallest dish
// index), says the dish that trigger names, walks to it (director) and runs its runTrigger, as its volume's entry
// does. The host fixes the server of the dish slot 1 named, gives it a calibration, and says it armed it. The host
// says `rig: VERDICT faketrigger PASS|FAIL|INVALID`: PASS when that dish's server is broken on the host and its
// calibration zero; a bound or a walk that never arrives says INVALID. Red: fake_trigger_ask_off (slot 1). Dev layer.
#pragma once

namespace coop::net { class Session; }

namespace coop::dev::fake_trigger_drill {

// Advances this peer's steps; a latched read when off. Game thread.
void Tick(coop::net::Session* s);

// The session ended: the drill starts over, its walk ended.
void OnDisconnect();

}  // namespace coop::dev::fake_trigger_drill
