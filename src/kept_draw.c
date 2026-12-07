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
 * His speed: his time runs at half the game's (a shift: 1 is half speed, 0 his real speed), to
 * watch his form closely. jo still works out each frame's pose between his keys, so it stays
 * smooth (a new pose every frame at 30 frames a second; his keys are 20 a second of his own time)
 */
#define ZHOU_SLOW_SHIFT 1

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
 * The other light (X switches them, input.c): from behind you, the way you face, about 40 degrees
 * down, so whichever side of him you look at is lit. Its level part is your facing's sin and cos
 * (16.16) times 3 (0.75 of VIEW_WORLD_SCALE), its down part 0.65 of it: about 1 long, as the first
 */
#define FRONT_LIGHT_ACROSS 3
#define FRONT_LIGHT_Z JO_FLOAT_TO_FIXED(-0.65f * VIEW_WORLD_SCALE)

/*
 * The floor's not drawn here: it's VDP2's (main.c, draw_kept; tools/make_pool.py), the pool of
 * light under him, round his place's centre. On VDP1 it was 48 gouraud quads filling most of the
 * screen (2026-11-30 to 2026-12-03)
 */
#define RAIN_POINTS (2 * KEPT_DROPS)

typedef struct
{
	jo_pos3D_fixed rain_points[RAIN_POINTS];
	jo_3d_polygon rain_polygons[KEPT_DROPS];
	jo_3d_polygon_attribute rain_attributes[KEPT_DROPS];
} kept_memory;

static kept_memory *memory = JO_NULL;
static jo_3d_mesh rain_mesh;
// VDP1's sprites before he was loaded: his textures and gouraud tables are added
// after it, and given back from it on leaving (jo_3d_model_free_textures_from: a freed model keeps
// them, so each time in would have used more of VDP1's VRAM). -1: nothing loaded
static int first_sprite = -1;

/*
 * His shadows. Not drawn dark: drawn in JO_VDP2_SHADOW_COLOR, a colour VDP1 writes into its picture
 * like any other but that VDP2 doesn't show. Where it is, VDP2 shows what's under it (the floor:
 * RBG0) at half its brightness (vdp2.h, jo_vdp2_enable_shadow; main.c turns it on in here). So the
 * shadow costs VDP1 only its own pixels, and two shadows over each other don't darken twice: a pixel
 * is in the shadow or not. And on the black past the pool, half of black is black: no shadow, as in
 * the real dark.
 *
 * The ground shadow: a soft-cornered patch where he stands (an octagon, SHADOW_X by SHADOW_Z units
 * from its middle: about his feet's spread, less front to back), the darkness of his feet on the
 * floor. Half units, so 16.16 (jo_fixed). It was 15 by 11, his whole stance: far too big (the
 * user, 2026-12-07: "reduce by 50%")
 * Lies flat in his own frame (y = 0: the floor his feet stand on), under where the pose puts him
 */
#define SHADOW_SIDES 8
#define SHADOW_QUADS 3 // (an octagon as 3 quads: 0-1-2-3, 0-3-4-7, 4-5-6-7)
#define SHADOW_X JO_FLOAT_TO_FIXED(7.5f) // (worked out by the compiler: no float on the Saturn)
#define SHADOW_Z JO_FLOAT_TO_FIXED(5.5f)
static jo_3d_mesh *ground_shadow = JO_NULL;
/*
 * Drawn first, behind everything (sorted on depth + this): VDP1 draws the farthest first, so his
 * legs and the rain are drawn over it after. Nearer, its pixels would cover his feet with the
 * shadow colour, and VDP2 would show the floor through them. jo's fighters sample does the same
 */
#define SHADOW_DEPTH_BIAS 4000
#define SHADOW_NEAR 900 // (world units from him, along x and y: view.c's KEPT_FADE_END, where the fog's
                        // made the floor black: no shadow could show past it. A square, so up to
                        // ~1270 on a diagonal: still far enough off for nothing to be lost)

/*
 * The pose shadow: his silhouette on the floor, cast by the light. A stand-in for him, one box per
 * part of his body on his own skeleton (tools/make_zhou_shadow.py, cd/ZHOUSH.JOM: 76 quads
 * against his ~757), drawn in his pose and squashed flat onto the floor along the light's direction.
 *
 * The squash. A point p, h up from the floor, is where the light's ray through it meets the floor:
 * moved along the light L until its height is 0, p - (h / Lz) L. Turned so the light's level part
 * points along +y (by -theta round z), that's only a shear in y and z:
 *     y' = y + b z,  z' = 0,   b = (the light's level length) / (its drop): how far a ray goes
 *                              sideways for each unit it comes down
 * and that shear-and-flatten is a turn round x by phi then a stretch of y by n and z by 0, where
 * tan(phi) = -b and n = sqrt(1 + b^2) (the rows of [n cos, -n sin; 0, 0] are [1, b; 0, 0]). jo
 * composes a matrix from turns, stretches and moves only, so: turn by theta, stretch (1, n, 0), turn
 * x by phi, turn back by -theta. Each light's phi and n are worked out once (shadow_light_init, a
 * square root and a division), only theta changes with the front light (your facing)
 */
#define SHADOW_FILE "ZHOUSH.JOM"
static jo_3d_model *pose_shadow = JO_NULL;
typedef struct
{
	jo_angle phi; // the turn round x (negative: a ray goes away from the light as it comes down)
	jo_fixed n;	  // the stretch along the light's level direction
} shadow_light;
static shadow_light mood_shadow, front_shadow;
/*
 * A loud colour instead of the shadow's, to see the stand-in's shape on the floor (1), or the
 * shadow as it is (0)
 */
#define SHADOW_SHOW_SHAPE 0

static shadow_light shadow_light_init(jo_fixed across, jo_fixed drop)
{
	shadow_light s;

	// tan(phi) = -across / drop; n = 1 / cos(phi) = sqrt(across^2 + drop^2) / drop (at load: not each frame)
	s.phi = (jo_angle)-jo_atan2_fixed(across, drop);
	s.n = jo_fixed_div(jo_fixed_sqrt(jo_fixed_mult(across, across) + jo_fixed_mult(drop, drop)), drop);
	return s;
}

static jo_3d_mesh *make_ground_shadow(void)
{
	static const unsigned char quads[SHADOW_QUADS][4] = {{0, 1, 2, 3}, {0, 3, 4, 7}, {4, 5, 6, 7}};
	jo_3d_mesh *m = jo_3d_create_mesh(SHADOW_QUADS); // (both faces drawn: jo's default for a made mesh)

	if (m == JO_NULL)
		return JO_NULL;
	for (int q = 0; q < SHADOW_QUADS; ++q)
	{
		for (int c = 0; c < 4; ++c)
		{
			// Corner i of the octagon: 22.5 degrees + i x 45 round (the flat sides face the axes).
			// jo_angle: 65536 a turn, so 22.5 degrees is 4096 and 45 is 8192
			const jo_angle a = (jo_angle)(4096 + quads[q][c] * 8192);
			jo_3d_set_mesh_vertice(m, jo_fixed_mult(SHADOW_X, jo_cos_angle(a)), 0,
								   jo_fixed_mult(SHADOW_Z, jo_sin_angle(a)), 4 * q + c);
		}
		jo_3d_set_mesh_polygon_color(m, JO_VDP2_SHADOW_COLOR, q);
	}
	return m;
}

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

bool kept_draw_take(void)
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
	ground_shadow = make_ground_shadow(); // (JO_NULL: no room, no shadow)
	pose_shadow = jo_3d_load_model(SHADOW_FILE); // (8 KB)
	if (pose_shadow != JO_NULL && pose_shadow->bone_count != zhou->bone_count)
	{
		// Made from another skeleton: his pose wouldn't fit it (make_zhou.py makes both)
		jo_3d_free_model(pose_shadow);
		pose_shadow = JO_NULL;
	}
	if (pose_shadow != JO_NULL)
		jo_3d_set_mesh_color(pose_shadow->mesh, SHADOW_SHOW_SHAPE ? JO_COLOR_RGB(255, 0, 255) : JO_VDP2_SHADOW_COLOR);
	// Each light's squash: their level part and their drop, as kept_draw gives them to jo_3d_light
	mood_shadow = shadow_light_init(LIGHT_Y, -LIGHT_Z);
	front_shadow = shadow_light_init(jo_int2fixed(FRONT_LIGHT_ACROSS), -FRONT_LIGHT_Z);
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
	if (ground_shadow != JO_NULL)
		jo_3d_free_mesh(ground_shadow);
	ground_shadow = JO_NULL;
	if (pose_shadow != JO_NULL)
		jo_3d_free_model(pose_shadow);
	pose_shadow = JO_NULL;
	if (zhou != JO_NULL)
		jo_3d_free_model(zhou);
	zhou = JO_NULL;
	if (first_sprite >= 0)
		jo_3d_model_free_textures_from(first_sprite); // (his textures and his tables)
	first_sprite = -1;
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
 * works out his pose for the frame, the slave draws it while the master does the rain. What the job reads (the pose, where he stands) mustn't change until slave_draw_end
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

/*
 * His shadows, on the master while the slave draws him. In his own frame, as the slave draws him:
 * where he stands, turned upright (his model's y is down the body, the world's z is up)
 */
static void shadows_draw(int light_yaw)
{
	jo_3d_set_depth_bias(SHADOW_DEPTH_BIAS);
	if (pose_shadow != JO_NULL)
	{
		const shadow_light *s = light_yaw == KEPT_MOOD_LIGHT ? &mood_shadow : &front_shadow;
		/*
		 * The light's level direction: the front light's is (-sin yaw, -cos yaw) (kept_draw, below);
		 * the mood light's, (0, 1), is the same at a yaw of 180 degrees (32768). theta turns +y onto it
		 */
		const jo_angle yaw = light_yaw == KEPT_MOOD_LIGHT ? (jo_angle)32768 : (jo_angle)light_yaw;
		const jo_angle theta = (jo_angle)(32768 - yaw);

		jo_3d_push_matrix();
		jo_3d_translate_matrix_fixed(zhou_at.x, zhou_at.y, zhou_at.z); // (the floor under him: z = 0 from here)
		// The squash, last applied first: turn the light onto +y, shear and flatten, turn back
		jo_3d_rotate_matrix_angle_z(theta);
		jo_3d_set_scale_fixed(JO_FIXED_1, s->n, 0);
		jo_3d_rotate_matrix_angle_x(s->phi);
		jo_3d_rotate_matrix_angle_z((jo_angle)-theta);
		// Then him, as the slave draws him (zhou_job)
		jo_3d_rotate_matrix_x(-90);
		jo_3d_model_draw_pose(pose_shadow, &zhou_pose, JO_NULL, JO_NULL);
		jo_3d_pop_matrix();
	}
	if (ground_shadow != JO_NULL)
	{
		jo_3d_push_matrix();
		jo_3d_translate_matrix_fixed(zhou_at.x, zhou_at.y, zhou_at.z);
		jo_3d_rotate_matrix_x(-90);
		// Under where the pose puts him (its root: his whole body's offset), on the floor all the
		// same when the root rises (a jump: the shadow stays down)
		jo_3d_translate_matrix_fixed(zhou_pose.root.x, 0, zhou_pose.root.z);
		jo_3d_mesh_draw(ground_shadow);
		jo_3d_pop_matrix();
	}
	jo_3d_set_depth_bias(0); // (the rain sorts as itself)
}

void kept_draw(const kept *k, const kept_rain *rain, int fields, int light_yaw)
{
	if (memory == JO_NULL || zhou == JO_NULL)
		return;
	// The light first: the slave takes it as it starts (jo's 3d.c). Facing yaw is facing
	// (-sin, -cos) (walker.c: north is -y), and the front light goes the way you face
	if (light_yaw == KEPT_MOOD_LIGHT)
		jo_3d_light_fixed(LIGHT_X, LIGHT_Y, LIGHT_Z);
	else
		jo_3d_light_fixed(-FRONT_LIGHT_ACROSS * jo_sin_angle((jo_angle)light_yaw),
						  -FRONT_LIGHT_ACROSS * jo_cos_angle((jo_angle)light_yaw), FRONT_LIGHT_Z);
	fields >>= ZHOU_SLOW_SHIFT; // (his own time, from here on)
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
	 * His shadows only when the camera's near him (SHADOW_NEAR either way, a square: no root). Far
	 * off, his polygons shrink under a pixel, jo can't tell their front from their back (the turn of
	 * their corners on the screen), keeps them all, and each is a VDP1 command. Paused as you
	 * arrive, the free camera's still where it was (the control room, ~9000 units off): 964 sent,
	 * 963 kept, 969 on the readout's cmd: at the edge of the 955 a frame holds (jo's error screen with
	 * the first stand-in's 114 quads: kept_floor.steps, 2026-12-03). Without the shadow there: 885
	 * kept, 891. No one sees a shadow from there anyway (the fog's black past SHADOW_NEAR)
	 */
	if (JO_ABS(view_x - k->centre.x) < SHADOW_NEAR && JO_ABS(view_y - k->centre.y) < SHADOW_NEAR)
		shadows_draw(light_yaw);
	rain_build(k, rain);
	jo_3d_mesh_draw(&rain_mesh);
#if ZHOU_OUTLINE
	/*
	 * Him, on the master (the outline uses the screen positions his drawing just worked out), last:
	 * his outline's lines take VDP1 commands too (~a third of his polygons), and the frame holds
	 * 1000 at most (JO_VDP1_MAX_COMMANDS). Drawn before the rain (and the floor, VDP1's then), they filled it and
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
