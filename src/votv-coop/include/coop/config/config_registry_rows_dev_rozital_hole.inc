// coop/config/config_registry_rows_dev_rozital_hole.inc -- the [dev] rows of the rozital hole's controller and its
// grate/fence opening (coop/world/rozital_hole_sync): the drill and its red arm. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The
// entry forms are config_registry_rows.inc's.

CFG_FLAG(rozital_hole_off, "rozital_hole_off", "dev", false, "VOTVCOOP_ROZITAL_HOLE_OFF",
    "Developer red arm of the rozital hole drill (BOTH peers): never set. The host mirrors no controller and sends no "
    "overlap, and a client applies none, as before: the client holds no controller, its holeGrate stands and its "
    "holeFence stays Static, and the drill must say FAIL.")
CFG_FLAG(rozital_hole_drill, "rozital_hole_drill", "dev", false, "VOTVCOOP_ROZITAL_HOLE_DRILL",
    "Drill (BOTH peers): the host spawns an event_bottomHoleController_C on its own player, whose box overlaps and opens "
    "the hole; slot 1 must hold the mirrored controller, its holeGrate gone and its holeFence's StaticMesh Movable. The "
    "host says `rig: VERDICT rozital_hole PASS|FAIL|INVALID`; a bound says INVALID. Red rozital_hole_off. Lines tagged "
    "[RH-DRILL]. Mutates the world (a controller is spawned and ended, the host's hole opens).")
