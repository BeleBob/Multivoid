# votv-coop/sources_dev_props.cmake -- the props and hand-item drills and the prop_act ported families' drill
# (src/coop/dev/): a gun's component probe, the arir gun's beam, the ported families' arms and the soap bar's uses.
# One per line; split from sources_dev.cmake at its 800-line cap; it includes this.

list(APPEND VOTVCOOP_DEV_SOURCES
    src/coop/dev/add_component_probe.cpp
    src/coop/dev/arir_gun_drill.cpp
    src/coop/dev/soap_drill.cpp
    src/coop/dev/prop_act_port_drill.cpp
    src/coop/dev/prop_act_port_drill_host.cpp
    src/coop/dev/prop_act_port_drill_peers.cpp
    src/coop/dev/prop_act_port_drill_consume.cpp
    src/coop/dev/prop_act_port_drill_kitchen.cpp
    src/coop/dev/prop_act_port_drill_stock.cpp
    src/coop/dev/prop_act_port_drill_usedon.cpp
    src/coop/dev/prop_act_port_drill_hostact.cpp
    src/coop/dev/prop_act_port_drill_gadget.cpp
    src/coop/dev/prop_act_port_drill_touch.cpp
    src/coop/dev/prop_act_port_drill_self.cpp
    src/coop/dev/prop_act_port_drill_curio.cpp
    src/coop/dev/prop_act_port_drill_critter.cpp
    src/coop/dev/prop_act_port_drill_goose.cpp
    src/coop/dev/prop_act_fire_drill.cpp
    src/coop/dev/prop_health_drill.cpp
    src/coop/dev/prop_health_drill_kit.cpp
    src/coop/dev/prop_tape_drill.cpp
)
