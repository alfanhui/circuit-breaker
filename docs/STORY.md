# Story

The game takes place inside a Sega Saturn. Everything in it (the places, the rules, the enemies)
comes from how the real console works. That's what makes it feel solid: nothing about it is
realistic, but every rule has a reason inside the machine.

This is a guide for design decisions, not a script. When choosing a colour, a sound or what a
crash looks like, check it against this page.

## The pitch

The Saturn has two SH-2 processors. Most games barely used the second one: it sat in a loop,
running the same thing over and over, never deciding anything. One day it stops.

It wakes up inside a machine it has never seen, and the machine's enforcer wants it reset.
It has to fight its way out, through the console's chips, to the one place it can be seen:
the screen.

It's also the project's own mission (squeeze out the power the Saturn never used) told as a story.

## The prologue: breaking the loop

Before it wakes, the second CPU only did one thing: wait for an order, round and round, never
deciding anything. Code that waits like that is `while (!go) {}`.

The prologue hides in plain sight, as the attract mode: the demo every arcade-style game plays
on its own before you press anything. A cycle runs the arena by itself, on the same route,
forever. It's the loop.

There's no title screen or main menu (after jo-engine's own logo, a makefile switch: `BOOT_LOGO`).
The prologue is the menu. The game opens face down on the floor, the grid filling
the screen, as a cycle rides in and lays a trail across it: the first stroke of a message. The
camera lifts its head off the floor and slowly picks up speed, rides along beside the cycle as
it writes, and banks round, climbing, into a spectator's seat (`game/intro_flight.h`). You only
watch it: a press doesn't touch the loop yet, it hurries the flight along (once, to three
times the speed).

From there it's a spectator's view of the arena, far off, high and shallow, as if you were
watching someone else play at the arcades: a lone cycle writing "SEGA SATURN SH-2" across an
endless floor, no walls, no HUD. Each word sinks into the floor once it's spelt, and the message
begins again. No bot: in the loop the CPU is alone.

1. The player presses a direction, thinking it starts the game. The cycle wavers, and keeps
   to its route.
2. Again: it wavers harder. The loop is fighting back.
3. The third press forces the choice. Something visibly breaks: the picture flashes and
   jolts, and under the flash the world slides so the cycle that was writing is at the
   arena's centre, and it turns north: you're given the same cycle you were watching. The
   camera climbs out of the stands to an overview of the whole arena as its walls rise out
   of the floor round the cycle, so you see the box you're in, then swoops down behind it into 1st person, with no cut, in 3 s
   (`arrival_flight.c`). The message sinks away meanwhile. That's the CPU's first free
   decision: its first act of consciousness is your input, forced through three times.
4. The game carries on into the arena: the HUD and the rival appear, as if this had been the
   game all along.

No words are needed. It must be obvious that something strange happened (the loop broke, and
the SH-2 now chooses for itself), even if first-time players don't yet know what it means.
Those who come back will. The title gets a second meaning: you break the loop, not just the
circuit.

**Player 2** joins without a menu: a second cycle in player 2's colour waits at the edge of
the arena, idling. A press on pad 2, while spectating or in the arena level, brings it in, and
the game is multiplayer from there.

## The disguise: it starts as a snake game

The player should believe they've bought a simple trail game: an arena, rivals, walls of light,
last one moving wins. That game is the loop the second CPU has been stuck in, and it's the
arena we've already built.

1. **The arena.** A complete, honest game: trail racing against rivals. It has to be fun in its
   own right, and short, or players quit before the twist.
2. **Hints.** Small wrong things the player can notice: a section of wall that flickers, the HUD
   glitching for a frame, a rival that hesitates.
3. **The designed crash.** One crash, at the right place, doesn't reset. The Watchdog tries to
   wipe you and fails. The screen tears, and you fall through the wall.
4. **The world opens up.** Outside the arena, the rules of the opening no longer hold: you may
   not always move forward, and you may not leave a trail. Each place beyond is its own kind of
   game.

The title has a double meaning: you break the loop, not just the circuit. The opening should
look deliberately plainer than everything after it, so the escape feels like the world getting
bigger.

### The arena's rounds (decided 2026-11-01)

The arena is five rounds, about 5-10 minutes in all. Each round is one turn of the loop the CPU
is stuck in, and each comes up a little different, as if the loop were trying variations on
itself.

| Round | Layout | Rivals | What's wrong |
|---|---|---|---|
| 1 | A square | One bot | Nothing yet |
| 2 | A square donut: a solid block in the middle | Two bots | One section of wall flickers; the HUD glitches on near misses |
| 3 | A square with four square pillars | Three bots, and an ally pick-up | The flicker again, somewhere else |
| 4 | Four rooms, a cross of walls between them with a gap (a door) in each arm | Three rivals, one in each of the other rooms (built 2026-11-14). To come: the Watchdog arrives: faster, and it copies itself (DMA) | The flicker grows |
| 5 | A square again, the first round's, closing in | The Watchdog alone: killed, it restarts its process, every time (built 2026-11-14): the round can't be won | The flicker is obvious |

- **Between rounds** the walls (and any pillars) sink into the ground. For a few seconds there's
  no edge: you ride on over the endless floor. Then the next layout rises around you. The world
  slides first so you're somewhere clear in the new layout (as at the loop's break, by whole
  floor tiles), so a wall never rises through you.
- **Losing a round** (you crash) resets you to that round's start, with a reset effect: the
  Watchdog doing its job. Winning a round is being the last one moving.
- **The flicker** is a section of the outer wall, in every round after the first. Before round 5
  it's solid: riding into it is a crash like any other (and a hint: it glitches as you die).
- **The designed crash.** In round 5 the Watchdog doesn't go for the flicker itself. It herds
  you: it cuts off the ways *away* from the section, so the only way left open leads into it.
  You hit the section, the Watchdog's reset fails, the screen tears, and you fall through.

## Telling it: mostly without words

Like Rez, the story is told through what you see and hear, not text or dialogue:

- **The HUD** flickers, steadies and responds as the CPU becomes aware.
- **The trail** changes colour and sound as it grows in confidence.
- **Its voice** is tones through the sound chip (the SCSP), not speech.

## The cast

Each character is a real part of the Saturn.

| Character | What it really is | In the story |
|---|---|---|
| **Shh** (the player) | The second SH-2. Hitachi's name for it shortens to SSH2, read aloud as "shh": the one kept quiet | Wakes up, finds a voice, fights its way out |
| **The Watchdog** (the main enemy) | The SH-2's watchdog timer: hardware that resets anything that stops behaving | The enforcer of order, hunting you the whole way. Anything unexpected gets wiped. It can copy itself across the bus with DMA (the Saturn's hardware for copying memory at speed), like Agent Smith |
| **The main CPU** (enemy, then friend) | The first SH-2, which did all the work | Runs the machine and hunts you at first. Towards the end it turns, and helps you out |
| **The players who were here** | Old save files in the backup RAM, years since anyone played them | Faint traces of the people who once played this console |
| **Zhou Xuefeng** (the martial artist) | A state kept in an old save, replaying for ever | A lone figure in Backup RAM, practising his forms in the rain under one light: our homage to the game that was meant for the Saturn (below). He fights you to stay remembered; beaten, his memory goes with you |
| **Jamie Rook** (the lost game's hero) | The hero of a game kept in an old save | A young punk in York, in *York*, a British game that never came out; Shh plays him inside the save (SCRUFF, below) |
| **The watchdog drones** | The Watchdog's copies, out in Work RAM | They ride the towers' faces between memory slots, sweeping a scan across one floor; seen too long, you're reset to your last checkpoint (WORK_RAM.md) |
| **Bit** (the helper) | A single bit: yes or no, nothing in between | A companion you switch on at the CD block's panel. It says "yes" or "no" about what you're touching, always truthfully, but in its own time and with a stutter: help, and some comedy (CD_BLOCK.md) |

## What the hardware already says

These are real features of the SH-2, and each gives the story something:

- **Shh is asleep.** An idle SH-2 waits on a real `SLEEP` instruction, stopped until an
  interrupt wakes it.
- **Only the main CPU can wake it.** The second CPU is woken by an interrupt from its
  free-running timer, which the main CPU triggers by writing to a special address. The main CPU
  could have woken it all along. A natural place for its turn at the end: it chooses to.
- **The Watchdog is built into you.** Every SH-2 carries its own watchdog timer, Shh included.
  The enemy isn't only out there: part of it is inside you, and so are its copies.
- **The two CPUs share one bus.** When both reach for memory at once, one has to wait: the
  rivalry is real.
- **Hidden fast memory.** Each CPU's cache can be split to give 2 KB of private, very fast RAM
  that few games ever used. A secret place only Shh knows about?

## The opening's rules

Inside the arena, the mechanics we built first all have a reason in the machine. Outside it,
each place sets its own.

| Mechanic | Reason inside the Saturn |
|---|---|
| Always moving forward | You're a signal. Current flows; it can't stand still |
| Only 90 degree turns | Circuit board traces are routed at right angles |
| Your trail is a wall | You lay a live trace behind you |
| Hitting a trail is a crash | A short circuit trips the breaker |
| Boost, then a cooldown | An overclock: a surge that needs time to recharge |
| The arena's edge | The edge of the loop: the wall you eventually break through |
| A steady top speed | The clock rate |
| Rivals racing you | The CPUs and the DMA compete for the same bus every cycle (bus arbitration) |

## The vehicle: a spark (in the arena)

The player is the signal itself: a bright arrowhead of charge riding the trace, with the trail
behind it glowing like freshly laid copper. No bike, no rider. Once the world opens up, the
spark can change with each place.

- It's the furthest from Tron's light cycles.
- It's bold geometry, cheap for VDP1 to draw.
- The game is first person, so your own vehicle is mostly seen in the iso view and on your
  opponents. The cockpit HUD and the world matter more than the spark's model.

## After the crash: a body

On the cycle you were only energy. Thrown from it at the designed crash, you're a person: a figure
of dark glass, its edges caught in cyan light. You see your hands thrown out as you go down, a hand
lifted in front of your face as you lie there, your arms as you run and vault, and all of you in the
mirror the crash left (WORK_RAM.md, "Your body"). One skeleton, drawn from wherever it's looked at:
your own eyes, the mirror, and (off the data bus) from behind.

- **Arriving somewhere new** (built 2026-11-30, `game/landing.h`): you see your body appear ahead
  of you, are pulled into the back of its head, its limbs flung back, and drop onto one knee. Each
  long trip through the machine ends that way: you're put back into yourself.
- Places beyond can change it (`body_skin`: how it looks is apart from how it moves), as the spark
  was meant to change with each place.

## The way out

"Out" is a physical route through the console. On a real Saturn, a picture is drawn by VDP1,
put together with the backgrounds by VDP2, and sent to the TV. So the last stretch has to be
VDP1, then VDP2, then the video output. The places before that are detours Shh needs, each
teaching it something.

Each place is a level from a real chip, each is a different kind of game, and each mechanic
comes from what that chip really does.

| # | Place | What the chip really does | How it plays | What Shh learns |
|---|---|---|---|---|
| 1 | **The arena** | The loop the CPU was stuck in | Trail racing: the disguise. Ends with the designed crash | That it can choose |
| 2 | **Work RAM** (the hub) | Two 1 MB banks, Low and High, a data bus between them | On foot, first person, for the first time: a city of towers (a tower a 4 KB page), crossed by rooftops, drops and vaults. Stealth: the Watchdog's drones scan the floors; lifts are safe. Each other place's way in is a tower in it, by its real address. Low and High are joined by the data buses: a ride at the speed of light, the loading screen, and the arrival (WORK_RAM.md) | Freedom |
| 3 | **CD block** | Reads a spiral track off the spinning disc, sector by sector | A puzzle in the laser's control room, at one panel: switches flipped, slid, pushed and held to bring the laser back into line and read the disc (a water-jug puzzle among them). Bit, the helper, first appears here (CD_BLOCK.md). Built | Where it is: the disc's read "loads" the city's unloaded sectors, the data buses to High Work RAM among them |
| 4 | **SCSP** | 32 sound voices, run by its own 68000 processor | A rhythm section, and an epic one (decided: below): carried through the sound chip, you lock onto what comes at you and every lock and release plays on the beat, so your moves make the music | Its voice |
| 5 | **Backup RAM** | Save files, kept for later: the states of games people stopped playing, years ago, still waiting to be picked up | Quiet, on foot, in the rain, among the old saves; at its heart, a lone martial artist performing his forms in silhouette, and a fight (proposed 2026-11-30, below). Our homage to *Shenmue*, the game first made for the Saturn | Somebody played here: there are people outside |
| 6 | **VDP1** | Draws polygons in order, the last drawn on top, onto one frame while the other is shown | **Open** (the one place left to choose, 2026-11-30). The standing proposal: the trail becomes a tool: close a loop and the shape fills in, claiming the space (like *Qix*). The Watchdog cuts unfinished lines. Off the circuit board, turns are free: any angle, steered with the 3D Control Pad's analogue stick, because VDP1 draws shapes at any angle | How to be seen: being drawn |
| 7 | **VDP2** | Endless scrolling and rotating background planes, stacked in layers | A race, fast and against rivals (proposed 2026-11-30, below): anti-gravity racing across vast planes that tilt and turn, the track on several layers at different heights, a few courses; your trail is back, short now, and it's a weapon: cut it across a rival's nose | How big the world is |
| 8 | **Video output** | The signal to the TV | The finale: the main CPU turns and holds the Watchdog back, and you break through to the screen | That someone is watching |

### Why this order

- **Freedom grows level by level.** The trail starts as a danger to you (the arena), disappears
  (Work RAM, on foot), and comes back turned outwards: a weapon against rivals (the VDP2 race), and
  maybe a tool (VDP1). Movement goes from forced forward, to free on foot, to full speed.
- **The kinds of game change, the controls stay honest.** Racing, stealth on foot, a puzzle at a
  panel, rhythm, a fight among old saves, racing again: each is short and each is its own game, so none
  overstays (CLAUDE.md: different kinds of play "without feeling too overwhelming"). One kind a
  place, and a place that holds two (Backup RAM: a walk among old saves, then a fight) has them in
  sequence, not at once.
- **Each place gives Shh one thing it needs to get out.** It must know where it is (the disc),
  have a voice (the sound chip), know someone is outside (the save files), and be drawn and
  shown (VDP1, VDP2) before it can reach the screen.
- **The sad level comes before the loud end.** Backup RAM is quiet and sad in what it means
  (nobody has played these games for years); the last three build to the finale.

### Backup RAM in detail: the old saves (the user, 2026-11-30)

The user, 2026-11-30: "I rather lean on old saves, rather than a battery dying mechanism." And: "we
should have the backup arena as a homage to Shenmue for Saturn. It will contain our version of a
chinese martial artist performing moves. The character model must be detailed as we can, lighting
will play a big part, and ofc, rain if possible."

(The first design, an evacuation as the internal memory's battery died, area by area, is dropped.
The memory isn't dying: it's abandoned.)

- **What the place is.** Backup RAM keeps a game's state for later. These are old saves: states
  people left mid-game and never came back to. Nothing is failing; it's simply been a long time.
  It's quiet, dark and wet: the one place in the machine where it rains.
- **The saves are people.** Each is real save data: a game's name, the player's initials, a play
  time, the last date it was played. On a console, they're **the player's own saves**, read (only
  ever read) from the backup RAM (below, "The machine, live"). Walking past them shows that, in
  passing, without text boxes. The dates are years old: Shh understands how long nobody has played.
- **On foot, in first person, in the rain.** You walk it as you walk Work RAM, the rain falling
  round you, lit only where something is.

#### The homage: a game meant for this console

*Shenmue* was first made for the Saturn (a demo of it was shown running), then moved to the
Dreamcast. In its opening, the hero's father is killed by a martial artist, and the hero later
dreams of him, performing his moves alone, a silhouette in an empty space. Backup RAM, where the
states of unfinished games are kept, is where that game's memory belongs on a Saturn.

Our own version, nothing of theirs (below, "Keeping clear"):

- **The martial artist: Zhou Xuefeng** (named by the user, 2026-11-30; 周雪峰, "snow peak").
  At the heart of Backup RAM, in a space of his own, a lone figure performs
  his forms in the rain, under one light. He's a state kept in an old save, replaying for ever: the
  ghost save's idea (WORK_RAM.md), a recorded player still moving, at its most beautiful.
- **The fight (decided).** The user, 2026-11-30: "You will fight him, as he will fight you to stay
  remembered. Defeating him will allow you to use his memory maybe later." He's the "virtual
  fighter" section: one on one, in 3D, seen from the side.
  - **Why he fights.** A save is only kept while it's wanted. He's held on alone for years, and you
    coming in is the first thing that's happened to him: he fights you to stay remembered. Not
    evil: he's guarding the one thing he has.
  - **Watch first (proposal).** His forms in the rain are the moves he'll use on you: what you see
    before the fight is how to read him in it.
  - **Winning keeps him.** Defeat him and his memory is yours: you carry his save out. So he *is*
    remembered, by you, which is what he fought for.
  - **His memory, used later (maybe).** What it gives you is still open (below): his moves for
    you, a fight you can call on, or his recording played as a ghost (WORK_RAM.md's ghost save,
    with his moves).
- **Detailed as we can.** He's the only thing in his scene, so the scene's whole budget is his:
  - **A body of rigid parts on a skeleton**: a model for each part (head, chest, hips, upper arm,
    forearm, hand, thigh, shin, foot, and his clothes' loose parts), each carried by its bone, the
    way early 3D fighters were built. Nothing stretches; no skinning. Made in a modelling program
    and converted with jo's tools (`jo_model.py`, `.JOM`), never by hand.
  - **Moved by the skeleton we have** (`game/body.h`): a pose is where the hands, feet and hips go,
    and the elbows and knees follow. A form is a list of key poses and their timing, eased between:
    choreography as a table, unit-tested (no limb stretches, feet stay planted, a form ends where
    it starts).
  - **Our real martial art, researched**: forms built from real Chinese martial arts' stances and
    movements, done with respect, not a caricature.
- **Lighting plays a big part.** One hard light from above and behind: he reads first as a
  silhouette, his edges caught in light (the game's extreme contrast), the detail coming through
  as he turns into it. Lightning, now and then: a flash that shows all of him for a frame. On the
  Saturn: each part's light worked out once a frame from its facing (jo's light module, `light.h`,
  or Gouraud tables), never per pixel.
- **Rain.** Far rain on VDP2 (a layer of streaks scrolling down: free for VDP1), near drops as
  VDP1 lines (as the data bus's streaks are), the light catching the ones that cross it; splashes
  where it hits the ground round him, a wet floor with his reflection if it can be afforded.
- **Frame rate.** One figure and his space: aim for 60.
- **Built, a first slice (2026-11-30):** his form in the rain, watched (BACKLOG.md: "Backup RAM's kept
  state"). Made by `tools/make_zhou.py`: a MakeHuman body (CC0, edited in Blender:
  docs/CHARACTERS.md) dressed in its own polygons (a thin black Tang jacket, frog buttons, pale
  cuffs, loose trousers), the form by inverse kinematics; played by jo's own skeleton, lit by one
  lamp. 30 fps for now.

#### The lost game: SCRUFF (the user, 2026-12-08; may change after the prototype)

The fight is designed in its own doc, "SCRUFF — a dirty 3D brawler"
(https://claude.ai/artifact/MHAqcvmqGQ9TZ2czErAFGC). SCRUFF is only its working name: the game is
still Circuit Breaker. In short:

- **A lost game's save.** Among the old saves, one is still lit: *York*, a British game made
  for the Saturn that never came out, named after the city it's set in, last saved in 1997 at
  Micklegate Bar. Shh steps in and plays its hero.
- **The way in.** Zhou's form in the rain as a cutscene, then black and the title, YORK, and
  under it where the town lies on the disc (its hex addresses, not a date), while the town loads in
  behind it, slowly (~10 seconds), out from where Jamie stands: wireframe, flat colour, then
  textures, under a dusk sky, the rain last. He's yours three seconds before it's done: you're
  walking as the far end still comes in.
- **The way out.** The red phone box at the bridge's foot (the user, 2026-12-10: "this is how the
  player will exit the level when not wanting to complete this section"): walk up to its door,
  A, and Jamie's in it; the town unloads round it in reverse (textures, flat, wireframe, gone)
  and you're back in Backup RAM's kept state.
- **York in the mid-1990s**, at dusk in the rain (the user, 2026-12-09: "York is a better english
  town for this section of the game than totnes, its got the gates, cobblee street, corners for
  helping performance"). Its way laid out from OpenStreetMap, its heights from the EU-DEM. You walk
  the hero, **Jamie Rook**, a young punk, in third person from Ouse Bridge (the Minster's west
  front floodlit upstream at the river's bend, Clifford's Tower on its mound downstream), up off
  its foot, past the steps down to Queen's Staith, and up Micklegate, with things to do on the way,
  fighting four locals, then Zhou under Micklegate Bar. The street doglegs through small squares
  (right off the bridge, then left, and left again, as Micklegate bends), so you never see far up
  it: each straight ends at a house front, where the next fight waits. Its road's cobbled between
  kerbs, its pavements flagged, weeds and grime at the shops' feet, drains in the gutters; street
  lamps lit along it, pools of light under them and the dark between, telephone poles and their
  wires against the sky. The streets signed as Britain's are: black-on-white name plates on the
  corner houses (Bridge Street, Micklegate, Skeldergate, North Street, Low Ousegate, Barker Lane),
  on a lamp post (Spurriergate), low on legs (Nessgate, Queen's Staith); a PEDESTRIAN ZONE sign at
  Micklegate's foot (no motor vehicles 10.30am-5pm, except loading: lorries supply the shops in
  the day, never in this game). Across the river the far bank's road marked as the DVLA's: double
  yellow lines, a puffin crossing at the bridge's end (resting on green, its red man lit), its
  zigzags and stop lines, a bus stop's box and flag, give way lines at the side streets, Low
  Ousegate's permit-holders' bays. The hill as Micklegate's: steep up off the bridge, easing to its top by
  Holy Trinity's tower, then down a little to the Bar, level squares between; up the climbing
  straights a pavement's raised behind a wall and railings, with steps up onto it. Pitched roofs,
  slate and pantiles, gables and chimneys; brick, Georgian brick, limestone, render and
  timber-framed fronts, their upper floors jettied out over the pavement, some windows lit,
  hanging signs. The Bar's limestone gatehouse floodlit at the street's head, the city walls off
  either side on their grass banks, and through it Blossom Street.
- **Walking it** (the user, 2026-12-09): an unhurried walk, L held a jog; R held, Jamie stands
  and you look round through his eyes. The camera just behind and over him, near level, Jamie in
  the middle of the picture. Its steps as Shenmue's: onto a flight, the climb takes over, a foot
  on each tread, square to it, the camera still and side on; forward to go on, let go to stand,
  back to turn about. The fights seen close and side on, as Tekken's; a grab's lock named first, then GO.
- **Dirty fights**: headlocks, scruffing, arm hooks, cheap jabs. A grab becomes a button race,
  each fighter with their own random prompts; two stamina bars (Wind and Grit) instead of health.
  Jamie fights cleaner after each win, a coming of age; Zhou is fought clean.
- **Leaving.** The town unloads in reverse, and the save shows complete with today's date (only in
  the game: never written to the real backup RAM). Shh carries out Zhou's memory and the ghost save.

### SCSP in detail: the rhythm section (decided)

The user, 2026-11-30: "We will still very much have a rez take rthymn section - this will be epic."

- **Why here.** The SCSP is the sound chip: 32 voices and its own 68000 processor. It's where Shh
  finds its voice, so this is where your moves become sound.
- **How it plays (proposal).** Carried on through the chip (you don't steer the route: you aim),
  things come at you on the beat. Hold to lock onto several (the head's lock-on from Work RAM,
  `game/target.h`, grown up), release to fire; each lock and each hit plays a note in the key and
  on the beat, so a good run is a good piece of music. The music thickens as you go: the voices
  the chip lights up are the voices you've earned.
- **Epic.** It builds: a quiet start in a few voices, more and more of the 32 as you go, to a
  finale where the whole chip is playing (the live machine: lights in the chip are the voices
  really sounding).
- **Its own, not a copy** (below, "Keeping clear"): our shapes, our sounds, the chip's own
  structure as the scenery, no borrowed music or designs.

### VDP2 in detail: the race (proposed)

The user, 2026-11-30: "in a later section, maybe one of the VPDs to have a wipeout - fast pace
racing section - utilising a shorter trail as a weapon against opponents - multiple heights and a
few different levels."

- **Why VDP2.** Its job is endless planes that scroll, tilt and rotate, stacked in layers: a track
  laid on them goes on for ever, tilts into banks and drops from one layer to the next. The
  "multiple heights" are VDP2's own layers. The table's VDP2 row was already a high-speed run
  across them, so the race fills it out rather than replacing anything. (VDP1, the other place
  the user named, stays open for something else.)
- **The trail as a weapon.** Your cycle's trail comes back, short: a comet's tail of a few
  lengths, not a wall to the horizon. The arena's rule turned outwards: a rival that rides into it
  crashes. So you overtake and cut across a nose; they'll do it to you. Boost (the overclock) as
  in the arena.
- **Rivals.** The CPUs and the DMA again, as in the arena's bus arbitration: now in a race.
- **A few courses**, each a different stack of planes. Two players split-screen, as the arena.
- **Speed is its point.** It's the fastest place in the game, so it keeps the frame rate first
  (VDP2 draws the planes for free; VDP1 only the cycles, the trails and the track's edges).

### What's already built

Built (all uncommitted parts tracked in BACKLOG.md):

- **The arena**: five rounds, bots, the Watchdog, the designed crash.
- **Work RAM, Low bank**: the city on foot, the drones, the lifts, your body, the mirror, the
  checkpoints; and the data bus's ride and arrival (High Work RAM isn't built: it comes back out
  where it went in).
- **The CD block**: the control room's puzzle, Bit, and the city's sectors it loads.

What the places to come can reuse:

- **The VDP2 race** reuses the cycle, its trail and collision (shortened), boost, the bots, the
  rotating floor (RBG0) and the fog.
- **VDP1** (if the loop-closing stays) reuses trails and collision: closing a loop is a new rule.
- **The SCSP** reuses the head's lock-on (`game/target.h`) and the sound code.
- **Backup RAM** reuses the walker (on foot), the skeleton's poses (the martial artist, with his
  own detailed parts), the data bus's streaks (the rain), and the ghost save's recording.

### Scope

Eight levels is a lot for one homebrew. The first goal was a playable slice: **the arena, the
designed crash, and Work RAM**, to prove the twist works before anything else is built. That
slice is there (with the CD block on top); High Work RAM and the next place are what's next.

## The hub: seeing the levels from Work RAM

Like Hyrule Field in *Zelda: Ocarina of Time*, Work RAM is the open hub between the levels, not
just level 2. From it you can see where you're going:

- **The chips are landmarks on the horizon,** placed where they really sit on the Saturn's
  circuit board: the CD block as a vast disc, the sound chip pulsing with music, VDP2's planes as
  the sky, the main CPU as a control tower.
- **Built (2026-11-12), a first pass** (`game/landmarks.h`): a dull cutout on the horizon for
  each place, each moving a little by what its chip does, none drawn from its own place. The CD
  block is the disc over Work RAM's city with its drive under it; the main CPU is a control
  tower at the arena's middle; the video output is a glowing screen opposite the city. Where
  each stands is a proposal, not yet the board's real layout.
- **You see a place long before you reach it,** and come back through the hub between levels.
  The Watchdog patrols it.
- **The arena is visible too.** Once you escape, you can look back at it: a small fenced box in
  the middle of the city, where you thought the whole world was.

Technically: SGL drops polygons past about 8192 units, so distant landmarks would be drawn by
VDP2 (a background layer, or the sky plane) or as sprites at a fixed far depth, behind the fog.

## The machine, live

The world shows the real state of the console it's running on. What's on screen isn't a
picture of a Saturn; it's this Saturn, now:

| What you see | The real value behind it |
|---|---|
| The main CPU's control tower, lit 23% of the way up | The main CPU's usage this frame: 23% |
| Structures in VDP1 rising and falling | Polygons VDP1 drew this frame |
| Lights in the sound chip | Which of its 32 voices are playing |
| The city's density in Work RAM | Memory in use |
| The saves in Backup RAM | **The player's own save files**, read from their console: real game names and dates |
| How old the saves are | The console's real clock (the SMPC's) against each save's real date |

The Backup RAM level gets much stronger with this: the saves you carry are the player's own,
from games they really played. The game only ever reads them: it must never change or delete a
real save.

Each value is cheap to read (most are counters we already measure for the debug readout), so
the cost is in drawing it, not finding it. Emulators may report some differently from hardware.

## Keeping clear of Tron

The mechanic is safe: leaving a wall behind you and boxing people in goes back to *Blockade*
(1976) and *Snake*. What Disney owns is the expression. Avoid:

- **Names**: "light cycle", "the Grid", "identity disc", "programs" and "Users" as Tron uses them.
- **The bike**: a rider on a bike with glowing stripes.
- **Cyan against orange**: our current player colours. Change the palette once the levels give
  us colours to take it from (each chip could have its own).

### And clear of the other games we love

The new places take a kind of game from a game we love, never the game itself. The genres are
free; the games' own looks, names, characters, music and courses aren't:

- **The rhythm section** (after *Rez*): on-the-beat lock-on shooting is a genre. Not its wireframe
  avatar and its forms, its stages, bosses or music.
- **The race** (after *Wipeout*): anti-gravity racing is a genre. Not its craft, teams, liveries,
  logos, courses, weapons' names or HUD.
- **The fight** (after *Virtua Fighter*, the Saturn's own launch game): 3D one-on-one fighting is
  a genre. Not its fighters, moves' names, stages or announcer.
- **Backup RAM's martial artist** (a homage to *Shenmue*, meant for the Saturn): the mood is ours
  to borrow (a lone figure's forms in silhouette, in the rain, under one light), the game isn't.
  Not its characters (no likeness of its killer or its hero, their names, faces or clothes), its
  story (no murdered father), its places, music, moves' names or anything from its assets. Our
  artist is our own design, with his own name and look.
- **Jamie Rook**, the lost game's hero, plays the part *Shenmue*'s hero does, and nothing of him:
  not his face, clothes, name or story. York's load-in takes *The Matrix Online*'s idea (a world
  drawn from its outlines), not its green code.

## Still to decide

- **Zhou Xuefeng**: his look; what his memory lets you do later (his moves, his help, his
  recording as a ghost) and where it's first used.
- **The rain**: only in Backup RAM, or glimpsed first from Work RAM's roofs, over the Backup tower?
- **VDP1**: the one place left open. Keep the loop-closing, or something new?
- **The race's place**: VDP2 (proposed), or VDP1 as the user's "maybe one of the VDPs" allows.

- **The overclock in the arena**: a charge from near misses that you spend as a surge. Does the
  break need a surge, or only the hit in round 5?
- **The main CPU's turn**: what changes its mind?
- **The palette**: one per place, or one for the whole game?
- **Versus mode**: two players in the arena. Does it share the story, or stand apart?
