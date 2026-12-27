// coop/config/config_registry_rows_dev_xmas_gifts.inc -- the [dev] rows of the Christmas tree gifts drill
// (coop/dev/xmas_gifts_drill) and its red. Included by config_registry_rows_dev_siblings.inc. The entry forms are
// config_registry_rows.inc's.

CFG_ENUM(xmas_gifts_drill, "xmas_gifts_drill", "dev", "off", "off|on", "VOTVCOOP_XMAS_GIFTS_DRILL",
    "Drill (BOTH peers, slot 1 the client under test; coop/dev/xmas_gifts_drill.h): the Christmas tree's gifts are the "
    "host's. The host lays a prop_xmastree_C near its player; slot 1 calls its copy's spawnGifts, which must be refused "
    "and asked of the host, and the host's own spawnGifts must spawn prop_xmasgift_C gifts here while none appears "
    "locally on slot 1. The host says `rig: VERDICT xmas-gifts PASS|FAIL|INVALID`; the run MUTATES the world.")
CFG_FLAG(xmas_gift_ask_off, "xmas_gift_ask_off", "dev", false, "VOTVCOOP_XMAS_GIFT_ASK_OFF",
    "Developer red arm of the xmas_gifts drill (BOTH peers): never set. nisse_sync lets a client's tree spawnGifts run "
    "locally as before and asks the host nothing, so the client's gifts stay its own and the drill must say FAIL.")
