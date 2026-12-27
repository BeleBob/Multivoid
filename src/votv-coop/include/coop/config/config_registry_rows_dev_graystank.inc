// coop/config/config_registry_rows_dev_graystank.inc -- the [dev] rows of the graystank event's tank saucer and firetank
// (coop/world/flyover_sync, coop/world/world_actor_sync): the drill and its red arm. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The entry
// forms are config_registry_rows.inc's.

CFG_FLAG(graystank_off, "graystank_off", "dev", false, "VOTVCOOP_GRAYSTANK_OFF",
    "Developer red arm of the graystank drill, set on EVERY peer: never set. ufoDropper_tank_C and firetank_C stay off the "
    "world-actor allowlist, so the host enrols neither, no copy reaches the client and the saucer's deploy finds nothing: "
    "the drill must say FAIL.")
CFG_FLAG(graystank_drill, "graystank_drill", "dev", false, "VOTVCOOP_GRAYSTANK_DRILL",
    "Drill, the graystank event's tank saucer and firetank; set on the host and ONE client, and VOTVCOOP_CAN_DIR on both. "
    "The host fires the graystank event and force-deploys its tank saucer (ufoDropper_tank_C); the client must have the "
    "saucer's copy shown and the firetank_C its crate mints at the host's place. Ends on 'rig: VERDICT graystank "
    "PASS|FAIL|INVALID'. Red arm: graystank_off on every peer. It MUTATES the world.")
