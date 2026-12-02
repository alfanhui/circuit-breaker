#include <jo/jo.h>
#include "drone_draw.h"
#include "level.h"		   // level_beam_draw
#include "utils/perf.h"	   // the debug line's dm and ds
#include "object_fog_vdp1.h" // the fog, as the city has it (level_fog_capped)
#include "game/world.h"	   // WORLD_HEADING_DX, WORLD_HEADING_DY
#include "utils/fastmath.h" // ASR: shifts without libgcc's slow routines
#include "game/city.h"		// CITY_WATCHDOGS
#include "slave_draw.h"		// the models drawn by the slave

/*
 * The watchdog's model: a watchdog timer, the thing in a computer that resets a process that's
 * stopped answering. A flat ring of TIMER_SEGMENTS glowing pieces round an eye: the segments go out
 * one by one as its beam holds you (model_colours: held against DRONE_CATCH_FRAMES), so how close
 * you are to being caught is on the watchdog itself. Each piece a flat quad and a short rim under
 * its outer edge (so it reads from the side too); the eye an octahedron, dark above and red below,
 * white while it sees you. Built round the sensor (the beam's apex: DRONE_NOSE ahead, DRONE_SENSOR_
 * DOWN under, game/drone.h), so the beam comes out of the eye.
 *
 * (Settled on 2026-11-29 from three on trial, the user: "Remove option to change cycle and watchdog
 * models". The others, a quadcopter drawn as a flying light cycle, with a lighter model for far off,
 * and an eye between two brackets, [ <> ], are in git, before that date.)
 *
 * Built once, in its own space: x to its right, y back (ahead is -y, facing north, as the cycle's
 * model: main.c), z up, in world units (a unit's ~2.3 cm), doubled (SIZE). Only colours change from
 * frame to frame. 66 points, 28 polygons.
 *
 * Its cost (the debug line's row 7: dr its flying and looking, dm its model, ds its scan; % of a
 * frame on the master). jo transforms every point of a mesh drawn, on screen or not, so it's only
 * drawn where it could be seen (drone_draw), and by the slave SH-2 (models_job).
 *
 * Faces that close a solid are drawn on one side (VDP1 skips those turned away): each is wound so
 * its outside's anticlockwise seen from outside (the cross product of its first two edges points
 * out), worked out once here from the solid's middle, not by hand (face). The ring's seen from above
 * and below: both sides.
 */

// Its colours: the eye dark above, red below (white while it sees you), the ring the watchdog's red-orange
#define EYE_TOP JO_COLOR_RGB(34, 38, 58)
#define GLOW JO_COLOR_RGB(255, 80, 30)
#define SENSOR JO_COLOR_RGB(255, 30, 30)
#define SENSOR_SEEN JO_COLOR_RGB(255, 255, 255)
#define TIMER_SPENT JO_COLOR_RGB(30, 8, 6)	   // a segment that's gone out: near black, a red tinge
#define TIMER_TICK JO_COLOR_RGB(255, 200, 120) // the segment the tick's on: brighter

// The beam (level_beam_draw): a pale cyan sheet with white edges; red once it has you
#define SCAN_SHEET JO_COLOR_RGB(80, 220, 255)
#define SCAN_EDGE JO_COLOR_RGB(220, 250, 255)
#define SCAN_SHEET_SEEN JO_COLOR_RGB(255, 40, 40)
#define SCAN_EDGE_SEEN JO_COLOR_RGB(255, 200, 200)

/*
 * Its size: every measure below is doubled as it's built (point), so that it looms: from the entry
 * roof, three towers off, the first model was a few pixels
 */
#define SIZE 2
#define NOSE (DRONE_NOSE / SIZE) // the sensor: this far ahead of its middle (before SIZE)
#define TIMER_SEGMENTS 10
#define TIMER_INNER 60 // the ring, out from the eye's middle (before SIZE): inside ...
#define TIMER_OUTER 75 // ... and out
#define TIMER_RIM 10   // the rim, down from the ring
#define TIMER_EYE 15   // the eye's half size each way
#define DRONE_SCAN_NEAR 2500 // further than this (along the floor), its scan line lights no roofs
#define POINTS (6 + TIMER_SEGMENTS * 6)	  // the eye's 6, each segment's 6
#define POLYGONS (8 + TIMER_SEGMENTS * 2) // the eye's 8, each segment and its rim
static jo_pos3D_fixed points[POINTS]; // in its own space, set once (drone_draw_init); placed by the matrix
static jo_3d_polygon polygons[POLYGONS];
static jo_3d_polygon_attribute attributes[POLYGONS];
static jo_3d_mesh model;
static short where[POINTS][3]; // the points in its own space, whole units, while it's built
static int point_count, polygon_count;
static int first_segment;	  // the first segment's polygon (each then its rim)
static int eye_polygon[4];	  // the red faces under the eye (white once it sees you)

static int point(int x, int y, int z)
{
	x *= SIZE;
	y *= SIZE;
	z *= SIZE;
	where[point_count][0] = (short)x;
	where[point_count][1] = (short)y;
	where[point_count][2] = (short)z;
	return point_count++;
}

// A polygon of 4 corners (a triangle repeats its last), VDP1 command `kind` (JO_VDP1_POLYGON,
// JO_VDP1_LINE), flat colour. Returns its index
static int polygon(int p0, int p1, int p2, int p3, unsigned int kind, unsigned char plane, jo_color colour)
{
	jo_3d_polygon *q = &polygons[polygon_count];
	jo_3d_polygon_attribute *a = &attributes[polygon_count];

	q->normal.x = JO_FIXED_0; // unlit
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	q->vertices[0] = (unsigned short)p0;
	q->vertices[1] = (unsigned short)p1;
	q->vertices[2] = (unsigned short)p2;
	q->vertices[3] = (unsigned short)p3;
	a->plane = plane;
	a->sort = JO_3D_SORT_CENTER | ((kind >> 16) & 0x1c) | JO_3D_NO_OPTION;
	a->texture_id = JO_3D_NO_TEXTURE;
	a->draw_mode = (unsigned short)((JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((kind >> 24) & 0xc0));
	a->color = colour;
	a->gouraud_table = 0;
	a->direction = (unsigned short)(kind & 0x3f);
	return polygon_count++;
}

/*
 * A face of a solid, one side, wound to face out from (cx, cy, cz), a point inside the solid: if
 * the cross product of its first two edges points in, it's listed the other way round. Integers:
 * the corners are within 100 of each other, so the products are well inside 32 bits
 */
static int face(int p0, int p1, int p2, int p3, int cx, int cy, int cz, jo_color colour)
{
	const int ax = where[p1][0] - where[p0][0], ay = where[p1][1] - where[p0][1], az = where[p1][2] - where[p0][2];
	const int bx = where[p2][0] - where[p0][0], by = where[p2][1] - where[p0][1], bz = where[p2][2] - where[p0][2];
	const int nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
	// Out from the middle to the face's own middle (halfway across its diagonal: kept doubled)
	const int ox = where[p0][0] + where[p2][0] - 2 * cx, oy = where[p0][1] + where[p2][1] - 2 * cy,
			  oz = where[p0][2] + where[p2][2] - 2 * cz;

	if (nx * ox + ny * oy + nz * oz < 0)
		return polygon(p0, p3, p2, p1, JO_VDP1_POLYGON, JO_3D_SINGLE_PLANE, colour);
	return polygon(p0, p1, p2, p3, JO_VDP1_POLYGON, JO_3D_SINGLE_PLANE, colour);
}

/*
 * The eye: an octahedron round the sensor, TIMER_EYE each way. Its four upper faces dark, its four
 * lower ones red (it looks down at the roofs)
 */
static void eye(void)
{
	const int sx = 0, sy = -NOSE, sz = -(DRONE_SENSOR_DOWN / SIZE);
	const int top = point(sx, sy, sz + TIMER_EYE), bottom = point(sx, sy, sz - TIMER_EYE);
	// Round its middle: front, right, back, left
	const int round[4] = {point(sx, sy - TIMER_EYE, sz), point(sx + TIMER_EYE, sy, sz), point(sx, sy + TIMER_EYE, sz),
						  point(sx - TIMER_EYE, sy, sz)};

	for (int k = 0; k < 4; ++k)
	{
		const int next = (k + 1) & 3;

		face(top, round[k], round[next], round[next], sx * SIZE, sy * SIZE, sz * SIZE, EYE_TOP);
		eye_polygon[k] = face(bottom, round[k], round[next], round[next], sx * SIZE, sy * SIZE, sz * SIZE, SENSOR);
	}
}

// The ring round the eye, in the eye's plane
static void ring(void)
{
	const int sy = -NOSE, sz = -(DRONE_SENSOR_DOWN / SIZE);

	first_segment = polygon_count;
	for (int k = 0; k < TIMER_SEGMENTS; ++k)
	{
		/*
		 * Segment k from 36 k degrees to 36 k + 30: a 6 degree gap before the next. Clockwise seen
		 * from above, from straight ahead (-y), as a clock's hand goes. Worked out once here, at
		 * boot (the divisions too): jo's sine table, x1024
		 */
		int c[2], s[2], in[2], out[2], rim[2];

		for (int e = 0; e < 2; ++e)
		{
			const jo_angle a = (jo_angle)((k * 0x10000) / TIMER_SEGMENTS + e * (0x10000 * 30 / 360));
			jo_fixed sine, cosine;

			jo_sincos_angle(a, &sine, &cosine);
			s[e] = (int)(sine / 64);
			c[e] = (int)(cosine / 64);
			// Ahead is -y; clockwise from above turns ahead towards the right (+x)
			in[e] = point((s[e] * TIMER_INNER) / 1024, sy - (c[e] * TIMER_INNER) / 1024, sz);
			out[e] = point((s[e] * TIMER_OUTER) / 1024, sy - (c[e] * TIMER_OUTER) / 1024, sz);
			rim[e] = point((s[e] * TIMER_OUTER) / 1024, sy - (c[e] * TIMER_OUTER) / 1024, sz - TIMER_RIM);
		}
		polygon(in[0], out[0], out[1], in[1], JO_VDP1_POLYGON, JO_3D_DUAL_PLANE, GLOW);
		polygon(out[0], rim[0], rim[1], out[1], JO_VDP1_POLYGON, JO_3D_DUAL_PLANE, GLOW);
	}
}

void drone_draw_init(void)
{
	point_count = polygon_count = 0;
	eye();
	ring();
	model.data.points = points;
	model.data.polygons = polygons;
	model.data.attributes = attributes;
	model.data.point_count = (unsigned short)point_count;
	model.data.polygon_count = (unsigned short)polygon_count;
	/*
	 * The points, once, in its own space (2026-11-24). jo multiplies every point of a mesh by the
	 * current matrix anyway (the camera's), so placing them in the world ourselves each frame was
	 * work done twice: models_job puts its place and turn on the matrix instead, and these never
	 * change
	 */
	for (int i = 0; i < point_count; ++i)
	{
		points[i].x = jo_int2fixed(where[i][0]);
		points[i].y = jo_int2fixed(where[i][1]);
		points[i].z = jo_int2fixed(where[i][2]);
	}
}

/*
 * Before the city's drawn (main.c): the roofs the nearest drone's scan line lights (game/drone.h,
 * drone_scan_lit), handed to level.c, which colours each one's lit part straight after drawing
 * that roof (level_scan_set). Cyan, red once it has you. Nearest along the floor (level_reach)
 */
void drone_draw_prepare(const drone *drones, int count, const drone_box *boxes, int box_count)
{
	/*
	 * Worked out every other frame, the last one's kept between (2026-11-24): the line sweeps ~10
	 * a frame, so a frame late doesn't show, and it was ~3% of the frame at the CD block's hub (12 x
	 * "hub q0": 309 late frames to 275 without it). The colour's set every frame: red the frame it
	 * has you
	 */
	static drone_box lit[DRONE_LIT_MAX];
	static int lit_count = 0;
	static unsigned char odd = 0;
	const int frc = jo_time_get_frc();
	const drone *nearest = &drones[0];
	int nearest_reach = level_reach(drones[0].x, drones[0].y);

	for (int i = 1; i < count; ++i)
	{
		const int reach = level_reach(drones[i].x, drones[i].y);

		if (reach < nearest_reach)
		{
			nearest = &drones[i];
			nearest_reach = reach;
		}
	}
	/*
	 * Only near: further off the lit line's a few pixels on a roof, and finding it walks the 256
	 * towers, and again for each lit part's line of sight (drone_scan_lit). At the SCSP, far from
	 * every patrol, it was still worked out every frame (2026-11-17, `ds`)
	 */
	odd ^= 1;
	if (nearest_reach > DRONE_SCAN_NEAR)
		lit_count = 0;
	else if (odd)
		lit_count = drone_scan_lit(nearest, boxes, box_count, lit);
	level_scan_set(lit, lit_count, nearest->seen ? SCAN_SHEET_SEEN : SCAN_SHEET);
	perf_part_add(PERF_DRONE_SCAN, frc);
}

/*
 * The models are drawn by the slave SH-2 (2026-11-24, the user: "do each suggested fix"): the
 * master picks the ones in view and where each goes (drone_draw), and hands them over in one job
 * after the last (drone_draw_models); the slave sets each one's colours and fog and draws it, in
 * turn, while the master draws the beams. One job for all three, as their attributes are shared:
 * set for one, drawn, then set for the next, all on the slave, and nothing on the master touches
 * them until slave_draw_end has waited. (Tried before, 2026-11-14, and worse: the master then
 * waited for the slave before the sky, which it no longer does: main.c)
 */
typedef struct
{
	jo_3d_mesh *mesh;
	int x, y, z;
	jo_angle turn;
	unsigned char level; // its fog (level_fog_capped)
	unsigned short gouraud; // its fog's Gouraud table (object_fog_quad), found by the master
	bool seen;
	unsigned char held;
} drone_model_job;

static drone_model_job model_jobs[CITY_WATCHDOGS > 0 ? CITY_WATCHDOGS : 1];
static int model_job_count = 0;
static unsigned int model_frame; // the frame, for the ring's tick

// A watchdog's colours, then its fog, set on the shared attributes just before it's drawn
static void model_colours(const drone_model_job *j)
{
	/*
	 * The ring counts the catch down: segment k goes out once its beam's held you for k + 1 tenths
	 * of DRONE_CATCH_FRAMES (held x SEGMENTS >= (k + 1) x CATCH: multiplies, no division), so the
	 * last goes out as you're caught. Not holding you, a tick goes round the ring: a segment
	 * brighter, on 4 frames each, then a rest (16 steps, the last 6 none: a mask, no remainder)
	 */
	const int tick = (int)((model_frame >> 2) & 15);

	for (int k = 0; k < TIMER_SEGMENTS; ++k)
	{
		const jo_color colour = j->held * TIMER_SEGMENTS >= (k + 1) * DRONE_CATCH_FRAMES ? TIMER_SPENT
								: j->held == 0 && k == tick								 ? TIMER_TICK
																						 : GLOW;

		attributes[first_segment + 2 * k].color = attributes[first_segment + 2 * k + 1].color = colour;
	}
	for (int k = 0; k < 4; ++k)
		attributes[eye_polygon[k]].color = j->seen ? SENSOR_SEEN : SENSOR;
	/*
	 * Fogged as the city is where it flies (the user, 2026-11-18: up the lift "the watchdogs are
	 * very visible - but the city paths which they patrol isn't. The balance is not right"):
	 * one level for all of it, its middle's, capped as the far roofs are (level_fog_capped).
	 * Each polygon's Gouraud table set to it (none at level 0, as near: object_fog_set_quad). The
	 * table was found by the master (drone_draw): object_fog_quad can take one of its own from a
	 * count the master's beams and walls use too, so it isn't called here, on the slave
	 */
	if (object_fog_enabled)
		for (int k = 0; k < (int)j->mesh->data.polygon_count; ++k)
		{
			jo_3d_polygon_attribute *a = &j->mesh->data.attributes[k];

			a->gouraud_table = j->gouraud;
			if (j->level == 0)
				a->draw_mode &= ~JO_VDP1_COLOR_CALC_GOURAUD;
			else
				a->draw_mode |= JO_VDP1_COLOR_CALC_GOURAUD;
		}
}

// The slave's job: each model in view, coloured, placed and drawn (slave_draw.h)
static void models_job(void)
{
	for (int i = 0; i < model_job_count; ++i)
	{
		const drone_model_job *j = &model_jobs[i];

		model_colours(j);
		/*
		 * Placed in the world by the matrix: moved to where it is, then turned about z by -yaw (its
		 * yaw is heading h at h << 14, game/drone.h; the model faces north, and turns the other way
		 * round to face h, as the cycle's: main.c, RIBBON_QUARTER_TURN). jo's z turn takes x towards
		 * y by the angle (3d.c, jo_3d_matrix_rotate_rows), on either CPU. The points are its own
		 * space's (drone_draw_init)
		 */
		slave_draw_mesh_placed_here(j->mesh, j->x, j->y, j->z, j->turn);
	}
}

void drone_draw_begin(void)
{
	model_job_count = 0;
}

void drone_draw_models(void)
{
	if (model_job_count > 0)
		slave_draw_job(models_job);
}

void drone_draw(const drone *d, unsigned int frame)
{
	// The hover: up and down 3, round every 64 frames, a triangle wave (no sine)
	static const signed char hover[8] = {0, 1, 2, 3, 3, 2, 1, 0};
	const int z = d->z + hover[(frame >> 3) & 7] - 1;

	model_frame = frame;

	/*
	 * Only if it could be seen: in the view, not behind a nearer, taller tower (level_box_seen). jo
	 * transforms every point of a mesh drawn, on screen or not: at 0650, facing the yard with the
	 * drone nowhere in view, it was still 9-14% of a frame (dm), the city already at 110% (2026-11-14).
	 * The ring sits round the sensor, ahead of the middle (DRONE_NOSE): its box reaches that far on
	 * every side, whichever way it faces
	 */
	const int reach = DRONE_NOSE + TIMER_OUTER * SIZE;
	const frustum_point centre = {d->x, d->y, z}, half = {reach, reach, 30 * SIZE};

	if (model_job_count < (int)(sizeof model_jobs / sizeof model_jobs[0]) && level_box_seen(centre, half))
	{
		const int model_frc = jo_time_get_frc();
		drone_model_job *j = &model_jobs[model_job_count++];

		j->mesh = &model;
		j->x = d->x;
		j->y = d->y;
		j->z = z;
		j->turn = (jo_angle)(-(int)d->yaw);
		j->level = (unsigned char)level_fog_capped(d->x, d->y);
		j->gouraud = object_fog_enabled ? object_fog_quad(j->level, j->level, j->level, j->level) : 0;
		j->seen = d->seen;
		j->held = d->held;
		perf_part_add(PERF_DRONE_MODEL, model_frc); // the master's share now: picking it out
	}
	// Its beam: the square pyramid (game/drone.h), the sides facing you see-through, its edges solid
	{
		const int scan_frc = jo_time_get_frc();
		drone_beam beam;

		drone_beam_get(d, &beam);
		/*
		 * Only if it could be seen, as the model: the box round its five corners in the view and not
		 * behind a nearer, taller tower. Without this all three beams were classified, cut and sent
		 * every frame wherever they were: `ds` 26% of a frame at the SCSP, far from every patrol, and
		 * the benchmark's late frames 334 against 155 with no watchdogs (2026-11-17). Halves by
		 * shifts: no division
		 */
		int x_min = beam.apex.x, x_max = beam.apex.x, y_min = beam.apex.y, y_max = beam.apex.y;
		int z_min = beam.apex.z, z_max = beam.apex.z;

		for (int k = 0; k < 4; ++k)
		{
			const drone_point *p = &beam.base[k];

			x_min = p->x < x_min ? p->x : x_min;
			x_max = p->x > x_max ? p->x : x_max;
			y_min = p->y < y_min ? p->y : y_min;
			y_max = p->y > y_max ? p->y : y_max;
			z_min = p->z < z_min ? p->z : z_min;
			z_max = p->z > z_max ? p->z : z_max;
		}
		{
			const frustum_point beam_centre = {(x_min + x_max) >> 1, (y_min + y_max) >> 1, (z_min + z_max) >> 1};
			const frustum_point beam_half = {((x_max - x_min) >> 1) + 1, ((y_max - y_min) >> 1) + 1, ((z_max - z_min) >> 1) + 1};

			if (level_box_seen(beam_centre, beam_half))
				level_beam_draw(&beam, d->seen ? SCAN_SHEET_SEEN : SCAN_SHEET, d->seen ? SCAN_EDGE_SEEN : SCAN_EDGE);
		}
		perf_part_add(PERF_DRONE_SCAN, scan_frc);
	}
}
