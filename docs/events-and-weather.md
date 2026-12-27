# Events and weather

## Purpose
The shared world's own progression: the clock and the sky, the weather, the ambient spawners and who is allowed to roll them, the story and scheduled events and how a client sees one fire, the actors an event flies in, the walking pyramid, the base alarm, the emails and the daily
task. The rule under all of it: shared-world randomness is rolled once, on the host, and a
client never rolls a shared outcome.

## How it works

### The clock and the sky
The game's clock lives on one actor, the day-night cycle, and the sun is a pure function of it. The host streams its clock -- the within-day time, the absolute time and the day number. On a client, right before each tick of its world's cycle (the menu scene's own cycle is left alone), the lane holds the cycle's rate at zero and writes the host's last sample in, a newly arrived one or else the last one again, so the client's clock advances only with the host's and neither its own advance nor a write on the client (its cheat menu's day buttons, which do nothing there) reaches a midnight: the midnight's shared outputs (the dish hash codes, the daily task, the Bad Sun roll, the results mail) are the host's, and the host's midnight reaches a client as one sample carrying the next day number `[V]` (`coop/world/time_sync`). At that sample a client performs its own share of the rollover, the part each machine keeps for its own player: its profile's days lived, its count of midnights since its world loaded (the insomniac achievement at seven), the day's music flags set again, and game mode 0's day-number achievements `[RD]` (`coop/world/day_edge`). Its hour pulses still run, so the game's automatic 6 am drone order is latched on a client: its slot can load the flag open from the save, and the midnight that re-opens it daily is the host's alone; the weather births and the event walk are held too (below), and the sky eye is the host's (a client's own noon roll is refused) `[V]`, and so are the jellyfish (a client's own 18:00 spawn is refused) `[V]` and the red sky (a client's own toggle is refused, its start and its end alike: `[V]` on a reflected call, the noon's own route `[RD]` by the gate's every-route design), and the flesh rain (`[V]`
`coop/world/flesh_rain_sync`: a client's own is refused, and the host's falls about every player),
the Christmas tree's gifts are the host's too: a client's tree `spawnGifts` is refused there and asked of the host at the tree's place, whose own tree runs its `spawnGifts` once per sender a day (`AnomalyAsk` op 3, `coop/creatures/nisse_sync`), so the `prop_xmasgift_C` gifts cross on the prop lane; drill `xmas_gifts_drill`, red `xmas_gift_ask_off` `[?]`. Game mode 5 resets the time
of day every second on every machine; a client refuses its own copy of that loop at the loop's
once-a-second resume, after the one pass its begin-play runs, which the clock takes back `[V]`, and
the mode's other flows run on: its needs restore `[V]`, its ambience and spawners `[RD]` (measured
on a master spawned in a joined world; one a mode-5 world loads with is `[RD]`). A sample is sent
each time the host's clock has moved half a game minute, and at least twice a second: every 500 ms
at the normal speed, where a game minute holds about six, so a client's own minute and hour pulses,
its sun, sounds, decals and weekday, follow the host's minute for minute `[RD]`; in the shared
sleep (on [players.md](players.md)) one comes about every 80 ms `[RD]`, and a frame longer than
that on either peer can merge two and skip a minute's pulse `[RD]` -- one night gave 44 of 45
`[V]`. The star dome's random orientation, the save-derived moon phase and the sky eye stream from
the host once a second (`coop/world/sky_sync`) `[V]`. So does the earth teleport's black hole: the event's `tp` hides the
day sky and shows the black hole 20 s in and turns them back 86 s later, unless a game rule keeps the black hole. A
client refuses its own `tp`, takes the host's flip through the sky's own `skyVisibility` and the black hole's light,
and reads the emails from the host's feed; its two 2D sounds are carried as EventCue ids 100 and 101 (`coop/world/world_sound_sync`). A joiner gets the flip with the sky
(`harness/autotest/autotest_sky_tp.cpp`, `sky_tp_drill`) `[?]`: the client's sky flips and turns back with the host's, and a
client that joins mid-flip gets the black hole at its join (the drill's first rig run is pending).

### Weather
One actor owns the weather: its scheduler timers for rain, fog, super fog and permanent rain,
a dozen state fields, and the mutator functions everything else calls. On the host, observers on
the four scheduler functions read the state after each fires, dedupe it by hash and broadcast it
on change and at a joiner's connect (`coop/world/weather_sync`). On a client the same four
scheduler bodies are cancelled before they run, so the client never rolls "rain now", and a
received state is applied through the mutator functions rather than field writes, because the
snow function alone has dozens of Blueprint listeners (`coop/world/weather_rain`). The actor's
lightning timer only flashes the sky and nothing in the game starts it `[RD]`, so no lane takes it.

A lightning strike is a transient actor that the world's sources bear from their own Blueprint
graphs, so the script-body gate watches the strike's own begin play on both roles
(`coop/world/weather_lightning`). The host sends where its begin play put it. On a client every
strike, the host's copy or one the client's own game bore, begins with the game's two switches for
a strike's damage and blast written (`ue_wrap/world/lightning_strike`), so it is bolt, light,
sound and flash only; the client takes the blast once, from the host's explosion `[?]`. The outside
church's roll that throws a storm's strikes is the host's too, and it is thrown around one player
picked per roll, so the rate stays one world's (`coop/world/storm_target`); a client's own roll is
refused `[?]`. A player in a visited map (the backrooms) is not picked, and with no player in the
world the roll is refused, as the game's own trip leaves the church behind `[?]`.

Fog is not a flag: the enable flags are config gates, and the active fog is an actor (the rolling
fog controller, the super fog) that ramps the height-fog density over its own duration and
destroys itself; the host mirrors the actor's life (`coop/world/weather_fog`). The red sky is a
story event actor that the clock's hour pulse toggles at noon on every peer -- a living one ends,
else a one-percent roll starts one -- dispatched inside the Blueprint, where the script-body gate still sees the toggle: the host sends
its red sky as each toggle leaves it, and a client refuses its own and runs the host's through
the same toggle (`coop/world/weather_redsky`). The Bad Sun is a story event actor too, but every
peer runs its own copy by the shared clock and the harm is local: its widget traces from the local
camera and hurts the local player. The host owns whether a copy exists -- it sends its state as
`Spawn Bad Sun` returns and as its copy's own `remove()` returns (the midnight roll stays the host's,
and now crosses). A client's own `Spawn Bad Sun` is refused at the script-body gate, and a client keeps exactly one copy: the host's present spawns one if none lives, and the host's absent destroys an inactive copy at once and leaves an active one to fade by its own clock (`coop/world/weather_badsun`). The clock half is `[V]` (a client's own copy activates at 07:00); the wire half is `[V]` (the lane's drill: a spawn, a refused client spawn, the end, a rejoin and a joiner's stale copy, each with its red), the day cycle's midnight route `[V]`, and the cheat menu's `[RD]` (its handler needs a Sandbox or flying world). The black fog and the rolling fog the clock rolls funnel through the engine's finish-spawning call, where a client-side catch destroys any birth the host did not command (`coop/world/weather_event_births`). The black fog's whole show plays round the local camera and runs on its own clock for about three minutes, so the host's weather state carries whether one lives: a client spawns its own copy at the host's start, or at a join while it runs, and runs it out through its own fade at the host's end (a destroy from outside leaves the ambience muted and plays the end's thump, `[RD]` the blackFog blueprint); the eyes its timer spawns are the host's creatures and every player sees them: `coop/creatures/owner_entity_sync` owns an eye where the fog's Blueprint bears it (a script-gate watch at its begin play), each other peer showing a mirror, while a client's own fog bears none (its `spawnGhost` is refused, `coop/world/weather_fog`) `[V]` (the fork's build: a whole fog's four eyes were seen and ended on the guest; `coop/dev/blackfog_probe` counts them). The rolling fog's density follows a noise its controller seeds at random on each peer; the host's state carries its time, pace and duration too, which a client writes on its copy (Ghezra/Multivoid issue 55). The actor rolls that time 0.2 s after it is made, so the host announces its fog only after the script gate has seen the roll, and a client's mirror, which rolls its own at the same delay, gets the host's time written back at once (`coop/world/weather_fog`).

Fireflies are the one peer-symmetric weather: the spawner rolls a ring around the local camera,
so every peer keeps its own and shares each spawn, and the union is fireflies near everyone
(`coop/world/firefly_sync`).

### The Halloween mode's pumpkins

In game mode 5 the gamemode's `halloweenMaster_C` puts a pumpkin at every pumpkin place as the game begins; a take counts it
and the thirteenth starts the zombie horde. The pumpkins and the count are the host's (`coop/world/halloween_sync`): each
pumpkin is a world actor, so a joiner gets those that are left; a client's own are refused at birth or end as they are minted;
a client's take is asked of the host (`PumpkinTakeAsk`), which runs it; and each count goes to every player (`EventCue` 200),
whose own master says it. `[V]` (`halloween_drill`: run, join) on a master made in a story world.

### Holidays
The game decides its four holiday flags (`isHalloween`, `isChristmas`, `isEaster`, `april1st`) once per level load from the
machine's own date, in the gamemode's `setJolly`, and each ATV writes an `april1st` of its own at its begin play. A joiner
whose clock says another day would load the host's save into another holiday: a witch broom that ends itself, a tree that is
not there, a winter that is not. The host's server row `world.holidays` (`auto`, `none`, or a comma-separated set of halloween,
christmas, easter and april1st, in any case; `/set world.holidays <set>`, and no other text is taken) is the choice, and only a
person writes it. What the host's world came to from it is a second row, `world.holidays_today`, which the mod alone writes
and every client takes: on its session's first tick the host resolves `auto` from the four flags its own world loaded with, an
explicit set is written into the host's gamemode, and a `/set world.holidays auto` mid-session runs the game's own date logic
again. A client's `setJolly` is cancelled in a gameplay world and writes the held set instead, before the objects the save
loads, and each of its ATVs takes the set's `april1st` at its begin play (`coop/world/holiday_sync`). What the host's world
decided at its own load keeps the date-based flags, since the game decides holidays once per load and the host's load comes
before its session. A client that holds no `world.holidays_today` when its world loads, or a text that names no holiday, runs
the game's own date logic and says so once. `[?]` the rig's drill (`coop/dev/holiday_drill`: join, broom, atv) has not run on this build.

### The Easter event

Seven carrots in the old well launch the ominous bunny out of it (`easterZone_C`); it lays its eggs, takes them back and goes, and an eaten egg brings the angry bunny. All of it is the host's (`coop/world/easter_sync`): the bunnies are world actors and the eggs and gifts the host's props. A client's talk end and its egg are asked of the host (`EasterAsk`), which runs the bunny's own body for them; each step goes to every player (`EventCue` 180) and a joiner is told where the bunny stands. A reply to an egg is spoken to a player within 15 m, and every player gets the achievement at the goodbye. `[V]` (`easter_drill`: run, join, rocket).

### Who rolls
A connected client ticks no shared-world spawner and rolls no shared-world spawn (`coop/world/spawn_authority`), by one table of the bodies a client must not run, a spawner's tick or its
entry function, each refused at the script gate by a watch on its class and function names while a client session runs. Shared-world content then arrives only from the host through the
character, world-actor and prop mirrors. A spawner anchored to the player's camera (the sus hole, the pinecone drops) is the exception: each peer rolls its own, a guest's game refuses the
birth and sends the product and place, and the host makes the thing, which reaches everyone as any host birth does (`coop/world/spawner_roll_intent`). `[V]` on the rig (the drill
`spawner_roll`). The remaining randomness is closed shape by shape: a mirror where the host owns the roll and the state, an intent where a client's action makes the host roll (a shop
delivery time, a signal catch, a device claim), and a shared seed where the game already uses a seeded stream. Cosmetic-local randomness (view bob, flicker, exhaust) is left alone.

The shrimp ritual's spawner (`NewBlueprint11_C`) is the host's. Its tick checks five shrimp on fixed spots, the hour 0,
that the middle shrimp is not recently rendered and that player 0 is within 10 m of it, then spawns `prop_argy` facing
that player and destroys the shrimp and itself. A client's tick is refused (`spawn_authority`), and at each client's
world-ready the host serves the spawner the nearest player (`coop/world/argy_spawner`, `served_player`'s nearest
record): its read of player 0 answers whichever player, host or client, stands nearest the middle shrimp, so a client
at the ritual sets it off as the host would. The argy and the destroys cross on the prop lanes. Drill:
`coop/dev/argy_drill` (`run`; reds `argy_spawner_off` on the host, `no_row` on both).

The gamemode's night roll is the host's. It is a one-shot timer, re-armed every two to five minutes, that in a
night from the fourth day rolls a three-percent chance of a visitor: a Geom Octa four times in ten, else a night
egg. A client's body of it is refused at the script gate, which also ends its own re-arm, so a client never mints
either; the host's roll is a spawn source of the character lane, and the Octa or the egg reaches every client as
a mirror `[V]` (`octa_drill` births). The Octa's attack on a player is relayed from the host (`docs/npcs-and-kerfur.md`).

The lake glow is the host's roll too. The gamemode's `ticker_lakemonsert` turns it on, on a full-moon night from day 7 at
one chance in four, and off outside those hours; a client's body of it is refused. The host's `SetActive` sends the
glow's `isActive` (`LakeGlowState`, the lake glow channel of `coop/interactables/interactable_sync`), and a client applies
it through the glow's own `SetActive`; a joiner gets it with the other channels at its ready edge. The glow's pull is
each player's own: a puppet's touch of its pull box is refused (`coop/player/puppet_identity`), so a machine's glow drags
only its own player. `[V]` `coop/dev/lake_glow_drill`.

### Story and scheduled events

The scheduler is the save's own time step: it walks the event table and runs each due row
through the eventer, all inside Blueprints. The host sees each fire at the verbs: script-body
watches on the eventer's `runEvent` and `runSpecialEvent` broadcast every call whose body completed --
a scheduled row's, a dev-menu fire's, the game's own menus', and, for the prank roll, the case
`summonArirPrank` actually picked, one broadcast per occurrence (`coop/world/event_fire_sync`).
The client keeps its own copy of the walkable event list empty, a one-integer write held right before each tick of the clock's cycle, which the game rebuilds unconditionally at every world load, so its scheduler fires nothing as the host's clock moves it. What a client does with a received fire is a per-row policy kept in the code: rows whose outputs already ride a lane (props, creatures, the ATV, sleep, the wisps, the cues, the devices) are not replayed, because replaying them would deliver the effect twice; the level flips, story flags and cosmetic sounds no lane carries are replayed through the same native verb. A prank's rolled case arrives as its own `runSpecialEvent` fire and meets the same policy: a graffiti decal, a scare box's arm or the alien sounds' noisers (each player's own, around them) are replayed, the outcome the host rolled; a case whose output rides a lane or stays on the host is not. A client runs no eventer verb of its own: the game's event and cheat menus are refused there, and the one eventer call it runs is the replay's own. A replay is skipped when the client's own passed list already carries the row, unless the host says the event is in flight; one whose world or eventer is not up yet waits and is retried each second. A special fired before a peer joins is not replayed to it: a scare box armed earlier stays unarmed on the joiner, and a decal it spawned reaches the joiner only if a lane carries it. The Tools window's Events tab runs an event through the same host path, so a forced event broadcasts like a scheduled one. It refuses running clients, including a join in progress, and a queued trigger is bound to the submitting session's start serial and world generation, so restarting the same session object cannot carry an old request into the next run.

The game keeps a registry of in-flight events: a reference count and the live event actors,
maintained by the actors themselves. The host sees each event begin and end at `lib_C::setEvent`
(a script-body watch) and, at a joiner's ready edge, reads the game's own registry and sends one
snapshot entry per in-flight event so the joiner replays it from the start with the in-flight
override (`coop/world/event_active_sync`). A creature with no event row is not replayed: the host sends the
creature's count of running events whole, by element id, and a client applies it to its mirror's
registration in the event count (`coop/world/creature_event_relay`) [?]; the creatures whose event
is computed from the local camera, render state or player 0 (the killer wisp, the fossilhound, the antibreather, the egg) keep their own per viewer. Events whose only trace is a one-shot particle emitter
(the meteor shower) are mirrored as cues: the host sees the row's `runEvent` return and broadcasts
the emitter's identity and position, a joiner's snapshot reads the live emitters from the object
index, and a client spawns the same emitter (`coop/world/event_cue_sync`). A cue no row announces is taken
at its emitter's birth: the host sees the particle component born, reads its template at the next tick and
sends the component's own place (the growth area's glow at the plant it fertilizes) `[?]`. A host-only event's save-actor marker is mirrored the same way: `dreamer_dreambase_C`, which `runEvent("dreambase")` spawns on the host alone, is sent at its birth as EventCue 195 and to a joiner at its ready edge (`coop/world/dreambase_sync`; drill `coop/dev/dreambase_drill`, red `dreambase_off`) `[?]`.

An event whose actor stands on the host alone never registers on a client, and the game's `activeEvents` count is what
its threat music, the meta paranoia, plays on: while any event is registered, `mainGamemode.threatMusic` fades the threat
ambience in. The host tells every client when the first of its live registrations of such a class begins and when the
last ends (`EventCue` 104, `x` 1 or 0), and a joiner while one runs; a client registers one stand-in event, its eventer
(which never registers itself), through the game's own `setEvent`, and ends it (`coop/world/host_event_presence`). The
classes are listed there as each is measured: the vent knocker (`kocker_C`, day 12) so far, whose knocks a client's
player in its box (a metre cube in front of the main computer) starts on the host. `[V]` on the fork's build of the same
change: slot 1 counted one event more from the knocker's spawn to the host's end; before, none. The rozital hole's controller (`event_bottomHoleController_C`, save-actor spawned by the `rozitalHole` event) is the host's (`coop/world/rozital_hole_sync`, EventCue 191-192): the host hears its birth and its box overlap; a client mirrors the controller, refuses its own overlap (the beacons and the grate prop ride the prop lane), and on the overlap destroys `holeGrate` and sets `holeFence`'s `StaticMesh` Movable; a joiner is sent the controller and the opened state at its world-ready. `[RD]` the controller's graph; `[?]` `coop/dev/rozital_hole_drill` (red `rozital_hole_off`). The Hole Repair's own lane (`coop/world/hole_sync`, EventCue 204-208) sends the bottom room at its birth and to a joiner, the guards cross on the npc lane and the Igetis on the world-actor lane, each guard shot is sent and one crossing a client's body becomes that client's hit, and the Igetis's montage crosses; a client refuses a Rozital shot's own hit on its player, and a joiner's own save controller ends when the host has none. `[RD]` the controller's graph; `[?]` `coop/dev/hole_repair_drill` (red `hole_repair_off`).

### The sleep events

Three of the eventer's events wait for a sleeper: the bed event (`bedEvent_C`) moves the slept-in bed and its sleeper on the
next wake, the treehouse sleep (`event_arirTreehouseSleep_C`) sends the next waker to the treehouse's pillow, and a dreamer
(`dreamer_C` and its child) waits in the gamemode's `dreamers` until a nightmare dreams it. Each stands on the host alone: a
client's game bears none of them, its save's own included (`coop/world/shared_births`). The first player to take one has it
(`coop/world/sleep_events`): a client that wakes from its rest alive is ordered to the event's place, the bed of its rest's
class within 4 m of it moves there and is streamed until it rests, and the event ends. A death or a leave asleep is no wake,
and a client seated or in a visited map is passed over; the event waits on. The bed the host's own wake moved is streamed too.
Every client is told the host's first dreamer (`DreamerState`) after each one's begin or end. A client's nightmare dreams
it and claims it (`DreamerClaim`); the host judges the sender's life and rest, the dream and its day, and ends its dreamer.

### The actors an event flies in
The saucers, the mothership, the jellyfish and their kin are not characters, so the character lane
cannot drive them. They have their own mirror (`coop/world/world_actor_sync`): a name-matched class
list disjoint from the character one, a full-rotation pose batch, a spawn that carries scale and a
class-interpreted birth blob (a coin is born with the points its material comes from), a destroy
broadcast, and a dead-retire in the host's pose walk for the actors that destroy themselves at an
event's end. Their births follow the creatures' rule (`coop/world/shared_births`): the host's are
enrolled whoever bore them, caught at the native function seam, and a guest's game is refused its
own, but for the few that are one player's (its shot, cigarette, bee box, bottle, nest and toilet)
`[?]`. A mirror stops whatever its class simulates with (the coin's sphere, the jellyfish's
capsule), so the pose drive alone moves it `[V]`. A heading that lives outside the actor's rotation
streams as an auxiliary yaw.

The walking pyramid rides those rails for its spawn, pose and despawn, the creature lane for
its four wisps, and the event lane for its identity; its own lane owns the one axis nothing
generic carries, the brain: its four brain bodies are refused on a client at the script gate, the
gather choreography is relayed, and the wisp it chases is streamed by identity so the mirror
runs the native chase look (`coop/creatures/piramid_sync`).

The vent crawler (day 5) is a character, so the creature lane mirrors it and refuses its BeginPlay and box overlap on a client. The crawl is the host's: the first body in the crawler's box,
the host's player or a client's puppet, starts it, and the crawl's pose, the signal room and balcony doors' moves and the balcony door's keypads reach a client on their own lanes. What the
crawler's graph plays itself does not, and it has no lane of its own: the two vent steps, the steps along the crawl, the metal break and its burst, the hanging vent's swing to where it stays
frozen, and the signal room door's power, written as a field. The host watches the box overlap, whose first call is the one the graph acts on, and sends one EventCue (id 102); the client
plays all of it on the crawl's own schedule, the timeline's events at the times and with the volume and pitch its own tracks give, read from the mirror's timeline, and the swing through the
engine's own transform math, so the vent stops where the host's does (`coop/world/vent_crawler_sync`) `[V]` (`harness/autotest/autotest_vent_crawler.cpp`: a client a minute past its join starts the crawl with its own player; its door closes and loses its power, 23 sounds and the burst play, and the doors, keypads and vent end as the host's).

The Ariral ship that shows outside the signal lab on day 13 (the arirShip event) is not one of them either: `arirShipAppear_C` is placed in the level, 270 m out, and the
arirShip event's box runs its `runTrigger` (or its `appear(true)`), which fades it in, plays its arrival timeline, light and particles, and lights its radar point; its
fade's end mails the sixteen OUTSIDE emails. The event's other trigger, `trigger_eventt_arirShip_C::runTrigger`, spawns `arirShip_C` at a random place and turn (its
begin play is the warp-in show and ends it). Both are the host's: `arirShip_C` is on the world-actor allowlist, so the host's birth catch enrols it, a client's own spawn
is refused and a joiner gets the live mirror; the host's `arirShipAppear_C::runTrigger` (or a direct `appear`) sends `EventCue` 211, and again to a joiner while the
ship is up; a client's own un-replayed `runTrigger` is refused and the cue replays it on that client's own trigger (`coop/world/arir_ship_sync`). Each copy's own tick
then fades its ship out once that copy's player has looked at it, as the game does for whoever sees it. `[V]` (`coop/dev/event_probe`, `VOTVCOOP_EVENT_PROBE=arirShip`:
the host's forced box raised the client's ship in the same second.) A client's copy's fade end is refused, since the host's mails reach every inbox and a client's own
emails are never sent: before, a client's inbox held the sixteen twice (63 rows where the host had 47) `[V]` on the fork's build of the same change (after, every inbox
47). `[?]` the upstream branch's session saw a run of `trigger_eventt_arirShip_C` put the host's ship on a client at its place and turn, and the arrival cue replay there; the fork's rig run is pending. Drills: `coop/dev/arir_ship_cave_drill` (`ship`, `cave`, `join`; reds `arir_ship_cave_ship_off`, `arir_ship_cave_cave_off`) and
`coop/dev/arir_ship_drill` (`run`; reds `arir_ship_send_off`, `arir_ship_birth_off`); the cave drill's `ship` and the story drill's `run` both fire `arirShipAppear_C::runTrigger`, and `run` adds the `arirShip_C` mirror and the replay counters.

The Antibreather's cave is shut by its spawner's rock (`antibreatherSPawner_C`'s `blockRock`, shown with its collision on). The spawner's `block` timer, every 5 s, hides the rock while its Antibreather lives and shows it again once player 0 is past 50 m, and its BeginPlay hides it for a player starting inside; each copy ran that on its
own player and its own spawn rolls, so the cave stood open for a client and shut for the host (Ghezra/Multivoid#39). The rock is the host's: a client's `block` is refused, the host sends the rock's state when it changes and to a joiner (`CaveRockState`, 654), and a client shows or hides its rock, collision with it. A host `block`
that shuts the cave while a client's player is within 50 m of the spawner is undone, so a player near it is not shut out (`coop/world/cave_rock_sync`). `[V]` (`coop/dev/event_probe`: the host's own spawner opened its cave at night, and a client that joined after found its shut cave opened as the host's; the keep-open for a
near client is `[?]`.) Drill: `coop/dev/arir_ship_cave_drill` (`ship`, `cave`, `join`; reds `arir_ship_cave_ship_off`, `arir_ship_cave_cave_off`).

The lantern prank (day 15, `arirBuster`) leaves two crates and a notepad (`prop_notebook_busterSpawner_C`) at the buildings by the Hole; they are props, and cross as any prop. Any use of the
notepad swaps it for a plain notebook and sends an Ariral at the door (`arirSlapper_C`, a follower child). A client's use ran on its own copy: the notepad went for everyone through the destroy
seam, and the Ariral stood on that client alone. A client's use is now asked of the host, which runs it on its own copy as it converts a raw patty (`coop/props/prop_act_host`), and the Ariral the
host's notepad mints is caught at its spawn and mirrored (`coop/creatures/npc_world_enum`). `[V]` on the fork's build of the same change: slot 1's use was granted and converted on the host, and
the Ariral stood on all three peers; before, on slot 1 alone, with the notepad gone everywhere. The eventer's salt pile (`saltpile_C`) and jumping alien (`alienJump_C`) are catch outputs, and the
oil prank's spawners (`oilStainSpawn_C`) a catch source for their stains (`grime_oil_C`), so each crosses on the world-actor lane (`coop/creatures/npc_world_enum`). A client's copy of the alien
runs none of its begin play, box or throw (`coop/world/spawn_authority`), so its hidden flag is the host's: each run of the host's box, begin play or throw sends a change of it
(`coop/world/prank_sync`, EventCue 193 a show, 194 a hide, at its place), and a joiner is sent every shown alien at its world-ready; a client's copy there shows, humming, or hides, and a cue that
comes before its copy is made waits for it. Drill: `coop/dev/prank_drill` (`alien`, `join`, `salt`, `oil`; reds `prank_alien_off`, `prank_alien_row_off`, `prank_join_off`, `prank_catch_off`).
The prank's three moving radar blips (`fakeRadarWalker_C`, minted by `propSpawner_editor_C`) are on the world-actor allowlist: the host's catch enrols all three, a client's own spawn is refused,
and their pose, end and a joiner's place cross on the world-actor lane (`coop/world/world_actor_sync`). `[V]` on the fork's build: the host and a client each held three blips, moving, and a
joiner after the event had them.
The hillRoller and alienJump prank spawners (`hillRollerSpawner_C`, `alienJump_C`) stood on the host alone: the host catches each birth and its Box overlap (`coop/world/alien_prank_sync`), sends the spawner's turn and place and the overlap as EventCue 196-199, and replays the live ones to a joiner. A client refuses its own overlap and `spawn()`, makes the cutout copy at the host's place and turn, and plays the matching `outsideAlien-*` sound and ends it at the host's fire. `[?]` (`alien_prank_drill`: run, join; red `alien_prank_sync_off`).
The picnic's two Ariral warp arrows (day 8, `arirShipVanishing_C`) are not world actors either: the picnic is a
`trigger_spawnProp_C`, which spawns its prop row's class, and an arrow is a saved actor that stands where it is put and
fades for whoever comes near. It ran on the host alone, so a client saw only arrows its save already held, and kept them
after the host's picnic was cleared. An arrow now crosses by its place on the fixture lane, as a dirt hole does, and its
end crosses with it: a client binds a loaded arrow that stands where the host's does, spawns a copy only when none is, and
the joiner's census-end ends the loaded arrows nothing named (`coop/world/ambient_fixture_sync`). Each copy fades for its
own player. `[RD]` on the fork's build of the same change: the host's picnic took every peer from 0 arrows to 2, a joiner
after it had the same 2, and the clearing took all three to 0; before, a client saw none of the picnic's.

The garage Soltomia (day 34, `soltomiaCleaning_C`) is spawned in the garage by its event on the host alone, hidden; its
begin play cleans the ATV. A player in its box shows it, pulls the ATV into the garage, shuts the garage door and unjams
the base's doors; the door opened, it plays its montage, whose throw hides the sponge it holds (`StaticMesh`) and throws a
`prop_sponge_solto_C`, and it ends at the montage's end. The ATV, the doors and the sponge reach a client through their
own lanes; the Soltomia did not, so a client saw its ATV move and a sponge appear from nothing. The host sends its box's
run once per Soltomia (`EventCue` 111 its yaw, then 110 its place; the box's hook runs on every overlap, so the host
holds the Soltomia it sent), each `opened` while it is active (112, the door fires it once per opening), and its end
(131). A client spawns a copy there, its begin play, box and end refused, and shows it as the box's run does (its mesh,
squeak, dust and talk); at 112 the copy plays the montage, and the sponge its throw makes is ended at its birth, since the
host's crosses; at 131 the copy is destroyed if its own montage has not ended it (`coop/world/soltomia_sync`). A second
show for a copy that is live moves nothing, a place or yaw that is not finite spawns nothing, and a copy is destroyed
when its session ends.

A joiner is answered at its ready edge from the host's Soltomia as it stands, read fresh: none, or not yet shown, sends nothing (the box's run will); shown with no montage playing sends 111
and 110; shown and the montage playing with the sponge still held sends 111, 110 and 112, so the copy plays the montage from its start; the sponge thrown sends nothing (the creature's last
seconds are not shown to a joiner, and the host's sponge crosses on the prop lane). The host logs the row it chose: `soltomia: joiner slot <n> -- row <1-4> (<state>), sent <cues>`. Known
limits: the cue carries no id, so one Soltomia is mirrored (the first active one; a second is named once in the log), a joiner whose ready edge falls in the 0.5 s between the door's `opened`
and the montage's creation reads row 2 and its copy stands still until 131, and rows 3 and 4 are proven by the code and that log line alone, since a rejoin outlasts the montage on the rig.
`[V]` on the fork's build of the first change: before, the host's Soltomia showed and threw and slot 1 had none; after, slot 1's copy showed at the host's place and yaw, played the throw,
its own sponge was ended, and it ended with the host's one sponge. The drill is `soltomia_drill=show|join|end` (`coop/dev/soltomia_drill`; reds `soltomia_send_off`, `soltomia_join_off`,
`soltomia_end_off`). The ship beside the radio tower's top from day 20 is an event actor of its own: `arirShip_tower_C` is placed there, and its begin play loops every 5 s. A shown ship
fades out (its fade's end leaves a `ufoDreamer_C` and ends it), and a hidden one fades in on a 10% roll from 21:00 to 03:00 while player 0 stands in its box and has not just seen it; a
radial force then pushes the props near it. Every peer rolled it for its own player, so a client's ship showed on that client alone and pushed its own copies of the props. The ship is the
host's (`coop/world/arir_tower_ship_sync`): the host sends its `appear` as it changes the ship (`EventCue` 106), and to a joiner while it is up, and every 5 s it rolls the game's own odds
for each client's player in the box who is not looking at it; a client's own `appear` is refused, and the host's runs on its copy. `[V]` on the fork's build of the same change: with slot 1's
player in the box, the host's roll showed the ship on all three peers and took it away from all three, and slot 1's own `appear` was refused; before, slot 1's own showed on slot 1 alone.

The warning obelisk (day 25, `obelisk_C`) is spawned by its event on the host alone. Its begin play drops it from high
above; its landing shakes every camera near it, fires its particles, flags its radar point (the base alarm), pushes the
props round it, flings seventy rocks, leaves the standing `prop_obelisk_C`, punches the main player and hides its own
mesh. The rocks and the standing obelisk are host births and crossed as props, so a client saw them appear with no fall,
shake or punch. The host now sends the obelisk's begin play while it has not fallen (`EventCue` 108 its yaw, then 107
its place), and a client spawns its own copy there, turned as the host's, so the fall and landing play for its own
player as the game's do: its own camera, its own punch, its own event count. The copy's push is turned off, as the
host's push moves the props, and the props the copy's landing makes are ended at their birth, as the host's cross
(`coop/world/obelisk_sync`). A joiner loads the obelisk the save holds. `[V]` on the fork's build of the same change:
slot 1's copy fell from 10 km to the ground at the host's yaw, its landing's 71 props were ended, and every peer held
the host's 136 rocks and one standing obelisk; before, slot 1 had no obelisk.

A story event's trigger box (`trigger_box_N_C`) runs its targets when a player of its class list walks in, and the
host's copy sees a client's puppet, a `mainPlayer_C`, as it sees its own player: a client standing in the obelisk's box
ran the host's box and the obelisk fell on every peer (measured on the fork's build). A box whose row is replayed on
clients is armed there too, and the dropped Ariral gun's (day 24, `TB_event_arirToe`) then ran on the client's copy as
well, leaving that client a gun of its own beside the host's. A client's own copy of a box listed in
`coop/world/event_box_authority` is refused, so only the host's runs. `[V]` on the fork's build of the same change:
slot 1's walk-in into its own garage box left it a gun nobody else had; after, its box was refused and it had none.

The teleport chamber's trigger (`trigger_tpChamberSpawn_C`) also runs on every machine that sees the walk-in: 43 s on it
makes the chamber, which makes its gravity gun, shakes and flashes the screen and cuts the power. Each client's run left it
a chamber and a gun of its own beside the host's. A client's run keeps its show and only its chamber's spawn is refused
(`event_box_authority`; drill `chamber_drill`, red `chamber_refuse_off`). `[V]`

The sixth week's flyovers, the peeping UFO (`morningUfo_C`), the Rozital mothership (`rozitBorg_C`) and the drop
saucers (`ufoDropper_body_C`, `ufoDropper_car_C`, `ufoDropper_tank_C`), are spawned by the dispatcher on the host alone, and reached no
client. They are now among its mirrored outputs, and `coop/world/flyover_sync` carries what the actor pose does not.
The mothership's copy runs its own tick, which flies its ships, and takes the host's `alpha` every 2 s (`EventCue` 115).
The UFO's box is refused on a client, and the host sends its show (113); the UFO's look at player 0 is served the
nearest player, so a client's player can scare it off. A saucer copy's begin play, box, deploy, drop and end are refused;
at the host's deploy (114) it shows and plays its timeline, which lowers it and blinks this machine's lights, and the
car or body it drops is the host's: the body saucer's falling body (`fallingBody_C`) is on the world-actor allowlist, a mirror whose park stops its tick and physics on a client (drill `coop/dev/falling_body_drill`, red `falling_body_off`). A client ends a saucer it loaded from its save where the host's copy stands or the
host has none (116: the host's saucers, sent to a joiner at its world-ready, then an end marker). `[V]` on the fork's build of the same change: before, slot 1 had none of the four;
with the lane off, its mothership stood at alpha 0 and its saucers never showed; after, its mothership tracked the host's
alpha, its UFO showed and flew, its saucers showed and blinked its lights, and the host's car reached it. The graystank event's tank saucer (`ufoDropper_tank_C`) deploys the same way, and the crate it drops opens on the host and mints `firetank_C` onto the world-actor lane at the host's place (`coop/dev/graystank_drill`, red `graystank_off`; its rig proof is owed `[?]`). The crate (`firetankDeploy_C`) is a world-actor mirror too and opens on the host; the Firetank's flame shows on every client (`coop/creatures/firetank_sync`, EventCue 201-202), its ignite of a puppet reaches the owner as the player-hit ignite verb, and the Grays' touch knocks the toucher down and its ATV zap crosses (`coop/creatures/gray_sync`, EventCue 203; drill `coop/dev/seventh_week_drill`, red `seventh_week_off`). The boar invasion's Firetanks and Ariral shooters cross as its catch.

The Cookier (`cookier_C`, the eventer's `cookier` row) stands placed in the map and walks a path once, dropping
cookies. The game hides the whole actor and never shows it, so nobody sees it walk, in single player either. The eventer runs
on the host alone, so a client had the cookies without the steps. The host's Cookier is on the world-actor lane while it
walks (`coop/world/cookier_sync`): a client's copy, a joiner's too, goes the host's path with its steps, and ends with the walk. The save keeps a walk in progress and its load runs it on, so a mid-walk joiner's own
Cookier walked too, its cookies its own; a client's own run is refused. `[V]` (`coop/dev/cookier_drill`; red `cookier_red=walk`: no Cookier on a client).

### The basement fridge and the skeleton chair

The basement fridge (`fridgeGlow_C`) rolls its own knocks on each machine: past day 14 its `timer_3knock` may run
`startKnocking` once a session (three knocks with a world camera shake each, then the figure), and its
`timer_removeObscurity` may run `knockObscurity` (a quieter knock). A client refuses both timers; the host's fridge is the
one, and `coop/world/fridge_knock_sync` sends a knock that started (`knocked` set: EventCue 133; `knockamount` spent: 134,
its volume and pitch), which the client plays on its own fridge. A joiner whose world-ready finds the host's fridge
mid-knock (`knocking` set) is sent 133 and runs the knock from its start; the quiet knock is one sound with no state
that stands, so a joiner is sent none `[?]`. The centre chair's skeleton (`triggerBase_skeleChair_C::runTrigger`, a level
box touched once) is the host's too (`coop/world/skele_chair_sync`, EventCue 141): a client's own run is refused, the host's
run is sent at the trigger's place and run once on each client unless a skeleton already sits there, and a joiner is sent
it while the host's skeleton stands. The skeleton is a plain actor the game does not save, so the cue is its only carrier `[?]`. The drill is `coop/dev/event_cue_drill` (arms `fridge`, `fridge_quiet`, `skeleton`, `join_fridge`, `join_skeleton`;
red: the client's `event_cue_send_off`); its rig proof is owed `[?]`. The skull ritual (`skullzone_C`, its zone counting the simulating `prop_sskull` in its sphere) is the host's (`coop/world/skullzone_sync`, EventCue 145 its activation, 146 its portal): a client's zone tick, `Activate` and `bhole` are cancelled, so a client's own parked or simulating copies of the skulls decide nothing; the host's two edges are sent at the zone and run the zone's own `Activate` and `bhole` on each client (the skulls past interaction, the portal, its sound, the void timeline and the achievement, that player's), and a joiner is sent the edges the host's zone has reached, read off the zone. The host's skulls' spiral crosses as their poses. Drill: `coop/dev/skullzone_drill` (`host`, `client`, `join`; reds `skullzone_off`, `skullzone_join_off`).

The fossil boar war (`event_fossilBoarWar_C`) runs on the host; past its one-second delay its graph spawns the hounds
and boars, then plays two 2D sounds and a 100 m world camera shake at the event. The host's resumed graph entry sends
EventCue 183 with the event's place (`coop/world/boar_war_sync`), and each client plays the same two sounds and the
same shake there. A rumble is a moment, so a joiner after it is sent none. Drill `boar_war_drill`, red
`boar_war_rumble_off` `[V]`.

### The blood skeleton, the steppers and the Rozital ship

Three level objects wait for one call each: the desk's save of a certain signal runs `trigger_bloodSkeleton_C`, which leaves a skeleton's blood on the floor; a level box runs a `stepper_C`, footsteps on a path; a refiner's completion runs the Rozital ship (`roz_anim_C`), which winds up and, when a player comes into its sphere, attacks and vanishes. The host runs the desk and the refiner, and its boxes see a client's puppet, so the host's run is the one (`coop/world/story_trigger_sync`): it is sent at the object's place (`EventCue` 170 the blood, 171 a stepper, 172 the ship's trigger, 173 its sphere), a client's own run is refused, and the cue runs the client's own object, unless the blood stands or the ship is gone there. A joiner is sent the blood while it stands (its save brings it, and the level places the trigger again), and the ship wound up or gone; a stepper's walk under way is not sent. When the ship shows itself after its wind-up is still each machine's own reading of the hour and of who stands in its box `[RD]`. The drill is `coop/dev/story_trigger_drill`.

### The hill roller

The `hillRoller` prank's spawner (`hillRollerSpawner_C`) stands on the host alone; a player at its box sets it off. The props it rolls ride the prop lane;
its rumble is sent as `EventCue` 176 and played on each client at the spawner's place, by the class's own sound and falloff (`coop/world/hill_roller_sync`). A joiner is sent none. The drill is `coop/dev/hill_roller_drill` (red: the client's `event_cue_send_off`); its rig proof is owed `[?]`.

### The horde's saucer
The Halloween horde's alien summoner lands and mints a saucer (`ufoAlienDropper_C`): three hints, a blackout, then a power that heals and a cure for bleeding, all of them player 0's. It is a world actor of the host's (`coop/world/alien_dropper_sync`): its graph runs on the host alone, each step goes to every player (`EventCue` 181), and a client's copy shows the step and helps that client's player. A joiner is told whether it is down and whether its power is on. Its alien zombies are the creature lane's. `[V]` (`dropper_drill`: run, join).

### The ambient UFOs

The gamemode arms five timers at begin play, each rolling and re-arming itself: the ball (high over player 0's
camera, every 40 to 75 minutes), the boo (somewhere over the map at night from day 21, as often), the pill (over the
lake glow at night from day 7, every 90 to 112 minutes), Joel (over the radio tower by day from day 14 while a player
stands at its top, checked every 5 to 10 minutes) and Midas (the level's own UFO, at night from day 14, every 100 to
120 minutes); the last three come once a session. They are the host's, and every player sees the same ones. A client refuses all five timers (`coop/world/spawn_authority`). The host's four minted UFOs are
on the world-actor lane, so each client gets a copy, which runs the UFO's own
animation. The ball and the boo roll their path on each machine at birth: the ball the turn and the two ends its
lights fly between, kept from its construction script because the engine refuses to move those parts afterwards,
and the boo the wobble of each point of its flight spline. So the host sends what its copy rolled (`UfoEvent`),
right after the spawn it follows on the same ordered lane (a joiner gets each UFO still flying, enrolled again if the last client's leave drained it, and its path at its ready
edge), and the client writes it over its own before the copy flies; a path the receive boundary refuses is logged with
the UFO's id, and that copy flies its own roll (a boo) or stays parked (a ball). The host relays the Midas take-off, and each client runs
its own. A copy the host ends first gives back the event entry its script would have given back on its own way out
(`coop/world/ufo_sync`) `[?]` (`harness/autotest/autotest_ufo.cpp`, `ufo_drill`: the host's ball path reaches a client's copy, and a
joiner's at its ready edge; the boo's path sync is `[?]`, the gamemode's boo needing day 21 and a night hour, which the drill cannot set; first rig run pending).

### The stolen radio tower

Every hour the gamemode's `ticker_radiotowerPoof` may (chance 0.005) spawn a `radiotowerPoof_C`. After a delay it checks
each second whether its peer's view has rendered the radio tower lately; once it has not, it hides the tower through
the tower's own `setHidden` and takes the collision of the tower, its ladder and its two segments away, and later, again
unseen, gives them back and goes. It ran on the one machine, so one player saw the tower gone with only its repair box
in the air, and the other saw it stand (VOTV-MP/Multivoid issue 63). The stolen tower is the host's: a client refuses its
own ticker at the script-body gate, the host's radio tower row on the fuse tower lane carries the hidden state
(`kFuseTowerStolen`), and a client whose tower differs makes the event's own calls (`coop/world/fuse_tower_stolen`,
`coop/world/fuse_tower_kind`, `ue_wrap/devices/radio_tower`). A joiner gets the host's rows at its ready edge `[?]` (the
tower drill's `radiostolen` arm: the host fires the event through the game's own spawn and says in the lobby chat when
its tower reads hidden, and at that line the client's tower must read hidden from the row's bit; `radiostolenjoin`: the
host fires it before the client joins, and the joiner's first row must carry the bit; the red of both is
`dev.tower_stolen_send_off` on the host; first rig run pending). The change's first measurement, with a probe since
removed, had the host's tower go for 40 s and the client's stand before it, and the client's go and come back in the
same second as the host's after.
### The base alarm

One trigger actor is the base alarm: the siren, every red beacon, the ceiling flicker, the
basement grate and the in-flight registry. It is lit when the radar sweep hits an important
point (that is how an event lights it) or by the joke food, and stopped only from the radar
panel. The verb is idempotent and invisible, so both peers poll the active flag once a second:
the host broadcasts a transition, and a client that transitions first (its own sweep tripped,
its player pressed stop) sends its transition for the host to canonicalise
(`coop/world/alarm_sync`). The radar terminal's own beeps are per-viewer by design and have no
lane.

### The basement flood
A burst pipe (`burstWaterPipe_C`, placed in the basement) keeps one bit, `damaged`: its `State` turns its spray, sound and
tick on, its tick raises the basement's flood volume (`waterVolume_basementFlooder_C`, whose height between its two ends
is the level its `getLevel`/`setLevel` read and write), and a toolbox's `toolboxFix` mends it. Each copy ran it alone, so
a flood never reached a client and a client's repair never reached the host (Ghezra/Multivoid#40). The host owns both: the
host sends a pipe whose bit changed from the pipe's own `State` call and the level from the volume's own `addWater` and
`setLevel` once it has moved a whole unit. A client refuses three calls outside the lane's own apply: a pipe's `addDamage`
(a client's hit on a pipe is dropped, not forwarded: a burst is the host's) and the volume's `addWater` and `setLevel`
(so its level is only the host's). What still runs there is a burst pipe's `State`, spray, sound and tick (the tick's one
act is the refused `addWater`), the drain's tick and the volume's `updateWaterData`. The client applies the host's pipe
through `State` and the host's level through `setLevel` and `updateWaterData`, and refuses a level outside the volume's
range, 0 to its `height` (`coop/world/flood_sync`).

A client's repair runs on its copy and is asked of the host (`FloodIntent`), which trusts nothing in the ask but the
pipe's name: it mends its pipe only for a sender that is alive, within 400 units of the pipe by the host's own copy of
the sender, holds a toolbox by the hand the sender announced, and finds the pipe burst. An ask so judged and refused is
answered with the pipe's state, and a refusal at the target check leaves the pipe burst; an ask from a slot that is not
world-ready, past four a second per sender, or naming no pipe or another op is dropped with no answer.
The flood drill (`coop/dev/flood_drill`: `rig: VERDICT flood-burst`, `-mend`, `-far`, `-join`, `-mendold`) reads each of
these on the peers' own copies, and its red arms withhold the send, the judge and the joiner's replay `[?]`.

### The Arirals' bomb box

The Arirals' bomb box (`prop_bombbox_C`, a `trigger_eventer` gift) spawns an explosion at its `exp` point on action 4 and
destroys itself. A client's blast was its own world's, which the explosion lane removes there, and no request reached the
host, so the box never exploded (Ghezra/Multivoid issue 64). A client's action 4 on the box is now asked of the host as a
conversion is (`coop/props/prop_act_request`, `prop_act_host`): the host runs the box's own `actionOptionIndex`, its
explosion reaches every peer through the explosion lane, and its destroy removes the box everywhere. The act drill's
convert phase covers it (`prop_act_drill=convert`, `prop_act_convert_rows=bomb box`): the host counts one conversion and one
captured explosion, the client sees the explosion applied and the box gone; with `prop_act_convert_off=1` the row FAILs
with "bomb box: the host processed the commit with no conversion: 0 conversions on the host, 1 expected", and
the whole phase with a rejoin leaves the joiner none of the raw props, the box among them `[V]`.

### Sounds played at a place

`PlaySoundAtLocation` is a local one-shot, so a sound a Blueprint plays at a place on one machine is heard there alone:
a player's melee hit (`mainPlayer_C::attack`, the struck material's impact sound) and the vent knocker's knocks (`kocker_C::knock`, an event actor on the host alone) reached no other player (Ghezra/Multivoid#41, #39). A pre hook on that call sends the sound when the calling function is on the lane's list: a player's own, from the machine whose player ran it, or the host's world, from the host (`SoundAt`). A sound crosses as an index into a table every peer builds the same way, never as a path: the distinct impact sounds of the game's `list_physSound` table (34 on this build), the knocker's knock, the church's bell, the analyzer's spark, the cleaning sounds, the effect items' fire sound, the held items' sounds, the body's and the devices', sorted by path (`coop/world/sound_catalog`), read through a verified walk of the table (`ue_wrap/world/physsound_table`). Each entry carries the callers that may play it, its attenuation and the volume and pitch its callers pass, so the wire holds the index, the place, the volume and pitch (clamped to the entry's range) and the sender's table digest; a receiver whose own digest differs drops the sound `[?]`. A table that cannot be read yet is tried again at the next need, and until it builds a peer sends nothing and drops what it receives.

The cleaning sounds are two more callers on that table. A scrubbed grime decal's squelch (`grime_C::clean`'s `poop_Cue`) is sent by the machine whose player cleaned it, since another peer takes the clean's dirt from the grime lane and never runs `clean`. A cleaning item's use sounds are `PlaySound2D`, heard by its own player alone: the mop's and the sponge's dip, the bucket's scoop, its water thrown out and its fuel poured (`wade_Cue`, `water_splash_Cue`, `poop_Cue`, `fuel1`, the last found among the loaded sounds by its name). A second pre hook sends one the item in this player's hand played, placed at the player with the game's `att_default`; the RPG's mode switch (`rpgMode`) is one more `[RD]`. `[V]` on the fork's build of the same change: the host's five strokes of a decal played on slot 1 five times; before, none. The dip is `[?]`: the fork's drill's sponge never dipped.
The player's body plays its falls, its knock-down, its drowning, its burns and its armour's blows in 2D too (`kBodySounds`): that hook sends them the same way. Its steps and its controls stay its own.
A tool's use goes the same way: the welder, the saw, the toolbox and the tape, the toolgun, the soft gravity gun, the comet rifle, the sonic gun, the garbage gun, a drink, a tin and the rest play `PlaySound2D` too, and each sound is one more held item's entry (`kToolSounds`), found without case since an object's name keeps the spelling the engine met first; the coin gun's coin is left out: a client's sale is the host's, and the seller's coin is played by `coop/items/coingun_sync`. A mined coal vein (`prop_coalVein_C`) or crystal (`prop_radCrystal_C`, `prop_radCrystal_quartz_C`) and a safe's dial (`prop_safeDoor_C`) play to the player at them in 2D too (`kDeviceSounds`): that hook sends theirs placed at the thing, or at the player when its last blow destroyed it. A safe door's swing is not sent.

A client's sound is an ask, not a state: the host judges it (`coop/world/sound_judge`) before any peer plays it. The entry must be a player's own sound, its melee hit, its scrub, its held item's use, its body's or its work on a mined vein, a crystal or a safe's dial (a knock, a bell or a spark is refused whatever the client names), the sender needs a body on the host within a melee swing's reach of the place named (500 cm and the authority's allowance for the puppet's lag), and each client holds a budget of eight asks refilled at four a second. Each refusal is counted by reason. The host then plays the sound and sends it to every client but the asker; its own sounds go to every client. A client's own copy of the knocker or the church plays nothing, so the host's sound is the only one it hears, and its relayed play has no Blueprint caller, so nothing echoes `[?]`. The sparks a lightning analyzer throws over its point before it strikes are one more sound of the host's world (`lightningHeightAnalyzer_C`, fifty in seven seconds), and each log line about them is said at most once in ten seconds, the rest counted `[?]`. The wandering church (`church_C`) is on the list as the host's world: its tick moves it, unseen, to a random place on the navigation mesh and rings its bell there. Whether a client's puppet in the vent trips the host's knocker is not measured `[?]`. A sound is a one-shot, so a joining peer has nothing to be given: a sound it missed is gone, as it is for a player who was not near. The drill is `coop/dev/sound_drill` (`sound_drill`: a crowbar hit, the knock, a scrubbed decal's squelch, a drowning breath, a saw's stroke, a struck crystal and a far, a church-bell and a past-the-table sound the host must refuse); the hit, the body and the tool have run on the rig, upstream's rig ran the device arm and its red (device PASS, device red FAIL), and the rest is owed `[?]`.

### The Ariral's float

The Ariral's float (`trigger_agrav_C`, the `agrav` event) runs on the host alone: five seconds in, the trigger gathers
the physics bodies within 100 m of the host's camera into its `comps`, shuffles them, turns each one's gravity off and sets it rising at 10 cm/s (added to its own velocity) with a random spin, and after its time turns each back on, one a
tick. A client ran none of it, so only the host saw the room float. The host now watches each body in a live trigger's
`comps` that simulates (a frozen prop does not move), five times a second while any waits or is lifted and once a second
otherwise: one whose gravity went off and that it then sees rise 3 cm is sent as an `AgravState` lifted row with the
speed it rose at, and one sent whose gravity comes back on as a dropped row, by host element id; a body that never rises
(blocked, or asleep) is not sent. A client switches its own copy's gravity the same way and sets it rising at the host's
speed, and once a second sets a lifted copy rising again when it has stopped and no drive row holds it (a host coast of
a body the float knocked ends with its copy asleep where the host's was); a dropped copy falls by its own physics. The
spin is not sent: each copy turns by its own `[?]` (`coop/world/agrav_sync`; `VOTVCOOP_AGRAV_TRACE=1` for each body's
height at its lift and drop on every peer). Drill: `coop/dev/agrav_drill` (`VOTVCOOP_AGRAV_DRILL=1`, host and slot 1;
reds `VOTVCOOP_AGRAV_SYNC_OFF` and `VOTVCOOP_AGRAV_SHOW_OFF` on the host).

### Emails and the daily task
Every email producer funnels through one gamemode function into the save's list; the host owns
the append, and a receiver reproduces the whole thing in one reflected call, the row, the ding
at the laptop and the tab highlight, re-stamping the date from the synced clock; a deletion is
mirrored from either side (`coop/world/email_sync`). The daily task is host-authored, because
every live writer of it runs only on the host: the task creation is part of the midnight a
client's clock never reaches, and the drone sale is suppressed on clients; the host polls a change hash and sends the
task state, and sends it whole to a joiner at its world-ready, since a change during its load
was hashed but never reached it (`coop/world/daily_task_sync`); a joiner the task cannot be sent to
yet is owed it and the host retries each second. A receiver that cannot apply a task yet keeps the
latest one and retries it each second, and drops it if its world changes first; the writes set the
task's state and pay no reward. The rewards land in the shared balance, on
[base-computer.md](base-computer.md).

The angry church (`outsideChurch_C`) keeps `angry` and `harvests`, its saved state, which its herb roll grows and its
quartz check spends; only the host's church rolls (`spawn_authority` refuses a client's `trySpawnHerb`). Each run of the
host's `updEyes`, the church's own show of both, sends them when they changed (`coop/world/church_state_sync`, EventCue
147: x the anger, y the harvests); a client writes them into its church and runs its own `updEyes`, so its eyes show the
host's. A joiner's world is the host's save, which carries both. Drill: `coop/dev/church_drill` (`host`, red
`church_sync_off`; `join`, the save's).

### Plants

A `growingPlant_C`, a player's planted seed or a winter bush alike, is a saved actor that a tick grows on its water, sun and rain. The
host runs every plant and sends `PlantState` with its row, place and values: at once on an edge a viewer sees, such as ripening or
death, and about every 5 s while it only changes slowly (`coop/world/plant_sync`). A client's copy does not tick: its tick, the herb's
`grown` and a sprinkler's watering are refused at the script gate (`coop/world/plant_gate`), and so are the spawners that plant
(`coop/world/spawn_authority`: the winter bush, the mushroom spore, the church's herb), so any change on it was that client's player, and it goes to the host as `PlantEdit`, naming only the values that changed. The host judges each edit before it applies it (`coop/world/plant_edit_gate`): the key, the row and class, the sender's reach, the pot a planting names and the bounds of the values, at a bounded rate per client; it answers a refused edit of a plant it holds with that plant's state. A plant is found by its save key, so what a join's load brought is already the host's, and a client's edits wait until its join has settled. A client's harvest leaves the host's plant empty and the item with the harvester. A ripe crop's harvest (a plant whose row drops a crop and is no bush or tree) drops its yield into the world and ends the plant, and a prop born that way on a client reaches no other peer: the client's crops gave their yield to that client's screen alone. So a client refuses the game's harvest of a ripe crop (a watch on `actionOptionIndex`, action 4) and sends the harvest as an edit (`plant_edit::kHarvest`); the host judges it as any edit, checks that its plant is a ripe crop, and runs the plant's own harvest, so the yield is the host's births on every peer and the plant's end reaches every client. Every other player hears a harvest: a crop's end or a bush's emptying in `PlantState` plays the plant's own `harvestSound` on each copy, and so does a client's emptied bush on the host. A harvest of a plant the host holds none of (another peer's harvest took it first) is refused, never read as a planting, and answered with that plant's end to the asker alone, so its copy goes; no hint is sent with it. A bush's berries go to the harvester's inventory, and a discard or a tree's no-op changes only the plant: those still run on the client and reach the host as edits. `[V]` on the rig (`harness/autotest/autotest_farm_harvest.cpp`): each list_farmPlants row planted ripe and taken by each peer; a client's press on a crop takes and sends the ask, the host runs it, and the host's yield stands on the client. Tests:
`harness/autotest/autotest_plant_state.cpp`, `harness/autotest/autotest_farm_harvest.cpp`.

### The Arirals' shrimp

From day 11 the Arirals eat a shrimp pack left out: `shrimpEaterMaster_C`'s `eat`, every 15 s, takes the shrimp nearest
the last one it ate and, unless player 0 is within 100 m of that spot or the shrimp was rendered in the last 5 s, plays
the eat sound, leaves an empty pack and destroys the shrimp (a loyal reputation stops it). Every peer ran its own against
its own player: a client's eat destroyed the shrimp for everyone through the prop destroy seam, its empty pack stayed on
that client, and a shrimp beside a client was eaten by the host's. The eater is the host's
(`coop/props/shrimp_eater_authority`): a client's `eat` is refused, and the host's is refused as well for a shrimp a
client's player is within 100 m of the spot, or had in view in the last 5 s (its streamed eye and aim, read twice a
second); the host's own player stays the game's check. Drill `coop/dev/shrimp_drill`, red `shrimp_eater_off`; upstream's
rig run of the same change measured a shrimp beside slot 1 kept where it was eaten within 15 s before, one 150 m from every
player eaten once by the host, and all three peers ending on the same 2 shrimps and 9 empty packs `[?]` until our rig runs it.

## Who owns what

| State | Owner | Shape |
|---|---|---|
| the clock, the sky | the host | streamed; the client's clock held at zero rate |
| rain, snow, fog, wind, lightning | the host | scheduler observed on the host, cancelled on the client; the client's births killed |
| the flesh rain | the host | a client's own refused at its begin play; EventCue 169 plays the intro on each client, and one beyond 150 m of every rain gets a rain begun on the host about its puppet (drill `coop/dev/flesh_rain_drill`) |
| the red sky | the host | its toggle sent from the host as it returns, refused on the client |
| the Bad Sun's existence | the host | its spawn and its copy's `remove()` sent as they return, a client's own spawn refused; each peer's copy runs by the shared clock and its harm is local |
| fireflies | each peer | peer-symmetric union |
| ambient spawners | the host | refused on clients at the script-body gate; the camera-anchored ones per peer |
| the Easter event | the host | its bunnies mirrored, its steps sent; a client's talk and egg asked |
| a scheduled or story event | the host | observed at its verb; replayed on the client per row; the rozital hole's controller is mirrored with its opened state (`coop/world/rozital_hole_sync`) |
| the Hole Repair | the host | its controller box refused on a client; the bottom room, the guards and the Igetis mirrored; each shot sent and a crossing hit delivered (`coop/world/hole_sync`, EventCue 204-208; `coop/dev/hole_repair_drill`) |
| the in-flight registry | the game, on each peer | mirrored to a joiner as a snapshot |
| an event's actors | the host | the world-actor mirror; a salt event's saltpile_C on its own lane (`coop/world/saltpile_sync`, EventCue 188-190): the host's pile birth, rotation and dropHeart relayed, a client's own dropHeart refused, and a live pile replayed to a joiner (drill `coop/dev/salt_drill`); the dreamer's dreambase marker (`dreamer_dreambase_C`) is sent at its birth and to a joiner at its ready edge (`coop/world/dreambase_sync`, EventCue 195; drill `coop/dev/dreambase_drill`, red `dreambase_off`) |
| the horde's saucer | the host | its steps sent; each player's own hints, heal and cure |
| the hillRoller and alienJump prank spawners | the host | each birth and overlap sent as EventCue 196-199; a client's copy at its place and turn, its own overlap and spawn refused, ended on the fire cue; a joiner sent the live ones |
| the picnic's warp arrows | the host | each by its place and its end, on the fixture lane; a loaded one bound by place |
| the garage Soltomia | the host | its show, its opened and its end sent, and a joiner answered at its ready edge; a client's copy shows, throws and ends, its gameplay refused |
| the radio tower's Ariral ship | the host | its `appear` sent and rolled for every player in its box; a client's own refused |
| the Ariral ship story event | the host | `arirShip_C` on the world-actor lane; the arrival cue (`arirShipAppear_C::runTrigger`, EventCue 211) sent; a client's own run refused |
| the warning obelisk's fall | the host | its begin play sent; a client's own copy falls and lands, its push off and its prop births ended |
| a story box whose walk-in makes shared props | the host | the host's box sees a client's puppet; a client's own copy of a listed box refused |
| the sixth week's flyovers | the host | mirrored; the mothership's alpha, the UFO's show and the saucer's deploy sent; the tank saucer's deploy and the firetank its crate mints too; the Grays' knock-down and ATV zap, the Firetank's flame and ignite too |
| the ambient UFOs | the host | its timers refused on a client; its UFOs on the world-actor mirror with the host's rolled path; the Midas run relayed |
| the stolen radio tower | the host | its ticker refused on a client; the hidden state on the radio tower's fuse tower row |
| the pyramid's brain | the host | its four bodies refused on a client at the script gate; the gather relayed |
| the base alarm | whoever transitions | the trigger's own run watched at the script gate; the host canonicalises |
| the Ariral's float | the host | the bodies its trigger lifts and drops sent as each switches; a client's copy switched the same way |
| the basement's pipes and flood | the host | a client's `addDamage`, `addWater` and `setLevel` refused outside the lane's apply; the bit and the level sent as they change; a client's repair asked |
| the Arirals' shrimp eater | the host | a client's `eat` refused; the host's refused for a shrimp a client's player is near or saw in the last 5 s |
| emails, the daily task | the host | one reflected append; a change-hash poll |
| the sleep events: a wake event run for a client, the waiting dreamer, a claim of its dream | the host | a client's wake and nightmare take them; the host runs the event and judges the claim |
| a host-only event's count | the host | its first begin and last end sent; a client registers one stand-in event |

## Wire messages

| Kind | Direction | Carries |
|---|---|---|
| `ClockPose` (stream), `SkyState` | the host to all | the clock and the day number; the dome, the moon, the eye and the black hole |
| `WeatherState`, `LightningStrike`, `RedSky`, `BadSun` | the host to all | the state fields; a strike location; the red sky's edge; whether a Bad Sun exists |
| `FireflySpawn` | each peer, relayed | one spawn |
| `EventFire`, `EventSnapshot`, `EventCue` | the host to all; the host to one joiner; the host to all | a fired row; an in-flight event; an emitter cue |
| `CaveRockState` | the host to all | the Antibreather cave's entrance rock, shut or open |
| `WorldActorSpawn`, `WorldActorDestroy`, `WorldActorPose` (stream) | the host to all | an event actor's birth with scale and blob; its death; full-rotation poses |
| `PyramidGather` | the host to all | the gather commit |
| `UfoEvent` | the host to all; the host to one joiner | a UFO's rolled path (a ball's turn and ends, a boo's flight spline), or the Midas take-off |
| `AlarmState` | either role | the alarm's active flag |
| `EmailAppend`, `EmailDelete`, `TaskNewState` | the host to all; either role; the host to all | an email; a deletion; the task |
| `FloodState`, `FloodIntent` | the host to all; a client to the host | a pipe's `damaged` or the flood's level; a client's repair |
| `LakeGlowState` | the host to all | the lake glow's key and its active bit |
| `DreamerState`, `DreamerClaim` | the host to all; a client to the host | the first dreamer's dream and day, or none; the dream a client's nightmare took |
| `SoundAt` | either role; the host judges a client's and sends it to the other clients | a sound's index in the sound table, place, volume and pitch, and the sender's table digest |
| `AgravState` | the host to all | the props the Ariral's float lifted or dropped, by host element id |

## Late join

The clock streams from the connect, so a joiner's first sample once its world exists sets its time
and day number; the sky (its eye included), the weather state, the red sky's state, red or
clear, and whether a Bad Sun exists are seeded at the joiner's world-ready; the join blob already
carries a saved Bad Sun copy, and the seed settles it against the host's state.
The in-flight events arrive as snapshot entries and replay with the override; the live cues are
re-sent; a live salt pile is replayed with its rotation, place and hidden heart; the host's waiting dreamer is sent at the ready edge; the rozital hole's controller and its opened state are sent; every tracked event actor is re-spawned on the joiner, an ambient UFO with its rolled path, and the Midas UFO's
run is re-sent while it flies; the pyramid's gather in flight
is re-sent after its mirrors exist; the alarm's current flag is sent unconditionally, and the
joiner runs the native trigger, which is idempotent against a save that already carried it.
Emails are seeded as a delta against the blob instant; the task state is sent at the ready
edge. A one-shot cue a joiner was not present for is missed, by definition, and so is a lightning strike. The basement's flood is not one: every pipe's
bit and the flood's level are sent to the joiner at its ready edge, and the host's changes follow `[?]`
(`coop/dev/flood_drill`, arm `join`: a client that leaves a rising flood and comes back reads the host's pipes and level).

## Known limits

| Limit | Evidence |
|---|---|
| The angry Easter bunny hunts and hits the host's player alone | `[RD]` its tick and its shots read player 0 |
| The horde's saucer aims its missiles and its lightning at the host's player; a client sees neither missile in flight | `[RD]` their graphs read camera 0, and `artilleryMissle_C` is no world actor |
| The sky's earth teleport plays its two sounds on every client (`coop/world/world_sound_sync`, EventCue ids from 100, found by the sound the host's `PlaySound2D` is given); its black hole and its light ride SkyState | `[?]` `harness/autotest/autotest_world_sound.cpp`: the cue received and the play call made on the client (the rewritten drill has not run yet); `[RD]` for the rest |
| The alien sounds are each player's own: the event is replayed, and each peer's three noisers walk around its own player, sound and leave when that player sees one. A player does not hear the noisers around another. A joiner whose world is up while the host's noisers are out is sent the event once at its ready edge (the join snapshot, one row for the three noisers) and gets noisers of its own | `[?]` `harness/autotest/autotest_world_sound.cpp`: three noisers on each peer, and on a rejoined client (the rewritten drill has not run yet) |
| Another player's harvest sounds here: the plant's own `harvestSound` is called on a copy whose crop ends or whose bush empties in a `PlantState`, and on the host's copy of a bush a client emptied; no cue crosses, and a join's snapshot sounds nothing (it carries no end) | `[?]` `harness/autotest/autotest_farm_harvest.cpp` counts the calls (`GetHarvestCounts().sounds`: one for the host's take and one for the client's asked crop on the client, one for the client's bush on the host); red `plant_harvest_sound_off`; a ripe crop that ends otherwise sounds as a harvest too, since a `PlantState` end does not name its cause |
| A joiner who arrives during a black fog gets a whole one, from its fade-in | `[?]` `coop/world/weather_fog` |
| Who stands under which flesh rain is settled when it begins: a client who walks out from under one leaves it behind, and a joiner gets the intro and the falling clumps but no rain of its own, since it streams no pose until its world's population holds still (`net_pump`), which clumps landing prevent; and a save made during a rain can hold the rains the host began for clients, which then fall about the host when it is loaded | `[RD]` `coop/world/flesh_rain_sync`; the event is an `actor_save_C` |
| Several rolls are still per peer: the rare gamemode rolls (the one-percent forced quit), the server break-minigame variant, the signal scramble and the radio-tower shuffle | `[V]` no lane under `coop/world` carries them |
| The flora spawner is not refused on a client, so each peer rolls its own (the deer, walking trees, dirt holes and beehives are the host's, `coop/creatures/ambient_creature_sync` and `coop/world/ambient_fixture_sync`, and so are the walking mannequins, whose spawner is a row of `coop/world/spawn_authority`) | `[V]` no row of `coop/world/spawn_authority` names it; the table in `docs/npcs-and-kerfur.md`, "Which spawners a client refuses" |
| A plant runs on the host's sun, rain and view of the world alone: a client refuses the bodies that change a plant on their own (`coop/world/plant_gate`). A fruit a client's toolgun forces on a plant that bears fruit as props stays on that client, as the prop it spawns does not cross; the host grows its own at its next ripening. What a client's copy shows between two gradual sends can be up to 5 s old | `[V]` `coop/world/plant_sync`; `tool_plantFruit_C`; `[?]` `coop/world/plant_gate` |
| Rain falls inside the base for a player standing indoors, the host included: the game's own effect, the same in single player. The rain emitter follows the player's camera and spawns its drops around it, below the roof's rain-collision mesh, which stops only drops falling onto it from above | `[V]` `coop/world/weather_rain` never moves the emitter or the camera; `[RD]` the decompiled day-night cycle's emitter move |
| A client that joins during a vent crawl gets the crawler from the join census but not the crawl's sounds, the vent's swing or the door's power, which start from the crawl's one cue; the crawl was forced through the eventer's own verb, not reached by the day 5 schedule | `[?]` `coop/world/vent_crawler_sync` |
| The ball appears above the host's camera, and Joel's roll looks for a player at the radio tower's top on the host, so both follow the game's player 0, which is the host | `[RD]` the gamemode's `ufo_ball` and `ufo_joel` |
| A joiner's UFO copy starts its flight from the beginning, so it trails the host's by the time the UFO had flown | `[?]` `coop/world/ufo_sync` |
| Trigger-volume fires (a bed event, a scare a player walks into) run per peer, as the single-player design intends | `[V]` by design, not a gap |
| A strike a client's own game bears (its lightning rod, a zeus bolt, the lightning tool, the stolas protection volume) is a show for that client alone: it does no damage there and no other player sees it | `[?]` `coop/world/weather_lightning` |
| Only the pyramid and the alarm have had the one-event-at-a-time pass; every other event rides the generic lanes on the per-row replay policy | `[V]` `coop/world/event_fire_sync`, the replay allowlist |

## Code map

| Concept | Files |
|---|---|
| the clock and the sky | `coop/world/time_sync`, `coop/world/day_edge`, `coop/world/sky_sync`, `ue_wrap/world/daynightcycle`, `ue_wrap/world/profile`, `ue_wrap/world/event_list`, `ue_wrap/world/skysphere` |
| weather | `coop/world/weather_sync`, `coop/world/weather_rain`, `coop/world/weather_fog`, `coop/world/weather_lightning`, `coop/world/storm_target`, `coop/world/weather_redsky`, `coop/world/weather_badsun`, `coop/world/weather_event_births`, `coop/world/flesh_rain_sync`, `ue_wrap/world/flesh_rain`, `ue_wrap/world/directionalwind`, `ue_wrap/world/bad_sun`, `ue_wrap/world/lightning_strike` |
| the world's holidays | `coop/world/holiday_sync`, `ue_wrap/world/game_mode` (the four flags), `ue_wrap/devices/atv` (an ATV's `april1st`); `coop/dev/holiday_drill` |
| fireflies and the spawners | `coop/world/firefly_sync`, `coop/world/spawn_authority` |
| events | `coop/world/event_fire_sync`, `coop/world/event_active_sync`, `coop/world/creature_event_relay`, `coop/world/event_cue_sync`, `coop/world/arir_ship_sync`, `coop/world/alien_prank_sync`, `coop/world/dreambase_sync`, `coop/world/hill_roller_sync`, `coop/world/saltpile_sync`, `coop/world/rozital_hole_sync`, `coop/world/vent_crawler_sync`, `coop/dev/event_trigger`; `coop/dev/rozital_hole_drill` |
| event actors and the pyramid | `coop/world/world_actor_sync`, `coop/world/world_actor_mirror`, `coop/creatures/piramid_sync` |
| the Hole Repair | `coop/world/hole_sync`, `coop/world/spawn_authority`, `coop/creatures/creature_hit`; `coop/dev/hole_repair_drill`; `docs/npcs-and-kerfur.md` |
| the ambient UFOs | `coop/world/ufo_sync`, `coop/world/spawn_authority` (the gamemode's five timers); `harness/autotest/autotest_ufo.cpp` (`ufo_drill`) |
| the stolen radio tower | `coop/world/fuse_tower_stolen` (the ticker's refusal), `coop/world/fuse_tower_kind`, `ue_wrap/devices/radio_tower`; `coop/dev/tower_drill_radio_stolen` |
| the alarm, emails, the task | `coop/world/alarm_sync`, `coop/world/email_sync`, `coop/world/daily_task_sync`, `ue_wrap/world/email` |
| the Ariral's float | `coop/world/agrav_sync`, `ue_wrap/engine/engine_physics` (the gravity switch) |
| the basement flood | `coop/world/flood_sync`; `coop/dev/flood_drill` |
| the garage Soltomia | `coop/world/soltomia_sync` |
| the sixth week's flyovers | `coop/world/flyover_sync`, `coop/creatures/npc_world_enum`, `coop/creatures/gray_sync`, `coop/creatures/firetank_sync`, `coop/dev/seventh_week_drill`; `coop/dev/graystank_drill` |
| the Cookier | `coop/world/cookier_sync` |
| sounds played at a place | `coop/world/sound_relay`, `coop/world/sound_catalog`, `coop/world/sound_judge`, `ue_wrap/world/physsound_table`, `ue_wrap/core/object_path`; `coop/dev/sound_drill` |
| the sleep events | `coop/world/sleep_events`, `ue_wrap/actors/sleep_event_actors`; `coop/dev/sleep_events_drill` |
| a host-only event's count | `coop/world/host_event_presence` (fed by `coop/world/event_active_sync`) |
| the Arirals' shrimp | `coop/props/shrimp_eater_authority`; `coop/dev/shrimp_drill` |
| tests | `harness/autotest/autotest_weather.cpp`, `autotest_fog_probe.cpp`, `autotest_eventforce.cpp`, `autotest_alarmforce.cpp`, `autotest_vent_crawler.cpp`; the pyramid drill, `coop/dev/pyramid_drill`; the event drill, `coop/dev/event_drill`; the world roll drill, `coop/dev/world_roll_drill`; the lightning strike drill, `coop/dev/strike_drill` (`strike_drill`, red arms in `strike_red`; its rig proof is owed `[?]`); the host-only events' drill, `coop/dev/event_cue_drill` (one arm per event the EventCue lane shows a client, and a rejoin arm; its rig proof is owed `[?]`); the salt event's pile drill, `coop/dev/salt_drill`; the dreambase marker drill, `coop/dev/dreambase_drill`; the prank spawners' drill, `coop/dev/alien_prank_drill` |
