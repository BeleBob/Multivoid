// coop/config/config_registry_rows_dev_dreambase.inc -- the [dev] rows of dreamer_dreambase_C presence
// (coop/world/dreambase_sync): the drill and its red arm. Included by config_registry_rows_dev_siblings.inc, so each row
// keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(dreambase_off, "dreambase_off", "dev", false, "VOTVCOOP_DREAMBASE_OFF",
    "Developer red arm of the dreambase drill (EVERY peer): never set. The host's dreamer_dreambase_C births are not sent "
    "and a client shows none, as before, so the drill must say FAIL (coop/world/dreambase_sync).")
CFG_ENUM(dreambase_drill, "dreambase_drill", "dev", "off", "off|run|two", "VOTVCOOP_DREAMBASE_DRILL",
    "Drill (EVERY peer): the host fires runEvent(dreambase) and its dreamer_dreambase_C marker is on every player. Slot 1 "
    "and a joiner (run) must each show a marker at the host's place. run: slot 2 joins last. two: host and slot 1 only. "
    "The host says `rig: VERDICT dreambase PASS|FAIL|INVALID`; a bound passing says INVALID. Red dreambase_off. Lines "
    "tagged [DREAMBASE-DRILL].")
