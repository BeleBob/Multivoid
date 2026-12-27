// coop/config/config_registry_rows_dev_story_trigger.inc -- the [dev] row of the story triggers' drill
// (coop/world/story_trigger_sync, coop/dev/story_trigger_drill): the blood skeleton, the steppers and the Rozital ship.
// Included by config_registry_rows_dev_siblings.inc at its end, so each row keeps its place in every expansion of the
// list. The entry forms are config_registry_rows.inc's.

CFG_ENUM(story_trigger_drill, "story_trigger_drill", "dev", "off", "off|on|look", "VOTVCOOP_STORY_TRIGGER_DRILL",
    "Drill, the level's story triggers; set `on` on the host and ONE client, and VOTVCOOP_CAN_DIR on both. The host runs the "
    "blood skeleton, a stepper, the Rozital ship and the ship's sphere in turn, and the client's must do the same; the client's "
    "own stepper run between them must be refused. look -- on a later joiner: logs what its world holds, judges nothing. Ends on "
    "'rig: VERDICT story-trigger'. Red arms: event_cue_send_off and event_refusal_off on the client. It MUTATES the world.")
