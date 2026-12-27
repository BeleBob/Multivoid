// coop/config/config_registry_rows_dev_salt.inc -- the [dev] rows of the salt event's pile lane (coop/world/saltpile_sync):
// its drill and red arm. Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every
// expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(salt_sync_off, "salt_sync_off", "dev", false, "VOTVCOOP_SALT_SYNC_OFF",
    "Developer red arm of the salt drill: never set (both peers). The lane sends no pile cue, hides no heart and refuses no "
    "dropHeart, as before the lane existed: the drill must FAIL at its first read.")
CFG_ENUM(salt_drill, "salt_drill", "dev", "off", "off|run|join", "VOTVCOOP_SALT_DRILL",
    "Drill (host and slot 1 for run; host and slot 2 for join): the salt event's saltpile_C and its dropHeart on every peer. "
    "run: the host spawns a pile at a chosen place and rotation; slot 1 must have the mirror within 50 cm at the same "
    "rotation, its own dropHeart must be refused (its heart stays visible), and the host's dropHeart must hide its heart. "
    "join: the host spawns the pile and drops its heart before slot 2 joins; slot 2 must get the pile with its heart hidden. "
    "The host says `rig: VERDICT salt_drill PASS|FAIL|INVALID`; a bound says INVALID. Red salt_sync_off. Lines tagged [SALT-DRILL].")
