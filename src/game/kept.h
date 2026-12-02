#ifndef __KEPT_H__
#define __KEPT_H__

#include <stdbool.h>
#include "world.h"
#include "walker.h"

/*
 * Backup RAM's kept state (docs/STORY.md, "Backup RAM in detail"): an old save, and in it Zhou
 * Xuefeng performing his forms alone, under one light, in the rain. The first slice (the user,
 * 2026-11-30: "Create a new area, we will do the silhouette fight dance first"): you stand on a
 * dark floor in the void and watch him; the fight comes later.
 *
 * Pure C, unit-tested on the PC (tests/test_kept.c): where the place is, what you can walk on, and
 * the rain. kept_draw.c draws it (his model, cd/ZHOU.JOM, is made by tools/make_zhou.py); input.c
 * takes you in and out.
 *
 * The place, round its centre (where Zhou stands): a square floor KEPT_FLOOR_HALF each way at the
 * floor's height, in the dark. You can't walk off it (walls you don't see: the dark beyond is
 * nothing, not a drop), nor onto his stage: his form travels along a line, east and west of the
 * centre and back (KEPT_STAGE each way, KEPT_CLEAR either side, a block). You start KEPT_START
 * south of it, facing him.
 *
 * The rain: KEPT_DROPS drops falling round your eye, each a short line (kept_draw.c), respawned
 * above you once they reach the floor. The ones in his light (KEPT_LIGHT_RADIUS round him) shine;
 * the rest are a dim grey you see only against the light. Some always fall in the light itself
 * (every fourth drop's respawned there, whatever your distance), so the light's cone is always
 * full of rain.
 */

#define KEPT_FLOOR_HALF 360	  // the floor's half width (world units: 8 m each way)
#define KEPT_WALL 40		  // the walls round it you don't see: blocks, not climbed
#define KEPT_WALL_HIGH 400	  // (higher than any vault: walker.h)
#define KEPT_CLEAR 34		  // how far either side of his line you can't walk (his stage: game/kept.c)
#define KEPT_STAGE 125		  // and how far along it, either way from the centre (his form travels ~85 each
							  // way, tools/make_zhou.py: his feet and kicks reach past that)
#define KEPT_START 230		  // you start this far south of him (his whole line in view: the FOV's 75 degrees)

#define KEPT_DROPS 128
#define KEPT_RAIN_TOP 150	  // drops start this high over the floor
#define KEPT_RAIN_RADIUS 256 // round your eye (a power of two: a mask picks the place, no division)
#define KEPT_RAIN_SPEED 9	  // units a field (heavy rain: ~5.4 m a second at the game's scale)
#define KEPT_DROP_LENGTH 14	  // a drop's streak: how far it falls in ~1.5 fields (the eye's blur)
#define KEPT_LIGHT_RADIUS 64 // his light's pool round him
#define KEPT_SPLASH_FIELDS 6 // a drop that's hit the floor shows as a splash this long

typedef struct
{
	world_point centre; // where he stands
	int floor_z;		// the floor's height
} kept;

typedef struct
{
	short x, y, z;			// where its lower end is (z over the floor)
	unsigned char splash;	// > 0: it's hit the floor, a splash for this many more fields
	unsigned char in_light; // falling in his light
} kept_drop;

typedef struct
{
	kept_drop drops[KEPT_DROPS];
	unsigned int seed; // its own random numbers: the same rain every time (tests, films)
} kept_rain;

// The place round a centre (where he'll stand) at a floor's height
void kept_place(kept *k, world_point centre, int floor_z);

// Where you start: KEPT_START south of him, facing him (north: yaw 0)
world_point kept_start(const kept *k);

// What you can walk on: the floor, its unseen walls, the square kept clear round him
bool kept_area(const kept *k, walker_area *area);

// The rain from the start: drops all through the height, round the eye
void kept_rain_init(kept_rain *r, const kept *k, world_point eye, unsigned int seed);

// One field: every drop falls; one at the floor splashes, then starts again above you (or in his light)
void kept_rain_step(kept_rain *r, const kept *k, world_point eye);

#endif
