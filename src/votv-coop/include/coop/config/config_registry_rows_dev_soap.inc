// coop/config/config_registry_rows_dev_soap.inc -- the [dev] rows of the soap bar drill (coop/dev/soap_drill) and its
// red. Included by config_registry_rows_dev_siblings.inc. The entry forms are config_registry_rows.inc's.

CFG_ENUM(soap_drill, "soap_drill", "dev", "off", "off|on", "VOTVCOOP_SOAP_DRILL",
    "Drill (BOTH peers, slot 1 the client under test; coop/dev/soap_drill.h): a soap bar's uses are the host's. The host "
    "lays a bar of 5 uses before slot 1's body; slot 1 holds a dry sponge and uses the bar on it, and the host must take "
    "the use (its bar 5 -> 4); the host then uses its own bar on a sponge and slot 1's copy must read the host's 3. The "
    "host says `rig: VERDICT soap PASS|FAIL|INVALID`; the run MUTATES the world.")
CFG_FLAG(soap_ask_off, "soap_ask_off", "dev", false, "VOTVCOOP_SOAP_ASK_OFF",
    "Developer red arm of the soap drill (BOTH peers): never set. soap_sync sends no SoapUseAsk for a client's use, so "
    "its copy keeps its own count alone and the host's bar stays whole; the drill must say FAIL.")
