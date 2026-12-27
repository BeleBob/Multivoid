// coop/config/config_registry_rows_dev_echo.inc -- the [dev] rows of the echo drill (coop/dev/echo_drill): the switch and
// the red. Included by config_registry_rows_dev_siblings.inc at its end. The entry forms are config_registry_rows.inc's.

CFG_FLAG(echo_drill, "echo_drill", "dev", false, "VOTVCOOP_ECHO_DRILL",
    "Drill (one peer, in the menu or a world, no session needed; 'rig: VERDICT echo PASS|FAIL|INVALID'): the microphone's echo "
    "canceller and its capture path, played three made-up rooms through the real capture in tone mode (a clip in place of the "
    "microphone, a stereo speaker signal in place of the loopback): a 2 ms wire echo, a 230 ms Bluetooth echo, and headphones "
    "(the speakers play, the microphone hears only a voice). PASS when each echo room's echo is 12 dB or more down after 4 s of "
    "learning, the delay found is the room's (the wire's 100 ms at most, the Bluetooth's 150 to 350 ms), the voice with the "
    "speakers silent changes by 2 dB at most, and in headphones the voice changes by 2.5 dB at most with no delay reported.")
CFG_ENUM(echo_drill_red, "echo_drill_red", "dev", "off", "off|bypass", "VOTVCOOP_ECHO_DRILL_RED",
    "Developer red arm of the echo drill: never set. bypass: the drill's capture has voice.echo_cancellation off, so the "
    "microphone as it came leaves and the echo stays; the drill must say FAIL.")
