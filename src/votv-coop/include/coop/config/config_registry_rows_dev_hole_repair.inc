// coop/config/config_registry_rows_dev_hole_repair.inc -- the [dev] rows of the Hole Repair's room, guards and Igetis
// drill (coop/dev/hole_repair_drill, coop/world/hole_sync): the drill and its red arm. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The
// entry forms are config_registry_rows.inc's.

CFG_FLAG(hole_repair_drill, "hole_repair_drill", "dev", false, "VOTVCOOP_HOLE_REPAIR_DRILL",
    "Drill (BOTH peers): the host spawns an event_bottomHoleController_C on its own player, whose box opens the Hole "
    "(the bottom room, the guards and the Igetis). Slot 1 must hold the room at the host's place, the host's guards and "
    "the Igetis. The host says `rig: VERDICT hole_repair PASS|FAIL|INVALID`; a bound says INVALID. Red hole_repair_off "
    "on the host. Lines tagged [HR-DRILL]. It MUTATES the world.")
CFG_FLAG(hole_repair_off, "hole_repair_off", "dev", false, "VOTVCOOP_HOLE_REPAIR_OFF",
    "Developer red arm of the Hole Repair drill (the HOST): never set. The host's hole lane sends no room, shot or "
    "Igetis cue, so slot 1 holds none and the drill must say FAIL.")
