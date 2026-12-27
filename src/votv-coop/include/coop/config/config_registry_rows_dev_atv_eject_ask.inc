// coop/config/config_registry_rows_dev_atv_eject_ask.inc -- the [dev] row of the ATV eject ask
// (coop/interactables/atv_part_intent): its red arm. Included by config_registry_rows_dev_siblings.inc at its end, so
// each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(atv_eject_ask_off, "atv_eject_ask_off", "dev", false, "VOTVCOOP_ATV_EJECT_ASK_OFF",
    "Developer red arm of the ATV eject drill (the CLIENT): never set. A wheel knocked off by damage on a client "
    "syncer's copy is not asked of the host and the local wheel prop its eject spawned is kept, so the drill's client "
    "arm must FAIL (the host keeps its wheel and the client keeps a ghost prop).")
