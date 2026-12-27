// coop/config/config_registry_rows_dev_arir_ship_cave.inc -- the [dev] rows of the signal-lab Ariral ship
// (coop/world/arir_ship_sync) and the Antibreather cave's rock (coop/world/cave_rock_sync): the drill and its red arms.
// Included by config_registry_rows_dev_siblings.inc. The entry forms are config_registry_rows.inc's.

CFG_ENUM(arir_ship_cave_drill, "arir_ship_cave_drill", "dev", "off", "off|ship|cave|join", "VOTVCOOP_ARIR_SHIP_CAVE_DRILL",
    "Drill (every peer), the signal-lab Ariral ship and the Antibreather cave's rock are the host's "
    "(coop/dev/arir_ship_cave_drill.h). ship: the host runs arirShipAppear_C's trigger; slot 1's copy must be visible. "
    "cave: the host shuts its cave's rock; slot 1's must read shut too. join: the host sets both before slot 1 joins; "
    "the joiner must get both. The host says 'rig: VERDICT ariral-ship-cave PASS|FAIL|INVALID'. ship, cave and join "
    "MUTATE the world.")
CFG_FLAG(arir_ship_cave_ship_off, "arir_ship_cave_ship_off", "dev", false, "VOTVCOOP_ARIR_SHIP_CAVE_SHIP_OFF",
    "Developer red arm of the ship and join arms (the HOST): never set. The host sends no EventCue for the ship, live or "
    "to a joiner, so the client's ship stays hidden and the drill must say FAIL (coop/world/arir_ship_sync).")
CFG_FLAG(arir_ship_cave_cave_off, "arir_ship_cave_cave_off", "dev", false, "VOTVCOOP_ARIR_SHIP_CAVE_CAVE_OFF",
    "Developer red arm of the cave and join arms (the HOST): never set. The host sends no CaveRockState, live or to a "
    "joiner, so the client's rock keeps its own state and the drill must say FAIL (coop/world/cave_rock_sync).")
