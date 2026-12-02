#include "warp.h"
#include "walker.h" // walker_sin, walker_cos: a gate's corners

/*
 * The game's colours the streaks are made of, at full brightness (each a define elsewhere: the
 * same numbers). warp_colour makes the shades from them: a quarter, a half, three quarters, full
 */
static const unsigned char bases[WARP_BASES][3] = {
	{40, 190, 225},	 // the trails' and the hubs' cyan (level.c, HUB_SIDE_X)
	{220, 226, 255}, // the pyramid's white lines (level.c, PYRAMID_EDGE)
	{255, 110, 180}, // the arena walls' pink glow (level.c, SURROUND_GLOW)
	{90, 255, 130},	 // the data's green, a sector read (level.c, BUS_READ)
	{96, 108, 146},	 // the buses' and the disc's slate (level.c, DISC_READING)
	{237, 30, 50},	 // the corridor's crimson (level.c, corridor_pulse at its brightest)
};

/*
 * Which base a new streak gets: 16 picks, so a random number's 4 bits choose one with no
 * division. Mostly cyan and white (the light of the ride), then pink and green, a little slate
 * and one in 16 crimson: a spark of where you came from
 */
static const unsigned char picks[16] = {0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5};

// The next random number: a linear congruential generator (Numerical Recipes' constants)
static unsigned int next_random(warp *w)
{
	w->seed = w->seed * 1664525u + 1013904223u;
	return w->seed;
}

// A random number from 0 to n - 1 (n under 65536): the top 16 bits scaled, a multiply and a
// shift instead of a modulo (a division on the SH-2)
static int random_below(warp *w, int n)
{
	return (int)(((next_random(w) >> 16) * (unsigned int)n) >> 16);
}

/*
 * A new streak's place round the view's middle and its colour. Anywhere in the ring from
 * WARP_RADIUS_MIN to WARP_RADIUS_MAX: tried in the square round it until a point lands in the
 * ring (its squared distance against the squared radii: no square root). The ring's ~77% of the
 * square, so it's ~1.3 tries
 */
static void respawn(warp *w, warp_streak *s)
{
	const int span = 2 * WARP_RADIUS_MAX;
	int x, y, d;

	do
	{
		x = random_below(w, span) - WARP_RADIUS_MAX;
		y = random_below(w, span) - WARP_RADIUS_MAX;
		d = x * x + y * y;
	} while (d < WARP_RADIUS_MIN * WARP_RADIUS_MIN || d > WARP_RADIUS_MAX * WARP_RADIUS_MAX);
	s->x = (short)x;
	s->y = (short)y;
	s->base = picks[next_random(w) >> 28];
}

/*
 * A gate's corners: the square's 4, (+-HALF, +-HALF), turned by the next twist, and the twist on
 * for the one after. A turn is x cos - y sin, x sin + y cos (walker_sin: x1024, so >> 10). Once per
 * gate made, ~every 3 fields: not per frame
 */
static void gate_make(warp *w, warp_gate *g)
{
	static const signed char corner_x[4] = {-1, 1, 1, -1}, corner_y[4] = {-1, -1, 1, 1};
	const int c = walker_cos(w->gate_twist), s = walker_sin(w->gate_twist);

	for (int k = 0; k < 4; ++k)
	{
		const int x = corner_x[k] * WARP_GATE_HALF, y = corner_y[k] * WARP_GATE_HALF;

		g->x[k] = (short)((x * c - y * s) >> 10);
		g->y[k] = (short)((x * s + y * c) >> 10);
	}
	w->gate_twist = (w->gate_twist + WARP_GATE_TWIST) & 0xFFFF;
}

void warp_init(warp *w, unsigned int seed)
{
	w->seed = seed;
	w->phase = WARP_SPOOL;
	w->fields = 0;
	w->speed = 0;
	w->loaded = false;
	w->gate_twist = 0;
	w->wave_travel = 0;
	// The gates evenly through the depth, the nearest first (each turned on from the one before)
	for (int i = 0; i < WARP_GATES; ++i)
	{
		gate_make(w, &w->gates[i]);
		w->gates[i].z = WARP_NEAR + WARP_GATE_GAP / 2 + i * WARP_GATE_GAP;
	}
	// Spread through the whole depth, so the first frame's already a field of stars
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		respawn(w, &w->streaks[i]);
		w->streaks[i].z = WARP_NEAR + random_below(w, WARP_FAR - WARP_NEAR);
	}
}

void warp_loaded(warp *w)
{
	w->loaded = true;
}

// The speed for the phase and how far into it: up as the square of the time, down the same way
static void speed_for_phase(warp *w)
{
	int left;

	switch (w->phase)
	{
	case WARP_SPOOL:
		// 0 to full in WARP_SPOOL_FIELDS: max x (f / F)^2, the shift by 2 x WARP_SPOOL_SHIFT
		w->speed = (WARP_SPEED_MAX * w->fields * w->fields) >> (2 * WARP_SPOOL_SHIFT);
		break;
	case WARP_CRUISE:
		w->speed = WARP_SPEED_MAX;
		break;
	case WARP_ARRIVE:
		// Full to 0 the same way back: max x ((F - f) / F)^2, so it eases to a stop
		left = WARP_ARRIVE_FIELDS - w->fields;
		w->speed = (WARP_SPEED_MAX * left * left) >> (2 * WARP_ARRIVE_SHIFT);
		break;
	default:
		w->speed = 0;
		break;
	}
}

void warp_step(warp *w)
{
	if (w->phase == WARP_DONE)
		return;
	// The phase on, when its time's up (and, cruising, when the load's done too)
	++w->fields;
	if ((w->phase == WARP_SPOOL && w->fields >= WARP_SPOOL_FIELDS) ||
		(w->phase == WARP_CRUISE && w->fields >= WARP_CRUISE_MIN && w->loaded) ||
		(w->phase == WARP_ARRIVE && w->fields >= WARP_ARRIVE_FIELDS))
	{
		w->phase = (warp_phase)(w->phase + 1);
		w->fields = 0;
	}
	speed_for_phase(w);
	w->wave_travel += w->speed;
	// A gate past you goes round to the back, behind the last (the whole row's depth on), turned on
	// from the one made before it: the twist keeps going round the same way
	for (int i = 0; i < WARP_GATES; ++i)
	{
		warp_gate *g = &w->gates[i];

		g->z -= w->speed;
		if (g->z < WARP_NEAR)
		{
			g->z += WARP_GATES * WARP_GATE_GAP;
			gate_make(w, g);
		}
	}
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		warp_streak *s = &w->streaks[i];

		s->z -= w->speed;
		// Past you: round to the far end by the whole depth (so the spacing stays even, no clump
		// of new ones all at once), at a new place round you
		if (s->z < WARP_NEAR)
		{
			s->z += WARP_FAR - WARP_NEAR;
			respawn(w, s);
		}
	}
}

void warp_streak_ends(const warp *w, const warp_streak *s, int *head, int *tail)
{
	const int length = w->speed * WARP_STRETCH;

	*head = s->z;
	*tail = s->z + (length > WARP_DOT ? length : WARP_DOT);
}

void warp_colour(const warp_streak *s, int *r, int *g, int *b)
{
	// Its shade by how deep it is: 16000 deep is the dimmest (0), the nearest 4096 the brightest
	// (3). A shift by 12 counts the 4096s
	int shade = (WARP_SHADES - 1) - (s->z >> 12);
	const unsigned char *c = bases[s->base];

	shade = shade < 0 ? 0 : shade;
	// A quarter, a half, three quarters or all of the base: x (shade + 1) / 4
	*r = (c[0] * (shade + 1)) >> 2;
	*g = (c[1] * (shade + 1)) >> 2;
	*b = (c[2] * (shade + 1)) >> 2;
}

void warp_gate_colour(const warp_gate *g, int *r, int *g_out, int *b)
{
	const warp_streak as_streak = {0, 0, g->z, 3}; // the data's green (bases[3]), at the gate's depth

	warp_colour(&as_streak, r, g_out, b);
}

// A bit of a side's wave: 0 or 1, fixed for its number (a multiplicative hash: Knuth's constant,
// the top bit), the right side's numbers offset so it's another pattern
static int wave_bit(int side, int n)
{
	return (int)(((unsigned int)(n + side * 7919) * 2654435761u) >> 31);
}

int warp_wave(const warp *w, int side, warp_wave_line *out)
{
	const int bit_depth = 1 << WARP_WAVE_BIT_SHIFT;
	// The bits are numbered along the depth from where the wave's run to: bit n is from depth
	// n x 512 - travel to the next. The one at WARP_NEAR first (the shift: no division)
	int n = (WARP_NEAR + w->wave_travel) >> WARP_WAVE_BIT_SHIFT;
	int count = 0;
	int last = -1; // the bit before (none yet)

	for (; count + 2 <= WARP_WAVE_LINES; ++n)
	{
		const int z0 = n * bit_depth - w->wave_travel; // where it starts and ends now
		const int z1 = z0 + bit_depth;
		const int bit = wave_bit(side, n);
		const short y = (short)(bit ? -WARP_WAVE_AMP : WARP_WAVE_AMP); // (camera y is down: 1 is up)
		const int from = z0 < WARP_NEAR ? WARP_NEAR : z0;

		if (from >= WARP_FAR)
			break;
		// An edge where it changes: up or down at the bit's start (in the depth only)
		if (last >= 0 && bit != last && z0 >= WARP_NEAR)
		{
			out[count].y0 = (short)-y;
			out[count].y1 = y;
			out[count].z0 = out[count].z1 = z0;
			++count;
		}
		out[count].y0 = out[count].y1 = y;
		out[count].z0 = from;
		out[count].z1 = z1 > WARP_FAR ? WARP_FAR : z1;
		++count;
		last = bit;
	}
	return count;
}

int warp_brightness(const warp *w)
{
	// Fields left of the arrival, past the dark ones: from WARP_FADE_FIELDS - WARP_DARK_FIELDS down
	// to 0. A power of 2 between them (16), so the share is a shift
	const int fading = WARP_FADE_FIELDS - WARP_DARK_FIELDS;
	const int left = WARP_ARRIVE_FIELDS - WARP_DARK_FIELDS - w->fields;

	if (w->phase == WARP_DONE)
		return 0;
	if (w->phase != WARP_ARRIVE || left >= fading)
		return 256;
	return left <= 0 ? 0 : (left << 8) >> 4; // x 256 / 16
}
