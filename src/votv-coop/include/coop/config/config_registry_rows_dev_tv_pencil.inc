// coop/config/config_registry_rows_dev_tv_pencil.inc -- the [dev] rows of the TV spawner and pencil paper drill
// (coop/dev/tv_pencil_drill) and its reds. Included by config_registry_rows_dev_siblings.inc. The entry forms are
// config_registry_rows.inc's.

CFG_ENUM(tv_pencil_drill, "tv_pencil_drill", "dev", "off", "off|tv|paper", "VOTVCOOP_TV_PENCIL_DRILL",
    "Drill (BOTH peers, slot 1 the client under test; coop/dev/tv_pencil_drill.h): two shared-world births are the "
    "host's. tv: slot 1 spawns a prop_tvSpawner_C; its begin play must be refused at the script gate and the spawner must "
    "stand. paper: slot 1 spawns a prop_paper_drawable_C; its birth must reach the host and its copy must stand there. "
    "The host says `rig: VERDICT tvpencil PASS|FAIL|INVALID`; both arms MUTATE the world.")
CFG_FLAG(tv_pencil_tv_row_off, "tv_pencil_tv_row_off", "dev", false, "VOTVCOOP_TV_PENCIL_TV_ROW_OFF",
    "Developer red arm of the tv_pencil drill's tv arm (BOTH peers): never set. spawn_authority leaves the "
    "tvSpawner.ReceiveBeginPlay row out, so a client's spawner mints its own TV and ends itself, and the drill must say FAIL.")
CFG_FLAG(tv_pencil_paper_off, "tv_pencil_paper_off", "dev", false, "VOTVCOOP_TV_PENCIL_PAPER_OFF",
    "Developer red arm of the tv_pencil drill's paper arm (BOTH peers): never set. prop_drop_intent admits no drawable "
    "paper, so a client's paper birth is dropped there and never reaches the host, and the drill must say FAIL.")
