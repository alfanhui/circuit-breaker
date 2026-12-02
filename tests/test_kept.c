#include "test.h"
#include "../src/game/kept.h"

/*
 * Backup RAM's kept state (game/kept.h): the floor you stand on, the walls you can't see, the
 * square round him you can't walk into, and the rain: always falling, always near you or in his
 * light, every drop splashing on the floor and starting again
 */

#define FLOOR 120

static kept place(void)
{
	kept k;
	world_point c = {1000, -2000};

	kept_place(&k, c, FLOOR);
	return k;
}

// The floor's under you from the start to its edges; past them a wall; round him a block
static void the_floor_is_walled_and_he_is_kept_clear(void)
{
	const kept k = place();
	walker_area a;
	const world_point s = kept_start(&k);

	CHECK(kept_area(&k, &a));
	CHECK_EQ(FLOOR, walker_area_height(&a, s.x, s.y));
	CHECK_EQ(k.centre.y + KEPT_START, s.y);
	CHECK_EQ(FLOOR, walker_area_height(&a, k.centre.x + KEPT_FLOOR_HALF - 1, k.centre.y));
	CHECK(walker_area_height(&a, k.centre.x + KEPT_FLOOR_HALF + 10, k.centre.y) >= FLOOR + KEPT_WALL_HIGH);
	CHECK(walker_area_height(&a, k.centre.x, k.centre.y - KEPT_FLOOR_HALF - 10) >= FLOOR + KEPT_WALL_HIGH);
	CHECK(walker_area_height(&a, k.centre.x, k.centre.y) >= FLOOR + KEPT_WALL_HIGH);
	CHECK_EQ(FLOOR, walker_area_height(&a, k.centre.x, k.centre.y + KEPT_CLEAR + 2));
	CHECK(walker_area_height(&a, k.centre.x + KEPT_STAGE - 2, k.centre.y) >= FLOOR + KEPT_WALL_HIGH); // his line's end
	CHECK_EQ(FLOOR, walker_area_height(&a, k.centre.x + KEPT_STAGE + 2, k.centre.y));
}

static void check_drop(const kept *k, const kept_drop *d, world_point eye, int settled)
{
	const int ex = d->x - eye.x, ey = d->y - eye.y, cx = d->x - k->centre.x, cy = d->y - k->centre.y;
	const int near_eye = ex >= -KEPT_RAIN_RADIUS && ex < KEPT_RAIN_RADIUS && ey >= -KEPT_RAIN_RADIUS && ey < KEPT_RAIN_RADIUS;
	const int near_him = cx >= -KEPT_LIGHT_RADIUS && cx < KEPT_LIGHT_RADIUS && cy >= -KEPT_LIGHT_RADIUS && cy < KEPT_LIGHT_RADIUS;

	CHECK(near_eye || near_him || !settled); // (just after you've moved, the old drops still fall)
	CHECK(d->z >= 0 && d->z <= KEPT_RAIN_TOP);
	CHECK(d->splash <= KEPT_SPLASH_FIELDS);
	CHECK_EQ(cx * cx + cy * cy < KEPT_LIGHT_RADIUS * KEPT_LIGHT_RADIUS, d->in_light);
}

// It rains for ever: drops fall, splash and start again; some are always in his light; you can
// walk about and it rains round you
static void it_rains_round_you_and_in_his_light(void)
{
	const kept k = place();
	world_point eye = kept_start(&k);
	kept_rain r;
	int splashes = 0, restarts = 0;

	kept_rain_init(&r, &k, eye, 77u);
	for (int field = 0; field < 600; ++field)
	{
		int lit = 0, falling = 0;

		if (field == 300)
			eye.x = (short)(eye.x + 200); // walked off to one side
		for (int i = 0; i < KEPT_DROPS; ++i)
		{
			const int z = r.drops[i].z;

			check_drop(&k, &r.drops[i], eye, field < 300 || field > 300 + 40);
			lit += r.drops[i].in_light;
			falling += r.drops[i].splash == 0;
			(void)z;
		}
		CHECK(lit >= KEPT_DROPS / 8);
		CHECK(falling > KEPT_DROPS / 2);
		{
			kept_rain before = r;

			kept_rain_step(&r, &k, eye);
			for (int i = 0; i < KEPT_DROPS; ++i)
			{
				const kept_drop *a = &before.drops[i], *b = &r.drops[i];

				if (a->splash == 0 && b->splash > 0)
					++splashes;
				else if (a->splash == 0)
					CHECK_EQ(a->z - KEPT_RAIN_SPEED, b->z); // falling, steadily
				if (a->splash == 1)
				{
					CHECK_EQ(KEPT_RAIN_TOP, b->z); // started again at the top
					++restarts;
				}
			}
		}
	}
	CHECK(splashes > 1000);
	CHECK(restarts > 1000);
}

// The same seed, the same rain (the films)
static void a_seed_gives_the_same_rain(void)
{
	const kept k = place();
	const world_point eye = kept_start(&k);
	kept_rain a, b;

	kept_rain_init(&a, &k, eye, 5u);
	kept_rain_init(&b, &k, eye, 5u);
	for (int f = 0; f < 100; ++f)
	{
		kept_rain_step(&a, &k, eye);
		kept_rain_step(&b, &k, eye);
	}
	for (int i = 0; i < KEPT_DROPS; ++i)
	{
		CHECK_EQ(a.drops[i].x, b.drops[i].x);
		CHECK_EQ(a.drops[i].z, b.drops[i].z);
	}
}

void run_kept_tests(void)
{
	RUN(the_floor_is_walled_and_he_is_kept_clear);
	RUN(it_rains_round_you_and_in_his_light);
	RUN(a_seed_gives_the_same_rain);
}
