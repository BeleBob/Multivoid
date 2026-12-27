// coop/dev/repeater_voice_drill.h -- drill: a mic repeater's clip is recorded from the player's own voice and played from
// the repeater (coop/voice/repeater_voice). Row repeater_voice_drill (config_registry_rows_dev_repeater.inc): a host alone
// with voice.test_tone=1; `rig: VERDICT repeater-voice PASS|FAIL|INVALID`. Red: repeater_voice_drill=red leaves the clip
// unplayed, and the drill must FAIL. Game thread.

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::repeater_voice_drill {

// Every pump tick in a session. A latched enum read when off.
void Tick(coop::net::Session* session);

// A session ended: the spawned repeater is dropped and the drill starts over.
void OnDisconnect();

}  // namespace coop::dev::repeater_voice_drill
