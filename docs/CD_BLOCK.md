# The CD block: the laser's control room

A design to agree before it's built (2026-11-25). The user's brief:

> The elevator should go up into one side of a rectangle room. Once up there, the city below should
> unload - a button should be presented to return back down to the city.
>
> The CD Rom room is the laser control panel. In front panel is a window to view the CD ROM and a
> laser on sectors. This is going to be a standing puzzle, where once in the control panel area,
> walking is disabled, and the player selects the different parts of the control panel. There is
> also a helper 'bit'. The puzzle should be medium to hard, take from 20+ minutes to solve.
> Inspiration from original resident evil games. The window should be a visual aid to whats going
> on. The control panel should also be reactive to the player.

And STORY.md's line: realigning the laser to load sectors off the CD; flip, slide, push, push and
hold switches; the water jug problem among its puzzles; the 'bit' helper, which aids the player a
bit and is a bit of comedy; reading the disc 'loads' / unlocks the main areas of the city.

## What the real thing does (where every control comes from)

A CD drive reads a single spiral track, from the middle outwards. To read anything it needs, in
order: the laser at the right power, the beam **focused** on the disc's surface (a focus servo),
the pickup on the **track** (a tracking servo, and a sled that carries the pickup across), the disc
spun at the right speed for where the pickup is (**CLV**: constant linear velocity, so the middle
spins faster than the edge), and the data put right where the disc's damaged (**error
correction**: parity, CIRC). The disc starts with a **table of contents** (TOC) in its lead-in, at
the very middle, which says where each file starts, as minutes, seconds and frames (MSF: 75
sectors a second). Every control below is one of those.

## The room

- **The pickup, inside.** The lift comes up through the hatch in the underside of the pickup (the
  box hung under the disc, game/city.h: 600 square, 350 deep). Inside it's a rectangle, the hatch
  at one end, the control panel along the far wall. Bold geometry, the city's palette: navy, the
  piers' blue, orange for what's live.
- **The city unloads.** Once the hatch closes under you, the city isn't drawn or updated: the
  towers, the watchdogs, the sky's skyline. Nothing in the room looks out (the window looks up at
  the disc, which is drawn from in here). The city's drawing memory is freed up there and loaded
  again before the lift goes down ("The city's memory", below); its tables are fixed data and stay.
  The watchdogs hold where they were, and carry on when you go back down.
- **The way down.** By the hatch, a button on a post. Stand on the pad and it pulses (no prompt:
  "No prompts", below); A takes the lift back down. A and C are free on foot (walker.h), so A is
  "use" in the room.
- **The panel zone.** A strip of floor in front of the panel. Step onto it and you're **at the
  panel**: walking stops, the view settles square on to the panel, and the d-pad moves a cursor
  between its controls instead. **B** steps back from it, walking again. The puzzle's state is
  kept, however you leave it: back from the panel, down in the lift, caught in the city.

## The panel

Seen square on, in four parts round the window. The cursor (a bright frame) moves with the d-pad
between controls, left to right and row to row. What each kind of control takes:

| Kind | Press | What it does |
|---|---|---|
| Switch | A | flips (on / off), with a clack |
| Button | A | pushes once |
| Hold button | A held | acts while it's held, a gauge filling |
| Slider | L / R | steps down / up, one notch a press |
| Dial | L / R | turns a notch each way |

Everything answers: a lamp for every switch, needles that swing (with a little overshoot), a
gauge that fills, a click on every press, a buzz and a red lamp for a wrong one. Nothing is
silent, nothing's a dead press.

### The window (the middle)

Looks up at the disc's underside, spinning, through the pickup's lens. It shows, live:

- the **beam's spot** on the disc: a blur when out of focus, a sharp dot when focused, a flare if
  the power's too high;
- the **track** under it: the spiral's grooves, sliding past at the disc's speed;
- **sectors** going by: a ring of segments round the spot, green as each is read, red as one
  fails, grey when the speed's wrong (they smear);
- the **scratch**: a dark arc across part of the disc; sectors under it fail;
- each **file**, once found, lit along its stretch of the spiral.

### The readout (over the window)

A display built into the panel over the window (not text over the screen: "No prompts", below):
the address under the pickup (MSF, and the track), what's being read, and the TOC once it's been
read. The puzzle gives it as data (`cd_puzzle_toc_entry`); how it's drawn is for slice 4.

### The four parts

1. **Power** (left): the laser's two capacitors, **C1** and **C2** (each a display: its charge out
   of its size; and over them the laser's: C2's out of the power it needs, "The power displays",
   below). A
   button each to **charge** it full from the mains, one each to **dump** it, and two to
   **pour** one into the other (until the one's empty or the other's full). The laser fires from
   C2, and only at **exactly** the read power: below it, the spot's dim and nothing reads; above
   it, the spot flares in the window, an alarm, and C2 dumps itself (forgiving: no damage, try
   again). Tested when a read runs (the focus lock's hold done), not all the time: if C2 dumped
   itself whenever it was over the power, the power couldn't be reached (slice 3, below). The
   water jug problem, as it really is: two capacitors and a target.
2. **Focus** (right, top): a **focus dial**, and its S-curve meter (a needle that crosses zero at
   focus). The window's spot sharpens as it nears. The disc wobbles a little as it spins: once a
   file's being read, focus has to be **held** (a hold button: "focus lock") while the read runs.
3. **Seek** (bottom): the **sled slider** (eight zones, middle to edge), the **tracking jog**
   (a dial: one track a notch, with a track counter), and the **spindle dial** (the spin speed).
   Each zone needs its own speed (CLV: faster in the middle). The panel's plate shows the zones'
   MSF ranges; the speeds aren't on it: the window shows them (sectors smear when it's wrong, and
   tick past steadily when it's right).
4. **Error correction** (right, bottom): a **parity grid**, 4 x 4 lamps. A sector under the
   scratch reads with errors: its grid lights wrong. Pressing a lamp flips it and its row and
   column (CIRC's crossed parity, as a Lights Out): put the grid back to all dark and the sector's
   repaired. Each damaged sector has its own pattern.

## The puzzle, layer by layer

Resident Evil's shape: a locked goal, and each thing you solve opens the next, using what the
room has already taught you. Nothing's a guess: every answer is on the panel or in the window.

1. **Power the laser.** The panel's dark but for the power section. C1 and C2 of capacities the
   solver picks (not the textbook 3 and 5), the read power between them. Solved: the laser's on,
   the window lights.
2. **Focus.** The spot's a blur; the S-curve shows which way. Solved: the track shows in the window.
3. **Read the TOC.** Sled to zone 0 (the lead-in), spindle to the middle's speed (the window says
   when it's right). The readout fills with the TOC: three files, an address each. One entry's
   under the scratch: it reads as garbage until its sector's repaired on the parity grid.
4. **Find the three files.** For each: its MSF from the TOC, its zone from the plate, the track
   by the jog (the counter), the speed for that zone, focus held while it reads. Each loads a
   district of the city (a lamp on the panel, and the city's gate opens below).
5. **The twists** (so the last files aren't the first one again):
   - ~~Reading the second file drains C2, and the outer zones read at a different power: a second
     jug.~~ Taken out on 2026-11-26: the power buttons go dark once the laser's on ("One power",
     at the end). B still lists C.
   - The third file runs under the scratch: two of its sectors need the parity grid mid-read.
     (As built: the read stops at each, and goes on when the lock's held again: slice 3)

The **solver** (a breadth-first search over the puzzle's states, in the unit tests) proves it can
be solved, gives the fewest presses for each layer, and that no state's a dead end. **The 20
minutes can't be tested:** only playing it gives that. The layers are sized so the shortest
solution is long, and the thinking between presses longer.

## Bit, the helper (decided)

The user, 2026-11-28, superseding the first take below: "The bit is like the bit orb in Tron. It has
a persona, you can turn it on or off, but its independent. He may help randomly, by saying yes or no
based on the what the selector is on. When it says yes or no, it must do it woth variances - with a
stutter, multiple times in quick succession, pauses for dramatic effect. It can fly around in the 3D
space. Its body morphs quickly as it talks."

- **Not asked: independent.** The panel's BIT switch turns it on or off.
- **A companion, by you** (2026-11-28, the user: "it should be like a parrot or companion. Have it
  subtlety move in the bottom middle right corner of the player's view"): it rides low and right of
  the middle of your view, drifting a little round that spot, leaning in as it talks, a few frames
  behind when you turn. It first flew about the room and over to each control it talked about: too
  much moving.
- **When it talks** (the user: "It should react anywhere from .2 second to 2 seconds or not at all
  for any given control move"): each move at the panel (the cursor to another control, or a
  control worked) gets an answer 0.2 to 2 s later, about the control you're on then, or, one time
  in four, nothing. Another move while it waits starts the wait again; moving off while it talks
  fizzles it. It first waited 6 to 14 s between words.
- **"YES!"** (the user: "Once a player has solved a subsection of the puzzle, it should say
  'YES!'"): the laser on, the TOC read, the grid put out, each file read: a "YES!" a tenth of a
  second later, every time, cutting off whatever it was saying.
- **Always true.** Yes means "touching this now gets you nearer" (`cd_bit_yes`): the jugs' fewest
  presses, the grid's one answer, then the read to make (focus, sled, jog and spindle, the lock).
  Checked again before every word: moved off, or done already, it fizzles instead.
- **Its own way each time**: plainly; a stutter (cut-off starts, then the word); two to four quick
  repeats; after its longest waits, the word drawn out, for effect. Its pitch starts on one of two notes and steps up
  with each word, so it never ends lower than it began.
- **Its body morphs**: a slowly turning blue crystal at rest; a word snaps it into a tall green
  spike (yes) or a flat red-orange slab that shakes (no) and back. The idea's from the film; its
  shapes and colours are the game's own.
- **Its voice**: the words "yes" and "no", spoken (2026-11-28; the user: "i wanted an actual 'yes'
  and 'no' sounds", "its a bit after all. slow voices won't work"). A free speech engine's voice
  (Flite's slt), said quick, 3 semitones lower (neither a man's nor a woman's), ring-modulated at
  220 Hz (metallic), kept at 8000 samples a second and 8 bits for grit: ~2-3 KB a word
  (`scripts/make_bit_voice.sh`). A stutter's start is the word's first 80 ms ("y-", "n-"); a quick
  repeat cuts the last word off ("ye-ye-yes"). Its "YES!" is the same voice said with an
  exclamation, 2 semitones higher. A fizz when it fizzles; a rising three-note chirp wake when
  switched on. The first voice, glassy FM chirps ("bi-DIP", "nuh-uh"), was replaced.

The first take (2026-11-25, now replaced): asked with C, it answered yes or no by voice, a bounce or
a shake, and a colour for a player with the sound off. Before that, two proposals: a 1 / 0 digit
that sometimes flips by a stray charge, and a commentator dropping hints.

## Built in slices

1. **The room, the lift, the unload, the way down** (pure C first: the room's floor, the arrival,
   the panel zone, the button, with unit tests; then drawn). A "Jump to" place for it, and a bench
   view.
2. **At the panel**: the stance, the cursor, the controls answering (lamps, needles, sounds).
3. **The puzzle's logic**: pure C, with the solver test.
4. **The window**: the disc, the spot, the sectors, the scratch; and the readout over it.
5. **Bit.**
6. **A film that plays the whole solution**: the end-to-end test. (Built 2026-11-29, with what
   solving it does: below, "Slice 6")

## Built

**Slice 1 (2026-11-25): the room, the lift, the unload, the way down.**

- `game/cd_room.h` (pure C, `tests/test_cd_room.c`): the room placed by the hub's measures, 500 by
  900, its floor the pickup's underside (CITY_PICKUP_BOTTOM), the pad 250 from the hatch's end, the
  desk along the panel's end (200 tall to the walker, so a run doesn't vault onto it), the panel's
  zone in front of it. Tests: you come up on the pad at the hatch's end; walking on, facing the
  panel, you reach the zone and stop at the desk; every way for 600 frames, you never leave the
  room or fall.
- `game/lift.h`: the lift now waits at the top (LIFT_HELD) until it's sent down
  (`lift_send_down`), and you're free up there; it no longer holds 4 s and comes back by itself.
  It stops level with the pickup's underside (CITY_LIFT_TOP), not 110 under it. Tests changed to
  match, and one that it's only sent down from the top.
- `input.c`: at the top you're in the room (`cd_room_enter`): what you stand on is the room's,
  nothing of the city's is there to lock onto, and the watchdogs hold. Stood on the pad, A sends
  the lift down (`cd_room_leave`: the city's area, targets and watchdogs back). The checkpoint's
  still the pad below. The pause menu's "Jump to" has "CD room" last (up already, facing the panel).
- `main.c`, `level.c` (`level_cd_room_draw`): the room drawn in place of the city's floor, boxes,
  towers, pyramid, sky and watchdogs, from the moment your eye rises past the hatch (the pad drawn
  where the lift has it, in its shaft) until it sinks below it going down. "A: down" on the pad.
  The window's dark glass for now, the panel bare.
- **What's unloaded was what's drawn and updated:** nothing was freed in memory at first (since
  2026-11-25 the city's drawing memory is: see "The city's memory" below). In the room: 60 fps,
  cpu 24-57%.
- Films: `cd_room.steps` (Jump to, to the panel, back to the pad, A, down into the city),
  `cd_room_ride.steps` (the ride up, through the hatch).

**The light (2026-11-25).** The user: "Can we have a lighting effect in this area, given its small
enclosure. The light bulbs should flicker on with a fluorescent tube sound. Use latest cheapest
lighting effects that are possible with saturn hardware."

- **Two strip lights** hung under the ceiling, across the room: one over the panel's zone, one over
  the pad. Dark as you rise into the room; as the lift stops (or Jump to puts you there) they
  flicker on, the pad's first (from 0.57 s, held at 1.2 s), then the panel's (from 1.57 s, held at
  2.4 s), each striking and going out a few times; never two strikes on one frame. The same every arrival: a fixed script per tube, not random
  (`game/tube_light.h`, `tests/test_tube_light.c`). Once on, the tube over the pad is a little
  tired, a short dip every 9 s; the panel's never moves (you think there).
- **How it's lit, the cheapest way there is:** the room's cut in two bays, and each bay's ceiling,
  walls and floor take their flat colour from their own tube's level, mixed from a dark colour to a
  lit one (`jo_color_mix`). The mesh is rebuilt every frame anyway, so the light costs one colour per
  surface per frame and a few faces where the bays meet: nothing for VDP1. Not Gouraud (VDP1 time per
  pixel on faces this big and near: SKILLS.md), not VDP2's colour offset (it dims the text too, and
  the watchdog's seen glow uses it), not jo's point lights (`light.h`: a static mesh, lit once per
  corner; this one's cut to the view each frame). What gives off light, the tubes and the orange
  button, isn't lit: it reads in the dark.
- **The sound** (`scripts/make_sounds.py`): TINK.PCM for each strike, the starter's tink, a burst of
  the arc's 120 Hz buzz and a faint glass ring, the panel's tube's played 2 semitones lower. Once
  they hold: silence. A steady hum loop (120 Hz and its harmonics) played while they were on, and
  came out (the user: "Very annoying ... once the lights flicker, stop the sound all together").
- In the room: 60 fps, VDP1 "over" 0, as before. Film: `cd_room_lights.steps` (shots of the
  flicker, a look up at a tube, the sound recorded).
- **The glow** (the user: "Try the glow!"): jo's glows (`glow.h`), a soft halo round each tube. jo
  draws them on a VDP2 layer of its own (NBG2) over the 3D picture, its colour added: no VDP1 time.
  A `JO_3D_GLOW_RECT` per tube, as wide as the tube looks from where you are, its intensity the
  tube's level (so it flickers with it), faded out as a tube nears the camera's plane (the one over
  the pad, stood under it, was a huge rectangle). `level_cd_room_glows`.
  - The layer reads VDP2's bank B0, where the city's floor (RBG0) is, so jo hides the floor while
    it's on. main.c turns the glows off every frame you're not up there, before anything's drawn: the
    floor's back as you sink below the hatch (`cd_room.steps`, shots of the city as before).
  - jo's glow sizes are in the matrix's units, not the world's: our world matrix is at 1/4
    (`VIEW_WORLD_SCALE`), so they're shrunk by 4. At first each was 4 times too big, a band of light
    across the screen (BACKLOG U-7, for jo).
  - Memory: linking jo's glow module in (26 KB) took the program past the stack. The room's own
    static arrays (31 KB) went: its mesh is in the heap now ("The city's memory", below).
  - jo builds the glows' cells in VDP2's memory the first time they're on: a late frame as you rose
    through the hatch. Built once as the city loads now (`level_cd_room_glows_prepare`), on and off
    again: none late through the ride (`cd_room_ride.steps`).
  - The sounds: jo keeps a PCM it loads in its Work RAM heap, so the game's 223 KB of them sat in
    the heap the meshes are taken from. Now each is moved to the sound RAM (`jo_audio_make_resident`,
    sound.c's `load_resident`) and the Work RAM copy freed. They all still play (`engine_sound.steps`).
  - In the room still 60 fps, cpu 42-45%. Bench as before: hub q0 24 late, and "start back" (13) and
    "mirror up" (19) failing as they did before today (BACKLOG: the corridor's views).

**Slice 2 (2026-11-25): at the panel.** The user: "Try the glow! Then go to slice 2".

- **The stance** (`input.c`, `game/cd_room.h`): step onto the strip in front of the desk and you're
  at the panel. Walking stops; you're eased (a quarter of the way a frame, `cd_room_settle`) to
  where you stand, 330 from the wall (`CD_ROOM_STAND`: from there the whole 500-wide wall fits the
  screen; the view on foot is ~81 degrees, not 90), square on, the head lifted 8 degrees. The pad
  works the panel: the d-pad moves the cursor, A presses, holds or flips, L / R turn a dial or slide
  the sled. **B steps back**: you're behind the strip then, so you walk again; it takes you only
  once you've been off it. Off in the bench build. The panel's state is kept however you leave.
- **The panel** (`game/cd_panel.h`, `tests/test_cd_panel.c`): 31 controls in four parts and a row,
  as the design has them: power (C1, C2 meters; charge, dump and pour buttons), focus (the dial, the
  S-curve meter, the focus lock, a hold button), the 4 x 4 parity grid, and under the window the
  seek row (the sled, 8 zones; the tracking jog; the spindle) and bit's switch. They mean nothing
  yet: each press gives one event (pressed, flipped, notched, denied at an end stop, a hold
  started, done or dropped, the cursor moved or stuck, stepped back), and the puzzle (slice 3) will
  read them. One a step, in the order B, the d-pad, A, then L / R (tested).
- **The cursor** goes to the nearest control the way you press, within 45 degrees of it, aside
  counted four times (tried against the layout in Python first): every control reaches every other
  (tested), the parity grid moves as a grid, and up from the top left stays put.
- **Answering**: needles (the dials', the meters') swing to their value on a spring, overshooting
  by about a sixth and settled in a third of a second (the sums tuned, and tested both ways); a
  pushed button flashes orange; a lamp lights cyan; bit's switch throws its lever and lights green;
  the focus lock's gauge fills across it over a second; the cursor's frame pulses orange to white.
  The readout (two text rows at the foot) says what the cursor's on, its value, and what the pad
  does to it, written only when it changes.
- **Sound** (`make_sounds.py`: CLICK.PCM, BUZZ.PCM): one click, pitched for each event (the cursor's
  tick high and quiet, a switch's clack low, a notch high and short), a buzz at an end stop (at the
  clicks' loudness), and a hold done is the tube's glassy strike, high.
- **Drawn** (`level.c`, `cd_panel_add`): each control a plate of dark glass a little proud of the
  wall, its moving part prouder and chained to it (`JO_3D_SORT_PREVIOUS`), into the room's mesh (the
  city's towers' arrays). Found in the films: the room's `out` runs right to left as you face the
  panel (the first shots were mirrored: controls are placed left to right, `x`, drawn at out = -x);
  from your eye the desk's top was edge on (its controls slivers), so the seek row went onto the
  wall under the window, its bottom raised from 70 to 100.
- **Labels** (2026-11-26; the user: "Can you add labels to the control panel"). Printed on the panel,
  part of the room (not text over the screen):
  - **What's on it.** LASER over the power column, 1 and 2 beside the capacitors' meters, FOCUS over the
    focus column, PARITY under the grid, SLED, TRK, SPN, BIT on the seek row. Each zone's first minute
    sits along the sled, the even zones' over it and the odd ones' under it: 00 18 36 54, then 09 27
    45 63. That's the plate the design asked for, mapping an address's minutes to a zone.
  - **Signs, not words, on the buttons.** + charges, - dumps, and the arrows pour down (C1, the upper
    meter, into C2) or up. The focus lock says LOCK (2026-11-28: its padlock read as an 8; the
    button widened to 52 for the word).
  - **Why so few letters.** At the panel a world unit's about 0.6 of a pixel, so a 5 x 7 letter
    needs 2 units a texel to be read at all: 10 x 14 units. "CHG1" would be 46 wide on a 28-unit
    button.
  - **Made by** `tools/make_labels.py`. One picture (cd/LABELS.TGA), cut into a sprite a label by
    `jo_sprite_add_tga_tileset`; 6 KB of VDP1 RAM, loaded at start-up. The script also writes
    `src/game/cd_panel_labels.h`, the tiles' table, so the order can't drift.
  - **Drawn** (`level.c`, `cd_panel_label`): a textured quad listed from its top left, whole or not at
    all (a cut one would squeeze the letters, or be drawn as a solid block). VDP1 ignores a textured
    quad's colour, so the tube's light dims them through the fog's Gouraud table, twice as steeply
    as the light (the table takes off at most half the brightness). Under a quarter light, none.
    A dead button's sign is dim, as its face is.
  - **Moved for them.** The sled, jog and spindle went up 4 (to 78): under the dials, the desk's
    edge cut the letters' last row. The sled's track is thinner (half height 6) and its knob stands 2
    over it, not 4, so the zones' numbers clear it. BIT goes over its switch, as SPN and BIT side by
    side ran together.
  - **Checked** in `cd_puzzle.steps`, `cd_room_lights.steps` and `cd_room.steps` (the look round, the
    lift down): 60 fps in the room, `vdp1 over 0`. `breach_walk.steps` (round 5) still loads the glass
    with the labels' 16 sprites added before it, with no error. The program is 1.5 KB bigger. The cursor's frame round the grid's bottom row covers part of PARITY while it's
    there: lower, the desk's edge would cut the word.
- Checked: 433,507 unit checks; films `cd_panel.steps` (every kind of control, the sound recorded)
  and `cd_room.steps` (B, back to the pad, down: backing off is ~155 a second, slower than walking).
  60 fps at the panel. No new slow calls but one: `cd_panel_angle`'s table, worked out once on the
  first frame. Memory: 7.8 KB left before the program reaches the stack (the work area moves up in
  8 KB steps): the heap's static size can come down now the sounds have left it, if slice 3 needs it.

**The city's memory (2026-11-25).** The user: "Is the city taking up any RAM while in the CD ROM? If
so, make it unallocated. Load it back in once the button is pressed and wait for it to be loaded
before activating the elevator."

- **What was held:** the city's drawing memory in jo's heap, 106 KB: its meshes, its boxes and
  groups, the glass floor's mesh (`corridor_memory`) and the slave's share of the city
  (`grey_slave_memory`). Up there now it's freed, and the room takes a block of its own, 34 KB
  (its mesh and the panel's): jo's heap use 8% to 3% (the debug line's row 11, `mem`).
- **What isn't freed:** the city's tables (towers, heights, routes: fixed data in the program), the
  game's static arrays, the corridor's small state (the room's placed by it), and the textures in
  VDP1's and VDP2's own memory. Freeing those would mean loading them from the CD again.
- **Going down:** A on the pad calls the lift (`LIFT_CALLED`, game/lift.h: you're held on its pad)
  and starts the load (`level_city_load_step`, a step a frame: the blocks taken and cleared, then
  the boxes worked out). Only once it's done is the lift told (`lift_loaded`) and goes; the HUD says
  "Loading city" meanwhile (three frames: the press, the boxes, then go). Any other way out (a restart, "Jump to")
  loads it at once (`cd_room_leave`).
- **Where it goes back:** jo_malloc's default always takes new memory at the heap's end, so the
  city came back past the room's block, leaving a 112 KB hole. Now the swap is free first, then
  take, first fit (`JO_MALLOC_TRY_REUSE_BLOCK`): each goes into the hole the other left. Measured
  over two trips (`cd_room_memory.steps`): the city first at 0x06088870 / 0x0609A030; after a trip
  up and down 0x060756E0 / 0x06088870, both times (it fills a hole the arena left lower down), all
  in High Work RAM. A Jump out of the room (`cd_room_jump_out.steps`): the same.
- **Cost:** one late frame each way down, the load's, while you stand on the pad at the top.
- While the lift carries you through the hatch (the city still loaded, the room already seen) the
  room borrows the towers' arrays: nothing of the city's drawn those frames.

**No prompts (2026-11-25).** The user: the prompts "mean that its not intuitive. We want to make the
game intuitive as possible, or for the player try out and get used to the design language we are
presenting ... there may be times we want to output text which is fine, but that can be a built-in
display to the room, rather than breaking 4th wall." So the room says it itself:

- "A: down", "Loading city" and the panel's two-row readout (the control's name, its value, "A:
  press   B: step back") are gone. The controls keep their names (`cd_panel.h`) for a display in
  the room, when the puzzle needs text.
- The post's button by the pad: lit orange (live, as in the city), pulsing to white as you stand on
  the pad (press me), flickering while the city loads (busy), then the lift goes.
- At the panel, the cursor's pulsing frame and each control's answer (flash, lamp, needle, click)
  are the language. B steps back, as "back" on a pad.
- Open: stood on the pad facing the panel, the button's behind you (its post). A works without
  seeing it; whether it needs to be in view (the post moved, or a light on the pad) is for play.

**Slice 3 (2026-11-25): the puzzle's logic.** The user: "Yes, slice 3".

- `game/cd_puzzle.h/.c` (pure C, `tests/test_cd_puzzle.c`): what the panel's controls mean. Each
  frame, after the panel's step, it reads the panel's event and answers: the meters (C1, C2, the S
  curve), the parity lamps, which controls work (`cd_panel.live`: a dead one takes the cursor, and a
  press on it buzzes) and what came of it (`result`: sounded, `sound_puzzle`; the window will show it).
  `cd_panel` still knows nothing of the rules.
- **The numbers:** C1 7, C2 11; every zone reads at 9 in C2 (until 2026-11-26 the outer zones 4
  to 7 read at 2: "One power", at the end): 16 presses at the fewest from empty. The focus at the dial's 5 (it starts at 0). The
  spindle's speeds by zone 14, 12, 11, 9, 8, 7, 5, 4 (not in a line: found by watching the window).
  Zones are 9 minutes of the disc each (the plate: 00-08, 09-17 ...), a track a minute from the
  zone's start; the jog's counter goes back to 0 when the sled moves. The TOC at zone 0, track 0,
  lists A at 13:24:51 (zone 1, track 4) and B at 32:07:12 (zone 3, track 5); B lists C at 60:41:30
  (zone 6, track 6).
- **A read** is the focus lock held till its gauge is full. The first wrong thing is what you get:
  over power (a flare, C2 dumped), under (dim), out of focus (blur), the wrong speed (smear), nothing (since 2026-11-26 a flare dumps nothing, and can't happen once powered: "One power", below)
  listed there (blank), else it reads. The drive only finds what's listed: nothing until the TOC is
  read, B not until its entry's repaired, C not until B's read.
- **The decisions taken where the design left it open** (for the user to change):
  - Power's tested at a read, not all the time (the solver showed the other way can't be solved:
    C2 only ever held 0, 3 or 7).
  - The laser's "on" (layer 1) the first time C2 holds 9; it stays on. Before that only the power
    section works: the panel's dark but for it, as the design says.
  - "Two of its sectors need the parity grid mid-read, with focus held": there's one cursor, so
    the hold can't go on while you press lamps. Instead C's read **stops** at each damaged sector
    (the grid lights, the lock goes dead while it waits); repair it and hold the lock again.
  - **B is a directory, and drains both capacitors** (the design said C2). Checking the solver's *(Superseded 2026-11-26: B drains nothing now, one power: "One power", below.)*
    figures: from C2 at 9 with C1 full, dump C1 and pour C2 into it, and C2 holds 2. So with C2
    alone drained, or C listed in the TOC, reading A, then C, then B skipped the second jug (2
    presses). No pair of numbers avoids it (a search over every pair of powers: some state next to
    one is always that near the other). So B lists C (a real disc's directories do) and empties both:
    C's power is 16 presses from empty, as the design meant a second jug to be.
  - The disc's wobble (focus to be held while the read runs) is the hold itself: the lock's held a
    second for every read. No drift of the focus while it's held.
- **The parity grid:** a press flips its lamp's row and column (7 lamps). On a 4 x 4 every pattern
  can be put out, one way only (a search over all 65,536 patterns). The TOC's needs 6 presses, C's
  two 7 and 8. The puzzle owns the grid: the panel's own toggle of a pressed lamp is put back to it.
- **The solver** (the tests): a search over the jugs through the real code (every state can reach
  both powers, so the drain after B is never a dead end), the grid's search, and a planner that plays
  the whole puzzle through the real panel, holds and all: solved in **108 presses** reading A first, 120 *(92 since the second jug went: "One power", below)*
  B first (each layer at its fewest; the cursor's moves not counted). From each of the planner's 10
  stops on the way (and the start), three runs of 1,500 random presses, then the planner: always
  solvable from there, and nothing done is ever undone (the laser's on, the TOC, the files).
- **Seen** (`cd_puzzle.steps`, Mednafen): the dark panel; the solver's 16 presses, C2 at 9 and the
  rest of the panel lights (its buttons' faces, the dials' pointers); the focus dial to 5 (the S
  meter settles at 0); the spindle; the lock held, its gauge filling; the TOC read and the grid lit
  in its pattern, the lock gone dead; the 6 lamps, the grid dark, the lock alive again.
  `cd_panel.steps` now presses mostly dead controls (it's from before the puzzle): this film is the
  one that shows the panel working.
- **Not yet:** the window (slice 4, since built: below) and the display over it: the puzzle's results were only heard
  then (the glassy strike for what worked, a lower buzz for a failed read), so a player can't
  yet tell a blur from a smear. Each file read will open a district's gate below; for now it's only
  counted (`files`). The puzzle's state is kept for the session, not saved.
- Cost: the program's 1.1 KB bigger (~6 KB left before the stack); no slow calls in it (no
  division, no variable shifts: tables).

**Slice 4 (2026-11-26): the window and the readout.** The user: "Start the slice 4".

- `game/cd_window.h` (pure C, `tests/test_cd_window.c`): each frame it turns the puzzle and the
  panel into at most 20 flat rectangles on the glass and four rows of text for the readout; level.c
  only draws them (`cd_window_add`, `cd_window_readout_add`). Stepped every frame up there
  (input.c), not only at the panel: the disc keeps turning.
- **The window: a strip of the disc's underside.** Across is the radius: zone 0 (the lead-in) on
  the left to zone 7 on the right, 36 units a zone. Up the glass is the disc turning: what's on it
  slides down past the pickup. On it:
  - **the scratch**, a dark slanted line across the strip in 4 steps, passing once a turn (at the
    spindle's speed: still while the spindle's at 0);
  - **the beam's spot** at the pickup's zone and track (4 units a track). Its size is the focus: a
    broad blur, smaller each notch nearer, a sharp dot at focus (far off, the S meter reads 0 as at
    focus: the spot tells them apart). Its colour is the power, live: dim under the zone's read
    power, violet-white at it, hot orange over it. None while C2's empty;
  - **focused, the track and its sectors**: marks along the track that tick down steadily at the
    right spindle speed. Off it they smear (longer the further off) and drift: faster when too
    fast, slower and then backwards when too slow, so they say which way to turn the dial;
  - **while the lock's held**, each mark past the spot takes the colour of what the read will give
    (`cd_puzzle_check`): green read, red and green at a damaged sector (the TOC's first read, C's
    stops), red over power, pale nothing there, grey nothing read (dim, smeared). After a read, all
    of them for 0.75 s, A held or not. A flare blows the spot up, flickering, for as long;
  - **each file once it's read** (and the TOC): its track lit orange along the strip.
- **The readout**, over the window: four rows in the panel's 5 x 7 letters. The pickup's address
  in orange (`> 13:--:--`: the zone's first minute plus the track; dashes off the zone's 9 tracks,
  as the plate's minutes only hold within a zone), then each file the drive knows of as it reads
  now: A and B once the TOC's read (`B 88:88:88` in red until its entry's repaired), C once B's
  read. A lamp left of each, green once that file's read. Dark until the laser's on. Its own
  light: not dimmed with the tube.
- **Decisions taken where the design left it open** (for the user to change):
  - A strip across the radius, not a round lens view with a ring of sectors round the spot: the
    zones read left to right as the sled's notches do (though they don't line up with them: the
    strip's 288 wide, the sled 144), and the sectors run along the track, where they are on a disc.
  - "Tick past steadily when it's right": the marks move at a steady pace at the right speed; wrong,
    faster or backwards, and smeared. (Standing still at the right speed, a strobe's way, was the
    other way to read it.)
  - The spot shows the power live, as you pour. The outer zones' power (2) is found by looking, as
    "nothing's a guess" asks. And a read over power shows red from the first mark: let go before the
    gauge is full and nothing's dumped. Forgiving, as the flare is.
  - A file's track lights once it's **read**, not once it's listed: lit on listing, the strip would
    hand over each file's zone and track, skipping the plate's minutes and the jog's counting.
  - The scratch is drawn across every zone; only the sectors the puzzle damages fail (the TOC's B
    entry, C's two). A real scratch crosses every track too; the files' sectors at that angle fail.
  - No zone ticks on the glass (they were there at first: the wall's edge hid most of them, and each
    rectangle costs): the sled's numbers and the readout's minute name the zones.
- **Drawn**: the rectangles chained straight after the glass (`JO_3D_SORT_PREVIOUS`, one plane:
  sorted by their own depths they'd flicker), only if the glass itself was added. The glass is a
  lit navy once the laser's on. **Cheap**: the glass is tested against the view once; inside the
  guard band its rectangles go to VDP1 as they are (each corner a multiply and an add along the
  glass, no test, no cut: VDP1 clips to the screen); only past it is each tested and cut. The
  readout is **one textured quad**: its picture (88 x 40 texels: plate, letters, lamps) is drawn by
  the program from the letters' bits (`make_labels.py` writes `CD_PANEL_GLYPH_BITS`) only when its
  text changes, in the room's memory, and copied into its sprite (`jo_sprite_replace`).
- **The cost, and how it came down** (`cd_window_cpu.steps`: the puzzle's route with the debug text
  on, 2.5 s before each shot; against the same film with the window not drawn, 79% at the panel):
  first, each rectangle tested and cut on its own and the readout a quad a character (40): 93%
  dark, 117% with the readout full, 51 fps. Then the glass tested once and the readout one picture:
  88-91%, 60 fps. Then the ticks out and the scratch in 4 steps, not 8: **81-86%, peaks 89-95%, 60
  fps**. One late frame more than without it over the whole film.
- **Found in the films** (`cd_window.steps`): zone 0's spot, track and sectors at the glass's very
  left edge were behind the window's reveal from where you stand (it hides ~10 units of the edge):
  the strip now stops 16 short of each side. Found by the advisor, fixed and tested: the last
  file's read (SOLVED) wasn't held on the sectors; and with A still down after a read, the window
  checked again the state the read had just changed (the TOC's first read would show all green).
- **Memory:** the room's arrays counted every face as cut into FRUSTUM_POLY_MAX's 20 corners; the
  room's are only cut by the screen's 5 planes, 9 corners at most. With the window's 20 rectangles
  (counted as cut) and the readout's picture (7 KB) in it, the room's block is 29 KB (was 34). The
  program had 4 KB left before its work area stepped into the stack: jo's static heap is 16 KB
  smaller (336 KB; jo gives the high RAM left free to its heap anyway), and there's 15 KB left now
  (`_end` 0x060D842C; the work area's last step that fits starts at 0x060DC000). The program grew
  5.4 KB.
- **Checked:** 852,683 unit checks (the puzzle's tests now also check that `cd_puzzle_check` gives
  what every read the solver and the random play make gives). Films: `cd_window.steps` (the
  puzzle's route: the spot blurred and sharpening, the smear, the steady marks, a read red and
  green, the readout with B's garbage in red and then B's address; stepped back, the window from
  either side and from further off), `cd_window_cpu.steps`, `cd_room.steps` (the look round, the
  lift down, on the final build: 60 fps, `vdp1 over 0`, one late frame at the city's load as before, the
  city back at 0x060772E0 in High Work RAM), `breach_walk.steps` at round 5 (the glass's mid-game load: no
  error; the city's memory still in High Work RAM). jo's sprites: 64 (of 255; 59% of their
  memory), on the debug screen's row 10 now (`spr`). Bench as before: "start back" 14 late (13),
  "mirror up" 19, hub q0 24 (known); the rest 0. No new warnings, no slow calls.
- **Not yet:** a file read opens nothing in the city (only counted). Seen only in the unit tests:
  the flare, the outer zones' reads, the last file's. Not tried on a console. *(The outer zones' second power is gone: "One power", below.)*

**The power displays (2026-11-26).** The user, playing it: "The dials for C1 and C2 are not
labelled with numbers, so its almost impossible to tell what measures they are showing ... There
also needs to be clue on the power that its expecting 9 ... a n / 9 label ... the number in C2".

- **Numbers, not needles.** C1's and C2's meters are now displays: the charge out of the size
  (` 3/7`, ` 9/11`). A needle on a plate 26 pixels wide couldn't tell 4 from 5, and its 0 was the
  middle of the scale (the meters' range is -16 to 16): empty read as half full. The jug puzzle's
  all exact amounts: the numbers are the puzzle's own.
- **The laser's display**, under LASER, over C1's: C2's charge out of the power the laser reads at
  (` 0/9`). Dim under it, orange over it (as the spot), green at it. Its own number, not C2's
  denominator: C2's display says what it *holds* (11), the laser's what it *needs* (9). One number
  meaning both would read as "C2 holds 9", and then the jugs can't be worked out.
- **Which power.** Till the laser's on, the first (9): that's what turns it on, wherever the sled
  is. After, the power of the sled's zone: the outer zones' 2 is shown too. The window's spot *(Superseded: one power now, the display stays at 9: "One power", below.)*
  showed it already (dim, white, hot: "found by looking"); now the numbers say it outright. An
  instrument that says 9 at the edge would lie. If the second jug should be found, not read, the
  laser's display can stay at 9 once it's on, or go dark.
- **Built**: `cd_window` gives the three texts and the laser's colour (pure C, tested:
  `the_power_displays_say_how_much`); level.c draws each as one textured quad, its picture drawn
  from the glyph bits when its text changes (`cd_power_add`, the readout's way), lit from the start
  and never dimmed. A `/` glyph (`make_labels.py`), its strokes joined row to row: a one-texel
  diagonal broke up on screen. The meters' plates are 64 units wide now (`11/11`), LASER moved up
  over the laser's display. 3 more sprites (67 of 255); the program 1.3 KB bigger (14 KB to the
  stack). At the panel the same as before: 80-85% of a frame, peaks 88-95%, 60 fps
  (`cd_window_cpu.steps`): two plates and two needles out, three quads in.
- **Checked**: `cd_power.steps` (as you arrive ` 0/9`, C2 full `11/9` orange, half way ` 8/9`,
  the 16th press ` 9/9` green). Not tried on a console.

**After power-on (2026-11-26).** The user, playing it: "There is flight debug text which cannot be
removed once the power is turned on ... It is unclear after power is enabled what goal the player
is trying to reach with the pink / orange ball."

- **The "debug text" was the readout.** It lights with the laser, at the top of the screen where
  the debug lines are printed (over them, with those on), and said `> 00:--:--`: nothing told it
  apart from them. (Taken to be the readout: no other text comes on with the laser. Asked back.)
- **The readout's first row says what stops a read**, in the drive's own words, until it can read:
  `NO LASER` (C2 empty), `FOCUS ERR` (the dial off focus), `SPIN ERR` (the spindle wrong for the
  sled's zone); then the pickup's address as before. That's the next goal after power-on (focus),
  and after it (the speed), and again at each new zone, on the drive's display, not a prompt: a
  real drive's display says the same. 10 letters more in the readout's glyphs (`make_labels.py`).
- **The spot kept whole**: out of focus at zone 0 its blur hung over the strip's edge and was cut
  to a pink block, its size (the focus) half hidden. Now its middle's moved in so the blur stays on
  the glass, and comes back onto its track as it sharpens.
- **The colon** two rows apart: one apart, it read as `!` (VDP1 doubles some rows as it stretches
  the picture; the top row's still a little tall).
- Checked: `tests/test_cd_window.c` (`the_readout_says_what_stops_a_read`,
  `the_blurred_spot_stays_on_the_strip`), `cd_window.steps` (`FOCUS ERR` at power-on and blurred,
  `SPIN ERR` focused, the address at the right speed). The other way, not taken: a lamp or a tone
  for each, or leaving it to bit (slice 5).

**The tubes' glow, one disc (2026-11-26, later).** The user: "The light bulb glows have a absence
box around them which conflicts with the outer glows". It was jo's overlap rule, not the turning:
where two glows overlap jo adds their light only in the middle half of each disc, elsewhere the
brighter one's cells are drawn over the dimmer's (8 pixel cells: a straight edge through the halo).
With one disc each (`CD_ROOM_GLOW_SPOTS` 1, as wide as the tube is long) nothing overlaps: no edge
(`cd_glow.steps`), cheaper (looking up 84%, peaks 95%, was 87% and 102%), and round, so right at any
angle, though it's a halo round the tube's middle, not a bar along it. A glow that turns with the
tube needs jo (docs/BACKLOG.md, "jo's glows"): not built.

**The sign (2026-11-26).** The user: "Its not clear to the user that they are dealing with the CD
ROM. Is it possible to write CD on the left side of the wall in big letters and ROM on the other
side?" On the end wall you face, over the panel: CD over the power column, ROM over the focus
column, block letters 50 tall (270 to 320 up: under the top of the screen from where you stand at
the panel), painted in the labels' ink and lit by the panel's tube. Each word is a tiny texture
(a texel a cell of its letters) stretched over one quad (`cd_room_sign`). First built as 21 flat
quads, a stroke each: looking up at a bare corner went from 86% of a frame to 100%, peaks 121%,
frames late, each face placed and cut on its own (SKILLS.md). The D is 4 cells wide: at 3, its
corners cut, it read as an O from the pad.

Then moved (same day). The user: "The text cd rom I wanted in big letter on the left wall and the
right wall of the room split, not on the front wall." CD on the left side wall, ROM on the right,
each centred in the panel's bay (430 across) and still lit by its tube; cells 26 along and 28 up,
70 to 210 over the floor (160 tall, CD 208 long, ROM 338). At 110 to 270 their tops were cut off
square on from the room's middle (`cd_sign.steps`). From the pad both are in view, ahead either
side. Drawn whole or not at all, as before: right up against its wall a word can vanish.

**The manual (2026-11-26).** The user: "Its not clear what to do once you can get the first track
numbers showing. Games these days usually present a manual that can be picked up and viewed in
game. Provide a manual clipboard on the floor, and allow use player to pick it up to learn about
how CD ROM lasers work - which conceptually tells the player what they need to know."

- **Where:** a clipboard on the floor between the pad and the panel, to the left of the way
  (`CD_ROOM_MANUAL_OUT`, `_ACROSS`): you see it as you step off the lift. Its clip is the post
  button's orange and pulses to white while it's in your reach, as the button does on the pad: the
  room's one way of saying "A does something here" (no prompts).
- **Picking it up:** facing it (60 degrees either side) within 120 along the floor, A. 120 is far
  for a hand, but nearer than ~90 a thing on the floor is under the view's foot: at 72 its clip was
  never seen pulse. Held, you stand still reading; A, right or R turns on, left or L back, B puts it
  down (as B steps back from the panel), and A on the last page puts it down too. It opens where you
  left it.
- **What it says** (`game/cd_manual.c`, four pages): a read needs four things (power, focus, speed,
  place) and the display over the window says which is missing; focus, with the S curve drawn (up
  short, down past, 0 at focus and 0 far off: trust the spot); speed (a CD spins faster near its
  middle, so each zone has its own; the marks smear or tick steadily) and place (MM:SS:FF, 9
  minutes a zone, the sled's numbers, the jog counting on; an example that isn't a real file's);
  reading (hold the lock, the TOC at zone 0 track 0, the drive only finds what a list names) and
  damaged sectors (a press flips a lamp's row and column, put them all out). The idea, never the
  dials' values.
- **Drawn:** the page held up over the view, a texel a pixel (240 x 208), a 16 colour texture drawn
  by the program from the text and the panel's letters (now the whole alphabet:
  `tools/font5x7.py`), a part a frame over 3 frames then put into VDP1's memory: at once it was
  a frame late at every turn. A sprite of its own only while it's held. Over everything at the
  HUD's depth (3): at 100 the room's faces were sorted over it.
- **Checked:** `tests/test_cd_manual.c` (reach, the presses, every line fits and every character
  has a glyph, each page draws), `cd_manual.steps` (seen from the pad, its clip pulsing in reach,
  each page, put down, no frame late for the pickup or the turns). The program is ~7.5 KB bigger
  (`_end` 0x060DAA0C, 5.6 KB under the stack's limit).

**The manual as a blueprint (2026-11-28).** The user: "The clipboard should be fewer texts, read a
bit more like a ACME blueprint, that provides some idea of what's needed to get laser up and running
again." Four sheets, white line drawings on blueprint blue with a grid, two to six short lines each,
amber for what matters (the cartoon blueprint's look; no brand of anyone's):

1. **Laser power**: C1 (7) and C2 (11) drawn as scales, a tick a unit; charge in at the top, dump out
   at the foot, pour between them; C2's 9 marked "9:FIRE" and wired to the laser, its beam up to the
   disc. "C2 AT 9 FIRES THE LASER." and the buttons' legend.
2. **Focus**: the S meter against the dial (the drawing the card had), three lines.
3. **Speed and place**: the 8 zones, middle to edge, zone 2 lit; fast inside, slow out; an address
   worked: 20:00:00 = zone 2, + 2.
4. **Read**: hold the lock; the TOC first; a damaged sector's grid, one press, its row and column lit.

The drawings are data (lines, boxes, frames and scales, labels: `cd_manual.c`), one routine for
all four: smaller in the program than the card's text was (with the disc's red sectors, below, in
the same build: `_end` 0x060DBB8C to 0x060DBA6C, 288 bytes down).

**The disc, broken till it's mended (2026-11-28).** The user: "Can this disc on the landmark show
red sectors, maybe flashing, to show that its not working quite right. - then when the puzzle is
solved, it can show as it does now." Three of its 8 sectors (1, 4, 6) flash between a bright and a
dark red, 16 frames each, until the puzzle's solved (`level_cd_mended`, from `foot_cd_solved`); the
mirror's copy of the disc too. A colour a sector: no polygon more (`cd_disc.steps` from the lift;
`arena_disc.steps`: from the race's start the disc's mostly over the view, a sliver of red at the
horizon on a turn). The mended look is the old colours' path, not filmed after a whole solve (no
film solves it yet). In game, the manual's sheets drawn and turned with no frame late
(`cd_manual.steps`, its walk lengthened: it had stopped on the lift's pad). Its line routine
hung on the first arrowheads (a step's second test read the error its first had just changed: fixed,
SKILLS.md). Previews: the tests write `tests/build/manual_N.ppm`.

**The tubes' glow (2026-11-26).** The user: "The rectangle glow on the light bulbs do not orient
correctly when turned at an angle looking up". jo's glows are VDP2 cells: a `JO_3D_GLOW_RECT` is
always square to the screen, so a tube seen on a slant ran across its rectangle. Now each tube's 3
soft discs (`JO_3D_GLOW_DISC`, 80 units, 100 apart) along it, each placed at its own point: the
light follows the tube at any angle (`cd_glow.steps`, before and after). 4 smaller discs looked like
beads. The cost is jo adding their light where they meet: looking up at the tubes 88% of a frame,
peaks 96% (was 82%, 93%); at the panel the same as before (80-85%, `cd_window_cpu.steps`); 60 fps;
the ride up through the hatch no late frame more (`cd_room_ride.steps`).

**One power, the buttons dark after (2026-11-26).** The user: "The water juggle buttons on the left
side should disable when power is on and not now part of the next section of the puzzle."

- **The power buttons go dark when the laser comes on**, as the rest of the panel was before it:
  the cursor still goes onto them, a press buzzes, nothing moves. C2 stays at 9 for good, and the
  laser's display at ` 9/9`.
- **So the second jug's gone**: it needed the buttons after power-on (the outer zones read at 2,
  and B's read drained both capacitors to start it from empty). Every zone reads at 9 now, B drains
  nothing, and a read over power no longer dumps C2 (with the buttons dark, that was a dead end;
  over or under can't happen once powered anyway). The jug puzzle's played once, at the start.
  This also settles the open question of whether the laser's display follows the sled's zone.
- **Checked**: the solver (`tests/test_cd_puzzle.c`): solvable from every stop with random play
  between; 92 presses reading A first (was 108, the second jug's 16 gone); `powered_the_jugs_go_dark`.

**Holding a dial (2026-11-26).** The user: "the track and spin buttons should be able to be pressed
and held to slowly increment". L or R held on any slider or dial (the sled, focus, jog, spindle:
the same hand on each): one notch when pressed, a third of a second's wait (a tap's still one
notch), then 12 notches a second until it's let go. Held into an end stop it stops there without a
buzz each repeat (the press that met it buzzed). `CD_PANEL_REPEAT_WAIT`, `CD_PANEL_REPEAT_EVERY`;
`held_notches_repeat` in `tests/test_cd_panel.c`.

**Slice 5: bit (2026-11-28).** As decided above ("Bit, the helper"). What's where:

- `game/cd_bit.h` (pure C, `tests/test_cd_bit.c`): what's a yes, its flight in a box in front of
  the panel (a damped spring), when it talks, its four ways of saying it, the fizzle, and its pitch
  (one of two notes to start, a step up each word). Tested: every word true when it's said, all
  four ways turn up, it never talks over a moving cursor, the pitch never falls, the same seed flies
  the same, and following only its yeses solves the puzzle (92 presses).
- `cd_bit_draw.c`: one 8-corner mesh, its corners blended each frame between three shapes.
- `sound.c`: BITYES, BITNO (spoken, 8-bit, `make_bit_voice.sh`: 4.8 KB), BITFIZ, BITON
  (`make_sounds.py`) in the sound RAM; a stutter's start is the word cut short (a copy of its
  `jo_sound` with a shorter length); a word's pitch is set just before it plays, from four rates up
  a major chord (8000 to 11986); the last word's stopped before the next plays.
- **The lights, at the same time**: the panel's tube strikes a tone higher than the hatch's (it was
  a tone lower). The hatch's flashes first, so the run now steps up at the end. The user: "ending
  flats make it feel uneasy".
- **The cost**: at the panel, with its voice, 79% of a frame, peaks 87% (78%, 86% with bit off),
  60 fps, no late frame more; the bench as before. Program
  space: `_end` 0x060DBBDC, ~1.1 KB under the limit, with bit's two files compiled for size.
- **Reworked the same day** (the companion, its timing, "YES!": above): `cd_bit_step` reads the
  panel's event and the puzzle's result; its place is in the view's measures and `cd_bit_draw.c`
  puts it by the camera (`level_camera`); BITYAY.PCM (3 KB). Tested: answers 0.2 to 2 s after a move
  (11 to 117 frames seen), about one move in four let go, a move while it waits never gets a word in,
  one "YES!" for every part solved in a whole play-through. At the panel: 84% of a frame, peaks 92%
  (82%, 90% with bit off), 60 fps, no late frame more (`cd_bit_cpu.steps`; this run was a few
  points over the last throughout, bit off too: the spread between runs; "bit on": the film's seed
  lets its switch go by, so no frame of it talking was measured). Bit isn't drawn while you hold the
  manual (it sat over the page's corner). Its "YES!" isn't fizzled by a move. Bench as before
  (start back, mirror up, hub q0). Film `cd_bit2.steps` (its "YES!" seen in the shots; in the
  recording not picked out from the strikes).
- Films: `cd_bit.steps` (its no, then its yes), `cd_bit_cpu.steps`, `cd_bit_sound.steps` (the
  lights and bit's voice recorded, the pitches measured in the recording).

**Second round, 2026-11-28.** The user, after playing it:

- **"I got stuck as its unclear what to do after all 3 sectors have green dots by them. The bit
  said no to all controls. The bit should turn off (and cannot be turned back on) once puzzle is
  complete."** Solved, bit says its last "YES!", then switches itself off with its fizz
  (`CD_BIT_SAID_OFF`, `cd_bit.retired`); its switch shows off and is dead (a press buzzes:
  `cd_puzzle.c`'s `show`). Off when it was solved, it stays off. Tested
  (`solved_it_switches_itself_off`, six seeds, bit on and off); not filmed (no film solves the
  whole puzzle). **Still open:** what tells you you're done and to go back down (the disc's red
  goes, but that's outside); asked.
- **"Its not clear on the control panel the locking button, I will need a label. It looks like an
  '8'."** The lock's sign is the word LOCK (`tools/make_labels.py`), its button 52 wide (was 36).
- **"'ROM' text pops in and out of view when turning."** A quad's drawn whole or not at all, and ROM
  in one was 416 long: turning by it, its near end left the guard band while the rest was on the
  screen. Now in two pieces of 208, "RO" and "M" (CD's length; CD wasn't reported popping), each
  tested alone: one quad more. Reduced, not removed: a piece still goes whole when its own end
  leaves the guard band, a smaller piece than before. `cd_sign_turn.steps`: turned past it a little
  at a time (12 stills: a one-frame drop wouldn't show), the letters leave a piece at a time.
- **"The clipboard blueprints needs more connection to the Disc. It should just contain the
  diagrams and labels. At least 1 diagram that contains a pseudo mechanism of the laser reading the
  disc."** Five sheets, a title and a labelled drawing each, no sentences:
  1. **Laser power**: as before, the disc drawn over the laser, its beam up to it.
  2. **The drive** (the mechanism, new): cut through, the disc on its spindle's motor (SPN), the
     laser on the sled's rail under it (SLED, middle to edge), its lens moved up and down (FOCUS)
     and side to side (TRK), its beam up to the disc and back, wired to C2. Every control on the
     panel, where it is in the drive.
  3. **Focus**: the spot on the disc (wide short of focus, a dot at it, wide past it) over the S
     meter's needle.
  4. **The disc** (new): seen from above, its 8 zones as rings, zone 2 lit, 20:00:00 = 18 + 2, the
     sled from the middle out, fast inside and slow outside, and its damaged sectors in red, as the
     disc in the sky.
  5. **Read**: the lock's gauge held till full; 1 TOC (zone 0 track 0), 2 files A B C; a damaged
     sector to the parity grid, a press flips its row and column, all out.
  A circle mark (`MARK_RING`, the midpoint way) and a red ink were added; the labels are what the
  tests check fit and print (`cd_manual_line`). Previews: `tests/build/manual_N.ppm`.
- **"Lets put back our glow modification, but not in jo-engine. I don't want to revert to 30fps if
  this scene can handle 60 well."** Built as the game's own: `game/glow_bar.h` (a bar's cells,
  pure C, `tests/test_glow_bar.c`) and `tube_glow.c` (its VDP2 layer: jo's NBG2 glow layer, its
  frame tags, a palette block; nothing in jo changed). It works: the halo follows the tube. It
  doesn't hold 60 well, measured on `cd_glow.steps` against jo's disc on the same shots (80% of a
  frame, peak 91%; 47%, peak 87%):
  - cells written by the slave CPU (idle in the room): 98-99%, peaks 107-111%, the master waiting
    2900-5600 ticks for it, 98-99% even on the shot with the tube nearly off the screen (cause
    not found); written to RAM and copied to VDP2 by DMA instead of word by word: the same;
  - written by the master: 96%, peak 111% (54 cells, the tube level ahead) and 52%, peak 92% (43
    cells), one run each. The bar's light was 24 units against the disc's 150: a thinner halo.
  So the room kept jo's disc then (third round, below: the bar's back, made cheap). 1 builds and runs it (and leaves
  jo's glow module out of the program: `_end` 0x060D72F0, 19.7 KB free, against 680 bytes now).
  Not tried: jo's author's idea of one shared cell for the cells wholly inside the bar, and on a
  level tube every cell of a row is the same. Bench as before (start back 15, mirror up 19, hub q0
  known); 32 warnings.

**Third round, 2026-11-28.** The user:

- **"I wonder if the puzzle could indicate the 3 red lights of bad sectors from the beginning.
  Including a flashing red on the capacitor capacity label."** The readout's three file lamps (the
  "green dots" of the last round) are there from the start, red, each going green as its file's
  read (`cd_window.read`, level.c draws rows 1 to 3's always). The capacitor labels taken as the two
  charge displays (C1's n/7, C2's n/11): red, flashing 32 frames on and off, till the laser's on
  (`CD_WINDOW_FLASH`, `CD_WINDOW_INK_ALARM`). The LASER n/9 display was the other reading: not
  flashed. Tested (`the_capacitors_flash_till_the_laser_is_on`, `the_lamps_show_each_file_read`);
  films `cd_flash.steps`, `cd_puzzle.steps`.
- **"Look into making the glow a bit cheaper, because i want some windows of the disc to look at."**
  The bar's back, cheap: ready-made cells (`game/glow_bar.h`, "The cheap way"): a cell for each of
  32 directions and 41 distances to the line, made once at the city's load (42 KB of VDP2 memory);
  each frame only the layer's map is written, a name per cell near a tube (~100 to 270). Tested
  against the per-pixel bar: 98-100% of pixels within 3 levels of 15. What it gives up: the halo's
  width is fixed in pixels (2 full, 12 falling: a far tube's as wide as a near one's) and its ends
  are squarer. Measured (`cd_glow.steps`, bit off): looking up 61-85% of a frame, peaks 92%, late
  59 (the disc: 47-80%, peaks 87-91%, late 61); at the panel with bit (`cd_bit_cpu.steps`) 81-83%,
  peaks 89-91% (the disc 84%, 92%). On the ride up (`cd_room_ride.steps`) the late count stays 60;
  the arrival's slowest frame is 193% (the city freed that frame), not compared with before.
  `CD_ROOM_GLOW_BAR 1`. Program: jo's glow module left out, 10.9 KB free with the podium below.
  The disc (0) no longer fits with the podium in (the link fails 2.5 KB over). Not measured: how
  long the cells' one-off build takes at the city's load (the films boot on foot, past it).
  Untested: the bar's ends (the test compares only between them). Peaks of 92% read the same on
  every shot, with 190 names and with none: they don't measure the glow. The halo's motion and the
  hands' wobble are seen in stills only.
  **Windows:** a cheaper glow doesn't give them. Any VDP2 glow here (jo's, or this, through jo's
  glow layer) uses bank B0 and hides the sky's layer (RBG0); jo's public calls can't put a 4-bit
  layer in bank B1 without that (its setup functions are internal, hard-wired to B0). The way to
  windows: the outside drawn by VDP1 in them (a sky gradient behind the opening, the disc's own
  polygons), not RBG0. Asked.
- **"Could a podium be present at the control panel, with an interface ... The players arms need to
  be present at the interface, and slightly move be at the interface and wobble as the player
  moves the cursor."** `game/podium.h` (tested): a lectern in front of where you stand, its top at
  chest height (58, 20 to 48 ahead, 32 wide) on a post 40 ahead (the walker keeps 40 off anything
  solid: walking up to it, you stop where you stand at it). Its top's one textured quad, the
  interface: a cross of keys under your left hand, A (orange) and B (red) under your right, a cyan
  rim. The body has a pose for it (`BODY_CONSOLE`): your hands on the top, on springs. A d-pad press
  nudges the left hand the way it went (~2.4 units, a swing back past its rest, settled in ~1 s);
  A, B, L or R dips the right one (~1.7 units; damped harder: on the nudge's spring it bounced back
  higher than it went down and read as a lift). They breathe a little at rest. From your own eyes
  at the podium only your forearms and hands are drawn, and on the master CPU: handed to the slave,
  the panel was 99% of a frame (peak 107%) with the master waiting for it, the cause not found (the
  glow's slave job did the same). Now 86-87%, peaks 94-96% at the panel with bit; without the hands
  78-79%. With a busy window (`cd_window_cpu.steps`: focusing, reading, the grid) 85-90%, the
  second's slowest frame 100-101% while reading, the late count steady. The podium's post isn't
  drawn while you're at it (under the top). Bit's spot moved right
  and up (`CD_BIT_HOME_X` 44, `_UP` -24), clear of your right hand.
  **The feel at the panel changed:** the zone that puts you at the panel is now round the podium
  (60 either side, 40 behind where you stand), not the strip along the desk; after B you walk out
  of it and back to be at the panel again. Films `cd_podium.steps` (the walk up, a nudge, a press,
  B, turning beside it, back). The top's drawn whole or not at all (at 14 ahead and 22 wide its
  near corners failed that test and it vanished up close; now 20 and 16): not seen to pop in the
  film's stills, but a single frame wouldn't show.
- Bench as before (start back 16, mirror up 19, hub q0 known); 32 warnings; `cd_manual.steps` late
  60 throughout (its last A now turns to sheet 5: the film was written for 4).

**Fourth round, 2026-11-28.** The user:

- **"The elevator button can be pressed without looking at the podium for the button."** A on the
  pad sent you down whichever way you faced. Now the post's button works only faced: on the pad and
  within 30 degrees of straight at it (`cd_room_facing_button`, game/cd_room.h; tested: never facing
  the panel, never off the pad, a sixth of the way round from the pad's middle, some way from every
  corner). It pulses only then, as the clipboard's clip does in reach. First at 60 degrees, as the
  clipboard: `cd_room.steps` showed A working with the post off the screen (its edges are ~35
  degrees out), so 30. Films: `cd_room.steps` (facing the panel A does nothing; turned 135 degrees
  left the post's on the screen, pulsing, and A takes you down), `cd_room_memory.steps` (a little
  turn left after each ride up).
- **"Make the 0/9 flash, not the 2 capacitors."** The laser's display flashes red (32 frames red,
  32 in its own ink) till the laser's on; the capacitors' are plain (`cd_window.c`,
  `the_laser_flashes_till_it_is_on`). `cd_flash.steps`.
- **"The hands wiggle way too much when moving controls, its distracting. Make it very subtle."**
  The springs count in 256ths of a unit now (in 16ths, offsets this small stopped short of their
  rest), damped hard: a d-pad press moves the left hand ~0.35 of a unit (~8 mm, was ~2.4 units),
  it comes back past its rest a fifth as far and is still within a quarter of a second (was three
  or four swings over ~1 s); a button dips the right hand ~0.2 units. `tests/test_podium.c`,
  `cd_podium.steps` (the hands barely move between shots).
- **"The CD ROM text does still clip, surely its possible to make it not so?"** A textured quad
  can only be drawn whole (VDP1 stretches its whole texture over a cut one), so each of the sign's
  three pieces that's partly out of the guard band is now drawn as its strokes instead: each run of
  ink in its rows a flat quad, carried down the rows that repeat it (7, 10 and 7 quads), cut at the
  screen's edge as the walls are, in the same ink. A piece off the screen is skipped before any of
  that. `cd_sign_turn.steps`: the word leaves the screen stroke by stroke, never at once. The
  room's mesh counts 24 faces for it (`CD_ROOM_SIGN_STROKES`); program +0.8 KB. Its cost was seen
  as one second's slowest frame at 103% while turning by the word (the average 85%); not compared
  with the textured pieces alone on the same shots.

**Slice 6: the whole solution, and what it loads (2026-11-29).** The user: "lets add slice 6, and
make the central display show an animation on a loop that the disc sectors are now green and the
rest of the game world has loaded successfully. This will open up the other high working ram data
bus lanes - we need to make those pathways. Before the CD ROM level, we need to indicate that that
part of the city level 'has not loaded'. The design language should be clear from the completion
animation that those areas are now unlocked." Asked: the buses seen, not walked, for now (High Work
RAM isn't built); not loaded as "unread sectors", with a wireframe look to switch to.

- **The film, `tests/e2e/cd_solve.steps`.** "Jump to" CD room, walk to the panel, then the
  planner's way through (the jugs to 9, focus, the TOC and its grid, A, B, C and its two stops),
  a shot after each move; then the solved loop, back to the pad, the post's button, and the ride
  down turning round. Its presses aren't written by hand: `tests/test_cd_puzzle.c`
  (`the_film_plays_it_through`) plays the planner on the real panel and puzzle, the cursor moved
  by the d-pad the shortest way (a breadth-first search over `cd_panel_neighbour`), and checks
  that the film's lines between its two markers are those. If the panel or the puzzle changes, the
  test fails and writes the film as it should be to `tests/build/cd_solve.steps`. 177 lines of
  presses; in Mednafen all three lamps go green (`solve_09_solved`).
- **The window, solved** (`cd_window.h`, "Solved"; `solved_it_loops_the_disc_then_the_buses`).
  Once the last read's answer has shown, the live view goes and a loop plays, 512 steps (~8.5 s):
  the disc's 16 sectors grey to green, the middle out ("READ OK"); then the city's map, Low
  Work RAM in orange (you're in it), High across it, the pyramid between, and the two data buses
  round it, their sectors going green from Low's end ("LOADING"), High green once they're all in
  ("LOAD OK"). 16 rectangles at most (the live view had up to 20).
- **The data buses** (`level.c`, `data_bus_add`). The two buses to High Work RAM that
  `tools/ram_banks_plan.py` drew, now in the city: from Low's corners by the pyramid (column 0,
  rows 0 and E) up to the arena walls' height (1500), out round the pyramid and across past the
  arena, and down to High's same corners. Each is 18 sectors (4 up, 10 across, 4 down), the same
  grey and green as the window's:
  - **not loaded** (unsolved): grey sectors with gaps between (160 closed up into one bar from
    the lift: 600 now), one dimming for a moment now and then. With the pause menu's **"Not
    loaded"** at **wireframe** (`NOT_LOADED` in features.h), their outlines only;
  - **loading**: solved, they go green from Low's end, one every 16 fields (~5 s), only while one's
    in view: you solve it in the room where the city isn't drawn, so it waits for you to see it;
  - **loaded**: the A-bus's slate, a green sector running out from Low again and again.
  They start 900 from their corner's middle, past a gap no jump clears, like the A-bus: seen, not
  walked, till High Work RAM's built. Sectors further than 24 000 from the eye aren't drawn (past
  ~32 000 jo's 16.16 overflows; the ends are ~47 000 apart).
- **Films:** `buses_not_loaded.steps` and `buses_wireframe.steps` (up the CD hub's lift, an eighth
  of a turn a shot); `cd_solve.steps` for the loop and the loading.
- **Measured:** at the panel, the loop 86-87% of a frame (peaks 94-103%) against 84-85% (93-104%)
  while playing, 60 fps, no late frame more (the film with the debug text on). The bench at 30 fps:
  every view on time, the slowest hub q0 at 66% (61% before). The buses go into the sky's mesh after
  the disc, so if it fills it's their sectors that go. `lift_city_stays.steps`: the ride up holds.
- **Not seen yet:** the loaded look (slate, a green sector running) on film: the ride's shots end
  while they're still filling. And the buses only from the lift: from the roofs, the guard pages
  may hide them (not checked).
