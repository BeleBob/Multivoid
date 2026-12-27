// coop/config/config_registry_rows_dev_camera_sync.inc -- the [dev] rows of the camera sync drill
// (coop/interactables/camera_watch_sync, camera_aim_sync, camera_screen_sync): the drill and its red arm. Included by
// config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the list. The
// entry forms are config_registry_rows.inc's.

CFG_ENUM(camera_sync_drill, "camera_sync_drill", "dev", "off", "off|run", "VOTVCOOP_CAMERA_SYNC_DRILL",
    "Drill (the host and ONE client, the same value, VOTVCOOP_CAN_DIR on both): a security camera's watched light, aim "
    "and name are the host's on every peer. The host spawns a prop_camera_bad_C and gives slot 1 its key; slot 1 "
    "reports it watched, turns it and renames it, and after each the host's copy and slot 1's must show the change; "
    "then the host turns and renames it and slot 1's copy must take those. The host ends on 'rig: VERDICT camera-sync'. "
    "Red: camera_sync_off on the host.")
CFG_FLAG(camera_sync_off, "camera_sync_off", "dev", false, "VOTVCOOP_CAMERA_SYNC_OFF",
    "Developer red arm of the camera sync drill (the HOST): never set. The host's camera lanes take no client's watched "
    "report, turn or rename, so the drill must say FAIL (slot 1 never reads the host's change).")
