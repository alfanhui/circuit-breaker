#ifndef __CD_BIT_H__
#define __CD_BIT_H__

#include <stdbool.h>
#include "cd_panel.h"
#include "cd_puzzle.h"

/*
 * Bit, the CD block's helper (docs/CD_BLOCK.md, "Bit, the helper"). The user, 2026-11-28: "like the
 * bit orb in Tron. It has a persona, you can turn it on or off, but its independent. He may help
 * randomly, by saying yes or no based on the what the selector is on ... with a stutter, multiple
 * times in quick succession, pauses for dramatic effect. It can fly around in the 3D space. Its body
 * morphs quickly as it talks." (The idea taken, a yes / no with a persona; its shapes and colours
 * are the game's own, not the film's.)
 *
 * So bit isn't asked: switched on (the panel's BIT switch), it keeps you company and, after some of
 * your moves at the panel, says yes or no about the control you're on, its own way each time
 * (cd_bit_step, below). What it says is always true: yes means "touching this now gets you nearer"
 * (cd_bit_yes), not which way to turn it, nor how far. The randomness is in when and how it says
 * it, never in what.
 *
 * Pure C, unit-tested on the PC (tests/test_cd_bit.c). It reads the puzzle and the panel and changes
 * neither: input.c steps it each frame at the panel, cd_bit_draw.c draws it, sound.c says what it said.
 *
 * What counts as nearer, layer by layer (game/cd_puzzle.h has the layers):
 *
 *  1. The laser off: a power button is a yes if its move brings C2's 9 nearer, in the fewest
 *     presses from there (a table of the 96 charges' distances, worked out once).
 *  2. A sector waiting for the grid: a lamp is a yes if it's one of the presses that put the grid
 *     out. On this grid (a press flips its row and its column) that's the lamps whose cross holds
 *     an odd number of lit ones: each pattern has one answer, and that finds it (tested on all
 *     65,536). Nothing else is a yes then: the drive waits for the grid.
 *  3. Otherwise, a read to make (bit's aim, below): the focus dial while it's off focus, the sled
 *     while it's in the wrong zone, then the jog (the track) and the spindle (the speed) once it's
 *     in the right one (the sled puts the jog back to 0, so the jog first would be wasted), and the
 *     focus lock when a read there would get something new (cd_puzzle_check).
 *
 * A dead control (dark on the panel) is never a yes, nor the meters, nor bit's own switch.
 */

// Bit's aim: the read it steers you to next (cd_bit_aim)
#define CD_BIT_AIM_NONE (-1) // nothing left to read: solved
#define CD_BIT_AIM_TOC 3	 // the TOC, zone 0 track 0 (the files are 0 to 2: CD_PUZZLE_FILE_A ...)

/*
 * The read bit aims for: the TOC until it's read, then a file listed and not read yet (B once its
 * entry's repaired). One in the sled's zone first, so moving the sled through a zone with a file
 * in it takes that one: the aim never turns back. Its zone and track in *zone and *track
 */
int cd_bit_aim(const cd_puzzle *z, const cd_panel *p, int *zone, int *track);

// Whether touching `control` now gets you nearer (above)
bool cd_bit_yes(const cd_puzzle *z, const cd_panel *p, int control);

/*
 * Bit's own life: where it is, when it talks, and how.
 *
 * Where: by you, like a parrot on your shoulder (the user, 2026-11-28: "it should be like a parrot
 * or companion. Have it subtlety move in the bottom middle right corner of the player's view"). Its
 * place is in your view's measures, not the room's: `x` to your right, `up` over your eye, `out`
 * ahead of you, kept x256, drifting a little round its spot there (CD_BIT_HOME_*), easing to each.
 * cd_bit_draw.c puts it in the world by the camera, and lags a little behind as you turn.
 *
 * When: a move at the panel (the cursor to another control, or a control worked: cd_panel.event)
 * gets an answer, or doesn't. Mostly it waits a moment, 0.2 to 2 seconds (CD_BIT_REACT_MIN, plus up
 * to CD_BIT_REACT_SPREAD), then talks about the control the cursor's on; one move in
 * CD_BIT_IGNORE_IN it lets go by. A move while it waits starts the wait again: it answers the last
 * one (the user, 2026-11-28: "It should react anywhere from .2 second to 2 seconds or not at all for
 * any given control move"). And a part of the puzzle solved (cd_puzzle.result: the laser on, a read,
 * the grid put out) gets a "YES!" straight away, every time (CD_BIT_SAID_CHEER; the user: "Once a
 * player has solved a subsection of the puzzle, it should say 'YES!'").
 *
 * How: a performance, a few beats (cd_bit_beat), picked at random from:
 *   - plainly: the word;
 *   - a stutter: bits of the word, cut short, then the whole of it;
 *   - in quick succession: the word two to four times, fast;
 * and after its longest waits, the word drawn out, for effect (CD_BIT_DRAWN_OUT). Its pitch starts on
 * one of two notes, and each word steps up from the last: it never ends lower than it started.
 *
 * Its answer is checked again at every word: if the cursor's moved off the control, or the answer's
 * changed (you've just done it), it fizzles out instead. So it never says something untrue.
 *
 * And when the puzzle's solved: its last "YES!", then it switches itself off, for good (`retired`).
 * Nothing's left to steer you to, and a "no" to every control read as being stuck (the user,
 * 2026-11-28: "The bit said no to all controls. The bit should turn off (and cannot be turned back
 * on) once puzzle is complete"). Its switch goes dark then (game/cd_puzzle.c: solved, it's dead).
 *
 * Its body: a shape (CD_BIT_YES, _NO, or its resting one) and how far into it (morph, 0 to 256): each
 * word morphs it quickly into the answer's shape and back. cd_bit_draw.c draws it from these.
 */

// Its spot in your view (world units: right of your eye, over it, ahead of it): low and right of
// the middle, near enough to be small and by you, out of the way of the panel's middle. Further right
// and a little higher since the podium (game/podium.h): your right hand's 15 degrees right and 22
// down, bit's 24 right and 13 down, over the podium's far edge
#define CD_BIT_HOME_X 44
#define CD_BIT_HOME_UP (-24)
#define CD_BIT_HOME_OUT 100
#define CD_BIT_DRIFT 7 // how far it drifts round its spot, each way (a mask of 15, less 7: no %)

#define CD_BIT_REACT_MIN 13		// frames from a move to its answer: 0.2 s (counted down from the move's own step: 12 after it) ...
#define CD_BIT_REACT_SPREAD 108 // ... up to 1.8 s more (2 s in all: at most 119 after it)
#define CD_BIT_IGNORE_IN 4		// one move in this many it lets go by (a power of 2: a mask, no %)
#define CD_BIT_DRAWN_OUT 84		// a wait this long or more: the word drawn out, for effect
#define CD_BIT_CHEER_DELAY 6	// a part solved: "YES!" this soon (a tenth of a second: it saw it)
#define CD_BIT_BEATS 8

typedef enum
{
	CD_BIT_REST_SHAPE, // its resting body, between words
	CD_BIT_YES,
	CD_BIT_NO
} cd_bit_shape;

// What it did this frame, for the sound (cd_bit.said)
typedef enum
{
	CD_BIT_SAID_NOTHING,
	CD_BIT_SAID_PART,	// a bit of the word, cut short: a stutter
	CD_BIT_SAID_WORD,	// the word
	CD_BIT_SAID_FIZZLE, // the answer went stale before it was said: a fizz
	CD_BIT_SAID_ON,		// switched on: its wake-up
	CD_BIT_SAID_CHEER,	// a part of the puzzle solved: "YES!"
	CD_BIT_SAID_OFF		// the puzzle's solved: it switches itself off, for good (its fizz)
} cd_bit_said;

typedef enum
{
	CD_BIT_BEAT_PAUSE, // held still, nothing said
	CD_BIT_BEAT_PART,  // a bit of the word
	CD_BIT_BEAT_WORD,  // the word
	CD_BIT_BEAT_CHEER  // "YES!"
} cd_bit_beat_kind;

typedef struct
{
	unsigned char kind;	  // cd_bit_beat_kind
	unsigned char frames; // how long it lasts (a word's morph, its sound's length; the gap after it within)
} cd_bit_beat;

typedef struct
{
	bool on;		 // its switch, as last seen
	bool retired;	 // the puzzle's solved and its last "YES!" said: off for good (input.c turns its switch off)
	unsigned random; // its own random numbers (an LCG): seeded, so a film plays the same each run
	int x, up, out;	 // where it is in your view, x256 (above: right, up, ahead of your eye)
	int vx, vup, vout; // its speed, x256 a frame
	signed char to_x, to_up, to_out; // where it's drifting to, from its spot (x1)
	unsigned char wander;	// frames till it picks a new place to drift to
	unsigned char react;	// frames till it answers the last move (0: nothing to answer)
	unsigned char waited;	// how long that wait was (a long one: the word's drawn out)
	bool cheer;				// what it's waiting to say is "YES!"
	bool talking;			// performing
	unsigned char control;	// what it's talking about
	bool answer;			// and what it says (cd_bit_yes when it chose it)
	cd_bit_beat beats[CD_BIT_BEATS];
	unsigned char beat, beat_count, beat_left; // the beat it's on, how many, frames left of it
	unsigned char shape;	// cd_bit_shape: what it's morphing into
	unsigned short morph;	// how far (0: its resting body, 256: all the way)
	unsigned char said;		// cd_bit_said, this frame
	unsigned char pitch;	// this word's pitch, 0 to 3 (sound.c: steps up a chord), never falling in a performance
	unsigned char phase;	// a frame counter for its bob and shimmer
} cd_bit;

// Off, with its random numbers seeded. Works out its jug table (cd_bit_yes's): once, at the
// panel's setup, not in a frame
void cd_bit_init(cd_bit *b, unsigned seed);

// One frame up in the room: its switch, its drift, and (only while you're at the panel: `listening`)
// its talk. Called after the panel and the puzzle have stepped: it reads this frame's panel event and
// puzzle result. Sets b->said (and shape, morph, pitch)
void cd_bit_step(cd_bit *b, const cd_puzzle *z, const cd_panel *p, bool listening);

#endif
