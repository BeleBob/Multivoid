# votv-coop/sources_dev_world.cmake -- the world dev drill of the time clock's world speed (src/coop/dev/).
# One per line. Kept out of sources_dev.cmake, which is at its 800-line cap; sources.cmake includes one
# after the other.

list(APPEND VOTVCOOP_DEV_SOURCES
    src/coop/dev/world_speed_drill.cpp
)
