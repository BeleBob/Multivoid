// coop/config/config_registry_rows_dev_quit.inc -- the [dev] rows of the quit drill (coop/dev/quit_drill): its row and its
// red arm. Included by config_registry_rows_dev_siblings.inc at the end, so each row keeps its place in every expansion of
// the list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(quit_drill, "quit_drill", "dev", "off", "off|on", "VOTVCOOP_QUIT_DRILL",
    "Drill, the game closing itself in a session; set `on` on the host and ONE client, and VOTVCOOP_CAN_DIR on both. The "
    "client runs lib_C::End, then QuitGame, as a blueprint ending the run does; then a black wisp catches the host's player. "
    "Each must be refused and its player revived. Then the client presses the pause menu's Exit, which must close its game. "
    "Ends on 'rig: VERDICT quit'. Red arm: quit_refuse_off on the client.")
CFG_FLAG(quit_refuse_off, "quit_refuse_off", "dev", false, "VOTVCOOP_QUIT_REFUSE_OFF",
    "Developer red arm of the quit drill: never set; set on the CLIENT. The game's own End and QuitGame close the game in a "
    "session, so the drill must FAIL at the first. The a1 drill's deep arm needs it on the host: it ends on the game's quit.")
