#ifndef __CD_ROOM_H__
#define __CD_ROOM_H__

#include <stdbool.h>
#include "world.h"
#include "walker.h"

/*
 * The CD block's control room (docs/CD_BLOCK.md): inside the laser's pickup, hung under the disc
 * over the CD block's hub (game/city.h). The hub's lift comes up through a hatch at one end; the
 * laser's control panel runs along the other, with its window towards the disc's middle. Pure C:
 * where its parts are, and what the walker stands on in it (tests/test_cd_room.c). Drawn by
 * level.c (level_cd_room_draw); entered and left by input.c, with the lift (game/lift.h).
 *
 * Its measures are the hub's own (city_hub_point): `out` and `across` from the middle of the hub's
 * roof, where the lift's pad is. The room runs along `across`, from the hatch's end (+) to the
 * panel's (-): the disc's middle is that way (CITY_DISC_OFFSET is negative). A rectangle, 500 by
 * 900, the pad 250 from the hatch's end wall:
 *
 *       across -650   -560 -480                                   0          +250
 *          |  desk  | panel |            the floor               | pad |       |
 *          |        | zone  |                                    |     |       |
 *          panel's end                                                hatch's end
 *
 * The floor's the pickup's underside (CITY_PICKUP_BOTTOM), the ceiling its top (CITY_PICKUP_TOP):
 * 350 up, an 8 m hall for a 1.75 m figure. Bold and bare, as the city.
 */

#define CD_ROOM_OUT_HALF 250	  // its width, either side of the pad's middle line
#define CD_ROOM_HATCH_END 250	  // across: the end wall behind the pad
#define CD_ROOM_PANEL_END (-650)  // across: the end wall the panel's against
#define CD_ROOM_DESK_DEPTH 90	  // the panel's desk, out from its wall
#define CD_ROOM_DESK_HEIGHT 45	  // its top, over the floor: about a metre
#define CD_ROOM_DESK_BLOCK 200	  // how tall it is to the walker: more than a run's climb (WALKER_CLIMB), so
								  // it's a desk, not a ledge to vault onto
/*
 * The panel's zone: walked into, you're at the panel. Since the podium (2026-11-28: game/podium.h)
 * it's round where you stand at it, from just ahead of that spot (you can't get nearer: the post) to
 * CD_ROOM_ZONE_BACK behind it. Stepping back from the panel (B) leaves you in it: walk out of it and
 * back to be at the panel again (input.c's panel_armed)
 */
#define CD_ROOM_ZONE_BACK 40
#define CD_ROOM_ZONE_HALF 60	  // its width either side of the middle line
#define CD_ROOM_WALL 40			  // the walls' thickness, to the walker (only their insides are drawn)
/*
 * Where you stand at the panel: this far back from the desk's front, square on to the middle. The
 * end wall's 500 wide; the view on foot shows a width of ~1.7 times the distance (measured: from
 * 260 away the 320 wide window took 230 of 320 pixels), so the whole wall fits from ~300. From
 * here it's 330 (the desk's 90 and this): the panel's two sides and the window between, a margin
 * either side, and the desk's top below them
 */
#define CD_ROOM_STAND 240

// The room, placed: world rectangles (the corridor's side and place decide which way the hub's
// measures run) and the heights
typedef struct
{
	world_rect floor;	   // all of it, wall to wall
	world_rect desk;	   // the panel's desk, along the panel's end
	world_rect podium;	   // the podium's post, in front of where you stand (game/podium.h): solid
	world_rect zone;	   // in front of the desk: at the panel
	world_rect pad;		   // the lift's pad, in the floor by the hatch's end
	int floor_z, ceiling_z;
	int facing_panel;	   // the walker's yaw (ANGLE) that faces the panel, square on
	world_point stand;	   // where you stand at the panel (CD_ROOM_STAND)
	short side, wall, middle; // the corridor it's placed by: for city_hub_point, to draw it (level.c)
} cd_room;

// Where the room is, for a corridor behind `side`'s wall, `wall` from the arena's middle, whose
// middle line is `middle` across (as city_hub_point)
void cd_room_place(cd_room *room, int side, int wall, int middle);

// What the walker stands on and walks into up there, in place of the city: the floor, the four
// walls, the desk. Returns false if the area had no room for them (it's cleared first)
bool cd_room_area(const cd_room *room, walker_area *area);

// The pad's middle: where you stand coming up
world_point cd_room_pad_middle(const cd_room *room);

/*
 * The manual's clipboard (game/cd_manual.h), lying on the floor: on the way from the pad to the
 * panel, to the left of the straight line (you walk past it, not over it), 150 from the pad's
 * middle towards the panel. In the room's measures (out, across: as the pad's)
 */
#define CD_ROOM_MANUAL_OUT (-70)
#define CD_ROOM_MANUAL_ACROSS (-150)
world_point cd_room_manual_point(const cd_room *room);

/*
 * The post by the pad, its button on top: the way back down. In the room's measures (out, across:
 * as the pad's), its middle, and the half of its side
 */
#define CD_ROOM_POST_OUT 110
#define CD_ROOM_POST_ACROSS 120
#define CD_ROOM_POST_HALF 10

/*
 * Whether you can press the post's button: stood on the pad, and facing it, within 30 degrees of
 * straight at it (on the screen) (`yaw`: the walker's, the way your body faces). Pressing it without looking at it
 * sent you down by accident (the user, 2026-11-28): as the clipboard is taken (cd_manual_in_reach),
 * you turn to it first, and it pulses only then (no prompts: its pulse says "press me")
 */
bool cd_room_facing_button(const cd_room *room, world_point you, int yaw);

// Whether a point's on the lift's pad, and whether it's in the panel's zone
bool cd_room_on_pad(const cd_room *room, world_point p);
bool cd_room_at_panel(const cd_room *room, world_point p);

/*
 * At the panel, each frame: the walker eased a share of the way to the standing spot and to facing
 * the panel square on (a quarter of the way a frame: there within half a second), its speeds
 * stopped. Returns true once it's there. Shifts only
 */
bool cd_room_settle(const cd_room *room, walker *w);

#endif
