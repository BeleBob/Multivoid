# votv-coop/sources_dispatch.cmake -- the reliable family dispatchers (src/coop/dispatch/). One per line; split from
# sources.cmake at its 800-line cap.

set(VOTVCOOP_DISPATCH_SOURCES
    src/coop/dispatch/event_feed.cpp
    src/coop/dispatch/event_dispatch_container_act.cpp
    src/coop/dispatch/event_dispatch_cremator.cpp
    src/coop/dispatch/event_dispatch_cargo_lift.cpp
    src/coop/dispatch/event_dispatch_economy.cpp
    src/coop/dispatch/event_dispatch_entity.cpp
    src/coop/dispatch/event_dispatch_intent.cpp
    src/coop/dispatch/event_dispatch_device_intent.cpp
    src/coop/dispatch/event_dispatch_prop_drive.cpp
    src/coop/dispatch/event_dispatch_prop_device.cpp
    src/coop/dispatch/event_dispatch_food.cpp
    src/coop/dispatch/event_dispatch_ambient.cpp
    src/coop/dispatch/event_dispatch_dev.cpp
    src/coop/dispatch/event_dispatch_requester_feedback.cpp
    src/coop/dispatch/event_dispatch_atv_part.cpp
    src/coop/dispatch/event_dispatch_wisp.cpp
    src/coop/dispatch/event_dispatch_kerfur_command.cpp
    src/coop/dispatch/event_dispatch_signal.cpp
    src/coop/dispatch/event_dispatch_state.cpp
    src/coop/dispatch/event_dispatch_world.cpp
    src/coop/dispatch/event_dispatch_prop_drive_extra.cpp
)
