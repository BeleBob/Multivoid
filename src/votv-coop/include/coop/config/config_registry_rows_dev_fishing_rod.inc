// coop/config/config_registry_rows_dev_fishing_rod.inc -- the [dev] rows of the fishing rod drill (coop/props/fishing_sync):
// its drill and red arm. Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in
// every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(fishing_rod_off, "fishing_rod_off", "dev", false, "VOTVCOOP_FISHING_ROD_OFF",
    "Developer red arm of the fishing rod drill (the HOST): never set. The host takes no ask about a client's rod, so its "
    "mirror of that hand carries no line and the drill must say FAIL (coop/props/fishing_sync).")
CFG_ENUM(fishing_rod_drill, "fishing_rod_drill", "dev", "off", "off|run", "VOTVCOOP_FISHING_ROD_DRILL",
    "Drill (BOTH peers; the host says the verdict `rig: VERDICT fishing-rod`): a fishing rod's line is every player's. "
    "slot 1 holds a fishing rod, casts a line and reels it in; the host's mirror of that hand must carry the line while "
    "cast and let it go on the reel-in. The host says `rig: VERDICT fishing-rod PASS|FAIL|INVALID`; a bound passing says "
    "INVALID. Red fishing_rod_off on the host. Lines tagged [FISHROD-DRILL].")
