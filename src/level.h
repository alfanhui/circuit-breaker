#ifndef __LEVEL_H__
#define __LEVEL_H__

#include <jo/jo.h>
#include "utils/3d.h"
#include "game/world.h"
#include "game/wall_clip.h"
#include "game/wall_flicker.h"
#include "game/corridor.h"
#include "game/body.h"
#include "game/frustum.h"
#include "game/drone.h" // drone_box
#include "game/cd_room.h" // the CD block's control room
#include "game/tube_light.h" // its strip lights
#include "game/cd_panel.h"	 // its control panel
#include "game/cd_window.h"	 // and its window and readout
#include "game/cd_manual.h"	 // and the manual on its floor

void load_arena_textures(void);
// The hole behind you closed by a dark pane (add_breach_pane): from the hidden load at the breach
// (input.c) on. (It was the broken glass's four textures till 2026-11-29)
void level_breach_close(void);
void init_arena_walls(void);

// Call inside view_push_world_matrix(). Draws the wall pieces inside view (see view_cull.h),
// grouped into longer pieces with distance from eye (arena.h).
// camera: the 1st person camera, to keep wall corners in front of it (wall_clip.h); NULL otherwise.
// cutaway: iso view, where the walls between the camera and the cycle are drawn low.
// rise: how far the walls have risen out of the floor, 0 to 256 (full height): they rise as the
// camera comes down into the arena (game/arrival_flight.h)
// flicker: the round's glitching section of wall (game/wall_flicker.h), or NULL for none
// passage: the corridor behind it (game/corridor.h), its walls drawn once it's open; or NULL
void draw_arena_walls(const world_rect *view, const world_point *eye, const wall_clip_camera *camera, bool cutaway,
					  int rise, const wall_flicker *flicker, const corridor *passage);

// Once a frame, before the corridor's floor and boxes: this frame's view on foot (view_frustum),
// with the corridor's doorway onto the city added to it as planes (level.c: grey_portal).
// free_camera: the debug camera (no cuts: everything's drawn)
void level_view_begin(const corridor *passage, bool free_camera);
// That view (after level_view_begin): its eye and its directions, for what's placed by the camera
// (bit, by your shoulder: cd_bit_draw.c)
const frustum *level_camera(void);
/*
 * SG-9: straight after level_view_begin, before anything of the world's drawn. If a box's side near
 * you covers the whole screen (game/screen_wall.h), jo leaves out every polygon further than it
 * (jo_3d_set_depth_limit); otherwise no limit. Put back to none (-1) once the world's drawn, before
 * the mirror and the HUD (main.c)
 */
void level_screen_wall_limit(void);
// Its depth this frame, world units (-1: no wall covers the screen): the debug line's sw
extern int level_screen_wall;

/*
 * The mirror over the hole you broke through (level.c has how). After the frame's corridor is
 * drawn (and the slave's finished with its meshes), in the world's matrix:
 *     if (level_mirror_begin(passage, clip, &mirrored))
 *     {
 *         push the matrix; level_mirror_matrix();
 *         level_mirror_draw(passage, &mirrored);
 *         level_body_draw(false); // you, in the glass
 *         pop the matrix; level_mirror_end(passage, clip);
 *     }
 * level_mirror_begin returns false when the glass isn't in view from inside the corridor.
 * level_mirror_end puts the view back, then draws the glass's streaks of light over it all
 */
bool level_mirror_begin(const corridor *passage, const wall_clip_camera *camera, wall_clip_camera *mirrored);
void level_mirror_matrix(void);
void level_mirror_draw(const corridor *passage, const wall_clip_camera *mirrored);
void level_mirror_end(const corridor *passage, const wall_clip_camera *camera);

/*
 * You (game/body.h), drawn from the same joints both times: from your own eyes and in the mirror.
 * Once a frame, after level_view_begin: level_body_set poses the body (state's eye is filled in
 * here: the camera's height above your feet) and places it in the world, facing yaw (the walker's),
 * feet at that height; or level_body_clear when there's no body (on the cycle). Then
 * level_body_draw(true) in the world's matrix (no head: you're in it), and (false) in the mirror's
 */
void level_body_set(body *b, body_state *state, int yaw, int feet);
void level_body_clear(void);
/*
 * Off the data bus (game/landing.h), before level_body_set each frame (and 0, 0, 256, false
 * otherwise): the body's eye ahead of the camera's by (ahead_x, ahead_y) whole units, its head
 * drawn (the camera's behind it), at a glow from 0 (not drawn) to 256 (as it is)
 */
void level_body_arrival(int ahead_x, int ahead_y, int glow, bool head);
void level_body_draw(bool own_eyes);

// Call inside view_push_world_matrix(), after the floor and before the walls: the corridor's
// floor of dark glass hexagons (game/corridor.h), once it's open
// camera: the 1st person camera (wall_clip.h), to cut only the tiles near it; NULL cuts them all
void draw_corridor_floor(const corridor *passage, const wall_clip_camera *camera);
// Straight after it: the grey boxes (corridor.h) and the city's towers (city.h), sides and tops,
// each face cut to the view in 3D (game/frustum.h). camera: unused (level_view_begin's view)
void draw_corridor_boxes(const corridor *passage, const wall_clip_camera *camera);

// Call inside view_push_world_matrix(), with the walls. The raised ground round the arena
// (game/surround.h), level with the walls' tops and rising with them (rise, as above); in the
// iso cutaway, as low as the near walls' base behind them. Only drawn where the camera's above it
void draw_arena_surround(int rise, bool cutaway);

/*
 * What stands in the sky and on the horizon (level.c has how): the landmarks, one for every place
 * in the story (game/landmarks.h), and the CD block's disc over the city with the drive's works
 * under it and the lift's beam up to them (game/city.h).
 * side, wall, middle: the corridor's wall, how far it is from the arena's middle, and its middle
 * line across (input.h, foot_cd_hub: known before the corridor's open). frame: counts up, for
 * what moves. place: where you are (PLACE_...): that place's own landmark isn't drawn. in_lift:
 * the lift has you, so its beam's left out (you're in it).
 * Only in the views that look out (1st person, on the cycle or on foot); between
 * slave_draw_begin and slave_draw_end, in the world's matrix
 */
// extras: the landmarks and the A-bus too (false: the draw budget's left them out). The skyline and
// the CD block's disc are always drawn
void level_sky_draw(int side, int wall, int middle, unsigned int frame, int place, bool in_lift, bool extras);
// Whether the CD block's disc is mended (its puzzle solved): till then three of its sectors flash red
void level_cd_mended(bool mended);

// You were moved by (dx, dy) in one frame (a round's layout rising, the loop slid to the middle):
// the sky goes with you, so it doesn't jump, and eases back (game/sky_slide.h)
void level_sky_slide(int dx, int dy);

// Whether you're on foot out past the corridor's doorway, in the city (as of the frame last
// drawn): the floor's the circuit board there (main.c), and the towers stand on it
bool level_in_city(void);

// The CD block's control room (game/cd_room.h), drawn in place of the city once you're up its lift
// pad_z: the lift's pad's height now (at the floor once it's up; under it, rising, in its shaft);
// light: each strip light's level this frame (game/tube_light.h: TUBE_LIGHT_TUBES of them)
// panel: its control panel (game/cd_panel.h), JO_NULL before you've first been up; cursor: you're
// stood at it, so its cursor's shown
// button: the post's button by the pad, 0 lit, 1 pulsing (you're stood on the pad: A sends the lift
// down), 2 flickering (the city's being loaded: the lift goes once it is)
// window: what the panel's window and readout show (game/cd_window.h), JO_NULL with panel
// manual: the manual's clipboard on the floor (game/cd_manual.h), 0 not there (you're holding it),
// 1 lying, 2 lying in your reach (its clip pulses: A picks it up)
void level_cd_room_draw(const cd_room *room, int pad_z, const unsigned char *light, const cd_panel *panel, bool cursor,
						int button, const cd_window *window, int manual);

// The manual held up to read (game/cd_manual.h): its page over the view, a texel a pixel. Every
// frame (JO_NULL, or not held: nothing, and its sprite's given back). Its page's picture is drawn
// when it's picked up and at each turn, a sprite of its own only while it's held
void level_cd_manual_draw(const cd_manual *manual);

// The tubes' glow, a halo round each on VDP2 (jo's glow.h): after level_cd_room_draw, with the
// world's matrix still current. light as level_cd_room_draw's. It hides the rotating floor while
// it's on: level_cd_room_glows_off every frame you're not up there
void level_cd_room_glows(const cd_room *room, const unsigned char *light);
void level_cd_room_glows_off(void);
// Builds the glows' cells in VDP2's memory, once (a frame's work): at a load, not as you arrive
void level_cd_room_glows_prepare(void);

/*
 * The CD block room's memory, and the city's (docs/CD_BLOCK.md): up there the city's drawing memory
 * is freed (corridor_meshes_release, scene_memory.h) and the room takes a block of its own; going
 * down the room's is given back and the city's loaded again, a step a frame (level_city_load_step:
 * true once it's all there). Freed before taken, both ways, and taken first fit: each goes into the
 * hole the other left, so the city's blocks go back where they were
 */
void level_cd_room_memory_take(void);
void level_cd_room_memory_release(void);
bool level_city_load_step(const corridor *passage);

// Where they are now and how big (the debug line: that the city goes back where it was)
typedef struct
{
	const void *city, *city_slave, *room; // JO_NULL: not held
	int city_bytes, room_bytes;
} level_memory;
void level_memory_report(level_memory *r);

/*
 * A watchdog drone's beam (drone_draw.c, game/drone.h): a square pyramid, the sides that face the
 * eye drawn see-through (VDP1's mesh: a screen door) in `sheet`, every edge a solid line of `edge`.
 * Cut to this frame's view; in the world's matrix, on foot
 */
void level_beam_draw(const drone_beam *beam, jo_color sheet, jo_color edge);

/*
 * The roofs the drone's scan line lights this frame (game/drone.h, drone_scan_lit), coloured as
 * they're drawn: set before the city's drawn (drone_draw_prepare). Each a lit part of one roof
 */
void level_scan_set(const drone_box *lit, int count, jo_color colour);

// The fog level at a point on the floor (object_fog_level), never past the cap the far city's
// drawn at from up high (level.c, LEVEL_FOG_CAP): a watchdog's fogged by it as the roofs under it
// are. 0 while the fog's off
int level_fog_capped(int x, int y);

// Whether a box (its middle, half its size each way) could be seen this frame: in the view, and in
// the city not behind a nearer, taller tower. After the city's drawn (its skyline's built then)
bool level_box_seen(frustum_point centre, frustum_point half);

// How far (x, y) is from this frame's eye along the floor, no less (the longer way plus half the
// shorter: up to 12% over, no square root). For a model's lighter version far off
int level_reach(int x, int y);

#endif
