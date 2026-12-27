# votv-coop/sources_dev_world.cmake -- [dev] world drills kept out of the 800-line sources_dev.cmake.
# sources.cmake includes this right after sources_dev.cmake and appends VOTVCOOP_DEV_SOURCES once.

list(APPEND VOTVCOOP_DEV_SOURCES
    src/coop/dev/halloween_drill.cpp
)
