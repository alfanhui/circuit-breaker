#include <jo/jo.h>
#include "warp_draw.h"

/*
 * The mesh: each streak a VDP1 line (2 points; its quad's 4 corners are the 2 points, then the
 * same 2 back), as level.c's scan_line_add makes them. One mesh for all, so jo transforms and
 * sends them in one call (AGENTS.md: one mesh per object, not a draw per line).
 *
 * Its arrays are taken from the heap when a ride starts and given back when it ends: ~14 KB that
 * nothing else needs the rest of the time, and the program's static space is nearly full
 */
/*
 * In the mesh, in this order: the streaks (lines, 2 points each), the gates (polylines: a square's
 * outline, never filled: a filled square near the eye would be a screen of VDP1's pixels), then the
 * waves' lines (as many as warp_wave gives this frame: the mesh's count is set each frame)
 */
#define GATE_FIRST WARP_STREAKS
#define WAVE_FIRST (GATE_FIRST + WARP_GATES)
#define WAVE_MAX (2 * WARP_WAVE_LINES)
#define QUADS (WAVE_FIRST + WAVE_MAX)
#define GATE_POINTS (2 * WARP_STREAKS)
#define WAVE_POINTS (GATE_POINTS + 4 * WARP_GATES)
#define POINTS (WAVE_POINTS + 2 * WAVE_MAX)

typedef struct
{
	jo_pos3D_fixed points[POINTS];
	jo_3d_polygon polygons[QUADS];
	jo_3d_polygon_attribute attributes[QUADS];
} warp_mesh_memory;

// A polygon's command: a line (its first two corners) or a polyline (all four, round)
static void set_command(jo_3d_polygon_attribute *a, unsigned int command)
{
	a->plane = JO_3D_DUAL_PLANE;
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

static warp_mesh_memory *memory = JO_NULL;
static jo_3d_mesh mesh;

bool warp_draw_take(void)
{
	if (memory != JO_NULL)
		return true;
	memory = (warp_mesh_memory *)jo_malloc(sizeof(warp_mesh_memory));
	if (memory == JO_NULL)
		return false;
	// What doesn't change from frame to frame, set once: which points each uses, and its command
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		set_quad(&memory->polygons[i], 2 * i, 2 * i + 1, 2 * i + 1, 2 * i);
		set_command(&memory->attributes[i], JO_VDP1_LINE);
	}
	for (int i = 0; i < WARP_GATES; ++i)
	{
		const int p = GATE_POINTS + 4 * i;

		set_quad(&memory->polygons[GATE_FIRST + i], p, p + 1, p + 2, p + 3);
		set_command(&memory->attributes[GATE_FIRST + i], JO_VDP1_POLYLINE);
	}
	for (int i = 0; i < WAVE_MAX; ++i)
	{
		const int p = WAVE_POINTS + 2 * i;

		set_quad(&memory->polygons[WAVE_FIRST + i], p, p + 1, p + 1, p);
		set_command(&memory->attributes[WAVE_FIRST + i], JO_VDP1_LINE);
	}
	mesh.data.points = memory->points;
	mesh.data.polygons = memory->polygons;
	mesh.data.attributes = memory->attributes;
	return true;
}

void warp_draw_release(void)
{
	if (memory == JO_NULL)
		return;
	jo_free(memory);
	memory = JO_NULL;
}

// A colour at the ride's brightness (warp_brightness: 0 to 256)
static jo_color dimmed(int r, int g, int b, int bright)
{
	return JO_COLOR_RGB((r * bright) >> 8, (g * bright) >> 8, (b * bright) >> 8);
}

void warp_draw(const warp *w)
{
	const int bright = warp_brightness(w);

	if (memory == JO_NULL || bright == 0)
		return; // (dark at its end: nothing drawn, the screen's black)
	for (int i = 0; i < WARP_STREAKS; ++i)
	{
		const warp_streak *s = &w->streaks[i];
		jo_pos3D_fixed *p = &memory->points[2 * i];
		int head, tail, r, g, b;

		warp_streak_ends(w, s, &head, &tail);
		warp_colour(s, &r, &g, &b);
		// Its two ends: the same place round the middle, two depths (16.16: the shift by 16 is
		// what jo_int2fixed does)
		p[0].x = p[1].x = jo_int2fixed(s->x);
		p[0].y = p[1].y = jo_int2fixed(s->y);
		p[0].z = jo_int2fixed(head);
		p[1].z = jo_int2fixed(tail);
		memory->attributes[i].color = dimmed(r, g, b, bright);
	}
	// The gates: their corners, worked out when each was made, at its depth
	for (int i = 0; i < WARP_GATES; ++i)
	{
		const warp_gate *gate = &w->gates[i];
		jo_pos3D_fixed *p = &memory->points[GATE_POINTS + 4 * i];
		int r, g, b;

		for (int k = 0; k < 4; ++k)
		{
			p[k].x = jo_int2fixed(gate->x[k]);
			p[k].y = jo_int2fixed(gate->y[k]);
			p[k].z = jo_int2fixed(gate->z);
		}
		warp_gate_colour(gate, &r, &g, &b);
		memory->attributes[GATE_FIRST + i].color = dimmed(r, g, b, bright);
	}
	// The waves: each side's lines this frame, in a cyan a little dimmer than the streaks' (they're
	// beside you all the way: they mustn't outshine what's ahead)
	{
		int count = 0;

		for (int side = 0; side < 2; ++side)
		{
			warp_wave_line lines[WARP_WAVE_LINES];
			const int n = warp_wave(w, side, lines);
			const jo_fixed x = jo_int2fixed(side ? WARP_WAVE_X : -WARP_WAVE_X);

			for (int i = 0; i < n; ++i)
			{
				jo_pos3D_fixed *p = &memory->points[WAVE_POINTS + 2 * count];
				// Brighter near, as the streaks: its near end's depth, 4 shades (>> 12)
				const int shade = 4 - (lines[i].z0 >> 12);

				p[0].x = p[1].x = x;
				p[0].y = jo_int2fixed(lines[i].y0);
				p[1].y = jo_int2fixed(lines[i].y1);
				p[0].z = jo_int2fixed(lines[i].z0);
				p[1].z = jo_int2fixed(lines[i].z1);
				memory->attributes[WAVE_FIRST + count].color =
					dimmed((30 * shade) >> 2, (170 * shade) >> 2, (230 * shade) >> 2, bright);
				++count;
			}
		}
		mesh.data.point_count = WAVE_POINTS + 2 * count;
		mesh.data.polygon_count = WAVE_FIRST + count;
	}
	jo_3d_mesh_draw(&mesh);
}
