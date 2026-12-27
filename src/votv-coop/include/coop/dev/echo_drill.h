// coop/dev/echo_drill.h -- [dev] DOES THE ECHO CANCELLER TAKE THE SPEAKERS OUT OF THE MICROPHONE?
//
// One process, `echo_drill` on (env VOTVCOOP_ECHO_DRILL), in the menu or a world; no session and no audio device. The drill
// plays three made-up rooms through a capture of its own in tone mode: a clip in place of the microphone and a stereo
// speaker signal (CaptureConfig::echoReference) in place of the loopback. wire: a 2 ms echo, 4 s of learning, 2 s
// measured, then 2 s of a voice with the speakers silent. bluetooth: a 230 ms echo, 4 s of learning, 2 s measured.
// headphones: the speakers play and the microphone hears only a voice, no echo.
// Checks, each at the clip's own frames: e1 the echo of each echo room is 12 dB or more down after the learning (RMS); e2
// the delay reported is the room's (wire 100 ms at most, bluetooth 150 to 350 ms); e3 the voice with the speakers silent
// changes by 2 dB at most; e4 in headphones the voice changes by 2.5 dB at most and no delay is reported. Every number
// is logged. The verdict is `rig: VERDICT echo PASS|FAIL|INVALID`. Red: `echo_drill_red` bypass (the capture's
// voice.echo_cancellation off): the echo stays, so e1 FAILs.

#pragma once

namespace coop::dev::echo_drill {

// Once per game-thread pump tick, at the menu and in a world. A latched read when the row is off, and nothing once done.
void Tick();

}  // namespace coop::dev::echo_drill
