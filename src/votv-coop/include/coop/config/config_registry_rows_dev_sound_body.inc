// coop/config/config_registry_rows_dev_sound_body.inc -- the [dev] row of the sound relay's body-sound red arm
// (coop/dev/sound_drill), included by config_registry_rows_dev_siblings.inc. The entry forms are
// config_registry_rows.inc's.

CFG_FLAG(sound_body_off, "sound_body_off", "dev", false, "VOTVCOOP_SOUND_BODY_OFF",
    "Developer red arm of the sound drill, set on every peer: never set. The sounds of a player's body are left out of the "
    "sound table, so a hurt or drowning player is heard by nobody else.")
