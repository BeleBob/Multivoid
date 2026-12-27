// coop/config/config_registry_rows_dev_rdrone_sync.inc -- the [dev] rows of the drone sync drill
// (coop/props/rdrone_sync): the drill and its red arms. Included by config_registry_rows_dev_siblings.inc at its end, so
// each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(rdrone_sync_drill, "rdrone_sync_drill", "dev", "off", "off|run", "VOTVCOOP_RDRONE_SYNC_DRILL",
    "Drill (the host and ONE client, the same value, VOTVCOOP_CAN_DIR on both; the world must hold a prop_rdrone_C, else "
    "INVALID): the remote drone is the host's and a physgun's held prop its player's to sync. The host sets the drone's "
    "switch and energy and slot 1's copy must take them, on and off; then slot 1 queues a flight ask and the host must "
    "run it on its drone; then the host spawns a prop beside slot 1, slot 1 holds it through a physgun and the host must "
    "grant the claim. The host ends on 'rig: VERDICT rdrone-sync'. Reds: rdrone_sync_off on the host, "
    "rdrone_sync_tool_off on slot 1.")
CFG_FLAG(rdrone_sync_off, "rdrone_sync_off", "dev", false, "VOTVCOOP_RDRONE_SYNC_OFF",
    "Developer red arm of the drone sync drill (the HOST): never set. The host's drone lane sends no state and runs no "
    "client's flight ask, so the drill must say FAIL (slot 1 never reads the host's state).")
CFG_FLAG(rdrone_sync_tool_off, "rdrone_sync_tool_off", "dev", false, "VOTVCOOP_RDRONE_SYNC_TOOL_OFF",
    "Developer red arm of the drone sync drill (slot 1, the CLIENT): never set. The physgun's held prop is not claimed, "
    "so the host grants no hold and the drill must say FAIL.")
