// coop/config/config_registry_rows_dev_hill_roller.inc -- the [dev] row of the hill roller's drill (coop/world/hill_roller_sync):
// the drill. Included by config_registry_rows_dev_siblings.inc at its end, so the row keeps its place in every expansion of the
// list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(hill_roller_drill, "hill_roller_drill", "dev", false, "VOTVCOOP_HILL_ROLLER_DRILL",
    "Drill, the hill roller; set on the host and ONE client, and VOTVCOOP_CAN_DIR on both. The host sets one off near its "
    "player and the client must play its rumble once. Ends on 'rig: VERDICT hill-roller'. Red arm: event_cue_send_off on the "
    "client. It MUTATES the world.")
