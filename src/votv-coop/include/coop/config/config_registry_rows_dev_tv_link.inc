// coop/config/config_registry_rows_dev_tv_link.inc -- the [dev] rows of the television link lane: its drill, the media
// player probe and the drill's red arm. Included by config_registry_rows_dev_siblings.inc. The entry forms are
// config_registry_rows.inc's.

CFG_STRING(media_url_probe, "media_url_probe", "dev", "", "VOTVCOOP_MEDIA_URL_PROBE", false,
    "Probe (either peer): web addresses, `|` between them. Twenty seconds after the world is up the gamemode's "
    "sixteenth media channel is asked to open each in turn, and the player is read once a second for 25 "
    "seconds. Lines tagged [MEDIA-URL-PROBE]; each address ends PLAYED or NOT-PLAYED.")
CFG_STRING(tv_link_drill, "tv_link_drill", "dev", "", "VOTVCOOP_TV_LINK_DRILL", false,
    "Drill (BOTH peers): a web address. Each peer powers the televisions of its world; the host spawns a set when "
    "the save holds none and asks it for the address through the TV link lane; each peer reads its set's play "
    "time for forty seconds. One `[TV-LINK-DRILL] [H|C] PASS` or `FAIL` line per peer.")
CFG_FLAG(tv_link_off, "tv_link_off", "dev", false, "VOTVCOOP_TV_LINK_OFF",
    "Developer red arm of the television link drill: never set. The lane is off whatever tv_links says: its watches "
    "do nothing, a received link is dropped and PlayLocal refuses, so the drill's set never plays.")
