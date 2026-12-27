// coop/config/config_registry_rows_dev_arir_ship.inc -- the [dev] rows of the Ariral ship story event
// (coop/world/arir_ship_sync): the drill and its red arms. Included by config_registry_rows_dev_siblings.inc at its end,
// so each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(arir_ship_drill, "arir_ship_drill", "dev", "off", "off|run", "VOTVCOOP_ARIR_SHIP_DRILL",
    "Drill (the host and slot 1): the host runs the Ariral ship story event through its own triggers, trigger_eventt_arirShip_C "
    "and arirShipAppear_C. Slot 1 must hold a mirror of the host's arirShip_C at its place and turn and replay "
    "arirShipAppear_C::runTrigger (EventCue 182). The host says `rig: VERDICT arir_ship PASS|FAIL|INVALID`; a bound says INVALID. "
    "Red arir_ship_send_off, arir_ship_birth_off. Lines tagged [ARIRSHIP].")
CFG_FLAG(arir_ship_send_off, "arir_ship_send_off", "dev", false, "VOTVCOOP_ARIR_SHIP_SEND_OFF",
    "Developer red arm of the Ariral ship drill (the HOST): never set. The host's arirShipAppear_C run sends no EventCue, so "
    "the client replays nothing and the drill must say FAIL.")
CFG_FLAG(arir_ship_birth_off, "arir_ship_birth_off", "dev", false, "VOTVCOOP_ARIR_SHIP_BIRTH_OFF",
    "Developer red arm of the Ariral ship drill (the HOST): never set. arirShip_C is off the world-actor allowlist, so the host's "
    "ship is never enrolled and the client holds no mirror; the drill must say FAIL.")
