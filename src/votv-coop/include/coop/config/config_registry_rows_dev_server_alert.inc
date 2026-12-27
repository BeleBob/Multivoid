// coop/config/config_registry_rows_dev_server_alert.inc -- the [dev] rows of the server alert drill
// (coop/interactables/serverbox_sync): the drill and its red arms. Included by config_registry_rows_dev_siblings.inc at
// its end, so each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(server_alert_drill, "server_alert_drill", "dev", false, "VOTVCOOP_SERVER_ALERT_DRILL",
    "Drill (the host and BOTH clients, set on each): the desk's Server Alert rings on every console. Once both clients are "
    "world ready the host plugs the Server Alert module into a free desk slot, turns the console on and breaks the first "
    "whole server by the server breaker's own path; its alarm must ring and be told, and each client must have rung its own "
    "console's at the host's word behind the cue. rig: VERDICT server-alert, said by the host. Reds: server_alert_cue_off, "
    "server_alert_ring_off.")
CFG_FLAG(server_alert_cue_off, "server_alert_cue_off", "dev", false, "VOTVCOOP_SERVER_ALERT_CUE_OFF",
    "Developer red arm of the server alert drill (the HOST): never set. The host's console alarm that rang tells no client, "
    "so the drill must say FAIL (the host's alarm rang and no client was told).")
CFG_FLAG(server_alert_ring_off, "server_alert_ring_off", "dev", false, "VOTVCOOP_SERVER_ALERT_RING_OFF",
    "Developer red arm of the server alert drill (the CLIENTS): never set. A client takes the host's cue and rings nothing, so "
    "the drill must say FAIL (a client's console did not ring).")
