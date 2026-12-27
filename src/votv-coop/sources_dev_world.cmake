# votv-coop/sources_dev_world.cmake -- the world and session drills (src/coop/dev/): alerts, join pose, the horde's saucer,
# the hill roller, the Ariral's float, the story triggers and the fishing rod. One per line; split from sources_dev.cmake at its 800-line cap; it includes this.
# the hill roller, the story triggers and the boar war's rumble. One per line; split from sources_dev.cmake at its 800-line
# cap; it includes this.

list(APPEND VOTVCOOP_DEV_SOURCES
    src/coop/dev/alert_drill.cpp
    src/coop/dev/join_pose_drill.cpp
    src/coop/dev/dropper_drill.cpp
    src/coop/dev/story_trigger_drill.cpp
    src/coop/dev/camera_sync_drill.cpp
    src/coop/dev/hill_roller_drill.cpp
    src/coop/dev/bucket_pour_drill.cpp
    src/coop/dev/dreambase_drill.cpp
    src/coop/dev/halloween_drill.cpp
    src/coop/dev/world_speed_drill.cpp
    src/coop/dev/lake_glow_drill.cpp
    src/coop/dev/tv_pencil_drill.cpp
    src/coop/dev/hole_repair_drill.cpp
    src/coop/dev/seat_sync_drill.cpp
    src/coop/dev/agrav_drill.cpp
    src/coop/dev/fishing_rod_drill.cpp
    src/coop/dev/boar_war_drill.cpp
    src/coop/dev/event_probe.cpp
    src/coop/dev/arir_ship_cave_drill.cpp
    src/coop/dev/arir_ship_drill.cpp
    src/coop/dev/prop_blast_drill.cpp
    src/coop/dev/xmas_gifts_drill.cpp
)
