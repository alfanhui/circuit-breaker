#ifndef __CD_MANUAL_H__
#define __CD_MANUAL_H__

#include <stdbool.h>
#include "world.h"

/*
 * The CD block room's manual (docs/CD_BLOCK.md, "The manual"): a clipboard lying on the floor, the
 * drive's operator's card clipped to it. Pick it up and you hold it up to read: what a CD-ROM
 * drive's laser needs to read a disc, in the drive's own terms (power, focus, speed, place, the
 * read, damaged sectors). It teaches the idea, never the dials' values: those are still found at
 * the panel (the user, 2026-11-26: "Games these days usually present a manual that can be picked up
 * and viewed in game ... which conceptually tells the player what they need to know").
 *
 * Since 2026-11-28 a blueprint (cd_manual.c): five sheets, a title and a labelled drawing each, no
 * sentences, on a blue grid: the laser's power, the drive cut through (what each control moves),
 * the focus, the disc from above (its zones, its damaged sectors), the read and its repair. They say
 * what each instrument means; the one number given is the laser's power, 9: the drive's own, not a
 * dial's setting.
 *
 * In the room, not over the screen (no prompts: docs/CD_BLOCK.md): it says it can be picked up the
 * way the lift's button says it can be pressed, its clip pulsing orange to white while it's in
 * your reach. Held, it's all you see; put down, it's back where it lay.
 *
 * Pure C, unit-tested (tests/test_cd_manual.c): where it can be reached from, what each press does,
 * and each page's picture, drawn from text and a few lines into 4 bits a texel. level.c draws it
 * (lying, and held up), input.c feeds it the pad, sound.c sounds what happened.
 *
 * The pad (cd_panel.h's bits): stood near it and facing it, A picks it up. Held: A or right (or R)
 * turns to the next page, left (or L) back; B puts it down, as B steps back from the panel; A on
 * the last page puts it down too (read to the end, you're done with it)
 */

#define CD_MANUAL_PAGES 5
/*
 * World units from it, along the floor, to pick it up. Far for a hand (a long step and a stoop),
 * but nearer than ~90 a thing on the floor is under the view's foot (the eye's 68 up, the view 37
 * degrees down at most): at 72 its pulsing clip, the only sign it can be taken, was out of sight
 * whenever it was in reach (cd_manual.steps). Intent honoured: you walked up to it and pressed A
 */
#define CD_MANUAL_REACH 120

// What happened this step (cd_manual.event)
typedef enum
{
	CD_MANUAL_NONE,
	CD_MANUAL_PICKED_UP,
	CD_MANUAL_TURNED, // a page on or back
	CD_MANUAL_STUCK,  // back from the first page: nothing that way
	CD_MANUAL_PUT_DOWN
} cd_manual_event;

typedef struct
{
	bool held;
	unsigned char page;	 // the page it's open at (kept when it's put down: picked up again, it's there)
	unsigned char event; // this step's (cd_manual_event)
} cd_manual;

// Lying where it was left, open at the first page
void cd_manual_init(cd_manual *m);

/*
 * Whether it's in reach: within CD_MANUAL_REACH along the floor of `you` (where you stand), and in
 * front of you (yaw: the walker's, ANGLE), within 60 degrees either side of straight ahead. No
 * division, no square root: squares and a dot product compared
 */
bool cd_manual_in_reach(world_point it, world_point you, int yaw);

// One step: struck is this step's presses (CD_PANEL_PAD_ bits). Sets m->event
void cd_manual_step(cd_manual *m, bool in_reach, unsigned struck);

/*
 * A page's picture: the clipboard (its board, its clip) and the card on it, CD_MANUAL_WIDTH x
 * CD_MANUAL_HEIGHT texels, 4 bits each (two a byte, the left one in the high bits, as jo's 16 colour
 * textures: jo_sprite_add_4bits_lut), each an ink (cd_manual_ink, 0 see-through). Drawn when it's
 * picked up and at each turn, not each frame. `px` holds CD_MANUAL_BYTES
 */
#define CD_MANUAL_WIDTH 240	 // texels: a multiple of 8 (VDP1); shown a texel a pixel, 3/4 of the screen
#define CD_MANUAL_HEIGHT 208 // and up: the screen's 240, a margin over and under
#define CD_MANUAL_BYTES (CD_MANUAL_WIDTH * CD_MANUAL_HEIGHT / 2)
#define CD_MANUAL_COLUMNS 34 // characters a line of the card (6 texels each): a title, a label
#define CD_MANUAL_LINES 16	 // labels a sheet has at most (cd_manual_line)
void cd_manual_draw(unsigned char *px, int page);
/*
 * The same in parts, a part a frame (level.c): the whole page at once, then put into VDP1's memory,
 * took over two frames of the master CPU at each turn (cd_manual.steps: a frame late each time).
 * Part 0 the board, the card and its title; 1 and 2 its drawing, half each; 3 its labels and its
 * number. (In 3 parts, the drawing in one, a turn to the disc's sheet, its 11 rings, peaked at 166%
 * of a frame: cd_manual.steps, 2026-11-28)
 */
#define CD_MANUAL_PARTS 4
void cd_manual_draw_part(unsigned char *px, int page, int part);

// The inks (the colours level.c gives them: CD_MANUAL_INKS of them, 0 never drawn)
typedef enum
{
	CD_MANUAL_CLEAR, // see-through: the board's rounded corners
	CD_MANUAL_BOARD, // the clipboard's board
	CD_MANUAL_BOARD_EDGE,
	CD_MANUAL_PAPER,
	CD_MANUAL_RULE, // the card's faint lines
	CD_MANUAL_TEXT,
	CD_MANUAL_HEADING,
	CD_MANUAL_CURVE, // a drawing's line
	CD_MANUAL_CLIP,
	CD_MANUAL_CLIP_SHADE,
	CD_MANUAL_DAMAGE, // red: a damaged sector (as the disc in the sky shows them)
	CD_MANUAL_INKS
} cd_manual_ink;

// A sheet's words: 0 its title, then its labels, "" past them (for the tests: that each fits and prints)
const char *cd_manual_line(int page, int line);

#endif
