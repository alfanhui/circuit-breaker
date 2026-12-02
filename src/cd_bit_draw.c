/* Compiled for size: bit decides once a word and draws 8 corners, never a hot path, and the program
 * is near its limit (bit first took 4.4 KB at -O2, leaving 1.4) */
#ifdef __GNUC__ // (GCC's: the PC tests' MSVC doesn't know it)
#pragma GCC optimize("Os")
#endif

#include <jo/jo.h>
#include "cd_bit_draw.h"
#include "slave_draw.h"
#include "utils/fastmath.h" // ASR
#include "level.h"			// level_camera: where it is, by your view

/*
 * Bit's body (game/cd_bit.h): one small model, 8 corners and 6 faces, like a die. Its corners are
 * moved each frame between three shapes, its resting one and one for each answer, by how far it's
 * morphed (cd_bit.morph, 0 to 256): each corner rest + (shape - rest) x morph / 256. So it changes
 * shape smoothly and quickly as it talks, and it's the one model all the while (one mesh: AGENTS.md).
 *
 * The shapes (the game's own; the idea, a yes / no with a body, from Tron):
 *   - resting: a cube, a little taller than wide, turning slowly: a data crystal;
 *   - yes: drawn up tall, its top pinched to a point over a narrow waist: it stands up, an arrow
 *     pointing up, the panel's "on" green;
 *   - no: squashed flat and wide, a slab, shaking side to side, the cursor's hot orange-red.
 *
 * Measures in world units (a unit ~2.3 cm), its own space: x, y across, z up, its middle at 0;
 * drawn at half these (CD_BIT_HALF_SIZE): it's by your shoulder, close, so small is enough
 */

#define CD_BIT_CORNERS 8
#define CD_BIT_FACES 6
#define CD_BIT_HALF_SIZE 1 // a shift: its corners at half the tables' measures

// The corners, top four then bottom four, round the same way: (x, y, z) for each shape
static const signed char rest_shape[CD_BIT_CORNERS][3] = {
	{-10, -10, 13}, {10, -10, 13}, {10, 10, 13}, {-10, 10, 13},
	{-10, -10, -13}, {10, -10, -13}, {10, 10, -13}, {-10, 10, -13}};
static const signed char yes_shape[CD_BIT_CORNERS][3] = {
	{-2, -2, 30}, {2, -2, 30}, {2, 2, 30}, {-2, 2, 30},
	{-7, -7, -14}, {7, -7, -14}, {7, 7, -14}, {-7, 7, -14}};
static const signed char no_shape[CD_BIT_CORNERS][3] = {
	{-20, -20, 4}, {20, -20, 4}, {20, 20, 4}, {-20, 20, 4},
	{-17, -17, -4}, {17, -17, -4}, {17, 17, -4}, {-17, 17, -4}};

// The faces: top, bottom, and the four sides
static const unsigned char faces[CD_BIT_FACES][4] = {{0, 1, 2, 3}, {7, 6, 5, 4}, {0, 4, 5, 1},
													 {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}};

// Two tones a shape, the faces alternating: a faceted, glassy look with no lighting
#define BIT_REST_A JO_COLOR_RGB(150, 230, 255)
#define BIT_REST_B JO_COLOR_RGB(60, 120, 200)
#define BIT_YES_A JO_COLOR_RGB(150, 255, 170)
#define BIT_YES_B JO_COLOR_RGB(40, 190, 90)
#define BIT_NO_A JO_COLOR_RGB(255, 140, 60)
#define BIT_NO_B JO_COLOR_RGB(200, 40, 20)

static jo_pos3D_fixed points[CD_BIT_CORNERS];
static jo_3d_polygon polygons[CD_BIT_FACES];
static jo_3d_polygon_attribute attributes[CD_BIT_FACES];
static jo_3d_mesh model;

void cd_bit_draw_init(void)
{
	for (int f = 0; f < CD_BIT_FACES; ++f)
	{
		jo_3d_polygon *q = &polygons[f];
		jo_3d_polygon_attribute *a = &attributes[f];

		q->normal.x = JO_FIXED_0; // unlit
		q->normal.y = JO_FIXED_0;
		q->normal.z = JO_FIXED_1;
		for (int k = 0; k < 4; ++k)
			q->vertices[k] = faces[f][k];
		// Both sides drawn: its shapes change, and a face's way round with them (6 faces: little cost)
		a->plane = JO_3D_DUAL_PLANE;
		// A plain polygon: JO_VDP1_POLYGON's bits in the sort, the draw mode and the direction, as
		// drone_draw.c's polygon() (without them jo took the faces for something else: nothing showed)
		a->sort = JO_3D_SORT_CENTER | ((JO_VDP1_POLYGON >> 16) & 0x1c) | JO_3D_NO_OPTION;
		a->texture_id = JO_3D_NO_TEXTURE;
		a->draw_mode = (unsigned short)((JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((JO_VDP1_POLYGON >> 24) & 0xc0));
		a->color = BIT_REST_A;
		a->gouraud_table = 0;
		a->direction = (unsigned short)(JO_VDP1_POLYGON & 0x3f);
	}
	model.data.points = points;
	model.data.polygons = polygons;
	model.data.attributes = attributes;
	model.data.point_count = CD_BIT_CORNERS;
	model.data.polygon_count = CD_BIT_FACES;
}

/*
 * Where it's drawn, in the world, and whether that's been set since it was switched on. It follows
 * its place in your view (cd_bit.h) a quarter of the way each frame: turning, it lags a frame or
 * three behind and swings back in, a body with a little weight, not a sticker on the screen
 */
static int at_x, at_y, at_z;
static bool placed = false;

void cd_bit_draw(const cd_bit *b)
{
	// The bob: up and down 3, round every 64 frames, a triangle wave (no sine), as the drone's
	static const signed char bob[8] = {0, 1, 2, 3, 3, 2, 1, 0};
	const signed char(*shape)[3] = b->shape == CD_BIT_YES ? yes_shape : b->shape == CD_BIT_NO ? no_shape : rest_shape;
	const int m = b->morph;
	const frustum *v = level_camera();
	int shake = 0, x, up, out, to_x, to_y, to_z;
	jo_color a, c;
	jo_angle turn;

	if (!b->on)
	{
		placed = false;
		return;
	}
	// Its corners: rest + (shape - rest) x morph / 256 (ASR: a signed shift, cheap: fastmath.h), halved
	for (int k = 0; k < CD_BIT_CORNERS; ++k)
	{
		points[k].x = jo_int2fixed(rest_shape[k][0] + ASR((shape[k][0] - rest_shape[k][0]) * m, 8)) >> CD_BIT_HALF_SIZE;
		points[k].y = jo_int2fixed(rest_shape[k][1] + ASR((shape[k][1] - rest_shape[k][1]) * m, 8)) >> CD_BIT_HALF_SIZE;
		points[k].z = jo_int2fixed(rest_shape[k][2] + ASR((shape[k][2] - rest_shape[k][2]) * m, 8)) >> CD_BIT_HALF_SIZE;
	}
	// Its colours: the answer's once it's more than half way into its shape (it morphs in a few frames)
	if (m > 128 && b->shape == CD_BIT_YES)
		a = BIT_YES_A, c = BIT_YES_B;
	else if (m > 128 && b->shape == CD_BIT_NO)
		a = BIT_NO_A, c = BIT_NO_B;
	else
		a = BIT_REST_A, c = BIT_REST_B;
	for (int f = 0; f < CD_BIT_FACES; ++f)
		attributes[f].color = (f & 1) ? c : a;
	// A no shakes side to side as it's said (4 frames a way); a yes bobs up instead (its shape)
	if (b->shape == CD_BIT_NO && m > 64)
		shake = (b->phase & 4) ? 3 : -3;
	/*
	 * Its place in your view to the world's: the camera's eye, plus `x` along its right, `up` along its
	 * up and `out` along its forward (the directions x1024: so the sum's shifted down 10)
	 */
	x = ASR(b->x, 8) + shake;
	up = ASR(b->up, 8) + bob[(b->phase >> 3) & 7];
	out = ASR(b->out, 8);
	to_x = v->eye.x + ASR(x * v->right[0] + up * v->up[0] + out * v->forward[0], 10);
	to_y = v->eye.y + ASR(x * v->right[1] + up * v->up[1] + out * v->forward[1], 10);
	to_z = v->eye.z + ASR(x * v->right[2] + up * v->up[2] + out * v->forward[2], 10);
	if (!placed)
	{
		at_x = to_x, at_y = to_y, at_z = to_z;
		placed = true;
	}
	at_x += ASR(to_x - at_x, 2);
	at_y += ASR(to_y - at_y, 2);
	at_z += ASR(to_z - at_z, 2);
	// Turning slowly when quiet, quickly as it talks
	turn = (jo_angle)(b->phase * (b->talking ? 0x900 : 0x200));
	slave_draw_mesh_placed_here(&model, at_x, at_y, at_z, turn);
}
