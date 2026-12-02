#include "kept.h"

void kept_place(kept *k, world_point centre, int floor_z)
{
	k->centre = centre;
	k->floor_z = floor_z;
}

world_point kept_start(const kept *k)
{
	world_point p = k->centre;

	p.y = (short)(p.y + KEPT_START); // (south is +y: walker.h's yaw 0 faces north, -y)
	return p;
}

bool kept_area(const kept *k, walker_area *area)
{
	const int x0 = k->centre.x - KEPT_FLOOR_HALF, x1 = k->centre.x + KEPT_FLOOR_HALF;
	const int y0 = k->centre.y - KEPT_FLOOR_HALF, y1 = k->centre.y + KEPT_FLOOR_HALF;
	const int top = k->floor_z + KEPT_WALL_HIGH;

	walker_area_clear(area);
	// The floor, then its four walls outside it (each a block too high to vault or climb), then the
	// stage he moves along: a block on the floor, as high
	return walker_area_add_roof(area, x0, y0, x1, y1, k->floor_z) &&
		   walker_area_add_roof(area, x0 - KEPT_WALL, y0 - KEPT_WALL, x0, y1 + KEPT_WALL, top) &&
		   walker_area_add_roof(area, x1, y0 - KEPT_WALL, x1 + KEPT_WALL, y1 + KEPT_WALL, top) &&
		   walker_area_add_roof(area, x0, y0 - KEPT_WALL, x1, y0, top) &&
		   walker_area_add_roof(area, x0, y1, x1, y1 + KEPT_WALL, top) &&
		   walker_area_add_roof(area, k->centre.x - KEPT_STAGE, k->centre.y - KEPT_CLEAR, k->centre.x + KEPT_STAGE,
								k->centre.y + KEPT_CLEAR, top);
}

// The next random number (a linear congruential generator, as warp.c's)
static unsigned int next_random(kept_rain *r)
{
	r->seed = r->seed * 1664525u + 1013904223u;
	return r->seed;
}

// A place round a point, from -RADIUS to RADIUS - 1 each way: 9 bits of a random number each (the
// radius is 256: a mask and a subtraction, no division). Round him, a quarter of that (two bits
// fewer: the light's pool, 64)
static void scatter(kept_rain *r, kept_drop *d, world_point round, bool in_pool)
{
	const unsigned int n = next_random(r);
	const unsigned int mask = in_pool ? (KEPT_RAIN_RADIUS >> 1) - 1 : 2 * KEPT_RAIN_RADIUS - 1;
	const int half = in_pool ? KEPT_RAIN_RADIUS >> 2 : KEPT_RAIN_RADIUS;

	d->x = (short)(round.x + (int)((n >> 7) & mask) - half);
	d->y = (short)(round.y + (int)((n >> 18) & mask) - half);
}

// In his light: inside the pool's circle (its squared distance against the squared radius: no square root)
static unsigned char lit(const kept *k, const kept_drop *d)
{
	const int dx = d->x - k->centre.x, dy = d->y - k->centre.y;

	return (unsigned char)(dx * dx + dy * dy < KEPT_LIGHT_RADIUS * KEPT_LIGHT_RADIUS);
}

// Where a new drop starts: round your eye, or (every fourth) round him, in his light's pool
static void respawn(kept_rain *r, const kept *k, kept_drop *d, world_point eye, int index)
{
	if ((index & 3) == 0)
		scatter(r, d, k->centre, true);
	else
		scatter(r, d, eye, false);
	d->in_light = lit(k, d);
}

void kept_rain_init(kept_rain *r, const kept *k, world_point eye, unsigned int seed)
{
	r->seed = seed;
	for (int i = 0; i < KEPT_DROPS; ++i)
	{
		kept_drop *d = &r->drops[i];

		respawn(r, k, d, eye, i);
		d->z = (short)((next_random(r) >> 24) * KEPT_RAIN_TOP >> 8); // all through the height
		d->splash = 0;
	}
}

void kept_rain_step(kept_rain *r, const kept *k, world_point eye)
{
	for (int i = 0; i < KEPT_DROPS; ++i)
	{
		kept_drop *d = &r->drops[i];

		if (d->splash > 0)
		{
			// On the floor: the splash dies away, then it's a new drop at the top
			if (--d->splash == 0)
			{
				respawn(r, k, d, eye, i);
				d->z = KEPT_RAIN_TOP;
			}
			continue;
		}
		d->z = (short)(d->z - KEPT_RAIN_SPEED);
		if (d->z <= 0)
		{
			d->z = 0;
			d->splash = KEPT_SPLASH_FIELDS;
		}
	}
}
