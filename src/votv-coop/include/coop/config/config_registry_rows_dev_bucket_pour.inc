// coop/config/config_registry_rows_dev_bucket_pour.inc -- the [dev] rows of the bucket pour and fill lane
// (coop/props/bucket_pour, coop/props/bucket_fill): its drill and its red arms. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The
// entry forms are config_registry_rows.inc's.

CFG_ENUM(bucket_pour_drill, "bucket_pour_drill", "dev", "off", "off|pour|fill", "VOTVCOOP_BUCKET_POUR_DRILL",
    "Drill (BOTH peers, the same value; host with slot 1): a client's tipped bucket pour and a carried bucket's fill are "
    "the host's. The host says rig: VERDICT bucket_pour or bucket_fill PASS, FAIL or INVALID; a FAIL is said where it is "
    "decided, a bound says INVALID. pour: the host stages a full bucket before slot 1's puppet; slot 1 holds it and spawns "
    "one prop_sponge_bucketPour_C beside it, which the lane sends to the host and removes here; the host must spawn the "
    "blob and drain its own bucket by it (red bucket_pour_red=pour). fill: the host spawns a waterVolume_C and an empty "
    "prop_bucket_C beside slot 1's puppet, its own tick cancelled, and sends its row; slot 1's copy takes a rise on its "
    "own and asks the host, which must judge it by its own water and write the level it allows (red bucket_pour_red=fill).")
CFG_ENUM(bucket_pour_red, "bucket_pour_red", "dev", "off", "off|pour|fill", "VOTVCOOP_BUCKET_POUR_RED",
    "Developer red arm of the bucket pour and fill drill (both peers): never set. pour: the host refuses the client's pour "
    "ask without spawning a blob or draining its bucket, so the pour arm must say FAIL. fill: the client's own rise is not "
    "asked of the host, so the pin puts the host's row back and the fill arm must say FAIL.")
