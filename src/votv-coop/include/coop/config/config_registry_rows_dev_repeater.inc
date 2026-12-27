// coop/config/config_registry_rows_dev_repeater.inc -- the [dev] row of the mic repeater's drill (coop/dev/repeater_voice_drill):
// its arms and its red. Included by config_registry_rows_dev_siblings.inc, so it keeps its place in every expansion of the
// list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(repeater_voice_drill, "repeater_voice_drill", "dev", "off", "off|on|red", "VOTVCOOP_REPEATER_VOICE_DRILL",
    "Drill (a host alone, with voice.test_tone=1 on): a mic repeater's clip is recorded from the player's own outgoing tone "
    "frames, then plays from the repeater through a repeater channel of the voice output. PASS when the clip's frames "
    "recorded and played and the playback handed the frames on; FAIL on the red. red: the clip is never played, so the "
    "playback step must FAIL. Verdict: `rig: VERDICT repeater-voice PASS|FAIL|INVALID`.")
