#include "test.h"
#include "../src/game/lift.h"

#define LOW (-1400)
#define HIGH 3850

static void run(lift *l, int frames, bool on_pad)
{
	for (int i = 0; i < frames; ++i)
		lift_update(l, on_pad);
}

static void walking_over_the_pad_does_not_take_you(void)
{
	lift l;

	lift_init(&l, LOW, HIGH);
	run(&l, LIFT_ARM_FRAMES - 1, true);
	CHECK(!lift_carries(&l));
	run(&l, 1, false); // stepped off in time
	CHECK_EQ(LIFT_WAITING, l.state);
	// And the wait starts again from nothing next time
	run(&l, LIFT_ARM_FRAMES - 1, true);
	CHECK(!lift_carries(&l));
	CHECK_EQ(LOW, lift_height(&l));
}

// Up, then held at the top for as long as you're up there (the CD block's room, game/cd_room.h):
// you're off it, walking, until it's sent down
static void standing_on_it_takes_you_up_and_back(void)
{
	lift l;

	lift_init(&l, LOW, HIGH);
	run(&l, LIFT_ARM_FRAMES, true);
	CHECK_EQ(LIFT_UP, l.state);
	CHECK(lift_carries(&l));
	CHECK_EQ(LOW, lift_height(&l));
	run(&l, LIFT_RIDE_FRAMES / 2, true);
	CHECK_EQ((LOW + HIGH) / 2, lift_height(&l)); // halfway in half the time
	run(&l, LIFT_RIDE_FRAMES / 2, true);
	CHECK_EQ(LIFT_HELD, l.state);
	CHECK_EQ(HIGH, lift_height(&l));
	CHECK(!lift_carries(&l)); // up: free to step off into the room
	run(&l, 3600, false);	  // a minute up there, off the pad
	CHECK_EQ(LIFT_HELD, l.state);
	CHECK_EQ(HIGH, lift_height(&l));
	lift_send_down(&l);
	CHECK_EQ(LIFT_CALLED, l.state);
	lift_loaded(&l);
	CHECK_EQ(LIFT_DOWN, l.state);
	CHECK(lift_carries(&l));
	run(&l, LIFT_RIDE_FRAMES, true);
	CHECK_EQ(LIFT_ARRIVED, l.state);
	CHECK_EQ(LOW, lift_height(&l));
	CHECK(!lift_carries(&l));
}

/*
 * Sent down, it waits at the top for the city below to be loaded, however long that is: you're
 * held on it (it carries you) at the top. A second call changes nothing; told it's loaded, it goes
 */
static void called_down_it_waits_for_the_city(void)
{
	lift l;

	lift_init(&l, LOW, HIGH);
	run(&l, LIFT_ARM_FRAMES + LIFT_RIDE_FRAMES, true);
	CHECK_EQ(LIFT_HELD, l.state);
	lift_send_down(&l);
	for (int f = 0; f < 600; ++f)
	{
		lift_update(&l, true);
		lift_send_down(&l); // (A pressed again: nothing)
		CHECK_EQ(LIFT_CALLED, l.state);
		CHECK_EQ(HIGH, lift_height(&l));
		CHECK(lift_carries(&l));
	}
	lift_loaded(&l);
	CHECK_EQ(LIFT_DOWN, l.state);
	lift_loaded(&l); // (loaded again, on its way: nothing)
	CHECK_EQ(LIFT_DOWN, l.state);
	run(&l, 30, true); // (eased: the first frames move it under a unit)
	CHECK(lift_height(&l) < HIGH);
}

// It eases away and eases in: never a jump, slow at both ends, never backwards
static void the_ride_is_smooth(void)
{
	lift l;
	int was, fastest = 0;

	lift_init(&l, LOW, HIGH);
	run(&l, LIFT_ARM_FRAMES, true);
	was = lift_height(&l);
	for (int i = 0; i < LIFT_RIDE_FRAMES; ++i)
	{
		int now, step;

		lift_update(&l, true);
		now = lift_height(&l);
		step = now - was;
		CHECK(step >= 0);
		CHECK(step <= 17); // 1.5 x the average 10.25, and the rounding
		if (i < 8 || i >= LIFT_RIDE_FRAMES - 8)
			CHECK(step <= 2);
		if (step > fastest)
			fastest = step;
		was = now;
	}
	CHECK(fastest >= 14);
	CHECK_EQ(HIGH, was);
}

// Back down, it stays put while you're still on the pad, and goes again once you've been off it
static void it_waits_for_you_to_step_off(void)
{
	lift l;

	lift_init(&l, LOW, HIGH);
	run(&l, LIFT_ARM_FRAMES + LIFT_RIDE_FRAMES, true);
	lift_send_down(&l);
	lift_loaded(&l);
	run(&l, LIFT_RIDE_FRAMES, true);
	CHECK_EQ(LIFT_ARRIVED, l.state);
	run(&l, 600, true);
	CHECK_EQ(LIFT_ARRIVED, l.state);
	run(&l, 1, false);
	CHECK_EQ(LIFT_WAITING, l.state);
	run(&l, LIFT_ARM_FRAMES, true);
	CHECK_EQ(LIFT_UP, l.state);
}

// Sent down only from the top: not while it's waiting, arming or on its way
static void it_goes_down_only_from_the_top(void)
{
	lift l;

	lift_init(&l, LOW, HIGH);
	lift_send_down(&l);
	CHECK_EQ(LIFT_WAITING, l.state);
	run(&l, LIFT_ARM_FRAMES + 10, true);
	lift_send_down(&l);
	CHECK_EQ(LIFT_UP, l.state);
	CHECK_EQ(10, l.frames); // its ride undisturbed
	lift_loaded(&l); // (nor told it's loaded: not called)
	CHECK_EQ(LIFT_UP, l.state);
}

void run_lift_tests(void)
{
	RUN(walking_over_the_pad_does_not_take_you);
	RUN(standing_on_it_takes_you_up_and_back);
	RUN(called_down_it_waits_for_the_city);
	RUN(the_ride_is_smooth);
	RUN(it_waits_for_you_to_step_off);
	RUN(it_goes_down_only_from_the_top);
}
