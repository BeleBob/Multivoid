// coop/config/config_registry_rows_dev_kgamer.inc -- the [dev] rows of the gamer/custom-colour kerfur probe
// (coop/dev/kgamer_probe). Included by config_registry_rows_dev_siblings.inc at its end. The entry forms are
// config_registry_rows.inc's.

CFG_FLAG(kgamer_probe, "kgamer_probe", "dev", false, "VOTVCOOP_KGAMER_PROBE",
    "Probe (EVERY peer): the host spawns the gamer Kerfur Omega's prop, turns it on through its own actionOptionIndex, "
    "off and on again, and every peer logs each gamer Omega and prop it holds (element, tick, hsv, material colour; lines "
    "tagged [KGAMER]). VOTVCOOP_KGAMER_PROP and VOTVCOOP_KGAMER_NPC name other classes; kgamer_color has client slot 1 "
    "pick green for the prop 3 s after it holds one; VOTVCOOP_KGAMER_T0 moves the host's steps (seconds, 100).")
CFG_FLAG(kgamer_color, "kgamer_color", "dev", false, "VOTVCOOP_KGAMER_COLOR",
    "Drill arm of the kgamer probe: client slot 1 picks green for the prop through its intComs_applyColor 3 s after it "
    "holds one, and the colour must reach every peer.")
