#include "test.h"
#include "../src/game/landing.h"
#include "../src/game/body.h"
#include "../src/game/walker.h"

/*
 * Off the data bus (game/landing.h): the camera from behind you into your head, your body
 * appearing, pulled, down on a knee; and it always ends with the camera exactly at your eye
 */

static void it_starts_behind_you_with_nothing_to_see(void)
{
	landing l;
	int dx, dy;

	landing_start(&l);
	CHECK(landing_on(&l));
	CHECK_EQ(LANDING_BACK, landing_back(&l));
	CHECK(!landing_inside(&l));
	CHECK_EQ(0, landing_glow(&l));
	CHECK_EQ(WALKER_EYE, landing_eye(&l));
	CHECK_EQ(BODY_MOVING, landing_body_mode(&l));
	// Facing north (-y): the camera's south of you, so it's taken off y the way you face
	landing_behind(&l, 0, &dx, &dy);
	CHECK_EQ(0, dx);
	CHECK_EQ(-LANDING_BACK, dy);
}

// The body brightens out of nothing, then holds at full
static void the_body_appears(void)
{
	landing l;
	int last = -1;

	landing_start(&l);
	while (l.phase == LANDING_APPEAR)
	{
		const int glow = landing_glow(&l);

		CHECK(glow >= last && glow <= 256);
		last = glow;
		landing_step(&l);
	}
	CHECK_EQ(256, last);
	CHECK_EQ(256, landing_glow(&l));
}

// Pulled: the camera only ever comes nearer, quicker as it goes, and is inside your head by its end
static void the_camera_is_sucked_in(void)
{
	landing l;
	int last = LANDING_BACK, step_was = 0;
	bool went_inside = false;

	landing_start(&l);
	while (l.phase == LANDING_APPEAR)
		landing_step(&l);
	while (l.phase == LANDING_PULL)
	{
		const int back = landing_back(&l), step = last - back;

		CHECK_EQ(BODY_PULLED, landing_body_mode(&l));
		CHECK(back <= last);
		CHECK(step >= step_was - 1); // (rounding) never slowing
		went_inside |= landing_inside(&l);
		step_was = step;
		last = back;
		landing_step(&l);
	}
	CHECK(went_inside);
	CHECK(step_was > 4); // a hard pull at the end: the last field's over 4 units
	CHECK_EQ(0, landing_back(&l));
	CHECK(landing_inside(&l));
}

// Down on the knee: the eye falls to LANDING_KNEEL_EYE, never below, looking down; then it's over
static void it_drops_onto_a_knee(void)
{
	landing l;
	int last = WALKER_EYE;

	landing_start(&l);
	while (l.phase != LANDING_KNEEL)
		landing_step(&l);
	while (l.phase == LANDING_KNEEL)
	{
		const int eye = landing_eye(&l);

		CHECK_EQ(BODY_KNEEL, landing_body_mode(&l));
		CHECK(landing_looks_down(&l));
		CHECK(eye <= last && eye >= LANDING_KNEEL_EYE);
		last = eye;
		landing_step(&l);
	}
	CHECK_EQ(LANDING_KNEEL_EYE, last);
	CHECK(!landing_on(&l));
	CHECK(!landing_looks_down(&l));
}

// However it ends, played out or skipped, at any field: the camera's at your eye (nothing to
// snap when the walker takes over), whichever way you face
static void it_always_ends_at_your_eye(void)
{
	for (int skip_at = 0; skip_at < 200; skip_at += 7)
	{
		landing l;
		int fields = 0, dx, dy;

		landing_start(&l);
		for (int i = 0; i < skip_at && landing_on(&l); ++i)
		{
			landing_step(&l);
			++fields;
		}
		landing_skip(&l);
		CHECK(!landing_on(&l));
		for (int yaw = 0; yaw < 0x10000; yaw += 0x1234)
		{
			landing_behind(&l, yaw, &dx, &dy);
			CHECK_EQ(0, dx);
			CHECK_EQ(0, dy);
		}
		CHECK(fields <= skip_at);
	}
	{
		landing l;
		int n = 0;

		landing_start(&l);
		while (landing_on(&l))
		{
			landing_step(&l);
			++n;
		}
		CHECK_EQ(LANDING_APPEAR_FIELDS + LANDING_PULL_FIELDS + LANDING_KNEEL_FIELDS, n);
		CHECK_EQ(0, landing_back(&l));
	}
}

// The camera's distance, turned: the same length whichever way (within the rounding)
static void behind_is_the_way_you_face(void)
{
	landing l;

	landing_start(&l);
	for (int yaw = 0; yaw < 0x10000; yaw += 0x0800)
	{
		int dx, dy;

		landing_behind(&l, yaw, &dx, &dy);
		CHECK(dx * dx + dy * dy <= LANDING_BACK * LANDING_BACK + 2 * LANDING_BACK);
		CHECK(dx * dx + dy * dy >= LANDING_BACK * LANDING_BACK - 4 * LANDING_BACK);
	}
	{
		int dx, dy;

		landing_behind(&l, 0x4000, &dx, &dy); // facing east (walker.h: -x)
		CHECK_EQ(-LANDING_BACK, dx);
		CHECK_EQ(0, dy);
	}
}

void run_landing_tests(void)
{
	RUN(it_starts_behind_you_with_nothing_to_see);
	RUN(the_body_appears);
	RUN(the_camera_is_sucked_in);
	RUN(it_drops_onto_a_knee);
	RUN(it_always_ends_at_your_eye);
	RUN(behind_is_the_way_you_face);
}
