#include "test.h"
#include "../src/game/york.h"
#include "../src/game/boxman.h" // BOXMAN_SUB: a climber's feet

/*
 * York (game/york.h): every sector has its faces and the floors lie on the street,
 * the pavements a kerb up, the squares level, the steep straights' pavements raised (steps up onto
 * them); the houses roofed, their windows set back near you, lit by the lamps;
 * you can walk from the bridge up Micklegate, through its squares, through the Bar, and down the
 * steps to the staith; the houses keep you (and the camera) out; nothing stands in the street but its
 * furniture on the pavements (walled) and its wires overhead; up a
 * straight its end's a house front, and only what can be seen from a sector's drawn from it; the
 * fights are where they should be; the load-in comes in nearest first; it rains round you. The
 * phone box a K6; a few bicycles leaning on things, bins by the lamps, puddles round the drains and
 * in the low places, growing as it rains on; the wind gusting up the town, blowing the litter about
 * round you. Far off, each sector lighter: its small things gone, its floors and roofs joined into
 * bigger faces, covering what they did
 */

#define MOST_QUADS 400
static york_quad quads[MOST_QUADS];

// Each sector: some faces, no more than a frame can take, the count without writing them the same
static void every_sector_has_its_faces(void)
{
	int total = 0;

	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		CHECK(n > 0);
		CHECK(n <= MOST_QUADS);
		CHECK_EQ(n, york_sector_quads(s, 0, 0));
		for (int i = 0; i < n && i < MOST_QUADS; ++i)
		{
			CHECK(quads[i].look < YORK_LOOKS);
			CHECK(quads[i].rank < YORK_RANKS);
			CHECK(quads[i].tint < YORK_TINTS);
			CHECK(quads[i].detail <= YORK_DETAIL_SKYLINE);
			for (int k = 0; k < 4; ++k)
				CHECK(quads[i].dark[k] <= YORK_DARK);
		}
		total += n;
	}
	CHECK(york_sector_quads(YORK_SECTORS, quads, MOST_QUADS) == 0);
	// (~80 bytes each in Low Work RAM, and a gouraud table each in VDP1's: york_draw.c. York's
	// ~3,600 (the Minster, Clifford's Tower, Holy Trinity's tower and the Bar's walls over Totnes's
	// 3,306; the far bank's road, its side streets and the houses past them ~50 more): near and far
	// sets and the load's scratch ~625 KB at most of the 1 MB zone)
	CHECK(total < 3700);
}

/*
 * Micklegate's floors lie on its slope (up YORK_RISE every YORK_STRIP): a straight's road, a
 * tile a strip each side, a drain on one of them 1 over it, its pavements a kerb up, its kerbs from
 * the one to the other, seen from the road only
 */
static void the_street_climbs(void)
{
	const int n = york_sector_quads(3, quads, MOST_QUADS); // (the street's sector 1: a straight's middle)
	int road = 0, drains = 0, pavement = 0, kerbs = 0, puddles = 0;

	for (int i = 0; i < n; ++i)
	{
		const york_quad *q = &quads[i];

		if (!q->floor)
			continue;
		road += q->look == YORK_LOOK_COBBLES;
		drains += q->look == YORK_LOOK_GRATE;
		pavement += q->look == YORK_LOOK_PAVE;
		kerbs += q->look == YORK_LOOK_KERB;
		puddles += q->look == YORK_LOOK_PUDDLE;
		for (int k = 0; k < 4; ++k)
		{
			const int z = YORK_STREET_Z(q->y[k]);
			const bool over = q->look == YORK_LOOK_GRATE || q->look == YORK_LOOK_PUDDLE;

			if (q->look == YORK_LOOK_KERB)
				CHECK(q->z[k] == z || q->z[k] == z + YORK_KERB);
			else
				CHECK_EQ(z + (q->look == YORK_LOOK_PAVE ? YORK_KERB : over ? 1 : 0), q->z[k]);
		}
		if (q->look == YORK_LOOK_KERB)
			CHECK(q->one_sided);
		// (a drain's on the puddle round it, on the tile before them both)
		if (q->look == YORK_LOOK_GRATE)
			CHECK(i > 1 && quads[i - 1].look == YORK_LOOK_PUDDLE && quads[i - 2].look == YORK_LOOK_COBBLES);
	}
	CHECK_EQ(8, road);
	CHECK_EQ(2, drains);
	CHECK_EQ(2, puddles);
	CHECK_EQ(4, pavement);
	CHECK_EQ(2, kerbs);
	CHECK_EQ(0, york_ground(0, 0));
	CHECK_EQ(YORK_STAITH_Z, york_ground(400, 300));
	// Its lie (Micklegate's heights): each square level, a landing; each straight at its own rise,
	// steepest up off the bridge, easing to the top of the hill by Holy Trinity, then down a little
	// to the Bar; never more than the walker's strips can follow (4 off at most: half a rise)
	for (int k = 0; k < 3; ++k)
	{
		const int ys = YORK_Y_OF(3 + 4 * k), yn = ys - YORK_SECTOR;

		CHECK_EQ(YORK_SQUARE_Z(k), york_ground(0, ys - 1));
		CHECK_EQ(YORK_SQUARE_Z(k), york_ground(0, yn));
		if (k < 2)
			CHECK(york_ground(0, yn - YORK_SECTOR) > york_ground(0, yn));
		else
			CHECK(york_ground(0, yn - YORK_SECTOR) < york_ground(0, yn));
	}
	{
		int rise[4];

		for (int r = 0; r < 4; ++r)
		{
			const int y = YORK_Y_OF(4 * r) - 2 * YORK_STRIP;

			rise[r] = york_ground(0, y - YORK_STRIP) - york_ground(0, y);
			CHECK(rise[r] != 0 && rise[r] >= -8 && rise[r] <= 8);
		}
		CHECK(rise[0] >= rise[1] && rise[1] > rise[2] && rise[2] > 0 && rise[3] < 0);
	}
	CHECK_EQ(YORK_SQUARE_Z(2) + 4 * YORK_SECTOR * YORK_RISE_3 / YORK_STRIP, york_ground(0, YORK_BAR_Y));
	CHECK(york_ground(0, YORK_BAR_Y) > 300); // (~9 m up from the bridge, as the Bar's over Ouse Bridge)
	CHECK(york_ground(0, YORK_BAR_Y) < YORK_SQUARE_Z(2));
}

/*
 * Up the climbing straights (the second and third) one pavement's raised: its own easier slope,
 * well over the road at the straight's foot, met by the road at its head; a stone wall up to it from the road (seen from the
 * road only) and railings along it; the other side a kerb up. Steps up onto it from the square at
 * its foot, each no higher than a step up: you walk up them, and on along it between its railings
 * and the houses
 */
static void the_steep_pavements_are_raised(void)
{
	walker_area a;
	walker w;

	york_area(&a);
	for (int r = 1; r <= 2; ++r)
	{
		const int j = 4 * r, c = YORK_REACH_X(r), sign = YORK_RAISED_SIDE(r) == 0 ? 1 : -1;
		const int y = YORK_Y_OF(j) - 96, head = YORK_Y_OF(j + 3) + 96;
		const int road = walker_area_height(&a, c, y), pave = walker_area_height(&a, c + sign * 140, y);
		const int n = york_sector_quads(2 + j, quads, MOST_QUADS);
		int walls = 0, rails = 0;

		CHECK(pave - road >= YORK_KERB + YORK_RAISED(r) - 12);
		CHECK_EQ(road + YORK_KERB, walker_area_height(&a, c - sign * 150, y));
		CHECK(walker_area_height(&a, c + sign * 140, head) - walker_area_height(&a, c, head) <= YORK_KERB + 12);
		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];
			const int off = (q->x[0] - c) * sign;

			if (q->look == YORK_LOOK_ASHLAR && off > 0 && off < YORK_KERB_OUT && q->x[0] == q->x[1])
			{
				++walls;
				CHECK(q->one_sided);
				CHECK(q->z[2] == york_ground(q->x[2], q->y[2]) || q->z[3] == york_ground(q->x[3], q->y[3]));
			}
			rails += q->look == YORK_LOOK_RAIL;
		}
		CHECK(walls >= 4);
		CHECK(rails >= 2);
		// Up the steps from the square, and on along it
		{
			const world_point foot = {(short)(c + sign * 130), (short)(YORK_Y_OF(j) + 200)};
			const walker_controls on = {0, 1, 0, 0, 0};
			int i;

			walker_init_at(&w, foot, YORK_SQUARE_Z(r - 1), 0);
			for (i = 0; i < 150; ++i)
				walker_update(&w, on, &a);
			CHECK(walker_position(&w).y < YORK_Y_OF(j) - 120);
			CHECK(walker_height(&w) >= YORK_SQUARE_Z(r - 1) + YORK_KERB + YORK_RAISED(r) - 8);
			CHECK(!walker_fell_off(&w, &a));
		}
	}
	// None on the first (Bridge Street's end: the bridge's foot's square) or the last (down to the Bar)
	CHECK_EQ(0, YORK_RAISED(0) + YORK_RAISED(3));
}

static int area_z(const walker_area *a, int x, int y)
{
	return walker_area_height(a, x, y);
}

// What you can walk on: the bridge, the bridge's foot, the staith below, the strips up the street,
// through the Bar; the houses, the river and the walls' banks are walls
static void the_town_is_walled(void)
{
	walker_area a;
	const world_point start = york_start();

	CHECK(york_area(&a));
	CHECK_EQ(0, area_z(&a, start.x, start.y));
	CHECK_EQ(0, area_z(&a, 0, -300));
	CHECK_EQ(YORK_STAITH_Z, area_z(&a, 400, 300));
	CHECK(area_z(&a, 490, 10) < 0 && area_z(&a, 490, 10) > YORK_STAITH_Z); // the steps
	CHECK(area_z(&a, 300, -2000) > 1000);									// a house
	CHECK(area_z(&a, 160, -690) > 1000 && area_z(&a, 135, 690) > 1000); // Micklegate's sign, a signal's pole
	CHECK(area_z(&a, york_street_x(8) + 300, -5000) > 1000);
	CHECK(area_z(&a, 250, 300) == YORK_STAITH_Z);
	CHECK(area_z(&a, 160, 300) > 1000); // the parapet
	// A straight's pavements: a kerb up from its road
	CHECK_EQ(area_z(&a, 0, -1400) + YORK_KERB, area_z(&a, YORK_KERB_OUT + 30, -1400));
	CHECK_EQ(area_z(&a, 0, -1400) + YORK_KERB, area_z(&a, -YORK_KERB_OUT - 30, -1400));
	// The street's strips are never more than a kerb apart, and follow the drawn slope, up the
	// middle of each straight (and on the same line into the square at its head)
	for (int y = YORK_FOOT_NORTH - 64; y > YORK_END_Y + 64; y -= 64)
	{
		const int x = york_street_x((YORK_FOOT_NORTH - y) / YORK_SECTOR);

		CHECK(area_z(&a, x, y) - area_z(&a, x, y + 64) <= WALKER_STEP_UP);
		CHECK(area_z(&a, x, y) - york_ground(x, y) <= 4);
		CHECK(york_ground(x, y) - area_z(&a, x, y) <= 4);
	}
	{
		const int x = york_street_x(YORK_STREET_SECTORS);

		CHECK(area_z(&a, x, YORK_END_Y - 20) > 1000);		  // the save stops there
		CHECK(area_z(&a, x + 120, YORK_BAR_Y - 40) > 1000);		  // the Bar's piers
		CHECK(area_z(&a, x, YORK_BAR_Y - 40) < 1000);				  // through it
		CHECK(area_z(&a, x + YORK_BAR_WIDE + 100, YORK_BAR_Y + 100) > 1000); // the walls' banks: shut at dusk
	}
}

/*
 * Micklegate jogs: at each square the next straight's across from the last by more than the
 * street's width, so up a straight its end's the square's north row, and down the next its end's
 * the square's south row; the square's as wide as both streets and the jog, all of it walkable.
 * Its way as Micklegate's (OpenStreetMap): right off the bridge, then left, and left again to the Bar
 */
static void the_street_jogs(void)
{
	walker_area a;
	int squares = 0;

	york_area(&a);
	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
	{
		const int ys = YORK_FOOT_NORTH - j * YORK_SECTOR, yn = ys - YORK_SECTOR;
		const int c = york_street_x(j), next = york_street_x(j + 1);

		if (!york_square(j))
		{
			if (j > 0 && !york_square(j - 1))
				CHECK_EQ(york_street_x(j - 1), c); // a straight's all on one line
			continue;
		}
		++squares;
		CHECK(next - c >= 2 * YORK_STREET_HALF || c - next >= 2 * YORK_STREET_HALF);
		CHECK(next - c >= YORK_JOG_MIN || c - next >= YORK_JOG_MIN);
		CHECK(area_z(&a, c, yn - 60) > 1000);					 // up the straight: a house across its end
		CHECK(area_z(&a, next, ys + 60) > 1000);				 // down the next: the same
		CHECK(area_z(&a, c, ys + 60) < 1000);					 // where you come in
		CHECK(area_z(&a, next, yn - 60) < 1000);				 // and go on
		CHECK(area_z(&a, (c + next) / 2, (ys + yn) / 2) < 1000); // the square between
		CHECK_EQ(c, york_stops[(j + 1) / 4].x); // its fight, in line with the straight you come up
	}
	CHECK_EQ(3, squares);
	CHECK(york_street_x(4) < york_street_x(0) && york_street_x(8) > york_street_x(4) && york_street_x(12) > york_street_x(8));
}

/*
 * Nothing of the houses stands in the street where you walk: a straight's faces (but its floors)
 * are all beside it, a shop's bow (and its weeds) out over the walker's line 14 at most, so the
 * walker (40 off the line) and the camera (24 off it) never go into one. But its furniture, on the
 * pavements (its posts walls to the walker, so you go round them), and its wires, over the
 * camera's head
 */
static void nothing_stands_in_the_street(void)
{
	walker_area a;
	int posts = 0;

	york_area(&a);
	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
	{
		const int n = york_sector_quads(2 + j, quads, MOST_QUADS), c = york_street_x(j);

		if (york_square(j))
			continue;
		for (int i = 0; i < n && i < MOST_QUADS; ++i)
		{
			const york_quad *q = &quads[i];

			if (q->floor)
				continue;
			for (int k = 0; k < 4; ++k)
			{
				const int off = q->x[k] > c ? q->x[k] - c : c - q->x[k];

				if (q->look == YORK_LOOK_WIRE)
					CHECK(q->z[k] - york_ground(q->x[k], q->y[k]) >= 200);
				else if (q->look >= YORK_LOOK_LAMP || q->look == YORK_LOOK_BIN)
					CHECK(off >= YORK_KERB_OUT - 30);
				else if (q->look == YORK_LOOK_BIKE)
					CHECK(off >= YORK_KERB_OUT - 40); // (on a raised pavement, against its railings)
				else if (q->look == YORK_LOOK_ASHLAR || q->look == YORK_LOOK_RAIL)
					CHECK(off >= YORK_KERB_OUT - 40); // (a raised pavement's wall and railings, along its kerb)
				else if (q->look == YORK_LOOK_SIGN_SHIP || q->look == YORK_LOOK_SIGN_KEY)
					CHECK(false); // (a hanging sign's board isn't a face: york_signs)
				else
					CHECK(off >= YORK_STREET_HALF - 14);
			}
			// A post's foot, on the pavement: a wall
			if ((q->look == YORK_LOOK_IRON || q->look == YORK_LOOK_WOOD) &&
				q->z[3] - york_ground(q->x[3], q->y[3]) - YORK_KERB >= -1 &&
				q->z[3] - york_ground(q->x[3], q->y[3]) - YORK_KERB <= 1)
			{
				++posts;
				CHECK(area_z(&a, (q->x[2] + q->x[3]) / 2, (q->y[2] + q->y[3]) / 2) > 1000);
			}
		}
	}
	CHECK_EQ(2 * (13 + 8), posts); // (a lamp a straight sector, a pole every other one: two faces each)
}

/*
 * Only what can be seen from a sector's drawn from it: its own, the next ones, the squares at its
 * straight's ends, round a square's corner only from the sector next to it. Never the whole town
 */
static void each_sector_sees_its_straight(void)
{
	int first, last;

	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		york_seen(s, &first, &last);
		CHECK(first <= (s > 0 ? s - 1 : 0) && last >= (s < YORK_SECTORS - 1 ? s + 1 : s));
		CHECK(last - first <= 9);
	}
	york_seen(0, &first, &last);
	CHECK_EQ(0, first);
	CHECK_EQ(5, last); // the bridge: up the first straight to its square
	york_seen(3, &first, &last);
	CHECK_EQ(5, last); // the middle of the first straight: not round its square's corner
	york_seen(4, &first, &last);
	CHECK_EQ(6, last); // the sector next to the square: round its corner, a sector
	york_seen(5, &first, &last);
	CHECK_EQ(9, last); // the square: up the next straight to its square
	york_seen(YORK_SECTORS - 1, &first, &last);
	CHECK_EQ(13, first); // the Bar: down the last straight to its square
}

// The turn that faces a point (to within 2 degrees: up a straight it keeps to its middle, off the
// pavements and their posts), and on (walking only once it's within 45 degrees ahead: turning in
// a square, not arcing wide onto the pavement into a lamp post): a player's steering
static walker_controls steer(const walker *w, int x, int y)
{
	const world_point p = walker_position(w);
	const int fx = -walker_sin(w->yaw), fy = -walker_cos(w->yaw), dx = x - p.x, dy = y - p.y;
	const int across = fx * dy - fy * dx, ahead = fx * dx + fy * dy;
	walker_controls c = {0, 1, 0, 0, 0};

	if (ahead < 0 || (across < 0 ? -across : across) > (ahead < 0 ? -ahead : ahead) / 32)
		c.turn = (signed char)(across > 0 ? -1 : 1);
	if (ahead < 0 || (across < 0 ? -across : across) > ahead)
		c.move = 0;
	return c;
}

// Jamie can walk from the bridge up the street, through each square to the next straight, to the
// Bar, and down the steps to the staith
static void you_can_walk_up_the_town(void)
{
	walker_area a;
	walker w;
	int k = 0, i;

	york_area(&a);
	walker_init_at(&w, york_start(), 0, 0);
	for (i = 0; i < 60 * 120 && k < 7; ++i)
	{
		// Each square's middle, in line with the straight below it, then with the one above it;
		// then the Bar
		const int j = 3 + 4 * (k / 2);
		const int y = k == 6 ? YORK_BAR_Y - 100 : YORK_FOOT_NORTH - j * YORK_SECTOR - YORK_SECTOR / 2;
		const int x = york_street_x(k == 6 ? YORK_STREET_SECTORS : j + (k & 1));
		const world_point p = walker_position(&w);

		if ((p.x > x ? p.x - x : x - p.x) < 60 && (p.y > y ? p.y - y : y - p.y) < 60)
			++k;
		else
			walker_update(&w, steer(&w, x, y), &a);
	}
	CHECK_EQ(7, k);
	CHECK(i < 60 * 60); // (a minute)
	CHECK(walker_position(&w).y <= YORK_BAR_Y + 100);
	CHECK(!walker_fell_off(&w, &a));
	CHECK(walker_height(&w) > 300);
	// Down the steps: from the bridge's foot's edge, south onto the staith
	{
		const world_point top = {490, -60};
		const walker_controls down = {0, 1, 0, 0, 0};

		walker_init_at(&w, top, 0, 0x8000); // facing south
		for (i = 0; i < 240; ++i)
			walker_update(&w, down, &a);
		CHECK(walker_position(&w).y > 200);
		CHECK_EQ(YORK_STAITH_Z, walker_height(&w));
		CHECK(york_stop_reached(0, walker_position(&w), walker_height(&w)));
	}
	// Or with no turn at all (the film's way, tests/e2e/york_walk.steps): facing north anywhere
	// on the bridge's foot, strafing west till the houses stop you lines you up with the steps;
	// then backing down them reaches the staith, and Shaz
	for (int y = -120; y >= -500; y -= 190)
	{
		const world_point on_square = {0, (short)y};
		const walker_controls left = {0, 0, -1, 0, 0}, back = {0, -1, 0, 0, 0};

		walker_init_at(&w, on_square, 0, 0);
		for (i = 0; i < 400; ++i)
			walker_update(&w, left, &a);
		CHECK(walker_position(&w).x > YORK_FOOT_HALF - 60);
		for (i = 0; i < 400 && !york_stop_reached(0, walker_position(&w), walker_height(&w)); ++i)
			walker_update(&w, back, &a);
		CHECK(york_stop_reached(0, walker_position(&w), walker_height(&w)));
		CHECK(i < 300); // (5 s)
	}
}

// The fights: in order up the hill, each on the ground, reached going past it
static void the_fights_are_up_the_hill(void)
{
	const world_point on_square = {0, -300};

	CHECK(!york_stop_reached(0, on_square, 0));
	for (int k = 1; k < YORK_STOPS; ++k)
	{
		const york_stop *s = &york_stops[k];
		world_point before = {0, (short)(s->reach_y + 30)}, past = {0, (short)(s->reach_y - 10)};

		CHECK(s->y < york_stops[k - 1].y);
		CHECK_EQ(york_ground(0, s->y), s->z);
		CHECK(!york_stop_reached(k, before, s->z));
		CHECK(york_stop_reached(k, past, s->z));
		CHECK(s->half < YORK_STREET_HALF);
	}
	CHECK(york_stops[0].who == &fight_shaz);
	CHECK(york_stops[YORK_STOPS - 1].who == &fight_zhou);
	CHECK(york_stops[YORK_STOPS - 1].y < YORK_BAR_Y + 200);
}

// The load-in: nearest first, outlines, then flat, then textures; floors before roofs; all done
// by york_load_steps
static void the_town_loads_in_nearest_first(void)
{
	CHECK_EQ(YORK_LOOK_OUTLINE, york_look(0, 0, 0));
	CHECK_EQ(YORK_LOOK_NONE, york_look(0, 3, 0));
	CHECK_EQ(YORK_LOOK_FLAT, york_look(YORK_FLAT_STEPS, 0, 0));
	CHECK_EQ(YORK_LOOK_OUTLINE, york_look(YORK_FLAT_STEPS, 0, 4));
	CHECK_EQ(YORK_LOOK_TEXTURED, york_look(YORK_FLAT_STEPS + YORK_TEXTURE_STEPS, 0, 0));
	for (int d = 0; d < YORK_SECTORS; ++d)
		for (int r = 0; r < YORK_RANKS; ++r)
		{
			CHECK_EQ(YORK_LOOK_TEXTURED, york_look(york_load_steps(), d, r));
			CHECK(york_look(york_load_steps() / 2, d, r) >= york_look(york_load_steps() / 2, d + 1, r));
		}
	// Drawn out (~10 s, 60 steps a second), and you walk a few seconds before it's done: once the
	// bridge, its foot and the street up from it are in
	CHECK(york_load_steps() > 8 * 60);
	CHECK(york_load_steps() < 12 * 60);
	CHECK(york_load_steps() - YORK_HANDOVER_STEPS <= york_load_steps() - 2 * 60);
	for (int d = 0; d < 3; ++d)
		CHECK_EQ(YORK_LOOK_TEXTURED, york_look(york_load_steps() - YORK_HANDOVER_STEPS, d, YORK_RANKS - 1));
	// Walking on before it's done, a sector's step as from where you came in: nothing goes back
	for (int here = 0; here < YORK_SECTORS; ++here)
		for (int s = 0; s < YORK_SECTORS; ++s)
			for (int r = 0; r < YORK_RANKS; ++r)
				for (int step = 0; step <= york_load_steps(); step += 7)
					CHECK_EQ(york_look(step, s, r), york_look(york_load_for(step, s, here), s > here ? s - here : here - s, r));
	CHECK_EQ(0, york_sector_of(YORK_START_Y));
	CHECK_EQ(1, york_sector_of(-10));
	CHECK_EQ(2, york_sector_of(YORK_FOOT_NORTH - 1));
	CHECK_EQ(YORK_SECTORS - 1, york_sector_of(YORK_BAR_Y - 1));
	CHECK_EQ(YORK_SECTORS - 2, york_sector_of(YORK_BAR_Y + 1));
}

// The camera goes back its full way in the open, and stops short of a house behind you
static void the_camera_keeps_out_of_the_houses(void)
{
	walker_area a;
	const int x = york_street_x((YORK_FOOT_NORTH + 3000) / YORK_SECTOR); // (the second straight's)
	const world_point middle = {(short)x, -3000}, by_the_wall = {(short)(x + 140), -3000}; // (on its raised pavement)
	const int eye = york_ground(x, -3000) + 80 + YORK_RAISED(1);

	york_area(&a);
	CHECK_EQ(YORK_CAMERA_BACK, york_camera_back(&a, middle, 0, eye));
	// Stood by the west houses, facing east: behind you's a shop front
	CHECK(york_camera_back(&a, by_the_wall, 0x4000, eye) < 60);
	// Facing up the street from the bridge's south end: the far bank's behind
	CHECK(york_camera_back(&a, york_start(), 0, 80) == YORK_CAMERA_BACK);
}

// Each flight of steps: its treads where the area has them, its lane inside it
static void the_flights_are_where_their_treads_are(void)
{
	walker_area a;

	york_area(&a);
	for (int k = 0; k < YORK_FLIGHTS; ++k)
	{
		york_flight f;
		int x;

		york_flight_get(k, &f);
		CHECK(f.x_lo <= f.lane_lo && f.lane_lo <= f.lane_hi && f.lane_hi <= f.x_hi);
		x = (f.lane_lo + f.lane_hi) / 2;
		// From the ground at its foot, each tread's middle, to its last (its head's height); past it, its
		// head's ground (a raised pavement climbing on with the street)
		for (int j = 0; j <= f.risers; ++j)
			CHECK_EQ(york_flight_z(&f, j), walker_area_height(&a, x, f.foot_y + f.up * ((2 * j - 1) * f.tread / 2)));
		{
			const int past = walker_area_height(&a, x, f.foot_y + f.up * ((2 * f.risers + 1) * f.tread / 2)) - f.z_head;

			CHECK(past >= 0 && past <= 4);
		}
		CHECK(f.z_head > f.z_foot);
	}
}

// A climber's foot (0, 1) on its tread: the tread under it, and its height that tread's
static bool on_its_tread(const york_climb *c, const york_flight *f, int i, int *tread)
{
	int x, y, z, yaw, foot_y[2], foot_z[2];

	york_climb_where(c, &x, &y, &z, &yaw);
	york_climb_feet(c, foot_y, foot_z);
	{
		const int along = (y - f->foot_y) * f->up + c->way * foot_y[i] / BOXMAN_SUB; // up it, from its first riser
		const int j = along >= 0 ? along / f->tread + 1 : 0;

		*tread = j;
		return foot_z[i] % BOXMAN_SUB == 0 && z + foot_z[i] / BOXMAN_SUB == york_flight_z(f, j);
	}
}

/*
 * Down the staith's steps: came on at a slant off the bridge's foot, the climb has him square to
 * it in its lane, a foot planted on each tread in turn, and lets him go on the staith
 */
static void down_the_quay_steps_a_foot_on_each(void)
{
	york_climb c;
	york_flight f;
	int x, y, z, yaw, steps = 0;
	unsigned int planted = 0; // the treads a foot's been on

	york_flight_get(0, &f);
	CHECK(!york_climb_start(&c, f.lane_hi, -30, 0, -1, 1, 0xA000)); // (not on it yet)
	CHECK(!york_climb_start(&c, f.lane_hi, -8, 0, 0, 0, 0xA000));	  // (stood at its edge)
	CHECK(!york_climb_start(&c, f.lane_hi, -8, 0, 1, 0, 0x4000));	  // (walking by along its head)
	CHECK(york_climb_start(&c, f.lane_hi + 30, -8, 0, -1, 1, 0xA000));
	CHECK_EQ(0, c.flight);
	CHECK_EQ(-1, c.way);
	while (york_climb_step(&c, true, false, false) && steps < 1000)
	{
		int j0, j1;
		const bool on0 = on_its_tread(&c, &f, 0, &j0), on1 = on_its_tread(&c, &f, 1, &j1);

		++steps;
		CHECK(on0 || on1); // a foot always on a tread
		if (on0)
			planted |= 1u << j0;
		if (on1)
			planted |= 1u << j1;
	}
	CHECK(steps < (f.risers + 1) * YORK_CLIMB_STAIR);
	for (int j = 1; j < f.risers; ++j)
		CHECK(planted & (1u << j)); // every tread trodden
	york_climb_where(&c, &x, &y, &z, &yaw);
	CHECK_EQ(f.z_foot, z);
	CHECK(y >= f.foot_y + f.tread - 1); // off it, on the staith
	CHECK(x >= f.lane_lo && x <= f.lane_hi);
	CHECK_EQ(0x8000, yaw); // square to it, facing down it (south)
}

// Up a raised pavement's: let go, he stands on two treads; back, he turns about and goes down
static void let_go_he_stands_back_he_turns(void)
{
	york_climb c;
	york_flight f;
	int x, y, z, yaw, x2, y2, z2, yaw2, j0 = -1, j1 = -1, n = 0;

	york_flight_get(1, &f);
	CHECK(york_climb_start(&c, (f.lane_lo + f.lane_hi) / 2, f.foot_y + 5, f.z_foot, 0, -1, 0));
	CHECK_EQ(1, c.way);
	for (int i = 0; i < 3 * YORK_CLIMB_STAIR; ++i)
		CHECK(york_climb_step(&c, true, false, false));
	for (int i = 0; i < YORK_CLIMB_STAIR; ++i) // (the stair he's on finished)
		CHECK(york_climb_step(&c, false, false, false));
	york_climb_where(&c, &x, &y, &z, &yaw);
	for (int i = 0; i < 100; ++i)
		CHECK(york_climb_step(&c, false, false, false));
	york_climb_where(&c, &x2, &y2, &z2, &yaw2);
	CHECK_EQ(y, y2);
	CHECK_EQ(z, z2);
	CHECK(z > f.z_foot && z < f.z_head);
	CHECK(on_its_tread(&c, &f, 0, &j0));
	CHECK(on_its_tread(&c, &f, 1, &j1));
	CHECK(j0 == j1 + 1 || j1 == j0 + 1); // a tread apart
	// Back: turned about where he stands, then down and off its foot
	CHECK(york_climb_step(&c, false, true, false));
	for (int i = 0; i < YORK_CLIMB_TURN + 2; ++i)
		CHECK(york_climb_step(&c, false, false, false));
	CHECK_EQ(-1, c.way);
	york_climb_where(&c, &x2, &y2, &z2, &yaw2);
	CHECK_EQ(0x8000, yaw2);
	CHECK_EQ(y, y2);
	while (york_climb_step(&c, true, false, false) && n < 1000)
		++n;
	york_climb_where(&c, &x2, &y2, &z2, &yaw2);
	CHECK_EQ(f.z_foot, z2);
	CHECK(y2 > f.foot_y);
}

// Walking up beside a flight, brushing its edge: taken onto it, into its lane. Down on the staith
// by the steps, below their side: not
static void beside_one_he_is_taken_into_its_lane(void)
{
	york_climb c;
	york_flight f;
	int x, y, z, yaw;

	york_flight_get(1, &f);
	CHECK(york_climb_start(&c, f.x_hi + 30, f.foot_y + 5, f.z_foot, 0, -1, 0));
	for (int i = 0; i < 2 * YORK_CLIMB_STAIR; ++i)
		CHECK(york_climb_step(&c, true, false, false));
	york_climb_where(&c, &x, &y, &z, &yaw);
	CHECK(x >= f.lane_lo && x <= f.lane_hi);
	CHECK(z > f.z_foot);
	york_flight_get(0, &f);
	CHECK(!york_climb_start(&c, f.x_lo - 20, f.foot_y - 3 * f.tread, f.z_foot, 0, -1, 0));
	CHECK(!york_climb_start(&c, f.x_lo - 20, f.foot_y - 3 * f.tread, f.z_foot, 0, 1, 0x8000));
}

/*
 * The climb's camera, every step of the way up each flight, a turn about at its head and all the
 * way down: behind him (the way he faces, or round by the open side turning), looking up at him
 * going up and down at him going down, never into anything (the area's heights round it under it),
 * and nothing between it and his chest (the area under its line of sight to him)
 */
#define CAMERA_DEG(d) ((d) * 0x10000 / 360) // (an ANGLE)
static void the_climbs_camera_stays_behind_him(void)
{
	walker_area a;

	york_area(&a);
	for (int k = 0; k < YORK_FLIGHTS; ++k)
	{
		york_climb c;
		york_flight f;
		int n = 0, up_seen = 0, down_seen = 0, turned = 0, phase = 0;

		york_flight_get(k, &f);
		CHECK(york_climb_start(&c, (f.lane_lo + f.lane_hi) / 2, f.foot_y + 5, f.z_foot, 0, f.up, f.up < 0 ? 0 : 0x8000));
		CHECK_EQ(1, c.way);
		for (;;)
		{
			int x, y, z, yaw, cx, cy, cz, cyaw, pitch;
			bool forward = false, back = false, on;

			// Up it, stood near its head, a turn about, then down it and off its foot
			if (phase == 0)
			{
				forward = true;
				phase = c.p2 >= 2 * f.risers - 3 ? 1 : 0;
			}
			else if (phase == 1 && !c.moving)
			{
				back = true;
				phase = 2;
				++turned;
			}
			else if (phase == 2 && c.turn == 0 && c.way < 0)
				phase = 3;
			forward = forward || phase == 3;
			on = york_climb_step(&c, forward, back, false);
			if (!on || ++n > 2000)
				break;
			york_climb_where(&c, &x, &y, &z, &yaw);
			york_climb_camera(&c, &cx, &cy, &cz, &cyaw, &pitch);
			if (c.turn == 0)
			{
				// Behind him, square to the flight: straight back along it
				CHECK_EQ(x, cx);
				CHECK_EQ(c.way * f.up > 0 ? YORK_CLIMB_CAMERA_BACK : -YORK_CLIMB_CAMERA_BACK, y - cy);
				CHECK_EQ(yaw, cyaw);
				// Up it, looking up at him (once he's on it: not from the flat at its foot); down
				// it, down at him
				if (c.way > 0 && c.p2 >= 7)
				{
					CHECK(pitch < 0 && pitch > -CAMERA_DEG(25));
					++up_seen;
				}
				if (c.way < 0 && c.p2 <= 2 * f.risers - 5)
				{
					CHECK(pitch > CAMERA_DEG(10) && pitch < CAMERA_DEG(50));
					++down_seen;
				}
			}
			else if (c.turn == YORK_CLIMB_TURN / 2)
			{
				// Half way round: out on the open side, beside him, turned to him
				CHECK_EQ(x + f.open * YORK_CLIMB_CAMERA_SIDE, cx);
				CHECK_EQ(y, cy);
				CHECK_EQ(f.open < 0 ? 0xC000 : 0x4000, (cyaw + 0x100) & 0xFE00);
			}
			for (int d = -20; d <= 20; d += 20)
				for (int e = -20; e <= 20; e += 20)
					CHECK(walker_area_height(&a, cx + d, cy + e) < cz - 10);
			for (int s = 1; s < 8; ++s)
			{
				// Along its line of sight to his chest
				const int px = cx + (x - cx) * s / 8, py = cy + (y - cy) * s / 8;
				const int pz = cz + (z + YORK_CLIMB_CAMERA_AIM - cz) * s / 8;

				CHECK(walker_area_height(&a, px, py) < pz);
			}
		}
		CHECK_EQ(1, turned);
		CHECK(up_seen > 10);
		CHECK(down_seen > 10);
	}
}

// Running up them: a stair quicker
static void running_up_them_is_quicker(void)
{
	int took[2];

	for (int run = 0; run < 2; ++run)
	{
		york_climb c;
		york_flight f;

		york_flight_get(0, &f);
		CHECK(york_climb_start(&c, (f.lane_lo + f.lane_hi) / 2, f.foot_y + 5, f.z_foot, 0, -1, 0));
		took[run] = 0;
		while (york_climb_step(&c, true, false, run == 1) && took[run] < 1000)
			++took[run];
	}
	CHECK(took[1] * 3 < took[0] * 2);
}

/*
 * The houses: their roofs pitched (slate) or gable-fronted (a gable tinted its front's way), chimney
 * stacks over them; their fronts in six looks, some windows lit, render tinted; front doors on their
 * bays (each drawn just after it, painted); near you each window set back behind its front, its
 * reveals round it; the lamps light pools in the dark; Holy Trinity's tower over the roofs round it,
 * the Minster over the far bank's
 */
static void the_houses_are_more_than_boxes(void)
{
	int gables = 0, chimneys = 0, slopes = 0, lit = 0, glass = 0, reveals = 0, doors = 0, signs = 0;
	int looks[YORK_FRONTS] = {0}, tints[YORK_TINTS] = {0}, lit_corners = 0, dark_corners = 0, pantiles = 0;

	for (int s = 0; s < YORK_SECTORS - 1; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];

			gables += q->look == YORK_LOOK_GABLE;
			chimneys += q->look == YORK_LOOK_CHIMNEY;
			slopes += (q->look == YORK_LOOK_SLATE || q->look == YORK_LOOK_PANTILE) && q->z[0] != q->z[3];
			pantiles += q->look == YORK_LOOK_PANTILE;
			if (YORK_IS_FRONT(q->look))
			{
				++looks[(q->look - YORK_LOOK_BRICK) % YORK_FRONTS];
				lit += q->look >= YORK_LIT(YORK_LOOK_BRICK);
				++tints[q->tint];
			}
			if (q->look == YORK_LOOK_WINDOW || q->look == YORK_LOOK_WINDOW_LIT)
			{
				++glass;
				CHECK_EQ(YORK_DETAIL_NEAR, q->detail);
				CHECK(q->one_sided);
				CHECK(q->rank <= 2); // (the ground floor's and the first's)
			}
			if (q->look == YORK_LOOK_REVEAL && q->detail == YORK_DETAIL_NEAR)
				++reveals;
			if (q->look == YORK_LOOK_FRONT_DOOR)
			{
				// On its bay's front, drawn just after it, painted
				++doors;
				CHECK(i > 0 && YORK_IS_FRONT(quads[i - 1].look) && quads[i - 1].rank == q->rank);
				CHECK(q->tint >= YORK_TINT_DOOR_RED);
			}
			if (q->look == YORK_LOOK_GRIME)
				CHECK(i > 0 && quads[i - 1].look == YORK_LOOK_SHOP);
			if (q->look == YORK_LOOK_CHIMNEY)
				CHECK(q->one_sided);
			for (int k = 0; k < 4; ++k)
			{
				lit_corners += q->dark[k] == 0;
				dark_corners += q->dark[k] == YORK_DARK;
			}
		}
	}
	CHECK(gables >= 10);
	CHECK(chimneys >= 3 * 40);
	CHECK(slopes >= 40);
	CHECK(pantiles >= 10);
	// The hanging signs (york_signs: swung in the wind, not faces): out over the pavement from a
	// front, over your head, each under its bracket (an iron face just over its top, as long)
	{
		york_sign g[YORK_SIGNS_MAX];

		signs = york_signs(g, YORK_SIGNS_MAX);
		CHECK(signs >= 4 && signs < YORK_SIGNS_MAX);
		for (int i = 0; i < signs; ++i)
		{
			const int j = (YORK_FOOT_NORTH - g[i].y0) / YORK_SECTOR, c = york_street_x(j);
			const int in = g[i].x0 > c ? g[i].x0 - c : c - g[i].x0, out = g[i].x1 > c ? g[i].x1 - c : c - g[i].x1;
			int brackets = 0;

			CHECK(!york_square(j));
			CHECK(in > out && in <= YORK_STREET_HALF + 40 && out >= YORK_STREET_HALF - 40); // (its front set back)
			CHECK_EQ(g[i].y0, g[i].y1);
			CHECK(g[i].sx == 0 && (g[i].sy == 1 || g[i].sy == -1));
			CHECK(g[i].top - g[i].high - york_ground(g[i].x1, g[i].y1) >= WALKER_HEAD + 20);
			CHECK(g[i].look == YORK_LOOK_SIGN_SHIP || g[i].look == YORK_LOOK_SIGN_KEY);
			for (int s = 0; s < YORK_SECTORS; ++s)
			{
				const int m = york_sector_quads(s, quads, MOST_QUADS);

				for (int f = 0; f < m; ++f)
					brackets += quads[f].look == YORK_LOOK_IRON && quads[f].y[0] == g[i].y0 &&
								quads[f].z[3] == g[i].top + 2 && quads[f].z[0] == g[i].top + 5;
			}
			CHECK_EQ(1, brackets);
		}
	}
	CHECK(doors >= 10);
	CHECK(glass >= 100);
	CHECK(reveals >= 3 * glass);
	CHECK(lit > 0);
	for (int k = 0; k < YORK_FRONTS; ++k)
		CHECK(looks[k] > 0);
	CHECK(tints[YORK_TINT_NONE] > 0 && tints[YORK_TINT_PINK] + tints[YORK_TINT_SAGE] + tints[YORK_TINT_OCHRE] > 0);
	CHECK(lit_corners > 100 && dark_corners > 1000);
	// Over the roofs: Holy Trinity's tower over the second square's, the Minster over the far bank's
	// (and the bridge's sector's roofs: its own nave's)
	{
		static const int at[2] = {2 + 7, 0};

		for (int t = 0; t < 2; ++t)
		{
			const int n = york_sector_quads(at[t], quads, MOST_QUADS);
			int tower = 0, top = 0, roofs = 0;

			for (int i = 0; i < n; ++i)
			{
				const york_quad *q = &quads[i];
				const int z = q->z[0] > q->z[1] ? q->z[0] : q->z[1];

				if (q->look == YORK_LOOK_WALLS || q->look == YORK_LOOK_FLOODLIT)
				{
					tower += q->one_sided;
					top = z > top ? z : top;
				}
				else if (q->look == YORK_LOOK_SLATE || q->look == YORK_LOOK_PANTILE || q->look == YORK_LOOK_GABLE ||
						 q->look == YORK_LOOK_CHIMNEY || YORK_IS_FRONT(q->look))
					roofs = z > roofs ? z : roofs;
			}
			CHECK(tower >= 4);
			CHECK(top > roofs + 200);
		}
	}
}

/*
 * Micklegate Bar: its gatehouse of limestone, higher than the street's roofs; the walls off either
 * side on their banks (grass, rising to them inside and falling away outside). You walk through it,
 * between its piers, out along Blossom Street to the terrace across its end; not up the banks (the
 * walls shut at dusk)
 */
static void you_can_walk_through_the_bar(void)
{
	walker_area a;
	walker w;
	const int c = york_street_x(YORK_STREET_SECTORS), yn = YORK_BAR_Y - YORK_BAR_DEPTH;
	const world_point before = {(short)c, (short)(YORK_BAR_Y + 200)};
	const walker_controls on = {0, 1, 0, 0, 0};

	york_area(&a);
	walker_init_at(&w, before, york_ground(before.x, before.y), 0);
	for (int i = 0; i < 400; ++i)
		walker_update(&w, on, &a);
	CHECK(walker_position(&w).y < yn - 300);
	CHECK(walker_position(&w).y > YORK_END_Y);
	CHECK(!walker_fell_off(&w, &a));
	CHECK(walker_area_height(&a, c + YORK_BAR_WIDE + 100, YORK_BAR_Y + 100) > 1000);
	CHECK(walker_area_height(&a, c - YORK_BAR_WIDE - 100, yn - 100) > 1000);
	{
		const int n = york_sector_quads(YORK_SECTORS - 1, quads, MOST_QUADS);
		int stone = 0, banks = 0, top = 0;

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];

			if (q->look == YORK_LOOK_WALLS)
			{
				++stone;
				top = q->z[0] > top ? q->z[0] : top;
			}
			if (q->look == YORK_LOOK_MOUND && q->floor)
			{
				// Each bank: up from the street at one end to the walls' foot at the other (the Bar's line)
				const int lo = q->z[0] < q->z[2] ? q->z[0] : q->z[2], hi = q->z[0] + q->z[2] - lo;

				++banks;
				CHECK(hi - lo >= 100);
				CHECK(q->y[0] == YORK_BAR_Y || q->y[2] == YORK_BAR_Y);
			}
		}
		CHECK(stone >= 30);
		CHECK_EQ(4, banks);
		CHECK(top >= york_ground(c, YORK_BAR_Y) + YORK_BAR_TOP);
	}
}

// The rain arrives a few drops at a time, falls round you, splashes and falls again; and goes
static void it_rains_round_you(void)
{
	static york_rain r;
	const world_point eye = {0, -3000};
	int splashes = 0;

	york_rain_init(&r, 0x2A1u);
	CHECK_EQ(0, r.falling);
	york_rain_step(&r, eye, 100, false);
	CHECK_EQ(0, r.falling);
	for (int i = 0; i < 200; ++i)
	{
		york_rain_step(&r, eye, 100, true);
		for (int k = 0; k < r.falling; ++k)
		{
			const york_drop *d = &r.drops[k];

			CHECK(d->z >= 100 && d->z <= 100 + YORK_RAIN_TOP);
			CHECK(d->x >= eye.x - YORK_RAIN_RADIUS && d->x < eye.x + YORK_RAIN_RADIUS);
			splashes += d->splash == YORK_SPLASH_STEPS;
		}
	}
	CHECK_EQ(YORK_DROPS, r.falling);
	CHECK(splashes > 50);
	// Going (the phone box's way out): each drop that lands is gone, all of them soon
	for (int i = 0; i < 200; ++i)
	{
		const int before = r.falling;

		york_rain_step(&r, eye, 100, false);
		CHECK(r.falling <= before);
	}
	CHECK_EQ(0, r.falling);
}

/*
 * The far bank's road marked as Britain's are, and the streets signed and named (the user,
 * 2026-12-10: "Add DVLA road markings (white line parkingnbays, bus stops, double yellow lines,
 * traffic lights etc), and street signs (parking signs, pedestrian access etc) around the road and
 * in the city", "Add Street names on side of buildings, street posts and lower level street name
 * signs as found in britian"): a crossing in front of the bridge, its approaches' zigzags either
 * side, a bus stop, the side streets' give ways; the crossing's signals and its boxes at the kerbs,
 * the bus stop's flag, Low Ousegate's parking sign and its bays, Micklegate's pedestrian zone; each
 * street's name. And every picture on the face before it (a sign on its back, a plate on its wall,
 * a line on its stones, a door, a puddle) just after that face, of its rank, there with it
 */
static void the_streets_are_marked_and_named(void)
{
	static int count[YORK_LOOKS];

	for (int l = 0; l < YORK_LOOKS; ++l)
		count[l] = 0;
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		CHECK(n <= MOST_QUADS);
		for (int i = 0; i < n && i < MOST_QUADS; ++i)
		{
			const york_quad *q = &quads[i];
			int lo[3] = {q->x[0], q->y[0], q->z[0]}, hi[3] = {q->x[0], q->y[0], q->z[0]};

			++count[q->look];
			for (int k = 1; k < 4; ++k)
			{
				const int v[3] = {q->x[k], q->y[k], q->z[k]};

				for (int a = 0; a < 3; ++a)
				{
					lo[a] = v[a] < lo[a] ? v[a] : lo[a];
					hi[a] = v[a] > hi[a] ? v[a] : hi[a];
				}
			}
			if (q->look == YORK_LOOK_CROSSING)
			{
				// (across the road from the bridge's end, no wider than it)
				CHECK(lo[0] >= -YORK_BRIDGE_HALF && hi[0] <= YORK_BRIDGE_HALF);
				CHECK(lo[1] == YORK_BRIDGE_SOUTH && hi[1] == YORK_ROAD_FAR);
			}
			if (YORK_ON_PREVIOUS(q->look))
			{
				// (on the face before it, or on the one before that it's on in turn: a drain in a
				// puddle, a bay's lines)
				int k = i - 1;

				while (k >= 0 && YORK_ON_PREVIOUS(quads[k].look))
					--k;
				CHECK(k >= 0);
				if (k >= 0)
				{
					const york_quad *h = &quads[k];

					CHECK_EQ(h->rank, q->rank);
					// (its middle in its face's box, or just out from it)
					for (int a = 0; a < 3; ++a)
					{
						const short *v = a == 0 ? h->x : a == 1 ? h->y : h->z;
						int hl = v[0], hh = v[0];

						for (int c = 1; c < 4; ++c)
						{
							hl = v[c] < hl ? v[c] : hl;
							hh = v[c] > hh ? v[c] : hh;
						}
						CHECK((lo[a] + hi[a]) / 2 >= hl - 16 && (lo[a] + hi[a]) / 2 <= hh + 16);
					}
				}
			}
		}
	}
	CHECK_EQ(1, count[YORK_LOOK_CROSSING]);
	CHECK_EQ(2, count[YORK_LOOK_ZIGZAG]);
	CHECK_EQ(1, count[YORK_LOOK_BUS_BOX]);
	CHECK_EQ(2, count[YORK_LOOK_GIVE_WAY]);
	CHECK_EQ(2, count[YORK_LOOK_ROAD_JOIN]);
	CHECK_EQ(4, count[YORK_LOOK_SIGNAL]);
	CHECK_EQ(2, count[YORK_LOOK_PUFFIN]);
	CHECK_EQ(2, count[YORK_LOOK_BUS_FLAG]);
	CHECK_EQ(1, count[YORK_LOOK_ZONE]);
	CHECK_EQ(1, count[YORK_LOOK_PARKING]);
	CHECK_EQ(6, count[YORK_LOOK_PAINT]);
	CHECK_EQ(0, count[YORK_LOOK_TARMAC] - 6); // (only up the side streets now)
	for (int l = YORK_LOOK_NAME_BRIDGE; l <= YORK_LOOK_NAME_BARKER; ++l)
		CHECK_EQ(l == YORK_LOOK_NAME_LOW_OUSEGATE ? 2 : 1, count[l]);
}

// The phone box: a K6, its four sides its picture (seen from outside), its domed roof over them; in
// the way
static void the_phone_box_is_a_k6(void)
{
	walker_area a;
	const int n = york_sector_quads(1, quads, MOST_QUADS);
	int sides = 0, roof = 0, top = 0, apex = 0, sx = 0, sy = 0;

	for (int i = 0; i < n; ++i)
	{
		const york_quad *q = &quads[i];

		if (q->look == YORK_LOOK_KIOSK)
		{
			++sides;
			CHECK(q->one_sided);
			CHECK_EQ(0, q->z[3]);
			CHECK(q->z[0] >= 90); // (~2.4 m)
			top = q->z[0];
			sx += q->x[0];
			sy += q->y[0];
		}
		if (q->look == YORK_LOOK_RED)
		{
			++roof;
			apex = q->z[0] > apex ? q->z[0] : apex;
		}
	}
	CHECK_EQ(4, sides);
	CHECK_EQ(4, roof);
	CHECK(apex > top);
	york_area(&a);
	CHECK(walker_area_height(&a, sx / 4, sy / 4) > 1000);
	// Its door, York's way out: stood at its south side facing it, on the ground you walk; not
	// facing it, nor round its other sides, nor off across the square
	{
		// (where walking into it left him in a film: its side 18 off its middle, 48 more)
		const int x = sx / 4, y = sy / 4 + 18 + 48;

		CHECK(walker_area_height(&a, x, y) < 100);
		CHECK(york_at_phone(x, y, 0));
		CHECK(york_at_phone(x, y - 8, 0));
		CHECK(york_at_phone(x - 30, y + 40, 0x0C00));
		CHECK(york_at_phone(x + 30, y + 30, 0xF400));
		CHECK(!york_at_phone(x, y, 0x8000));
		CHECK(!york_at_phone(x, y, 0x4000));
		CHECK(!york_at_phone(x, sy / 4 - 40, 0));
		CHECK(!york_at_phone(x + 70, y, 0));
		CHECK(!york_at_phone(x, y + 200, 0));
	}
}

// The shortest way from a point to a line between two others, squared (whole units)
static int to_line2(int px, int py, int x0, int y0, int x1, int y1)
{
	const int dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
	int t = len2 > 0 ? ((px - x0) * dx + (py - y0) * dy) * 256 / len2 : 0;
	int cx, cy;

	t = t < 0 ? 0 : t > 256 ? 256 : t;
	cx = x0 + dx * t / 256 - px;
	cy = y0 + dy * t / 256 - py;
	return cx * cx + cy * cy;
}

/*
 * Five bicycles, no more (the user: "not too many though"), each on the ground, leaning (its top
 * over a little), against something as high as its top nearly: its top's middle within a few of a
 * wall, a post, railings. Each in the way: you go round it, not through it
 */
static void bicycles_lean_on_things(void)
{
	walker_area a;
	int bikes = 0;

	york_area(&a);
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];
			int best = 1 << 30;

			if (q->look != YORK_LOOK_BIKE)
				continue;
			++bikes;
			for (int k = 2; k < 4; ++k)
			{
				const int g = york_ground(q->x[k], q->y[k]);

				CHECK(q->z[k] >= g && q->z[k] <= g + YORK_KERB + 90); // (a raised pavement's)
			}
			CHECK_EQ(q->z[3] + 44, q->z[0]);
			{
				const int lean = (q->x[0] - q->x[3]) * (q->x[0] - q->x[3]) + (q->y[0] - q->y[3]) * (q->y[0] - q->y[3]);

				CHECK(lean >= 4 * 4 && lean <= 8 * 8);
			}
			// What it leans on: an upright face (a wall, a post, railings) up nearly to its top
			for (int j = 0; j < n; ++j)
			{
				const york_quad *w = &quads[j];
				const int high = w->z[0] > w->z[1] ? w->z[0] : w->z[1];

				if (j == i || w->floor || w->x[0] != w->x[3] || w->y[0] != w->y[3] || high < q->z[0] - 30)
					continue;
				{
					const int d = to_line2((q->x[0] + q->x[1]) / 2, (q->y[0] + q->y[1]) / 2, w->x[2], w->y[2], w->x[3], w->y[3]);

					best = d < best ? d : best;
				}
			}
			CHECK(best <= 6 * 6);
			CHECK(walker_area_height(&a, (q->x[2] + q->x[3]) / 2, (q->y[2] + q->y[3]) / 2) >= q->z[3] + 40);
		}
	}
	CHECK_EQ(5, bikes);
}

// Six litter bins, each six sides round (seen from outside) and a lid, stood on the ground (the
// pavement's, by the lamps), in the way: the walker's kept off it by its feet (under its waist)
static void bins_stand_by_the_lamps(void)
{
	walker_area a;
	int sides = 0, lids = 0;

	york_area(&a);
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];

			if (q->look == YORK_LOOK_IRON && q->z[0] == q->z[1] && q->z[1] == q->z[2] && q->z[2] == q->z[3])
				++lids;
			if (q->look != YORK_LOOK_BIN)
				continue;
			++sides;
			CHECK(q->one_sided);
			CHECK_EQ(q->z[3] + 42, q->z[0]);
			{
				// Either side of it: its inside (the bin, in the way) and its outside (the ground)
				const int mx = (q->x[2] + q->x[3]) / 2, my = (q->y[2] + q->y[3]) / 2;
				const int nx = -(q->y[2] - q->y[3]), ny = q->x[2] - q->x[3]; // (across it, ~11 long)
				const int h0 = walker_area_height(&a, mx + nx / 2, my + ny / 2), h1 = walker_area_height(&a, mx - nx / 2, my - ny / 2);
				const int in = h0 > h1 ? h0 : h1, out = h0 + h1 - in;

				CHECK_EQ(q->z[3] + 42, in);
				CHECK(out - q->z[3] <= 4 && q->z[3] - out <= 4);
				CHECK(in - out < WALKER_WAIST);
			}
		}
	}
	CHECK_EQ(6 * 6, sides);
	CHECK(lids >= 2 * 6);
}

/*
 * The lamps (york_lamps): each a lantern drawn there (a lamp's lit faces round its middle), over
 * the ground under it (the pavement's, a kerb over the street's surface at most), south to north,
 * every lantern in the town one of them
 */
static void each_lamp_is_a_lantern(void)
{
	york_lamp lamps[YORK_LAMPS_MAX];
	const int count = york_lamps(lamps, YORK_LAMPS_MAX);
	static bool found[YORK_LAMPS_MAX];
	int lanterns = 0;

	CHECK(count > 20 && count < YORK_LAMPS_MAX);
	CHECK_EQ(2, york_lamps(lamps, 2)); // (no more than max)
	york_lamps(lamps, YORK_LAMPS_MAX);
	for (int i = 0; i < count; ++i)
	{
		const int under = york_ground(lamps[i].x, lamps[i].y);

		found[i] = false;
		CHECK(lamps[i].ground - under >= 0 && lamps[i].ground - under <= YORK_KERB);
		CHECK(lamps[i].z - lamps[i].ground > 100);
		if (i > 0)
			CHECK(lamps[i].y <= lamps[i - 1].y);
	}
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i];
			int mx = 0, my = 0, mz = 0, near = -1;

			if (q->look != YORK_LOOK_LAMP)
				continue;
			for (int k = 0; k < 4; ++k)
			{
				mx += q->x[k];
				my += q->y[k];
				mz += q->z[k];
			}
			mx /= 4;
			my /= 4;
			mz /= 4;
			// (a face of a lantern: its middle within its half size of the lamp's)
			for (int l = 0; l < count; ++l)
			{
				const int dx = mx - lamps[l].x, dy = my - lamps[l].y, dz = mz - lamps[l].z;

				if (dx >= -12 && dx <= 12 && dy >= -12 && dy <= 12 && dz >= -12 && dz <= 12)
					near = l;
			}
			CHECK(near >= 0);
			if (near >= 0 && !found[near])
			{
				found[near] = true;
				++lanterns;
			}
		}
	}
	CHECK_EQ(count, lanterns);
	// The nearest: the bridge's foot's west lamp from beside it
	CHECK_EQ(3, york_lamp_nearest(lamps, count, 400, -240));
	CHECK_EQ(-1, york_lamp_nearest(lamps, 0, 400, -240));
}

/*
 * Puddles: round every drain, and in the low places (the bridge's foot, the bridge, the squares
 * where the straights come down, under the Bar). Each a floor, on the tile of cobbles before it (drawn just
 * after it), within it, 1 over it
 */
static void puddles_lie_in_the_wet(void)
{
	int puddles = 0, by_drains = 0;

	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n; ++i)
		{
			const york_quad *q = &quads[i], *t = &quads[i > 0 ? i - 1 : 0];

			if (q->look != YORK_LOOK_PUDDLE)
				continue;
			++puddles;
			by_drains += i + 1 < n && quads[i + 1].look == YORK_LOOK_GRATE;
			CHECK(q->floor);
			CHECK(i > 0 && t->look == YORK_LOOK_COBBLES);
			for (int k = 0; k < 4; ++k)
			{
				const int x_lo = t->x[0] < t->x[1] ? t->x[0] : t->x[1], x_hi = t->x[0] + t->x[1] - x_lo;
				const int y_lo = t->y[0] < t->y[2] ? t->y[0] : t->y[2], y_hi = t->y[0] + t->y[2] - y_lo;
				const int z_lo = t->z[0] < t->z[2] ? t->z[0] : t->z[2], z_hi = t->z[0] + t->z[2] - z_lo;

				CHECK(q->x[k] > x_lo && q->x[k] < x_hi && q->y[k] > y_lo && q->y[k] < y_hi);
				CHECK(q->z[k] > z_lo && q->z[k] <= z_hi + 1);
			}
		}
	}
	CHECK_EQ(2 * 13, by_drains);
	CHECK_EQ(2 * 13 + 3 + 1 + 3 + 1, puddles);
}

/*
 * The puddles grow as it rains on: a third across (a tenth of their water) as it comes, their full
 * size ten minutes on and no bigger after; growing all the while, quickest at first (their water
 * comes steadily: their area grows steadily)
 */
static void puddles_grow_as_it_rains(void)
{
	int was = 0;

	CHECK(york_puddle_grown(0) >= 300 && york_puddle_grown(0) <= 340);
	CHECK_EQ(york_puddle_grown(0), york_puddle_grown(-100)); // (before the rain: as it comes)
	CHECK(york_puddle_grown(YORK_PUDDLE_STEPS) >= 1020 && york_puddle_grown(YORK_PUDDLE_STEPS) <= 1024);
	CHECK_EQ(york_puddle_grown(YORK_PUDDLE_STEPS), york_puddle_grown(5 * YORK_PUDDLE_STEPS));
	CHECK_EQ(10 * 60 * 60, YORK_PUDDLE_STEPS);
	for (int s = 0; s <= YORK_PUDDLE_STEPS; s += 600)
	{
		const int g = york_puddle_grown(s);

		CHECK(g >= was);
		was = g;
	}
	// Its first minute grows it more than its last
	CHECK(york_puddle_grown(3600) - york_puddle_grown(0) >
		  york_puddle_grown(YORK_PUDDLE_STEPS) - york_puddle_grown(YORK_PUDDLE_STEPS - 3600));
	// Its area (the square) a steady share of the way: halfway in time, ~55% of it
	{
		const int g = york_puddle_grown(YORK_PUDDLE_STEPS / 2), area = g * g / 1024;

		CHECK(area >= 540 && area <= 590);
	}
}

/*
 * The storm: nothing till the rain's come; then the first flash in its first while, each after a
 * minute or two; a flash lit a few steps, brighter the nearer, its thunder heard once, after it,
 * later the further; the same storm each time for a seed
 */
static void lightning_then_its_thunder(void)
{
	york_storm s, again;
	int step = 0, flashes = 0, last_flash = -1, heard_far = -1, seen_far = -1;
	int brightest[YORK_FARS] = {0};

	york_storm_init(&s, 0x6D2B79F5u);
	for (int i = 0; i < 3 * YORK_STORM_EVERY; ++i)
	{
		CHECK_EQ(0, york_storm_step(&s, false));
		CHECK_EQ(0, york_storm_light(&s));
	}
	york_storm_init(&again, 0x6D2B79F5u);
	for (step = 0; step < 40 * YORK_STORM_EVERY; ++step)
	{
		const int heard = york_storm_step(&s, true), light = york_storm_light(&s);

		CHECK_EQ(heard, york_storm_step(&again, true));
		CHECK(light >= 0 && light <= YORK_FLASH_FULL);
		if (s.flash == 0)
		{
			// A flash: the first in its first while, each after a minute or two
			if (last_flash < 0)
				CHECK(step + 1 >= YORK_STORM_FIRST && step < 2 * YORK_STORM_FIRST);
			else
				CHECK(step - last_flash >= YORK_STORM_EVERY && step - last_flash <= 2 * YORK_STORM_EVERY);
			CHECK(last_flash < 0 || heard_far >= 0); // (the last one's thunder was heard)
			last_flash = step;
			seen_far = s.far;
			heard_far = -1;
			++flashes;
			CHECK(light > 0);
			CHECK(brightest[s.far] == 0 || brightest[s.far] == light); // (as bright, as near)
			brightest[s.far] = light;
		}
		if (last_flash >= 0 && step - last_flash >= YORK_FLASH_STEPS)
			CHECK_EQ(0, light);
		if (heard > 0)
		{
			// Its thunder: once, after it, later the further
			const int after = step - last_flash;

			CHECK_EQ(-1, heard_far);
			CHECK_EQ(seen_far + 1, heard);
			CHECK(after >= 40 + seen_far * YORK_THUNDER_AFTER && after < 70 + seen_far * YORK_THUNDER_AFTER + 1);
			heard_far = seen_far;
		}
	}
	CHECK(flashes >= 20 && flashes <= 40);
	// Brighter the nearer (each far seen in all those)
	for (int far = 0; far < YORK_FARS; ++far)
		CHECK(brightest[far] > 0);
	for (int far = 1; far < YORK_FARS; ++far)
		CHECK(brightest[far] < brightest[far - 1]);
}

/*
 * Sheltered from the rain: through the Bar all the way; out in the street not at all; on a
 * pavement under some timber-framed houses' upper floors, partly, and somewhere you can stand
 * there (the walker's 40 off the fronts); nowhere in the squares or off the street
 */
static void sheltered_under_the_bar_and_the_jetties(void)
{
	walker_area a;
	const int bar_x = york_street_x(YORK_STREET_SECTORS);
	int eaves = 0, standing = 0;

	york_area(&a);
	CHECK_EQ(YORK_SHELTER_FULL, york_shelter(bar_x, YORK_BAR_Y - YORK_BAR_DEPTH / 2));
	CHECK_EQ(0, york_shelter(bar_x, YORK_BAR_Y + 40));
	CHECK_EQ(0, york_shelter(bar_x, YORK_BAR_Y - YORK_BAR_DEPTH - 40));
	for (int j = 0; j < YORK_STREET_SECTORS; ++j)
		for (int y = YORK_Y_OF(j) - 8; y > YORK_Y_OF(j + 1); y -= 16)
		{
			const int c = york_street_x(j);

			CHECK_EQ(0, york_shelter(c, y)); // (the road's middle)
			for (int x = c - YORK_STREET_HALF - 20; x <= c + YORK_STREET_HALF + 20; x += 4)
			{
				const int s = york_shelter(x, y);

				CHECK(s == 0 || s == YORK_SHELTER_EAVES);
				if (s == 0)
					continue;
				CHECK(!york_square(j));
				CHECK(x <= c - YORK_STREET_HALF + 60 + 12 || x >= c + YORK_STREET_HALF - 60 - 12);
				++eaves;
				standing += walker_area_holds(&a, x, y) ? 1 : 0;
			}
		}
	CHECK(eaves > 0);
	CHECK(standing > 0);
	CHECK_EQ(0, york_shelter(0, YORK_FOOT_NORTH + 200)); // (the bridge's foot)
}

// The pub's door: on its square's north row, near Terry's place (the fight by the pub)
static void the_pubs_door_on_its_square(void)
{
	int x, y;

	york_pub_door(&x, &y);
	CHECK_EQ(YORK_Y_OF(7) - YORK_SECTOR, y);
	CHECK(x - york_stops[2].x < 400 && york_stops[2].x - x < 400);
	CHECK(york_square(7));
}

// The wind: off the river, up the town always (north), from near still to gusts faster than you
// walk, gusting some of the time, not all of it
static void the_wind_gusts_up_the_town(void)
{
	int least = 1 << 30, most = 0, gusting = 0;

	for (int t = 0; t < 6000; ++t)
	{
		int wx, wy;

		york_wind(t, 0, -2000, &wx, &wy);
		CHECK(wy < 0);
		{
			const int s = (wx < 0 ? -wx : wx) + (wy < 0 ? -wy : wy);

			least = s < least ? s : least;
			most = s > most ? s : most;
			gusting += s > (YORK_WIND_CALM + YORK_WIND_GUST) / 2;
		}
	}
	CHECK(least <= YORK_WIND_CALM + 3);
	CHECK(most >= YORK_WIND_GUST * 3 / 4);
	CHECK(most * WALKER_SUB / 16 > 346); // (a gust's faster than his walk: YORK_WALK_PACE, input.c)
	CHECK(gusting > 6000 / 8 && gusting < 6000 * 2 / 3);
}

/*
 * The litter: arrives with the rain, a scrap at a time, round you. The wind slides it along the
 * ground and up the town, lifts it now and then, lets it lie in the calm; it's never inside a wall,
 * a bin or a kerb higher than it, never off the ground (the river), always round you, as you walk up
 * the street; the area's roofs round you are all found. Out in the open it goes the wind's way;
 * against a wall, in a corner, it's never pinned there for good (an eddy whirls it out): while you
 * stand on the bridge's foot each scrap goes somewhere every 10 s
 */
// x16 to whole units, down (as the litter's own: ASR)
static int whole(int v)
{
	return v >= 0 ? v / 16 : -((15 - v) / 16);
}

static void litter_blows_about_round_you(void)
{
	static walker_area a;
	static york_litter l;
	int lifted = 0, still = 0, moved = 0, north = 0, flipped = 0, pinned = 0;
	int lo_x[YORK_SCRAPS], hi_x[YORK_SCRAPS], lo_y[YORK_SCRAPS], hi_y[YORK_SCRAPS], least = 1 << 30;

	york_area(&a);
	york_litter_init(&l, 0x51Du);
	{
		const world_point here = {0, -300};

		york_litter_step(&l, &a, here, false);
		CHECK_EQ(0, l.count);
	}
	for (int t = 0; t < 9000; ++t)
	{
		// The bridge's foot, then up the first straight at a walk, into its square
		const int y = t < 2000 ? -300 : -300 - (t - 2000) * 346 / WALKER_SUB;
		const world_point round = {0, (short)(y < YORK_Y_OF(3) - 200 ? YORK_Y_OF(3) - 200 : y)};

		york_litter_step(&l, &a, round, true);
		CHECK(l.roof_count < YORK_LITTER_ROOFS);
		if (t >= 200 && t < 2000 && (t - 200) % 600 == 0)
			for (int i = 0; i < YORK_SCRAPS; ++i)
			{
				lo_x[i] = lo_y[i] = 1 << 30;
				hi_x[i] = hi_y[i] = -(1 << 30);
			}
		for (int i = 0; i < l.count; ++i)
		{
			const york_scrap *s = &l.scraps[i];
			const int x = whole(s->x), sy = whole(s->y), z = whole(s->z), f = walker_area_height(&a, x, sy);

			if (s->hidden)
				continue;
			CHECK(f != WALKER_NO_FLOOR);
			CHECK(f <= z + 6);
			CHECK(z <= f + 100 + 2);
			CHECK(x >= round.x - YORK_LITTER_RADIUS - 4 && x <= round.x + YORK_LITTER_RADIUS + 4);
			CHECK(sy >= round.y - YORK_LITTER_RADIUS - 4 && sy <= round.y + YORK_LITTER_RADIUS + 4);
			lifted += z > f + 10;
			still += s->vx == 0 && s->vy == 0 && z == f;
			flipped += s->flip != 0 && s->flip != 0x8000;
			if (s->vx != 0 || s->vy != 0)
			{
				// (out in the open: nothing just downwind of it)
				const int ahead = walker_area_height(&a, x, sy - 12);

				if (ahead == WALKER_NO_FLOOR || ahead > z + 6)
					++pinned;
				else
				{
					++moved;
					north += s->vy < 0;
				}
			}
			if (t >= 200 && t < 2000)
			{
				lo_x[i] = x < lo_x[i] ? x : lo_x[i];
				hi_x[i] = x > hi_x[i] ? x : hi_x[i];
				lo_y[i] = sy < lo_y[i] ? sy : lo_y[i];
				hi_y[i] = sy > hi_y[i] ? sy : hi_y[i];
			}
		}
		if (t >= 200 && t < 2000 && (t - 200) % 600 == 599)
			for (int i = 0; i < l.count; ++i)
			{
				const int span = (hi_x[i] - lo_x[i]) + (hi_y[i] - lo_y[i]);

				if (hi_x[i] >= lo_x[i])
					least = span < least ? span : least;
			}
	}
	CHECK_EQ(YORK_SCRAPS, l.count);
	CHECK(lifted > 100);
	CHECK(still > 1000);
	CHECK(moved > 1000);
	CHECK(north > moved * 9 / 10);
	CHECK(pinned < moved * 3 / 2); // (as much out in the open as against the walls, near enough)
	CHECK(least >= 16);
	CHECK(flipped > 100);
}

// Wherever you stand in the town, the area's roofs round you all fit the litter's list (any left out,
// it'd blow through their walls): every 64 over the area, on its ground
static void the_litters_roofs_fit_everywhere(void)
{
	static walker_area a;
	static york_litter l;
	int x_lo = 1 << 30, x_hi = -(1 << 30), y_lo = 1 << 30, y_hi = -(1 << 30), places = 0, most = 0;

	york_area(&a);
	for (int i = 0; i < a.count; ++i)
	{
		x_lo = a.rects[i].x_min < x_lo ? a.rects[i].x_min : x_lo;
		x_hi = a.rects[i].x_max > x_hi ? a.rects[i].x_max : x_hi;
		y_lo = a.rects[i].y_min < y_lo ? a.rects[i].y_min : y_lo;
		y_hi = a.rects[i].y_max > y_hi ? a.rects[i].y_max : y_hi;
	}
	for (int y = y_lo; y <= y_hi; y += 64)
		for (int x = x_lo; x <= x_hi; x += 64)
		{
			const int f = walker_area_height(&a, x, y);
			const world_point round = {(short)x, (short)y};

			if (f == WALKER_NO_FLOOR || f >= 1000)
				continue;
			++places;
			york_litter_init(&l, 1u);
			york_litter_step(&l, &a, round, false);
			CHECK(l.roof_count < YORK_LITTER_ROOFS);
			most = l.roof_count > most ? l.roof_count : most;
		}
	CHECK(places > 500);
	CHECK(most > 40);
}

// A scrap's corners: lying flat, all just over the ground, its kind's size; turned up on its long
// side, one edge on the ground and the other over it
static void a_scrap_lies_or_tumbles(void)
{
	york_scrap s;
	int x[4], y[4], z[4];

	s.x = 160;
	s.y = -1600;
	s.z = 16 * 20;
	s.kind = YORK_SCRAP_NEWS;
	s.spin = 0;
	s.flip = 0;
	york_scrap_corners(&s, x, y, z);
	for (int k = 0; k < 4; ++k)
		CHECK_EQ(21, z[k]);
	CHECK(x[1] - x[0] >= 20 && x[1] - x[0] <= 23); // (a sheet's ~22 long)
	CHECK(y[0] - y[3] >= 14 && y[0] - y[3] <= 17); // (~16 wide)
	s.flip = 0x4000;
	york_scrap_corners(&s, x, y, z);
	CHECK(z[2] >= 20 && z[2] <= 22);
	CHECK(z[0] - z[3] >= 14);
}

// Twice a face's area, its front's way (its corners round clockwise seen from there)
static void twice_area(const york_quad *q, long long n[3])
{
	const long long ax = q->x[3] - q->x[1], ay = q->y[3] - q->y[1], az = q->z[3] - q->z[1];
	const long long bx = q->x[2] - q->x[0], by = q->y[2] - q->y[0], bz = q->z[2] - q->z[0];

	n[0] = ay * bz - az * by;
	n[1] = az * bx - ax * bz;
	n[2] = ax * by - ay * bx;
}

static bool far_gone(const york_quad *q)
{
	return q->detail == YORK_DETAIL_NEAR || q->look == YORK_LOOK_GRIME || q->look == YORK_LOOK_GRATE ||
		   q->look == YORK_LOOK_PUDDLE || q->look == YORK_LOOK_IRON || YORK_IS_SIGN(q->look) ||
		   q->look == YORK_LOOK_PAINT;
}

// A flat face looking up, all of it over everyone's heads: seen only from above
static bool far_top(const york_quad *q)
{
	long long a[3];

	twice_area(q, a);
	return a[0] == 0 && a[1] == 0 && a[2] > 0 && q->z[0] > YORK_FAR_TOP && q->z[1] > YORK_FAR_TOP &&
		   q->z[2] > YORK_FAR_TOP && q->z[3] > YORK_FAR_TOP;
}

static bool far_joined_look(int look)
{
	return look == YORK_LOOK_COBBLES || look == YORK_LOOK_PAVE || look == YORK_LOOK_STAITH ||
		   look == YORK_LOOK_SLATE || look == YORK_LOOK_WATER;
}

/*
 * Far off, every sector lighter: fewer faces (a third fewer in all), none of what's drawn only near
 * you or too small to see, no flat tops over everyone's heads. Each look's faces cover what they
 * did (their areas, as vectors, add up the same: the joined ones lie flat beside each other); a
 * joined face's corners each a corner of the faces it was, as dark; each picture still just after
 * a face, and the walls, fronts and the rest as they were, in their order
 */
static void far_off_each_sector_is_lighter(void)
{
	static york_quad far[MOST_QUADS];
	int total = 0, far_total = 0;

	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);
		int m, kept = 0;
		static long long near_area[YORK_LOOKS][3], far_area[YORK_LOOKS][3];

		for (int l = 0; l < YORK_LOOKS; ++l)
			for (int k = 0; k < 3; ++k)
				near_area[l][k] = far_area[l][k] = 0;
		for (int i = 0; i < n; ++i)
			far[i] = quads[i];
		m = york_far_quads(far, n);
		CHECK(m > 0 && m < n);
		total += n;
		far_total += m;
		for (int i = 0; i < n; ++i)
		{
			long long a[3];

			if (far_gone(&quads[i]) || far_top(&quads[i]))
				continue;
			twice_area(&quads[i], a);
			for (int k = 0; k < 3; ++k)
				near_area[quads[i].look][k] += a[k];
		}
		for (int i = 0; i < m; ++i)
		{
			long long a[3];

			CHECK(!far_gone(&far[i]));
			CHECK(!far_top(&far[i]));
			twice_area(&far[i], a);
			for (int k = 0; k < 3; ++k)
				far_area[far[i].look][k] += a[k];
			if (YORK_ON_PREVIOUS(far[i].look))
				CHECK(i > 0 && !YORK_ON_PREVIOUS(far[i - 1].look));
		}
		for (int l = 0; l < YORK_LOOKS; ++l)
			for (int k = 0; k < 3; ++k)
				CHECK_EQ(near_area[l][k], far_area[l][k]);
		// What isn't joined is as it was, in its order: matched against the near list in turn
		for (int i = 0, j = 0; i < m; ++i)
		{
			bool same = false;

			if (far_joined_look(far[i].look))
				continue;
			while (j < n && !same)
			{
				same = quads[j].look == far[i].look && quads[j].x[0] == far[i].x[0] && quads[j].y[0] == far[i].y[0] &&
					   quads[j].z[0] == far[i].z[0] && quads[j].x[2] == far[i].x[2] && quads[j].y[2] == far[i].y[2] &&
					   quads[j].z[2] == far[i].z[2];
				++j;
			}
			CHECK(same);
			++kept;
		}
		CHECK(kept > 0);
		// A joined face's corners: each one a corner of the near faces', as dark as it was there
		for (int i = 0; i < m; ++i)
			for (int k = 0; k < 4; ++k)
			{
				bool found = false;

				for (int j = 0; j < n && !found; ++j)
					for (int c = 0; c < 4 && !found; ++c)
						found = quads[j].look == far[i].look && quads[j].x[c] == far[i].x[k] &&
								quads[j].y[c] == far[i].y[k] && quads[j].z[c] == far[i].z[k] &&
								quads[j].dark[c] == far[i].dark[k];
				CHECK(found);
			}
	}
	CHECK(far_total * 3 < total * 2);
}

/*
 * The lamps' pools of light on the floors keep their tiles far off: of the square's cobbles, some
 * left as they were (their light changing across them), others joined (out of it)
 */
static void far_off_the_lamps_pools_stay(void)
{
	static york_quad far[MOST_QUADS];
	const int s = 5; // (the first square: lamps round it)
	const int n = york_sector_quads(s, quads, MOST_QUADS);
	int lit = 0, joined = 0, m;

	for (int i = 0; i < n; ++i)
		far[i] = quads[i];
	m = york_far_quads(far, n);
	for (int i = 0; i < m; ++i)
	{
		bool as_near = false;

		if (far[i].look != YORK_LOOK_COBBLES)
			continue;
		for (int j = 0; j < n && !as_near; ++j)
			as_near = quads[j].look == YORK_LOOK_COBBLES && quads[j].x[0] == far[i].x[0] &&
					  quads[j].y[0] == far[i].y[0] && quads[j].x[2] == far[i].x[2] && quads[j].y[2] == far[i].y[2];
		if (as_near && (far[i].dark[0] != far[i].dark[1] || far[i].dark[0] != far[i].dark[2] ||
						far[i].dark[0] != far[i].dark[3]))
			++lit;
		if (!as_near)
			++joined;
	}
	CHECK(lit > 0);
	CHECK(joined > 0);
}

// --- The far bank's road and its traffic (york.h: york_traffic)

/*
 * The bridge's east end is as far as you go that way (the user, 2026-12-10: "put a road with cars
 * driving past so that the player cannot proceed - like in Shenmue"): walking on east off it, Jamie
 * stops at its end, short of the road
 */
/*
 * No face reaches both under the ground (z 0) and over it: what's wholly under it is drawn first
 * when you're up over it (york_draw.c's under groups), and one across it sorted over the floor
 * in front of it (the bridge's sides from the foot, 2026-12-09; the far bank's quay walls from the
 * bridge's end, 2026-12-10: "the lower walls being shown on top of the cobble floor")
 */
static void nothing_reaches_under_the_ground_and_over_it(void)
{
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = york_sector_quads(s, quads, MOST_QUADS);

		for (int i = 0; i < n && i < MOST_QUADS; ++i)
		{
			int low = quads[i].z[0], high = quads[i].z[0];

			for (int k = 1; k < 4; ++k)
			{
				low = quads[i].z[k] < low ? quads[i].z[k] : low;
				high = quads[i].z[k] > high ? quads[i].z[k] : high;
			}
			if (low < 0 && high > 0)
				printf("  sector %d face %d: look %d, z %d to %d\n", s, i, quads[i].look, low, high);
			CHECK(low >= 0 || high <= 0);
		}
	}
}

static void the_bridges_end_is_the_roads_kerb(void)
{
	walker_area a;
	walker w;
	world_point at = {0, YORK_BRIDGE_SOUTH - 200};

	CHECK(york_area(&a));
	CHECK(area_z(&a, 0, YORK_BRIDGE_SOUTH + 20) > 1000);
	CHECK(area_z(&a, 0, (YORK_ROAD_NEAR + YORK_ROAD_FAR) / 2) != 0); // (the road: not walked on)
	walker_init_at(&w, at, 0, 0x8000);										  // (facing east, +y)
	for (int i = 0; i < 300; ++i)
		walker_update(&w, steer(&w, 0, YORK_ROAD_FAR), &a);
	CHECK(walker_position(&w).y < YORK_BRIDGE_SOUTH);
	CHECK(walker_position(&w).y > YORK_BRIDGE_SOUTH - 100);
	CHECK(!walker_fell_off(&w, &a));
}

// A car's outline, points along its edges (a car's box, its length and width)
#define OUTLINE 8
static int car_outline(const york_car *c, int x[], int y[])
{
	int length, width, n = 0;

	york_car_size(c->kind, &length, &width);
	for (int i = 0; i <= OUTLINE; ++i)
		for (int side = -1; side <= 1; side += 2)
		{
			// along each side, and across each end
			const int a = -length / 2 + length * i / OUTLINE, w = side * width / 2;
			const int b = side * length / 2, v = -width / 2 + width * i / OUTLINE;

			x[n] = c->x + (a * c->fx - w * c->fy) / 1024;
			y[n] = c->y + (a * c->fy + w * c->fx) / 1024;
			++n;
			x[n] = c->x + (b * c->fx - v * c->fy) / 1024;
			y[n] = c->y + (b * c->fy + v * c->fx) / 1024;
			++n;
		}
	return n;
}

// On the road (from the river's parapet to the kerb across it) or up a side street
static bool on_the_road(int x, int y)
{
	const int ax = x < 0 ? -x : x;

	if (y >= YORK_ROAD_NEAR && y <= YORK_ROAD_FAR && ax <= 1500)
		return true;
	return y >= YORK_ROAD_FAR - 1 && y <= YORK_SIDE_END && ax >= YORK_SIDE_X - YORK_SIDE_HALF &&
		   ax <= YORK_SIDE_X + YORK_SIDE_HALF;
}

// Every car, at every step of the timetable, all of it on the road or up a side street
static void cars_keep_to_the_road(void)
{
	int most = 0, off = 0, seen_kinds = 0;

	for (int t = 0; t < YORK_TRAFFIC_PERIOD; ++t)
	{
		york_car cars[YORK_CARS_MAX];
		const int n = york_traffic(t, cars, YORK_CARS_MAX);

		most = n > most ? n : most;
		for (int i = 0; i < n; ++i)
		{
			int x[4 * (OUTLINE + 1)], y[4 * (OUTLINE + 1)];
			const int points = car_outline(&cars[i], x, y);

			seen_kinds |= 1 << cars[i].kind;
			for (int k = 0; k < points; ++k)
				if (!on_the_road(x[k], y[k]))
				{
					if (off++ < 3)
						printf("    off the road: step %d, lane %d at (%d, %d): (%d, %d)\n", t, cars[i].lane,
							   cars[i].x, cars[i].y, x[k], y[k]);
					break;
				}
		}
	}
	CHECK_EQ(0, off);
	CHECK(most < YORK_CARS_MAX); // (never more than it can show)
	CHECK(most >= 3);
	CHECK_EQ((1 << YORK_CAR_KINDS) - 1, seen_kinds);
}

// Two cars' boxes (a little round each) overlap: any of their 4 edges' directions doesn't part them
static bool cars_touch(const york_car *p, const york_car *q)
{
	const york_car *cars[2] = {p, q};
	double corner[2][4][2];

	for (int c = 0; c < 2; ++c)
	{
		int length, width;

		york_car_size(cars[c]->kind, &length, &width);
		for (int k = 0; k < 4; ++k)
		{
			const double a = (k & 1 ? 1 : -1) * (length / 2 + 4), w = (k & 2 ? 1 : -1) * (width / 2 + 4);
			const double fx = cars[c]->fx / 1024.0, fy = cars[c]->fy / 1024.0;

			corner[c][k][0] = cars[c]->x + a * fx - w * fy;
			corner[c][k][1] = cars[c]->y + a * fy + w * fx;
		}
	}
	for (int c = 0; c < 2; ++c)
		for (int e = 0; e < 2; ++e)
		{
			const double ax = e == 0 ? cars[c]->fx : -cars[c]->fy, ay = e == 0 ? cars[c]->fy : cars[c]->fx;
			double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};

			for (int d = 0; d < 2; ++d)
				for (int k = 0; k < 4; ++k)
				{
					const double v = corner[d][k][0] * ax + corner[d][k][1] * ay;

					lo[d] = v < lo[d] ? v : lo[d];
					hi[d] = v > hi[d] ? v : hi[d];
				}
			if (hi[0] < lo[1] || hi[1] < lo[0])
				return false;
		}
	return true;
}

/*
 * No two cars ever touch, at any step of the timetable (it goes round: every step of it is every
 * step there is): on a lane, the one behind never catches the one in front; where the lanes cross
 * (the river's lane turning across the other into a side street), the timetables keep them apart
 */
static void no_two_cars_touch(void)
{
	int touching = 0;

	for (int t = 0; t < YORK_TRAFFIC_PERIOD; ++t)
	{
		york_car cars[YORK_CARS_MAX];
		const int n = york_traffic(t, cars, YORK_CARS_MAX);

		for (int i = 0; i < n; ++i)
			for (int j = i + 1; j < n; ++j)
				if (cars_touch(&cars[i], &cars[j]) && touching++ < 3)
					printf("    touching: step %d, lane %d at (%d, %d) and lane %d at (%d, %d)\n", t, cars[i].lane,
						   cars[i].x, cars[i].y, cars[j].lane, cars[j].x, cars[j].y);
	}
	CHECK_EQ(0, touching);
	// (and it goes round: the step after the last is the first)
	{
		york_car a[YORK_CARS_MAX], b[YORK_CARS_MAX];
		const int n = york_traffic(17, a, YORK_CARS_MAX);

		CHECK_EQ(n, york_traffic(17 + YORK_TRAFFIC_PERIOD, b, YORK_CARS_MAX));
		for (int i = 0; i < n; ++i)
			CHECK(a[i].x == b[i].x && a[i].y == b[i].y && a[i].kind == b[i].kind);
	}
}

/*
 * Whether a point on the far bank can be seen from where you stand (from the ground's height: the
 * houses hide what's behind them): the line to it crosses the houses' fronts in a side street's
 * mouth (anywhere else it's a house's front, or Low Ousegate's houses round its mouth)
 */
static bool seen_from(int ex, int ey, int x, int y)
{
	double cx;

	if (y <= YORK_FAR_FRONTS)
		return true;
	cx = ex + (double)(x - ex) * (YORK_FAR_FRONTS - ey) / (y - ey);
	cx = cx < 0 ? -cx : cx;
	return cx > YORK_SIDE_X - YORK_SIDE_HALF && cx < YORK_SIDE_X + YORK_SIDE_HALF;
}

static bool car_seen(const york_car *c)
{
	int x[4 * (OUTLINE + 1)], y[4 * (OUTLINE + 1)];
	const int points = car_outline(c, x, y);

	// From the bridge's foot (its edge along the river: from further back its houses are in the way)
	// and from the bridge
	for (int ex = -YORK_FOOT_HALF; ex <= YORK_FOOT_HALF; ex += 40)
		for (int ey = -40; ey <= 0; ey += 20)
			for (int k = 0; k < points; ++k)
				if (seen_from(ex, ey, x[k], y[k]))
					return true;
	for (int ex = -YORK_BRIDGE_HALF; ex <= YORK_BRIDGE_HALF; ex += 50)
		for (int ey = 0; ey <= YORK_BRIDGE_SOUTH; ey += 50)
			for (int k = 0; k < points; ++k)
				if (seen_from(ex, ey, x[k], y[k]))
					return true;
	return false;
}

/*
 * A car comes out where no one can see it come (far up a side street, behind the houses), and goes
 * the same way; between, it's seen going by along the road. Where it's seen up a side street, the
 * street's there round it (its tarmac, its wall past the houses: up to YORK_SIDE_END)
 */
static void cars_come_and_go_out_of_sight(void)
{
	for (int lane = 0; lane < 2; ++lane)
		for (int kind = 0; kind < YORK_CAR_KINDS; ++kind)
		{
			const int last = york_lane_steps(lane);
			york_car c;

			c.kind = (unsigned char)kind;
			york_lane_place(lane, 0, &c);
			CHECK(!car_seen(&c));
			york_lane_place(lane, 1, &c);
			CHECK(!car_seen(&c));
			york_lane_place(lane, last, &c);
			CHECK(!car_seen(&c));
			york_lane_place(lane, last - 1, &c);
			CHECK(!car_seen(&c));
			york_lane_place(lane, last / 2, &c); // (on the road, by the bridge)
			CHECK(car_seen(&c));
			CHECK(c.y > YORK_ROAD_NEAR && c.y < YORK_ROAD_FAR);
			CHECK((c.x < 0 ? -c.x : c.x) < 300);
			// Seen up its side street only well short of the street's end
			for (int s = 0; s <= last; ++s)
			{
				york_lane_place(lane, s, &c);
				if (car_seen(&c))
					CHECK(c.y < YORK_SIDE_END - 300);
			}
		}
}

/*
 * A car's faces: as many as there's room for, each seen from outside it (its normal away from its
 * middle), its lamps lit, its glass glass, its body its paint; each lane's cars facing the way
 * they go (lane 0 west, lane 1 east, on the road)
 */
static void a_cars_faces_face_out(void)
{
	for (int kind = 0; kind < YORK_CAR_KINDS; ++kind)
		for (int s = 0; s < 400; s += 37)
		{
			york_quad q[YORK_CAR_FACES];
			york_car c;
			int lamps = 0, glass = 0, paint = 0;

			york_lane_place(s & 1, s, &c);
			c.kind = (unsigned char)kind;
			c.paint = YORK_LOOK_NAVY;
			{
				const int n = york_car_quads(&c, q);

				CHECK(n > 8 && n <= YORK_CAR_FACES);
				for (int i = 0; i < n; ++i)
				{
					const double e1[3] = {q[i].x[1] - q[i].x[0], q[i].y[1] - q[i].y[0], q[i].z[1] - q[i].z[0]};
					const double e2[3] = {q[i].x[2] - q[i].x[1], q[i].y[2] - q[i].y[1], q[i].z[2] - q[i].z[1]};
					const double normal[3] = {-(e1[1] * e2[2] - e1[2] * e2[1]), -(e1[2] * e2[0] - e1[0] * e2[2]),
											  -(e1[0] * e2[1] - e1[1] * e2[0])};
					double out[3] = {0, 0, 0};

					for (int k = 0; k < 4; ++k)
					{
						out[0] += (q[i].x[k] - c.x) / 4.0;
						out[1] += (q[i].y[k] - c.y) / 4.0;
						out[2] += (q[i].z[k] - 30) / 4.0;
					}
					CHECK(normal[0] * out[0] + normal[1] * out[1] + normal[2] * out[2] > 0);
					CHECK(q[i].one_sided);
					lamps += q[i].look == YORK_LOOK_HEADLAMP || q[i].look == YORK_LOOK_TAIL;
					glass += q[i].look == YORK_LOOK_CAR_GLASS;
					paint += q[i].look == YORK_LOOK_NAVY;
				}
				CHECK_EQ(4, lamps);
				CHECK(glass >= 3);
				CHECK(paint >= 6);
			}
		}
	{
		york_car c;

		york_lane_place(0, york_lane_steps(0) / 2, &c);
		CHECK(c.fx > 1000); // west (+x)
		york_lane_place(1, york_lane_steps(1) / 2, &c);
		CHECK(c.fx < -1000); // east
	}
}

void run_york_tests(void)
{
	RUN(every_sector_has_its_faces);
	RUN(the_street_climbs);
	RUN(the_steep_pavements_are_raised);
	RUN(the_town_is_walled);
	RUN(the_street_jogs);
	RUN(nothing_stands_in_the_street);
	RUN(each_sector_sees_its_straight);
	RUN(you_can_walk_up_the_town);
	RUN(the_fights_are_up_the_hill);
	RUN(the_town_loads_in_nearest_first);
	RUN(the_camera_keeps_out_of_the_houses);
	RUN(the_flights_are_where_their_treads_are);
	RUN(down_the_quay_steps_a_foot_on_each);
	RUN(let_go_he_stands_back_he_turns);
	RUN(beside_one_he_is_taken_into_its_lane);
	RUN(the_climbs_camera_stays_behind_him);
	RUN(running_up_them_is_quicker);
	RUN(the_houses_are_more_than_boxes);
	RUN(you_can_walk_through_the_bar);
	RUN(it_rains_round_you);
	RUN(the_phone_box_is_a_k6);
	RUN(the_streets_are_marked_and_named);
	RUN(bicycles_lean_on_things);
	RUN(bins_stand_by_the_lamps);
	RUN(each_lamp_is_a_lantern);
	RUN(puddles_lie_in_the_wet);
	RUN(puddles_grow_as_it_rains);
	RUN(the_wind_gusts_up_the_town);
	RUN(lightning_then_its_thunder);
	RUN(sheltered_under_the_bar_and_the_jetties);
	RUN(the_pubs_door_on_its_square);
	RUN(litter_blows_about_round_you);
	RUN(the_litters_roofs_fit_everywhere);
	RUN(a_scrap_lies_or_tumbles);
	RUN(far_off_each_sector_is_lighter);
	RUN(far_off_the_lamps_pools_stay);
	RUN(nothing_reaches_under_the_ground_and_over_it);
	RUN(the_bridges_end_is_the_roads_kerb);
	RUN(cars_keep_to_the_road);
	RUN(no_two_cars_touch);
	RUN(cars_come_and_go_out_of_sight);
	RUN(a_cars_faces_face_out);
}
