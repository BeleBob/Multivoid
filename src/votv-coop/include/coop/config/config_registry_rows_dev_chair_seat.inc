// coop/config/config_registry_rows_dev_chair_seat.inc -- the [dev] rows of the chair seat lane: its probe, its two arms
// and its red arm. Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every
// expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(chair_seat_off, "chair_seat_off", "dev", false, "VOTVCOOP_CHAIR_SEAT_OFF",
    "Developer red arm of the chair seat lane (BOTH peers): never set. No sit is sent and no seat is seated, so a "
    "client's sit reaches no other peer and the probe's host sees the body stand.")
CFG_FLAG(sit_probe, "sit_probe", "dev", false, "VOTVCOOP_SIT_PROBE",
    "Probe (BOTH peers, same value): a client sits on its nearest chair through the game's own sit and gets up at 64 s; "
    "the host stands by the chair, lit, and screenshots the body, logging [SIT] lines.")
CFG_FLAG(sit_probe_stay, "sit_probe_stay", "dev", false, "VOTVCOOP_SIT_PROBE_STAY",
    "Probe arm (the CLIENT, with sit_probe): the client stays seated past 64 s instead of getting up.")
CFG_FLAG(sit_probe_grab, "sit_probe_grab", "dev", false, "VOTVCOOP_SIT_PROBE_GRAB",
    "Probe arm (the HOST, with sit_probe): at 52 s the host grabs the chair the client's body sits on, which should "
    "stand the client up.")
