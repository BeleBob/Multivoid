// coop/config/config_registry_rows_dev_seventh_week.inc -- the [dev] rows of the seventh week's Grays, Firetank and
// invasion (coop/creatures/gray_sync, coop/creatures/firetank_sync, coop/player/player_damage): the drill and its red arm.
// Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list.
// The entry forms are config_registry_rows.inc's.

CFG_FLAG(seventh_week_off, "seventh_week_off", "dev", false, "VOTVCOOP_SEVENTH_WEEK_OFF",
    "Developer red arm of the seventh week drill, set on EVERY peer: never set. The Grays' ATV zap cues, the Firetank's "
    "flame cues and a flame's ignite delivery stay off: the drill must say FAIL.")
CFG_FLAG(seventh_week_drill, "seventh_week_drill", "dev", false, "VOTVCOOP_SEVENTH_WEEK_DRILL",
    "Drill, the seventh week's Grays, Firetank and invasion; set on the host and ONE client, and VOTVCOOP_CAN_DIR on both. "
    "The host fires graysforest and touches a Gray with the client's puppet (the knock-down must reach that client, the "
    "host must stand, its ATV zap must reach the client), then fires graystank, works its Firetank's flame and ignites the "
    "client. Ends on 'rig: VERDICT seventh_week PASS|FAIL|INVALID'. Red arm: seventh_week_off on every peer. It MUTATES the world.")
