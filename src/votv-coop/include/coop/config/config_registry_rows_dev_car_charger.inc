// coop/config/config_registry_rows_dev_car_charger.inc -- the [dev] rows of the car battery charger lane
// (coop/interactables/car_charger_sync): its drill and red arms. Included by config_registry_rows_dev_siblings.inc at its
// end, so each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(car_charger_drill, "car_charger_drill", "dev", "off", "off|run", "VOTVCOOP_CAR_CHARGER_DRILL",
    "Drill (the host and slot 1): the host spawns a car battery charger and a loose ATV battery beside slot 1's player, sets "
    "the battery to 20 and slot 1 moves the red clip onto it; every peer must hold the host's charge, clips and pins. The host "
    "says `rig: VERDICT car_charger PASS|FAIL|INVALID`; a bound says INVALID. Reds car_charger_send_off, "
    "car_charger_intent_off. Lines tagged [CARCHG].")
CFG_FLAG(car_charger_send_off, "car_charger_send_off", "dev", false, "VOTVCOOP_CAR_CHARGER_SEND_OFF",
    "Developer red arm of the car charger drill (the HOST): never set. The host sends no CarChargerState row, so slot 1 never "
    "gets the loose battery's charge or clips and the drill must say FAIL.")
CFG_FLAG(car_charger_intent_off, "car_charger_intent_off", "dev", false, "VOTVCOOP_CAR_CHARGER_INTENT_OFF",
    "Developer red arm of the car charger drill (slot 1, the CLIENT): never set. The client sends no CarChargerIntent for its "
    "clip move, so the host's clips and the battery's pins stay empty and the drill must say FAIL.")
