// coop/config/config_registry_rows_dev_alien_prank.inc -- the [dev] rows of the hillRoller and alienJump prank spawners
// (coop/world/alien_prank_sync): the drill and its red arm. Included by config_registry_rows_dev_siblings.inc, so each row
// keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(alien_prank_sync_off, "alien_prank_sync_off", "dev", false, "VOTVCOOP_ALIEN_PRANK_SYNC_OFF",
    "Developer red arm of the alien prank drill (EVERY peer): never set. The hillRoller and alienJump spawners are not "
    "mirrored: a client keeps no cutout copy, its own overlaps and spawns are not refused, and the drill must say FAIL "
    "(coop/world/alien_prank_sync).")
CFG_ENUM(alien_prank_drill, "alien_prank_drill", "dev", "off", "off|run|join", "VOTVCOOP_ALIEN_PRANK_DRILL",
    "Drill (EVERY peer). run: the host spawns a hillRollerSpawner_C and an alienJump_C; slot 1 must hold one cutout copy of "
    "each at the host's places and turns, its own overlap call must be refused, and both copies must go when the host fires "
    "their overlaps. join: slot 2, joining after the host's spawners exist, must be sent both. The host says "
    "`rig: VERDICT alien-prank PASS|FAIL|INVALID`; a bound says INVALID. Red alien_prank_sync_off. Lines tagged "
    "[ALIEN-PRANK-DRILL].")
