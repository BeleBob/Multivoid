// coop/session/subsystems.cpp -- see coop/session/subsystems.h. The sync-module fan-out lists;
// a new sync feature wires in here.

#include "coop/props/trash_mirror.h"
#include "coop/props/velocity_stick.h"
#include "coop/photo/album_sync.h"
#include "coop/photo/photo_delivery_hold.h"
#include "coop/photo/photo_story.h"
#include "coop/photo/photo_trip.h"
#include "coop/photo/photography_plus_sync.h"
#include "coop/props/arir_gun_sync.h"
#include "coop/session/subsystems.h"
#include "coop/session/desk_subsystems.h"
#include "coop/session/devices_subsystems.h"
#include "coop/session/power_subsystems.h"
#include "coop/session/props_subsystems.h"
#include "coop/session/world_event_subsystems.h"

#include "coop/element/object_scan_hub.h"  // the shared pass over the object index
#include "coop/world/balance_sync.h"
#include "coop/interactables/comp_sync.h"
#include "coop/interactables/car_charger_sync.h"
#include "coop/interactables/console_state_sync.h"
#include "coop/interactables/desk_input_sync.h"
#include "coop/interactables/desk_ping_sync.h"
#include "coop/interactables/oven_progress_sync.h"  // the oven's screws and lid
#include "coop/items/order_queue_sync.h"  // the delivery order queue, the host's, mirrored
#include "coop/interactables/drive_payload_sync.h"  // a drive's row, the host's
#include "coop/interactables/meadow_db_sync.h"  // meadow signal-DB mirror (multiset shadow + join seed)
#include "coop/interactables/desk_snd_fx.h"
#include "coop/interactables/dish_calib_sync.h"
#include "coop/interactables/dish_hashcode_sync.h"
#include "coop/interactables/sat_console_sync.h"  // the SAT console's shared commands run on the host
#include "coop/world/daily_task_sync.h"
#include "coop/interactables/battery_charger_sync.h"  // the battery charger's four slots
#include "coop/interactables/device_occupancy.h"
#include "coop/interactables/notebook_sync.h"
#include "coop/world/email_sync.h"
#include "coop/interactables/laptop_power.h"  // the base computer's power: the host's level, followed
#include "coop/interactables/laptop_power_intent.h"  // a client's press of its power button
#include "coop/interactables/laptop_parts_reset.h"   // a client's reset of the computer's loose parts
#include "coop/interactables/laptop_tab.h"  // the tab the PC's user is on
#include "coop/interactables/laptop_buffer_sync.h"  // the PC buffer quad lane
#include "coop/interactables/portable_pc_lid.h"  // the portable PC's lid lane
#include "coop/interactables/sleepingbag_sync.h"  // client fold/unfold verbs run on the host's source prop
#include "coop/interactables/floppy_slot_entry.h"
#include "coop/interactables/mirror_slot_entry.h"
#include "coop/interactables/floppy_slot_sync.h"
#include "coop/interactables/floppybox_sync.h"  // the disc crate LIFO lane
#include "coop/props/container_contents_sync.h"  // the world-container GObjStack slice
#include "coop/props/prop_save_data.h"            // the record lane
#include "coop/props/record_bulk_sink.h"          // the bulk transfer's record type
#include "coop/props/record_feeder.h"            // the per-peer feeder of a key too big for the blob lane
#include "coop/props/prop_food_state.h"  // the food family's live state and who authors it
#include "coop/props/prop_record_refresh.h"  // a drive box or reel case republishes its record in place
#include "coop/interactables/signal_catch_sync.h"
#include "coop/interactables/signal_sync.h"
#include "coop/player/movement_ledger.h"
#include "coop/player/run_end_travel.h"
#include "coop/player/local_body.h"  // skins: local first-person body owner
#include "coop/player/nameplate.h"  // plate-pref session wiring (Install)
#include "coop/player/nick_color.h"  // nick-color session wiring (Install)
#include "coop/creatures/orb_authority.h"    // the black orb's encounter, judged by the host
#include "coop/world/ufo_sync.h"             // the ambient UFOs: the host's paths and the Midas run
#include "coop/props/prop_act_state.h"  // a state family's prop (a chest, a hive) is the host's on every peer
#include "coop/props/prop_act_fire.h"  // fire is the host's on every peer
#include "coop/props/prop_act_fire_ask.h"  // a client's light on a prop is asked of the host
#include "coop/props/prop_act_health.h"  // a prop's health crosses
#include "coop/props/prop_act_switch.h"  // a beacon whose copy did not take the host's state is offered it again
#include "coop/props/prop_act_vending.h"  // a vending class listed after the install is declared the state kind's
#include "coop/props/prop_act_curio.h"  // a woken furfur altar's light goes out after its flash
#include "coop/custom_picture/custom_picture_names.h"  // a custom picture's file name is the host's
#include "coop/props/roomba_sync.h"           // the robot cleaner: the host drives it and owns its switch
#include "coop/props/rdrone_sync.h"           // the remote drone is the host's; a ridden sled, seat or paddle its sitter's to sync
#include "coop/interactables/tv_link_sync.h"  // a web video on a television, for every player
#include "coop/props/fireext_thrust_sync.h"  // an extinguisher in runaway thrust: the host's
#include "coop/props/dingus_sync.h"            // the dingus found once for every player
#include "coop/player/puppet_identity.h"  // a puppet's touch never runs this machine's player's effects
#include "coop/player/sleep_rest.h"
#include "coop/player/hunger_share.h"  // the host's shared-hunger rule on this peer's own player
#include "coop/player/nightmare_roll.h"
#include "coop/player/level_visit.h"
#include "coop/props/super_physgun_guard.h"
#include "coop/player/puppet_hide.h"
#include "coop/player/puppet_passenger.h"
#include "coop/player/puppet_seat.h"
#include "coop/player/sleep_sync.h"
#include "coop/creatures/wisp_attack_sync.h"  // Killer Wisp coop: the host's pick, close and relay
#include "coop/creatures/wisp_grab_hold.h"  // Killer Wisp: grab-window body placement (per-slot/full teardown)
#include "coop/creatures/wisp_tear_mirror.h"  // Killer Wisp coop: victim kill + tear mirror
#include "coop/session/pause_guard.h"  // coop no-pause invariant (ESC pause froze clients)
#include "coop/items/player_inventory_sync.h"  // per-player inventory (host file scaffold)
#include "coop/items/player_profile_stream.h"  // the news of a hand-over, sent again until taken
#include "coop/player/stat_orders.h"  // an admin's orders to a player's stats: the kept session, the tokens answered Left
#include "coop/voice/voice_chat.h"
#include "coop/element/bind_wait.h"  // OnSlotLeft / Clear: the messages held for a deferred bind
#include "coop/element/death_seam.h"  // an element's end of play, handed to the lanes that subscribed
#include "coop/element/registry.h"  // ReportIfDue, ReportBandPeaksAtSessionEnd
#include "coop/net/net_clock.h"  // NowMs: the id bands' pacing
#include "coop/props/host_spawn_watcher.h"  // the host catches its world's births at their spawn's finish
#include "coop/props/prop_drop_intent.h"  // client-place -> host-auth keyed-prop DROP INTENT
#include "coop/props/prop_throw.h"        // the game's own throw, seen at throwShit and numbered
#include "coop/props/remover_request.h"  // the tool gun's remover as a request the host performs
#include "coop/cheats/cheat_request.h"  // the host's cheat tools, and a player's request for one
#include "coop/cheats/cheat_rights.h"   // who may use the Sandbox menu and the cheats
#include "coop/cheats/sandbox_gate.h"   // a client without the right does not use the Sandbox menu
#include "coop/player/hit_intent.h"  // a client's hit on a host entity as an intent the host judges
#include "coop/props/prop_damage_gate.h"  // a client never decides the damage of a prop it does not author
#include "coop/props/container_act_host.h"  // a client's take of a record out of a world container, judged and held on the host
#include "coop/props/container_act_request.h"  // a client's take of a record out of a world container, asked of the host first
#include "coop/props/pack_handover.h"  // a backpack a guest put on, filed from the host's news
#include "coop/props/prop_act_erie.h"  // a client's unanswered feed of the Erie gives its item back
#include "coop/props/prop_act_host.h"  // a client's take or use of a shared prop, judged and committed on the host
#include "coop/props/prop_act_request.h"  // a client's take or use of a shared prop, asked first and replayed on a grant
#include "coop/props/soap_sync.h"  // a soap bar's uses are the host's
#include "coop/props/self_end.h"  // a prop that ends by its own act ends on the host
#include "coop/props/snack_act.h"  // a snack's use: the host's marked snacks published once each, the spill hook
#include "coop/props/prop_spawn_authoring.h"  // a PLAYER's spawn verb vs the world's own spawns
#include "coop/creatures/kerfur_convert.h"  // host-authoritative kerfur on/off conversion (the dupe fix)
#include "coop/creatures/murderfur_hunt.h"  // whom the host's murder kerfur hunts
#include "coop/creatures/kerfur_command.h"  // host-authoritative kerfur menu command relay, serving the requester
#include "coop/creatures/kerfur_command_seat.h"  // the one seat where an Omega's radial command is decided, on every route
#include "coop/creatures/kerfur_command_wire.h"  // a kerfur command's chunks, dropped with the peer that sent them
#include "coop/creatures/kerfur_command_answer.h"  // a consumed-held answer owed to a peer that left
#include "coop/requester_feedback/requester_feedback.h"  // what a verb the host runs for a client shows that client: the desk and the kerfur command both hold on it
#include "coop/creatures/kerfur_convert_host.h"  // the host half of the kerfur conversion: its queue, served each tick
#include "coop/creatures/kerfur_entity.h"  // the stable-KerfurId authority table
#include "coop/creatures/kerfur_form_assembler.h"  // script-body gate consumer (observe-only + containment counter)
#include "coop/world/vent_crawler_sync.h"
#include "coop/props/prop_hold_claim.h"
#include "coop/props/bucket_sync.h"
#include "coop/props/bucket_pour.h"
#include "coop/props/prop_can_state.h"
#include "coop/interactables/desk_short_sync.h"
#include "coop/world/world_sound_sync.h"
#include "coop/interactables/atv_passenger.h"
#include "coop/interactables/atv_passenger_judge.h"
#include "coop/interactables/atv_riders.h"
#include "coop/interactables/garbage_bin_sync.h"
#include "coop/props/container_break.h"
#include "coop/props/saw_cut_host.h"
#include "coop/props/hacksaw_cut.h"
#include "coop/props/prop_food_sync.h"
#include "coop/player/hand_record_sync.h"  // a held item's own record on its hand mirrors
#include "coop/items/item_contents.h"  // the host's count of the items a player owns
#include "coop/world/cover_sync.h"  // the desk's back plates and the stations' doors are the host's
#include "coop/props/fireext_sync.h"  // a fire extinguisher's foam shown on every peer, and a client's damage asked of the host
#include "coop/props/fishing_sync.h"  // a fishing rod's line, bait and catch, every player's
#include "coop/props/miner_sync.h"            // a GPU mining rig: its counts and points are the host's
#include "coop/world/plant_gate.h"  // the plant bodies a client refuses: its counts end with the session
#include "coop/interactables/woodchipper_gate.h"  // the chipper bodies a client refuses: its counts end with the session
#include "coop/world/plant_sync.h"
#include "coop/props/prop_tool_flags.h"
#include "coop/world/media_device_sync.h"
#include "coop/props/prop_stick_sync.h"  // wall-attachable stick mirror (camera-on-wall)
#include "coop/props/child_prop_break.h"  // a level building's own prop breaks on every machine
#include "coop/props/prop_pry_host.h"  // the host's judge of a client's pry
#include "coop/props/prop_pry_sync.h"  // a crowbar's pry of a prop with no wall-attach component
#include "coop/dev/cleanup_trace.h"  // the props clean-up calls, named as each runs when the row is set
#include "coop/dev/dev_lanes.h"  // the developer drills, probes and selftests, wired in one place
#include "coop/dev/perf_probe.h"
#include "coop/save/join_window_baseline.h"  // the connect edge's removes and position corrections
#include "coop/save/save_transfer.h"
#include "coop/object_content/content.h"  // the object-content lane
#include "coop/content_fetch/content_fetch.h"  // a file asked for by its hash
#include "coop/content_policy/host_list.h"  // the end of a host's list, owed to a joiner
#include "coop/content_policy/policy.h"  // what this client takes of a host's custom content
#include "coop/session/join_beacon.h"
#include "coop/interactables/grime_decal_drain.h"
#include "coop/world/bury/bury_host.h"  // the host's mounds: a leaver's rows
#include "coop/world/bury/bury_sync.h"  // the host's mounds
#include "coop/interactables/grime_sync.h"
#include "coop/interactables/interactable_sync.h"
#include "coop/interactables/atv_part_intent.h"  // a client's work on an ATV's wheels and spare
#include "coop/interactables/atv_sync.h"
#include "coop/interactables/drone_sync.h"
#include "coop/items/coingun_sync.h"
#include "coop/items/order_sync.h"
#include "coop/world/spawner_roll_intent.h"
#include "coop/world/explosion_sync.h"
#include "coop/shots/shot_fire_body.h"  // the guns' fire bodies: numbered, and their shot actors held
#include "coop/world/explosion_parking.h"
#include "coop/world/spill_sync.h"
#include "coop/world/firefly_sync.h"
#include "coop/items/inventory_pickup_sync.h"
#include "coop/comms/chat_rich.h"  // RunSelftest
#include "coop/comms/chat_sync.h"
#include "coop/comms/ping.h"
#include "coop/commands/command_sync.h"
#include "coop/moderation/cremate.h"  // the /cremate trips: listeners, the pump, a leaver, the session end
#include "coop/player/puppet_events.h"  // RunSelftest
#include "coop/interactables/upgrade_sync.h"
#include "coop/interactables/turbine_sync.h"
#include "coop/world/flood_sync.h"   // the basement flood, the host's
#include "coop/creatures/firetank_sync.h"   // the Firetank's flame on every machine
#include "coop/creatures/gray_sync.h"   // the Grays' touch and ATV lockout on every machine
#include "coop/props/shrimp_eater_authority.h"   // the Arirals eat a shrimp no player is near or watching
#include "coop/world/agrav_sync.h"   // the Ariral's float, the host's
#include "coop/props/joint_sync.h"
#include "coop/interactables/atv_spawn_ask.h"  // a client's spawn-menu ATV, the host's to make
#include "coop/world/soltomia_sync.h"   // the garage Soltomia on every machine
#include "coop/creatures/kerfur_dress_sync.h"   // an Omega's outfit and its pat
#include "coop/world/sound_relay.h"   // a player's own sounds at a place
#include "coop/props/printer_sync.h"            // a 3D print and its printed object
#include "coop/world/holiday_sync.h"   // the world's holidays are the host's: a client's setJolly and its ATVs
#include "coop/props/glowstick_sync.h"   // a glowstick stuck to a surface, on every peer
#include "coop/interactables/generator_sync.h"   // a portable generator's fuel and on/off, the host's
#include "coop/interactables/woodchipper_sync.h"
#include "coop/player/chair_seat.h"      // a player sitting on a chair
#include "coop/interactables/atv_gate.h"
#include "coop/interactables/atv_host_sync.h"
#include "coop/interactables/keypad_sync.h"
#include "coop/world/sky_sync.h"
#include "coop/world/time_sync.h"
#include "coop/interactables/window_draw_stream.h"
#include "coop/interactables/window_sync.h"
#include "coop/session/world_load_episode.h"
#include "coop/interactables/garbage_sync.h"
#include "coop/props/pile_look.h"
#include "coop/props/trash_channel.h"
#include "coop/player/local_streams.h"  // LastHeldActor
#include "coop/player/puppet_carry_drive.h"
#include "coop/dev/clump_drill.h"  // [dev] CostScope: the clump drill's timing of the trash tick
#include "coop/props/clump_birth.h"  // a garbage clump the game births of no pile: its id and spawn in its birth frame (the watcher family)
#include "coop/props/garbage_gun_sync.h"  // a client's garbage gun clump is made by the host
#include "coop/props/trash_clump_pose_stream.h"
#include "coop/props/trash_roll.h"
#include "coop/props/prop_drive_host.h"    // HOST: the props a hook drags, streamed while they move
#include "coop/props/prop_syncer_host.h"   // HOST: judge a syncing client's rows
#include "coop/props/prop_park.h"  // the parks' held Characters, given back at session end
#include "coop/props/rider_hold.h"  // the holds on welded Characters' movement, released last
#include "coop/props/trash_collect_sync.h"
#include "coop/props/hand_give.h"
#include "coop/props/trash_native_hold.h"  // the load catch on the join's save spawns
#include "coop/items/broom_stroke.h"
#include "coop/props/pack_trash_intent.h"
#include "coop/interactables/verb_lanes.h"  // the interactable lanes on a device's own verbs, at the script gate
#include "coop/creatures/kerfus_lanes.h"  // the plain kerfur: its brain on the host, its state and drive, its verbs
#include "coop/creatures/served_player.h"  // an actor the host runs for a client reads that client as its player
#include "coop/creatures/furfur_haunt.h"  // a Furfur that haunted a leaver chooses again
#include "coop/world/storm_target.h"       // one lightning roll, one player
#include "coop/world/weather_lightning.h"  // one strike for every player, a show only on a client
#include "coop/items/broom_push.h"
#include "coop/save/save_block.h"
#include "coop/save/save_button_disable.h"
#include "coop/save/save_notice.h"
#include "coop/props/grab_observer.h"
#include "coop/player/item_activate.h"
#include "coop/player/cremator_hit.h"
#include "coop/player/player_damage.h"
#include "coop/player/puppet_gravgun.h"  // a puppet's gravity gun component shoots for no one here
#include "coop/player/puppet_cremation.h"
#include "coop/player/player_hit.h"
#include "coop/session/player_handshake.h"  // TickSkinConverge
#include "coop/net/session.h"
#include "coop/building/building_adopt.h"  // a joiner's copies of the host's pieces
#include "coop/building/roll_ask.h"  // a guest's lay and take-up of a rug or poster
#include "coop/building/building_join.h"  // and the pieces the host lost since its save was cut
#include "coop/building/building_lifecycle.h"  // the building lane's session
#include "coop/world/shared_births.h"  // a guest's game bears no shared birth of its own
#include "coop/creatures/creature_show_copy.h"  // what a host creature showed, on its mirror
#include "coop/creatures/creature_show_host.h"  // what a host creature shows, sent
#include "coop/creatures/npc_adoption.h"
#include "coop/creatures/kerfur_prop_adoption.h"
#include "coop/creatures/npc_mirror.h"
#include "coop/creatures/npc_ride.h"  // the ATV rides it holds end with the session
#include "coop/creatures/npc_sync.h"
#include "coop/creatures/creature_class.h"
#include "coop/world/world_actor_sync.h"  // non-Character event-actor transform mirror (sibling of npc_sync)
#include "coop/creatures/piramid_sync.h"  // piramid event choreography lane (mirror brain refused at the gate + PyramidGather)
#include "coop/creatures/geom_octa_sync.h"  // the Geom Octa's lane: its host decisions and each peer's look, observed
#include "coop/creatures/geom_octa_relay.h"  // the Geom Octa's lane, the client's half: the host's decisions replayed
#include "coop/player/players_registry.h"
#include "coop/props/prop_lifecycle.h"
#include "coop/props/pile_spawn_bind.h"       // OnDisconnect: a client's own parked clumps go back to the game
#include "coop/props/prop_element_tracker.h"  // reseed hub consumer install + drain
#include "coop/props/prop_snapshot.h"
#include "coop/props/remote_prop.h"
#include "coop/props/remote_prop_spawn.h"
#include "coop/props/join_membership_sweep.h"  // the join claim and sweep
#include "coop/world/alarm_sync.h"  // base radar alarm shared-world toggle
#include "coop/interactables/serverbox_sync.h"  // host-authoritative signal-server sim state
#include "coop/interactables/server_upgrade_sync.h"  // the servers' physical upgrades
#include "coop/interactables/world_repair.h"  // the whole-world repair buttons are the host's
#include "coop/interactables/door_dent_sync.h"
#include "coop/creatures/roach_sync.h"  // host-authoritative roach-infestation mirror
#include "coop/world/anomaly_ask.h"       // a client asks the host to run an Anomalous act
#include "coop/world/hexpillar_sync.h"    // the basalt pillars are the host's
#include "coop/creatures/nisse_sync.h"    // the Nisse are the host's
#include "coop/creatures/wolfgang_sync.h" // Wolfgang is the host's
#include "coop/creatures/birch_sync.h"    // the Killer Birch is the host's
#include "coop/creatures/erie_carry.h"
#include "coop/creatures/erie_sync.h"  // the Erie family's world actors: the host's standing ones
#include "coop/creatures/owner_entity_sync.h"
#include "coop/creatures/npc_mirror_brain.h"  // a parked family's mirror runs none of its Blueprint graph
#include "coop/creatures/wisp_field.h"  // the blue wisp's field takes a machine's own player alone
#include "coop/creatures/wisp_touch.h"  // a coloured wisp's touch of a guest
#include "coop/creatures/krampus_stab.h"  // the Krampus's stab of a guest
#include "coop/creatures/follower_host.h"  // the following Ariral's robbery and punch of a guest
#include "coop/creatures/creature_carry.h"  // what a host's creature carries moves on the guests
#include "coop/creatures/creature_shove.h"  // and what its shove moved
#include "coop/creatures/let_go_request.h"  // a guest asked to let go of what they hold
#include "coop/creatures/gun_thief_host.h"  // the Ariral that steals the gun
#include "coop/creatures/walker_lanes.h"  // the walking mannequin: its brain refused on a client, its claim, state and gaze
#include "coop/items/hook_anchor.h"
#include "coop/items/hook_sync.h"  // the hook lane: owner-phase stream, mirrors, the tick park
#include "coop/world/ground_hose_sync.h"
#include "coop/world/weather_sync.h"

#include "ue_wrap/core/log.h"
#include "ue_wrap/core/walk_timer.h"  // per-sync [WALK-TIME] attribution (diagnostic)
#include "coop/items/hotbar_icon_edge.h"
#include "coop/props/wire_sync.h"  // a wire, its circuit and its parts, the host's
#include "coop/world/easter_sync.h"  // the Easter event, the host's
#include "coop/creatures/kerfur_camera.h"   // a client's Omega camera on its laptop list
#include "coop/interactables/camera_watch_sync.h"
#include "coop/interactables/camera_aim_sync.h"
#include "coop/interactables/camera_screen_sync.h"
#include "coop/world/fridge_knock_sync.h"  // the basement fridge's knocks are the host's
#include "coop/world/prank_sync.h"         // the eventer's jumping alien, the host's show
#include "coop/world/halloween_sync.h"  // the Halloween mode's pumpkins and their count, the host's
#include "coop/world/church_state_sync.h"  // the angry church's anger and harvests, the host's
#include "coop/world/argy_spawner.h"       // the shrimp ritual's spawner, the host's
#include "coop/world/flesh_rain_sync.h"    // the host's flesh rain on every player
#include "coop/world/screen_visit_sync.h"  // the main desk's TARDIS and toilet Duende
#include "coop/world/alien_dropper_sync.h"  // the horde's saucer, the host's
#include "coop/world/alien_prank_sync.h"  // hillRoller and alienJump cutouts
#include "coop/world/skele_chair_sync.h"   // the skeleton in the centre chair for every player
#include "coop/world/boar_war_sync.h"   // the fossil boar war's rumble for every player
#include "coop/creatures/wisp_zap_sync.h"   // the Thunder Wisp's zap for every player
#include "coop/world/hill_roller_sync.h"   // the hill roller's rumble
#include "coop/world/story_trigger_sync.h"  // the blood skeleton, the steppers and the Rozital ship
#include "coop/world/skullzone_sync.h"     // the skull ritual, the host's for every player
#include "coop/world/saltpile_sync.h"      // the salt event's piles on every peer
#include "coop/world/rozital_hole_sync.h"  // the rozital hole's controller and its grate/fence opening
#include "coop/world/dreambase_sync.h"  // dreamer_dreambase_C presence
#include "coop/interactables/woodchipper_chip_sync.h"
#include "coop/props/photo_flash_sync.h"
#include "coop/props/doll_sync.h"  // a bunny doll: the host's, by its save key, on every peer
#include "coop/props/craft_sync.h"  // a workbench's crafting is the host's
#include "coop/props/detector_sync.h"  // a metal detector's beep and pulse, every player's
#include "coop/interactables/cremator_fuel.h"  // the cremator's fuel, valve and nozzle are the host's
#include "coop/props/flame_sync.h"  // a flamethrower's flame and a crank flashlight's crank, every player's

namespace coop::subsystems {

void ClientConnectEdge(coop::net::Session& session) {
    coop::item_activate::QueueConnectBroadcastForSlot(0);
    coop::save_transfer::ClientNoteConnected();
    coop::content_policy::OnClientConnected();  // this process is a client now: the host's proved key is read, the gates follow its answers
    // The host always has a world: open our send gate toward it immediately (the gate exists for
    // host-to-joiner traffic).
    session.MarkSlotWorldReady(0, true);
}

void DisconnectSlot(coop::net::Session& session, int slot) {
    // The props lanes' part: the snapshot drain to this slot, its half assemblies and seed brackets,
    // and what it had in flight (props_subsystems.h names the calls that stay below).
    coop::subsystems::props::OnPeerLeft(slot);
    // Drop any in-flight save stream and close the world-ready send gate for the departed slot; a
    // rejoin re-opens both fresh.
    coop::save_transfer::CancelForSlot(slot);
    // Nothing to beacon to a peer that left; a recycled slot must start silent rather than
    // inherit the departed joiner's phase.
    coop::join_beacon::CancelForSlot(slot);
    session.MarkSlotWorldReady(slot, false);
    // A slot teardown is a roster row transition: the leaver's half assemblies and seed brackets
    // must not survive into a recycled occupant.
    coop::floppy_slot_sync::OnPeerGone(static_cast<uint8_t>(slot));
    coop::dish_hashcode_sync::OnPeerGone(static_cast<uint8_t>(slot));
    coop::atv_spawn_ask::OnPeerGone(static_cast<uint8_t>(slot));  // its pace and its first-refusal word
    coop::sat_console_sync::OnPeerGone(static_cast<uint8_t>(slot));  // its chunks, owed blobs and pace; the consoles it used run on
    coop::creature_show_host::OnPeerLeft(slot);  // the states marked to go to it alone
    coop::let_go_request::OnPeerLeft(slot);  // the request made of it, and the hold it let pass
    coop::camera_watch_sync::OnPeerLeftSlot(slot);  // the leaver watches nothing
    coop::daily_task_sync::OnPeerGone(static_cast<uint8_t>(slot));  // a departed slot is owed no task
    coop::kerfur_command_wire::OnPeerGone(static_cast<uint8_t>(slot));  // a kerfur command it had half sent
    coop::building_join::ClearJoinPieces(slot);  // the piece keys kept at its save cut
    coop::garbage_bin_sync::OnPeerGone(static_cast<uint8_t>(slot));  // a replay it was still owed
    coop::media_device_sync::OnPeerLeft(slot);  // and a refused edit's answer
    coop::kerfur_command_answer::OnPeerGone(static_cast<uint8_t>(slot));  // a consumed-held answer it was owed
    coop::signal_sync::OnDisconnectSlot(slot);
    coop::email_sync::OnDisconnectSlot(slot);
    coop::album_sync::OnDisconnectSlot(slot);
    coop::photography_plus_sync::OnDisconnectSlot(slot);
    // Shut the chat lane's per-slot seed gate: the next occupant has none of the history, so it
    // must get its seed before it hears a live line.
    coop::chat_sync::OnSlotDisconnected(slot);
    coop::command_sync::OnSlotDisconnected(slot);  // the leaver's command rate bucket and notice clocks
    coop::moderation::cremate::OnDisconnectSlot(slot);  // the leaver's trip to the crematorium ends
    coop::stat_orders::OnSlotDisconnected(static_cast<uint8_t>(slot));  // every order and query still waiting on the leaver is answered Left
    // Per-slot cleanup: only subsystems with per-slot state are called here; the global-state ones
    // are handled by DisconnectAll.
    coop::trash_mirror::OnDisconnectForSlot(slot);  // phase 1: retire the leaver's trash mirrors BEFORE the generic mirror drain (else the rooted actor leaks)
    coop::trash_channel::OnGrabHolderLeft(session, static_cast<uint8_t>(slot));  // the leaver's carried clump is let go: it falls, streams, lands
    coop::erie_carry::OnPeerLeft(static_cast<uint8_t>(slot));  // and its carried Erie
    coop::broom_stroke::OnPeerLeft(static_cast<uint8_t>(slot));  // the leaver's stroke rate goes with it
    coop::ping::OnPeerLeft(slot);                                  // and its mark
    coop::hand_record_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // the leaver's hand record goes
    coop::item_contents::OnPeerLeft(static_cast<uint8_t>(slot));  // its held pour is dropped; its counts stay for a rejoin
    coop::fireext_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // the leaver's spray ends and its intent tallies are printed
    coop::kerfus_lanes::OnPeerLeft(static_cast<uint8_t>(slot));  // and the Kerfuses it turned on follow the host again (its verbs' queue goes with its slot)
    coop::dish_calib_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and its precision-intent budget
    coop::drive_payload_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and its drive rows in assembly, its brought drives
    coop::wisp_grab_hold::OnPeerLeft(static_cast<uint8_t>(slot));  // drop the leaver's grab-window puppet hold
    coop::wisp_attack_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and the wisps' hold and protection of its slot
    coop::remote_prop::OnDisconnectForSlot(slot);
    coop::prop_syncer_host::OnSlotLeft(static_cast<uint8_t>(slot));  // the rows the leaver synced end, with no word to it
    coop::self_end::OnSlotLeft(static_cast<uint8_t>(slot));  // and it sees no impostor it was asked about
    coop::element::bind_wait::OnSlotLeft(slot);  // and the messages it sent that wait for a prop to bind
    coop::item_activate::OnDisconnectForSlot(slot);
    coop::device_occupancy::OnDisconnectForSlot(slot);  // release a leaver's device claims
    coop::object_content::OnPeerLeft(slot);  // its send set and its snapshot
    coop::content_fetch::OnPeerLeft(slot);  // its asks for files
    coop::content_policy::host_list::OnPeerLeft(slot);  // and the word it was owed
    coop::window_draw_stream::OnPeerLeft(slot);  // and its queued window dabs and dab budget
    coop::desk_input_sync::OnPeerLeft(slot);  // clear a leaver's dangling coordIsPing (its ping would swallow every peer's desk keys)
    coop::desk_ping_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and its unrun verdict and the scan it pinged
    coop::signal_catch_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and the catch marked as its
    coop::desk_snd_fx::OnPeerLeft(slot);  // host-owned teardown of the leaver's loop sounds (broadcast OFF)
    coop::comp_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // and the refiner's decode it began is the host's
    coop::flesh_rain_sync::OnPeerLeft(slot);  // the rain begun for the leaver ends, found by its served record: before that goes
    coop::served_player::OnPeerLeft(static_cast<uint8_t>(slot));  // robots serving the leaver read the host
    coop::furfur_haunt::OnPeerLeft(static_cast<uint8_t>(slot));  // a Furfur that haunted the leaver chooses again
    coop::murderfur_hunt::OnPeerLeft(static_cast<uint8_t>(slot));  // a murder kerfur that hunted the leaver chooses again
    coop::walker_lanes::OnPeerLeft(static_cast<uint8_t>(slot));  // a walker that hunted the leaver chooses again, and the level the leaver sent is dropped
    coop::subsystems::power::OnPeerLeft(static_cast<uint8_t>(slot));  // and its panel presses, generator ops and tower ops
    coop::spill_sync::OnPeerLeft(slot);  // and its spill, mark and wipe budgets
    coop::grime_decal_drain::OnPeerLeft(slot);  // and the decal binds it held
    coop::bury_host::OnPeerLeft(slot);  // and the mound rows it was sent
    coop::voice_chat::OnDisconnectSlot(slot);  // drop the leaver's voice channel + icon state
    coop::puppet_hide::Forget(static_cast<uint8_t>(slot));  // the reasons its copy was hidden for end with it
    coop::chair_seat::OnPeerLeft(slot);  // the chair it sat on is free
    coop::puppet_seat::Forget(static_cast<uint8_t>(slot));  // and the seat its body was held on
    coop::level_visit::OnPeerLeft(static_cast<uint8_t>(slot));  // and what its poses said of a visited map
    coop::sleep_sync::OnDisconnectForSlot(slot);  // the leaver's rest state back to awake, told to every client
    coop::owner_entity_sync::OnPeerLeftSlot(slot);  // destroy the leaver's owner-entity mirrors (its eyer dies with it)
    coop::ground_hose_sync::OnPeerLeftSlot(slot);  // the leaver's half-sent hoses
    coop::hook_sync::OnPeerLeftSlot(slot);  // the leaver's OWNER-PHASE hook mirrors; anchored ones are the host's and stay
    coop::player_inventory_sync::OnDisconnectForSlot(slot);  // re-arm the on-join push; the leaver's profile stays held
    coop::detector_sync::OnPeerLeft(static_cast<uint8_t>(slot));  // its detector's check budget and what was last heard of it
}

}  // namespace coop::subsystems
