// coop/config/config_registry_rows_dev_sound_tools.inc -- the [dev] rows of the held tools' sounds: the sound drill's
// tool arm's red arm. Included by config_registry_rows_dev_siblings.inc, so each row keeps its place in every expansion
// of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(sound_tools_off, "sound_tools_off", "dev", false, "VOTVCOOP_SOUND_TOOLS_OFF",
    "Developer red arm of the sound drill, set on every peer: never set. The sounds of the held tools are left out of the "
    "sound table, so a tool's use is heard by the player holding it alone.")
