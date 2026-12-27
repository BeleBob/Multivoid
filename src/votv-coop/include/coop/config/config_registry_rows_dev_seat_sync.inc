// coop/config/config_registry_rows_dev_seat_sync.inc -- the [dev] rows of the seat claim drill (coop/dev/seat_sync_drill,
// coop/props/rdrone_sync): its drill and red arm. Included by config_registry_rows_dev_siblings.inc at its end, so each
// row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(seat_claim_off, "seat_claim_off", "dev", false, "VOTVCOOP_SEAT_CLAIM_OFF",
    "Developer red arm of the seat claim drill (the CLIENT): never set. A seat the client's player sits on is never "
    "claimed through the prop syncer, so the host grants no row and the drill must say FAIL.")
CFG_ENUM(seat_sync_drill, "seat_sync_drill", "dev", "off", "off|run", "VOTVCOOP_SEAT_SYNC_DRILL",
    "Drill (BOTH peers, host and slot 1): a seat its player sits on is that player's to sync. The host spawns a "
    "prop_seat_C beside slot 1's puppet and writes its element id; slot 1 finds its mirror, sits on it with the game's "
    "own sit, and must have the seat's drive granted while it sits (prop syncer reason Ride). The host says `rig: "
    "VERDICT seat_sync PASS|FAIL|INVALID`; a bound passing says INVALID. Red seat_claim_off on the client skips the "
    "claim, so the client reads no entry and the drill must FAIL. It MUTATES the world (stages a seat and seats slot "
    "1). Run it on a fresh host world. Lines tagged [SEAT-SYNC-DRILL].")
