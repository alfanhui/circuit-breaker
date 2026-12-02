#include <jo/jo.h>
#include "kept_draw.h"
#include "slave_draw.h" // his model, drawn by the second CPU
#include "view.h"	   // VIEW_WORLD_SCALE

/*
 * Zhou Xuefeng: a model with a skeleton (jo's "BONE", "ANIM" and "SKIN" chunks: model_format.md).
 * Each frame jo works out his pose at the time (the keys either side of it, interpolated) and draws
 * every part where its bone puts it, the points by the joints following both bones. His materials
 * are lit (jo_light 1 in the MTL), each corner by its own normal: SGL lights him from the light's
 * direction (jo_3d_light) as he turns in it
 */
#define ZHOU_FILE "ZHOU.JOM"
static jo_3d_model *zhou = JO_NULL;
#ifndef ZHOU_ANIMATION
# define ZHOU_ANIMATION "form" // (the makefile says which: ZHOU_ANIMATION)
#endif
static int zhou_form = -1;
static int zhou_form_ticks = 0; // its length (fields)
static int zhou_form_start = 0; // the field the form last started again at

/*
 * The light: one lamp, high over him, a little behind him as you first see him (north: -y), so he
 * comes out of the dark as a figure lit from above and behind, his front in shadow. The direction
 * the light goes (down, and toward the south), in the world's axes (z up), 16.16: jo_3d_light_fixed.
 * Called in the world's matrix: jo carries it into the camera's space (3d.c, __jo_3d_light), so it
 * stays put in the world as you walk round him. That matrix shrinks the world to a quarter
 * (view.c, VIEW_WORLD_SCALE), the light's direction with it: given 1 long it came out a quarter as
 * strong, and he was drawn nearly flat (kept_form.steps, 2026-11-30). So it's given VIEW_WORLD_SCALE
 * long, and comes out 1. jo lights each polygon by its normal: facing the light, each colour's
 * channel up to 15 brighter; facing away, down to 16 darker (3d.c, jo_3d_apply_light)
 */
#define LIGHT_X JO_FLOAT_TO_FIXED(0.0f)
#define LIGHT_Y JO_FLOAT_TO_FIXED(0.70f * VIEW_WORLD_SCALE) // (45 degrees down: his front well in shadow,
#define LIGHT_Z JO_FLOAT_TO_FIXED(-0.71f * VIEW_WORLD_SCALE) // his shoulders, head and arms' tops lit)

/*
 * The floor: only what his light falls on. A round pool of it under him on the wet stone, fading
 * to black, and nothing past it: he's alone in the dark, as a memory is (the first floor, square
 * tiles lit by their corners, came out in zigzag bands, VDP1's gouraud across each square, and
 * read as a lit room: kept_form.steps, 2026-11-30). POOL_SIDES spokes, POOL_RINGS rings out from
 * his feet; the middle a fan of triangles (quads with their last corner twice). Its light is in
 * the corners' gouraud: the stone's colour, + 12 at the middle down to - 16 (black) at the edge,
 * so VDP1 blends it smoothly round and out. Built once, when you go in
 */
#define POOL_SIDES 16
#define POOL_RINGS 3
#define POOL_POINTS (1 + POOL_SIDES * POOL_RINGS)
#define POOL_QUADS (POOL_SIDES * POOL_RINGS)
static const short pool_radius[POOL_RINGS] = {KEPT_LIGHT_RADIUS - 14, 2 * KEPT_LIGHT_RADIUS, 3 * KEPT_LIGHT_RADIUS};
static const unsigned char pool_light[1 + POOL_RINGS] = {16 + 12, 16 + 7, 16 - 4, 0}; // the middle, then each ring
#define RAIN_POINTS (2 * KEPT_DROPS)

typedef struct
{
	jo_pos3D_fixed floor_points[POOL_POINTS];
	jo_3d_polygon floor_polygons[POOL_QUADS];
	jo_3d_polygon_attribute floor_attributes[POOL_QUADS];
	jo_color floor_gouraud[4 * POOL_QUADS];
	jo_pos3D_fixed rain_points[RAIN_POINTS];
	jo_3d_polygon rain_polygons[KEPT_DROPS];
	jo_3d_polygon_attribute rain_attributes[KEPT_DROPS];
} kept_memory;

static kept_memory *memory = JO_NULL;
static jo_3d_mesh floor_mesh, rain_mesh;
static unsigned short floor_tables = 0; // the floor's gouraud tables in VDP1's VRAM (0: none)
// VDP1's sprites before he was loaded: his textures and gouraud tables, and the floor's, are added
// after it, and given back from it on leaving (jo_3d_model_free_textures_from: a freed model keeps
// them, so each time in would have used more of VDP1's VRAM). -1: nothing loaded
static int first_sprite = -1;

/*
 * The cel shading trial (makefile ZHOU_CEL, jo 2026.8): 1, his light in CEL_BANDS flat bands and his
 * silhouette outlined; 2, the bands alone. jo draws an outline only on the master CPU, right after
 * the model (3d.h, jo_3d_draw_outline), so with it he's drawn by the master, not the slave
 */
#define ZHOU_OUTLINE (ZHOU_CEL == 1)
#if ZHOU_CEL
#define CEL_BANDS 3
#endif
#if ZHOU_OUTLINE
static jo_3d_outline *zhou_outline = JO_NULL;
#endif

// A polygon's command and look: flat colour, single sided (dual: both), or a line
static void set_attribute(jo_3d_polygon_attribute *a, unsigned int command, bool dual)
{
	a->plane = dual ? JO_3D_DUAL_PLANE : JO_3D_SINGLE_PLANE;
	a->texture_id = JO_3D_NO_TEXTURE;
	a->gouraud_table = 0;
	a->sort = JO_3D_SORT_CENTER | ((command >> 16) & 0x1c) | JO_3D_NO_OPTION;
	a->draw_mode = (JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((command >> 24) & 0xc0);
	a->direction = command & 0x3f;
}

static void set_quad(jo_3d_polygon *q, int a, int b, int c, int d)
{
	q->normal.x = JO_FIXED_0;
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	q->vertices[0] = (unsigned short)a;
	q->vertices[1] = (unsigned short)b;
	q->vertices[2] = (unsigned short)c;
	q->vertices[3] = (unsigned short)d;
}

// A point's light in the pool: the middle's, or a ring's (a gray: the same in each channel, blue
// a little more where it's lit, for the wet stone's cold shine; never over 31: a channel wraps)
static jo_color pool_colour(int ring)
{
	const int add = pool_light[ring];

	return JO_COLOR_SATURN_RGB(add, add, add + (add > 16 ? 2 : 0));
}

bool kept_draw_take(const kept *k)
{
	if (memory != JO_NULL)
		return true;
	memory = (kept_memory *)jo_malloc(sizeof(kept_memory));
	if (memory == JO_NULL)
		return false;
	first_sprite = jo_sprite_count();
	zhou = jo_3d_load_model(ZHOU_FILE); // (~220 KB from the CD: the only wait going in)
	if (zhou == JO_NULL)
	{
		kept_draw_release();
		return false;
	}
#if ZHOU_OUTLINE
	zhou_outline = jo_3d_create_outline(&zhou->mesh->data); // (JO_NULL: no room, no outline)
#endif
#if ZHOU_CEL
	jo_3d_set_light_bands(CEL_BANDS);
#endif
	// The animation the makefile says (ZHOU_ANIMATION: "form", or a move made in Blender), or the
	// form if the model hasn't that one
	zhou_form = jo_3d_model_find_animation(zhou, ZHOU_ANIMATION);
	if (zhou_form < 0)
		zhou_form = jo_3d_model_find_animation(zhou, "form");
	zhou_form_ticks = jo_3d_model_animation_duration(zhou, zhou_form);
	zhou_form_start = 0;
	// The pool's points: his feet, then each ring's, round (world units: the world's matrix shrinks
	// them). A spoke's angle is 65536 / POOL_SIDES apart: jo's sin and cos, once each, going in
	memory->floor_points[0].x = jo_int2fixed(k->centre.x);
	memory->floor_points[0].y = jo_int2fixed(k->centre.y);
	memory->floor_points[0].z = jo_int2fixed(k->floor_z);
	for (int ring = 0; ring < POOL_RINGS; ++ring)
		for (int i = 0; i < POOL_SIDES; ++i)
		{
			jo_pos3D_fixed *p = &memory->floor_points[1 + ring * POOL_SIDES + i];
			const jo_angle a = (jo_angle)(i * (65536 / POOL_SIDES));

			p->x = jo_int2fixed(k->centre.x) + pool_radius[ring] * jo_cos_angle(a);
			p->y = jo_int2fixed(k->centre.y) + pool_radius[ring] * jo_sin_angle(a);
			p->z = jo_int2fixed(k->floor_z);
		}
	// Its quads, ring by ring out (the middle's a fan: its quads end on the middle point twice),
	// each corner's gouraud its ring's light
	for (int ring = 0; ring < POOL_RINGS; ++ring)
		for (int i = 0; i < POOL_SIDES; ++i)
		{
			const int q = ring * POOL_SIDES + i, next = (i + 1) % POOL_SIDES;
			const int outer = 1 + ring * POOL_SIDES, inner = ring == 0 ? 0 : 1 + (ring - 1) * POOL_SIDES;
			const int a = outer + i, b = outer + next, c = ring == 0 ? 0 : inner + next, d = ring == 0 ? 0 : inner + i;

			set_quad(&memory->floor_polygons[q], a, b, c, d);
			set_attribute(&memory->floor_attributes[q], JO_VDP1_POLYGON, true);
			memory->floor_attributes[q].color = JO_COLOR_RGB(96, 100, 116); // the stone, as the gouraud leaves it at 16
			memory->floor_gouraud[4 * q] = memory->floor_gouraud[4 * q + 1] = pool_colour(ring + 1);
			memory->floor_gouraud[4 * q + 2] = memory->floor_gouraud[4 * q + 3] = pool_colour(ring);
		}
	floor_mesh.data.points = memory->floor_points;
	floor_mesh.data.polygons = memory->floor_polygons;
	floor_mesh.data.attributes = memory->floor_attributes;
	floor_mesh.data.point_count = POOL_POINTS;
	floor_mesh.data.polygon_count = POOL_QUADS;
	floor_tables = jo_3d_set_mesh_gouraud(&floor_mesh, memory->floor_gouraud);
	// The rain: a line a drop (its quad the two points, then the same two back)
	for (int i = 0; i < KEPT_DROPS; ++i)
	{
		set_quad(&memory->rain_polygons[i], 2 * i, 2 * i + 1, 2 * i + 1, 2 * i);
		set_attribute(&memory->rain_attributes[i], JO_VDP1_LINE, true);
	}
	rain_mesh.data.points = memory->rain_points;
	rain_mesh.data.polygons = memory->rain_polygons;
	rain_mesh.data.attributes = memory->rain_attributes;
	rain_mesh.data.point_count = RAIN_POINTS;
	rain_mesh.data.polygon_count = KEPT_DROPS;
	return true;
}

void kept_draw_release(void)
{
#if ZHOU_OUTLINE
	jo_3d_free_outline(zhou_outline);
	zhou_outline = JO_NULL;
#endif
#if ZHOU_CEL
	jo_3d_set_light_bands(0); // (the light everywhere else as it was)
#endif
	if (zhou != JO_NULL)
		jo_3d_free_model(zhou);
	zhou = JO_NULL;
	if (first_sprite >= 0)
		jo_3d_model_free_textures_from(first_sprite); // (his textures, his tables and the floor's)
	first_sprite = -1;
	floor_tables = 0;
	zhou_form = -1;
	if (memory != JO_NULL)
		jo_free(memory);
	memory = JO_NULL;
}

// The rain's lines this frame: each drop's two ends (a splash: flat, across the way it fell)
static void rain_build(const kept *k, const kept_rain *rain)
{
	for (int i = 0; i < KEPT_DROPS; ++i)
	{
		const kept_drop *d = &rain->drops[i];
		jo_pos3D_fixed *p = &memory->rain_points[2 * i];
		const int z = k->floor_z + d->z;

		p[0].x = p[1].x = jo_int2fixed(d->x);
		p[0].y = p[1].y = jo_int2fixed(d->y);
		if (d->splash > 0)
		{
			// A splash: a short flat stroke, shrinking as it dies away
			p[0].x = jo_int2fixed(d->x - d->splash);
			p[1].x = jo_int2fixed(d->x + d->splash);
			p[0].z = p[1].z = jo_int2fixed(k->floor_z + 1);
		}
		else
		{
			p[0].z = jo_int2fixed(z);
			p[1].z = jo_int2fixed(z + KEPT_DROP_LENGTH);
		}
		// In his light, it shines; out of it, a dim grey seen against the dark only close to
		memory->rain_attributes[i].color = d->in_light ? JO_COLOR_RGB(190, 200, 225) : JO_COLOR_RGB(52, 56, 70);
	}
}

/*
 * Him, drawn by the second CPU (slave_draw.h, a job): his polygons (752 since the second pass),
 * their skin and their light were the master's whole frame and more (585 of them: 42 fps, the master
 * at 142%: kept_form.steps). The master
 * works out his pose for the frame, the slave draws it while the master does the floor and the
 * rain. What the job reads (the pose, where he stands) mustn't change until slave_draw_end
 */
static jo_3d_pose zhou_pose;
static jo_pos3D_fixed zhou_at;

#if !ZHOU_OUTLINE
static void zhou_job(void)
{
	if (!jo_3d_slave_push_matrix())
		return;
	// Stood at the centre, the model's up (its -y, jo's axes) turned to the world's (+z), facing
	// south, toward where you come in
	jo_3d_slave_translate_matrix_fixed(zhou_at.x, zhou_at.y, zhou_at.z);
	jo_3d_slave_rotate(JO_3D_AXIS_X, JO_DEG_TO_ANGLE(-90));
	jo_3d_slave_model_draw_pose(zhou, &zhou_pose, JO_NULL, JO_NULL, 0);
	jo_3d_slave_pop_matrix();
}
#endif

void kept_draw(const kept *k, const kept_rain *rain, int fields)
{
	if (memory == JO_NULL || zhou == JO_NULL)
		return;
	// The light first: the slave takes it as it starts (jo's 3d.c)
	jo_3d_light_fixed(LIGHT_X, LIGHT_Y, LIGHT_Z);
	/*
	 * The form's time: it starts again from its first key when it's over, here, not by jo's loop
	 * (the animation doesn't loop: make_zhou.py says why). Its last pose is its first, so the jump
	 * back is seamless. A subtraction once a loop, no division
	 */
	if (fields < zhou_form_start)
		zhou_form_start = 0; // (in again: the fields count from 0)
	if (zhou_form_ticks > 0 && fields - zhou_form_start >= zhou_form_ticks)
		zhou_form_start += zhou_form_ticks;
	jo_3d_model_get_pose(zhou, zhou_form, fields - zhou_form_start, &zhou_pose);
	zhou_at.x = jo_int2fixed(k->centre.x);
	zhou_at.y = jo_int2fixed(k->centre.y);
	zhou_at.z = jo_int2fixed(k->floor_z);
	slave_draw_begin();
#if !ZHOU_OUTLINE
	slave_draw_job(zhou_job);
#endif
	/*
	 * His pool of light goes with him along his line (a spotlight on him): moved by his pose's root,
	 * the offset of his whole body this frame. The root's in his model's axes (jo's: y down), turned
	 * as he's drawn (x stays; the model's z is the world's y): so (root.x, root.z) on the floor
	 */
	jo_3d_push_matrix();
	jo_3d_translate_matrix_fixed(zhou_pose.root.x, zhou_pose.root.z, 0);
	jo_3d_mesh_draw(&floor_mesh);
	jo_3d_pop_matrix();
	rain_build(k, rain);
	jo_3d_mesh_draw(&rain_mesh);
#if ZHOU_OUTLINE
	/*
	 * Him, on the master (the outline uses the screen positions his drawing just worked out), last:
	 * his outline's lines take VDP1 commands too (~a third of his polygons), and the frame holds
	 * 1000 at most (JO_VDP1_MAX_COMMANDS). Drawn before the floor and the rain, they filled it and
	 * the rain's overflowed (jo's error screen); last, only the outline's own last lines can be
	 * left out (jo stops them when the frame's full)
	 */
	jo_3d_push_matrix();
	jo_3d_translate_matrix_fixed(zhou_at.x, zhou_at.y, zhou_at.z);
	jo_3d_rotate_matrix_x(-90);
	jo_3d_model_draw_pose(zhou, &zhou_pose, JO_NULL, JO_NULL);
	if (zhou_outline != JO_NULL)
		jo_3d_draw_outline(zhou_outline, JO_COLOR_Black, 1);
	jo_3d_pop_matrix();
#endif
	slave_draw_end();
}
