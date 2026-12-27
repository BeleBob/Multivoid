// coop/config/config_registry_rows_dev_shrimp.inc -- the [dev] rows of the Arirals' shrimp eater
// (coop/props/shrimp_eater_authority): its drill and red arm. Included by config_registry_rows_dev_siblings.inc at its end,
// so each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(shrimp_eater_off, "shrimp_eater_off", "dev", false, "VOTVCOOP_SHRIMP_EATER_OFF",
    "Developer red arm of the shrimp drill: never set (both peers). Neither a client's eat nor the host's is refused, as before "
    "the lane existed: the drill must FAIL at the client's eat.")
CFG_ENUM(shrimp_drill, "shrimp_drill", "dev", "off", "off|run", "VOTVCOOP_SHRIMP_DRILL",
    "Drill (host and slot 1), the Arirals' shrimp eater (coop/props/shrimp_eater_authority): run -- the client's own eat call "
    "must be refused; the host's eat is refused while its last spot is beside slot 1's player, refused again while the "
    "shrimp is in slot 1's view (150 m ahead of its aim) and let through for one 400 m off. The host says `rig: VERDICT "
    "shrimp_drill PASS|FAIL|INVALID`; a bound says INVALID. Red shrimp_eater_off. Lines tagged [SHRIMP-DRILL].")
