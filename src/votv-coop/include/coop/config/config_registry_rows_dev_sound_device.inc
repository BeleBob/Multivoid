// coop/config/config_registry_rows_dev_sound_device.inc -- the [dev] row of the sound relay's device-sound red arm
// (coop/dev/sound_drill), included by config_registry_rows_dev_siblings.inc. The entry forms are
// config_registry_rows.inc's.

CFG_FLAG(sound_devices_off, "sound_devices_off", "dev", false, "VOTVCOOP_SOUND_DEVICES_OFF",
    "Developer red arm of the sound drill, set on every peer: never set. The sounds of a mined vein, a mined crystal and a "
    "safe's dial are left out of the sound table, so they are heard by the player at them alone.")
