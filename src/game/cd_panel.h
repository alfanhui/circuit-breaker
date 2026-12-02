#ifndef __CD_PANEL_H__
#define __CD_PANEL_H__

#include <stdbool.h>

/*
 * The CD block room's control panel (docs/CD_BLOCK.md, "The panel"): its controls, where each is,
 * the cursor that moves between them, and how each answers a press. Pure C, unit-tested on the PC
 * (tests/test_cd_panel.c); input.c feeds it the pad while you stand at the panel, level.c draws it,
 * sound.c plays what it says happened.
 *
 * Slice 2 of the CD block: the controls work and answer, but mean nothing yet. Each press gives
 * one event (a flip, a press, a notch, a hold, a deny at an end stop); the puzzle (slice 3) will
 * read the values and the events and decide what they do. So nothing here knows the puzzle's rules.
 *
 * Where they are (seen square on, from where you stand). The end wall, the window in its middle
 * (x -160 to 160, 100 to 230 up), the seek row under it, the desk below (45 up, 90 deep):
 *
 *       x -250        -160                        160          250
 *         | (laser n/9)|                          |             |
 *         | C1 meter   |                          | focus dial  |
 *         | C2 meter   |                          | S meter     |
 *         | chg  dump  |        the window        | focus lock  |
 *         | chg  dump  |                          | parity grid |
 *         | pour pour  |                          |  4 x 4      |
 *         |            +--------------------------+             |
 *         |              sled slider  jog spindle bit           |
 *
 * (The laser's display, and C1's and C2's as numbers, are level.c's: cd_power_add. The panel only
 * knows the meters' values.) Positions are in the room's units: `x` across the wall as you face it, left to right, from its
 * middle (the room's own `out` runs the other way: level.c draws a control at out = -x, found when
 * the first film showed the panel mirrored), and up the wall or into the desk from the wall
 * (`deep`). The cursor moves by them: the nearest control the way you pressed.
 */

typedef enum
{
	CD_PANEL_BUTTON, // A: pushed once (a flash)
	CD_PANEL_LAMP,	 // A: lit or dark (the parity grid's: a button with a lamp in it)
	CD_PANEL_SWITCH, // A: flips on or off
	CD_PANEL_HOLD,	 // A held: a gauge fills; full, it's done; let go, it drains
	CD_PANEL_SLIDER, // L / R: a notch down or up, stopped at its ends
	CD_PANEL_DIAL,	 // L / R: a notch each way, stopped at its ends
	CD_PANEL_METER	 // shows a value (a needle; C1's and C2's, a number: level.c, cd_power_add): not selectable, the puzzle sets it
} cd_panel_kind;

typedef enum
{
	CD_PANEL_WALL, // on the end wall, at `up` over the floor
	CD_PANEL_DESK  // on the desk's top, `deep` from the wall
} cd_panel_surface;

typedef struct
{
	const char *name;		  // for the readout: what the cursor's on ("C1 CHARGE")
	unsigned char kind;		  // cd_panel_kind
	unsigned char surface;	  // cd_panel_surface
	short x;				  // its middle, across the wall, left to right as you face it
	short at;				  // up the wall, or deep into the desk
	unsigned char half_x;	  // half its size across ...
	unsigned char half_at;	  // ... and up (or deep)
	signed char min, max;	  // its values (a switch or lamp 0 / 1; a button, a hold 0)
} cd_panel_control;

// The controls, in the panel's order (by part: power, focus, parity, seek, bit)
enum
{
	CD_PANEL_C1_METER,
	CD_PANEL_C2_METER,
	CD_PANEL_C1_CHARGE,
	CD_PANEL_C1_DUMP,
	CD_PANEL_C2_CHARGE,
	CD_PANEL_C2_DUMP,
	CD_PANEL_POUR_1_TO_2,
	CD_PANEL_POUR_2_TO_1,
	CD_PANEL_FOCUS_DIAL,
	CD_PANEL_S_METER,
	CD_PANEL_FOCUS_LOCK,
	CD_PANEL_PARITY, // the first of 16: row by row from the top left
	CD_PANEL_SLED = CD_PANEL_PARITY + 16,
	CD_PANEL_JOG,
	CD_PANEL_SPINDLE,
	CD_PANEL_BIT,
	CD_PANEL_CONTROLS
};

// What happened this step (one at most: the first of B, the d-pad, A, then L / R)
typedef enum
{
	CD_PANEL_NONE,
	CD_PANEL_MOVED,		 // the cursor went to another control
	CD_PANEL_STUCK,		 // the d-pad pressed, nothing that way: the cursor stays
	CD_PANEL_PRESSED,	 // a button pushed, or a lamp lit or put out
	CD_PANEL_FLIPPED,	 // a switch
	CD_PANEL_NOTCHED,	 // a slider or dial moved a notch
	CD_PANEL_DENIED,	 // a slider or dial at its end, pushed past it
	CD_PANEL_HOLD_START, // A down on the hold button
	CD_PANEL_HOLD_DONE,	 // held long enough: done
	CD_PANEL_HOLD_DROP,	 // let go before it was
	CD_PANEL_LEFT		 // B: you've stepped back from the panel
} cd_panel_event;

#define CD_PANEL_HOLD_FRAMES 60 // a second, held, to do a hold button's job
#define CD_PANEL_FLASH_FRAMES 8 // a button lit after it's pushed
/*
 * L or R held on a slider or dial: after the first notch, a wait, then a notch every few steps,
 * as a keyboard's key repeats (the user, 2026-11-26: the jog and the spindle "should be able to be
 * pressed and held to slowly increment"). All the sliders and dials alike: the same hand on each.
 * A third of a second's wait, so a tap's still one notch; then 12 a second, slow enough to let go
 * on the notch you want (the jog's 9 tracks a zone go by in under a second)
 */
#define CD_PANEL_REPEAT_WAIT 20 // steps held before the first repeat
#define CD_PANEL_REPEAT_EVERY 5 // then a notch every this many

/*
 * The pad, as cd_panel_step reads it: its own bits, so this stays pure (input.c maps the
 * Saturn pad's onto them). struck: pressed this step; held: down now
 */
#define CD_PANEL_PAD_LEFT 0x01
#define CD_PANEL_PAD_RIGHT 0x02
#define CD_PANEL_PAD_UP 0x04
#define CD_PANEL_PAD_DOWN 0x08
#define CD_PANEL_PAD_A 0x10
#define CD_PANEL_PAD_B 0x20
#define CD_PANEL_PAD_L 0x40
#define CD_PANEL_PAD_R 0x80

typedef struct
{
	unsigned char cursor;					 // the control it's on (never a meter)
	signed char value[CD_PANEL_CONTROLS];	 // each control's value (min .. max)
	short needle[CD_PANEL_CONTROLS];		 // what's shown, x16: a needle or knob swinging to its value
	short swing[CD_PANEL_CONTROLS];			 // and its speed (x16 a step)
	unsigned char flash[CD_PANEL_CONTROLS]; // steps left of a press's light
	unsigned char hold;						 // steps A's been held on the hold button (to CD_PANEL_HOLD_FRAMES)
	unsigned char repeat;					 // steps L / R's been held since a press on a slider or dial, from 1 (0: none)
	unsigned char event;					 // this step's (cd_panel_event)
	unsigned char event_control;			 // and the control it happened to
	/*
	 * Which controls work: bit c for control c (31 of them, one word). A dead one (the puzzle's
	 * say: game/cd_puzzle.h, the panel's dark but for the power until the laser's on) still takes
	 * the cursor, but A, a hold, L and R on it are denied (the buzz): nothing's a silent press
	 */
	unsigned live;
} cd_panel;

#define CD_PANEL_ALL_LIVE 0x7FFFFFFFu // every control (CD_PANEL_CONTROLS is 31)

// The controls' table (CD_PANEL_CONTROLS of them)
const cd_panel_control *cd_panel_controls(void);

// A control's bit in cd_panel.live (from a table: no shift by a variable)
unsigned cd_panel_bit(int control);

// Every control at 0 (switches off, lamps dark, dials, needles and the sled at 0, or the nearest
// their range allows), the cursor on C1's charge button. The panel keeps its state after: however
// you leave it
void cd_panel_init(cd_panel *p);

// One step at the panel: struck and held are CD_PANEL_PAD_ bits. Sets p->event
void cd_panel_step(cd_panel *p, unsigned struck, unsigned held);

// Where the cursor goes from control `from` pressing a direction (dx, dy: -1, 0 or 1, up is +1):
// the nearest selectable control that way, or `from` if there's none
int cd_panel_neighbour(int from, int dx, int dy);

// A control's value set from outside, held in its range: a meter's (the puzzle's: game/cd_puzzle.h),
// or a lamp or the jog the puzzle puts right. Its needle swings to it
void cd_panel_set_meter(cd_panel *p, int control, int value);

#endif
