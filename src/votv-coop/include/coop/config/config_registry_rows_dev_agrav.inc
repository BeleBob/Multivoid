// coop/config/config_registry_rows_dev_agrav.inc -- the [dev] rows of the Ariral float's lane
// (coop/world/agrav_sync) and its drill (coop/dev/agrav_drill): the drill and its red arms. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The entry forms
// are config_registry_rows.inc's.

CFG_FLAG(agrav_drill, "agrav_drill", "dev", false, "VOTVCOOP_AGRAV_DRILL",
    "Drill (the host and ONE client, slot 1): the Ariral float's lift, drop and show are the host's. The host stages a cup "
    "before its player, tells the lane a 50 cm/s lift of it, then a drop, then the float's show begin and end. The client's "
    "copy must lose gravity while the lift holds and take it back at the drop, and its own trigger copy must show the float "
    "and end it. Ends on 'rig: VERDICT agrav PASS|FAIL|INVALID'. Reds (the HOST): agrav_sync_off, agrav_show_off. It MUTATES the world.")
CFG_FLAG(agrav_sync_off, "agrav_sync_off", "dev", false, "VOTVCOOP_AGRAV_SYNC_OFF",
    "Developer red arm of the Ariral float's drill (the HOST): never set. The host sends no AgravState rows, so the client's "
    "copy never loses gravity and the drill must say FAIL.")
CFG_FLAG(agrav_show_off, "agrav_show_off", "dev", false, "VOTVCOOP_AGRAV_SHOW_OFF",
    "Developer red arm of the Ariral float's drill (the HOST): never set. The host sends no float show cues, so the client "
    "never shows the float and the drill must say FAIL.")
