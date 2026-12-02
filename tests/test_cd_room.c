#include "test.h"
#include "../src/game/cd_room.h"
#include "../src/game/city.h"

/*
 * The CD block's control room (game/cd_room.h): where its parts are, and the walker in it. You come
 * up on the pad at the hatch's end, walk the length of it to the panel, and can't leave it but by
 * the lift
 */

#define HALF 8000

// Round 5's corridor (as test_city.c's): the city, the hub and the room are placed by it
static void open_round_five(corridor *c)
{
	wall_flicker f;

	wall_flicker_set_round(&f, 4);
	corridor_open(c, &f, HALF);
}

static void place(cd_room *room)
{
	corridor c;

	open_round_five(&c);
	cd_room_place(room, c.side, c.wall, (c.across_min + c.across_max) >> 1);
}

static walker_area area; // (big: not on the stack)

static bool inside(const world_rect *r, world_point p)
{
	return p.x >= r->x_min && p.x <= r->x_max && p.y >= r->y_min && p.y <= r->y_max;
}

// The pad's under the lift, at the hub's middle, and nearer the hatch's end than the panel's
static void the_pad_is_at_the_hatch_s_end(void)
{
	corridor c;
	cd_room room;
	world_point middle;

	open_round_five(&c);
	middle = city_hub_middle(c.side, c.wall, (c.across_min + c.across_max) >> 1);
	place(&room);
	CHECK(cd_room_on_pad(&room, middle));
	CHECK(inside(&room.floor, middle));
	CHECK(!cd_room_at_panel(&room, middle));
	// A rectangle, longer than it's wide, the pad 250 from one end and 650 from the other
	{
		const int dx = room.floor.x_max - room.floor.x_min, dy = room.floor.y_max - room.floor.y_min;
		const int long_side = dx > dy ? dx : dy, short_side = dx > dy ? dy : dx;

		CHECK_EQ(CD_ROOM_HATCH_END - CD_ROOM_PANEL_END, long_side);
		CHECK_EQ(2 * CD_ROOM_OUT_HALF, short_side);
	}
	CHECK_EQ(CITY_PICKUP_BOTTOM, room.floor_z);
}

// Off the pad, facing the panel, walking on: into the panel's zone, and stopped by the podium
static void the_panel_is_the_length_of_the_room_away(void)
{
	cd_room room;
	walker w;
	const walker_controls ahead = {0, 1, 0, 0, 0};
	bool reached = false;

	place(&room);
	CHECK(cd_room_area(&room, &area));
	walker_init_at(&w, cd_room_pad_middle(&room), room.floor_z, room.facing_panel);
	for (int f = 0; f < 600; ++f)
	{
		walker_update(&w, ahead, &area);
		reached |= cd_room_at_panel(&room, walker_position(&w));
		CHECK(!inside(&room.desk, walker_position(&w)));
		CHECK(!inside(&room.podium, walker_position(&w)));
	}
	CHECK(reached);
	CHECK(cd_room_at_panel(&room, walker_position(&w))); // stood against the podium: still at the panel
	CHECK_EQ(room.floor_z, walker_height(&w));
	CHECK(!w.falling);
}

// Every way, for long enough to cross it twice: never out of the room, never falling
static void the_walls_keep_you_in(void)
{
	cd_room room;
	const walker_controls ahead = {0, 1, 0, 0, 0};

	place(&room);
	CHECK(cd_room_area(&room, &area));
	for (int way = 0; way < 8; ++way)
	{
		walker w;

		walker_init_at(&w, cd_room_pad_middle(&room), room.floor_z, way * 0x2000);
		for (int f = 0; f < 600; ++f)
		{
			walker_update(&w, ahead, &area);
			CHECK(inside(&room.floor, walker_position(&w)));
		}
		CHECK_EQ(room.floor_z, walker_height(&w));
		CHECK(!w.falling);
	}
}

/*
 * At the panel you're eased to where you stand (CD_ROOM_STAND): from anywhere in its zone, turned
 * any way, within half a second you're there, square on, the podium's post a walker's reach ahead
 * (nothing solid nearer). It's in the zone: stepping back (B), you walk out of it and back in
 */
static void at_the_panel_you_settle_square_on(void)
{
	cd_room room;

	place(&room);
	CHECK(inside(&room.floor, room.stand));
	CHECK(!inside(&room.desk, room.stand));
	CHECK(cd_room_at_panel(&room, room.stand));
	CHECK(!inside(&room.podium, room.stand));
	for (int corner = 0; corner < 4; ++corner)
		for (int way = 0; way < 8; ++way)
		{
			walker w;
			world_point at;
			int f = 0;

			at.x = (short)((corner & 1) ? room.zone.x_max : room.zone.x_min);
			at.y = (short)((corner & 2) ? room.zone.y_max : room.zone.y_min);
			walker_init_at(&w, at, room.floor_z, way * 0x2000 + 0x123);
			while (!cd_room_settle(&room, &w) && f < 30)
				++f;
			CHECK(f < 30);
			CHECK_EQ(room.stand.x, walker_position(&w).x);
			CHECK_EQ(room.stand.y, walker_position(&w).y);
			CHECK_EQ(room.facing_panel, w.yaw);
		}
	// From there, walking back: out of the zone; then on again: back in it, stopped by the post
	{
		walker w;
		const walker_controls ahead = {0, 1, 0, 0, 0}, back = {0, -1, 0, 0, 0};
		bool left = false, reached = false;

		CHECK(cd_room_area(&room, &area));
		walker_init_at(&w, room.stand, room.floor_z, room.facing_panel);
		for (int f = 0; f < 60; ++f)
		{
			walker_update(&w, back, &area);
			left |= !cd_room_at_panel(&room, walker_position(&w));
		}
		for (int f = 0; f < 120; ++f)
		{
			walker_update(&w, ahead, &area);
			reached |= left && cd_room_at_panel(&room, walker_position(&w));
		}
		CHECK(left);
		CHECK(reached);
	}
}

/*
 * The post's button (the way down) works only faced: stood on the pad looking the panel's way, A
 * doesn't send you down (the user pressed it by accident, 2026-11-28); turned to it, it does. A
 * sixth of the way round faces it (30 degrees either side: on the screen), never from off the pad
 */
static void the_button_works_only_faced(void)
{
	cd_room room;
	world_point middle;
	int faced = 0;

	place(&room);
	middle = cd_room_pad_middle(&room);
	CHECK(!cd_room_facing_button(&room, middle, room.facing_panel));
	CHECK(!cd_room_facing_button(&room, middle, (room.facing_panel + 0x8000) & 0xFFFF)); // the hatch's end: 42 degrees off it
	for (int way = 0; way < 64; ++way)
		faced += cd_room_facing_button(&room, middle, way * 0x400);
	CHECK(faced >= 9 && faced <= 12); // 60 degrees of 360: ~10.7 of 64
	// (where it is, from the pad's middle, turned from facing the panel: cd_room.steps turns that far)
	{
		int first = -1;

		for (int way = 0; way < 64 && first < 0; ++way)
			if (cd_room_facing_button(&room, middle, (room.facing_panel + way * 0x400) & 0xFFFF) &&
				!cd_room_facing_button(&room, middle, (room.facing_panel + (way - 1) * 0x400) & 0xFFFF))
				first = way;
		printf("  the button: faced from %d/64 of a turn (yaw up) from the panel's way, %d/64 wide\n", first, faced);
	}
	for (int way = 0; way < 16; ++way)
		CHECK(!cd_room_facing_button(&room, cd_room_manual_point(&room), way * 0x1000));
	// From each corner of the pad, some way faces it
	for (int corner = 0; corner < 4; ++corner)
	{
		world_point at;
		bool any = false;

		at.x = (short)((corner & 1) ? room.pad.x_max : room.pad.x_min);
		at.y = (short)((corner & 2) ? room.pad.y_max : room.pad.y_min);
		for (int way = 0; way < 16; ++way)
			any |= cd_room_facing_button(&room, at, way * 0x1000);
		CHECK(any);
	}
}

void run_cd_room_tests(void)
{
	RUN(the_button_works_only_faced);
	RUN(the_pad_is_at_the_hatch_s_end);
	RUN(the_panel_is_the_length_of_the_room_away);
	RUN(the_walls_keep_you_in);
	RUN(at_the_panel_you_settle_square_on);
}
