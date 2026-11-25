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
  the disc, which is drawn from in here). What's really freed in memory is measured when it's
  built: the city's tables are mostly fixed data, so most of the gain is the frame, not the RAM.
  The watchdogs hold where they were, and carry on when you go back down.
- **The way down.** By the hatch, a button on a post. Stand at it and the HUD shows **A: down**;
  A takes the lift back down. A and C are free on foot (walker.h), so A is "use" in the room.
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

A strip of text (VDP2's text layer): the address under the pickup (MSF, and the track), what's
being read, and the TOC once it's been read. The debug readout uses the same layer: it's moved or
hidden in the room.

### The four parts

1. **Power** (left): the laser's two capacitors, **C1** and **C2** (each a needle, in units). A
   button each to **charge** it full from the mains, one each to **dump** it, and two to
   **pour** one into the other (until the one's empty or the other's full). The laser fires from
   C2, and only at **exactly** the read power: below it, the spot's dim and nothing reads; above
   it, the spot flares in the window, an alarm, and C2 dumps itself (forgiving: no damage, try
   again). The water jug problem, as it really is: two capacitors and a target.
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
   - Reading the second file drains C2: the laser needs power again, and the outer zones read at
     a **different** power (the edge spins slower): a second jug, another target.
   - The third file runs under the scratch: two of its sectors need the parity grid mid-read,
     with focus held.

The **solver** (a breadth-first search over the puzzle's states, in the unit tests) proves it can
be solved, gives the fewest presses for each layer, and that no state's a dead end. **The 20
minutes can't be tested:** only playing it gives that. The layers are sized so the shortest
solution is long, and the thinking between presses longer.

## Bit, the helper (to choose)

STORY.md has one line on it: it aids the player "a bit", and it's a bit of comedy. Two ways it
could work:

- **A. A yes / no.** A switch on the panel turns bit on: a little glowing digit perched on the
  panel's top. Point the cursor at a control and press C: bit shows **1** (this is the next thing
  to touch) or **0** (not now). It can only say yes or no: it's a bit. The comedy is its face, and
  that every so often it's flipped by a stray charge and says the opposite, then flips back
  red-faced. Helps the stuck, without telling the answer.
- **B. A commentator.** Turned on, bit reacts to what you do (a line on the readout: pleased,
  alarmed at a flare, bored when you've not pressed anything for a while). Stuck long enough on
  one layer, it starts dropping hints, vaguer first, plainer later, as Resident Evil's files do.

## Built in slices

1. **The room, the lift, the unload, the way down** (pure C first: the room's floor, the arrival,
   the panel zone, the button, with unit tests; then drawn). A "Jump to" place for it, and a bench
   view.
2. **At the panel**: the stance, the cursor, the controls answering (lamps, needles, sounds).
3. **The puzzle's logic**: pure C, with the solver test.
4. **The window**: the disc, the spot, the sectors, the scratch.
5. **Bit.**
6. **A film that plays the whole solution**: the end-to-end test.
