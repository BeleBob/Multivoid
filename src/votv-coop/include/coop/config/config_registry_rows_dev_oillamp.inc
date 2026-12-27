// coop/config/config_registry_rows_dev_oillamp.inc -- the [dev] red arms of the switch drill's oil lamp and TV remote
// arms (coop/props/prop_act_switch, coop/props/prop_act_judge). Included by config_registry_rows_dev_siblings.inc after
// the switch rows, so each row keeps its place in every expansion of the list. The entry forms are
// config_registry_rows.inc's.

CFG_FLAG(prop_switch_oil_lamp_off, "prop_switch_oil_lamp_off", "dev", false, "VOTVCOOP_PROP_SWITCH_OIL_LAMP_OFF",
    "Developer red arm of the switch drill (switch_drill=oillamp on both peers); the client. 1 takes the oil lamp out of the "
    "Switch family on this peer, so its press runs on the client's copy unasked and the drill must FAIL there. 0 = the press "
    "is cancelled on the copy and asked, as designed.")
CFG_FLAG(prop_act_remote_reach_off, "prop_act_remote_reach_off", "dev", false, "VOTVCOOP_PROP_ACT_REMOTE_REACH_OFF",
    "Developer red arm of the switch drill (switch_drill=remote on both peers); the host. 1 judges a sender holding a TV remote "
    "with the reach, as any press, so the far ask is refused and the drill must FAIL. 0 = a held remote's press reaches its "
    "prop from anywhere, as designed.")
