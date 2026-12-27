# votv-coop/sources_dev_props.cmake -- the prop_act ported families' drill (src/coop/dev/): its arms' files. One per line;
# sources_dev.cmake includes this one. Split from sources_dev.cmake when that list stood at the 800-line cap.

list(APPEND VOTVCOOP_DEV_SOURCES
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
)
