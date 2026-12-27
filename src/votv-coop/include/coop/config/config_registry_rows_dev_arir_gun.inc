// coop/config/config_registry_rows_dev_arir_gun.inc -- the [dev] rows of an arir gun's beam and opening
// (coop/props/arir_gun_sync): the drill and its red arm. Included by config_registry_rows_dev_siblings.inc at its end, so
// each row keeps its place in every expansion of the list. The entry forms are config_registry_rows.inc's.

CFG_FLAG(arir_gun_off, "arir_gun_off", "dev", false, "VOTVCOOP_ARIR_GUN_OFF",
    "Developer red arm of the arir gun drill, set on EVERY peer: never set. Every ArirGun message is dropped on receipt, "
    "so the holder's gun opens and fires on its own machine alone and the drill must say FAIL.")
CFG_FLAG(arir_gun_drill, "arir_gun_drill", "dev", false, "VOTVCOOP_ARIR_GUN_DRILL",
    "Drill, an arir gun's opening, shot and closing on every player; set on the host and ONE client, and VOTVCOOP_CAN_DIR on "
    "both. Slot 1 takes an arir gun into its hand, opens it, fires three shots and closes it; the host's copy of the gun "
    "must open, fire each shot and close. Ends on 'rig: VERDICT arir-gun PASS|FAIL|INVALID'. Red arm: arir_gun_off on every "
    "peer. It MUTATES the world.")
