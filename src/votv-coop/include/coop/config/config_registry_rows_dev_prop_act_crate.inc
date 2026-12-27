// coop/config/config_registry_rows_dev_prop_act_crate.inc -- the [dev] red arms of the verb drill's arir crate arm
// (coop/props/prop_act_crate, coop/dev/prop_act_verb_drill_crate): their own file, one concept. Included by
// config_registry_rows_dev_siblings.inc, so each row keeps its place in every expansion of the list. The entry forms
// are config_registry_rows.inc's.

CFG_FLAG(prop_act_crate_host_sparks_off, "prop_act_crate_host_sparks_off", "dev", false, "VOTVCOOP_PROP_ACT_CRATE_HOST_SPARKS_OFF",
    "Developer red arm of the verb drill's crate arm (the HOST): never set. The alarm the host runs for a client's press of an arir "
    "crate plays no sparks on the host's crate, so only the presser hears them, and the drill must say FAIL (the host's crate did "
    "not spark).")
CFG_FLAG(prop_act_crate_copy_sparks_off, "prop_act_crate_copy_sparks_off", "dev", false, "VOTVCOOP_PROP_ACT_CRATE_COPY_SPARKS_OFF",
    "Developer red arm of the verb drill's crate arm (the CLIENTS): never set. A crate's copy that takes the host's alarm live plays "
    "no sparks, so a bystander never hears the press, and the drill must say FAIL (the witness's copy did not spark).")
