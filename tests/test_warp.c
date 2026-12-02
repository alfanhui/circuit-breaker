#include "test.h"
#include "../src/game/warp.h"

/*
 * The data bus's ride (game/warp.h): it spools up, cruises until the load's done, slows to a stop
 * and ends; every streak always in the ring round the middle and in the depth; its colours the
 * game's own, brighter near
 */

#define SEED 12345u

// Every streak where it may be: in the depth, in the ring, a colour of the list
static void check_streaks(const warp *w)
{
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		const warp_streak *s = &w->streaks[i];
		const int d = s->x * s->x + s->y * s->y;

		CHECK(s->z >= WARP_NEAR && s->z <= WARP_FAR);
		CHECK(d >= WARP_RADIUS_MIN * WARP_RADIUS_MIN && d <= WARP_RADIUS_MAX * WARP_RADIUS_MAX);
		CHECK(s->base < WARP_BASES);
	}
}

static void it_starts_still_with_stars_all_through_the_depth(void)
{
	warp w;
	int near = 0, far = 0;

	warp_init(&w, SEED);
	CHECK_EQ(WARP_SPOOL, w.phase);
	CHECK_EQ(0, w.speed);
	check_streaks(&w);
	// Spread, not all at one depth: some in the near half, some in the far
	for (int i = 0; i < WARP_STREAKS; ++i)
		w.streaks[i].z < WARP_FAR / 2 ? ++near : ++far;
	CHECK(near > WARP_STREAKS / 4);
	CHECK(far > WARP_STREAKS / 4);
}

// It speeds up, never slowing, to full speed by the end of the spool
static void it_spools_up_to_full_speed(void)
{
	warp w;
	int last = 0;

	warp_init(&w, SEED);
	for (int f = 0; f < WARP_SPOOL_FIELDS; ++f)
	{
		warp_step(&w);
		CHECK(w.speed >= last);
		last = w.speed;
	}
	CHECK_EQ(WARP_CRUISE, w.phase);
	CHECK_EQ(WARP_SPEED_MAX, w.speed);
	check_streaks(&w);
}

// Cruising, it waits for the load, however long it takes: the ride covers it
static void it_cruises_until_the_load_is_done(void)
{
	warp w;

	warp_init(&w, SEED);
	for (int f = 0; f < WARP_SPOOL_FIELDS + WARP_CRUISE_MIN * 4; ++f)
		warp_step(&w);
	CHECK_EQ(WARP_CRUISE, w.phase);
	check_streaks(&w);
	warp_loaded(&w);
	warp_step(&w);
	CHECK_EQ(WARP_ARRIVE, w.phase);
}

// A load done at once still cruises WARP_CRUISE_MIN: the ride's never cut short
static void a_quick_load_still_cruises_a_while(void)
{
	warp w;
	int cruised = 0;

	warp_init(&w, SEED);
	warp_loaded(&w);
	while (w.phase != WARP_ARRIVE && cruised < 10000)
	{
		warp_step(&w);
		if (w.phase == WARP_CRUISE)
			++cruised;
	}
	CHECK_EQ(WARP_CRUISE_MIN, cruised); // the fields it ended cruising, the step that left not counted
}

// It slows, never speeding up, to a stop, and ends; done, it stays done
static void it_arrives_slowing_to_a_stop(void)
{
	warp w;
	int last = WARP_SPEED_MAX, fields = 0;

	warp_init(&w, SEED);
	warp_loaded(&w);
	while (w.phase != WARP_ARRIVE)
		warp_step(&w);
	while (!warp_done(&w) && fields < 1000)
	{
		CHECK(w.speed <= last);
		last = w.speed;
		warp_step(&w);
		++fields;
	}
	CHECK(warp_done(&w));
	CHECK_EQ(WARP_ARRIVE_FIELDS, fields);
	CHECK_EQ(0, w.speed);
	warp_step(&w);
	CHECK(warp_done(&w));
}

// The streaks are dots still and long rays at speed: the length is the speed's
static void streaks_stretch_with_speed(void)
{
	warp w;
	int head, tail;

	warp_init(&w, SEED);
	warp_streak_ends(&w, &w.streaks[0], &head, &tail);
	CHECK_EQ(WARP_DOT, tail - head);
	for (int f = 0; f < WARP_SPOOL_FIELDS; ++f)
		warp_step(&w);
	warp_streak_ends(&w, &w.streaks[0], &head, &tail);
	CHECK_EQ(WARP_SPEED_MAX * WARP_STRETCH, tail - head);
	CHECK_EQ(w.streaks[0].z, head);
}

// The same seed, the same ride (the films repeat); another seed, another
static void a_seed_gives_the_same_ride(void)
{
	warp a, b, c;
	int same = 1, differ = 0;

	warp_init(&a, SEED);
	warp_init(&b, SEED);
	warp_init(&c, SEED + 1);
	for (int f = 0; f < 200; ++f)
	{
		warp_step(&a);
		warp_step(&b);
		warp_step(&c);
	}
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		same &= a.streaks[i].x == b.streaks[i].x && a.streaks[i].z == b.streaks[i].z;
		differ |= a.streaks[i].x != c.streaks[i].x;
	}
	CHECK(same);
	CHECK(differ);
}

// Every colour of the list shows up, and a streak brightens as it comes nearer
static void its_colours_are_the_games_brighter_near(void)
{
	warp w;
	int seen[WARP_BASES] = {0};
	warp_streak s = {500, 0, WARP_FAR, 0};
	int r0, g0, b0, r1, g1, b1;

	warp_init(&w, SEED);
	for (int f = 0; f < 400; ++f)
	{
		warp_step(&w);
		for (int i = 0; i < WARP_STREAKS; ++i)
			seen[w.streaks[i].base] = 1;
	}
	for (int k = 0; k < WARP_BASES; ++k)
		CHECK(seen[k]);
	warp_colour(&s, &r0, &g0, &b0);
	s.z = WARP_NEAR;
	warp_colour(&s, &r1, &g1, &b1);
	CHECK_EQ(40 / 4, r0); // the cyan, a quarter far off
	CHECK_EQ(40, r1);	  // and all of it near
	CHECK_EQ(225, b1);
	CHECK(g1 > g0);
}

// Each gate's a square round the middle, the size asked, each turned WARP_GATE_TWIST on from the
// one made before it; they stay apart and come round again as you pass them
static void gates_are_turning_squares_you_fly_through(void)
{
	warp w;
	const int diagonal2 = 2 * WARP_GATE_HALF * WARP_GATE_HALF; // a corner's squared distance
	int made_before;

	warp_init(&w, SEED);
	for (int i = 0; i < WARP_GATES; ++i)
	{
		const warp_gate *g = &w.gates[i];

		for (int k = 0; k < 4; ++k)
		{
			const int d = g->x[k] * g->x[k] + g->y[k] * g->y[k];

			CHECK(d > diagonal2 - diagonal2 / 50 && d < diagonal2 + diagonal2 / 50); // within 2%
		}
		if (i > 0)
			CHECK_EQ(WARP_GATE_GAP, g->z - w.gates[i - 1].z);
	}
	// Gate 1 is gate 0 turned 3 degrees: its first corner a little further round (anticlockwise
	// in x, y: y grows where x shrinks)
	CHECK(w.gates[1].x[0] != w.gates[0].x[0]);
	CHECK(w.gates[1].y[0] < w.gates[0].y[0]);
	// Ride a while: every gate stays in the depth (one past you is round at the back)
	made_before = w.gate_twist;
	for (int f = 0; f < 600; ++f)
	{
		warp_step(&w);
		for (int i = 0; i < WARP_GATES; ++i)
			CHECK(w.gates[i].z >= WARP_NEAR && w.gates[i].z <= WARP_NEAR + WARP_GATES * WARP_GATE_GAP);
	}
	CHECK(w.gate_twist != made_before); // new ones were made, turned on
}

// The waves: flat bits at +-AMP and edges between them, all in the depth, running past with the ride
static void waves_are_square_and_run_past(void)
{
	warp w;
	warp_wave_line lines[WARP_WAVE_LINES];
	int n, flats = 0, edges = 0, first_z;

	warp_init(&w, SEED);
	for (int side = 0; side < 2; ++side)
	{
		n = warp_wave(&w, side, lines);
		CHECK(n > 20 && n <= WARP_WAVE_LINES);
		for (int i = 0; i < n; ++i)
		{
			const warp_wave_line *l = &lines[i];

			CHECK(l->z0 >= WARP_NEAR && l->z1 <= WARP_FAR && l->z0 <= l->z1);
			if (l->z0 == l->z1)
			{
				++edges;
				CHECK_EQ(-l->y0, l->y1); // from one level to the other
				CHECK(l->y1 == WARP_WAVE_AMP || l->y1 == -WARP_WAVE_AMP);
			}
			else
			{
				++flats;
				CHECK_EQ(l->y0, l->y1);
				CHECK(l->y0 == WARP_WAVE_AMP || l->y0 == -WARP_WAVE_AMP);
			}
		}
	}
	CHECK(flats > 40);
	CHECK(edges > 10); // it changes: a wave, not a line
	// Still, it stays; at speed, it runs towards you
	warp_wave(&w, 0, lines);
	first_z = lines[1].z0;
	for (int f = 0; f < WARP_SPOOL_FIELDS; ++f)
		warp_step(&w);
	CHECK(w.wave_travel > 0);
	n = warp_wave(&w, 0, lines);
	CHECK(n > 20);
	(void)first_z;
}

// Full all the way, then over the arrival's end it fades, never brightening, to black for its
// last WARP_DARK_FIELDS fields
static void it_fades_to_black_at_its_end(void)
{
	warp w;
	int last = 256, dark = 0;

	warp_init(&w, SEED);
	warp_loaded(&w);
	CHECK_EQ(256, warp_brightness(&w));
	while (!warp_done(&w))
	{
		const int b = warp_brightness(&w);

		CHECK(b >= 0 && b <= 256);
		if (w.phase != WARP_ARRIVE)
			CHECK_EQ(256, b);
		else
			CHECK(b <= last);
		last = b;
		if (warp_dark(&w))
			++dark;
		warp_step(&w);
	}
	CHECK_EQ(WARP_DARK_FIELDS, dark);
	CHECK(warp_dark(&w));
}

void run_warp_tests(void)
{
	RUN(it_starts_still_with_stars_all_through_the_depth);
	RUN(it_spools_up_to_full_speed);
	RUN(it_cruises_until_the_load_is_done);
	RUN(a_quick_load_still_cruises_a_while);
	RUN(it_arrives_slowing_to_a_stop);
	RUN(streaks_stretch_with_speed);
	RUN(a_seed_gives_the_same_ride);
	RUN(its_colours_are_the_games_brighter_near);
	RUN(gates_are_turning_squares_you_fly_through);
	RUN(waves_are_square_and_run_past);
	RUN(it_fades_to_black_at_its_end);
}
