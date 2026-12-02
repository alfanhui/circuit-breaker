#include "cd_room.h"
#include "city.h" // city_hub_point, CITY_PICKUP_BOTTOM, CITY_PICKUP_TOP, CITY_LIFT_PAD
#include "../utils/fastmath.h" // ASR: a signed shift without libgcc's routine
#include "podium.h"			   // the podium's sizes

// A rectangle given in the hub's measures (two corners, out and across), as a world one: the
// corridor's side turns the hub's measures by quarter turns, so it stays square to the axes
static world_rect hub_rect(int side, int wall, int middle, int out0, int across0, int out1, int across1)
{
	const world_point a = city_hub_point(side, wall, middle, out0, across0);
	const world_point b = city_hub_point(side, wall, middle, out1, across1);
	world_rect r;

	r.x_min = a.x < b.x ? a.x : b.x;
	r.x_max = a.x < b.x ? b.x : a.x;
	r.y_min = a.y < b.y ? a.y : b.y;
	r.y_max = a.y < b.y ? b.y : a.y;
	return r;
}

void cd_room_place(cd_room *room, int side, int wall, int middle)
{
	const int desk_front = CD_ROOM_PANEL_END + CD_ROOM_DESK_DEPTH;

	room->floor = hub_rect(side, wall, middle, -CD_ROOM_OUT_HALF, CD_ROOM_PANEL_END, CD_ROOM_OUT_HALF, CD_ROOM_HATCH_END);
	room->desk = hub_rect(side, wall, middle, -CD_ROOM_OUT_HALF, CD_ROOM_PANEL_END, CD_ROOM_OUT_HALF, desk_front);
	const int stand = desk_front + CD_ROOM_STAND; // across: where you stand at the podium

	room->podium = hub_rect(side, wall, middle, -PODIUM_POST_HALF, stand - PODIUM_POST_FAR, PODIUM_POST_HALF,
							stand - PODIUM_POST_NEAR);
	room->zone = hub_rect(side, wall, middle, -CD_ROOM_ZONE_HALF, stand - 10, CD_ROOM_ZONE_HALF, stand + CD_ROOM_ZONE_BACK);
	room->pad = hub_rect(side, wall, middle, -CITY_LIFT_PAD, -CITY_LIFT_PAD, CITY_LIFT_PAD, CITY_LIFT_PAD);
	room->side = (short)side;
	room->wall = (short)wall;
	room->middle = (short)middle;
	room->floor_z = CITY_PICKUP_BOTTOM;
	room->stand = city_hub_point(side, wall, middle, 0, stand);
	room->ceiling_z = CITY_PICKUP_TOP;
	/*
	 * Facing the panel: towards -across. The walker's yaw is 0 facing north (-y), a quarter turn
	 * facing east (-x), half facing south (+y), three quarters west (+x) (walker.h). Which of
	 * those -across is depends on the corridor's side: read off two points, not worked out per side
	 */
	{
		const world_point here = city_hub_point(side, wall, middle, 0, 0);
		const world_point ahead = city_hub_point(side, wall, middle, 0, -100);

		room->facing_panel = ahead.y < here.y ? 0 : ahead.x < here.x ? 0x4000 : ahead.y > here.y ? 0x8000 : 0xC000;
	}
}

bool cd_room_area(const cd_room *room, walker_area *area)
{
	const world_rect *f = &room->floor;
	const int top = room->ceiling_z;

	walker_area_clear(area);
	// The floor first: a roof at the pickup's underside, nothing under it (a fall from its edge
	// would be into the city, but the walls are all round)
	return walker_area_add_roof(area, f->x_min, f->y_min, f->x_max, f->y_max, room->floor_z) &&
		   // The walls, outside the floor, up to the ceiling: blocked, not climbed
		   walker_area_add_roof(area, f->x_min - CD_ROOM_WALL, f->y_min - CD_ROOM_WALL, f->x_min, f->y_max + CD_ROOM_WALL, top) &&
		   walker_area_add_roof(area, f->x_max, f->y_min - CD_ROOM_WALL, f->x_max + CD_ROOM_WALL, f->y_max + CD_ROOM_WALL, top) &&
		   walker_area_add_roof(area, f->x_min, f->y_min - CD_ROOM_WALL, f->x_max, f->y_min, top) &&
		   walker_area_add_roof(area, f->x_min, f->y_max, f->x_max, f->y_max + CD_ROOM_WALL, top) &&
		   // The desk: taller to the walker than it looks, so a run doesn't vault onto it
		   walker_area_add_roof(area, room->desk.x_min, room->desk.y_min, room->desk.x_max, room->desk.y_max,
								room->floor_z + CD_ROOM_DESK_BLOCK) &&
		   // The podium's post: the same (it's a lectern, not a step)
		   walker_area_add_roof(area, room->podium.x_min, room->podium.y_min, room->podium.x_max, room->podium.y_max,
								room->floor_z + CD_ROOM_DESK_BLOCK);
}

static bool in_rect(const world_rect *r, world_point p)
{
	return p.x >= r->x_min && p.x <= r->x_max && p.y >= r->y_min && p.y <= r->y_max;
}

world_point cd_room_manual_point(const cd_room *room)
{
	return city_hub_point(room->side, room->wall, room->middle, CD_ROOM_MANUAL_OUT, CD_ROOM_MANUAL_ACROSS);
}

world_point cd_room_pad_middle(const cd_room *room)
{
	world_point p;

	p.x = (short)((room->pad.x_min + room->pad.x_max) >> 1);
	p.y = (short)((room->pad.y_min + room->pad.y_max) >> 1);
	return p;
}

bool cd_room_on_pad(const cd_room *room, world_point p)
{
	return in_rect(&room->pad, p);
}

bool cd_room_facing_button(const cd_room *room, world_point you, int yaw)
{
	const world_point it = city_hub_point(room->side, room->wall, room->middle, CD_ROOM_POST_OUT, CD_ROOM_POST_ACROSS);
	const int dx = it.x - you.x, dy = it.y - you.y;
	// The way you face, x1024 (walker.h), cut to x64 so the squares below fit an int
	const int fx = ASR(-walker_sin(yaw), 4), fy = ASR(-walker_cos(yaw), 4);
	const int along = dx * fx + dy * fy; // how far ahead it is, x64

	if (!cd_room_on_pad(room, you))
		return false;
	/*
	 * Within 30 degrees of ahead, on the screen (its edges are ~35 degrees either side; at 60 the
	 * button worked with the post out of view: cd_room.steps): along / distance >= cos 30, so
	 * (squaring, both sides positive) along^2 >= 3/4 distance^2 x 64^2, as 4 along^2 >= 3 distance^2
	 * x 64^2. From the pad's far corner it's ~250 away: 3 x (250 x 64)^2 ~ 770 million, under an
	 * int's 2.1 billion. No division, no square root
	 */
	return along > 0 && 4 * along * along >= 3 * (dx * dx + dy * dy) * 64 * 64;
}

bool cd_room_at_panel(const cd_room *room, world_point p)
{
	return in_rect(&room->zone, p);
}

// A share of the way from now to wanted (x256 positions, or angles): a quarter, but at least
// a frame (or the quarters would never get there), and the rest once it's nearer than that
static int closer(int now, int wanted, int least)
{
	const int gap = wanted - now;
	const int step = ASR(gap, 2);

	if (gap <= least && gap >= -least)
		return wanted;
	return now + (step > least ? step : step < -least ? step : gap > 0 ? least : -least);
}

bool cd_room_settle(const cd_room *room, walker *w)
{
	const int x = room->stand.x << WALKER_SUB_SHIFT, y = room->stand.y << WALKER_SUB_SHIFT;
	// The turn the short way round: the gap as a signed 16-bit angle
	const int turn = (short)(room->facing_panel - w->yaw);

	w->x = closer(w->x, x, 2 << WALKER_SUB_SHIFT); // 2 units a frame at least
	w->y = closer(w->y, y, 2 << WALKER_SUB_SHIFT);
	w->yaw = (w->yaw + closer(0, turn, 0x100)) & 0xFFFF; // 1.4 degrees a frame at least
	w->forward = 0;
	w->side = 0;
	w->turn_speed = 0;
	return w->x == x && w->y == y && w->yaw == room->facing_panel;
}
