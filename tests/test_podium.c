#include "test.h"
#include "../src/game/podium.h"

/*
 * The podium's hands (game/podium.h): at rest where they're put, a press nudges the hand that made
 * it, a little (very subtle: the user, 2026-11-28), and it settles back: past its rest once, barely,
 * within a quarter of a second
 */

// At rest: the left hand left of the middle, the right one right, both ahead on the top
static void at_rest_on_the_top(void)
{
	podium p;
	body_point h[2];

	podium_init(&p);
	podium_hands(&p, h);
	CHECK(h[0].x < 0 && h[1].x > 0);
	CHECK_EQ(PODIUM_HAND_AHEAD * BODY_SUB, h[0].y);
	CHECK(h[0].z >= PODIUM_HAND_UP * BODY_SUB && h[0].z <= PODIUM_HAND_UP * BODY_SUB + 4);
	// Breathing only: never more than a quarter of a unit, with nothing pressed
	for (int f = 0; f < 600; ++f)
	{
		podium_step(&p, 0, 0, false);
		podium_hands(&p, h);
		CHECK(h[1].z >= PODIUM_HAND_UP * BODY_SUB && h[1].z <= PODIUM_HAND_UP * BODY_SUB + 4);
		CHECK_EQ(PODIUM_HAND_X * BODY_SUB, h[1].x);
	}
}

// A d-pad press right: the left hand goes right a little, past its rest coming back (under a quarter
// as far), and settles. The right hand doesn't move
static void a_press_nudges_a_little(void)
{
	podium p;
	body_point h[2];
	int most = 0, least = 0, crossings = 0, was = 0, settled = -1;

	podium_init(&p);
	podium_step(&p, 1, 0, false);
	for (int f = 0; f < 150; ++f)
	{
		const int x = p.off[0][0];

		most = x > most ? x : most;
		least = x < least ? x : least;
		crossings += (x > 0) != (was > 0) && x != 0 && was != 0;
		was = x;
		// Settled: from here on it's under a sixteenth of a unit off (nothing the body sees)
		if (x > -PODIUM_SUB / 16 && x < PODIUM_SUB / 16)
		{
			if (settled < 0)
				settled = f;
		}
		else
			settled = -1;
		podium_hands(&p, h);
		CHECK_EQ(PODIUM_HAND_X * BODY_SUB, h[1].x);
		podium_step(&p, 0, 0, false);
	}
	CHECK(most >= PODIUM_SUB / 5 && most <= PODIUM_SUB / 2); // a fifth to a half of a unit (a unit's ~2.3 cm)
	CHECK(least < 0 && -least * 4 < most); // past its rest, under a quarter as far
	CHECK(crossings <= 3); // no wobbling on
	CHECK(settled >= 0 && settled <= 15); // within a quarter of a second
	printf("  nudge: out %d, back %d (x256), %d crossings, settled at frame %d\n", most, -least, crossings, settled);
}

// A button: the right hand dips, the left one stays; up on the d-pad: the left hand away from you
static void a_button_dips_the_right_hand(void)
{
	podium p;
	int low = 0, far = 0;

	podium_init(&p);
	podium_step(&p, 0, 1, true);
	for (int f = 0; f < 20; ++f)
	{
		low = p.off[1][2] < low ? p.off[1][2] : low;
		far = p.off[0][1] > far ? p.off[0][1] : far;
		CHECK_EQ(0, p.off[0][2]);
		CHECK_EQ(0, p.off[1][0]);
		podium_step(&p, 0, 0, false);
	}
	CHECK(low <= -PODIUM_SUB / 8 && low >= -PODIUM_SUB / 2);
	CHECK(far >= PODIUM_SUB / 5);
	// ... and it lands: what it comes back up past its rest is under a third of the dip (a lighter
	// spring threw it back higher than it went down, and the press read as a lift: cd_podium.steps)
	{
		int high = 0;

		for (int f = 0; f < 60; ++f)
		{
			high = p.off[1][2] > high ? p.off[1][2] : high;
			podium_step(&p, 0, 0, false);
		}
		CHECK(high * 3 < -low);
		printf("  press: down %d, back up %d (x256)\n", -low, high);
	}
}

// Pressed and pressed again, fast (a held direction repeats): it stays bounded, under a unit
static void held_presses_stay_bounded(void)
{
	podium p;

	podium_init(&p);
	for (int f = 0; f < 600; ++f)
	{
		podium_step(&p, (f & 3) == 0 ? 1 : 0, (f & 7) == 0 ? -1 : 0, (f & 5) == 0);
		for (int h = 0; h < 2; ++h)
			for (int a = 0; a < 3; ++a)
				CHECK(p.off[h][a] > -PODIUM_SUB && p.off[h][a] < PODIUM_SUB);
	}
}

void run_podium_tests(void)
{
	RUN(at_rest_on_the_top);
	RUN(a_press_nudges_a_little);
	RUN(a_button_dips_the_right_hand);
	RUN(held_presses_stay_bounded);
}
