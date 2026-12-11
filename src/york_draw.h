#ifndef __YORK_DRAW_H__
#define __YORK_DRAW_H__

#include <stdbool.h>
#include "game/york.h"
#include "game/boxman.h"
#include "game/fight.h"
#include "game/frustum.h"

/*
 * York on the screen (game/york.h; the user, 2026-12-08: "lets do prototype of the
 * first fight and do the level design and walk about sections. Add the starting effect"):
 *
 *   The title card: black, then YORK typed on in block letters, under it where the town lies on
 *     the disc (its textures' bytes, in hex), black again.
 *   The load-in (the doc's "The town builds itself", after The Matrix Online's): the street comes
 *     in round Jamie, nearest sector first, each face its outline first (cyan, the arena's
 *     light), then its flat colour, then its texture, floors first and roofs last. The rain last.
 *   The street: the sectors that can be seen from Jamie's (york_seen), of them only what's on the
 *     screen and facing the camera (each row of houses, floor and the rest in up to four parts
 *     along it, each tested on its own); textured near Jamie, flat further off, and further into
 *     the dusk's haze the further; three sectors off and more, each sector's lighter copy
 *     (york_far_quads). The sky behind it all a dusk's (york_draw_sky), the rain's low cloud across
 *     it (VDP2's NBG3: cd/YK_SKY.TGA, tools/make_york.py), turning with the camera, blown along.
 *   The far bank's traffic (game/york.h's york_traffic), from where the bridge can be seen: a mesh
 *     of each car's faces, lit where it is, its own lamps lit.
 *   Its people (game/figure.h) in their fighters' colours: only those on the screen, a lighter
 *     body further off.
 *   The litter the wind blows about round him (game/york.h's york_litter): a sprite a scrap,
 *     its kind's picture on a face turned and tumbled as it lies or flies; the rain slanting with
 *     the wind's gusts.
 *   A fight's HUD: each side's Wind in their Grit, the round's counter, the rounds won; in a lock
 *     each side's prompts (the next two smaller) and the lock's counter; the get-up's prompt.
 *
 * The two CPUs share it: the slave poses and draws the people while the master lists the town,
 * then each draws its share of the town (the master the litter and the rain after its own), the
 * shares moved a little each frame for both to finish together.
 *
 * Everything's taken going in and given back on leaving: the bookkeeping (~51 KB from jo_malloc)
 * and the faces near and far (~470 KB: Low Work RAM, where the city was: input.c frees the city
 * first; each face's corners shared with the faces round it) and the textures (two pictures on the disc,
 * cd/YK_TOWN.TGA and YK_TOWNA.TGA, the see-through ones: tools/make_york.py packs them and
 * writes src/york_atlas.h; ~80 KB of VDP1's VRAM), each face's gouraud table with them.
 *
 *     york_draw_take();     // going in: false if it couldn't (no room)
 *     york_draw(&scene, view); // each frame, in the world's matrix (view_push_world_matrix)
 *     york_draw_hud(&scene); // and after it: the title card, the fight's HUD
 *     york_draw_release();  // leaving
 */

// Someone in the street: a box man, where he stands (feet, whole units) and faces (ANGLE, walker.h)
typedef struct
{
	const boxman *man;
	const fight_fighter *who; // his colours
	short x, y, z;
	int yaw;
	bool on;
} york_person;
#define YORK_PEOPLE 3 // Jamie, who waits for him next, the last he beat (left lying)

// What a frame shows: input.c fills it in (foot_york)
typedef struct
{
	int steps;			// since you came in: the title card's, then the load-in's
	world_point centre; // Jamie's feet: the street's detail and the load-in go by his sector
	york_person people[YORK_PEOPLE];
	const fight *fight; // a fight's on: its HUD (JO_NULL walking)
	const york_rain *rain;
	const york_litter *litter; // (the wind's time too: the rain's slant)
	int view_yaw;			   // the camera's heading (ANGLE, walker.h's): the clouds turn with it
	int unload;				   // gone by the phone box: the load-in's steps gone back (york_at_phone)
	bool phone;				   // at its door: its prompt
	int stride;				   // Jamie's step's phase (ANGLE; -1 not walking): a heel landing in a puddle splashes
	int flash;				   // the lightning's light (york_storm_light; 0 none): main.c lights the screen with it
} york_scene;

bool york_draw_take(void);
// view: the camera's frustum (view_frustum), what's off the screen left out; JO_NULL: all of it
void york_draw(const york_scene *s, const frustum *view);
void york_draw_hud(const york_scene *s);
// The dusk sky behind it all (VDP2's back screen, a colour a line), its horizon this many lines
// below the screen's middle (+ down: view_aim_on_screen's, of a level look ahead), and its clouds.
// Each frame; the sky's only sent when it changes. Leaving, put the back colour back
// (jo_set_default_background_color) and hide the clouds' layer (york_draw_clouds_off)
void york_draw_sky(const york_scene *s, int horizon);
// The clouds' layer (NBG3) to show with the town's: JO_NBG3_SCREEN if they're loaded, 0 if not
int york_draw_clouds_screen(void);
// Leaving: the clouds' window off (the layer's hidden with the town's screens)
void york_draw_clouds_off(void);
/*
 * York's fog (the makefile's YORK_FOG; nothing without it): on while York's drawn (main.c, before the
 * slave's handed its share: it takes the fog then), off as you leave. Once at boot, on then off: its
 * gouraud tables taken in VDP1's VRAM before anything else's, never given back (York's own sprites
 * are, each time you leave)
 */
void york_draw_fog(bool on);
void york_draw_release(void);
// For the debug readout (main.c): what the last frame listed to draw (meshes, their faces, the slave
// CPU's share of the faces), and the town's drawing memory, its two blocks: its bookkeeping and its
// faces (their corners, polygons, looks), each where (0: none) and its size in bytes
void york_draw_counts(int *meshes, int *faces, int *slave_faces);
void york_draw_memory(unsigned int *at, int *bytes, unsigned int *faces_at, int *faces_bytes);
// VDP1's texture memory free before the town took any (bytes: the debug readout's)
unsigned int york_draw_vram_before(void);

#endif
