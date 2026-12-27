// coop/config/config_registry_rows_dev_rpg.inc -- the [dev] rows of the FunGun RPG lane (coop/shots/rpg_sync,
// coop/dev/rpg_guidance_drill, coop/dev/rpg_hardening_drill): the flight and hardening drills, their reds and the
// catalogue and body-push scope reds. Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps
// its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_STRING(rpg_guidance_drill, "rpg_guidance_drill", "dev", "", "VOTVCOOP_RPG_GUIDANCE_DRILL", false,
    "RPG drill: flight compares the real launcher and its displayed copy across join and rejoin. "
    "red leaves a received pose unapplied. manual equips a loaded launcher on each peer.")
CFG_STRING(rpg_hardening_drill, "rpg_hardening_drill", "dev", "", "VOTVCOOP_RPG_HARDENING_DRILL", false,
    "RPG fault drill, a comma list of arms run in order, each on its own peer. Host: registry_capacity, malformed, "
    "envelope, pose_step. Client: copy_capacity, replay_order, recovery, copy_flags, backoff, aim_dirty, aim_flags, "
    "rotation, occupant. Both: laser_reach (the client sends forged laser points, the host judges). Lines are tagged "
    "[RPG-HARDENING]: 'PASS arm=<arm>', 'FAIL arm=<arm>', 'INVALID arm=<arm>', then 'DONE role=<role>'.")
CFG_FLAG(rpg_hardening_red, "rpg_hardening_red", "dev", false, "VOTVCOOP_RPG_HARDENING_RED",
    "Both peers: each listed arm, while it runs, runs with its own guard off (aim_flags: SetAimPoint makes no Activate "
    "call; laser_reach: the host takes every point). The drill must say '[RPG-HARDENING] FAIL arm=<arm>' for each.")
CFG_FLAG(rpg_warn_catalog_off, "rpg_warn_catalog_off", "dev", false, "VOTVCOOP_RPG_WARN_CATALOG_OFF",
    "Omit the RPG mode sound from the catalogue on all peers. The RPG flight drill must find the uncatalogued sound.")
CFG_FLAG(rpg_warn_class_scope_off, "rpg_warn_class_scope_off", "dev", false, "VOTVCOOP_RPG_WARN_CLASS_SCOPE_OFF",
    "Enroll projectile classes in the host's body-push watch. The RPG flight drill must find an unkeyed rocket coast.")
