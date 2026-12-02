#include "test.h"
#include "../src/game/tube_light.h"

/*
 * The CD block room's strip lights (game/tube_light.h): dark until switched on, then each tube's
 * strikes, out of step with the other's, until both hold. The same every time
 */

// Off: nothing lights, nothing strikes, however long
static void off_they_stay_dark(void)
{
	tube_lights t;

	tube_lights_off(&t);
	for (int f = 0; f < 600; ++f)
	{
		tube_lights_step(&t);
		CHECK_EQ(0, t.level[TUBE_LIGHT_PANEL]);
		CHECK_EQ(0, t.level[TUBE_LIGHT_HATCH]);
		CHECK_EQ(0, t.struck);
		CHECK(!t.lit);
	}
}

/*
 * Switched on: the hatch's tube strikes first, a moment after you're up, and the panel's after it.
 * Each flickers (strikes more than once: tries that go out) and within 2.5 s both are full and hold.
 * The strikes are what the sound plays, one tink a frame: counted here as the scripts have them
 * (panel 5, hatch 4), and never both tubes on the same frame (one of them would be silent)
 */
static void they_flicker_on_and_hold(void)
{
	tube_lights t;
	int strikes[TUBE_LIGHT_TUBES] = {0, 0};
	int first[TUBE_LIGHT_TUBES] = {-1, -1};

	tube_lights_off(&t);
	tube_lights_switch_on(&t);
	for (int f = 0; f < 150; ++f)
	{
		tube_lights_step(&t);
		CHECK(t.struck != 3);
		for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
			if (t.struck & (i == 0 ? 1 : 2))
			{
				++strikes[i];
				if (first[i] < 0)
					first[i] = f;
				CHECK(t.level[i] >= TUBE_LIGHT_STRIKE); // a strike is a flash
			}
	}
	CHECK_EQ(5, strikes[TUBE_LIGHT_PANEL]);
	CHECK_EQ(4, strikes[TUBE_LIGHT_HATCH]);
	CHECK(first[TUBE_LIGHT_HATCH] >= 20);
	CHECK(first[TUBE_LIGHT_HATCH] < first[TUBE_LIGHT_PANEL]);
	CHECK_EQ(TUBE_LIGHT_FULL, t.level[TUBE_LIGHT_PANEL]);
	CHECK_EQ(TUBE_LIGHT_FULL, t.level[TUBE_LIGHT_HATCH]);
	CHECK(t.lit);
}

/*
 * On, for a minute: the panel's tube never moves from full; the hatch's dips now and then, but
 * never so far it strikes again (no tink in the middle of your puzzle), and it's back each time
 */
static void once_on_only_the_tired_one_dips(void)
{
	tube_lights t;
	int dips = 0;

	tube_lights_off(&t);
	tube_lights_switch_on(&t);
	for (int f = 0; f < 150; ++f)
		tube_lights_step(&t);
	for (int f = 0; f < 3600; ++f)
	{
		const int before = t.level[TUBE_LIGHT_HATCH];

		tube_lights_step(&t);
		CHECK_EQ(TUBE_LIGHT_FULL, t.level[TUBE_LIGHT_PANEL]);
		CHECK(t.level[TUBE_LIGHT_HATCH] >= TUBE_LIGHT_STRIKE);
		CHECK_EQ(0, t.struck);
		CHECK(t.lit);
		if (before == TUBE_LIGHT_FULL && t.level[TUBE_LIGHT_HATCH] < TUBE_LIGHT_FULL)
			++dips;
	}
	CHECK(dips >= 5 && dips <= 8); // every ~9 s
}

// Switching on again while on doesn't start it over; off then on plays the same flicker again
static void every_arrival_is_the_same(void)
{
	tube_lights t;
	unsigned char first[90][TUBE_LIGHT_TUBES];

	tube_lights_off(&t);
	tube_lights_switch_on(&t);
	for (int f = 0; f < 90; ++f)
	{
		tube_lights_step(&t);
		first[f][0] = t.level[0];
		first[f][1] = t.level[1];
		tube_lights_switch_on(&t); // (does nothing: already on)
	}
	tube_lights_off(&t);
	tube_lights_switch_on(&t);
	for (int f = 0; f < 90; ++f)
	{
		tube_lights_step(&t);
		CHECK_EQ(first[f][0], t.level[0]);
		CHECK_EQ(first[f][1], t.level[1]);
	}
}

void run_tube_light_tests(void)
{
	RUN(off_they_stay_dark);
	RUN(they_flicker_on_and_hold);
	RUN(once_on_only_the_tired_one_dips);
	RUN(every_arrival_is_the_same);
}
