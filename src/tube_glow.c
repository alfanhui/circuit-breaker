#include "tube_glow.h"
#include "game/glow_bar.h"

/*
 * The tubes' glow on the screen (tube_glow.h). Read it from tube_glow_draw down: a frame's bars go
 * from 3D to the screen here, to the names of their ready-made cells, to the map at the VBlank that
 * shows them.
 */

// jo's internals (jo's glow.c declares them the same way: see tube_glow.h)
void __jo_vdp2_glow_layers_show(const void *cells, const void *map2, const void *map3, const int cram_block);
void __jo_vdp2_glow_layers_hide(void);
unsigned int __jo_vdp1_frame_tag(void);
bool __jo_vdp1_displayed_frame_changed(unsigned int *const tag);
void *__jo_vdp2_malloc_try(const jo_vdp2_ram_usage usage, const unsigned int n); // (no error screen when it's full)

#define STATES 4			   // frames in flight: one built, the ones VDP1 has yet to show (jo's glows keep 4)
#define MAP_WIDTH 64		   // the layer's map: one page, 64 x 64 cells
#define MAP_BYTES 8192		   // (2 bytes a cell), aligned on its size
#define COLS_MAX 40			   // the screen's 320 pixels
#define LEVELS 15			   // a cell pixel's levels (0: nothing added)
#define TUBE_RGB 150, 170, 220 // the tubes' cool white (as their faces: level.c)
/*
 * Names a frame, both bars. A level tube across the screen is ~150 (5 rows of 30), one on a slant
 * up to ~270 (tests/test_glow_bar.c): room for two of those
 */
#define NAMES 640

typedef struct
{
	unsigned tag;						 // the VDP1 frame these are for (jo's tag)
	unsigned char count;				 // bars in it
	unsigned char light[TUBE_GLOW_BARS]; // each bar's light, 0 to 16
	glow_bar_rows rows[TUBE_GLOW_BARS];	 // its cells, row by row (first[]: where its names start)
	unsigned short names[NAMES];		 // and their names, for the map
} frame_state;

static frame_state states[STATES];
static unsigned char *vram = JO_NULL;	  // the layer's memory: its map, then its cells
static volatile unsigned short *map;	  // the map: a cell's pattern name each (palette << 12 | character)
static unsigned char *cells;			  // the cells: a blank one first, then the ready-made ones
static unsigned short empty;			  // the blank cell's character (the map's empty places)
static unsigned short first_pattern;	  // the first ready-made cell's character
static volatile unsigned short *palettes; // the CRAM block's colours (palette p: 16 p .. 16 p + 15)
static int cram_block = -1;
static int vblank_event = -1;
static bool shown = false;
volatile int tube_glow_cells = 0, tube_glow_fails = 0;
// What the map shows now (cleared when the next frame's set), and the palettes' light
static glow_bar_rows displayed[TUBE_GLOW_BARS];
static unsigned char displayed_count = 0;
static unsigned char displayed_light[TUBE_GLOW_BARS] = {0xFF, 0xFF};

// A cell's character number: its address in VDP2's memory / 32, 12 bits (as jo's glow.c: the upper
// bits come from the bank, set by the layer's cell address)
static unsigned short character(const unsigned char *cell)
{
	return (unsigned short)((((unsigned int)cell & 0x7FFFF) >> 5) & 0xFFF);
}

bool tube_glow_prepare(void)
{
	unsigned short *p, *table;
	unsigned int start;

	if (vram != JO_NULL)
		return true;
	/*
	 * VDP2's memory, as jo's glows take it (NBG1's kind: the bank B0): the map (a map's room more, to
	 * align it), a blank cell, the ready-made cells (42 KB)
	 */
	vram = (unsigned char *)__jo_vdp2_malloc_try(JO_VDP2_RAM_MAP_NBG1, 2 * MAP_BYTES + (1 + GLOW_BAR_PATTERNS) * 32);
	if (vram == JO_NULL)
		return false;
	start = ((unsigned int)vram + MAP_BYTES - 1) & ~(unsigned int)(MAP_BYTES - 1);
	map = (volatile unsigned short *)start;
	cells = (unsigned char *)(start + MAP_BYTES);
	for (int i = 0; i < 8; ++i)
		((volatile unsigned int *)cells)[i] = 0; // the blank cell
	empty = character(cells);
	first_pattern = character(cells + 32);
	for (int i = 0; i < MAP_WIDTH * MAP_WIDTH; ++i)
		map[i] = empty;
	// The ready-made cells, from the light's table (only needed for them: given back after)
	table = (unsigned short *)jo_malloc(GLOW_BAR_TABLE * sizeof(unsigned short));
	if (table == JO_NULL)
		return false;
	glow_bar_table(table);
	glow_bar_patterns((volatile unsigned int *)(cells + 32), table);
	jo_free(table);
	// A block of the colour RAM (palettes 1 and 2: the tubes'; colour 0 of each is see-through)
	p = (unsigned short *)jo_vdp2_malloc_autosize(JO_VDP2_RAM_COLOR);
	if (p == JO_NULL)
		return false;
	cram_block = (int)((((unsigned int)p - JO_VDP2_CRAM) / sizeof(unsigned short)) >> 8);
	palettes = (volatile unsigned short *)(JO_VDP2_CRAM + (cram_block << 8) * sizeof(unsigned short));
	for (int i = 0; i < 48; ++i)
		palettes[i] = 0;
	for (int k = 0; k < STATES; ++k)
		states[k].tag = 0xFFFFFFFFu;
	return true;
}

// Each bar's palette, for its light (0 to 16): a level L's colour the tube's x (L / 15)^2 (jo's
// glows' fall: a soft halo, quickly away from the lamp), x its light. At the VBlank, when it changed
static void palette_set(int bar, int light)
{
	static const unsigned char rgb[3] = {TUBE_RGB};

	for (int level = 1; level <= LEVELS; ++level)
	{
		// (16 x 225 = 3600: a constant, compiled to a multiply; at most 15 a bar, when its light changes)
		const int s = light * level * level;

		palettes[(bar + 1) * 16 + level] = JO_COLOR_RGB(rgb[0] * s / 3600, rgb[1] * s / 3600, rgb[2] * s / 3600);
	}
}

// The map's cells for a bar's rows: its names, or (names JO_NULL) cleared
static void map_rows(const glow_bar_rows *r, const unsigned short *names)
{
	for (int row = r->box[1]; row <= r->box[3]; ++row)
	{
		const int i = row - r->box[1];
		volatile unsigned short *m = map + row * MAP_WIDTH + r->x0[i];

		for (int k = 0; k < r->n[i]; ++k)
			m[k] = names != JO_NULL ? names[r->first[i] + k] : empty;
	}
}

/*
 * At each VBlank: when VDP1's just started showing a frame, the map to that frame's names (a few
 * hundred words), the last frame's cleared first. Its state's read past the cache (JO_CACHE_THROUGH):
 * this CPU wrote it, but the interrupt mustn't read a stale line
 */
static void vblank(void)
{
	unsigned int tag;
	const frame_state *s;

	if (!shown || !__jo_vdp1_displayed_frame_changed(&tag))
		return;
	s = (const frame_state *)JO_CACHE_THROUGH(&states[tag % STATES]);
	if (s->tag != tag)
		return;
	for (int b = 0; b < displayed_count; ++b)
		map_rows(&displayed[b], JO_NULL);
	for (int b = 0; b < s->count; ++b)
	{
		map_rows(&s->rows[b], s->names);
		displayed[b] = s->rows[b];
		if (s->light[b] != displayed_light[b])
		{
			palette_set(b, s->light[b]);
			displayed_light[b] = s->light[b];
		}
	}
	displayed_count = s->count;
}

void tube_glow_show(bool on)
{
	if (vram == JO_NULL || on == shown)
		return;
	if (on)
	{
		__jo_vdp2_glow_layers_show(cells, (const void *)map, JO_NULL, cram_block);
		JO_VDP2_SCXN2 = 0; // (the grid fixed to the screen: the light's worked out to the pixel)
		JO_VDP2_SCYN2 = 0;
		vblank_event = jo_core_add_vblank_callback(vblank);
		shown = true;
		return;
	}
	shown = false;
	jo_core_remove_vblank_callback(vblank_event);
	vblank_event = -1;
	__jo_vdp2_glow_layers_hide();
	for (int b = 0; b < displayed_count; ++b)
		map_rows(&displayed[b], JO_NULL);
	displayed_count = 0;
}

/*
 * A bar's ends on the screen, through the current matrix: the part behind the camera cut away (a
 * tube over your head: one end behind you). Returns false if all of it's behind. Pixels from the
 * screen's top left
 */
static bool project(const jo_pos3D_fixed *a, const jo_pos3D_fixed *b, int *end)
{
	jo_pos3D_fixed v[2];

	jo_3d_transform_point(a, &v[0]);
	jo_3d_transform_point(b, &v[1]);
	if (v[0].z <= JO_FIXED_16 && v[1].z <= JO_FIXED_16)
		return false;
	for (int e = 0; e < 2; ++e)
	{
		jo_pos3D_fixed *near = &v[e];
		const jo_pos3D_fixed *other = &v[1 - e];

		if (near->z <= JO_FIXED_16)
		{
			// Moved along the bar to the near plane (a division, once a bar at most)
			const jo_fixed t = jo_fixed_div(JO_FIXED_16 - near->z, other->z - near->z);

			near->x += jo_fixed_mult(other->x - near->x, t);
			near->y += jo_fixed_mult(other->y - near->y, t);
			near->z = JO_FIXED_16;
		}
	}
	for (int e = 0; e < 2; ++e)
	{
		const jo_fixed q = jo_fixed_div(jo_3d_get_projection_distance(), v[e].z);

		end[2 * e] = JO_CLAMP(jo_fixed2int(jo_fixed_mult(v[e].x, q)), -8192, 8192) + (jo_core_get_screen_width() >> 1);
		end[2 * e + 1] = JO_CLAMP(jo_fixed2int(jo_fixed_mult(v[e].y, q)), -8192, 8192) + (jo_core_get_screen_height() >> 1);
	}
	return true;
}

void tube_glow_draw(const jo_pos3D_fixed ends[][2], int count, const unsigned char *light)
{
	const unsigned int tag = __jo_vdp1_frame_tag();
	frame_state *s = &states[tag % STATES];
	const int cols = JO_MIN(jo_core_get_screen_width() >> 3, COLS_MAX);
	const int rows = JO_MIN(jo_core_get_screen_height() >> 3, GLOW_BAR_ROWS_MAX);
	int used = 0, fails = 0, n = 0;

	if (!shown)
		return;
	s->tag = 0xFFFFFFFFu; // (being written: not shown till it's done)
	for (int i = 0; i < count && i < TUBE_GLOW_BARS; ++i)
	{
		int end[4], got;

		if (light[i] == 0 || !project(&ends[i][0], &ends[i][1], end))
			continue;
		got = glow_bar_names(&s->rows[n], s->names + used, NAMES - used, first_pattern, n + 1, end[0], end[1], end[2],
							 end[3], cols, rows);
		if (got < 0)
			fails++;
		if (got <= 0)
			continue; // (off the screen, or no room left: not shown this frame)
		// (its rows' first[] counted from its own names: from the frame's)
		for (int r = 0; r <= s->rows[n].box[3] - s->rows[n].box[1]; ++r)
			s->rows[n].first[r] = (unsigned short)(s->rows[n].first[r] + used);
		s->light[n] = light[i];
		used += got;
		++n;
	}
	s->count = (unsigned char)n;
	tube_glow_cells = used;
	tube_glow_fails = fails;
	s->tag = tag;
}
