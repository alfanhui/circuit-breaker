#ifndef __CD_WINDOW_H__
#define __CD_WINDOW_H__

#include <stdbool.h>
#include "cd_puzzle.h"

/*
 * The CD block panel's window, and the readout over it (docs/CD_BLOCK.md, "The window", "The
 * readout"): what the drive's doing, shown in the room, not over the screen. Pure C, unit-tested
 * (tests/test_cd_window.c): each frame it turns the puzzle and the panel into a short list of flat
 * rectangles on the glass, and four rows of text for the readout; level.c only draws them.
 *
 * What the window shows: a strip of the disc's underside, seen through the pickup's lens. Across
 * is the disc's radius, its middle (zone 0, the lead-in) on the left to its edge (zone 7) on the
 * right, 36 units a zone. (A tick on the glass's foot at each zone's edge came out: the wall's edge
 * hid most of them, and each rectangle costs: the sled's numbers name the zones.) The strip stops 16 short
 * of the glass's sides: from where you stand the window's reveal hides ~10 of its left edge (at
 * first zone 0 was there, its spot and track behind the reveal: cd_window.steps). Up the glass is the way the
 * disc turns: what's on it slides down past the pickup. On it:
 *
 *  - the scratch: a dark slanted line across the strip in 4 steps, passing once a turn of the disc;
 *  - the beam's spot, where the pickup is (its zone, its track: 4 units a track). Its size is the
 *    focus: a broad blur far off, a small sharp dot at focus. Its colour is the power: dim under
 *    the read power, white at it, hot orange over it. Nothing while C2's empty or the laser's never
 *    been on;
 *  - focused, the track under the spot, and the sectors going by along it: marks that tick down
 *    past the spot steadily at the right spindle speed. Wrong, they smear (longer the further off)
 *    and drift: faster when it spins too fast, slower and then backwards when too slow, so they
 *    say which way to turn the dial;
 *  - while the focus lock's held, each mark past the spot takes the colour of what the read will
 *    give: green read, red failing (over power; or a damaged sector, red and green), pale empty
 *    (nothing's there). After a read, all of them, for a moment. A flare: the spot blows up;
 *  - each file once it's been read (and the TOC): a lit line along its track.
 *
 * Solved (the user, 2026-11-29: "make the central display show an animation on a loop that the disc
 * sectors are now green and the rest of the game world has loaded successfully"): once the last
 * read's answer has shown, the live view goes and a loop plays in its place, CD_WINDOW_LOOP steps
 * round. First the disc's 16 sectors (its 8 zones, 2 each) going from grey to green, the middle out
 * ("READ OK" over it); then the city's map: Low Work RAM where you are (orange), High Work RAM
 * across it, the pyramid between, and the two data buses round it, their sectors going green from
 * Low's end ("LOADING"), High green once they're all in ("LOAD OK"). It's the same look as the
 * buses outside (level.c: grey sectors that haven't loaded, green as they do), so what the window
 * says is what the city shows when you go back down.
 *
 * Window units: x across, -CD_WINDOW_HALF (left as you face it) to CD_WINDOW_HALF; y up from the
 * glass's foot, 0 to CD_WINDOW_HEIGHT. No division anywhere: tables, shifts and masks.
 *
 * The readout: four rows of ten characters, in the panel's 5 x 7 letters (tools/make_labels.py's
 * glyphs: the digits, the alphabet and a few signs, and space). The first, the pickup's: what stops it reading
 * ("NO LASER": C2 empty, "FOCUS ERR", "SPIN ERR": the wrong speed for the sled's zone), or once it
 * can, its address (`>` and its minute, the zone's first plus the track: "> 13:--:--"; "--:--:--"
 * off the zone's tracks); then each file the
 * drive knows of (the TOC once it's read, C once B is), its address as it reads now: "B 88:88:88"
 * while its entry's damaged (damaged[]: it's shown red). Nothing until the laser's on. read[]: that
 * row's file's been read (its lamp)
 */

#define CD_WINDOW_HALF 160	 // its half width (level.c's CD_ROOM_WINDOW_HALF)
#define CD_WINDOW_HEIGHT 130 // its height (CD_ROOM_WINDOW_TOP - CD_ROOM_WINDOW_BOTTOM)
#define CD_WINDOW_STRIP 144	 // the disc's strip, either side of the middle: in from the glass's sides
#define CD_WINDOW_ZONE 36	 // a zone's width across the strip: the 8 fill it
#define CD_WINDOW_TRACK 4	 // a track's
#define CD_WINDOW_SPOT_Y 65	 // the spot's height, the strip's middle
#define CD_WINDOW_TURN 512	 // a turn of the disc, in units along the strip (a power of 2: a mask)
#define CD_WINDOW_RECTS 20	 // the most rectangles a frame (4 lines, 4 of scratch, 1 + 5 + 3 at the spot)
#define CD_WINDOW_ROWS 4	 // the readout's rows ...
#define CD_WINDOW_COLUMNS 10 // ... and characters a row
#define CD_WINDOW_AFTER 45	 // frames a read's answer stays on the sectors
#define CD_WINDOW_LOOP 512	 // the solved loop's steps round (~8.5 s at 60 fps: a power of 2, a mask)

/*
 * The power column's three displays (level.c draws them in place of the capacitors' needles, and
 * under LASER): numbers, because a needle on a plate 26 pixels wide couldn't say 4 from 5, and the
 * jug puzzle's all about exact amounts (the user, 2026-11-26: "it's almost impossible to tell").
 *
 *   C1:    its charge out of its size:  " 3/7 "
 *   C2:    the same:                    " 9/11"
 *   LASER: C2's charge out of the power the laser reads at: " 9/9 ". Green at it, orange over it,
 *          dim under. Once it's on, " 9/9 " for good: the power buttons are dark then, C2 stays
 *
 * Each 5 characters: the charge right-aligned in two, '/', the other number. Lit from the start:
 * they're how the first layer's played
 */
#define CD_WINDOW_POWER_COLUMNS 5
typedef enum
{
	CD_WINDOW_POWER_C1,
	CD_WINDOW_POWER_C2,
	CD_WINDOW_POWER_LASER,
	CD_WINDOW_POWERS
} cd_window_power;

// A display's ink
typedef enum
{
	CD_WINDOW_INK_PLAIN, // a capacitor's charge
	CD_WINDOW_INK_UNDER, // the laser's: under its power (nothing would read)
	CD_WINDOW_INK_AT,	 // at it (it reads)
	CD_WINDOW_INK_OVER,	 // over it (a read flares)
	CD_WINDOW_INK_ALARM	 // red: the laser's, flashing till it's on (start here)
} cd_window_ink;

/*
 * The laser's display (" 0/9") flashes red till the laser's on, CD_WINDOW_FLASH frames red then as
 * many in its own ink (a power of 2: a mask): the first thing to put right, said by the panel
 * itself. The user, 2026-11-28: "a flashing red on the capacitor capacity label to signal to direct
 * the player correctly"; first done on the two capacitors' displays, then (the same day) "Make the
 * 0/9 flash, not the 2 capacitors"
 */
#define CD_WINDOW_FLASH 32

// What each rectangle's lit with (level.c gives each its colour)
typedef enum
{
	CD_WINDOW_SCRATCH,		  // the scratch
	CD_WINDOW_FOUND,		  // a file read: its track lit
	CD_WINDOW_TRACK_LINE,	  // the track under the spot, focused
	CD_WINDOW_SECTOR,		  // a sector going by
	CD_WINDOW_SECTOR_READ,	  // read
	CD_WINDOW_SECTOR_FAILED,  // failed (over power, damaged)
	CD_WINDOW_SECTOR_EMPTY,	  // read, nothing on it
	CD_WINDOW_SPOT_DIM,		  // under power
	CD_WINDOW_SPOT,			  // at it
	CD_WINDOW_SPOT_HOT,		  // over it
	CD_WINDOW_SPOT_CORE,	  // focused, the spot's sharp middle
	CD_WINDOW_FLARE,		  // a read over power: the spot blown up
	CD_WINDOW_COLOURS
} cd_window_colour;

typedef struct
{
	short x0, y0, x1, y1; // window units, x0 < x1, y0 < y1, all inside the glass
	unsigned char colour; // cd_window_colour
} cd_window_rect;

typedef struct
{
	unsigned short turn;	 // the disc's turn: 0 to CD_WINDOW_TURN - 1
	unsigned short sectors;	 // the sector marks' drift (x16 units, along their 32 apart, twice round: 0 to 1023)
	unsigned char after;	 // frames left of the last read's answer on the sectors
	unsigned char answer;	 // that read's result (cd_puzzle_result)
	bool mixed;				 // and whether it hit a damaged sector (red and green)
	bool lit;				 // the laser's been on: the disc's lit behind the glass
	unsigned char count;	 // rects this frame
	cd_window_rect rects[CD_WINDOW_RECTS];
	char readout[CD_WINDOW_ROWS][CD_WINDOW_COLUMNS + 1]; // '\0' ended; spaces where nothing's shown
	/*
	 * The row's file read (row 0, the pickup: never). Rows 1 to 3 have a lamp from the start, laser
	 * or not: red till its file's read, then green. The three of them are the damage to put right
	 * (the user, 2026-11-28: "the puzzle could indicate the 3 red lights of bad sectors from the
	 * beginning")
	 */
	bool read[CD_WINDOW_ROWS];
	bool damaged[CD_WINDOW_ROWS];						   // the row's entry's damaged (B's, till it's repaired)
	char power[CD_WINDOW_POWERS][CD_WINDOW_POWER_COLUMNS + 1]; // the power column's displays ('\0' ended)
	unsigned char power_ink[CD_WINDOW_POWERS];				   // cd_window_ink, each
	unsigned char flash;									   // frames, for the capacitors' flash
	unsigned short loop;									   // the solved loop's step (0 to CD_WINDOW_LOOP - 1)
} cd_window;

// Still, nothing shown
void cd_window_init(cd_window *w);

/*
 * A frame, whether you're at the panel or not (the disc keeps turning). `result` is what the
 * puzzle made of this frame's press (cd_puzzle.result if it stepped this frame, else
 * CD_PUZZLE_NOTHING: a result's only good for the step it came from)
 */
void cd_window_step(cd_window *w, const cd_puzzle *z, const cd_panel *p, int result);

// Where a zone's track is across the window (its middle). Off the strip it's kept at its edge
int cd_window_track_x(int zone, int track);

#endif
