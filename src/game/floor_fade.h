#ifndef __FLOOR_FADE_H__
#define __FLOOR_FADE_H__

/*
 * How strongly to fade each screen row of the floor into the horizon haze.
 * Pure C, unit-tested on the PC; floor_fade_vdp2.c turns the levels into VDP2 line colours.
 *
 * A camera that doesn't roll sees the floor at one distance per screen row. For a camera
 * pitched down by angle a, a row dy pixels below the screen centre looks down at a + atan(dy / focal),
 * so (with tan(a + b) expanded) the floor it shows is
 *     distance = eye_height * (focal - tan(a) * dy) / (tan(a) * focal + dy)
 * For a level camera (a = 0) that's just eye_height * focal / dy: similar triangles.
 * tan(a) is stored x1000 so it all stays integer maths.
 *
 * Far rows bunch up towards the horizon, which is where the floor's grid lines shimmer or
 * merge into moire; fading them hides that and adds depth. Rows above the horizon (sky) get a
 * short glow that matches, so the two blend.
 */

#define FLOOR_FADE_LEVELS 16 // 0 = untouched, FLOOR_FADE_LEVELS - 1 = full haze

typedef struct
{
	int centre_row; // screen row of the projection centre
	int tilt;		// tan(downward pitch) x 1000: 0 for a level camera
	int eye_height; // world units above the floor
	int focal;		// distance to the screen in pixels: (width / 2) / tan(horizontal fov / 2)
	int fade_start; // floor distance where the fade begins
	int fade_end;	// floor distance where it's full
	int glow_rows;	// rows of glow above the horizon (FLOOR_FADE_DARK_SKY: all of them full haze)
} floor_fade_view;

/*
 * glow_rows for a view with no sky: every row above the horizon full haze. Where the floor is all
 * there is (Backup RAM's kept state: one pool of light on black), the sky's half of the floor's
 * screen (RBG0's plane B) would still show above the horizon; fogged to black, it's gone. The
 * haze is a blend that leaves 1/32 of the sky (FLOOR_FADE_RATIO_MAX): its brightest channel, 31,
 * comes out under 1, which is black
 */
#define FLOOR_FADE_DARK_SKY (-1)

// Writes one level per screen row (0..rows - 1) into levels.
void floor_fade_rows(const floor_fade_view *view, unsigned char *levels, int rows);

// VDP2's colour calculation ratio for a level: how much of the fog colour is mixed into the floor,
// in 32nds (0 = none, FLOOR_FADE_RATIO_MAX = all but 1/32 of the floor). See floor_fade_vdp2.c.
#define FLOOR_FADE_RATIO_MAX 31
int floor_fade_ratio(int level);

/*
 * The fog's rows shown with the picture they were built for (floor_fade_vdp2.c). A frame's fog is
 * built while the frame is (the camera's tilt and height then), but VDP1 shows that frame's picture
 * a frame or two later, and later still when a frame runs late. jo applies the floor plane's
 * rotation in the field VDP1 shows its frame (johannes-fetz/joengine#111); the fog has to change
 * in that same field, or for a frame its rows are for a horizon a few rows off, and a band of the
 * far floor shows unfogged under it (the user, 2026-11-15: "the circuit floor clips up" starting
 * to look up). A fixed delay of 2 frames was right only while no frame ran late.
 *
 * So there are FLOOR_FADE_TABLES tables, each with the number of the frame it was built for (jo's
 * frame tag). Built into: one already for this frame, else the oldest that isn't on screen. Shown,
 * at each VBlank where VDP1 shows a new frame: the newest built for that frame or one before it.
 * Three: the one on screen, one for the frame VDP1 is drawing, one for the frame being built.
 * Tags count up and wrap: compared by their difference, as signed.
 */
#define FLOOR_FADE_TABLES 3

typedef struct
{
	unsigned int tag[FLOOR_FADE_TABLES]; // the frame each table was built for
	int built[FLOOR_FADE_TABLES];		 // 0: never built
	int showing;						 // the one on screen (-1: none yet)
} floor_fade_tables;

void floor_fade_tables_init(floor_fade_tables *t);
// The table to build frame `tag`'s fog into (it's marked built for it)
int floor_fade_tables_build(floor_fade_tables *t, unsigned int tag);
// VDP1 shows frame `shown` from this field: the table to show now (-1: none built yet)
int floor_fade_tables_show(floor_fade_tables *t, unsigned int shown);

#endif
