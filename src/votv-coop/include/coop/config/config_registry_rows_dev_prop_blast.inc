// coop/config/config_registry_rows_dev_prop_blast.inc -- the [dev] rows of the shared prop's blast drill and its red,
// included by config_registry_rows_dev_siblings.inc at its end. The entry forms are config_registry_rows.inc's.

CFG_FLAG(prop_blast_off, "prop_blast_off", "dev", false, "VOTVCOOP_PROP_BLAST_OFF",
    "Developer red (the CLIENT): never set. A shared prop's own blast on a client is dissolved with no request to the host, "
    "so the host captures nothing and the drill must FAIL.")
CFG_FLAG(prop_blast_drill, "prop_blast_drill", "dev", false, "VOTVCOOP_PROP_BLAST_DRILL",
    "Drill (BOTH peers; MUTATES the world): the host spawns a bomb barrel before slot 1's puppet, the client breaks its "
    "mirror, and the host must make the blast once and send it to the client. Each peer says "
    "'rig: VERDICT prop_blast PASS|FAIL|INVALID'.")
