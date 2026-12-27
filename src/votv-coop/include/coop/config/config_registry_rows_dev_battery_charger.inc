// coop/config/config_registry_rows_dev_battery_charger.inc -- the [dev] rows of the battery charger drill
// (coop/interactables/battery_charger_sync): its drill and red arm. Included by config_registry_rows_dev_siblings.inc.

CFG_FLAG(battery_charger_sync_off, "battery_charger_sync_off", "dev", false, "VOTVCOOP_BATTERY_CHARGER_SYNC_OFF",
    "Developer red arm of the battery charger drill (BOTH peers): never set. The lane is off, so each peer's charger keeps "
    "its own slots and the host never takes the client's put; the drill must say FAIL.")
CFG_ENUM(battery_charger_drill, "battery_charger_drill", "dev", "off", "off|run", "VOTVCOOP_BATTERY_CHARGER_DRILL",
    "Drill (the host and slot 1): a battery charger's four slots are the host's. The host spawns and seeds a charger "
    "(slots 25 and 40, powered), slot 1 sees its copy take the host's row, puts a battery of 10 into empty slot 2 and "
    "takes it out again: the host must take both and every copy must agree. The host says `rig: VERDICT battery_charger "
    "PASS|FAIL|INVALID`; a bound says INVALID. Red battery_charger_sync_off. Lines tagged [BCHG-DRILL].")
