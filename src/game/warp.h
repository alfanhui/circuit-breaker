#ifndef __WARP_H__
#define __WARP_H__

#include <stdbool.h>

/*
 * The data bus's ride: the loading screen to High Work RAM (the user, 2026-11-29: "we need to use
 * this as a loading screen for the high-working RAM area. I'm thinking of an effect which is
 * similar to Star Wars / Trek lightspeed - lots of particle and line trails. But lots of different
 * shades of the colours used in the game"). Pure C, unit-tested on the PC (tests/test_warp.c);
 * warp_draw.c draws it, input.c runs it.
 *
 * How the jump to lightspeed is made: streaks of light, each a line parallel to the way you look,
 * at its own place round you (x, y, fixed), coming towards you (z falls). Drawn in perspective, a
 * line along the view runs out from the screen's middle: all of them together are the starfield
 * stretched into rays. Nothing's projected here: the streaks are points in the camera's own space,
 * and SGL does the perspective as for anything else (no division here at all).
 *
 * Its speed tells the story, in fields (60 a second, whatever the frame rate: input.c steps it
 * once a field, as the game):
 *   - WARP_SPOOL: from still, the streaks dots, speeding up: they stretch into lines (speed grows
 *     as the square of the time, so it creeps then lunges)
 *   - WARP_CRUISE: full speed, long rays, for at least WARP_CRUISE_MIN, and until the load's done
 *     (warp_loaded: the loading this covers; a stand-in sets it while High Work RAM isn't built)
 *   - WARP_ARRIVE: slowing to a stop, the rays shrinking back to dots, then WARP_DONE
 * Each streak's length is the distance it travels in WARP_STRETCH fields: dots still, rays fast.
 *
 * Its colours are the game's own, in shades (warp_colour): the trails' cyan, the arena walls'
 * pink, the data's green, the pyramid's white lines, the corridor's crimson and the slate of the
 * buses, each from dim (far) to full (near): a streak brightens as it comes.
 *
 * And two more things fly by with the streaks (the user, 2026-11-29):
 *   - Gates, "green squares which the player flies through ... rotated a bit so the player appears
 *     to be rotating": WARP_GATES square outlines round the view's middle, WARP_GATE_GAP apart, each
 *     turned WARP_GATE_TWIST more than the one before it. Flying through them, the picture seems to
 *     roll. A gate's corners are worked out once, when it's made (walker_sin): nothing turns per frame
 *   - Waves, "digital frequency waves either side of the player": a square wave on each side, its
 *     bits running past with the ride (warp_wave: their lines, for the frame)
 */

#define WARP_STREAKS 160
#define WARP_FAR 16000		// a streak starts this deep (camera units: the view's own scale)
#define WARP_NEAR 400		// and goes past you here (kept in front of SGL's near plane)
#define WARP_RADIUS_MIN 300 // how far round the view's middle a streak runs: not through it (it'd be a
#define WARP_RADIUS_MAX 2400 // dot staying there), and not so far out it's always off the screen
#define WARP_SPEED_MAX 640	// units a field at full speed (the whole depth in ~25 fields: 0.4 s)
#define WARP_STRETCH 6		// a streak's length: the way it goes in this many fields
#define WARP_DOT 24			// and at least this: still, a dot

#define WARP_SPOOL_SHIFT 6 // spooling up: 64 fields (~1 s)
#define WARP_SPOOL_FIELDS (1 << WARP_SPOOL_SHIFT)
#define WARP_CRUISE_MIN 150 // at full speed at least this (2.5 s), the load done or not
#define WARP_ARRIVE_SHIFT 6 // slowing down: 64 fields
#define WARP_ARRIVE_FIELDS (1 << WARP_ARRIVE_SHIFT)

#define WARP_GATES 8		   // the squares in the depth at once
#define WARP_GATE_GAP 2000	   // between two (WARP_FAR / WARP_GATES): at 60 fps a frame moves 640 at
							   // most, under half of it, so they never seem to stand or go backwards
#define WARP_GATE_HALF 1100	   // half a gate's side: round the streaks' middle, so they fly through it
#define WARP_GATE_TWIST 546	   // each one turned this much more (ANGLE: 3 degrees): ~58 degrees a second
							   // at full speed, a gate every ~3 fields. Gentle: the roll is what makes sick
#define WARP_WAVE_X 1500	   // the waves: this far left and right of the middle
#define WARP_WAVE_AMP 160	   // a bit's 1 this far up, its 0 this far down
#define WARP_WAVE_BIT_SHIFT 9  // a bit's 512 deep
#define WARP_WAVE_LINES 72	   // a side's lines at most: 31 bits in the depth, a flat and an edge each

#define WARP_BASES 6  // the game's colours it's made of (warp.c)
#define WARP_SHADES 4 // each from dim to full

typedef enum
{
	WARP_SPOOL,
	WARP_CRUISE,
	WARP_ARRIVE,
	WARP_DONE
} warp_phase;

typedef struct
{
	short x, y;			// round the view's middle (camera space: x right, y down)
	int z;				// how deep, from WARP_FAR to WARP_NEAR
	unsigned char base; // its colour (warp_colour)
} warp_streak;

// A gate: its 4 corners round the middle (camera space), and how deep it is
typedef struct
{
	short x[4], y[4];
	int z;
} warp_gate;

// A line of a wave: from (y0, z0) to (y1, z1), at its side's x
typedef struct
{
	short y0, y1;
	int z0, z1;
} warp_wave_line;

typedef struct
{
	warp_streak streaks[WARP_STREAKS];
	warp_gate gates[WARP_GATES];
	int gate_twist;		// the next gate's turn (ANGLE)
	int wave_travel;	// how far the waves have run past you
	warp_phase phase;
	int fields;			// in this phase so far
	int speed;			// units a field now
	bool loaded;		// what it covers is done (warp_loaded)
	unsigned int seed;	// its own random numbers: the same ride every time (tests, films)
} warp;

// A ride from the start: every streak somewhere in the depth, still
void warp_init(warp *w, unsigned int seed);

// The loading it covers is done: it arrives once it's cruised WARP_CRUISE_MIN
void warp_loaded(warp *w);

// One field: the speed for the phase, every streak on by it (and round to the far end once past you)
void warp_step(warp *w);

static inline bool warp_done(const warp *w)
{
	return w->phase == WARP_DONE;
}

/*
 * How bright it's drawn, 0 to 256: full, but over the arrival's last WARP_FADE_FIELDS it fades out,
 * and its last WARP_DARK_FIELDS are black. In those the game goes back to 30 frames a second
 * (input.c): jo's change of frame rate leaves VDP1's picture out for a field, and on the ride that
 * blinked (bus_ride.steps' recording, 2026-11-29). On black it can't be seen
 */
#define WARP_FADE_FIELDS 24
#define WARP_DARK_FIELDS 8
int warp_brightness(const warp *w);

// In the dark at its end (warp_brightness 0): what's after it can take over
static inline bool warp_dark(const warp *w)
{
	return warp_brightness(w) == 0;
}

// A streak's two ends' depths now: head (the near end) and tail
void warp_streak_ends(const warp *w, const warp_streak *s, int *head, int *tail);

// A streak's colour now, as red, green and blue from 0 to 255: its base's shade for its depth
void warp_colour(const warp_streak *s, int *r, int *g, int *b);

// A gate's colour, the same way: the data's green, its shade for its depth
void warp_gate_colour(const warp_gate *g, int *r, int *g_out, int *b);

/*
 * A side's wave now (side 0: left, at -WARP_WAVE_X; 1: right): its lines into `out` (room for
 * WARP_WAVE_LINES), returns how many. Each bit's a flat line at +AMP (1) or -AMP (0) along its
 * depth, and where a bit differs from the one before, an edge up or down between them. Every line
 * between WARP_NEAR and WARP_FAR. The bits are fixed (a hash of each bit's number, the sides
 * different), so the wave's the same pattern running past, not flickering
 */
int warp_wave(const warp *w, int side, warp_wave_line *out);

#endif
