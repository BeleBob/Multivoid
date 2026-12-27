// coop/config/config_registry_rows_dev_doll_sync.inc -- the [dev] rows of the bunny doll lane (coop/props/doll_sync):
// the doll sync drill and its red arm. Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps
// its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(doll_sync_drill, "doll_sync_drill", "dev", "off", "off|run", "VOTVCOOP_DOLL_SYNC_DRILL",
    "Drill (the host and ONE client, the same value, VOTVCOOP_CAN_DIR on both): the Store's bunny doll (ragdoll_bunnydoll_C) "
    "is the host's on every peer. The host takes a live doll of its world (or makes one beside its player when none "
    "stands), moves it 3 m, and slot 1's copy of that key must be there; then slot 1 puts its copy near itself and asks "
    "the host to take it there as a drag, and the host's doll must move to that place. The host ends on 'rig: VERDICT "
    "doll-sync'. Red: doll_sync_off on the host (FAIL).")
CFG_FLAG(doll_sync_off, "doll_sync_off", "dev", false, "VOTVCOOP_DOLL_SYNC_OFF",
    "Developer red arm of the doll sync drill (the HOST): never set. The host's doll lane sends no place (its tick and "
    "its join set) and takes no client's drag, so the drill must say FAIL (slot 1's copy never takes the host's place).")
