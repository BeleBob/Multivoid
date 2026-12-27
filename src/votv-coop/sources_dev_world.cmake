# votv-coop/sources_dev_world.cmake -- the dev drills not in sources_dev.cmake (that list is at its line cap).
#
# Included by sources.cmake right after sources_dev.cmake and before VOTVCOOP_DEV_SOURCES is
# appended to VOTVCOOP_SOURCES.

list(APPEND VOTVCOOP_DEV_SOURCES
    src/coop/dev/lake_glow_drill.cpp
)
