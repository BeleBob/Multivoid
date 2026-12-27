// coop/config/config_registry_rows_dev_garbage_gun.inc -- the [dev] rows of the garbage gun's clump
// (coop/props/garbage_gun_sync, coop/dev/garbage_gun_drill): the drill and its red arm. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The entry
// forms are config_registry_rows.inc's.

CFG_FLAG(garbage_gun_off, "garbage_gun_off", "dev", false, "VOTVCOOP_GARBAGE_GUN_OFF",
    "Developer red arm of the garbage gun drill (BOTH peers): never set. A client's own garbage clump is left where its "
    "use made it and the host makes no clump of a client's shot, as before the lane existed; the drill must say FAIL.")
CFG_ENUM(garbage_gun_drill, "garbage_gun_drill", "dev", "off", "off|run", "VOTVCOOP_GARBAGE_GUN_DRILL",
    "Drill (host and slot 1), the garbage gun's clump (coop/props/garbage_gun_sync): run -- slot 1 takes the garbage gun "
    "into its hand and presses its left use; its own clump must be gone and the host must make the clump, which must "
    "reach the client. The host says `rig: VERDICT garbage_gun PASS|FAIL|INVALID`; a bound says INVALID. Red "
    "garbage_gun_off. Lines tagged [GARBAGE-GUN].")
