#include "york.h"
#include "boxman.h" // BOXMAN_SUB: the climb's feet
#include "../utils/fastmath.h" // ASR: the litter's whole units

/*
 * The flat colours: the load-in's flat pass, the faces past the textured distance, and the faces
 * that are only ever flat. Night colours: the town's lit by its street lamps, the Bar and the
 * Minster by their floodlights. Muted, as a heritage street's paint is (the user, 2026-12-09: "The
 * whole colour pallet needs to be adjusted to be more realistic"): tools/make_york.py's textures
 * the same
 */
const unsigned int york_look_colour[YORK_LOOKS] = {
	0x4A4C50, // cobbles: wet grey
	0x4C4A46, // the staith's flags
	0x6A4234, // red brick
	0x7C786A, // limestone
	0x8C8676, // cream render
	0x5E666E, // blue render
	0x5C3A30, // Georgian brick
	0x8A8472, // timber-framed: limewash and oak
	0x6A4234, // (the same lit: far off, the window's too small to see)
	0x7C786A,
	0x8C8676,
	0x5E666E,
	0x5C3A30,
	0x8A8472,
	0x3A3630, // a shop's front, shut
	0x5C5A54, // a pavement's flags
	0x3A3630, // weeds and grime at a stall riser's foot: the shop's (flat, they're not there)
	0x4A4C50, // a drain: the cobbles' (the same)
	0x7C786A, // limestone blocks
	0x14181E, // a window's glass
	0xB89A68, // lit
	0x5C5850, // a front door (its stone surround and its paint: its tint)
	0xC8A672, // a lit doorway
	0x8A8472, // a gable
	0x1E2220, // railings
	0xA49A80, // magnesian limestone, floodlit
	0x28362E, // a hanging sign: green
	0x4C2C2A, // oxblood
	0x8A4A34, // the phone box: its red and its lit glass
	0x1E1E20, // a litter bin
	0x3A3C3E, // a bicycle (see-through: never flat)
	0x1C2028, // a puddle (the same)
	0x8A8880, // a newspaper
	0x46506A, // a crisp packet
	0x5A4226, // a leaf
	0xFFD890, // a lamp's halo (see-through: never flat)
	0x060608, // a shadow (the same)
	0x2C2E32, // the road's tiles: tarmac (their markings too small to see far off)
	0x2C2E32,
	0x2C2E32,
	0x2C2E32,
	0x2C2E32,
	0x2C2E32,
	0x18181A, // a traffic signal's head
	0x18181A, // the crossing's box
	0xA8A8A0, // a bus stop's flag
	0xA8A8A0, // the pedestrian zone's sign
	0x30508A, // a parking sign
	0xB0B0A8, // the name plates
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0xB0B0A8,
	0x5A5852, // stone
	0x26282E, // slate
	0x3E2822, // pantiles
	0x0E1418, // the river
	0xC8B890, // floodlit stone, far off
	0x82241C, // the phone box's roof, the pillar box
	0x101012, // a gate, a lane
	0x2A3E26, // grass at night
	0x26382E, // a shopfront's paint: dark green
	0x4A2A28, // oxblood
	0x252D38, // navy
	0x1A1A1C, // black
	0x5E5A50, // putty
	0x7A7870, // a kerb
	0x5A564C, // a window's reveals
	0x3A2622, // a chimney stack
	0x2C2E32, // the far bank's road: tarmac, wet
	0x9A9A92, // a white line on the cobbles
	0x8A8E94, // a car's paint: silver
	0xB2B2AC, // white
	0xE0301C, // a tail lamp, lit
	0xF4F0DC, // a headlamp, lit
	0x5A5E6E, // a car's glass, the sky in it
	0xFFD890, // a lamp's lantern, lit
	0x1C2420, // its post's iron, painted
	0x3C3026, // a telephone pole's wood
	0x0C0C10, // its wires
};

// Each tint: how far red, green and blue are taken down (of 16): a wash of colour, not a paint's
// own (render's pastel). The doors' paint is a mid grey: a little taken off it, a muted paint
const unsigned char york_tints[YORK_TINTS][3] = {
	{0, 0, 0},	 {0, 2, 2}, {2, 0, 2}, {0, 1, 3}, // none, pink, sage, ochre (on cream render)
	{1, 4, 5},	 {1, 1, 3},					   // a gable over brick, over limestone
	{3, 1, 0},	 {2, 2, 1},					   // blue, grey
	{2, 5, 5},	 {5, 3, 4}, {5, 4, 2}, {5, 5, 4}, // the doors: oxblood, green, navy, black
};

#define WALL_HIGH 2000	  // the walker's walls: higher than anything gets over
#define HOUSES_DEEP 720	  // and their houses' blocks, out from the street (to the bridge's foot's corners)
#define GROUND_STOREY 150 // a house's ground floor (~3.5 m)
#define STOREY 130		  // and each above it
#define RIDGE_BACK 100	  // a roof's ridge back from its front...
#define RIDGE_RISE 90	  // ... and up over its eaves (42 degrees)
#define HOUSE_DEPTH 150	  // a gable-fronted house's roof's run back from its gable
#define GABLE_RISE 110	  // its gable's height at most (a narrow one's: half its width)
#define CHIMNEY_HIGH 56	  // a stack over the ridge
#define CHIMNEY_HALF 18
#define REVEAL 10	   // a window's set back in its front
#define JETTY 22	   // a timber-framed house's each upper floor, out over the one under it (~0.5 m)
// The city walls' banks at the Bar: the inner one up from the last straight's houses to the walls'
// foot, the outer one down again from the walls to Blossom Street's
#define BANK_IN 256
#define BANK_OUT 200
#define BANK_UP 150 // the walls' foot, up over the street
#define BANK_X (YORK_STREET_HALF + FLOOR_EDGE) // the banks start beside the street (its floors' edge)
#define BAY 128		   // a house front's bay: one window across
#define STAITH_WEST 672
#define STAITH_EAST (YORK_BRIDGE_HALF + 25)
#define STAITH_NORTH 20
#define STAITH_SOUTH 542
// The steps down to the staith: 170 across (you keep WALKER_RADIUS off each side), from the
// bridge's foot's west houses' line (against them you're lined up with the steps, facing any way)
#define STAIRS_EAST 390
#define STAIRS_WEST YORK_FOOT_HALF
#define STAIRS_STEPS 7
#define STAIRS_TREAD 20

// The street's surface along it: level up to the bridge's foot's north edge, then up the hill
static int slope_z(int y)
{
	if (y < YORK_END_Y)
		y = YORK_END_Y;
	return YORK_STREET_Z(y);
}

/*
 * A raised pavement's height over its kerb at y: straight sector j's side, if it's raised (up the
 * steep straights: YORK_RAISED), from its full height at the straight's foot to nothing at its
 * head (the road climbs to meet it). 0 anywhere else
 */
static bool raised(int j, int side)
{
	return j >= 0 && j < YORK_STREET_SECTORS && !york_square(j) && YORK_RAISED(j >> 2) > 0 &&
		   side == YORK_RAISED_SIDE(j >> 2);
}

static int raise_at(int j, int side, int y)
{
	const int r = j >> 2;

	if (!raised(j, side))
		return 0;
	{
		const int foot = YORK_Y_OF(4 * r), head = YORK_Y_OF(r == 3 ? YORK_STREET_SECTORS : 4 * r + 3);

		y = y > foot ? foot : y < head ? head : y;
		return YORK_RAISED(r) * (y - head) / (foot - head);
	}
}

/*
 * A straight's side's kerb, out from its middle. A raised pavement's wider, the road narrower: you
 * walk it between its railings (WALKER_FOOT off them, WALKER_RADIUS coming up its steps, where
 * they're over your waist) and the houses (WALKER_RADIUS off them)
 */
#define RAISED_KERB_OUT 80
static int kerb_out(int j, int side)
{
	return raised(j, side) ? RAISED_KERB_OUT : YORK_KERB_OUT;
}

/*
 * The side a straight's sector's lamp is on: one side then the other, never on a raised pavement
 * (its post would close it: you're kept WALKER_RADIUS off it). The telephone poles: up the east
 * side, or the west where the east's raised
 */
static int lamp_side(int j)
{
	return raised(j, j & 1) ? 1 - (j & 1) : j & 1;
}

static int pole_side(int j)
{
	return raised(j, 1) ? 0 : 1;
}

// --- The light: the street lamps', the squares' and the bridge's foot's, the lit doorways', the Bar's

#define LIGHTS_MAX 28
#define CLIFFORD_X 2800 // Clifford's Tower (cliffords_tower), its floodlight's here
#define CLIFFORD_Y 950
#define OUTSIDE_LAMP 300 // Blossom Street's lamp, out from the Bar
#define LIGHT_NEAR 80 // a corner this near a light's fully lit (its height counts half)...
#define LIGHT_FAR 300 // ... and this far off, as dark as it gets
#define FURNITURE_IN 6 // the furniture's in from the kerb
#define LAMP_Y(y0) ((y0) - 96) // (y0: the sector's south edge)
#define LAMP_HIGH 150		   // its lantern, over the pavement
/*
 * The far bank (far_bank): the river's banks, seen from the bridge. Its road along the river
 * (york.h: York's traffic), a pavement, its houses facing the river; Low Ousegate's mouth between
 * them (its houses either side, a row across it), a side street at each end of them (the traffic's
 * way in and out, behind them), more houses past it
 */
#define FAR_FRONTS YORK_FAR_FRONTS		  // the far bank's houses' fronts, behind their pavement
#define FAR_MOUTH 180					  // Low Ousegate's half width
#define FAR_END (FAR_FRONTS + 240)		  // a row across it
#define BANK_REACH (YORK_SIDE_X - YORK_SIDE_HALF) // the far bank's houses, up and down the river from the bridge...
#define SIDE_X YORK_SIDE_X				  // ... the side streets past them (their middles)...
#define SIDE_HALF YORK_SIDE_HALF		  // ... and their half width
#define RIVER_REACH 1500				  // the water, and the houses past the side streets
#define SIDE_WALL 260					  // the side streets' walls past the houses, along their outer side
#define PARAPET_UP 45					  // the river's parapet along the road
#define PLAIN_BAY 180					  // a bay of theirs
#define FAR_LAMP_Y (FAR_FRONTS - 20)	  // the road's lamps, on its pavement

static struct
{
	short x, y, z;
} lights[LIGHTS_MAX];
static int light_count = -1; // (-1: not found yet)

// A square's lamp: by its south row, at the end away from the straight you come in by
static void square_lamp(int j, int *x, int *y)
{
	const int a = york_street_x(j), c = york_street_x(j + 1), h = YORK_STREET_HALF;

	*x = c < a ? (c < a ? c : a) - h + 200 : (c > a ? c : a) + h - 200;
	*y = YORK_Y_OF(j) - 70;
}

// The bridge's foot's two lamps: west by the steps, east by Micklegate's mouth
static const short foot_lamps[2][2] = {{420, -250}, {-400, -560}};

static void add_light(int x, int y, int z)
{
	if (light_count < LIGHTS_MAX)
	{
		lights[light_count].x = (short)x;
		lights[light_count].y = (short)y;
		lights[light_count].z = (short)z;
		++light_count;
	}
}

static void find_lights(void)
{
	light_count = 0;
	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
	{
		const int c = york_street_x(j), in = YORK_KERB_OUT + FURNITURE_IN, y = LAMP_Y(YORK_Y_OF(j));

		if (york_square(j))
		{
			int x, ly;

			square_lamp(j, &x, &ly);
			add_light(x, ly, slope_z(ly) + LAMP_HIGH + 10);
			// its lit doorway: the fight's place, in line with the straight below
			add_light(york_street_x(j), YORK_Y_OF(j + 1) + 40, slope_z(YORK_Y_OF(j)) + 70);
		}
		else
			add_light(lamp_side(j) == 0 ? c + in : c - in, y, slope_z(y) + YORK_KERB + LAMP_HIGH + 10);
	}
	for (int k = 0; k < 2; ++k)
		add_light(foot_lamps[k][0], foot_lamps[k][1], LAMP_HIGH + 10);
	// The staith's lamp, the far bank's two (foot_sector, bridge_sector)
	add_light(620, 40, YORK_STAITH_Z + LAMP_HIGH + 10);
	add_light(420, FAR_LAMP_Y, YORK_KERB + LAMP_HIGH + 10);
	add_light(-420, FAR_LAMP_Y, YORK_KERB + LAMP_HIGH + 10);
	// Clifford's Tower's floodlight, at its mound's foot toward the town
	add_light(CLIFFORD_X - 330, CLIFFORD_Y - 330, 60);
	// The Bar's lantern, hung in its arch; Blossom Street's lamp outside it (bar_sector)
	add_light(york_street_x(YORK_STREET_SECTORS), YORK_BAR_Y - 60, slope_z(YORK_BAR_Y) + YORK_BAR_OPENING - 20);
	{
		const int y = YORK_BAR_Y - YORK_BAR_DEPTH - OUTSIDE_LAMP;

		add_light(york_street_x(YORK_STREET_SECTORS) - YORK_KERB_OUT - FURNITURE_IN, y, slope_z(y) + LAMP_HIGH + 10);
	}
}

// How dark a point is: 0 by a light, YORK_DARK out of every light's reach
static int dark_at(int x, int y, int z)
{
	if (light_count < 0)
		find_lights();
	int best = LIGHT_FAR * LIGHT_FAR;

	for (int i = 0; i < light_count; ++i)
	{
		const int dx = x - lights[i].x, dy = y - lights[i].y, dz = (z - lights[i].z) / 2;

		if (dx > -LIGHT_FAR && dx < LIGHT_FAR && dy > -LIGHT_FAR && dy < LIGHT_FAR && dz > -LIGHT_FAR && dz < LIGHT_FAR)
		{
			const int d = dx * dx + dy * dy + dz * dz;

			best = d < best ? d : best;
		}
	}
	return best <= LIGHT_NEAR * LIGHT_NEAR
			   ? 0
			   : YORK_DARK * (best - LIGHT_NEAR * LIGHT_NEAR) / (LIGHT_FAR * LIGHT_FAR - LIGHT_NEAR * LIGHT_NEAR);
}

int york_dark_at(int x, int y, int z)
{
	return dark_at(x, y, z);
}

// (a lantern's 22 high from LAMP_HIGH over its post's foot: lamp())
#define LANTERN_MIDDLE (LAMP_HIGH + 11)
static int add_lamp(york_lamp *out, int n, int max, int x, int y, int ground, int z)
{
	if (n < max)
	{
		out[n].x = (short)x;
		out[n].y = (short)y;
		out[n].z = (short)z;
		out[n].ground = (short)ground;
	}
	return n + 1;
}

int york_lamps(york_lamp *out, int max)
{
	int n = 0;

	// The far bank's two, the staith's, the bridge's foot's two (south to north)
	n = add_lamp(out, n, max, 420, FAR_LAMP_Y, YORK_KERB, YORK_KERB + LANTERN_MIDDLE);
	n = add_lamp(out, n, max, -420, FAR_LAMP_Y, YORK_KERB, YORK_KERB + LANTERN_MIDDLE);
	n = add_lamp(out, n, max, 620, 40, YORK_STAITH_Z, YORK_STAITH_Z + LANTERN_MIDDLE);
	for (int k = 0; k < 2; ++k)
		n = add_lamp(out, n, max, foot_lamps[k][0], foot_lamps[k][1], 0, LANTERN_MIDDLE);
	// Up the street: a straight's sector's on its pavement, a square's
	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
	{
		int x, y, z;

		if (york_square(j))
		{
			square_lamp(j, &x, &y);
			z = slope_z(y);
		}
		else
		{
			const int c = york_street_x(j), in = YORK_KERB_OUT + FURNITURE_IN;

			x = lamp_side(j) == 0 ? c + in : c - in;
			y = LAMP_Y(YORK_Y_OF(j));
			z = slope_z(y) + YORK_KERB;
		}
		n = add_lamp(out, n, max, x, y, z, z + LANTERN_MIDDLE);
	}
	// The Bar's lantern, hung in its arch (bar_sector), and Blossom Street's lamp outside it
	{
		const int c = york_street_x(YORK_STREET_SECTORS), y = YORK_BAR_Y - YORK_BAR_DEPTH - OUTSIDE_LAMP;

		n = add_lamp(out, n, max, c, YORK_BAR_Y - 60, slope_z(YORK_BAR_Y - 60),
					 slope_z(YORK_BAR_Y) + YORK_BAR_OPENING - 19);
		n = add_lamp(out, n, max, c - YORK_KERB_OUT - FURNITURE_IN, y, slope_z(y), slope_z(y) + LANTERN_MIDDLE);
	}
	return n < max ? n : max;
}

int york_lamp_nearest(const york_lamp *lamps, int count, int x, int y)
{
	int best = -1, best_d = 0;

	for (int i = 0; i < count; ++i)
	{
		const int dx = lamps[i].x - x, dy = lamps[i].y - y;
		const int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);

		if (best < 0 || d < best_d)
		{
			best = i;
			best_d = d;
		}
	}
	return best;
}

// --- The faces

/*
 * Built going in, never a frame's work (but york_seen and york_square: a few compares): compiled
 * for size, down to york_far_quads (the program is near its limit)
 */
#ifdef __GNUC__ // (GCC's: the PC tests' MSVC doesn't know it)
#pragma GCC push_options
#pragma GCC optimize("Os")
#endif

typedef struct
{
	york_quad *out;
	int max, count;
	bool one_sided;		  // the faces put now: seen from their front only (york_quad)
	unsigned char facing; // and the way the row of houses they're part of faces
	unsigned char tint;	  // their tint (YORK_TINT_...)
	unsigned char detail; // near you only, or the skyline (YORK_DETAIL_...)
	int kerb;			  // the houses put now stand this over the street: on a pavement (YORK_KERB), 0
	int raise_j;		  // and on straight sector raise_j's raised pavement, on raise_side (-1: none)
	int raise_side;
	// The puddles wanted on the cobbles put now: each its middle and half its size (x, y), put on
	// the tile its middle's on, just after it (ground)
	const short (*puddles)[4];
	int puddle_count;
	int plain; // the houses put now plain: no windows set back (seen across the river, never near)
	/*
	 * A street's name plate wanted on the houses put now (row_draw): its look (0: none); the house
	 * it's on (0: the row's first, or its last if plate_at's 1); on its first floor at its left end
	 * (plate_at 0), its right (1) or its middle (2), under its window
	 */
	const void *plate_house;
	unsigned char plate_look, plate_at;
} builder;

static void put(builder *b, const int *x, const int *y, const int *z, int look, int rank, int floor)
{
	if (b->out != 0 && b->count < b->max)
	{
		york_quad *q = &b->out[b->count];

		for (int k = 0; k < 4; ++k)
		{
			q->x[k] = (short)x[k];
			q->y[k] = (short)y[k];
			q->z[k] = (short)z[k];
			q->dark[k] = (unsigned char)dark_at(x[k], y[k], z[k]);
		}
		q->look = (unsigned char)look;
		q->rank = (unsigned char)(rank < 0 ? 0 : rank >= YORK_RANKS ? YORK_RANKS - 1 : rank);
		q->floor = (unsigned char)floor;
		q->one_sided = (unsigned char)b->one_sided;
		q->facing = b->facing;
		q->tint = b->tint;
		q->detail = b->detail;
	}
	++b->count;
}

// The ground's height at y under the faces being put: the street's, a kerb up, a raised pavement's
static int foot(const builder *b, int y)
{
	return slope_z(y) + b->kerb + raise_at(b->raise_j, b->raise_side, y);
}

// The ground's height at y over z: level (lie 0), on the street's slope (1), on its raised pavement too (2)
static int lie_z(const builder *b, int z, int lie, int y)
{
	return z + (lie ? slope_z(y) : 0) + (lie == 2 ? raise_at(b->raise_j, b->raise_side, y) : 0);
}

/*
 * The puddles on a tile of cobbles, from xa to xb and ya to yb: each wanted whose middle's on it
 * (its near edges, not its far ones: on one tile only), as much of it as is on the tile (2 in from
 * its edges), 1 over it. Drawn just after it (york_draw.c), as a drain is
 */
static void tile_puddles(builder *b, int xa, int xb, int ya, int yb, int z, int lie)
{
	const int x_lo = xa < xb ? xa : xb, x_hi = xa + xb - x_lo, y_lo = ya < yb ? ya : yb, y_hi = ya + yb - y_lo;

	for (int k = 0; k < b->puddle_count; ++k)
	{
		const short *p = b->puddles[k];

		if (p[0] >= x_lo && p[0] < x_hi && p[1] >= y_lo && p[1] < y_hi)
		{
			const int x0 = p[0] - p[2] < x_lo + 2 ? x_lo + 2 : p[0] - p[2];
			const int x1 = p[0] + p[2] > x_hi - 2 ? x_hi - 2 : p[0] + p[2];
			const int y0 = p[1] - p[3] < y_lo + 2 ? y_lo + 2 : p[1] - p[3];
			const int y1 = p[1] + p[3] > y_hi - 2 ? y_hi - 2 : p[1] + p[3];
			// (each its own way round: one picture, every puddle a different shape)
			const int flip = (p[0] ^ p[1]) & 1, xl = flip ? x0 : x1, xr = flip ? x1 : x0;
			const int x[4] = {xl, xr, xr, xl}, y[4] = {y0, y0, y1, y1};
			const int za = lie_z(b, z, lie, y0) + 1, zb = lie_z(b, z, lie, y1) + 1, zz[4] = {za, za, zb, zb};

			put(b, x, y, zz, YORK_LOOK_PUDDLE, 0, 1);
		}
	}
}

/*
 * A rectangle of ground in tiles, nx across x and ny along y: level at z, or (lie 1) z over the
 * street's slope, or (lie 2) over its raised pavement too (the builder's raise_j). The cobbles'
 * puddles on them
 */
static void ground(builder *b, int x0, int x1, int y0, int y1, int nx, int ny, int z, int lie, int look)
{
	for (int i = 0; i < nx; ++i)
		for (int j = 0; j < ny; ++j)
		{
			const int xa = x0 + (x1 - x0) * i / nx, xb = x0 + (x1 - x0) * (i + 1) / nx;
			const int ya = y0 + (y1 - y0) * j / ny, yb = y0 + (y1 - y0) * (j + 1) / ny;
			const int x[4] = {xa, xb, xb, xa}, y[4] = {ya, ya, yb, yb};
			const int za = lie_z(b, z, lie, ya), zb = lie_z(b, z, lie, yb);
			const int zz[4] = {za, za, zb, zb};

			put(b, x, y, zz, look, 0, 1);
			if (look == YORK_LOOK_COBBLES)
				tile_puddles(b, xa, xb, ya, yb, z, lie);
		}
}

// A wall standing on the line from (x0, y0) to (x1, y1) (left to right as seen from its front),
// its foot at bottom0 / bottom1 at each end, its top at top0 / top1
static void wall(builder *b, int x0, int y0, int x1, int y1, int bottom0, int bottom1, int top0, int top1, int look,
				 int rank)
{
	const int x[4] = {x0, x1, x1, x0}, y[4] = {y0, y1, y1, y0}, z[4] = {top0, top1, bottom1, bottom0};

	put(b, x, y, z, look, rank, 0);
}

// A box's faces that show: its four sides and its top (nothing stands on most of them)
static void box(builder *b, int x0, int y0, int x1, int y1, int z0, int z1, int look, int rank)
{
	const int top_x[4] = {x0, x1, x1, x0}, top_y[4] = {y0, y0, y1, y1}, top_z[4] = {z1, z1, z1, z1};

	wall(b, x0, y1, x1, y1, z0, z0, z1, z1, look, rank); // south (+y)
	wall(b, x1, y0, x0, y0, z0, z0, z1, z1, look, rank); // north
	wall(b, x0, y0, x0, y1, z0, z0, z1, z1, look, rank); // one side
	wall(b, x1, y1, x1, y0, z0, z0, z1, z1, look, rank); // the other
	put(b, top_x, top_y, top_z, look, rank + 1, 0);
}

// A column's sides (x, y its middle, half across), seen from outside only: two of them at a time
static void column(builder *b, int x, int y, int half, int z0, int z1, int look, int rank)
{
	b->one_sided = true;
	wall(b, x + half, y + half, x - half, y + half, z0, z0, z1, z1, look, rank); // south
	wall(b, x - half, y - half, x + half, y - half, z0, z0, z1, z1, look, rank); // north
	wall(b, x + half, y - half, x + half, y + half, z0, z0, z1, z1, look, rank); // west
	wall(b, x - half, y + half, x - half, y - half, z0, z0, z1, z1, look, rank); // east
	b->one_sided = false;
}

// A post standing at (x, y), from z0 up to z1: two faces across each other, half each way
static void post(builder *b, int x, int y, int half, int z0, int z1, int look, int rank)
{
	wall(b, x - half, y, x + half, y, z0, z0, z1, z1, look, rank);
	wall(b, x, y - half, x, y + half, z0, z0, z1, z1, look, rank);
}

/*
 * A sign: its picture (look) facing (fx, fy) at (x, y), from z0 to z1 over the ground there (z),
 * half across: on a post up to its top (SIGN_POST), or two short legs (SIGN_LEGS), or neither (on a
 * lamp's post, a signal's); its back a plain face, the picture on it (YORK_ON_PREVIOUS); or the
 * picture both ways (SIGN_BOTH: a bus stop's flag)
 */
#define SIGN_POST 1
#define SIGN_LEGS 2
#define SIGN_BOTH 4
typedef struct
{
	short x, y, z, z0, z1;
	signed char fx, fy;
	unsigned char half, look, kind;
} sign_at;

static void signs(builder *b, const sign_at *s, int count)
{
	for (; count > 0; --count, ++s)
	{
		// (half across to its left as seen from in front, looking (-fx, -fy))
		const int ax = s->half * s->fy, ay = -s->half * s->fx, z0 = s->z + s->z0, z1 = s->z + s->z1;

		if (s->kind & SIGN_POST)
			post(b, s->x, s->y, 2, s->z, z1, YORK_LOOK_IRON, 1);
		if (s->kind & SIGN_LEGS)
			for (int k = -3; k <= 3; k += 6)
				post(b, s->x + ax * k / 4, s->y + ay * k / 4, 2, s->z, z0, YORK_LOOK_IRON, 1);
		for (int side = 1; side >= (s->kind & SIGN_BOTH ? -1 : 1); side -= 2)
		{
			const int lx = side * ax, ly = side * ay, x = s->x + side * s->fx, y = s->y + side * s->fy;

			wall(b, s->x + lx, s->y + ly, s->x - lx, s->y - ly, z0, z0, z1, z1, YORK_LOOK_IRON, 2);
			b->one_sided = true;
			wall(b, x + lx, y + ly, x - lx, y - ly, z0, z0, z1, z1, s->look, 2);
			b->one_sided = false;
		}
	}
}

// --- Rows of houses

/*
 * A row of houses' fronts along a line, as seen from the street in front of it: from its left end
 * (x, y) along (ux, uy), a unit step, the street toward (uy, -ux) from it. A point s along the row
 * and t out from its line (into the street; t < 0: back into the houses)
 */
typedef struct
{
	int x, y, ux, uy;
} row;

static int row_x(const row *r, int s, int t)
{
	return r->x + r->ux * s + r->uy * t;
}

static int row_y(const row *r, int s, int t)
{
	return r->y + r->uy * s - r->ux * t;
}

// A wall in a row: from s0 to s1 along it (left to right from the street), t0 / t1 out
static void row_wall(builder *b, const row *r, int s0, int t0, int s1, int t1, int bottom0, int bottom1, int top0,
					 int top1, int look, int rank)
{
	wall(b, row_x(r, s0, t0), row_y(r, s0, t0), row_x(r, s1, t1), row_y(r, s1, t1), bottom0, bottom1, top0, top1, look,
		 rank);
}

// A face in a row, its corners (s, t, z) each
static void row_put(builder *b, const row *r, const int *s, const int *t, const int *z, int look, int rank)
{
	int x[4], y[4];

	for (int k = 0; k < 4; ++k)
	{
		x[k] = row_x(r, s[k], t[k]);
		y[k] = row_y(r, s[k], t[k]);
	}
	put(b, x, y, z, look, rank, 0);
}

static unsigned char row_facing(const row *r)
{
	return (unsigned char)(r->uy > 0	? YORK_FACING_PX
						   : r->uy < 0 ? YORK_FACING_NX
						   : r->ux < 0 ? YORK_FACING_PY
									   : YORK_FACING_NY);
}

/*
 * A house in a row: its look and tint, storeys, bays (a window across each) and front's setback
 * from the row's line; its ground floor's bays' looks (a shop, a door, a window); each shop bay's
 * own front, out from the house's (0: flush with it; out past the row's line SHOP_PAST at most),
 * its paint, and whether it's canted (a bow: its sides at an angle); whether it's gable-fronted;
 * whether its roof's pantiled (else slate); which of its windows are lit; then where it is along
 * the row, its foot and its top (place_houses)
 */
typedef struct
{
	unsigned char look, storeys, bays, back;
	unsigned char ground[4], bulge[4], paint[4];
	unsigned char canted; // bit i: bay i's
	unsigned char tint;
	unsigned char gabled;
	unsigned char pantile;
	unsigned short lit; // bit (storey * 4 + bay)
	short s0, s1, base, top;
} house;

#define HOUSE_BACK 12	// a row's first and last house's setback: where two rows meet, they cross
// A street's name plate (tools/make_york.py's 64 x 9, a little big: read from the street): on a
// house, in from its end, up from its first floor's foot, under the window
#define PLATE_WIDE 72
#define PLATE_HIGH 10
#define PLATE_IN 8
#define PLATE_UP 10
#define SHOP_WINDOW 112 // a shop's window and stall riser, up from its foot; its fascia over it to the storey's top
#define SHOP_PAST 12	// how far a bow stands out past the row's line, at most (the walker keeps 40 off it)
#define FLOOR_EDGE 56	// the floors go this far past the walker's lines: under the fronts set back
#define GRIME_HIGH 24	// the weeds and grime up a stall riser

static unsigned int mix(unsigned int n)
{
	n ^= n >> 13;
	n *= 0x5bd1e995u;
	n ^= n >> 15;
	return n;
}

// A row's houses, `bays` across in all, from the seed: how many (at most 4). The same every time
static int make_houses(unsigned int seed, int bays, house *h)
{
	// York's: brick most, Georgian and older; some timber-framed, limestone, render (cream, ochre, stone, grey)
	static const unsigned char looks[8] = {YORK_LOOK_BRICK, YORK_LOOK_GEORGIAN, YORK_LOOK_TUDOR, YORK_LOOK_CREAM,
										   YORK_LOOK_BRICK, YORK_LOOK_GEORGIAN, YORK_LOOK_LIME,	YORK_LOOK_BLUE};
	static const unsigned char creams[4] = {YORK_TINT_NONE, YORK_TINT_OCHRE, YORK_TINT_STONE, YORK_TINT_NONE};
	static const unsigned char storeys[7] = {3, 2, 3, 4, 3, 2, 3};
	static const unsigned char backs[4] = {HOUSE_BACK, 24, 34, 44};
	const unsigned int n = mix(seed * 2654435761u + 977u);
	int count = 0;

	for (int bay = 0; bay < bays && count < 4; ++count)
	{
		const unsigned int m = mix(n + (unsigned int)count * 40503u), m2 = mix(m + 77u);
		house *o = &h[count];
		int take = 1 + (int)(m % 3);

		if (count == 3 || take > bays - bay)
			take = bays - bay;
		o->bays = (unsigned char)(take > 4 ? 4 : take);
		o->look = looks[(m >> 4) % 8];
		o->storeys = storeys[(m >> 8) % 7];
		o->back = backs[(m >> 11) % 4];
		// Its ground floor's bays: shops mostly, a front door, a window
		for (int i = 0; i < 4; ++i)
		{
			const unsigned int g = (m >> (14 + 3 * i)) & 7u;

			o->ground[i] = (unsigned char)(g < 5 ? YORK_LOOK_SHOP : g < 7 ? YORK_LOOK_FRONT_DOOR : o->look);
		}
		o->tint = (unsigned char)(o->look == YORK_LOOK_CREAM  ? creams[(m2 >> 3) & 3u]
								  : o->look == YORK_LOOK_BLUE ? ((m2 >> 3) & 1u ? YORK_TINT_GREY : YORK_TINT_NONE)
																: YORK_TINT_NONE);
		o->gabled = (unsigned char)(o->bays <= 2 && (o->look == YORK_LOOK_TUDOR || (m2 & 1u)));
		o->pantile = (unsigned char)((m2 >> 6) & 1u);
		o->lit = (unsigned short)((m2 >> 8) & (mix(m2) >> 5) & 0xFFFFu); // a window in four
		bay += take;
	}
	h[0].back = h[count - 1].back = HOUSE_BACK;
	// Each shop its own front: out to the row's line, past it (a bow), or flush (half of them); its paint
	for (int k = 0; k < count; ++k)
	{
		house *o = &h[k];

		o->canted = 0;
		for (int i = 0; i < 4; ++i)
		{
			const unsigned int m = mix(n ^ (unsigned int)(k * 4 + i + 1) * 0x9E3779B9u);
			const int way = (int)(m & 3);

			o->bulge[i] = (unsigned char)(way == 0 ? o->back : way == 1 ? o->back + SHOP_PAST : 0);
			o->paint[i] = (unsigned char)(YORK_LOOK_GREEN + (m >> 4) % 5);
			if (o->bulge[i] >= 20 && (m & 0x100u))
				o->canted |= (unsigned char)(1u << i);
		}
	}
	return count;
}

/*
 * Where a row's houses go along it (its length shared out by their bays), their feet and tops: on
 * the street, or on straight sector raise_j's raised pavement on raise_side (-1: none)
 */
static void place_houses(const row *r, house *h, int count, int length, int raise_j, int raise_side)
{
	int bays = 0, at = 0;

	for (int k = 0; k < count; ++k)
		bays += h[k].bays;
	for (int k = 0; k < count; ++k)
	{
		house *o = &h[k];
		const int ya = row_y(r, length * at / bays, -o->back), yb = row_y(r, length * (at + o->bays) / bays, -o->back);
		const int za = slope_z(ya) + raise_at(raise_j, raise_side, ya);
		const int zb = slope_z(yb) + raise_at(raise_j, raise_side, yb);

		o->s0 = (short)(length * at / bays);
		o->s1 = (short)(length * (at + o->bays) / bays);
		o->base = (short)(za < zb ? za : zb);
		o->top = (short)(o->base + GROUND_STOREY + (o->storeys - 1) * STOREY);
		at += o->bays;
	}
}

/*
 * A shop's front in bay sa..sb of a house whose front's at t: its window (and stall riser) and its
 * fascia over it, out where the shop stands. Out from the house, its cheeks back to it (canted: at
 * an angle, from the window's ends inset as far as it's out), seen from outside only. No top: it's
 * over the camera's head (the house's first floor's over it), and a face less a shop
 */
static void shopfront(builder *b, const row *r, int sa, int sb, int t, const house *o, int i)
{
	const int p = o->bulge[i], cant = (o->canted >> i) & 1u ? p : 0, out = t + p;
	const int xa = row_x(r, sa + cant, out), ya = row_y(r, sa + cant, out);
	const int xb = row_x(r, sb - cant, out), yb = row_y(r, sb - cant, out);
	const int sill = o->base + SHOP_WINDOW, top = o->base + GROUND_STOREY;
	const unsigned int m = mix((unsigned int)(r->x * 7 + r->y + o->s0 * 3 + i));

	wall(b, xa, ya, xb, yb, foot(b, ya), foot(b, yb), sill, sill, YORK_LOOK_SHOP, 1);
	// The weeds and grime at its stall riser's foot (most shops'): a picture on it, just out from it,
	// drawn just after it, one way round or the other
	if ((m & 6u) != 0)
	{
		const int s0 = m & 1u ? sb - cant : sa + cant, s1 = sa + sb - s0;
		const int x0 = row_x(r, s0, out + 1), y0 = row_y(r, s0, out + 1), x1 = row_x(r, s1, out + 1);
		const int y1 = row_y(r, s1, out + 1);

		wall(b, x0, y0, x1, y1, foot(b, y0), foot(b, y1), foot(b, y0) + GRIME_HIGH, foot(b, y1) + GRIME_HIGH,
			 YORK_LOOK_GRIME, 1);
	}
	wall(b, xa, ya, xb, yb, sill, sill, top, top, o->paint[i], 2);
	if (p == 0)
		return;
	{
		const int x0 = row_x(r, sa, t), y0 = row_y(r, sa, t), x1 = row_x(r, sb, t), y1 = row_y(r, sb, t);

		b->one_sided = true;
		wall(b, x0, y0, xa, ya, foot(b, y0), foot(b, ya), top, top, o->paint[i], 1);
		wall(b, xb, yb, x1, y1, foot(b, yb), foot(b, y1), top, top, o->paint[i], 1);
		b->one_sided = false;
	}
}

/*
 * A window set back in its front (near you): the front's picture has its window cut out (the same
 * place in each: tools/make_york.py), and behind it its glass, REVEAL back, and the reveals round
 * it: its sides, its head (seen from below), its sill (a ground floor's: from above). Each seen
 * from its front only, so of the sides only the far one's drawn, inside the opening
 */
static void window_box(builder *b, const row *r, int sa, int sb, int t, int bottom, int height, bool lit, int rank,
					   bool sill)
{
	const int w = sb - sa, wa = sa + w * 9 / 32, wb = sa + w * 23 / 32, ti = t - REVEAL;
	const int zt = bottom + height * 33 / 40, zb = bottom + height * 9 / 40;

	b->detail = YORK_DETAIL_NEAR;
	b->one_sided = true;
	row_wall(b, r, wa, ti, wb, ti, zb, zb, zt, zt, lit ? YORK_LOOK_WINDOW_LIT : YORK_LOOK_WINDOW, rank);
	row_wall(b, r, wa, t, wa, ti, zb, zb, zt, zt, YORK_LOOK_REVEAL, rank);
	row_wall(b, r, wb, ti, wb, t, zb, zb, zt, zt, YORK_LOOK_REVEAL, rank);
	{
		const int s[4] = {wa, wb, wb, wa}, front[4] = {t, t, ti, ti}, back[4] = {ti, ti, t, t};
		const int head[4] = {zt, zt, zt, zt}, under[4] = {zb, zb, zb, zb};

		row_put(b, r, s, front, head, YORK_LOOK_REVEAL, rank);
		if (sill)
			row_put(b, r, s, back, under, YORK_LOOK_REVEAL, rank);
	}
	b->one_sided = false;
	b->detail = YORK_DETAIL_NONE;
}

// A front door in bay sa..sb (its middle half), a picture on the bay's front, and its step out on
// the pavement (near you)
static void front_door(builder *b, const row *r, int sa, int sb, int t, int top, int look, int tint)
{
	const int da = sa + (sb - sa) / 4, db = sb - (sb - sa) / 4;
	const int ya = row_y(r, da, t), yb = row_y(r, db, t);

	b->tint = (unsigned char)tint;
	row_wall(b, r, da, t + 1, db, t + 1, foot(b, ya), foot(b, yb), top, top, look, 1);
	b->tint = YORK_TINT_NONE;
	b->detail = YORK_DETAIL_NEAR;
	{
		const int s[4] = {da - 4, db + 4, db + 4, da - 4}, tt[4] = {t, t, t + 12, t + 12};
		const int z[4] = {foot(b, ya) + 7, foot(b, yb) + 7, foot(b, yb) + 7, foot(b, ya) + 7};

		row_put(b, r, s, tt, z, YORK_LOOK_ASHLAR, 1);
		row_wall(b, r, da - 4, t + 12, db + 4, t + 12, foot(b, ya), foot(b, yb), foot(b, ya) + 7, foot(b, yb) + 7,
				 YORK_LOOK_ASHLAR, 1);
	}
	b->detail = YORK_DETAIL_NONE;
}

// A gable's tint: its front's (limewash over the brick and the stone, tinted to match)
static int gable_tint(const house *o)
{
	return o->look == YORK_LOOK_BRICK	   ? YORK_TINT_RED
		   : o->look == YORK_LOOK_LIME   ? YORK_TINT_STONE
		   : o->look == YORK_LOOK_BLUE   ? YORK_TINT_BLUE
		   : o->look == YORK_LOOK_GEORGIAN ? YORK_TINT_RED
										   : o->tint;
}

// Its roof's height where it meets the next house: at its front, and RIDGE_BACK back (its ridge's,
// or a gable-fronted house's eaves still)
static int eaves(const house *o)
{
	return o->top;
}

static int ridge(const house *o)
{
	return o->top + (o->gabled ? 0 : RIDGE_RISE);
}

// How far a house's storey k's front is out over its ground floor's: a timber-framed house's upper
// floors jettied out over its ground floor
static int jetty(const house *o, int k)
{
	return o->look == YORK_LOOK_TUDOR && k > 0 ? JETTY : 0;
}

/*
 * A house's front: its bays storey by storey (its shops' own fronts, its doors, its windows set
 * back near you: the ground floor's and the first's, what's in your eye line), then its roof:
 * pitched, its front up to its ridge; or gable-fronted, the gable over its front, its roof's two
 * sides back from it; slate, or clay pantiles. A timber-framed house's upper floors out over its
 * ground floor (jetty): under them the first floor's underside, and their ends either side
 */
static void house_front(builder *b, const row *r, const house *o)
{
	const int t = -o->back, tu = t + jetty(o, o->storeys - 1), roof = o->pantile ? YORK_LOOK_PANTILE : YORK_LOOK_SLATE;

	for (int i = 0; i < o->bays; ++i)
	{
		const int sa = o->s0 + (o->s1 - o->s0) * i / o->bays, sb = o->s0 + (o->s1 - o->s0) * (i + 1) / o->bays;

		for (int k = 0; k < o->storeys; ++k)
		{
			const int bottom = k == 0 ? o->base : o->base + GROUND_STOREY + (k - 1) * STOREY;
			const int height = k == 0 ? GROUND_STOREY : STOREY, tk = t + jetty(o, k);
			const int g = k == 0 ? o->ground[i] : o->look;
			const bool door = g == YORK_LOOK_FRONT_DOOR || g == YORK_LOOK_DOOR;
			const int ya = row_y(r, sa, tk), yb = row_y(r, sb, tk);
			int look = door ? o->look : g;

			if (g == YORK_LOOK_SHOP)
			{
				shopfront(b, r, sa, sb, t, o, i);
				continue;
			}
			if (YORK_IS_FRONT(look) && !door && ((o->lit >> (k * 4 + i)) & 1u))
				look = YORK_LIT(look);
			b->tint = YORK_IS_FRONT(look) ? o->tint : YORK_TINT_NONE;
			row_wall(b, r, sa, tk, sb, tk, k == 0 ? foot(b, ya) : bottom, k == 0 ? foot(b, yb) : bottom, bottom + height,
					 bottom + height, look, k + 1);
			b->tint = YORK_TINT_NONE;
			if (b->plate_look != 0 && o == b->plate_house && k == 1 && i == (b->plate_at == 1 ? o->bays - 1 : 0))
			{
				const int s = b->plate_at == 0 ? sa + PLATE_IN : b->plate_at == 1 ? sb - PLATE_IN - PLATE_WIDE
																			 : (sa + sb - PLATE_WIDE) / 2;

				row_wall(b, r, s, tk + 1, s + PLATE_WIDE, tk + 1, bottom + PLATE_UP, bottom + PLATE_UP,
						 bottom + PLATE_UP + PLATE_HIGH, bottom + PLATE_UP + PLATE_HIGH, b->plate_look, k + 1);
			}
			if (door)
				front_door(b, r, sa, sb, tk, bottom + GROUND_STOREY * 86 / 100, g,
						   g == YORK_LOOK_DOOR ? YORK_TINT_NONE
											   : YORK_TINT_DOOR_RED + (int)(mix((unsigned int)(sa * 31 + o->base)) & 3u));
			else if (YORK_IS_FRONT(look) && k <= 1 && !b->plain)
				window_box(b, r, sa, sb, tk, bottom, height, look != g, k + 1, k == 0);
		}
	}
	if (o->storeys > 1 && jetty(o, 1) > 0)
	{
		// Its jetty: the first floor's underside, out over the ground floor; the upper floors' ends,
		// out from the ground floor's line (where the house beside it meets it: house_join)
		const int z = o->base + GROUND_STOREY, tb = t + jetty(o, 1);
		const int s[4] = {o->s0, o->s1, o->s1, o->s0}, tt[4] = {tb, tb, t, t}, zz[4] = {z, z, z, z};

		row_put(b, r, s, tt, zz, YORK_LOOK_REVEAL, 2);
		row_wall(b, r, o->s0, t, o->s0, tb, z, z, o->top, o->top, YORK_LOOK_STONE, 2);
		row_wall(b, r, o->s1, tb, o->s1, t, z, z, o->top, o->top, YORK_LOOK_STONE, 2);
	}
	if (!o->gabled)
	{
		const int s[4] = {o->s0, o->s1, o->s1, o->s0}, tt[4] = {tu - RIDGE_BACK, tu - RIDGE_BACK, tu, tu};
		const int z[4] = {o->top + RIDGE_RISE, o->top + RIDGE_RISE, o->top, o->top};

		row_put(b, r, s, tt, z, roof, o->storeys + 1);
	}
	else
	{
		const int sm = (o->s0 + o->s1) / 2, half = (o->s1 - o->s0) / 2, tb = tu - HOUSE_DEPTH;
		const int apex = o->top + (half < GABLE_RISE ? half : GABLE_RISE);
		const int gs[4] = {sm, sm, o->s1, o->s0}, gt[4] = {tu, tu, tu, tu}, gz[4] = {apex, apex, o->top, o->top};
		const int ls[4] = {o->s0, sm, sm, o->s0}, rs[4] = {sm, o->s1, o->s1, sm}, st[4] = {tu, tu, tb, tb};
		const int lz[4] = {o->top, apex, apex, o->top}, rz[4] = {apex, o->top, o->top, apex};

		b->tint = (unsigned char)gable_tint(o);
		row_put(b, r, gs, gt, gz, YORK_LOOK_GABLE, o->storeys + 1);
		b->tint = YORK_TINT_NONE;
		row_put(b, r, ls, st, lz, roof, o->storeys + 1);
		row_put(b, r, rs, st, rz, roof, o->storeys + 1);
	}
}

/*
 * Where house a (left) meets house c (right) at s along the row: the side of the one further out,
 * between their fronts; the higher one's side over the lower one's roof, up to the ridge; and the
 * chimney stack on their party wall, on the higher ridge (its front and its sides)
 */
static void house_join(builder *b, const row *r, int s, const house *a, const house *c)
{
	const int ta = -a->back, tc = -c->back, t = ta < tc ? ta : tc;

	if (ta != tc)
	{
		const house *out = ta > tc ? a : c;
		const int t_out = ta > tc ? ta : tc, t_in = ta > tc ? tc : ta;
		const int yo = row_y(r, s, t_out), yi = row_y(r, s, t_in);

		row_wall(b, r, s, t_out, s, t_in, foot(b, yo), foot(b, yi), out->top, out->top, YORK_LOOK_STONE, 2);
	}
	{
		const int fa = eaves(a), fc = eaves(c), ra = ridge(a), rc = ridge(c);

		if (fa != fc || ra != rc)
			row_wall(b, r, s, t, s, t - RIDGE_BACK, fa < fc ? fa : fc, ra < rc ? ra : rc, fa > fc ? fa : fc,
					 ra > rc ? ra : rc, YORK_LOOK_STONE, 5);
	}
	{
		const int z0 = (ridge(a) > ridge(c) ? ridge(a) : ridge(c)) - 14, z1 = z0 + 14 + CHIMNEY_HIGH;
		const int tf = t - RIDGE_BACK + 14, tb = t - RIDGE_BACK - 14, sl = s - CHIMNEY_HALF, sr = s + CHIMNEY_HALF;

		b->one_sided = true;
		row_wall(b, r, sl, tf, sr, tf, z0, z0, z1, z1, YORK_LOOK_CHIMNEY, 6);
		row_wall(b, r, sr, tf, sr, tb, z0, z0, z1, z1, YORK_LOOK_CHIMNEY, 6);
		row_wall(b, r, sl, tb, sl, tf, z0, z0, z1, z1, YORK_LOOK_CHIMNEY, 6);
		b->one_sided = false;
	}
}

/*
 * A row's houses, left to right (place_houses has put them), and where each meets the next. before:
 * the house past the row's left end (or its right end: before_right), the row before this one along
 * the same line (the street's sector below), 0 for none
 */
static void row_draw(builder *b, const row *r, const house *h, int count, const house *before, bool before_right)
{
	if (b->plate_house == 0)
		b->plate_house = b->plate_at == 1 ? &h[count - 1] : &h[0];
	b->facing = row_facing(r);
	for (int k = 0; k < count; ++k)
	{
		house_front(b, r, &h[k]);
		if (k > 0)
			house_join(b, r, h[k].s0, &h[k - 1], &h[k]);
	}
	if (before != 0 && !before_right)
		house_join(b, r, h[0].s0, before, &h[0]);
	else if (before != 0)
		house_join(b, r, h[count - 1].s1, &h[count - 1], before);
	b->facing = YORK_FACING_NONE;
	b->plate_look = 0;
	b->plate_house = 0;
}

// --- Micklegate

bool york_square(int j)
{
	return j >= 0 && j < YORK_STREET_SECTORS - 1 && (j & 3) == 3;
}

int york_street_x(int j)
{
	return j < 0 ? 0 : j >= YORK_STREET_SECTORS ? YORK_REACH_X(3) : YORK_REACH_X(j >> 2);
}

/*
 * One side's row of Micklegate's sector j (not a square): 0 west (its fronts facing east, south
 * on its left), 1 east (north on its left). Its houses, left to right
 */
static int street_row(int j, int side, row *r, house *h)
{
	const int c = york_street_x(j), y_south = YORK_Y_OF(j);
	const int length = j == YORK_STREET_SECTORS - 1 ? YORK_SECTOR - BANK_IN : YORK_SECTOR; // (the last: short of the banks)
	const int count = make_houses((unsigned int)(j * 2 + side), 4, h);

	r->x = side == 0 ? c + YORK_STREET_HALF : c - YORK_STREET_HALF;
	r->y = side == 0 ? y_south : y_south - length;
	r->ux = 0;
	r->uy = side == 0 ? -1 : 1;
	place_houses(r, h, count, length, j, side);
	return count;
}

/*
 * A hanging sign over a shop's bay i: its board out from the front over the pavement (SIGN_IN to
 * SIGN_OUT out, SIGN_HIGH high, its top SIGN_UP over the ground storey: york_sign's, swung by
 * york_draw.c), its bracket over it (a face here)
 */
#define SIGN_IN 8
#define SIGN_OUT 44
#define SIGN_UP 54
#define SIGN_HIGH 40
static void hanging_sign(builder *b, const row *r, const house *o, int i)
{
	const int s = o->s0 + (o->s1 - o->s0) * (2 * i + 1) / (2 * o->bays), t = -o->back; // (through a jetty)
	const int z1 = o->base + GROUND_STOREY + SIGN_UP;

	row_wall(b, r, s, t, s, t + SIGN_OUT + 2, z1 + 2, z1 + 2, z1 + 5, z1 + 5, YORK_LOOK_IRON, 3);
}

// Whether a straight's side (Micklegate's sector j's) has a hanging sign: over its first shop's
// first bay (k, i), if so
static bool street_sign(int j, int side, const house *h, int count, int *k, int *i)
{
	if (!(mix((unsigned int)(j * 2 + side) + 5u) & 1u))
		return false;
	for (*k = 0; *k < count; ++*k)
		for (*i = 0; *i < h[*k].bays; ++*i)
			if (h[*k].ground[*i] == YORK_LOOK_SHOP)
				return true;
	return false;
}

// Its board's look
#define SIGN_LOOK(j, side) (((j) + (side)) & 1 ? YORK_LOOK_SIGN_KEY : YORK_LOOK_SIGN_SHIP)

/*
 * A row's last house's end, its side wall bare where the row stops (at the Bar's banks, at Blossom
 * Street's): from its front at x (on side's side: 0 west) at y, out from the street, facing the way
 * (-1 north, 1 south); its roof's end over it (but a gable-fronted one's: its gable's its front)
 */
#define END_DEEP 320
#define END_LOW 120
#define END_LOW_UP 120
static void house_end(builder *b, int x, int y, int side, int facing, const house *o)
{
	const int s = side == 0 ? 1 : -1, xf = x + s * o->back, xr = xf + s * RIDGE_BACK, xb = xr + s * RIDGE_BACK;
	const int xo = x + s * END_DEEP, left = s * facing < 0 ? x : xo, right = x + xo - left;

	const int xn = x + s * END_LOW, nl = s * facing < 0 ? x : xn, nr = x + xn - nl, low = o->base + END_LOW_UP;

	// (low down only near its front: further out the bank's in front of it, and VDP1, sorting,
	// would draw it over the bank)
	b->tint = (unsigned char)gable_tint(o);
	wall(b, nl, y, nr, y, o->base, o->base, low, low, YORK_LOOK_GABLE, 2);
	wall(b, left, y, right, y, low, low, o->top, o->top, YORK_LOOK_GABLE, 2);
	b->tint = YORK_TINT_NONE;
	if (!o->gabled)
	{
		const int px[4] = {xf, xr, xb, xb}, py[4] = {y, y, y, y}, pz[4] = {o->top, o->top + RIDGE_RISE, o->top, o->top};

		put(b, px, py, pz, YORK_LOOK_GABLE, 3, 0);
	}
}

// Its houses, where the first meets the last of the sector below it on the same straight, and a
// hanging sign over one of its shops (one side in two). The last straight's, their end at the
// Bar's inner bank
static void street_side(builder *b, int j, int side)
{
	row r, below;
	house h[4], before[4];
	const int count = street_row(j, side, &r, h);
	const house *south = 0;

	b->raise_j = j;
	b->raise_side = side;
	if (j > 0 && !york_square(j - 1))
	{
		const int n = street_row(j - 1, side, &below, before);

		south = side == 0 ? &before[n - 1] : &before[0];
	}
	row_draw(b, &r, h, count, south, side == 1);
	{
		int k, i;

		if (street_sign(j, side, h, count, &k, &i))
		{
			b->facing = row_facing(&r);
			hanging_sign(b, &r, &h[k], i);
			b->facing = YORK_FACING_NONE;
		}
	}
	if (j == YORK_STREET_SECTORS - 1)
		house_end(b, r.x, YORK_BAR_Y + BANK_IN, side, -1, side == 0 ? &h[count - 1] : &h[0]);
	b->raise_j = -1;
}

/*
 * A straight's furniture, on its pavements just in from the kerbs (its posts walls to the walker:
 * york_area). A lamp a sector, on one side then the other; up the east side a telephone pole every
 * other sector, its crossarm's ends wired on up the straight
 */
#define HAS_POLE(j) (((j) & 1) == 0)
#define POLE_Y(y0) ((y0) - 320)
#define POLE_HIGH 330
#define POLE_ARM 26 // its crossarm's half length
#define WIRE_HIGH (POLE_HIGH - 14)
#define SAG 30
#define RAIL_HIGH 40 // a raised pavement's railings

// A street lamp at (x, y), its foot at z: its post, and its lantern on it, lit. Its post from
// under the ground (the staith's) in two, none across the ground (quay's)
static void lamp(builder *b, int x, int y, int z)
{
	if (z < 0 && z + LAMP_HIGH > 0)
	{
		post(b, x, y, 3, z, 0, YORK_LOOK_IRON, 1);
		post(b, x, y, 3, 0, z + LAMP_HIGH, YORK_LOOK_IRON, 1);
	}
	else
		post(b, x, y, 3, z, z + LAMP_HIGH, YORK_LOOK_IRON, 1);
	box(b, x - 8, y - 8, x + 8, y + 8, z + LAMP_HIGH, z + LAMP_HIGH + 22, YORK_LOOK_LAMP, 2);
}

/*
 * The phone box at the bridge's foot: a K6 (0.9 m square, 2.5 m up), its four sides glazed, lit from
 * inside (its picture's its own light: york_draw.c), its domed roof (four faces up to a point,
 * out over its sides a little)
 */
#define KIOSK_X 330
#define KIOSK_Y (-620)
#define KIOSK_HALF 18
#define KIOSK_HIGH 98
#define KIOSK_DOME 12
static void kiosk(builder *b)
{
	const int x0 = KIOSK_X - KIOSK_HALF - 2, x1 = KIOSK_X + KIOSK_HALF + 2;
	const int y0 = KIOSK_Y - KIOSK_HALF - 2, y1 = KIOSK_Y + KIOSK_HALF + 2;
	const int sides[4][4] = {{x0, y1, x1, y1}, {x1, y0, x0, y0}, {x0, y0, x0, y1}, {x1, y1, x1, y0}};

	column(b, KIOSK_X, KIOSK_Y, KIOSK_HALF, 0, KIOSK_HIGH, YORK_LOOK_KIOSK, 1);
	for (int k = 0; k < 4; ++k)
	{
		const int px[4] = {KIOSK_X, KIOSK_X, sides[k][2], sides[k][0]}, py[4] = {KIOSK_Y, KIOSK_Y, sides[k][3], sides[k][1]};
		const int pz[4] = {KIOSK_HIGH + KIOSK_DOME, KIOSK_HIGH + KIOSK_DOME, KIOSK_HIGH, KIOSK_HIGH};

		put(b, px, py, pz, YORK_LOOK_RED, 2, 0);
	}
}

bool york_at_phone(int x, int y, int yaw)
{
	// (walker.h: facing (-sin, -cos), x1024: north, the box, is -y.) Walked up to it, he's stopped
	// his radius off it and more (a film: 48 off): from there to a step back, a little either side
	return x > KIOSK_X - KIOSK_HALF - 20 && x < KIOSK_X + KIOSK_HALF + 20 && y > KIOSK_Y + KIOSK_HALF &&
		   y < KIOSK_Y + KIOSK_HALF + WALKER_RADIUS + 50 && walker_cos(yaw) > 600;
}

/*
 * A bicycle (~1.75 m long, 1 m up to its bars), leaning on something: its wheels on the ground from
 * (x0, y0) (its back's end) to (x1, y1) (its front's), at z0 and z1; its top over toward what it
 * leans on (lx, ly, BIKE_LEAN at most). One face, seen from both sides; its frame painted (tint)
 */
#define BIKE_LENGTH 76
#define BIKE_HIGH 44
#define BIKE_LEAN 7
static void bicycle(builder *b, int x0, int y0, int x1, int y1, int z0, int z1, int lx, int ly, int tint)
{
	const int x[4] = {x0 + lx, x1 + lx, x1, x0}, y[4] = {y0 + ly, y1 + ly, y1, y0};
	const int z[4] = {z0 + BIKE_HIGH, z1 + BIKE_HIGH, z1, z0};

	b->tint = (unsigned char)tint;
	put(b, x, y, z, YORK_LOOK_BIKE, 1, 0);
	b->tint = YORK_TINT_NONE;
}

/*
 * A litter bin (cast iron, ~1 m up, 0.5 m across) at (x, y), its foot at z: six sides round it (seen
 * from outside only), its lid. A roof to the walker (york_area: bins[])
 */
#define BIN_HIGH 42
#define BIN_RADIUS 11
static void litter_bin(builder *b, int x, int y, int z)
{
	// Its corners round it, a sixth of a turn apart (x, y: 11 cos, 11 sin)
	static const signed char rim[6][2] = {{11, 0}, {6, 10}, {-6, 10}, {-11, 0}, {-6, -10}, {6, -10}};

	b->one_sided = true;
	for (int k = 0; k < 6; ++k)
	{
		const int n = (k + 1) % 6;

		// (left to right from outside: round the way the corners go)
		wall(b, x + rim[k][0], y + rim[k][1], x + rim[n][0], y + rim[n][1], z, z, z + BIN_HIGH, z + BIN_HIGH,
			 YORK_LOOK_BIN, 1);
	}
	b->one_sided = false;
	for (int h = 0; h < 2; ++h)
	{
		int lx[4], ly[4];
		const int lz[4] = {z + BIN_HIGH, z + BIN_HIGH, z + BIN_HIGH, z + BIN_HIGH};

		for (int k = 0; k < 4; ++k)
		{
			lx[k] = x + rim[(3 * h + k) % 6][0];
			ly[k] = y + rim[(3 * h + k) % 6][1];
		}
		put(b, lx, ly, lz, YORK_LOOK_IRON, 2, 0);
	}
}

// A wire from (x0, y0, z0) to (x1, y1, z1), sagging in the middle: two lines
static void wire(builder *b, int x0, int y0, int z0, int x1, int y1, int z1)
{
	const int xm = (x0 + x1) / 2, ym = (y0 + y1) / 2, zm = (z0 + z1) / 2 - SAG;
	const int xa[4] = {x0, xm, xm, x0}, ya[4] = {y0, ym, ym, y0}, za[4] = {z0, zm, zm, z0};
	const int xb[4] = {xm, x1, x1, xm}, yb[4] = {ym, y1, y1, ym}, zb[4] = {zm, z1, z1, zm};

	put(b, xa, ya, za, YORK_LOOK_WIRE, 3, 0);
	put(b, xb, yb, zb, YORK_LOOK_WIRE, 3, 0);
}

/*
 * A kerb's face, from (x0, y0) to (x1, y1) left to right as seen from the road: from the road up to
 * the pavement, seen from the road only. With the floors: drawn under everything on them
 */
static void kerb_face(builder *b, int x0, int y0, int x1, int y1)
{
	const int x[4] = {x0, x1, x1, x0}, y[4] = {y0, y1, y1, y0};
	const int z[4] = {slope_z(y0) + YORK_KERB, slope_z(y1) + YORK_KERB, slope_z(y1), slope_z(y0)};

	b->one_sided = true;
	put(b, x, y, z, YORK_LOOK_KERB, 0, 1);
	b->one_sided = false;
}

// Sector j's lamp, and its telephone pole: its wires on to the next pole up the straight, or the
// house across its end (the Bar, the last straight's), and across to the house opposite
static void furniture(builder *b, int j, int y0, int c)
{
	const int in = YORK_KERB_OUT + FURNITURE_IN, side = pole_side(j), px = side == 1 ? c - in : c + in;
	const int py = POLE_Y(y0), ly = LAMP_Y(y0), z = slope_z(py) + YORK_KERB, arm = z + WIRE_HIGH;

	lamp(b, lamp_side(j) == 0 ? c + in : c - in, ly, slope_z(ly) + YORK_KERB);
	if (!HAS_POLE(j))
		return;
	post(b, px, py, 5, z, z + POLE_HIGH, YORK_LOOK_WOOD, 1);
	wall(b, px - POLE_ARM, py, px + POLE_ARM, py, arm - 6, arm - 6, arm, arm, YORK_LOOK_WOOD, 2);
	{
		const bool next = j + 2 < YORK_STREET_SECTORS && !york_square(j + 1);
		const int ny = next								  ? POLE_Y(y0 - 2 * YORK_SECTOR)
					   : j + 2 == YORK_STREET_SECTORS ? YORK_BAR_Y
														  : y0 - 2 * YORK_SECTOR - HOUSE_BACK;
		const int nz = slope_z(ny) + (next ? YORK_KERB + WIRE_HIGH : 250);

		wire(b, px - POLE_ARM + 3, py, arm, px - POLE_ARM + 3, ny, nz);
		wire(b, px + POLE_ARM - 3, py, arm, px + POLE_ARM - 3, ny, nz);
	}
	{
		// Across: to the front of the house opposite, set back its own way
		row r;
		house h[4];
		const int across = 1 - side, sign = across == 0 ? 1 : -1, ty = py - 40;
		const int n = street_row(j, across, &r, h), s = across == 0 ? y0 - ty : ty - (y0 - YORK_SECTOR);
		int back = HOUSE_BACK;

		for (int k = 0; k < n; ++k)
			if (s >= h[k].s0 && s < h[k].s1)
				back = h[k].back;
		wire(b, px + sign * (POLE_ARM - 3), py, arm, c + sign * (YORK_STREET_HALF + back), ty,
			 slope_z(ty) + YORK_KERB + raise_at(j, across, ty) + 220);
	}
}

/*
 * The bins and the bicycles (not too many: the user), each in its sector. The bins: the bridge's
 * foot's two (by the bridge's head, against the quay wall: out of the way from the bridge to the
 * staith's steps; by its east lamp), and by a lamp, two straights' (in from the kerb beside
 * it) and two squares'. Each where it stands, and its sector (bin_at)
 */
#define BINS 6
#define BIKES 5
#define FOOT_BIN_X 190
#define FOOT_BIN_Y (-19)
static int bin_at(int k, int *x, int *y, int *z)
{
	static const signed char where[BINS] = {-1, -2, 1, 9, 3, 11}; // (-1, -2: the bridge's foot's)
	const int j = where[k];

	if (j < 0)
	{
		*x = j == -1 ? FOOT_BIN_X : foot_lamps[1][0];
		*y = j == -1 ? FOOT_BIN_Y : foot_lamps[1][1] + 28;
		*z = 0;
		return 1;
	}
	if (york_square(j))
	{
		square_lamp(j, x, y);
		*y -= 26;
		*z = slope_z(*y);
	}
	else
	{
		const int c = york_street_x(j), in = YORK_KERB_OUT + FURNITURE_IN + 8;

		*x = lamp_side(j) == 0 ? c + in : c - in;
		*y = LAMP_Y(YORK_Y_OF(j)) + 26;
		*z = slope_z(*y) + YORK_KERB;
	}
	return 2 + j;
}

/*
 * A bicycle k: its wheels' line on the ground (its back's end, its front's), where it leans to
 * (lean_x, lean_y), its paint, its sector. Against the bridge's foot's quay wall (from its side);
 * the first straight's lamp post (on the pavement beside it, along the kerb); the first raised
 * pavement's railings (on it); the pub's square's lamp; Blossom Street's lamp post, past the Bar.
 * The heights its ground's at each end (bike_z)
 */
typedef struct
{
	short x0, y0, x1, y1;
	signed char lean_x, lean_y;
	unsigned char tint;
	unsigned char sector;
} bike;

static void bike_at(int k, bike *o)
{
	const int lamp_x = YORK_KERB_OUT + FURNITURE_IN; // (the first straight's: west, x 0)
	const int lamp_y = LAMP_Y(YORK_Y_OF(0)), rail = YORK_REACH_X(1) + RAISED_KERB_OUT;
	// (Blossom Street's lamp: bar_sector's)
	const int bx = york_street_x(YORK_STREET_SECTORS) - YORK_KERB_OUT - FURNITURE_IN - 11;
	const int by = YORK_BAR_Y - YORK_BAR_DEPTH - OUTSIDE_LAMP + 36;
	int sx, sy;

	square_lamp(7, &sx, &sy);
	{
		const bike all[BIKES] = {
			{-250, -18, -250 - BIKE_LENGTH, -18, 0, BIKE_LEAN, YORK_TINT_DOOR_GREEN, 1},
			{(short)(lamp_x + 11), (short)(lamp_y + 36), (short)(lamp_x + 11), (short)(lamp_y + 36 - BIKE_LENGTH),
			 -BIKE_LEAN, 0, YORK_TINT_NONE, 2},
			{(short)(rail + 12), (short)(YORK_Y_OF(5) - 40), (short)(rail + 12), (short)(YORK_Y_OF(5) - 40 - BIKE_LENGTH),
			 -BIKE_LEAN, 0, YORK_TINT_DOOR_NAVY, 2 + 5},
			{(short)(sx + 38), (short)(sy - 12), (short)(sx + 38 - BIKE_LENGTH), (short)(sy - 12), 0, BIKE_LEAN,
			 YORK_TINT_DOOR_RED, 2 + 7},
			{(short)bx, (short)by, (short)bx, (short)(by - BIKE_LENGTH), BIKE_LEAN, 0, YORK_TINT_DOOR_BLACK, YORK_SECTORS - 1}};

		*o = all[k];
	}
}

// The ground under a bicycle at y (on its sector's pavement, its raised pavement, its square's floor)
static int bike_z(const bike *o, int y)
{
	return o->sector == 2 ? slope_z(y) + YORK_KERB
		   : o->sector == 7 ? slope_z(y) + YORK_KERB + raise_at(5, 0, y)
							: slope_z(y);
}

// A sector's bins and bicycles
static void sector_props(builder *b, int sector)
{
	for (int k = 0; k < BINS; ++k)
	{
		int x, y, z;

		if (bin_at(k, &x, &y, &z) == sector)
			litter_bin(b, x, y, z);
	}
	for (int k = 0; k < BIKES; ++k)
	{
		bike o;

		bike_at(k, &o);
		if (o.sector == sector)
			bicycle(b, o.x0, o.y0, o.x1, o.y1, bike_z(&o, o.y0), bike_z(&o, o.y1), o.lean_x, o.lean_y, o.tint);
	}
}

/*
 * A raised pavement's edge along the road, from y0 down to y1 (x: its kerb's line): its stone wall
 * up from the road, a piece a strip of two (its picture's blocks the right size), seen from the road
 * only; and its railings along its top, where it's higher than a kerb's step
 */
static void raised_edge(builder *b, int j, int side, int x, int y0, int y1)
{
	for (int ya = y0; ya > y1; ya -= 2 * YORK_STRIP)
	{
		const int yb = ya - 2 * YORK_STRIP < y1 ? y1 : ya - 2 * YORK_STRIP;
		const int ta = slope_z(ya) + YORK_KERB + raise_at(j, side, ya), tb = slope_z(yb) + YORK_KERB + raise_at(j, side, yb);
		const int ys = side == 0 ? ya : yb, yn = side == 0 ? yb : ya;

		b->one_sided = true;
		wall(b, x, ys, x, yn, slope_z(ys), slope_z(yn), side == 0 ? ta : tb, side == 0 ? tb : ta, YORK_LOOK_ASHLAR, 1);
		b->one_sided = false;
		if (raise_at(j, side, yb) >= 12)
			wall(b, x, ys, x, yn, side == 0 ? ta : tb, side == 0 ? tb : ta, (side == 0 ? ta : tb) + RAIL_HIGH,
				 (side == 0 ? tb : ta) + RAIL_HIGH, YORK_LOOK_RAIL, 2);
	}
}

/*
 * A straight's sector: each side's half of its road, cobbled, a tile a strip of two, a drain in its
 * gutter (a picture on its tile: drawn just after it); its pavement, flagged, a kerb up from the road
 * to the houses (and on under their fronts set back), or raised (its wall and railings), its kerb,
 * and a kerb's face across its end where it ends (at a square, at the bridge's foot, short of the Bar);
 * the houses, standing on the pavements; its furniture
 */
static void street_sector(builder *b, int j)
{
	const int y0 = YORK_Y_OF(j), c = york_street_x(j);
	const int y1 = y0 - YORK_SECTOR + (j == YORK_STREET_SECTORS - 1 ? 8 : 0);
	short drains[2][4]; // (a puddle round each, on its tile)

	for (int side = 0; side < 2; ++side)
	{
		const int sign = side == 0 ? 1 : -1;

		drains[side][0] = (short)(c + sign * (kerb_out(j, side) - 20));
		drains[side][1] = (short)(y0 - (1 + 2 * side) * 2 * YORK_STRIP - 64);
		drains[side][2] = 22;
		drains[side][3] = 44;
	}
	b->puddles = (const short(*)[4])drains;
	b->puddle_count = 2;
	for (int side = 0; side < 2; ++side)
	{
		const int sign = side == 0 ? 1 : -1, kerb = c + sign * kerb_out(j, side);
		const int under = c + sign * (YORK_STREET_HALF + FLOOR_EDGE), edge = c + sign * (YORK_STREET_HALF + HOUSE_BACK);
		const int west = kerb > edge ? kerb : edge, east = kerb + edge - west;
		const bool raised = raise_at(j, side, y0) > 0;

		for (int k = 0; k < 4; ++k)
		{
			const int ya = y0 - k * 2 * YORK_STRIP;

			ground(b, kerb, c, ya, ya - 2 * YORK_STRIP, 1, 1, 0, 1, YORK_LOOK_COBBLES);
			if (k == 1 + 2 * side)
				ground(b, kerb, kerb - sign * 14, ya - 52, ya - 76, 1, 1, 1, 1, YORK_LOOK_GRATE);
		}
		b->puddle_count = side == 0 ? 2 : 0;
		b->raise_j = j;
		b->raise_side = side;
		ground(b, under, kerb, y0, y1, 1, 2, YORK_KERB, 2, YORK_LOOK_PAVE);
		b->raise_j = -1;
		if (raised)
			raised_edge(b, j, side, kerb, y0, y1);
		else
			kerb_face(b, kerb, side == 0 ? y0 : y1, kerb, side == 0 ? y1 : y0);
		if ((j == 0 || york_square(j - 1)) && !raised)
			kerb_face(b, west, y0, east, y0);
		if (j == YORK_STREET_SECTORS - 1 || york_square(j + 1))
			kerb_face(b, east, y1, west, y1);
	}
	b->kerb = YORK_KERB;
	street_side(b, j, 0);
	street_side(b, j, 1);
	b->kerb = 0;
	furniture(b, j, y0, c);
}

/*
 * The houses of a square's north row at the end you come in by: the end of the straight below it,
 * and the fight's place. 3 bays in all: the boxing club (3), the pub with its yard (7), the lane
 * by a club's door (11)
 */
static int fight_place(int j, house *h)
{
	static const house club = {.look = YORK_LOOK_LIME, .storeys = 2, .bays = 3, .back = HOUSE_BACK,
							   .ground = {YORK_LOOK_LIME, YORK_LOOK_DOOR, YORK_LOOK_LIME}};
	static const house pub = {.look = YORK_LOOK_CREAM, .storeys = 3, .bays = 3, .back = HOUSE_BACK,
							  .ground = {YORK_LOOK_SHOP, YORK_LOOK_DOOR, YORK_LOOK_DARK},
							  .paint = {YORK_LOOK_BLACK}, .tint = YORK_TINT_OCHRE, .lit = 0x0020};
	static const house lane[3] = {
		{.look = YORK_LOOK_BRICK, .storeys = 3, .bays = 1, .back = HOUSE_BACK, .ground = {YORK_LOOK_BRICK}, .gabled = 1},
		{.look = YORK_LOOK_DARK, .storeys = 2, .bays = 1, .back = HOUSE_BACK, .ground = {YORK_LOOK_DARK}}, // its mouth, dark all the way up
		{.look = YORK_LOOK_BLUE, .storeys = 3, .bays = 1, .back = HOUSE_BACK, .ground = {YORK_LOOK_DOOR}, .lit = 0x0010}};

	if (j == 3)
	{
		h[0] = club;
		return 1;
	}
	if (j == 7)
	{
		h[0] = pub;
		return 1;
	}
	for (int k = 0; k < 3; ++k)
		h[k] = lane[k];
	return 3;
}

/*
 * The flight of steps up onto a raised pavement, from the square at its foot (the square's
 * sector j): YORK_STEPS treads and risers up from the square to the pavement's top, its two sides
 * three-cornered down to the square. Not floors: drawn over the square's
 */
static void raised_steps(builder *b, int j)
{
	const int r = (j + 1) >> 2, sign = YORK_RAISED_SIDE(r) == 0 ? 1 : -1, c = york_street_x(j + 1);
	const int y = YORK_Y_OF(j + 1), z0 = slope_z(y), top = z0 + YORK_KERB + YORK_RAISED(r);
	const int xa = c + sign * RAISED_KERB_OUT, xb = c + sign * (YORK_STREET_HALF + HOUSE_BACK);
	const int lo = xa < xb ? xa : xb, hi = xa + xb - lo, ys = y + YORK_STEPS * YORK_STEP_TREAD;

	for (int i = 0; i < YORK_STEPS; ++i)
	{
		const int z = z0 + (top - z0) * (i + 1) / YORK_STEPS, below = z0 + (top - z0) * i / YORK_STEPS;
		const int ya = ys - i * YORK_STEP_TREAD, yb = ya - YORK_STEP_TREAD;
		const int x[4] = {hi, lo, lo, hi}, yy[4] = {yb, yb, ya, ya}, zz[4] = {z, z, z, z};

		put(b, x, yy, zz, YORK_LOOK_ASHLAR, 1, 0);
		b->one_sided = true;
		wall(b, hi, ya, lo, ya, below, below, z, z, YORK_LOOK_ASHLAR, 1);
		// Its sides, down to the square, facing out: a face each tread (stepped: one three-cornered
		// face a side, VDP1 never culled from inside)
		wall(b, hi, yb, hi, ya, z0, z0, z, z, YORK_LOOK_ASHLAR, 1);
		wall(b, lo, ya, lo, yb, z0, z0, z, z, YORK_LOOK_ASHLAR, 1);
		b->one_sided = false;
	}
}

/*
 * Holy Trinity's tower (Micklegate's priory church), over the second square's west houses, behind
 * them in its churchyard: floodlit magnesian limestone, its pinnacles toward the street. Seen from
 * the square and up the straights either side of it
 */
#define TRINITY_HIGH 900
#define TRINITY_HALF 70
#define TRINITY_BACK 180 // behind the square's west houses' fronts
static void trinity_tower(builder *b, int j)
{
	const int x = york_street_x(j + 1) + YORK_STREET_HALF + TRINITY_BACK + TRINITY_HALF, y = YORK_Y_OF(j) - YORK_SECTOR / 2;
	const int xw = x + TRINITY_HALF, xe = x - TRINITY_HALF, ts = y + TRINITY_HALF, tn = y - TRINITY_HALF;
	const int z0 = slope_z(y), z1 = z0 + TRINITY_HIGH;

	b->one_sided = true;
	wall(b, xw, ts, xe, ts, z0, z0, z1, z1, YORK_LOOK_WALLS, 3);
	wall(b, xw, tn, xw, ts, z0, z0, z1, z1, YORK_LOOK_WALLS, 3);
	wall(b, xe, ts, xe, tn, z0, z0, z1, z1, YORK_LOOK_WALLS, 3);
	wall(b, xe, tn, xw, tn, z0, z0, z1, z1, YORK_LOOK_WALLS, 3);
	b->one_sided = false;
	post(b, xe + 8, ts - 8, 10, z1, z1 + 70, YORK_LOOK_WALLS, 4);
	post(b, xe + 8, tn + 8, 10, z1, z1 + 70, YORK_LOOK_WALLS, 4);
}

/*
 * A square's north row (facing south: beside where you go on), the end of the straight you came up
 * with the fight's place in it: its line (r), its houses (hs, 7 at most), placed; how many. place:
 * the fight's place's first among them
 */
static int square_north_row(int j, row *r, house *hs, int *place)
{
	const int a = york_street_x(j), c = york_street_x(j + 1), h = YORK_STREET_HALF;
	const int x_lo = (a < c ? a : c) - h, x_hi = (a > c ? a : c) + h, jog = x_hi - x_lo - 2 * h;
	const int bays = jog / 140 > 2 ? jog / 140 : 2; // (as square_sector's)
	const unsigned int n = (unsigned int)j * 977u + 31u;
	int count;

	r->x = c < a ? x_hi : c - h;
	r->y = YORK_Y_OF(j) - YORK_SECTOR;
	r->ux = -1;
	r->uy = 0;
	if (c < a)
	{
		*place = 0;
		count = fight_place(j, hs);
		count += make_houses(n + 1u, bays > 4 ? bays - 3 : 1, hs + count);
	}
	else
	{
		count = make_houses(n + 1u, bays > 4 ? bays - 3 : 1, hs);
		*place = count;
		count += fight_place(j, hs + count);
	}
	place_houses(r, hs, count, jog, -1, 0);
	return count;
}

/*
 * A square: Micklegate's sector j (3, 7, 11), between straight j / 4 and the next, as wide as both
 * of them and the jog between, level. Its south row (facing north) beside where you come in, its
 * north row (facing south) beside where you go on: the end of the straight you came up, the fight's
 * place there. Its two ends. Its lamp; the steps up onto the next straight's raised pavement
 */
static void square_sector(builder *b, int j)
{
	const int a = york_street_x(j), c = york_street_x(j + 1), h = YORK_STREET_HALF, e = FLOOR_EDGE;
	const int ys = YORK_Y_OF(j), yn = ys - YORK_SECTOR;
	const int x_lo = (a < c ? a : c) - h, x_hi = (a > c ? a : c) + h, jog = x_hi - x_lo - 2 * h;
	const int bays = jog / 140 > 2 ? jog / 140 : 2; // (its rows across: a bay ~3 m)
	const unsigned int n = (unsigned int)j * 977u + 31u;
	const short puddle[1][4] = {{(short)(a + 24), (short)(ys - 44), 34, 24}}; // where the straight below comes down
	house hs[8];
	row r;
	int count, place;

	b->puddles = puddle;
	b->puddle_count = 1;
	ground(b, x_hi + e, x_lo - e, ys + e, yn - e, 8, 5, 0, 1, YORK_LOOK_COBBLES);
	b->puddle_count = 0;
	r.x = c < a ? x_lo : a + h;
	r.y = ys;
	r.ux = 1;
	r.uy = 0;
	count = make_houses(n, bays, hs);
	place_houses(&r, hs, count, jog, -1, 0);
	row_draw(b, &r, hs, count, 0, false);
	count = square_north_row(j, &r, hs, &place);
	if (j == 11)
	{
		// (Barker Lane's name over its mouth: the lane's three's middle)
		b->plate_look = YORK_LOOK_NAME_BARKER;
		b->plate_at = 2;
		b->plate_house = &hs[place + 1];
	}
	row_draw(b, &r, hs, count, 0, false);
	r.x = x_hi;
	r.y = ys;
	r.ux = 0;
	r.uy = -1;
	count = make_houses(n + 2u, 4, hs);
	place_houses(&r, hs, count, YORK_SECTOR, -1, 0);
	row_draw(b, &r, hs, count, 0, false);
	r.x = x_lo;
	r.y = yn;
	r.uy = 1;
	count = make_houses(n + 3u, 4, hs);
	place_houses(&r, hs, count, YORK_SECTOR, -1, 0);
	row_draw(b, &r, hs, count, 0, false);
	{
		int x, y;

		square_lamp(j, &x, &y);
		lamp(b, x, y, slope_z(y));
	}
	if (YORK_RAISED((j + 1) >> 2) > 0)
		raised_steps(b, j);
	if (j == 7)
		trinity_tower(b, j);
}

// Each straight's ends (its sectors): the square at its foot (the bridge, for the first: its foot
// and the bridge are in line with it), the square at its head (the Bar, for the last)
#define FOOT(r) ((r) == 0 ? 0 : 4 * (r) + 1)
#define HEAD(r) ((r) == 3 ? YORK_SECTORS - 1 : 4 * (r) + 5)

void york_seen(int s, int *first, int *last)
{
	if (s <= 1)
	{
		*first = 0;
		*last = HEAD(0);
	}
	else if (s >= YORK_SECTORS - 1)
	{
		*first = FOOT(3);
		*last = YORK_SECTORS - 1;
	}
	else
	{
		const int j = s - 2, r = j >> 2;

		if (york_square(j))
		{
			*first = FOOT(r);
			*last = HEAD(r + 1);
		}
		else
		{
			// Round a square's corner, the straight beyond's nearest sector, from the next one to it
			*first = FOOT(r) - (s == FOOT(r) + 1 && r > 0 ? 1 : 0);
			*last = HEAD(r) + (s == HEAD(r) - 1 && r < 3 ? 1 : 0);
		}
	}
}

// --- The sectors

/*
 * The river's banks, seen from the bridge. The far bank: its quay wall up to a parapet, the road
 * along it (york.h: York's traffic), a pavement, its houses facing the river; Low Ousegate's mouth
 * between them (its houses either side, a row across it), a side street at each end of them (the
 * traffic's way in and out, behind them), more houses past it. The near bank: its quay walls down
 * to the water either side of the bridge's foot
 */

/*
 * A row of houses seen across the river or up a street from it: from (x, y) along (ux, uy), length
 * long. Plain (no shops, no doors, no windows set back: never near), its windows lit or not. An end
 * house's side wall, bare, where the row stops (ends: 1 its first's, 2 its last's: a side street's
 * past it), its roof's end over it
 */
#define ROW_FIRST_END 1
#define ROW_LAST_END 2
static void row_end(builder *b, const row *r, const house *o, int s, bool last)
{
	// (left to right seen from outside it: the first's from its back to its front, the last's from
	// its front to its back)
	const int t0 = last ? 0 : -END_DEEP, t1 = -END_DEEP - t0;
	const int tf = -o->back, tr = tf - RIDGE_BACK, tb = tr - RIDGE_BACK, ta = last ? tf : tb, tc = last ? tb : tf;
	const int px[4] = {row_x(r, s, ta), row_x(r, s, tr), row_x(r, s, tc), row_x(r, s, tc)};
	const int py[4] = {row_y(r, s, ta), row_y(r, s, tr), row_y(r, s, tc), row_y(r, s, tc)};
	const int pz[4] = {o->top, o->top + RIDGE_RISE, o->top, o->top};

	b->one_sided = true;
	b->tint = (unsigned char)gable_tint(o);
	wall(b, row_x(r, s, t0), row_y(r, s, t0), row_x(r, s, t1), row_y(r, s, t1), o->base, o->base, o->top, o->top,
		 YORK_LOOK_GABLE, 2);
	if (!o->gabled)
		put(b, px, py, pz, YORK_LOOK_GABLE, 3, 0);
	b->tint = YORK_TINT_NONE;
	b->one_sided = false;
}

static void bank_row(builder *b, int x, int y, int ux, int uy, int length, unsigned int seed, int ends)
{
	const row r = {x, y, ux, uy};
	house hs[4];
	const int count = make_houses(seed, length / PLAIN_BAY > 1 ? length / PLAIN_BAY : 1, hs);

	for (int k = 0; k < count; ++k)
		for (int i = 0; i < 4; ++i)
			hs[k].ground[i] = hs[k].look;
	place_houses(&r, hs, count, length, -1, 0);
	b->plain = 1;
	row_draw(b, &r, hs, count, 0, false);
	b->plain = 0;
	if (ends & ROW_FIRST_END)
		row_end(b, &r, &hs[0], 0, false);
	if (ends & ROW_LAST_END)
		row_end(b, &r, &hs[count - 1], length, true);
}

/*
 * A side street's wall along its outer side past the houses' backs, out to its end (x: its face's
 * line; facing: -1 toward -x, 1 toward +x): a yard's, a warehouse's, the limestone blocks of the
 * quays. Up a side street from the bridge's foot you see this far, past the houses (and the cars
 * coming and going against it, not out of nothing)
 */
static void side_wall(builder *b, int x, int facing)
{
	const int y0 = FAR_FRONTS + END_DEEP, pieces = 4;

	b->one_sided = true;
	for (int i = 0; i < pieces; ++i)
	{
		const int ya = y0 + (YORK_SIDE_END - y0) * i / pieces, yb = y0 + (YORK_SIDE_END - y0) * (i + 1) / pieces;

		// (left to right from its front: toward the river if it faces -x, away from it if +x)
		if (facing < 0)
			wall(b, x, yb, x, ya, 0, 0, SIDE_WALL, SIDE_WALL, YORK_LOOK_ASHLAR, 2);
		else
			wall(b, x, ya, x, yb, 0, 0, SIDE_WALL, SIDE_WALL, YORK_LOOK_ASHLAR, 2);
	}
	b->one_sided = false;
}

/*
 * A quay wall along the river, from the water up to z, from x0 to x1 (left to right from the water)
 * at y: in pieces (its stone the right size), seen from the river only. Up past the ground (the far
 * bank's, to its parapet), in two bands, none across the ground's level: what's under it's drawn
 * first from up there (york_draw.c's under groups). In one, from the bridge its foot showed
 * through the deck's end (the user, 2026-12-10: "the lower walls being shown on top of the cobble
 * floor")
 */
static void quay(builder *b, int x0, int x1, int y, int z)
{
	b->one_sided = true;
	for (int k = 0; k < 3; ++k)
	{
		const int xa = x0 + (x1 - x0) * k / 3, xb = x0 + (x1 - x0) * (k + 1) / 3;

		wall(b, xa, y, xb, y, YORK_WATER_Z, YORK_WATER_Z, z < 0 ? z : 0, z < 0 ? z : 0, YORK_LOOK_ASHLAR, 1);
		if (z > 0)
			wall(b, xa, y, xb, y, 0, 0, z, z, YORK_LOOK_ASHLAR, 1);
	}
	b->one_sided = false;
}

/*
 * York Minster, floodlit, upstream past the river's bend: from Ouse Bridge it's over the far bank's
 * roofs, side on; here over the water at the river's end, its west front toward the bridge (the
 * view of it everyone knows: its two towers, their pinnacles, the nave's end between them and its
 * great west window, the central tower over the crossing behind, the tallest), past where the far
 * bank's houses end, so that looking upstream from the bridge it stands clear. Its nave east from
 * the front (-x), its south transept toward the far bank (+y). Its fronts floodlit, its sides less.
 * Only what's seen from the bridge and the staith (+x of it, y between its middle and its south
 * side): no roofs (seen from below them), nothing facing south or away
 */
#define MINSTER_X (-3300) // its west front
#define MINSTER_Y 450	  // its middle
#define MINSTER_TOWERS 1500
#define MINSTER_NAVE 800
#define MINSTER_RIDGE 1000
#define MINSTER_CROSSING 1750
static void minster(builder *b)
{
	enum
	{
		IN = 220,	 // the towers' inner sides, out from the middle (the nave's sides)
		OUT = 400,	 // their outer sides
		DEEP = 200,	 // the towers, back from the front
		CROSS = 900, // the crossing, back from the front, and its width
		WIDE = 300,
		ARM = 600 // the transept, out from the middle
	};
	const int x = MINSTER_X, y = MINSTER_Y, t = MINSTER_TOWERS, nave = MINSTER_NAVE, ridge = MINSTER_RIDGE;
	const int c = x - CROSS, top = MINSTER_CROSSING, ct = WIDE / 2;

	b->one_sided = true;
	// The west front (facing +x: left to right, y low to high): the towers, the nave's end between
	// them and its gable, the great window in it (pointed)
	wall(b, x, y - OUT, x, y - IN, 0, 0, t, t, YORK_LOOK_FLOODLIT, 3);
	wall(b, x, y + IN, x, y + OUT, 0, 0, t, t, YORK_LOOK_FLOODLIT, 3);
	wall(b, x, y - IN, x, y + IN, 0, 0, nave, nave, YORK_LOOK_FLOODLIT, 3);
	wall(b, x, y - IN, x, y, nave, nave, nave, ridge + 40, YORK_LOOK_FLOODLIT, 3);
	wall(b, x, y, x, y + IN, nave, nave, ridge + 40, nave, YORK_LOOK_FLOODLIT, 3);
	wall(b, x + 2, y - 90, x + 2, y + 90, 220, 220, 600, 600, YORK_LOOK_DARK, 4);
	wall(b, x + 2, y - 90, x + 2, y, 600, 600, 600, 760, YORK_LOOK_DARK, 4);
	wall(b, x + 2, y, x + 2, y + 90, 600, 600, 760, 600, YORK_LOOK_DARK, 4);
	// The towers' inner sides over the nave's gable (toward each other)
	wall(b, x, y - IN, x - DEEP, y - IN, ridge, ridge, t, t, YORK_LOOK_WALLS, 3);
	wall(b, x - DEEP, y + IN, x, y + IN, ridge, ridge, t, t, YORK_LOOK_WALLS, 3);
	// The south transept's west side, out past the nave's
	wall(b, c, y + IN, c, y + ARM, 0, 0, nave, nave, YORK_LOOK_WALLS, 3);
	// The central tower's west face, over the crossing
	wall(b, c, y - ct, c, y + ct, ridge - 60, ridge - 60, top, top, YORK_LOOK_FLOODLIT, 4);
	b->one_sided = false;
	// The west towers' pinnacles, at their front corners
	post(b, x - 10, y - OUT + 10, 14, t, t + 110, YORK_LOOK_FLOODLIT, 5);
	post(b, x - 10, y - IN - 10, 14, t, t + 110, YORK_LOOK_FLOODLIT, 5);
	post(b, x - 10, y + IN + 10, 14, t, t + 110, YORK_LOOK_FLOODLIT, 5);
	post(b, x - 10, y + OUT - 10, 14, t, t + 110, YORK_LOOK_FLOODLIT, 5);
}

/*
 * Clifford's Tower, downstream across the river (past its bend): its mound, grass, steep, round (eight
 * sides), lit at its foot toward the town (find_lights); the keep on it floodlit, its
 * four lobes eight walls round
 */
#define MOUND_HIGH 330
static void cliffords_tower(builder *b)
{
	// Round it, an eighth of a turn apart (x, y: 150 cos, 150 sin, from 22.5 degrees)
	static const short lobes[8][2] = {{139, 57}, {57, 139}, {-57, 139}, {-139, 57}, {-139, -57}, {-57, -139}, {57, -139}, {139, -57}};
	const int x = CLIFFORD_X, y = CLIFFORD_Y, z = MOUND_HIGH;

	b->one_sided = true;
	// The mound's eight sides, up from its foot (460 out) to its crown (170 out: lobes' 150 x 17 / 15),
	// left to right from outside
	for (int k = 0; k < 8; ++k)
	{
		const int n = (k + 1) & 7;
		const int px[4] = {x + lobes[k][0] * 17 / 15, x + lobes[n][0] * 17 / 15, x + lobes[n][0] * 46 / 15, x + lobes[k][0] * 46 / 15};
		const int py[4] = {y + lobes[k][1] * 17 / 15, y + lobes[n][1] * 17 / 15, y + lobes[n][1] * 46 / 15, y + lobes[k][1] * 46 / 15};
		const int pz[4] = {z, z, 0, 0};

		put(b, px, py, pz, YORK_LOOK_MOUND, 2, 0);
	}
	for (int k = 0; k < 8; ++k)
	{
		const int n = (k + 1) & 7;

		wall(b, x + lobes[k][0], y + lobes[k][1], x + lobes[n][0], y + lobes[n][1], z - 20, z - 20, z + 240, z + 240,
			 k & 1 ? YORK_LOOK_WALLS : YORK_LOOK_FLOODLIT, 3);
	}
	b->one_sided = false;
}

/*
 * The far bank (the bridge's sector's): its quay wall up out of the river to a parapet; the road
 * along it, the bridge's deck coming out onto it (its traffic: york_traffic); its kerb, its
 * pavement, its lamps; the houses facing the river behind them, Low Ousegate's mouth between them;
 * at their ends the side streets the traffic comes and goes by, more houses past them, their ends
 * bare along them
 */
#define ROAD_TILES 10
static const short road_tiles[ROAD_TILES][2] = {
	{1160, YORK_LOOK_ROAD}, {900, YORK_LOOK_ROAD_JOIN}, {365, YORK_LOOK_BUS_BOX}, {65, YORK_LOOK_ZIGZAG},
	{-65, YORK_LOOK_CROSSING}, {-365, YORK_LOOK_ZIGZAG}, {-632, YORK_LOOK_ROAD}, {-900, YORK_LOOK_ROAD},
	{-1160, YORK_LOOK_ROAD_JOIN}, {-RIVER_REACH, YORK_LOOK_ROAD}};
/*
 * Its signs: the crossing's signals, each lane's before it on its left and after it across the road
 * (green: nobody's pressed), the crossing's boxes at the kerbs either side (the red man lit, toward
 * whoever's waiting there, the traffic coming at them too); the bus stop's flag on its pole; Low
 * Ousegate's parking sign over its bays; the road's names, Spurriergate east of the bridge (on a
 * lamp's post) and Nessgate west (on two legs at the back of the pavement: as Britain's are)
 */
static const sign_at far_signs[] = {
	{135, YORK_BRIDGE_SOUTH - 10, 0, 84, 120, 1, 0, 6, YORK_LOOK_SIGNAL, SIGN_POST},
	{-135, YORK_BRIDGE_SOUTH - 10, 0, 84, 120, 1, 0, 6, YORK_LOOK_SIGNAL, SIGN_POST},
	{135, YORK_ROAD_FAR + 13, YORK_KERB, 84, 120, -1, 0, 6, YORK_LOOK_SIGNAL, SIGN_POST},
	{-135, YORK_ROAD_FAR + 13, YORK_KERB, 84, 120, -1, 0, 6, YORK_LOOK_SIGNAL, SIGN_POST},
	{135, YORK_BRIDGE_SOUTH - 10, 0, 40, 58, -1, -1, 6, YORK_LOOK_PUFFIN, 0},
	{-135, YORK_ROAD_FAR + 13, YORK_KERB, 40, 58, 1, 1, 6, YORK_LOOK_PUFFIN, 0},
	{820, YORK_ROAD_FAR + 23, YORK_KERB, 88, 110, 1, 0, 9, YORK_LOOK_BUS_FLAG, SIGN_POST | SIGN_BOTH},
	{-176, YORK_FAR_FRONTS + 120, 0, 72, 96, 0, -1, 12, YORK_LOOK_PARKING, SIGN_POST},
	{-420, FAR_LAMP_Y, YORK_KERB, 86, 96, 0, -1, PLATE_WIDE / 2, YORK_LOOK_NAME_SPURRIERGATE, 0},
	{560, YORK_FAR_FRONTS - 6, YORK_KERB, 28, 38, 0, -1, PLATE_WIDE / 2, YORK_LOOK_NAME_NESSGATE, SIGN_LEGS},
};

static void far_bank(builder *b)
{
	const int s = YORK_BRIDGE_SOUTH, p = YORK_BRIDGE_HALF + 25, n = YORK_ROAD_NEAR, f = YORK_ROAD_FAR;
	const int in = SIDE_X - SIDE_HALF, out = SIDE_X + SIDE_HALF;
	// Its pavement's stretches (x high to low): between the side streets, past each
	static const short stretches[3][3] = {{SIDE_X - SIDE_HALF, -(SIDE_X - SIDE_HALF), 4},
										  {RIVER_REACH, SIDE_X + SIDE_HALF, 1},
										  {-(SIDE_X + SIDE_HALF), -RIVER_REACH, 1}};

	// The quay walls, up to the parapet; its top
	quay(b, -RIVER_REACH, -p, s, PARAPET_UP);
	quay(b, p, RIVER_REACH, s, PARAPET_UP);
	for (int side = 0; side < 2; ++side)
	{
		const int xa = side == 0 ? RIVER_REACH : -p, xb = side == 0 ? p : -RIVER_REACH;
		const int x[4] = {xa, xb, xb, xa}, y[4] = {s, s, n, n}, z[4] = {PARAPET_UP, PARAPET_UP, PARAPET_UP, PARAPET_UP};

		put(b, x, y, z, YORK_LOOK_STONE, 2, 0);
	}
	/*
	 * The road, west to east, a picture of its markings on each tile (tools/make_york.py's): at the
	 * side streets' mouths no double yellows on the houses' side; west of the bridge a bus stop; in
	 * front of it a crossing (a puffin, resting on green: its red man why you stay this side), its
	 * approaches' zigzags (east of it the same picture turned round: the other lane's stop line)
	 */
	for (int k = 0, x0 = RIVER_REACH; k < ROAD_TILES; x0 = road_tiles[k++][0])
	{
		const int x1 = road_tiles[k][0], turned = road_tiles[k][1] == YORK_LOOK_ZIGZAG && x1 < 0;
		const int x[4] = {turned ? x1 : x0, turned ? x0 : x1, turned ? x0 : x1, turned ? x1 : x0};
		const int y[4] = {turned ? f : s, turned ? f : s, turned ? s : f, turned ? s : f}, z[4] = {0, 0, 0, 0};

		put(b, x, y, z, road_tiles[k][1], 0, 1);
	}
	// The side streets' mouths: their give way, and on up them
	{
		const int g = f + (YORK_SIDE_END - f) / 4;

		ground(b, out, in, f, g, 1, 1, 0, 0, YORK_LOOK_GIVE_WAY);
		ground(b, out, in, g, YORK_SIDE_END, 1, 3, 0, 0, YORK_LOOK_TARMAC);
		ground(b, -in, -out, f, g, 1, 1, 0, 0, YORK_LOOK_GIVE_WAY);
		ground(b, -in, -out, g, YORK_SIDE_END, 1, 3, 0, 0, YORK_LOOK_TARMAC);
	}
	side_wall(b, out, -1);
	side_wall(b, -out, 1);
	/*
	 * Its pavement, a kerb up: the kerbstones along its edge (the picture's right side, as up
	 * Micklegate: its corners from the houses' side, then along the kerb), its kerb's face toward
	 * the bridge
	 */
	for (int k = 0; k < 3; ++k)
		for (int i = 0; i < stretches[k][2]; ++i)
		{
			const int x0 = stretches[k][0], x1 = stretches[k][1], tiles = stretches[k][2];
			const int xa = x0 + (x1 - x0) * i / tiles, xb = x0 + (x1 - x0) * (i + 1) / tiles;
			const int x[4] = {xa, xa, xb, xb}, y[4] = {FAR_FRONTS + FLOOR_EDGE, f, f, FAR_FRONTS + FLOOR_EDGE};
			const int z[4] = {YORK_KERB, YORK_KERB, YORK_KERB, YORK_KERB};

			put(b, x, y, z, YORK_LOOK_PAVE, 0, 1);
			kerb_face(b, xb, f, xa, f);
		}
	lamp(b, 420, FAR_LAMP_Y, YORK_KERB);
	lamp(b, -420, FAR_LAMP_Y, YORK_KERB);
	signs(b, far_signs, sizeof far_signs / sizeof far_signs[0]);
	// The houses facing the river: either side of Low Ousegate's mouth (its name on the corners),
	// and past the side streets
	b->plate_look = YORK_LOOK_NAME_LOW_OUSEGATE;
	b->plate_at = 1;
	bank_row(b, -BANK_REACH, FAR_FRONTS, 1, 0, BANK_REACH - FAR_MOUTH, 0xF0A1u, ROW_FIRST_END);
	b->plate_look = YORK_LOOK_NAME_LOW_OUSEGATE;
	bank_row(b, FAR_MOUTH, FAR_FRONTS, 1, 0, BANK_REACH - FAR_MOUTH, 0xF0A2u, ROW_LAST_END);
	bank_row(b, FAR_MOUTH, FAR_END, 0, -1, FAR_END - FAR_FRONTS, 0xF0A3u, 0);
	bank_row(b, -FAR_MOUTH, FAR_FRONTS, 0, 1, FAR_END - FAR_FRONTS, 0xF0A4u, 0);
	bank_row(b, -FAR_MOUTH, FAR_END, 1, 0, 2 * FAR_MOUTH, 0xF0A5u, 0);
	bank_row(b, -RIVER_REACH, FAR_FRONTS, 1, 0, RIVER_REACH - out, 0xF0A6u, ROW_LAST_END);
	bank_row(b, out, FAR_FRONTS, 1, 0, RIVER_REACH - out, 0xF0A7u, ROW_FIRST_END);
}

/*
 * Ouse Bridge (sector 0): its deck, cobbled; its parapets; its sides of limestone blocks, three
 * arches through each (the middle one the widest). The river either side; its far bank and the near
 * bank's houses (bank_row); the Minster and Clifford's Tower over them
 */
static void bridge_sector(builder *b)
{
	const int s = YORK_BRIDGE_SOUTH, half = YORK_BRIDGE_HALF, p = half + 25;
	static const short puddle[1][4] = {{100, 230, 28, 40}}; // (by its west parapet)
	// Its arches: each one's ends along it, and how far in its crown's corners are
	static const short arches[3][3] = {{60, 220, 40}, {250, 450, 50}, {480, 640, 40}};

	// The deck, out to the far bank's road; across it, Low Ousegate's mouth
	b->puddles = puddle;
	b->puddle_count = 1;
	ground(b, half, -half, 0, s, 3, 5, 0, 0, YORK_LOOK_COBBLES);
	b->puddle_count = 0;
	/*
	 * Low Ousegate's mouth, cobbled, its two tiles each a parking bay painted along its side of
	 * the street (permit holders': its sign, far_signs), a car's length, its white lines on the
	 * stones just after the tile they're on
	 */
	for (int side = 1; side >= -1; side -= 2)
	{
		static const short lines[3][4] = {{96, 1050, 100, 1230}, {100, 1046, 180, 1050}, {100, 1230, 180, 1234}};
		const int xa = side > 0 ? FAR_MOUTH + FLOOR_EDGE : 0, xb = side > 0 ? 0 : -FAR_MOUTH - FLOOR_EDGE;
		const int x[4] = {xa, xb, xb, xa}, y[4] = {FAR_FRONTS, FAR_FRONTS, FAR_END, FAR_END}, z[4] = {0, 0, 0, 0};

		put(b, x, y, z, YORK_LOOK_COBBLES, 0, 1);
		for (int k = 0; k < 3; ++k)
		{
			const int la = side * lines[k][0], lb = side * lines[k][2];
			const int lx[4] = {la, lb, lb, la}, ly[4] = {lines[k][1], lines[k][1], lines[k][3], lines[k][3]};
			const int lz[4] = {1, 1, 1, 1};

			put(b, lx, ly, lz, YORK_LOOK_PAINT, 0, 1);
		}
	}
	// Its parapets: the inside, the top and the outside (seen from the river)
	for (int side = 0; side < 2; ++side)
	{
		const int sign = side == 0 ? 1 : -1, in = sign * half, out = sign * p;

		for (int k = 0; k < 2; ++k)
		{
			const int ya = k * (s / 2), yb = (k + 1) * (s / 2);
			const int top_x[4] = {in, out, out, in}, top_y[4] = {ya, ya, yb, yb}, top_z[4] = {50, 50, 50, 50};

			wall(b, in, ya, in, yb, 0, 0, 50, 50, YORK_LOOK_STONE, 1);
			put(b, top_x, top_y, top_z, YORK_LOOK_STONE, 2, 0);
		}
		/*
		 * The bridge's side, from the water up to the parapet's top: its stone, seen from outside
		 * only (from the deck, it'd show over the parapet). Left to right from outside: the west
		 * side's north to south, the east side's south to north. In three bands, near enough as
		 * high (its stone's courses alike), none across the ground's level (z 0): what's under it's
		 * drawn first from up there (york_draw.c's under groups). In one, from the bridge's foot its
		 * foot showed through the floor (the user, 2026-12-09: "The bridge walls are visable
		 * through the floor when in the main square")
		 */
		b->one_sided = true;
		for (int k = 0; k < 3; ++k)
		{
			static const short bands[4] = {YORK_WATER_Z, YORK_WATER_Z / 2, 0, 50};
			const int ya = k * s / 3, yb = (k + 1) * s / 3;

			for (int h = 0; h < 3; ++h)
				wall(b, out, side == 0 ? ya : yb, out, side == 0 ? yb : ya, bands[h], bands[h], bands[h + 1],
					 bands[h + 1], YORK_LOOK_ASHLAR, 1);
		}
		// Its arches, dark, just out from its side: up from the water (from the staith, west), in at
		// their crowns
		for (int k = 0; k < 3; ++k)
		{
			const int x = out + sign * 2, ya = arches[k][0], yb = arches[k][1], q = arches[k][2];
			const int z0 = side == 0 ? YORK_STAITH_Z : YORK_WATER_Z, z1 = -20;
			const int px[4] = {x, x, x, x};
			const int py[4] = {side == 0 ? ya + q : yb - q, side == 0 ? yb - q : ya + q, side == 0 ? yb : ya, side == 0 ? ya : yb};
			const int pz[4] = {z1, z1, z0, z0};

			put(b, px, py, pz, YORK_LOOK_DARK, 2, 0);
		}
		b->one_sided = false;
	}
	// The river: upstream (east) of the bridge, and downstream of it past the staith, to the far bank
	ground(b, -p, -RIVER_REACH, -10, s, 2, 2, YORK_WATER_Z, 0, YORK_LOOK_WATER);
	ground(b, p, RIVER_REACH, STAITH_SOUTH, s, 2, 1, YORK_WATER_Z, 0, YORK_LOOK_WATER);
	ground(b, STAITH_WEST, RIVER_REACH, -10, STAITH_SOUTH, 1, 1, YORK_WATER_Z, 0, YORK_LOOK_WATER);
	far_bank(b);
	// The near bank: upstream, its quay wall from the bridge's foot's on; downstream, past the staith
	quay(b, -YORK_FOOT_HALF, -RIVER_REACH, 0, 0);
	quay(b, RIVER_REACH, STAITH_WEST, 0, 0);
	minster(b);
	cliffords_tower(b);
}

/*
 * The bridge's foot (sector 1): cobbled, its houses round it, the phone box, its lamps; its edge
 * along the river a low wall but where the steps go down to Queen's Staith: the riverside's flags
 * at the foot of its quay wall, along the river downstream of the bridge, its iron bollards along
 * its edge, its lamp
 */
#define STAITH_LAMP_X 620
#define STAITH_LAMP_Y 40
#define BOLLARDS 5
static const short bollards[BOLLARDS][2] = {{260, 516}, {420, 516}, {580, 516}, {646, 200}, {646, 360}};
#define BOLLARD_HIGH 28
/*
 * Micklegate's way in: its PEDESTRIAN ZONE sign on its post, toward the foot (the user: "Whilest
 * its a pedestrian accesss during the day, at times, small lorries would go down the street to
 * supply shops (they dont in this game)"). Queen's Staith's name low on its legs in front of the
 * quay's wall, by the steps down to it
 */
static const sign_at foot_signs[] = {
	{160, YORK_FOOT_NORTH + 10, 0, 84, 122, 0, 1, 17, YORK_LOOK_ZONE, SIGN_POST},
	{STAIRS_EAST - 60, -14, 0, 12, 22, 0, -1, PLATE_WIDE / 2, YORK_LOOK_NAME_STAITH, SIGN_LEGS},
};

static void foot_sector(builder *b)
{
	const int w = YORK_FOOT_HALF, n = YORK_FOOT_NORTH;
	// Its puddles: by the quay's wall west of the bridge, out on it, in Micklegate's mouth
	static const short puddles[3][4] = {{240, -70, 36, 20}, {-170, -230, 30, 22}, {30, -660, 40, 26}};

	// The square, cobbled (out under the houses' fronts set back; on the street's slope past its
	// north edge, as the street's floor is there)
	b->puddles = puddles;
	b->puddle_count = 3;
	ground(b, w + FLOOR_EDGE, -w - FLOOR_EDGE, n - FLOOR_EDGE, 0, 7, 5, 0, 1, YORK_LOOK_COBBLES);
	b->puddle_count = 0;
	// The quay's walls down to the staith and the river (seen from the south only: from the bridge's
	// foot they'd show through its floor), and the low wall along its edge
	b->one_sided = true;
	wall(b, STAITH_WEST, 0, STAITH_EAST, 0, YORK_STAITH_Z, YORK_STAITH_Z, 0, 0, YORK_LOOK_ASHLAR, 1);
	wall(b, -STAITH_EAST, 0, -w, 0, YORK_WATER_Z, YORK_WATER_Z, 0, 0, YORK_LOOK_ASHLAR, 1);
	b->one_sided = false;
	{
		static const short spans[3][2] = {{STAITH_EAST, STAIRS_EAST}, {STAIRS_WEST, STAITH_WEST}, {-YORK_FOOT_HALF, -STAITH_EAST}};

		for (int k = 0; k < 3; ++k)
		{
			const int xa = spans[k][1], xb = spans[k][0];
			const int top_x[4] = {xa, xb, xb, xa}, top_y[4] = {-10, -10, 0, 0}, top_z[4] = {45, 45, 45, 45};

			wall(b, xa, -10, xb, -10, 0, 0, 45, 45, YORK_LOOK_STONE, 1);
			put(b, top_x, top_y, top_z, YORK_LOOK_STONE, 2, 0);
		}
	}
	/*
	 * The steps down to the staith: a tread and a riser each. The treads with what stands on the
	 * floors, not the floors (drawn after the flags they stand on, sorted with their risers); the
	 * risers and the flight's sides seen from their fronts only: from the bridge's foot a riser's
	 * back is under the tread above it, and VDP1, sorting, drew it over that tread and the square's
	 * edge (the user, 2026-12-09: "The beginning steps are shown through the floor at the top"). In
	 * the quay's limestone blocks, as a raised pavement's steps are: each tread's edge seen (flat
	 * stone, from behind him looking up them they were one grey slab)
	 */
	for (int i = 0; i < STAIRS_STEPS; ++i)
	{
		const int z = YORK_STAITH_Z * (i + 1) / STAIRS_STEPS, above = YORK_STAITH_Z * i / STAIRS_STEPS;
		const int ya = i * STAIRS_TREAD, yb = (i + 1) * STAIRS_TREAD;
		const int x[4] = {STAIRS_WEST, STAIRS_EAST, STAIRS_EAST, STAIRS_WEST}, y[4] = {ya, ya, yb, yb}, zz[4] = {z, z, z, z};

		put(b, x, y, zz, YORK_LOOK_ASHLAR, 0, 0);
		b->one_sided = true; // (facing south, down the flight)
		wall(b, STAIRS_WEST, ya, STAIRS_EAST, ya, z, z, above, above, YORK_LOOK_ASHLAR, 1);
		b->one_sided = false;
	}
	/*
	 * Their sides, down to the staith, facing out: stepped, a face each tread (from up on the
	 * bridge's foot, the climb's camera looks down over them: one three-cornered face a side, two
	 * of its corners the same, VDP1 never culled, and drew it over the square's floor)
	 */
	b->one_sided = true;
	for (int i = 0; i < STAIRS_STEPS - 1; ++i)
	{
		const int z = YORK_STAITH_Z * (i + 1) / STAIRS_STEPS, ya = i * STAIRS_TREAD, yb = ya + STAIRS_TREAD;

		wall(b, STAIRS_EAST, yb, STAIRS_EAST, ya, YORK_STAITH_Z, YORK_STAITH_Z, z, z, YORK_LOOK_ASHLAR, 1);
		wall(b, STAIRS_WEST, ya, STAIRS_WEST, yb, YORK_STAITH_Z, YORK_STAITH_Z, z, z, YORK_LOOK_ASHLAR, 1);
	}
	// The staith's edge, down to the river (seen from the bridge)
	wall(b, STAITH_WEST, STAITH_SOUTH, STAITH_EAST, STAITH_SOUTH, YORK_WATER_Z, YORK_WATER_Z, YORK_STAITH_Z,
		 YORK_STAITH_Z, YORK_LOOK_ASHLAR, 1);
	b->one_sided = false;
	// The staith: its flags (York's river isn't tidal: no mud), its bollards, its lamp
	ground(b, STAITH_WEST, STAITH_EAST, STAITH_NORTH, STAITH_SOUTH, 4, 4, YORK_STAITH_Z, 0, YORK_LOOK_STAITH);
	for (int k = 0; k < BOLLARDS; ++k)
		post(b, bollards[k][0], bollards[k][1], 6, YORK_STAITH_Z, YORK_STAITH_Z + BOLLARD_HIGH, YORK_LOOK_IRON, 1);
	lamp(b, STAITH_LAMP_X, STAITH_LAMP_Y, YORK_STAITH_Z);
	// A phone box, and the square's two lamps
	kiosk(b);
	for (int k = 0; k < 2; ++k)
		lamp(b, foot_lamps[k][0], foot_lamps[k][1], 0);
	// The houses round the square: west, east and the two either side of Micklegate's mouth
	{
		static const row rows[4] = {{YORK_FOOT_HALF, -60, 0, -1},
									{-YORK_FOOT_HALF, YORK_FOOT_NORTH, 0, 1},
									{YORK_FOOT_HALF + 4, YORK_FOOT_NORTH, -1, 0},
									{-YORK_STREET_HALF, YORK_FOOT_NORTH, -1, 0}};
		static const unsigned char bays[4] = {5, 5, 3, 3};
		static const short lengths[4] = {-60 - YORK_FOOT_NORTH, -60 - YORK_FOOT_NORTH,
										 YORK_FOOT_HALF + 4 - YORK_STREET_HALF,
										 YORK_FOOT_HALF + 4 - YORK_STREET_HALF};

		// Their streets' names on their corners: Skeldergate's way (downstream) and North Street's
		// (up), by the river; either side of Micklegate's mouth, Bridge Street and Micklegate
		static const unsigned char plates[4][2] = {{YORK_LOOK_NAME_SKELDERGATE, 0},
												   {YORK_LOOK_NAME_NORTH, 1},
												   {YORK_LOOK_NAME_BRIDGE, 1},
												   {YORK_LOOK_NAME_MICKLEGATE, 0}};

		for (int k = 0; k < 4; ++k)
		{
			house hs[4];
			const int count = make_houses(0x51A3u + (unsigned int)k, bays[k], hs);

			place_houses(&rows[k], hs, count, lengths[k], -1, 0);
			b->plate_look = plates[k][0];
			b->plate_at = plates[k][1];
			row_draw(b, &rows[k], hs, count, 0, false);
		}
		signs(b, foot_signs, sizeof foot_signs / sizeof foot_signs[0]);
	}
}

/*
 * Micklegate Bar (sector 18): its gatehouse across the top of the street, of magnesian limestone,
 * floodlit; its arch through it, its corners cut; its battlements, a turret at each of its outer
 * corners; a lantern hung in its arch. The city walls off either side up on their grass banks,
 * battlemented, a
 * tower at each end. Up the inner bank west of the Bar, steps to the walls, a gate at their foot
 * and the way in at their head shut (the walls shut at dusk). Through it, outside the walls, the
 * banks going down again, Blossom Street's houses, its lamp, a terrace across its end
 */
#define WALL_UP 150	 // the walls, up from their foot to their battlements
#define WALL_OUT 600 // off either side of the Bar
#define MERLON 34	 // a merlon, across...
#define MERLON_UP 26 // ... and up
#define TURRET 24	 // a corner turret's half width
#define WALL_STEPS 6
#define WALL_STEPS_X (YORK_BAR_WIDE + 40) // the steps up to the walls, off the street's middle...
#define WALL_STEPS_WIDE 60				  // ... and across
static void battlements(builder *b, int x0, int x1, int y, int z, int count)
{
	for (int k = 0; k < count; ++k)
	{
		const int xa = x0 + (x1 - x0 - MERLON * (x1 > x0 ? 1 : -1)) * k / (count - 1);

		wall(b, xa, y, xa + (x1 > x0 ? MERLON : -MERLON), y, z, z, z + MERLON_UP, z + MERLON_UP, YORK_LOOK_WALLS, 4);
	}
}

// Its face at y (the south, the north), seen from the way it faces (-1 north, 1 south): its two
// piers either side of the arch, beside the street from the ground, past it from the bank (bank:
// its height there); its arch's corners cut; the span over the arch; its battlements
static void bar_face(builder *b, int c, int y, int facing, int bank)
{
	const int a = YORK_BAR_HALF, w = YORK_BAR_WIDE, z = slope_z(y), open = slope_z(YORK_BAR_Y) + YORK_BAR_OPENING;
	const int top = slope_z(YORK_BAR_Y) + YORK_BAR_TOP, s = facing > 0 ? 1 : -1; // (s: +x on its left)

	for (int side = -1; side <= 1; side += 2)
	{
		// (left to right: from x0 to x1)
		const int xa = c + side * a, xb = c + side * BANK_X, xc = c + side * w;
		const bool left = side == s;

		wall(b, left ? xb : xa, y, left ? xa : xb, y, z, z, open, open, YORK_LOOK_WALLS, 1);
		wall(b, left ? xc : xb, y, left ? xb : xc, y, bank, bank, open, open, YORK_LOOK_WALLS, 1);
		wall(b, left ? xa : xa - side * 36, y, left ? xa - side * 36 : xa, y, left ? open - 36 : open,
			 left ? open : open - 36, open, open, YORK_LOOK_WALLS, 2);
	}
	wall(b, c + s * w, y, c - s * w, y, open, open, top, top, YORK_LOOK_WALLS, 3);
	battlements(b, c + s * w, c - s * w, y, top, 6);
}

static void bar_sector(builder *b)
{
	const int c = york_street_x(YORK_STREET_SECTORS), h = YORK_STREET_HALF, a = YORK_BAR_HALF, w = YORK_BAR_WIDE;
	const int y = YORK_BAR_Y, yn = y - YORK_BAR_DEPTH, y_in = y + BANK_IN, y_out = yn - BANK_OUT;
	const int base = slope_z(y), open = base + YORK_BAR_OPENING, top = base + YORK_BAR_TOP;
	const int top_in = base + BANK_UP, walls = top_in + WALL_UP, in_foot = slope_z(y_in) + YORK_KERB, out_foot = slope_z(y_out);
	const int bank_n = top_in + (out_foot - top_in) * (y - yn) / (y - y_out); // (the outer bank's, at its north face)
	const short puddle[1][4] = {{(short)(c + 36), (short)(y - 60), 30, 34}}; // under it

	// The street on through it, Blossom Street, to the terrace across its end
	b->puddles = puddle;
	b->puddle_count = 1;
	ground(b, c + h + FLOOR_EDGE, c - h - FLOOR_EDGE, y, YORK_END_Y, 4, 6, 0, 1, YORK_LOOK_COBBLES);
	b->puddle_count = 0;
	for (int side = 0; side < 2; ++side)
	{
		const int s = side == 0 ? 1 : -1, xa = c + s * BANK_X, xb = c + s * (w + WALL_OUT);
		const int x0 = xa > xb ? xa : xb, x1 = xa + xb - x0;

		// The banks, inner and outer (north to south, west to east: as the floors are)
		{
			const int ix[4] = {x0, x1, x1, x0}, iy[4] = {y, y, y_in, y_in}, iz[4] = {top_in, top_in, in_foot, in_foot};
			const int ox[4] = {x0, x1, x1, x0}, oy[4] = {y_out, y_out, y, y}, oz[4] = {out_foot, out_foot, top_in, top_in};

			put(b, ix, iy, iz, YORK_LOOK_MOUND, 0, 1);
			put(b, ox, oy, oz, YORK_LOOK_MOUND, 0, 1);
		}
		// Their ends beside the street (left to right from the street)
		if (side == 0)
		{
			wall(b, xa, y_in, xa, y, in_foot, slope_z(y) + YORK_KERB, in_foot, top_in, YORK_LOOK_MOUND, 1);
			wall(b, xa, yn, xa, y_out, slope_z(yn), out_foot, bank_n, out_foot, YORK_LOOK_MOUND, 1);
		}
		else
		{
			wall(b, xa, y, xa, y_in, slope_z(y) + YORK_KERB, in_foot, top_in, in_foot, YORK_LOOK_MOUND, 1);
			wall(b, xa, y_out, xa, yn, out_foot, slope_z(yn), out_foot, bank_n, YORK_LOOK_MOUND, 1);
		}
		// The walls on them, in pieces (their stone the right size), battlemented, a tower at the end
		for (int k = 0; k < 4; ++k)
			wall(b, c + s * (w + WALL_OUT * k / 4), y, c + s * (w + WALL_OUT * (k + 1) / 4), y, top_in, top_in, walls, walls,
				 YORK_LOOK_WALLS, 2);
		battlements(b, c + s * (w + 20), c + s * (w + WALL_OUT - 20), y, walls, 6);
		column(b, xb, y, 40, top_in - 10, walls + 50, YORK_LOOK_WALLS, 2);
		// The gatehouse's side, over the outer bank and the walls (seen from outside it)
		b->one_sided = true;
		if (side == 0)
			wall(b, c + w, yn, c + w, y, bank_n, top_in, top, top, YORK_LOOK_WALLS, 3);
		else
			wall(b, c - w, y, c - w, yn, top_in, bank_n, top, top, YORK_LOOK_WALLS, 3);
		b->one_sided = false;
	}
	// The gatehouse: its two faces, its turrets, the way through it (its sides, its ceiling, its lantern)
	bar_face(b, c, y, 1, top_in);
	bar_face(b, c, yn, -1, bank_n);
	column(b, c + w, yn, TURRET, top - 160, top + MERLON_UP + 40, YORK_LOOK_WALLS, 4);
	column(b, c - w, yn, TURRET, top - 160, top + MERLON_UP + 40, YORK_LOOK_WALLS, 4);
	wall(b, c + a, y, c + a, yn, slope_z(y), slope_z(yn), open, open, YORK_LOOK_ASHLAR, 1);
	wall(b, c - a, yn, c - a, y, slope_z(yn), slope_z(y), open, open, YORK_LOOK_ASHLAR, 1);
	{
		const int x[4] = {c + a, c - a, c - a, c + a}, yy[4] = {y, y, yn, yn}, z[4] = {open, open, open, open};

		put(b, x, yy, z, YORK_LOOK_ASHLAR, 2, 0);
	}
	box(b, c - 7, y - 67, c + 7, y - 53, open - 30, open - 8, YORK_LOOK_LAMP, 2);
	// The steps up the inner bank to the walls, west of the Bar: a tread and a riser each, the gate
	// across their foot, the way onto the walls at their head shut
	{
		const int lo = c + WALL_STEPS_X, hi = lo + WALL_STEPS_WIDE;

		for (int i = 0; i < WALL_STEPS; ++i)
		{
			const int ya = y_in - i * BANK_IN / WALL_STEPS, yb = y_in - (i + 1) * BANK_IN / WALL_STEPS;
			const int z = in_foot + (top_in - in_foot) * (i + 1) / WALL_STEPS, below = in_foot + (top_in - in_foot) * i / WALL_STEPS;
			const int x[4] = {hi, lo, lo, hi}, yy[4] = {yb, yb, ya, ya}, zz[4] = {z, z, z, z};

			put(b, x, yy, zz, YORK_LOOK_ASHLAR, 1, 0);
			b->one_sided = true;
			wall(b, hi, ya, lo, ya, below, below, z, z, YORK_LOOK_ASHLAR, 1);
			b->one_sided = false;
		}
		wall(b, hi, y_in + 2, lo, y_in + 2, in_foot, in_foot, in_foot + 70, in_foot + 70, YORK_LOOK_RAIL, 2);
		b->one_sided = true;
		wall(b, hi + 6, y + 2, lo - 6, y + 2, top_in, top_in, top_in + 110, top_in + 110, YORK_LOOK_DARK, 3);
		b->one_sided = false;
	}
	// Blossom Street: its houses either side, their ends toward the Bar; its lamp; the terrace across its end
	{
		house hs[4];
		const row west = {c + h, y_out, 0, -1}, east = {c - h, YORK_END_Y, 0, 1}, end = {c + h, YORK_END_Y, -1, 0};
		int count = make_houses(0xB105u, 3, hs);

		place_houses(&west, hs, count, y_out - YORK_END_Y, -1, 0);
		row_draw(b, &west, hs, count, 0, false);
		house_end(b, c + h, y_out, 0, 1, &hs[0]);
		count = make_houses(0xB106u, 3, hs);
		place_houses(&east, hs, count, y_out - YORK_END_Y, -1, 0);
		row_draw(b, &east, hs, count, 0, false);
		house_end(b, c - h, y_out, 1, 1, &hs[count - 1]);
		count = make_houses(0xB10Eu, 3, hs);
		place_houses(&end, hs, count, 2 * h, -1, 0);
		row_draw(b, &end, hs, count, 0, false);
	}
	lamp(b, c - YORK_KERB_OUT - FURNITURE_IN, yn - OUTSIDE_LAMP, slope_z(yn - OUTSIDE_LAMP));
}

int york_sector_quads(int sector, york_quad *out, int max)
{
	builder b = {out, max, 0, false, YORK_FACING_NONE, YORK_TINT_NONE, YORK_DETAIL_NONE, 0, -1, 0, 0, 0, 0, 0, 0, 0};

	if (light_count < 0)
		find_lights();
	if (sector == 0)
		bridge_sector(&b);
	else if (sector == 1)
		foot_sector(&b);
	else if (sector < YORK_SECTORS - 1 && york_square(sector - 2))
		square_sector(&b, sector - 2);
	else if (sector < YORK_SECTORS - 1)
		street_sector(&b, sector - 2);
	else if (sector == YORK_SECTORS - 1)
		bar_sector(&b);
	if (sector >= 0 && sector < YORK_SECTORS)
		sector_props(&b, sector);
	return b.count;
}

// --- Far off: the same sector, lighter (york_far_quads)

// (32 bits do: a face's sides, and the floors' joined ones, are a few thousand long at most)
typedef struct
{
	int x, y, z;
} far_vec;

static far_vec far_between(const york_quad *q, int to, int from)
{
	const far_vec v = {q->x[to] - q->x[from], q->y[to] - q->y[from], q->z[to] - q->z[from]};

	return v;
}

static far_vec far_cross(far_vec a, far_vec b)
{
	const far_vec c = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};

	return c;
}

// Its front's way (its corners go round clockwise seen from there), twice its area long
static far_vec far_normal(const york_quad *q)
{
	return far_cross(far_between(q, 3, 1), far_between(q, 2, 0));
}

// The same way, a and b: parallel, not opposite
static bool far_along(far_vec a, far_vec b)
{
	const far_vec c = far_cross(a, b);

	return c.x == 0 && c.y == 0 && c.z == 0 && a.x * b.x + a.y * b.y + a.z * b.z > 0;
}

static bool far_dropped(const york_quad *q)
{
	const int l = q->look;
	int low = q->z[0];

	if (q->detail == YORK_DETAIL_NEAR || l == YORK_LOOK_GRIME || l == YORK_LOOK_GRATE || l == YORK_LOOK_PUDDLE ||
		l == YORK_LOOK_IRON || YORK_IS_SIGN(l) || l == YORK_LOOK_PAINT)
		return true;
	for (int k = 1; k < 4; ++k)
		low = q->z[k] < low ? q->z[k] : low;
	if (low > YORK_FAR_TOP)
	{
		const far_vec n = far_normal(q);

		return n.x == 0 && n.y == 0 && n.z > 0;
	}
	return false;
}

static bool far_joins(int look)
{
	return look == YORK_LOOK_COBBLES || look == YORK_LOOK_PAVE || look == YORK_LOOK_STAITH || look == YORK_LOOK_SLATE ||
		   look == YORK_LOOK_PANTILE || look == YORK_LOOK_WATER || look == YORK_LOOK_MOUND;
}

static bool far_same_corner(const york_quad *a, int i, const york_quad *b, int j)
{
	return a->x[i] == b->x[j] && a->y[i] == b->y[j] && a->z[i] == b->z[j];
}

/*
 * b joined onto a, if they share an edge (a's corners i, i + 1 are b's j + 1, j: both go round
 * the same way) and the edges either side of it run straight on: one quad, a's corners i and
 * i + 1 now b's far ones. Its corner order a's (round the same way, its first corner where it was)
 */
static bool far_join(york_quad *a, const york_quad *b)
{
	if (a->look != b->look || a->tint != b->tint || a->rank != b->rank || a->floor != b->floor ||
		a->one_sided != b->one_sided || a->facing != b->facing || a->detail != b->detail)
		return false;
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
		{
			const int i1 = (i + 1) & 3, i2 = (i + 2) & 3, i3 = (i + 3) & 3, j1 = (j + 1) & 3, j2 = (j + 2) & 3,
					  j3 = (j + 3) & 3;

			if (!far_same_corner(a, i, b, j1) || !far_same_corner(a, i1, b, j))
				continue;
			{
				// Round the whole: a's i + 2, i + 3, i (straight through, from a's i + 3 on to b's
				// j + 2), b's j + 2, j + 3, a's i + 1 (straight through, from b's j + 3 on to a's i + 2)
				const far_vec in_a = far_between(a, i, i3), on_b = {b->x[j2] - a->x[i], b->y[j2] - a->y[i], b->z[j2] - a->z[i]};
				const far_vec in_b = {a->x[i1] - b->x[j3], a->y[i1] - b->y[j3], a->z[i1] - b->z[j3]},
							  on_a = far_between(a, i2, i1);

				// (b's far corners on the lines of a's sides, so in its plane; and the lamps' light the
				// same along it: a pool of it keeps its tiles)
				if (!far_along(in_a, on_b) || !far_along(in_b, on_a) ||
					a->dark[i] != a->dark[i3] || a->dark[i] != b->dark[j2] || a->dark[i1] != a->dark[i2] ||
					a->dark[i1] != b->dark[j3])
					return false;
				a->x[i] = b->x[j2];
				a->y[i] = b->y[j2];
				a->z[i] = b->z[j2];
				a->dark[i] = b->dark[j2];
				a->x[i1] = b->x[j3];
				a->y[i1] = b->y[j3];
				a->z[i1] = b->z[j3];
				a->dark[i1] = b->dark[j3];
				return true;
			}
		}
	return false;
}

#define FAR_WINDOW 12

int york_far_quads(york_quad *q, int n)
{
	int m = 0;

	for (int i = 0; i < n; ++i)
		if (!far_dropped(&q[i]))
			q[m++] = q[i];
	/*
	 * Joined again and again till none can be: a row of tiles, then the rows. Each with those just
	 * after it in the list only (FAR_WINDOW of them: a row of tiles is put in order, and its next
	 * row after it): quick enough going in on the Saturn
	 */
	for (int pass = 0; pass < 8; ++pass)
	{
		bool joined = false;

		for (int i = 0; i < m; ++i)
		{
			if (!far_joins(q[i].look))
				continue;
			for (int j = i + 1; j < m && j <= i + FAR_WINDOW; ++j)
			{
				// (not a face with a picture after it: the picture would follow the one before)
				if (q[j].look != q[i].look || (j + 1 < m && YORK_ON_PREVIOUS(q[j + 1].look)) || !far_join(&q[i], &q[j]))
					continue;
				for (int k = j + 1; k < m; ++k)
					q[k - 1] = q[k];
				--m;
				j = i; // (from the next one on again: the joined face is bigger)
				joined = true;
			}
		}
		if (!joined)
			break;
	}
	return m;
}
#ifdef __GNUC__
#pragma GCC pop_options
#endif

int york_sector_of(int y)
{
	if (y >= 0)
		return 0;
	if (y >= YORK_FOOT_NORTH)
		return 1;
	if (y < YORK_BAR_Y)
		return YORK_SECTORS - 1;
	return 2 + (YORK_FOOT_NORTH - y) / YORK_SECTOR;
}

int york_sector_middle(int sector)
{
	if (sector <= 0)
		return YORK_BRIDGE_SOUTH / 2;
	if (sector == 1)
		return YORK_FOOT_NORTH / 2;
	if (sector >= YORK_SECTORS - 1)
		return YORK_BAR_Y - 300;
	return YORK_FOOT_NORTH - (sector - 2) * YORK_SECTOR - YORK_SECTOR / 2;
}

// --- Where you can walk

// The signs' posts and legs (signs): in the way
static bool sign_posts(walker_area *a, const sign_at *s, int count)
{
	bool ok = true;

	for (; count > 0 && ok; --count, ++s)
		for (int k = -3; k <= 3 && ok; k += 3)
		{
			const int x = s->x + s->half * s->fy * k / 4, y = s->y - s->half * s->fx * k / 4;

			if ((k == 0 && (s->kind & SIGN_POST)) || (k != 0 && (s->kind & SIGN_LEGS)))
				ok = walker_area_add_roof(a, x - 4, y - 4, x + 4, y + 4, WALL_HIGH);
		}
	return ok;
}

bool york_area(walker_area *a)
{
	const int w = YORK_FOOT_HALF, n = YORK_FOOT_NORTH, h = YORK_STREET_HALF;
	bool ok = true;

	walker_area_clear(a);
	// The bridge, its parapets, the far bank's end
	ok = ok && walker_area_add_roof(a, -YORK_BRIDGE_HALF, 0, YORK_BRIDGE_HALF, YORK_BRIDGE_SOUTH, 0);
	ok = ok && walker_area_add_roof(a, YORK_BRIDGE_HALF, 0, STAITH_EAST, YORK_BRIDGE_SOUTH, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, -STAITH_EAST, 0, -YORK_BRIDGE_HALF, YORK_BRIDGE_SOUTH, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, -STAITH_EAST, YORK_BRIDGE_SOUTH, STAITH_EAST, YORK_BRIDGE_SOUTH + 40, WALL_HIGH);
	// The bridge's foot, its houses west and east, its edge along the river (the low wall), but the steps
	ok = ok && walker_area_add_roof(a, -w, n, w, 0, 0);
	ok = ok && walker_area_add_roof(a, w, n - 200, w + 340, -40, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, -w - 340, n - 200, -w, -40, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, w, -40, w + 340, 20, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, -w - 340, -40, -w, 20, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, -w, 0, -YORK_BRIDGE_HALF, 20, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, YORK_BRIDGE_HALF, 0, STAIRS_EAST, STAITH_NORTH, WALL_HIGH);
	// (west of the steps: the houses' corner, w on, above)
	// The steps down, each a little lower (higher than the staith they're on: you're on them)
	for (int i = 0; i < STAIRS_STEPS && ok; ++i)
		ok = walker_area_add_roof(a, STAIRS_EAST, i * STAIRS_TREAD, STAIRS_WEST, (i + 1) * STAIRS_TREAD,
								  YORK_STAITH_Z * (i + 1) / STAIRS_STEPS);
	// The phone box, the lamps and the staith's bollards: in the way
	ok = ok && walker_area_add_roof(a, STAITH_LAMP_X - 4, STAITH_LAMP_Y - 4, STAITH_LAMP_X + 4, STAITH_LAMP_Y + 4, WALL_HIGH);
	for (int k = 0; k < BOLLARDS && ok; ++k)
		ok = walker_area_add_roof(a, bollards[k][0] - 6, bollards[k][1] - 6, bollards[k][0] + 6, bollards[k][1] + 6,
								  YORK_STAITH_Z + BOLLARD_HIGH);
	ok = ok && walker_area_add_roof(a, KIOSK_X - KIOSK_HALF, KIOSK_Y - KIOSK_HALF, KIOSK_X + KIOSK_HALF,
									KIOSK_Y + KIOSK_HALF, WALL_HIGH);
	// The bins and the bicycles: as high as they are (you're kept off them by your feet, not your
	// body: under your waist), and the litter piles against them
	for (int k = 0; k < BINS && ok; ++k)
	{
		int x, y, z;

		bin_at(k, &x, &y, &z);
		ok = walker_area_add_roof(a, x - BIN_RADIUS, y - BIN_RADIUS, x + BIN_RADIUS, y + BIN_RADIUS, z + BIN_HIGH);
	}
	for (int k = 0; k < BIKES && ok; ++k)
	{
		bike o;

		bike_at(k, &o);
		{
			// (its box: its wheels' line and its top over toward what it leans on)
			const int za = bike_z(&o, o.y0), zb = bike_z(&o, o.y1), top = (za > zb ? za : zb) + BIKE_HIGH;
			const int xa = (o.x0 < o.x1 ? o.x0 : o.x1) + (o.lean_x < 0 ? o.lean_x : 0) - 2;
			const int xb = (o.x0 > o.x1 ? o.x0 : o.x1) + (o.lean_x > 0 ? o.lean_x : 0) + 2;
			const int ya = (o.y0 < o.y1 ? o.y0 : o.y1) + (o.lean_y < 0 ? o.lean_y : 0) - 2;
			const int yb = (o.y0 > o.y1 ? o.y0 : o.y1) + (o.lean_y > 0 ? o.lean_y : 0) + 2;

			ok = walker_area_add_roof(a, xa, ya, xb, yb, top);
		}
	}
	for (int k = 0; k < 2; ++k)
		ok = ok && walker_area_add_roof(a, foot_lamps[k][0] - 4, foot_lamps[k][1] - 4, foot_lamps[k][0] + 4,
										foot_lamps[k][1] + 4, WALL_HIGH);
	// (the foot's signs; the signals' poles on the bridge's end, far_signs' first two: the rest are
	// past the road's wall)
	ok = ok && sign_posts(a, foot_signs, sizeof foot_signs / sizeof foot_signs[0]);
	ok = ok && sign_posts(a, far_signs, 2);
	// The staith, walled by the river and the bridge (its side's 110 up: too high to climb)
	ok = ok && walker_area_add_roof(a, STAITH_EAST, STAITH_NORTH, STAITH_WEST, STAITH_SOUTH, YORK_STAITH_Z);
	ok = ok && walker_area_add_roof(a, STAITH_WEST, 0, STAITH_WEST + 40, STAITH_SOUTH + 40, WALL_HIGH);
	ok = ok && walker_area_add_roof(a, STAITH_EAST, STAITH_SOUTH, STAITH_WEST, STAITH_SOUTH + 40, WALL_HIGH);
	// Micklegate, sector by sector: a straight's level strips every YORK_STRIP, each up on the
	// last by its rise, across it (houses either side, and round the bridge's foot's north edge), its
	// pavements a kerb up (or raised); a square level across (houses round it but where the
	// straights come in)
	for (int j = 0; j < YORK_STREET_SECTORS && ok; ++j)
	{
		const int ys = YORK_Y_OF(j), yn = ys - YORK_SECTOR, c = york_street_x(j), d = HOUSES_DEEP;

		if (york_square(j))
		{
			const int next = york_street_x(j + 1), x_lo = (c < next ? c : next) - h, x_hi = (c > next ? c : next) + h;
			int lx, ly;

			ok = ok && walker_area_add_roof(a, x_lo - d, ys, c - h, ys + d, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, c + h, ys, x_hi + d, ys + d, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, x_lo - d, yn - d, next - h, yn, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, next + h, yn - d, x_hi + d, yn, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, x_hi, yn, x_hi + d, ys, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, x_lo - d, yn, x_lo, ys, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, x_lo, yn, x_hi, ys, slope_z(ys));
			square_lamp(j, &lx, &ly);
			ok = ok && walker_area_add_roof(a, lx - 4, ly - 4, lx + 4, ly + 4, WALL_HIGH);
			// The steps up onto the next straight's raised pavement
			if (YORK_RAISED((j + 1) >> 2) > 0)
			{
				const int r = (j + 1) >> 2, sign = YORK_RAISED_SIDE(r) == 0 ? 1 : -1;
				const int xa = next + sign * RAISED_KERB_OUT, xb = next + sign * (h + HOUSE_BACK);
				const int top = slope_z(yn) + YORK_KERB + YORK_RAISED(r);

				for (int i = 0; i < YORK_STEPS && ok; ++i)
				{
					const int ya = yn + (YORK_STEPS - i) * YORK_STEP_TREAD;

					ok = walker_area_add_roof(a, xa, ya - YORK_STEP_TREAD, xb, ya,
											  slope_z(yn) + (top - slope_z(yn)) * (i + 1) / YORK_STEPS);
				}
			}
			continue;
		}
		{
			// A straight: its houses, and in the way on its pavements, its lamp post and its pole, its
			// raised pavement's railings
			const int in = YORK_KERB_OUT + FURNITURE_IN, lamp_x = lamp_side(j) == 0 ? c + in : c - in;
			const int pole_x = pole_side(j) == 1 ? c - in : c + in;

			ok = ok && walker_area_add_roof(a, c + h, yn, c + h + d, ys, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, c - h - d, yn, c - h, ys, WALL_HIGH);
			ok = ok && walker_area_add_roof(a, lamp_x - 4, LAMP_Y(ys) - 4, lamp_x + 4, LAMP_Y(ys) + 4, WALL_HIGH);
			if (HAS_POLE(j))
				ok = ok && walker_area_add_roof(a, pole_x - 6, POLE_Y(ys) - 6, pole_x + 6, POLE_Y(ys) + 6, WALL_HIGH);
		}
		for (int side = 0; side < 2 && ok; ++side)
			for (int y = ys; y > yn && ok; y -= 2 * YORK_STRIP)
				if (raise_at(j, side, y - 2 * YORK_STRIP) >= 12)
				{
					const int x = side == 0 ? c + RAISED_KERB_OUT : c - RAISED_KERB_OUT;

					ok = walker_area_add_roof(a, x - 3, y - 2 * YORK_STRIP, x + 3, y,
											  slope_z(y) + YORK_KERB + raise_at(j, side, y) + RAIL_HIGH);
				}
		for (int k = 0; k < 8 && ok; ++k)
		{
			const int y = ys - k * YORK_STRIP, mid = y - YORK_STRIP / 2, z = slope_z(mid);

			ok = walker_area_add_roof(a, c - h, y - YORK_STRIP, c + h, y, z);
			// (its pavements, a kerb up, or raised)
			ok = ok &&
				 walker_area_add_roof(a, c + kerb_out(j, 0), y - YORK_STRIP, c + h, y,
									  z + YORK_KERB + raise_at(j, 0, mid)) &&
				 walker_area_add_roof(a, c - h, y - YORK_STRIP, c - kerb_out(j, 1), y,
									  z + YORK_KERB + raise_at(j, 1, mid));
		}
	}
	// Through the Bar between its piers, on along Blossom Street to the terrace across its end: the
	// save stops there. Its banks and the walls either side not for walking (the walls shut at dusk:
	// behind the houses' blocks)
	{
		const int c = york_street_x(YORK_STREET_SECTORS), d = HOUSES_DEEP, yn = YORK_BAR_Y - YORK_BAR_DEPTH;
		const int lx = c - YORK_KERB_OUT - FURNITURE_IN, ly = yn - OUTSIDE_LAMP;

		for (int y = YORK_BAR_Y; y > YORK_END_Y && ok; y -= YORK_STRIP)
			ok = walker_area_add_roof(a, c - h, y - YORK_STRIP, c + h, y, slope_z(y - YORK_STRIP / 2));
		ok = ok && walker_area_add_roof(a, c + h, YORK_END_Y - 400, c + h + d, YORK_BAR_Y, WALL_HIGH);
		ok = ok && walker_area_add_roof(a, c - h - d, YORK_END_Y - 400, c - h, YORK_BAR_Y, WALL_HIGH);
		ok = ok && walker_area_add_roof(a, c + YORK_BAR_HALF, yn, c + h, YORK_BAR_Y, WALL_HIGH);
		ok = ok && walker_area_add_roof(a, c - h, yn, c - YORK_BAR_HALF, YORK_BAR_Y, WALL_HIGH);
		ok = ok && walker_area_add_roof(a, lx - 4, ly - 4, lx + 4, ly + 4, WALL_HIGH);
		ok = ok && walker_area_add_roof(a, c - h, YORK_END_Y - 40, c + h, YORK_END_Y, WALL_HIGH);
	}
	return ok;
}

int york_ground(int x, int y)
{
	if (x >= STAITH_EAST && x <= STAITH_WEST && y >= STAITH_NORTH && y <= STAITH_SOUTH)
		return YORK_STAITH_Z;
	return slope_z(y);
}

world_point york_start(void)
{
	world_point p = {0, YORK_START_Y};
	return p;
}

// --- The load-in

int york_look(int step, int distance, int rank)
{
	const int outline = distance * YORK_RING_STEPS + rank;
	const int flat = outline + YORK_FLAT_STEPS + rank * YORK_RANK_STEPS;
	const int textured = flat + YORK_TEXTURE_STEPS + rank * YORK_RANK_STEPS;

	return step >= textured ? YORK_LOOK_TEXTURED : step >= flat ? YORK_LOOK_FLAT : step >= outline ? YORK_LOOK_OUTLINE
																										: YORK_LOOK_NONE;
}

int york_load_for(int step, int sector, int here)
{
	const int start = york_sector_of(YORK_START_Y);
	const int now = sector > here ? sector - here : here - sector, then = sector > start ? sector - start : start - sector;

	// (york_look: a sector a ring further off is a ring's steps behind)
	return step + (now - then) * YORK_RING_STEPS;
}

int york_load_steps(void)
{
	const int last = YORK_RANKS - 1;

	return (YORK_SECTORS - 1) * YORK_RING_STEPS + last + YORK_FLAT_STEPS + YORK_TEXTURE_STEPS +
		   2 * last * YORK_RANK_STEPS + 1;
}

// --- The fights' places

#define STOP_Y(k) (YORK_Y_OF(k) - YORK_SECTOR / 2)
#define STOP_X(k) YORK_REACH_X((k) / 4) // (the square's: in line with the straight you come up)
#define ZHOU_Y (YORK_BAR_Y + 140)
const york_stop york_stops[YORK_STOPS] = {
	{&fight_shaz, 420, 300, YORK_STAITH_Z, 220, 500, STAITH_NORTH + 140, 0x5A2},
	{&fight_kieran, STOP_X(3), STOP_Y(3), YORK_STREET_Z(STOP_Y(3)), 150, STOP_X(3), STOP_Y(3) + 140, 0x9C1},
	{&fight_terry, STOP_X(7), STOP_Y(7), YORK_STREET_Z(STOP_Y(7)), 150, STOP_X(7), STOP_Y(7) + 140, 0x3E7},
	{&fight_dunc, STOP_X(11), STOP_Y(11), YORK_STREET_Z(STOP_Y(11)), 150, STOP_X(11), STOP_Y(11) + 140, 0x7B3},
	{&fight_zhou, YORK_REACH_X(3), ZHOU_Y, YORK_STREET_Z(ZHOU_Y), 150, YORK_REACH_X(3), ZHOU_Y + 140, 0x1D5},
};

bool york_stop_reached(int stop, world_point feet, int z)
{
	const york_stop *s = &york_stops[stop];

	if (stop == 0)
		return z <= YORK_STAITH_Z + 20 && feet.y >= s->reach_y && feet.x >= STAITH_EAST; // onto the staith, off the steps
	return feet.y <= s->reach_y && feet.y > s->y - 400;
}

// --- The camera

// Whether a point's on one of the roofs listed (indexes into the area's)
static bool on_any(const walker_area *a, const short *roofs, int n, int x, int y)
{
	for (int k = 0; k < n; ++k)
	{
		const world_rect *r = &a->rects[roofs[k]];

		if (x >= r->x_min && x <= r->x_max && y >= r->y_min && y <= r->y_max)
			return true;
	}
	return false;
}

#define CAMERA_ROOFS 24 // the most that can stand by the line behind him (more: every roof's tested)

int york_camera_back(const walker_area *a, world_point feet, int yaw, int camera_z)
{
	const int fx = -walker_sin(yaw), fy = -walker_cos(yaw); // the way he faces, x1024
	const int c = YORK_CAMERA_CLEAR;
	const int ex = feet.x - fx * YORK_CAMERA_BACK / 1024, ey = feet.y - fy * YORK_CAMERA_BACK / 1024;
	const int x_min = (feet.x < ex ? feet.x : ex) - c, x_max = (feet.x > ex ? feet.x : ex) + c;
	const int y_min = (feet.y < ey ? feet.y : ey) - c, y_max = (feet.y > ey ? feet.y : ey) + c;
	short roofs[CAMERA_ROOFS];
	int n = 0, clear = 0;

	// The roofs higher than the camera by the line behind him (its box, and the clearance round
	// it): the few each place on it is tested against, not the whole town's, 50 times a step
	for (int i = 0; i < a->count && n <= CAMERA_ROOFS; ++i)
	{
		const world_rect *r = &a->rects[i];

		// (not a post: it goes past one, too thin to put it off)
		if (a->heights[i] > camera_z && r->x_max >= x_min && r->x_min <= x_max && r->y_max >= y_min &&
			r->y_min <= y_max && (r->x_max - r->x_min > 16 || r->y_max - r->y_min > 16))
		{
			if (n < CAMERA_ROOFS)
				roofs[n] = (short)i;
			++n;
		}
	}
	for (int back = YORK_CAMERA_BACK / 10; back <= YORK_CAMERA_BACK; back += YORK_CAMERA_BACK / 10)
	{
		const int x = feet.x - fx * back / 1024, y = feet.y - fy * back / 1024;

		if (n > CAMERA_ROOFS)
		{
			// (too many to list: the area's highest roof at each place, as the walker finds it)
			if (walker_area_height(a, x, y) > camera_z || walker_area_height(a, x + c, y) > camera_z ||
				walker_area_height(a, x - c, y) > camera_z || walker_area_height(a, x, y + c) > camera_z ||
				walker_area_height(a, x, y - c) > camera_z)
				break;
		}
		else if (on_any(a, roofs, n, x, y) || on_any(a, roofs, n, x + c, y) || on_any(a, roofs, n, x - c, y) ||
				 on_any(a, roofs, n, x, y + c) || on_any(a, roofs, n, x, y - c))
			break;
		clear = back;
	}
	return clear;
}

int york_angle(int rise, int run)
{
	// The angle whose sine over cosine is rise over run: halved towards it, 14 times (no tan table)
	int lo = -0x3FFF, hi = 0x3FFF;

	if (run <= 0)
		return rise >= 0 ? 0x3FFF : -0x3FFF;
	while (hi - lo > 2)
	{
		const int mid = (lo + hi) / 2;

		// sin(mid) x run against cos(mid) x rise: the sine's still too small, the angle's further up
		if (walker_sin(mid) * run < walker_cos(mid) * rise)
			lo = mid;
		else
			hi = mid;
	}
	return (lo + hi) / 2;
}

// --- The flights of steps, and climbing them

void york_flight_get(int k, york_flight *f)
{
	if (k == 0)
	{
		// The staith's, down beside the bridge: its foot on the staith (its last tread's its level),
		// its head the bridge's foot's edge. Its lane clear of the bridge's side and the houses' corner
		f->x_lo = STAIRS_EAST;
		f->x_hi = STAIRS_WEST;
		f->lane_lo = STAIRS_EAST + WALKER_RADIUS;
		f->lane_hi = STAIRS_WEST - WALKER_RADIUS;
		f->foot_y = (STAIRS_STEPS - 1) * STAIRS_TREAD;
		f->up = -1;
		f->risers = STAIRS_STEPS;
		f->tread = STAIRS_TREAD;
		f->z_foot = YORK_STAITH_Z;
		f->z_head = 0;
		f->from_head = true; // (foot_sector: MUD_Z x (i + 1) / STAIRS_STEPS, i from the head)
		f->open = -1;		 // (east: over the staith, the bridge beyond)
		return;
	}
	{
		// Up onto a raised pavement from the square at its foot (square_sector, raised_steps): the
		// second straight's (from sector 3's square), the third's (7's). Its lane between the
		// railing and the houses
		const int j = k == 1 ? 3 : 7, r = (j + 1) >> 2, sign = YORK_RAISED_SIDE(r) == 0 ? 1 : -1;
		const int c = york_street_x(j + 1), y = YORK_Y_OF(j + 1), z0 = slope_z(y);
		const int xa = c + sign * RAISED_KERB_OUT, xb = c + sign * (YORK_STREET_HALF + HOUSE_BACK);
		const int la = c + sign * (RAISED_KERB_OUT + 3 + WALKER_RADIUS + 1);
		const int lb = c + sign * (YORK_STREET_HALF - WALKER_RADIUS);

		f->x_lo = (short)(xa < xb ? xa : xb);
		f->x_hi = (short)(xa < xb ? xb : xa);
		f->lane_lo = (short)(la < lb ? la : lb);
		f->lane_hi = (short)(la < lb ? lb : la);
		f->foot_y = (short)(y + YORK_STEPS * YORK_STEP_TREAD); // (its first tread's above the square)
		f->up = -1;
		f->risers = YORK_STEPS;
		f->tread = YORK_STEP_TREAD;
		f->z_foot = (short)z0;
		f->z_head = (short)(z0 + YORK_KERB + YORK_RAISED(r));
		f->from_head = false;
		f->open = (signed char)-sign; // (the street's side: the houses' on the other)
	}
}

int york_flight_z(const york_flight *f, int j)
{
	const int n = f->risers, k = j < 0 ? 0 : j > n ? n : j;

	// (As they're built: each tread exactly where the area has it)
	if (f->from_head)
		return f->z_head - (f->z_head - f->z_foot) * (n - k) / n;
	return f->z_foot + (f->z_head - f->z_foot) * k / n;
}

// The climber's p x1024 (his middle's place along it, in treads)
static int climb_p(const york_climb *c)
{
	return c->p2 * 512 + c->way * c->t;
}

// His body's height at p (x1024): between his feet's treads
static int body_z(const york_flight *f, int p)
{
	const int n = f->risers, k = p < 0 ? 0 : p > n * 1024 ? n * 1024 : p;

	return f->z_foot + (f->z_head - f->z_foot) * k / (n * 1024);
}

// Facing the way (1 up the flight, -1 down): an ANGLE (yaw 0 faces north, -y)
static int way_yaw(const york_flight *f, int way)
{
	return f->up * way < 0 ? 0 : 0x8000;
}

static int floor_div(int a, int b)
{
	return a >= 0 ? a / b : -((-a + b - 1) / b);
}

bool york_climb_start(york_climb *c, int x, int y, int z, int dx, int dy, int yaw)
{
	for (int k = 0; k < YORK_FLIGHTS; ++k)
	{
		york_flight f;
		int a, along, way, p, p2, t;

		york_flight_get(k, &f);
		a = (y - f.foot_y) * f.up; // along it, up from its first riser
		// Over it, or brushing it (as wide as he is: walking up beside it, he'd tread its edge)
		if (x < f.x_lo - WALKER_RADIUS || x > f.x_hi + WALKER_RADIUS || a < -f.tread / 2 ||
			a > f.risers * f.tread - f.tread / 2)
			continue;
		p = a * 1024 / f.tread + 512;
		// And as high as it is there, not below its side (on the staith by the steps) or over it
		if (z < body_z(&f, p) - WALKER_STEP_UP - 4 || z > body_z(&f, p) + WALKER_STEP_UP + 4)
			continue;
		along = dy * f.up;
		// Stood, it's taken only as you step onto it; and only along it at its ends (along its
		// head's edge, or its foot's, you walk on by)
		if (along == 0 && (dx == 0 || a < f.tread / 2 || a > f.risers * f.tread - 3 * f.tread / 2))
			continue;
		way = along > 0 ? 1 : along < 0 ? -1 : (-walker_cos(yaw) * f.up >= 0 ? 1 : -1);
		// The stair he's partway up (or down), from p (where he is, x1024): from the half behind him
		if (way > 0)
		{
			p2 = 2 * floor_div(p - 512, 1024) + 1;
			t = p - p2 * 512;
		}
		else
		{
			p2 = 2 * -floor_div(512 - p, 1024) + 1; // (rounded up)
			t = p2 * 512 - p;
		}
		if (p2 < -1)
			p2 = -1;
		if (p2 > 2 * f.risers + 1)
			p2 = 2 * f.risers + 1;
		c->flight = (signed char)k;
		c->way = (signed char)way;
		c->p2 = (short)p2;
		c->t = (short)(t < 0 ? 0 : t > 1023 ? 1023 : t);
		c->moving = true;
		c->turn_wanted = false;
		c->turn = 0;
		c->upper = 0;
		c->x = x;
		c->yaw = yaw & 0xFFFF;
		return true;
	}
	return false;
}

// An angle eased towards another a quarter of the way (the shorter way round), landing
static int ease_yaw(int now, int to)
{
	const int d = ((to - now + 0x8000) & 0xFFFF) - 0x8000;

	if (d > -64 && d < 64)
		return to & 0xFFFF;
	return (now + d / 4) & 0xFFFF;
}

bool york_climb_step(york_climb *c, bool forward, bool back, bool run)
{
	york_flight f;

	york_flight_get(c->flight, &f);
	// Into its lane, square to it
	{
		const int lane = c->x < f.lane_lo ? f.lane_lo : c->x > f.lane_hi ? f.lane_hi : c->x;
		const int d = lane - c->x;

		c->x += d / 4 + (d > 0 ? 1 : d < 0 ? -1 : 0);
	}
	if (c->turn > 0)
	{
		// Turning about, stood: half a turn over the turn's steps, then the other way's his
		c->yaw = (c->yaw + 0x8000 / YORK_CLIMB_TURN) & 0xFFFF;
		if (--c->turn == 0)
		{
			c->way = (signed char)-c->way;
			c->yaw = way_yaw(&f, c->way);
		}
		return true;
	}
	c->yaw = ease_yaw(c->yaw, way_yaw(&f, c->way));
	if (back)
		c->turn_wanted = true;
	if (!c->moving)
	{
		if (c->turn_wanted)
		{
			c->turn_wanted = false;
			c->turn = YORK_CLIMB_TURN;
			return true;
		}
		if (!forward)
			return true; // stood, a foot on each of two treads
		c->moving = true;
	}
	{
		const int stair = run ? YORK_CLIMB_RUN_STAIR : YORK_CLIMB_STAIR;

		c->t = (short)(c->t + (1024 + stair - 1) / stair);
	}
	if (c->t >= 1024)
	{
		// On the next: the foot that passed is the upper one now (going up or down)
		c->t = 0;
		c->p2 = (short)(c->p2 + 2 * c->way);
		c->upper ^= 1;
		if (c->p2 <= -1 || c->p2 >= 2 * f.risers + 1)
			return false; // off its foot, or its head
		c->moving = forward && !c->turn_wanted;
	}
	return true;
}

void york_climb_where(const york_climb *c, int *x, int *y, int *z, int *yaw)
{
	york_flight f;
	const int p = climb_p(c);

	york_flight_get(c->flight, &f);
	*x = c->x;
	// His middle: (p - 1/2) treads up from its first riser (a tread's middle's half a tread up it)
	*y = f.foot_y + f.up * floor_div((p - 512) * f.tread, 1024);
	*z = body_z(&f, p);
	*yaw = c->yaw;
}

void york_climb_feet(const york_climb *c, int foot_y[2], int foot_z[2])
{
	york_flight f;
	const int p = climb_p(c), w = c->way, t = c->t;
	// The planted foot's on the tread between; the other goes from the tread behind to the one
	// ahead, along a smooth step (u: slow off, slow on), lifted over the tread it passes. Stood
	// (t 0), the other's on the tread behind
	const int planted_j = (c->p2 + w) / 2, from_j = (c->p2 - w) / 2, to_j = (c->p2 + 3 * w) / 2;
	const int u = t * t / 1024 * (3072 - 2 * t) / 1024;
	const int planted = w > 0 ? c->upper : 1 - c->upper, swing = 1 - planted;
	int zb, a, b, lift;

	york_flight_get(c->flight, &f);
	zb = body_z(&f, p);
	// Forward of his middle (the way he faces), up from his body's height, x BOXMAN_SUB
	foot_y[planted] = w * (planted_j * 1024 - p) * f.tread * BOXMAN_SUB / 1024;
	foot_z[planted] = (york_flight_z(&f, planted_j) - zb) * BOXMAN_SUB;
	a = york_flight_z(&f, from_j);
	b = york_flight_z(&f, to_j);
	lift = (b > a ? (b - a) / 2 : 0) + 4;
	foot_y[swing] = w * (from_j * 1024 + (to_j - from_j) * u - p) * f.tread * BOXMAN_SUB / 1024;
	foot_z[swing] = (a - zb) * BOXMAN_SUB + (b - a) * BOXMAN_SUB * u / 1024 + lift * BOXMAN_SUB * walker_sin(t * 32) / 1024;
}

void york_climb_camera(const york_climb *c, int *x, int *y, int *z, int *yaw, int *pitch)
{
	york_flight f;
	int hx, hy, hz, hyaw, line, ox, oy, run, over = 0;
	int bearing; // the way it faces: to him

	york_flight_get(c->flight, &f);
	york_climb_where(c, &hx, &hy, &hz, &hyaw);
	// Behind him, back along the flight the way he faces ((-sin, -cos), x1024: north's -y)
	bearing = way_yaw(&f, c->way);
	ox = 0;
	oy = bearing == 0 ? YORK_CLIMB_CAMERA_BACK : -YORK_CLIMB_CAMERA_BACK;
	run = YORK_CLIMB_CAMERA_BACK;
	if (c->turn > 0)
	{
		// Turning about: round him by the open side, half a turn in step with his, SIDE out at
		// half way; turned to him all the way round
		const int a = 0x8000 * (YORK_CLIMB_TURN - c->turn) / YORK_CLIMB_TURN;
		int ax, ay;

		ox = f.open * walker_sin(a) * YORK_CLIMB_CAMERA_SIDE / 1024;
		oy = oy * walker_cos(a) / 1024;
		over = walker_sin(a) * YORK_CLIMB_CAMERA_OVER / 1024;
		ax = ox < 0 ? -ox : ox;
		ay = oy < 0 ? -oy : oy;
		run = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8; // (near enough how far it is)
		bearing = (oy >= 0 ? york_angle(ox, ay) : 0x8000 - york_angle(ox, ay)) & 0xFFFF;
	}
	*x = hx + ox;
	*y = hy + oy;
	// The flight's line there: its slope between its ends' (body_z's, from y)
	line = body_z(&f, (*y - f.foot_y) * f.up * 1024 / f.tread + 512);
	*z = line + YORK_CLIMB_CAMERA_CLEAR;
	if (*z < hz + YORK_CLIMB_CAMERA_AIM - YORK_CLIMB_CAMERA_LIFT)
		*z = hz + YORK_CLIMB_CAMERA_AIM - YORK_CLIMB_CAMERA_LIFT;
	*z += over;
	*yaw = bearing;
	*pitch = york_angle(*z - (hz + YORK_CLIMB_CAMERA_AIM), run);
}

// --- The rain

static unsigned int next_random(york_rain *r)
{
	r->seed = r->seed * 1664525u + 1013904223u;
	return r->seed;
}

static void scatter(york_rain *r, york_drop *d, world_point round)
{
	const unsigned int n = next_random(r), mask = 2 * YORK_RAIN_RADIUS - 1;

	d->x = (short)(round.x + (int)((n >> 7) & mask) - YORK_RAIN_RADIUS);
	d->y = (short)(round.y + (int)((n >> 18) & mask) - YORK_RAIN_RADIUS);
}

void york_rain_init(york_rain *r, unsigned int seed)
{
	r->seed = seed;
	r->falling = 0;
	for (int i = 0; i < YORK_DROPS; ++i)
	{
		r->drops[i].x = r->drops[i].y = r->drops[i].z = 0;
		r->drops[i].splash = 0;
	}
}

void york_rain_step(york_rain *r, world_point eye, int ground_z, bool arriving)
{
	// Arriving: two more a step join in, each somewhere up through the height
	if (arriving && r->falling < YORK_DROPS)
		for (int k = 0; k < 2 && r->falling < YORK_DROPS; ++k)
		{
			york_drop *d = &r->drops[r->falling++];

			scatter(r, d, eye);
			d->z = (short)(ground_z + (int)((next_random(r) >> 24) * YORK_RAIN_TOP >> 8));
			d->splash = 0;
		}
	for (int i = 0; i < r->falling; ++i)
	{
		york_drop *d = &r->drops[i];

		if (d->splash > 0)
		{
			if (--d->splash == 0 && !arriving)
			{
				// (going: landed, it's gone, the last in its place)
				*d = r->drops[--r->falling];
				--i;
			}
			else if (d->splash == 0)
			{
				scatter(r, d, eye);
				d->z = (short)(ground_z + YORK_RAIN_TOP);
			}
			continue;
		}
		d->z = (short)(d->z - YORK_RAIN_SPEED);
		if (d->z <= ground_z)
		{
			d->z = (short)ground_z;
			d->splash = YORK_SPLASH_STEPS;
		}
	}
}

int york_puddle_grown(int steps)
{
	const int s = steps < 0 ? 0 : steps > YORK_PUDDLE_STEPS ? YORK_PUDDLE_STEPS : steps;
	// Its area (of 1024): a tenth, then the rest at a steady rate. Across, its square root (x 32: of 1024)
	const unsigned int area = 102u + (unsigned int)(922 * s / YORK_PUDDLE_STEPS);
	unsigned int n = area << 10, root = 0, bit = 1u << 20;

	while (bit != 0)
	{
		if (n >= root + bit)
		{
			n -= root + bit;
			root = (root >> 1) + bit;
		}
		else
			root >>= 1;
		bit >>= 2;
	}
	return (int)root;
}

// --- The wind, and the litter it blows about

/*
 * The wind's way (a yaw: 0 north, up the town; this much west of it, toward +x), swinging slowly
 * either side of it. A gust's envelope from two waves (~7 s and ~2.6 s): gusting a third of the time
 * or so, travelling up the town and across it to the west (here a little after it was south-east)
 */
#define WIND_WAY (-0x1000)
#define WIND_SWING 0x1C00

void york_wind(int steps, int x, int y, int *wx, int *wy)
{
	const int t = steps + (y - x / 3) / 6;
	const int g = walker_sin(t * 156) + walker_sin(t * 421 + 0x3000) / 2 - 300; // (-1836 .. 1236)
	const int s = YORK_WIND_CALM + (YORK_WIND_GUST - YORK_WIND_CALM) * (g < 0 ? 0 : g > 1024 ? 1024 : g) / 1024;
	const int way = WIND_WAY + walker_sin(steps * 97 + 0x1800) * WIND_SWING / 1024;

	*wx = -walker_sin(way) * s / 1024;
	*wy = -walker_cos(way) * s / 1024;
}

// --- The storm: lightning and its thunder

void york_storm_init(york_storm *s, unsigned int seed)
{
	s->seed = seed;
	s->wait = -1; // (counted from when the rain comes)
	s->flash = -1;
	s->far = 0;
	s->thunder = 0;
}

static int storm_random(york_storm *s, int below)
{
	s->seed = s->seed * 1664525u + 1013904223u;
	return (int)((s->seed >> 8) % (unsigned int)below);
}

int york_storm_step(york_storm *s, bool raining)
{
	int heard = 0;

	if (s->flash >= 0 && ++s->flash >= YORK_FLASH_STEPS)
		s->flash = -1;
	if (s->thunder > 0 && --s->thunder == 0)
		heard = s->far + 1;
	if (!raining)
		return heard; // (the next flash waits: in the phone box, the town going, there's none)
	if (s->wait < 0)
		s->wait = YORK_STORM_FIRST + storm_random(s, YORK_STORM_FIRST);
	else if (--s->wait <= 0)
	{
		// A flash somewhere over the town, nearer or further; its thunder after, further the later
		s->flash = 0;
		s->far = storm_random(s, YORK_FARS);
		s->thunder = 40 + s->far * YORK_THUNDER_AFTER + storm_random(s, 30);
		s->wait = YORK_STORM_EVERY + storm_random(s, YORK_STORM_EVERY);
	}
	return heard;
}

int york_storm_light(const york_storm *s)
{
	// Its flicker: the stroke, gone, its return stroke a little after, dying away (a step each)
	static const unsigned char flicker[YORK_FLASH_STEPS] = {255, 110, 10, 0, 220, 150, 70, 30, 10};

	if (s->flash < 0)
		return 0;
	// (overhead, all of it; over the Vale, two fifths)
	return flicker[s->flash] * (YORK_FARS + 1 - s->far) / (YORK_FARS + 1) * YORK_FLASH_FULL / 255;
}

// --- Sheltered from the rain, and the pub's door: the street heard (sound.c)

#define SHELTER_REACH 30 // out past a jetty's front: its eaves still over you (the walker keeps 40 off the front)
int york_shelter(int x, int y)
{
	const int c = york_street_x(YORK_STREET_SECTORS);
	const int j = y <= YORK_FOOT_NORTH ? (YORK_FOOT_NORTH - y) / YORK_SECTOR : -1;

	// Through Micklegate Bar: its vault over you
	if (y < YORK_BAR_Y && y > YORK_BAR_Y - YORK_BAR_DEPTH && x > c - YORK_BAR_HALF && x < c + YORK_BAR_HALF)
		return YORK_SHELTER_FULL;
	if (j < 0 || j >= YORK_STREET_SECTORS || york_square(j))
		return 0;
	// On a pavement, under a timber-framed house's upper floors (out over its ground floor: jetty)
	for (int side = 0; side < 2; ++side)
	{
		row r;
		house h[4];
		const int count = street_row(j, side, &r, h);
		const int s = (y - r.y) * r.uy, t = (x - r.x) * r.uy; // (a street's rows run along y: ux 0)

		for (int k = 0; k < count; ++k)
		{
			const house *o = &h[k];
			const int over = jetty(o, o->storeys - 1);

			if (over > 0 && s >= o->s0 && s < o->s1 && t >= -o->back && t < -o->back + over + SHELTER_REACH)
				return YORK_SHELTER_EAVES;
		}
	}
	return 0;
}

int york_signs(york_sign *out, int max)
{
	int n = 0;

	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
		for (int side = 0; side < 2 && !york_square(j); ++side)
		{
			row r;
			house h[4];
			const int count = street_row(j, side, &r, h);
			int k, i;

			if (!street_sign(j, side, h, count, &k, &i))
				continue;
			if (n < max)
			{
				const house *o = &h[k];
				const int s = o->s0 + (o->s1 - o->s0) * (2 * i + 1) / (2 * o->bays), t = -o->back;
				york_sign *g = &out[n];

				g->x0 = (short)row_x(&r, s, t + SIGN_IN);
				g->y0 = (short)row_y(&r, s, t + SIGN_IN);
				g->x1 = (short)row_x(&r, s, t + SIGN_OUT);
				g->y1 = (short)row_y(&r, s, t + SIGN_OUT);
				g->top = (short)(o->base + GROUND_STOREY + SIGN_UP);
				g->high = SIGN_HIGH;
				g->sx = (signed char)r.ux;
				g->sy = (signed char)r.uy;
				g->look = (unsigned char)SIGN_LOOK(j, side);
			}
			++n;
		}
	return n < max ? n : max;
}

void york_pub_door(int *x, int *y)
{
	row r;
	house hs[8];
	int place;
	const house *o;

	square_north_row(7, &r, hs, &place);
	o = &hs[place];
	{
		// (its middle bay's: the door)
		const int s = o->s0 + (o->s1 - o->s0) * 3 / (2 * o->bays);

		*x = row_x(&r, s, 0);
		*y = row_y(&r, s, 0);
	}
}

// Each kind of scrap: half its length and width; the wind that slides it along the ground, that
// lifts it (x16 a step); how much of the wind's speed it takes on along the ground (of 16); its fall
// at most (x16 a step: a sheet of paper's slow)
typedef struct
{
	signed char len, wide;
	unsigned char slide, lift, grip, fall;
} scrap_kind;
static const scrap_kind scrap_kinds[YORK_SCRAP_KINDS] = {
	{11, 8, 22, 40, 11, 10}, // a newspaper's sheet (~0.5 x 0.4 m)
	{5, 4, 17, 36, 13, 14},	 // a crisp packet
	{4, 3, 12, 28, 15, 7},	 // a leaf
};
// Which each scrap is: newspapers mostly (as GTA III's), a few packets and leaves
static const unsigned char scrap_kind_of[YORK_SCRAPS] = {0, 2, 0, 1, 2, 0, 1, 2, 0, 0};

#define LITTER_REACH (YORK_LITTER_RADIUS + 64) // the roofs found round you: this far
#define LITTER_STALE 32	 // found again once you're this far from where they were found round
#define LITTER_STEP 6	 // the most it's carried up onto: a kerb, not a step
#define LITTER_HIGH 100	 // lifted no higher than this over the ground
#define LITTER_GRAVITY 1 // x16 a step, each step
#define LITTER_RISE 16	 // its rise at most (x16 a step)
#define LITTER_STUCK 60	 // pinned this long (~1 s against a wall, in a corner), an eddy may whirl it out
#define SCRAP_REACH 32	 // a scrap's own roofs: those within this of where they were found...
#define SCRAP_STALE 16	 // ...found again once it's this far from there (it goes 4 a step at most)
#define SCRAP_UNFOUND (-32768)
#define WHOLE(v) ASR((v), 4)

static unsigned int litter_random(york_litter *l)
{
	l->seed = l->seed * 1664525u + 1013904223u;
	return l->seed >> 8;
}

void york_litter_init(york_litter *l, unsigned int seed)
{
	l->seed = seed;
	l->steps = 0;
	l->count = 0;
	l->roof_count = -1;
	l->roofs_round.x = l->roofs_round.y = 0;
	l->placings = 0;
}

// The area's roofs round you (its rectangles reaching within LITTER_REACH): what's tested
static void find_roofs(york_litter *l, const walker_area *a, world_point round)
{
	l->roof_count = 0;
	l->roofs_round = round;
	for (int i = 0; i < a->count && l->roof_count < YORK_LITTER_ROOFS; ++i)
	{
		const world_rect *r = &a->rects[i];

		if (r->x_max >= round.x - LITTER_REACH && r->x_min <= round.x + LITTER_REACH &&
			r->y_max >= round.y - LITTER_REACH && r->y_min <= round.y + LITTER_REACH)
			l->roofs[l->roof_count++] = (short)i;
	}
}

// What's at a point: the highest roof there (a house a roof too high to be blown onto),
// WALKER_NO_FLOOR off the area (the river)
static int litter_floor(const york_litter *l, const walker_area *a, int x, int y)
{
	int best = WALKER_NO_FLOOR;

	for (int k = 0; k < l->roof_count; ++k)
	{
		const int i = l->roofs[k];
		const world_rect *r = &a->rects[i];

		if (a->heights[i] > best && x >= r->x_min && x <= r->x_max && y >= r->y_min && y <= r->y_max)
			best = a->heights[i];
	}
	return best;
}

// A scrap's own roofs, round where it is (x, y): those round you within SCRAP_REACH of it
static void find_scrap_roofs(const york_litter *l, const walker_area *a, york_scrap *s, int x, int y)
{
	int n = 0;

	s->roofs_x = (short)x;
	s->roofs_y = (short)y;
	for (int k = 0; k < l->roof_count; ++k)
	{
		const world_rect *r = &a->rects[l->roofs[k]];

		if (r->x_max >= x - SCRAP_REACH && r->x_min <= x + SCRAP_REACH && r->y_max >= y - SCRAP_REACH &&
			r->y_min <= y + SCRAP_REACH)
		{
			if (n == YORK_SCRAP_ROOFS)
			{
				++n; // (too many: all of them)
				break;
			}
			s->roofs[n++] = l->roofs[k];
		}
	}
	s->roof_count = (unsigned char)n;
}

// The same at the three points a move tests, in one pass: where it'd go (x1, y1), along x only
// (x1, y0), along y only (x0, y1). Its own roofs (all those round you if there were too many)
static void litter_floors(const york_litter *l, const walker_area *a, const york_scrap *s, int x0, int y0, int x1,
						  int y1, int f[3])
{
	const bool own = s->roof_count <= YORK_SCRAP_ROOFS;
	const short *roofs = own ? s->roofs : l->roofs;
	const int count = own ? s->roof_count : l->roof_count;

	f[0] = f[1] = f[2] = WALKER_NO_FLOOR;
	for (int k = 0; k < count; ++k)
	{
		const int i = roofs[k];
		const world_rect *r = &a->rects[i];
		const int h = a->heights[i];
		const bool in_x1 = x1 >= r->x_min && x1 <= r->x_max, in_y1 = y1 >= r->y_min && y1 <= r->y_max;

		if (in_x1 && in_y1 && h > f[0])
			f[0] = h;
		if (in_x1 && h > f[1] && y0 >= r->y_min && y0 <= r->y_max)
			f[1] = h;
		if (in_y1 && h > f[2] && x0 >= r->x_min && x0 <= r->x_max)
			f[2] = h;
	}
}

/*
 * Somewhere on the ground round you for a scrap (a few tries): anywhere in the box round you, or on
 * one side of it (ex, ey: -1 or 1, the side it comes in by: it was left behind, or blown out, on the
 * other), anywhere along it. Lying there; false if nowhere was found
 */
static bool litter_place(york_litter *l, const walker_area *a, york_scrap *s, world_point round, int ex, int ey)
{
	const int R = YORK_LITTER_RADIUS;

	for (int tries = 0; tries < 4; ++tries)
	{
		const unsigned int n = litter_random(l);
		const int x = ex != 0 ? round.x + ex * (R - 8) : round.x + (int)(n % (2 * R)) - R;
		const int y = ey != 0 ? round.y + ey * (R - 8) : round.y + (int)((n >> 12) % (2 * R)) - R;
		const int f = litter_floor(l, a, x, y);

		if (f != WALKER_NO_FLOOR && f < WALL_HIGH / 2)
		{
			s->x = x * 16;
			s->y = y * 16;
			s->z = f * 16;
			s->floor = (short)f;
			s->vz = 0;
			s->stuck = 0;
			s->roofs_x = SCRAP_UNFOUND; // (its own found as it first moves)
			return true;
		}
	}
	return false;
}

// Its long side's turn: as it goes, each its own way round; faster in the air
static short spun(const york_scrap *s, int speed, bool flying, int i)
{
	const int way = (i & 1) ? 1 : -1, want = way * (flying ? 0x300 : speed * 8);

	return (short)((s->spin_v * 7 + want) / 8);
}

static void scrap_step(york_litter *l, const walker_area *a, york_scrap *s, int i, world_point round)
{
	const scrap_kind *k = &scrap_kinds[s->kind];
	const int x = WHOLE(s->x), y = WHOLE(s->y);
	const bool grounded = s->z <= s->floor * 16;
	int wx, wy, strength, speed;

	if (s->hidden)
	{
		// Nowhere to come in yet (or another came in this step): a side of the box round you
		const unsigned int side = litter_random(l) & 3u;

		if (l->placings == 0)
		{
			++l->placings;
			s->hidden = !litter_place(l, a, s, round, side == 0 ? -1 : side == 1 ? 1 : 0, side == 2 ? -1 : side == 3 ? 1 : 0);
		}
		return;
	}
	york_wind(l->steps, x, y, &wx, &wy);
	{
		const int ax = wx < 0 ? -wx : wx, ay = wy < 0 ? -wy : wy;

		strength = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8; // (near enough how hard)
	}
	if (s->stuck > LITTER_STUCK && strength > k->slide && litter_random(l) % 24u == 0)
	{
		// Pinned against a wall, in a corner: the wind eddying off it whirls it up, back out into the
		// street, across the wind one way or the other
		const int side = (litter_random(l) & 1u) ? 1 : -1;

		s->vz = (short)(12 + (int)(litter_random(l) % 8u));
		s->vx = (short)(-wx / 3 - side * wy / 2);
		s->vy = (short)(-wy / 3 + side * wx / 2);
		s->stuck = 0;
	}
	if (grounded)
	{
		if (strength > k->slide)
		{
			// Slid along the ground, taking on the wind's speed; a strong gust now and then lifts it
			s->vx = (short)(s->vx + (wx * k->grip / 16 - s->vx) / 8);
			s->vy = (short)(s->vy + (wy * k->grip / 16 - s->vy) / 8);
			if (strength > k->lift && litter_random(l) % 40u == 0)
				s->vz = (short)(8 + (int)(litter_random(l) % 10u));
		}
		else
		{
			// Too little wind: it comes to rest
			s->vx = (short)(s->vx > -4 && s->vx < 4 ? 0 : s->vx - s->vx / 4);
			s->vy = (short)(s->vy > -4 && s->vy < 4 ? 0 : s->vy - s->vy / 4);
		}
	}
	else
	{
		// In the air: carried with the wind, fluttering across it, falling; held up (a leaf lifted)
		// while the gust's strong
		const int flutter = walker_sin(l->steps * 1200 + i * 0x2800) * 4 / 1024;

		s->vx = (short)(s->vx + (wx - s->vx) / 6 - wy * flutter / (strength + 1));
		s->vy = (short)(s->vy + (wy - s->vy) / 6 + wx * flutter / (strength + 1));
		s->vz = (short)(s->vz - LITTER_GRAVITY + (strength > k->lift ? (strength - k->lift) / 12 : 0));
		s->vz = (short)(s->vz < -k->fall ? -k->fall : s->vz > LITTER_RISE ? LITTER_RISE : s->vz);
		if (s->z >= (s->floor + LITTER_HIGH) * 16 && s->vz > 0)
			s->vz = 0;
	}
	// Turning as it goes; over and over in the air. On the ground a sheet now and then flips over
	// in a gust (lying the other way up), a packet or a leaf rolls; still, it lies flat
	speed = (s->vx < 0 ? -s->vx : s->vx) + (s->vy < 0 ? -s->vy : s->vy);
	s->spin_v = spun(s, speed, !grounded, i);
	if (!grounded)
		s->flip_v = (short)(0x380 + 0x100 * s->kind + (i & 3) * 0x40);
	else if (s->kind != YORK_SCRAP_NEWS)
		s->flip_v = (short)(speed * (s->kind == YORK_SCRAP_PACKET ? 30 : 20));
	else if (s->flip_v == 0 && speed > 0 && strength > k->slide + 10 && litter_random(l) % 60u == 0)
		s->flip_v = 0x600;
	s->spin = (unsigned short)(s->spin + s->spin_v);
	if (grounded && speed == 0)
	{
		// Lying still: down flat, the way up it's nearest
		const int want = (s->flip + 0x4000) & 0x8000, off = (short)(want - s->flip);

		s->flip = (unsigned short)(off > 0x400 ? s->flip + 0x400 : off < -0x400 ? s->flip - 0x400 : want);
		s->flip_v = 0;
	}
	else if (grounded && s->kind == YORK_SCRAP_NEWS && s->flip_v != 0)
	{
		// A sheet's flip over: done once it's the other way up
		const int next = (s->flip + s->flip_v) & 0xFFFF;

		if ((next ^ s->flip) & 0x8000)
		{
			s->flip = (unsigned short)(next & 0x8000);
			s->flip_v = 0;
		}
		else
			s->flip = (unsigned short)next;
	}
	else
		s->flip = (unsigned short)(s->flip + s->flip_v);
	// On, where it can go: a wall, a bin, a kerb too high stop it (it slides along them if it can,
	// the wind turned along them; back off them a little); off a kerb's edge or down the steps it
	// falls
	if (s->vx != 0 || s->vy != 0)
	{
		const int z = WHOLE(s->z), nx = s->x + s->vx, ny = s->y + s->vy;
		int floors[3], f;

		if (x - s->roofs_x > SCRAP_STALE || s->roofs_x - x > SCRAP_STALE || y - s->roofs_y > SCRAP_STALE ||
			s->roofs_y - y > SCRAP_STALE)
			find_scrap_roofs(l, a, s, x, y);
		litter_floors(l, a, s, x, y, WHOLE(nx), WHOLE(ny), floors);
		f = floors[0];
		if (f == WALKER_NO_FLOOR || f > z + LITTER_STEP)
		{
			const int fx = floors[1], fy = floors[2];
			const int along_x = wx < 0 ? -1 : 1, along_y = wy < 0 ? -1 : 1;

			if (fx != WALKER_NO_FLOOR && fx <= z + LITTER_STEP)
			{
				s->x = nx;
				s->vx = (short)(s->vx + along_x * (s->vy < 0 ? -s->vy : s->vy) / 2);
				s->vy = (short)(-s->vy / 4);
				f = fx;
			}
			else if (fy != WALKER_NO_FLOOR && fy <= z + LITTER_STEP)
			{
				s->y = ny;
				s->vy = (short)(s->vy + along_y * (s->vx < 0 ? -s->vx : s->vx) / 2);
				s->vx = (short)(-s->vx / 4);
				f = fy;
			}
			else
			{
				s->vx = (short)(-s->vx / 4);
				s->vy = (short)(-s->vy / 4);
				f = s->floor;
			}
			s->stuck = (unsigned char)(s->stuck > 253 ? 255 : s->stuck + 2);
		}
		else
		{
			s->x = nx;
			s->y = ny;
			s->stuck = (unsigned char)(s->stuck > 0 ? s->stuck - 1 : 0);
		}
		s->floor = (short)f;
	}
	s->z += s->vz;
	if (s->z <= s->floor * 16)
	{
		// On the ground (landed, or carried up onto a kerb)
		s->z = s->floor * 16;
		s->vz = (short)(s->vz < 0 ? 0 : s->vz);
	}
	{
		// Left behind (or blown out of the box round you): in again on its far side
		const int dx = WHOLE(s->x) - round.x, dy = WHOLE(s->y) - round.y, R = YORK_LITTER_RADIUS;

		if ((dx > R || dx < -R || dy > R || dy < -R) && l->placings == 0)
		{
			++l->placings;
			s->hidden = !litter_place(l, a, s, round, dx > R ? -1 : dx < -R ? 1 : 0, dy > R ? -1 : dy < -R ? 1 : 0);
		}
		else if (dx > R || dx < -R || dy > R || dy < -R)
			s->hidden = true; // (in again next step, or the one after)
	}
}

void york_litter_step(york_litter *l, const walker_area *a, world_point round, bool arriving)
{
	++l->steps;
	l->placings = 0;
	if (l->roof_count < 0 || round.x - l->roofs_round.x > LITTER_STALE || l->roofs_round.x - round.x > LITTER_STALE ||
		round.y - l->roofs_round.y > LITTER_STALE || l->roofs_round.y - round.y > LITTER_STALE)
		find_roofs(l, a, round);
	// Arriving: a scrap more every 8 steps, lying anywhere round you
	if (arriving && l->count < YORK_SCRAPS && (l->steps & 7) == 0)
	{
		york_scrap *s = &l->scraps[l->count];
		const unsigned int n = litter_random(l);

		s->kind = scrap_kind_of[l->count];
		s->vx = s->vy = s->vz = 0;
		s->spin = (unsigned short)n;
		s->flip = (unsigned short)(n & 0x100u ? 0x8000 : 0);
		s->spin_v = s->flip_v = 0;
		s->stuck = 0;
		s->hidden = !litter_place(l, a, s, round, 0, 0);
		++l->count;
	}
	for (int i = 0; i < l->count; ++i)
		scrap_step(l, a, &l->scraps[i], i, round);
}

void york_scrap_corners(const york_scrap *s, int x[4], int y[4], int z[4])
{
	const scrap_kind *k = &scrap_kinds[s->kind < YORK_SCRAP_KINDS ? s->kind : 0];
	const int ux = walker_cos(s->spin), uy = walker_sin(s->spin); // its long side's way (x1024)
	const int c = walker_cos(s->flip), sn = walker_sin(s->flip);
	// Along it, and across it: square to its long side on the ground, turned up out of it by its flip
	const int ax = ux * k->len, ay = uy * k->len;
	const int bx = -uy * c / 1024 * k->wide, by = ux * c / 1024 * k->wide, bz = sn * k->wide;
	// (its middle: its lower edge on its underside's height, just over the ground)
	const int cx = WHOLE(s->x), cy = WHOLE(s->y), cz = WHOLE(s->z) + 1 + (bz < 0 ? -bz : bz) / 1024;
	static const signed char along[4] = {-1, 1, 1, -1}, across[4] = {1, 1, -1, -1};

	for (int n = 0; n < 4; ++n)
	{
		x[n] = cx + (along[n] * ax + across[n] * bx) / 1024;
		y[n] = cy + (along[n] * ay + across[n] * by) / 1024;
		z[n] = cz + across[n] * bz / 1024;
	}
}

// --- The far bank's traffic (york.h: york_traffic)

/*
 * Each lane's way: down its side street from far up it (where a car comes out: out of sight from
 * anywhere you can stand), a quarter turn onto the road (left for the lane toward the houses, the
 * tighter; right, the wider, for the one by the river, across the other: keeping left), along it,
 * a quarter turn the same way up the side street at the other end, and up it out of sight again.
 * Every car goes at the same speed (none catches the one in front). Worked out in a model of it
 * first (each car's body on the road and the side streets at every place on its way, and where the
 * lanes cross which places of the two meet: the timetables keep clear of those)
 */
#define LANE_HOUSES 900					// lane 0's middle: west (+x), toward the houses
#define LANE_RIVER 790					// lane 1's: east, by the river
#define SIDE_LANE 60					// a side street's lanes, either side of its middle
#define CAR_OUT_Y (YORK_SIDE_END - 120) // where a car comes from and goes to, up a side street
#define CAR_SPEED 11					// units a step: ~8 m a second (43 units a metre, 30 steps a second)
#define QUARTER_X1024 1608				// a quarter turn's length over its radius (pi / 2, x1024)
typedef struct
{
	short x;	 // down its side street (from CAR_OUT_Y, the way it faces: north, -y)...
	short down;	 // ... this far, to its turn
	short r;	 // its turns' radius
	short turn;	 // -1 left, 1 right
	short along; // along the road between its turns
} lane_way;
static const lane_way lanes[2] = {
	{-YORK_SIDE_X + SIDE_LANE, CAR_OUT_Y - (LANE_HOUSES + 62), 62, -1, 2 * (YORK_SIDE_X - SIDE_LANE - 62)},
	{YORK_SIDE_X + SIDE_LANE, CAR_OUT_Y - (LANE_RIVER + 100), 100, 1, 2 * (YORK_SIDE_X + SIDE_LANE - 100)},
};
/*
 * Each lane's timetable, the two in step (YORK_TRAFFIC_PERIOD): when each car comes out (steps into
 * it), what it is, its paint. Never closer than 150 steps on a lane; and none on the one coming
 * within 26 steps of a time that would have it meet one on the other where they cross (the model's)
 */
#define TRIPS 6
#define TRAFFIC_PHASE 400 // how far into it you come in: cars already on the road
static const struct
{
	short start;
	unsigned char kind, paint;
} trips[2][TRIPS] = {
	{{15, YORK_CAR_SALOON, YORK_LOOK_SILVER},
	 {260, YORK_CAR_HATCH, YORK_LOOK_RED},
	 {435, YORK_CAR_VAN, YORK_LOOK_WHITE},
	 {795, YORK_CAR_SALOON, YORK_LOOK_NAVY},
	 {1140, YORK_CAR_HATCH, YORK_LOOK_GREEN},
	 {1300, YORK_CAR_SALOON, YORK_LOOK_BLACK}},
	{{335, YORK_CAR_SALOON, YORK_LOOK_PUTTY},
	 {515, YORK_CAR_HATCH, YORK_LOOK_SILVER},
	 {670, YORK_CAR_SALOON, YORK_LOOK_RED},
	 {860, YORK_CAR_VAN, YORK_LOOK_OXBLOOD},
	 {1170, YORK_CAR_HATCH, YORK_LOOK_WHITE},
	 {1400, YORK_CAR_SALOON, YORK_LOOK_BLACK}},
};

static int lane_length(const lane_way *w)
{
	return 2 * w->down + 2 * (w->r * QUARTER_X1024 / 1024) + w->along;
}

int york_lane_steps(int lane)
{
	return lane_length(&lanes[lane]) / CAR_SPEED;
}

// A quarter turn's centre's side of the way it faces (yaw: ANGLE), x1024
static void turn_side(int yaw, int turn, int *sx, int *sy)
{
	*sx = -turn * walker_cos(yaw);
	*sy = turn * walker_sin(yaw);
}

/*
 * Where a car is d along its lane's way, and the way it faces (x1024: north's 0, -1024). Its way:
 * down its side street (north), turned, along the road, turned, up the other (south). Its yaw an
 * ANGLE, + turning right
 */
static void lane_place(const lane_way *w, int d, york_car *c)
{
	const int q = w->r * QUARTER_X1024 / 1024;
	int px = w->x, py = CAR_OUT_Y, yaw = 0;

	for (int leg = 0; leg < 5; ++leg)
	{
		const bool turning = leg == 1 || leg == 3;
		const int length = leg == 0 || leg == 4 ? w->down : turning ? q : w->along;
		const int on = d < length || leg == 4 ? d : length;

		if (turning)
		{
			// Round its centre: its yaw a quarter of a turn on at its end
			const int to = yaw + w->turn * 0x4000 * on / q;
			int sx, sy, tx, ty;

			turn_side(yaw, w->turn, &sx, &sy);
			turn_side(to, w->turn, &tx, &ty);
			px += w->r * (sx - tx) / 1024;
			py += w->r * (sy - ty) / 1024;
			yaw = to;
		}
		else
		{
			px += -walker_sin(yaw) * on / 1024;
			py += -walker_cos(yaw) * on / 1024;
		}
		if (d <= length || leg == 4)
			break;
		d -= length;
	}
	c->x = px;
	c->y = py;
	c->fx = -walker_sin(yaw);
	c->fy = -walker_cos(yaw);
}

void york_lane_place(int lane, int steps, york_car *c)
{
	lane_place(&lanes[lane], steps * CAR_SPEED, c);
	c->lane = lane;
}

int york_traffic(int steps, york_car *out, int max)
{
	int count = 0;

	for (int lane = 0; lane < 2; ++lane)
	{
		const int last = york_lane_steps(lane);

		for (int i = 0; i < TRIPS && count < max; ++i)
		{
			int age = (steps + TRAFFIC_PHASE - trips[lane][i].start) % YORK_TRAFFIC_PERIOD;

			if (age < 0)
				age += YORK_TRAFFIC_PERIOD;
			if (age > last)
				continue; // (gone, or not out yet)
			york_lane_place(lane, age, &out[count]);
			out[count].kind = trips[lane][i].kind;
			out[count].paint = trips[lane][i].paint;
			++count;
		}
	}
	return count;
}

void york_car_size(int kind, int *length, int *width)
{
	*length = kind == YORK_CAR_VAN ? 210 : kind == YORK_CAR_HATCH ? 156 : 180;
	*width = kind == YORK_CAR_VAN ? 82 : kind == YORK_CAR_HATCH ? 72 : 76;
}

/*
 * A car's face from its corners round it (a along it, forward; w across it, + its left; z up: top
 * left, top right, bottom right, bottom left as seen from outside it, as every face's are), seen
 * from outside only
 */
static york_quad *car_face(york_quad *q, const york_car *c, const short corners[4][3], int look)
{
	for (int k = 0; k < 4; ++k)
	{
		const int a = corners[k][0], w = corners[k][1];

		q->x[k] = (short)(c->x + (a * c->fx - w * c->fy) / 1024);
		q->y[k] = (short)(c->y + (a * c->fy + w * c->fx) / 1024);
		q->z[k] = corners[k][2];
		q->dark[k] = 0;
	}
	q->look = (unsigned char)look;
	q->rank = 1;
	q->floor = 0;
	q->one_sided = 1;
	q->facing = YORK_FACING_NONE;
	q->tint = YORK_TINT_NONE;
	q->detail = YORK_DETAIL_NONE;
	return q + 1;
}

/*
 * A car: its body (front, back, sides; its bonnet and its boot), its cabin on it (windscreen, rear
 * window, side windows, roof), its headlamps and tail lamps. A van: a box, its windscreen sloping
 * back from its bonnet's height, its cab's side windows, its lamps
 */
int york_car_quads(const york_car *c, york_quad *out)
{
	york_quad *q = out;
	int length, width;

	york_car_size(c->kind, &length, &width);
	{
		const short l = (short)(length / 2), h = (short)(width / 2), lamp_in = (short)(h - 4), lamp_mid = (short)(h - 16);
		const short nl = (short)-l, nh = (short)-h;
		const int paint = c->paint;

		if (c->kind == YORK_CAR_VAN)
		{
			enum
			{
				FOOT = 8,
				BONNET = 50,
				ROOF = 100
			};
			// Its windscreen's top along it; its cab window's corners (along its slope, inset)
			const short st = (short)(l - 34), g = (short)(h - 3), ng = (short)-g, wx = (short)(h + 1), nwx = (short)-wx;
			const short front[4][3] = {{l, nh, BONNET}, {l, h, BONNET}, {l, h, FOOT}, {l, nh, FOOT}};
			const short screen[4][3] = {{st, ng, ROOF}, {st, g, ROOF}, {l, g, BONNET}, {l, ng, BONNET}};
			const short roof[4][3] = {{st, nh, ROOF}, {nl, nh, ROOF}, {nl, h, ROOF}, {st, h, ROOF}};
			const short back[4][3] = {{nl, h, ROOF}, {nl, nh, ROOF}, {nl, nh, FOOT}, {nl, h, FOOT}};
			const short left_low[4][3] = {{l, h, BONNET}, {nl, h, BONNET}, {nl, h, FOOT}, {l, h, FOOT}};
			const short left_high[4][3] = {{st, h, ROOF}, {nl, h, ROOF}, {nl, h, BONNET}, {l, h, BONNET}};
			const short right_low[4][3] = {{nl, nh, BONNET}, {l, nh, BONNET}, {l, nh, FOOT}, {nl, nh, FOOT}};
			const short right_high[4][3] = {{nl, nh, ROOF}, {st, nh, ROOF}, {l, nh, BONNET}, {nl, nh, BONNET}};
			const short left_cab[4][3] = {{(short)(l - 37), wx, 92}, {(short)(l - 80), wx, 92}, {(short)(l - 80), wx, 58}, {(short)(l - 14), wx, 58}};
			const short right_cab[4][3] = {{(short)(l - 80), nwx, 92}, {(short)(l - 37), nwx, 92}, {(short)(l - 14), nwx, 58}, {(short)(l - 80), nwx, 58}};

			q = car_face(q, c, front, paint);
			q = car_face(q, c, screen, YORK_LOOK_CAR_GLASS);
			q = car_face(q, c, roof, paint);
			q = car_face(q, c, back, paint);
			q = car_face(q, c, left_low, paint);
			q = car_face(q, c, left_high, paint);
			q = car_face(q, c, right_low, paint);
			q = car_face(q, c, right_high, paint);
			q = car_face(q, c, left_cab, YORK_LOOK_CAR_GLASS);
			q = car_face(q, c, right_cab, YORK_LOOK_CAR_GLASS);
		}
		else
		{
			enum
			{
				FOOT = 6,
				WAIST = 38,
				ROOF = 64
			};
			// Its windscreen's foot and top, its rear window's top and foot, along it; its glass's in
			const short ws = (short)(l * 3 / 8), wt = (short)(l / 10);
			const short rt = (short)(c->kind == YORK_CAR_HATCH ? -l * 6 / 10 : -l / 2);
			const short rf = (short)(c->kind == YORK_CAR_HATCH ? -l + 4 : -l * 3 / 4), g = (short)(h - 4), ng = (short)-g;
			const short front[4][3] = {{l, nh, WAIST}, {l, h, WAIST}, {l, h, FOOT}, {l, nh, FOOT}};
			const short back[4][3] = {{nl, h, WAIST}, {nl, nh, WAIST}, {nl, nh, FOOT}, {nl, h, FOOT}};
			const short left[4][3] = {{l, h, WAIST}, {nl, h, WAIST}, {nl, h, FOOT}, {l, h, FOOT}};
			const short right[4][3] = {{nl, nh, WAIST}, {l, nh, WAIST}, {l, nh, FOOT}, {nl, nh, FOOT}};
			const short bonnet[4][3] = {{l, nh, WAIST}, {ws, nh, WAIST}, {ws, h, WAIST}, {l, h, WAIST}};
			const short boot[4][3] = {{rf, nh, WAIST}, {nl, nh, WAIST}, {nl, h, WAIST}, {rf, h, WAIST}};
			const short screen[4][3] = {{wt, ng, ROOF}, {wt, g, ROOF}, {ws, g, WAIST}, {ws, ng, WAIST}};
			const short rear[4][3] = {{rt, g, ROOF}, {rt, ng, ROOF}, {rf, ng, WAIST}, {rf, g, WAIST}};
			const short roof[4][3] = {{wt, ng, ROOF}, {rt, ng, ROOF}, {rt, g, ROOF}, {wt, g, ROOF}};
			const short left_glass[4][3] = {{wt, g, ROOF}, {rt, g, ROOF}, {rf, g, WAIST}, {ws, g, WAIST}};
			const short right_glass[4][3] = {{rt, ng, ROOF}, {wt, ng, ROOF}, {ws, ng, WAIST}, {rf, ng, WAIST}};

			q = car_face(q, c, front, paint);
			q = car_face(q, c, back, paint);
			q = car_face(q, c, left, paint);
			q = car_face(q, c, right, paint);
			q = car_face(q, c, bonnet, paint);
			q = car_face(q, c, boot, paint);
			q = car_face(q, c, screen, YORK_LOOK_CAR_GLASS);
			q = car_face(q, c, rear, YORK_LOOK_CAR_GLASS);
			q = car_face(q, c, roof, paint);
			q = car_face(q, c, left_glass, YORK_LOOK_CAR_GLASS);
			q = car_face(q, c, right_glass, YORK_LOOK_CAR_GLASS);
		}
		// Its lamps, just out from its front and its back (the front's left to right: + across; the
		// back's: - across)
		for (int side = -1; side <= 1; side += 2)
		{
			const short wa = (short)(side * lamp_mid), wb = (short)(side * lamp_in), lo = 20, hi = 30;
			const short wl = side < 0 ? wb : wa, wr = side < 0 ? wa : wb;
			const short head[4][3] = {{(short)(l + 1), wl, hi}, {(short)(l + 1), wr, hi}, {(short)(l + 1), wr, lo}, {(short)(l + 1), wl, lo}};
			const short tail[4][3] = {{(short)(-l - 1), wr, hi + 2}, {(short)(-l - 1), wl, hi + 2}, {(short)(-l - 1), wl, lo + 2}, {(short)(-l - 1), wr, lo + 2}};

			q = car_face(q, c, head, YORK_LOOK_HEADLAMP);
			q = car_face(q, c, tail, YORK_LOOK_TAIL);
		}
	}
	return (int)(q - out);
}
