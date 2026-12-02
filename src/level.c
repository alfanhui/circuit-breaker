#include "level.h"
#include "game/settings.h" // the pause menu's "City sides" (CITY_SIDES_TO_BOARD at boot, features.h)
#include "game/body.h"
#include "game/walker.h"
#include "utils/angles.h"
#include "scene_memory.h"
#include "game/arena.h"
#include "game/surround.h"
#include "game/city.h"
#include "game/occluder.h"
#include "game/skyline.h"
#include "game/floor_hides.h" // what the roof you stand on hides
#include "game/sky_slide.h"   // the sky slid with you as a round rises
#include "game/near_first.h"  // the city's blocks nearest first
#include "game/screen_wall.h" // SG-9: a wall that covers the screen
#include "utils/fastmath.h"    // ASR, BIT_SET: shifts without libgcc's slow routines
#include "features.h"           // FLOOR_HIDES
#include "game/landmarks.h"
#include "object_fog_vdp1.h"
#include "view.h"
#include "utils/perf.h"
#include "slave_draw.h"
#include "tube_glow.h"
#include "game/podium.h" // the CD room's podium (cd_podium_add)
#include "game/cd_panel_labels.h" // the panel's labels: written by tools/make_labels.py
#include <string.h>               // strchr, memcmp: the readout's characters, and whether they changed

// The wall textures (tools/make_wall.py) carry the floor's 125-unit grid up the wall with a
// glowing line where it meets the floor, so the wall reads as standing on the grid.
// Their rows are placed for these heights: change them together.
#define WALL_BOTTOM_Z (-8) // sinks a little below the floor (z = 0) to hide the seam
#define WALL_SPLIT_Z 250   // top of the low strip: the base glow and the first grid row
#define WALL_TOP_Z 1500	   // 12 grid rows; ~6x the old wall, for scale (the cycle is 50 tall)
#define WALL_BASE_TOP_Z 40 // iso cutaway walls: just the glowing base, lower than the cycle

// How far in front of the 1st person camera each strip's corners must be (see wall_clip.h).
// VDP1 corners must stay within 1023 pixels: 160 * (height above the 35 high eye) / distance.
#define LOW_MIN_FORWARD 40	 // 160 * (250 - 35) / 1023 = 34. Closer than the 96 a wall can get
#define HIGH_MIN_FORWARD 240 // 160 * (1500 - 35) / 1023 = 229. Closer, the strip is above the screen

/*
 * Each side is two strips of equal pieces, like the trail: column k is a bottom and a top point,
 * and piece j spans columns j and j + 1. The low strip (z -8..250) and the high strip (250..1500)
 * are separate quads so each can be clipped to its own safe distance from the camera: the tall
 * one has to stay further away. Only pieces inside the camera's view rectangle (view_cull.h)
 * are considered, so the points are rewritten every frame into small buffers whatever the
 * arena size, and resizing the arena needs no rebuild.
 *
 * Columns run left to right as seen from inside the arena, so every texture is upright
 * and unmirrored. SGL maps a texture's corners to vertices[0..3] as
 * top-left, top-right, bottom-right, bottom-left.
 */

#define STRIP_PIECES (ARENA_WALL_COLUMNS_MAX - 1)
#define STRIP_POINTS (ARENA_WALL_COLUMNS_MAX * 2)

typedef struct
{
	jo_3d_mesh mesh;
	jo_pos3D_fixed points[STRIP_POINTS];
} wall_strip;

typedef struct
{
	bool along_x; // the side runs along the x axis (north and south walls)
	int fixed;	  // -1 or +1: which end of the other axis the wall stands on
	int dir;	  // -1 or +1: direction of the columns along the side
	wall_strip low;
	wall_strip high;
} wall_side;

// Piece j always uses columns j and j + 1 of whatever is in the buffer, so every strip shares
// one polygon table, and every low (or high) strip one attribute table: same texture throughout.
// Normals are unused: the walls are unlit.
static jo_3d_polygon piece_polygons[STRIP_PIECES];
static jo_3d_polygon_attribute low_attributes[STRIP_PIECES];
static jo_3d_polygon_attribute high_attributes[STRIP_PIECES];
static jo_3d_polygon_attribute base_attributes[STRIP_PIECES];

// World north is -y and east is -x (see world.h). Facing a wall from inside, left to right is:
static wall_side sides[4] = {
	{.along_x = true, .fixed = -1, .dir = -1},	// north: west (+x) to east (-x)
	{.along_x = false, .fixed = -1, .dir = 1},	// east: north (-y) to south (+y)
	{.along_x = true, .fixed = 1, .dir = 1},	// south: east (-x) to west (+x)
	{.along_x = false, .fixed = 1, .dir = -1}, // west: south (+y) to north (-y)
};
// The flicker's side, after its section (draw_side): one mesh can't be filled twice in a frame
static wall_strip flicker_after_low;
static wall_strip flicker_after_high;

/*
 * The raised ground round the arena (game/surround.h): plain coloured quads, no texture, so
 * VDP1 just fills them (cheap, and a flat colour can't show the bending a texture would). Each
 * piece, cut to what's on the screen, is a convex polygon of up to 8 corners: a fan of up to 3
 * quads from its first corner, (0 1 2 3) (0 3 4 5) (0 5 6 7), a triangle as a quad with its last
 * corner twice. All of it is one mesh, rewritten and drawn once a frame.
 */
#define SURROUND_GROUND JO_COLOR_RGB(22, 18, 48)	 // darker than the floor's navy (26, 35, 68), a little violet
#define SURROUND_GLOW JO_COLOR_RGB(255, 110, 180) // the walls' top edge (tools/make_wall.py's GLOW)
#define SURROUND_QUADS_MAX (SURROUND_PIECES * 3)

static jo_pos3D_fixed surround_points[SURROUND_PIECES * SURROUND_CLIP_MAX];
static jo_3d_polygon surround_polygons[SURROUND_QUADS_MAX];
static jo_3d_polygon_attribute surround_attributes[SURROUND_QUADS_MAX];
static jo_3d_mesh surround_mesh;

/*
 * The corridor's floor (game/corridor.h): its hexagons, each cut to what's on the screen, as
 * plain coloured fans like the surround's. Dark, matt glass: three shades of near black, no
 * texture, no shine; the floor fog fades them as it does everything. The arena's navy floor shows
 * through the seams between them as lines, as the grid's lines show on it. Room for every tile on the screen at once, most of them 2 quads (6 corners);
 * one that won't fit is left out (a gap far off, not a crash)
 */
// On foot each tile has its outline too, three polylines on its own corners (draw_glass_floor)
#define CORRIDOR_POINTS_MAX 720
#define CORRIDOR_QUADS_MAX 480

static const jo_color glass_shades[CORRIDOR_SHADES] = {
	JO_COLOR_RGB(4, 4, 12),
	JO_COLOR_RGB(8, 7, 20),
	JO_COLOR_RGB(13, 11, 30),
};
// The arrays are in Work RAM's memory (corridor_memory, below)
static jo_3d_mesh corridor_mesh;

static int low_texture_id = 0;
static int high_texture_id = 0;
static int base_texture_id = 0;
// The city towers' sides' piers (tools/make_deco.py; the pause menu's "City walls"), in two copies:
// for a side listed upright and one lying (level_face_textured has why)
static int piers_upright_texture_id = 0;
static int piers_lying_texture_id = 0;

static void skyline_load(void); // the city all round (below)
static void cd_panel_labels_load(void); // the CD block panel's labels (below)

void load_arena_textures(void)
{
	// 24-bit, 33 KB of VDP1 RAM between them (they replace the four debug BOX textures)
	low_texture_id = jo_sprite_add_tga(JO_ROOT_DIR, "WALL_LO.TGA", JO_COLOR_Transparent);
	high_texture_id = jo_sprite_add_tga(JO_ROOT_DIR, "WALL_HI.TGA", JO_COLOR_Transparent);
	base_texture_id = jo_sprite_add_tga(JO_ROOT_DIR, "WALLBASE.TGA", JO_COLOR_Transparent);
	skyline_load(); // the city all round (skyline_add): 16 KB more
	// A wall piece right beside the camera reaches far off the screen, past jo-engine 2026's guard
	// band (512 pixels out: SGL's limit, and wall_clip's, was VDP1's 1023). jo then cuts the
	// polygon, and VDP1 stretched the whole texture over the cut shape: the near wall's lines
	// slanted the wrong way and fanned out (2026-11-08). With tiles of the texture, jo cuts such a
	// polygon into parts each with its own piece of it. Only those polygons (_near_only): the rest
	// are drawn whole, as before. The tiles are copies of the texture: ~60 KB more of VDP1 RAM
	jo_3d_set_texture_subdivision_near_only(low_texture_id);
	jo_3d_set_texture_subdivision_near_only(high_texture_id);
	jo_3d_set_texture_subdivision_near_only(base_texture_id);
	// The city's: 4 KB, and their near tiles (a tower's side beside you is as big as the arena's
	// wall, and cut by jo the same way)
	piers_upright_texture_id = jo_sprite_add_tga(JO_ROOT_DIR, "PIERS_U.TGA", JO_COLOR_Transparent);
	piers_lying_texture_id = jo_sprite_add_tga(JO_ROOT_DIR, "PIERS_L.TGA", JO_COLOR_Transparent);
	jo_3d_set_texture_subdivision_near_only(piers_upright_texture_id);
	jo_3d_set_texture_subdivision_near_only(piers_lying_texture_id);
	// The CD block panel's labels: 6 KB. Here at start-up, before the fog's tables are placed after
	// the textures (main.c: object_fog_init checks they leave it room)
	cd_panel_labels_load();
}

static void init_attribute(jo_3d_polygon_attribute *attribute, int texture_id)
{
	jo_3d_mesh setter; // jo's texture setter works on a mesh: point one at this one attribute

	setter.data.attributes = attribute;
	setter.data.polygon_count = 1;
	// Same defaults as jo_3d_create_plane, so jo's texture setter behaves the same
	JO_ZERO(attribute->sort);
	JO_ZERO(attribute->draw_mode);
	JO_ZERO(attribute->gouraud_table);
	attribute->plane = JO_3D_DUAL_PLANE;
	jo_3d_set_mesh_polygon_texture(&setter, texture_id, 0);
	// Fog: VDP1 shades each corner by its own Gouraud colour (object_fog_vdp1.h)
	if (object_fog_enabled)
		attribute->draw_mode |= JO_VDP1_COLOR_CALC_GOURAUD;
}

static void init_attributes(jo_3d_polygon_attribute *attributes, int texture_id)
{
	for (int j = 0; j < STRIP_PIECES; ++j)
		init_attribute(&attributes[j], texture_id);
}

/*
 * The city towers' sides' piers, as attributes (grey_side_add): [lying]. Set up once, copied into
 * each side's quads
 */
static jo_3d_polygon_attribute city_wall_attributes[2];

static void init_strip(wall_strip *strip, jo_3d_polygon_attribute *attributes)
{
	strip->mesh.data.points = strip->points;
	strip->mesh.data.polygons = piece_polygons;
	strip->mesh.data.attributes = attributes;
	strip->mesh.data.point_count = 0;
	strip->mesh.data.polygon_count = 0;
}

void init_arena_walls(void)
{
	for (int j = 0; j < STRIP_PIECES; ++j)
	{
		piece_polygons[j].normal.x = JO_FIXED_0;
		piece_polygons[j].normal.y = JO_FIXED_1;
		piece_polygons[j].normal.z = JO_FIXED_0;
		piece_polygons[j].vertices[0] = j * 2 + 1; // left, top
		piece_polygons[j].vertices[1] = j * 2 + 3; // right, top
		piece_polygons[j].vertices[2] = j * 2 + 2; // right, bottom
		piece_polygons[j].vertices[3] = j * 2;	   // left, bottom
	}
	init_attributes(low_attributes, low_texture_id);
	init_attributes(high_attributes, high_texture_id);
	init_attributes(base_attributes, base_texture_id);
	init_attribute(&city_wall_attributes[0], piers_upright_texture_id);
	init_attribute(&city_wall_attributes[1], piers_lying_texture_id);

	for (int s = 0; s < 4; ++s)
	{
		init_strip(&sides[s].low, low_attributes);
		init_strip(&sides[s].high, high_attributes);
	}
	init_strip(&flicker_after_low, low_attributes);
	init_strip(&flicker_after_high, high_attributes);

	// The surround: its corners and quads are filled in each frame (draw_arena_surround)
	for (int q = 0; q < SURROUND_QUADS_MAX; ++q)
	{
		surround_polygons[q].normal.x = JO_FIXED_0; // unused: both faces are drawn, unlit
		surround_polygons[q].normal.y = JO_FIXED_0;
		surround_polygons[q].normal.z = JO_FIXED_1;
	}
	surround_mesh.data.points = surround_points;
	surround_mesh.data.polygons = surround_polygons;
	surround_mesh.data.attributes = surround_attributes;
	surround_mesh.data.point_count = 0;
	surround_mesh.data.polygon_count = 0;
	// The corridor's floor's mesh is set up as its memory's taken (corridor_meshes_take)
}

// Works out a strip's corners for pieces [0, pieces) of columns, from z_bottom to z_top, into
// points (column k: its bottom, then its top) and each column's fog level. With a camera, the
// strip is first cut to the run of pieces that are in view and min_forward in front of it.
// Returns how many pieces are left (0: nothing to draw)
// Set while the corridor's walls are added (draw_corridor_walls): fill_strip cuts them to the cone
// in front as well as the min forward (wall_clip_strip_in_cone): no further aside than 1.5 x
// ahead, 240 pixels off the middle (the screen's edge is 160 off). The camera that's cut for
// faces where the head looks, so looking aside doesn't bring a cut into view
static bool corridor_cone = false;
#define CORRIDOR_CONE_REACH16 24

// Set while the arena's walls are added on foot (draw_arena_walls): fill_strip leaves out the
// pieces at a run's ends that can't be seen (arena_piece_hidden, below). STRIP_SEEN_ALL: nothing
// left out; STRIP_OUTSIDE: an outer side's face, seen from outside; STRIP_INSIDE: the square's inside
// (a far side's inner face, a block), seen from outside only through the hole
#define STRIP_SEEN_ALL 0
#define STRIP_OUTSIDE 1
#define STRIP_INSIDE 2
static int strip_seen = STRIP_SEEN_ALL;
static bool arena_piece_hidden(world_point a, world_point b, int z_bottom, int z_top, bool inside);

/*
 * How many of a run's pieces at one end can't be seen, as one box: end is that end's column, and the
 * run's `count` pieces go on from it the way `step` says (+1: columns[1], [2] ...; -1: back). The
 * whole run isn't hidden (fill_strip tests it first). Hidden-ness only falls as the box grows (a
 * part of a hidden box is hidden), so it's found by halving: hidden lo pieces, not hidden hi, and
 * the gap halved each test, ~5 tests for a 30 piece side, not 30. A shift, no division. The ends
 * need one reason each (one wall's shadow, or out of the hole's sight): an end hidden by two walls
 * in turn is drawn, never one seen left out
 */
static int strip_hidden_end(const world_point *end, int count, int step, int z_bottom, int z_top, bool inside)
{
	int lo = 0, hi = count;

	while (hi - lo > 1)
	{
		const int mid = (lo + hi) >> 1;

		if (arena_piece_hidden(end[0], end[step * mid], z_bottom, z_top, inside))
			lo = mid;
		else
			hi = mid;
	}
	return lo;
}

static int fill_strip(jo_pos3D_fixed *points, unsigned char *fog_levels, const world_point *columns, int pieces, int z_bottom,
					  int z_top, const wall_clip_camera *camera, int min_forward)
{
	int first = 0;
	int count = pieces;
	wall_clip_run run;

	if (camera != JO_NULL)
	{
		// The corridor's walls: you can stand beside them, so cut to the cone as well (wall_clip.h)
		run = corridor_cone ? wall_clip_strip_in_cone(columns, pieces, camera, min_forward, CORRIDOR_CONE_REACH16)
							: wall_clip_strip(columns, pieces, camera, min_forward);
		first = run.first;
		count = run.count;
		/*
		 * On foot, the pieces at each end of the run that can't be seen are left off it (a piece
		 * in the middle stays: the strip is one mesh, its pieces sharing columns). Behind the
		 * corridor seen from the city, that's all of them. A piece dropped from an end takes its
		 * slid end with it: the next piece's starts at its own column. Each test is the whole
		 * piece, slid or not: a little more than's drawn, so it's never wrongly left out.
		 * The whole run's tested first, as one box: hidden, that's one test. Then each end's hidden
		 * pieces are found by halving (strip_hidden_end): a piece at a time, 3 walls' 5 planes each,
		 * was ~400 tests a frame and cost more than drawing them (30 fps still)
		 */
		if (strip_seen != STRIP_SEEN_ALL && count > 0)
		{
			const bool inside = strip_seen == STRIP_INSIDE;
			int drop;

			if (arena_piece_hidden(columns[first], columns[first + count], z_bottom, z_top, inside))
				return 0;
			drop = strip_hidden_end(&columns[first], count, 1, z_bottom, z_top, inside);
			if (drop > 0)
			{
				first += drop;
				count -= drop;
				run.start = columns[first];
			}
			drop = strip_hidden_end(&columns[first + count], count, -1, z_bottom, z_top, inside);
			if (drop > 0)
			{
				count -= drop;
				run.end = columns[first + count];
			}
		}
	}
	if (count == 0)
		return 0;

	for (int i = 0; i <= count; ++i)
	{
		// The run's ends may have slid forward along the wall; the columns in between haven't
		world_point p = columns[first + i];
		if (camera != JO_NULL && i == 0)
			p = run.start;
		else if (camera != JO_NULL && i == count)
			p = run.end;

		points[i * 2].x = jo_int2fixed(p.x);
		points[i * 2].y = jo_int2fixed(p.y);
		points[i * 2].z = jo_int2fixed(z_bottom);
		points[i * 2 + 1].x = points[i * 2].x;
		points[i * 2 + 1].y = points[i * 2].y;
		points[i * 2 + 1].z = jo_int2fixed(z_top);
		if (object_fog_enabled)
			fog_levels[i] = (unsigned char)object_fog_level(p.x, p.y);
	}
	return count;
}

// Draws pieces [0, pieces) of columns as one strip from z_bottom to z_top (fill_strip)
static void draw_strip(wall_strip *strip, const world_point *columns, int pieces, int z_bottom, int z_top,
					   const wall_clip_camera *camera, int min_forward)
{
	unsigned char fog_levels[ARENA_WALL_COLUMNS_MAX]; // per column: its top and bottom are equally far
	int count = fill_strip(strip->points, fog_levels, columns, pieces, z_bottom, z_top, camera, min_forward);

	if (count == 0)
		return;
	// Each piece's Gouraud table, its corners in vertices order (init_arena_walls):
	// left top, right top, right bottom, left bottom. The attributes are shared by every strip of
	// this kind, but SGL reads them during jo_3d_mesh_draw below, before the next strip changes them
	if (object_fog_enabled)
		for (int j = 0; j < count; ++j)
			object_fog_set_quad(&strip->mesh.data.attributes[j], fog_levels[j], fog_levels[j + 1], fog_levels[j + 1],
								fog_levels[j]);
	strip->mesh.data.point_count = (count + 1) * 2;
	strip->mesh.data.polygon_count = count;
	jo_3d_mesh_draw(&strip->mesh);
}

/*
 * The columns of one straight run of wall: an outer side, or one face of a block (arena.h).
 * along_x: the run lies along the x axis. wall: its line on the other axis. start, dir, pieces:
 * its first column, the way its columns run (left to right as seen from the side it faces, so
 * the texture's upright and unmirrored), and how many 250 pieces long it is. Only the pieces
 * inside view are kept, spaced by distance from the eye (250 apart nearby, longer far away).
 * Returns the number of pieces (columns - 1), 0 when none of it's in view
 */
static int run_columns(bool along_x, int wall, int start, int dir, int pieces, const world_rect *view,
					   const world_point *eye, world_point *columns)
{
	// The view rectangle on the run's own axes
	const int along_min = along_x ? view->x_min : view->y_min;
	const int along_max = along_x ? view->x_max : view->y_max;
	const int across_min = along_x ? view->y_min : view->x_min;
	const int across_max = along_x ? view->y_max : view->x_max;
	short along[ARENA_WALL_COLUMNS_MAX];
	int first;
	int count;

	if (wall < across_min || wall > across_max)
		return 0; // the wall's line isn't in view
	count = arena_visible_pieces_of(start, dir, pieces, along_min, along_max, &first);
	if (count == 0)
		return 0;
	count = arena_wall_columns(start, dir, first, count, along_x ? eye->x : eye->y, (along_x ? eye->y : eye->x) - wall,
							   along, ARENA_WALL_COLUMNS_MAX) - 1; // pieces = columns - 1
	for (int i = 0; i <= count; ++i)
	{
		columns[i].x = along_x ? along[i] : (short)wall;
		columns[i].y = along_x ? (short)wall : along[i];
	}
	return count;
}

/*
 * The blocks inside the arena (arena.h's layouts), as tall as its walls and textured the same,
 * and the flicker's pieces (below). Every face of every block, and every piece of the flicker,
 * goes into one mesh per band (the low strip, the high strip), filled and then drawn once: SGL
 * may still be reading a mesh after it's drawn, so one can't be refilled for the next face in the
 * same frame (SKILLS.md). Each face's pieces are appended with their own polygons (pointing at
 * their own columns) and attributes (copied from the band's texture).
 */
#define BLOCK_PIECES_MAX 112 // the rooms seen from inside one: ~60 pieces at full detail; the flicker, 10
// And each run's last column: a block's face, or one of the flicker's pieces (each a run of its own)
#define BLOCK_POINTS_MAX (2 * (BLOCK_PIECES_MAX + 4 * ARENA_BLOCKS_MAX + WALL_FLICKER_PIECES_MAX))

typedef struct
{
	jo_3d_mesh mesh;
	jo_pos3D_fixed points[BLOCK_POINTS_MAX];
	jo_3d_polygon polygons[BLOCK_PIECES_MAX];
	jo_3d_polygon_attribute attributes[BLOCK_PIECES_MAX];
} block_band;

static block_band block_low;
static block_band block_high;

/*
 * Set while the corridor's walls are added (draw_corridor_walls): block_band_add lists each
 * piece's corners starting from a bottom one, so VDP1 fills it with upright lines, not lying ones.
 * VDP1 fills a quad with lines from its first-to-last edge (vertices 0 to 3) across to its second
 * to third (1 to 2), one line for every pixel of the longer of those two edges. Listed top first
 * (as the arena's walls are, so their textures are upright), those edges are the piece's two
 * columns, and a piece beside you is very tapered: its near column 800 pixels tall, its far one
 * 50. That's 800 lines, each the piece's whole width, crammed into 50 pixels at the far end: the
 * same pixels filled over and over (49 fps looking at a wall). Bottom first, the edges are its
 * top and bottom, both about as long as the piece is wide: a line per pixel across, each just
 * its column's height, so each pixel's filled about once. The trails list theirs this way too.
 * Only for untextured pieces: a texture would lie on its side
 */
static bool upright_lines = false;

static void block_band_begin(block_band *band)
{
	band->mesh.data.points = band->points;
	band->mesh.data.polygons = band->polygons;
	band->mesh.data.attributes = band->attributes;
	band->mesh.data.point_count = 0;
	band->mesh.data.polygon_count = 0;
}

// One face's strip, appended to the band, textured as `texture` (one of the bands' attribute
// tables: low, high or base). Stops at a piece that wouldn't fit: a gap far off, not a crash
static void block_band_add(block_band *band, const jo_3d_polygon_attribute *texture, const world_point *columns, int pieces, int z_bottom,
						   int z_top, const wall_clip_camera *camera, int min_forward)
{
	unsigned char fog_levels[ARENA_WALL_COLUMNS_MAX];
	const int base = band->mesh.data.point_count;
	int polygon = band->mesh.data.polygon_count;
	int count;

	if (polygon + pieces > BLOCK_PIECES_MAX)
		pieces = BLOCK_PIECES_MAX - polygon;
	if (pieces <= 0)
		return;
	count = fill_strip(&band->points[base], fog_levels, columns, pieces, z_bottom, z_top, camera, min_forward);
	for (int j = 0; j < count; ++j, ++polygon)
	{
		jo_3d_polygon *q = &band->polygons[polygon];

		q->normal.x = JO_FIXED_0; // unused: the walls are unlit
		q->normal.y = JO_FIXED_1;
		q->normal.z = JO_FIXED_0;
		band->attributes[polygon] = *texture;
		if (upright_lines)
		{
			// The same corners, the same way round, starting a corner earlier: left bottom, left
			// top, right top, right bottom (upright_lines, above)
			q->vertices[0] = (unsigned short)(base + j * 2);
			q->vertices[1] = (unsigned short)(base + j * 2 + 1);
			q->vertices[2] = (unsigned short)(base + j * 2 + 3);
			q->vertices[3] = (unsigned short)(base + j * 2 + 2);
			if (object_fog_enabled) // the fog's shades in the same corners' order
				object_fog_set_quad(&band->attributes[polygon], fog_levels[j], fog_levels[j], fog_levels[j + 1],
									fog_levels[j + 1]);
			continue;
		}
		// As init_arena_walls: left top, right top, right bottom, left bottom
		q->vertices[0] = (unsigned short)(base + j * 2 + 1);
		q->vertices[1] = (unsigned short)(base + j * 2 + 3);
		q->vertices[2] = (unsigned short)(base + j * 2 + 2);
		q->vertices[3] = (unsigned short)(base + j * 2);
		if (object_fog_enabled)
			object_fog_set_quad(&band->attributes[polygon], fog_levels[j], fog_levels[j + 1], fog_levels[j + 1],
								fog_levels[j]);
	}
	if (count > 0)
		band->mesh.data.point_count = (unsigned short)(base + (count + 1) * 2);
	band->mesh.data.polygon_count = (unsigned short)polygon;
}

/*
 * Upright lines aren't always fewer, though. A box's front facing you is wide and short on the
 * screen (a stair's, near: ~480 pixels across, ~20 tall): upright, that's 480 lines of 20 pixels;
 * lying, 20 lines of 480. The same pixels, but VDP1 sets each line up whatever its length, and the
 * stairs' fronts upright took it to two frames (30 fps; lying, 60). So after the tops are capped
 * (cap_band_tops: the heights as drawn), each piece added since first_polygon is looked at again,
 * and turned back to lying lines (listed top first, as block_band_add does without upright_lines)
 * if all of these hold:
 *   - it's wider on the screen than its taller column (lying is fewer lines)
 *   - upright, it'd be more than LAY_FLAT_LINES lines. Small pieces laid flat made the frame
 *     slower, not quicker: everything far off laid flat took the corridor's start from 60 fps to
 *     54. (Why, isn't known: measured in Mednafen, check on the Saturn: HARDWARE_TESTS.md)
 *   - it's square on to you: its two columns within 5:4 of each other on the screen. A piece
 *     running away from you, laid flat, has lines slanting from its tall end to its short one,
 *     and VDP1 fills a slanting line's steps with extra pixels
 * Sizes on the screen, with no division: a column h tall at d in front is h x F / d pixels (F, the
 * focal length: 160, the screen's half width one unit in front), and the piece's ends, s0 and s1
 * aside, are |s1 / d1 - s0 / d0| x F apart. Times d0 x d1 / F, both: column 0's h0 x d1, column
 * 1's h1 x d0, the width |s1 x d0 - s0 x d1|, and LAY_FLAT_LINES (80, F / 2) is d0 x d1 / 2.
 * Only pieces within LAY_FLAT_REACH in front: further, none is that big, and the sums stay well
 * inside 32 bits (s is at most 1.5 x d, the cone: each product under 3 x 4096^2).
 * And only faces across your view: a face running along it (more than 60 degrees from square on:
 * the camera's forward along the face over half) has no piece square on to you, so its pieces
 * aren't looked at at all. Looked at piece by piece, the corridor's walls beside you (a hundred
 * pieces and more) cost ~6% of the frame for nothing. along_x: the face lies along x
 */
#define LAY_FLAT_LINES 80
#define LAY_FLAT_REACH 4096
static void lay_wide_pieces_flat(block_band *band, int first_polygon, bool along_x, const wall_clip_camera *camera)
{
	const int along = along_x ? camera->forward_x : camera->forward_y; // x1024

	if (along > 512 || along < -512)
		return;
	for (int p = first_polygon; p < (int)band->mesh.data.polygon_count; ++p)
	{
		jo_3d_polygon *q = &band->polygons[p];
		// Upright order (block_band_add): left bottom, left top, right top, right bottom
		const int lb = q->vertices[0], lt = q->vertices[1], rt = q->vertices[2], rb = q->vertices[3];
		const int dx0 = jo_fixed2int(band->points[lb].x) - camera->eye.x;
		const int dy0 = jo_fixed2int(band->points[lb].y) - camera->eye.y;
		const int dx1 = jo_fixed2int(band->points[rb].x) - camera->eye.x;
		const int dy1 = jo_fixed2int(band->points[rb].y) - camera->eye.y;
		// How far in front of the camera each column is (d), and aside (s)
		const int d0 = ASR(dx0 * camera->forward_x + dy0 * camera->forward_y, 10);
		const int d1 = ASR(dx1 * camera->forward_x + dy1 * camera->forward_y, 10);
		int s0, s1, tall0, tall1, taller, shorter, wide;

		if (d0 <= 0 || d1 <= 0 || d0 > LAY_FLAT_REACH || d1 > LAY_FLAT_REACH)
			continue; // at the camera's spot (looking down), or far off: leave it upright
		// A quick test first: one square on to you has both ends about as far in front (its
		// columns' heights on the screen go as 1 / d)
		if ((d0 > d1 ? d0 : d1) * 4 > (d0 > d1 ? d1 : d0) * 5)
			continue;
		s0 = ASR(dx0 * camera->forward_y - dy0 * camera->forward_x, 10);
		s1 = ASR(dx1 * camera->forward_y - dy1 * camera->forward_x, 10);
		tall0 = (jo_fixed2int(band->points[lt].z) - jo_fixed2int(band->points[lb].z)) * d1;
		tall1 = (jo_fixed2int(band->points[rt].z) - jo_fixed2int(band->points[rb].z)) * d0;
		taller = tall0 > tall1 ? tall0 : tall1;
		shorter = tall0 > tall1 ? tall1 : tall0;
		wide = s1 * d0 - s0 * d1;
		if (wide < 0)
			wide = -wide;
		if (taller >= wide || wide * 2 <= d0 * d1 || taller * 4 > shorter * 5)
			continue; // taller than wide, too small to gain, or tapered: upright
		// Lying: left top, right top, right bottom, left bottom (the same way round)
		q->vertices[0] = (unsigned short)lt;
		q->vertices[1] = (unsigned short)rt;
		q->vertices[2] = (unsigned short)rb;
		q->vertices[3] = (unsigned short)lb;
		// The fog's shades follow the corners round (a piece with no fog has no Gouraud to follow)
		if (object_fog_enabled && (band->attributes[p].draw_mode & JO_VDP1_COLOR_CALC_GOURAUD))
		{
			const int left = object_fog_level(dx0 + camera->eye.x, dy0 + camera->eye.y);
			const int right = object_fog_level(dx1 + camera->eye.x, dy1 + camera->eye.y);

			object_fog_set_quad(&band->attributes[p], left, right, right, left);
		}
	}
}

static void block_band_draw(block_band *band)
{
	if (band->mesh.data.polygon_count > 0)
		jo_3d_mesh_draw(&band->mesh);
}

// One run of a side: its pieces inside view (whose along range may be cut short of the whole
// view, either side of the flicker), drawn into the low and high strips given
static void draw_side_run(const wall_side *side, wall_strip *low, wall_strip *high, const world_rect *view,
						  const world_point *eye, const wall_clip_camera *camera, bool cutaway, int rise)
{
	const int half = arena_half();
	const int grid = arena_grid_half();
	world_point columns[ARENA_WALL_COLUMNS_MAX];
	// The wall's line on the other axis, and column 0 at the side's left end: on the grid from the
	// middle, at or past the corner (they're the same until the last round closes in)
	const int count = run_columns(side->along_x, side->fixed * half, -side->dir * grid, side->dir,
								  arena_grid_pieces(), view, eye, columns);

	if (count == 0)
		return;
	// Closing in, the corners are inside the grid's ends: the end pieces are cut back to them
	// (less than a piece each). The columns between stay where they are, so as the wall slides in
	// its texture slides with it, not along it
	if (grid != half)
		for (int i = 0; i <= count; ++i)
		{
			short *along = side->along_x ? &columns[i].x : &columns[i].y;

			if (*along > half)
				*along = (short)half;
			else if (*along < -half)
				*along = (short)-half;
		}
	if (cutaway)
	{
		// Just the glowing base, using the low strip's buffers with the base texture
		low->mesh.data.attributes = base_attributes;
		draw_strip(low, columns, count, WALL_BOTTOM_Z, WALL_BASE_TOP_Z, camera, LOW_MIN_FORWARD);
		low->mesh.data.attributes = low_attributes;
		return;
	}
	// Rising: both strips squashed to the same share of their height, so the whole wall grows up
	// out of the floor, its grid rows spreading apart as it does (VDP1 stretches each texture over
	// its quad). A multiply and a shift a side, not a vertex
	{
		int split = ASR(WALL_SPLIT_Z * rise, 8);
		int top = ASR(WALL_TOP_Z * rise, 8);

		draw_strip(low, columns, count, WALL_BOTTOM_Z, split, camera, LOW_MIN_FORWARD);
		draw_strip(high, columns, count, split, top, camera, HIGH_MIN_FORWARD);
	}
}

/*
 * The flicker (game/wall_flicker.h): a section of one side whose pieces glitch. That side is
 * drawn as three: the run before the section (its own strips), the run after it (the strips
 * below: one mesh can't be filled twice in a frame), and the section's pieces one by one,
 * appended to the blocks' bands (draw_blocks), so each can be left out (hidden: a hole, the
 * outside showing through) or drawn as a glow (flashed: the base texture, its glowing line,
 * stretched up the whole wall). Full detail at any distance: round 5's must be seen from afar
 */

// The along range of view on a side's axis
static void view_along(const wall_side *side, const world_rect *view, int *along_min, int *along_max)
{
	*along_min = side->along_x ? view->x_min : view->y_min;
	*along_max = side->along_x ? view->x_max : view->y_max;
}

// view, with its along range on side's axis cut to [along_min, along_max]
static world_rect view_cut(const wall_side *side, const world_rect *view, int along_min, int along_max)
{
	world_rect cut = *view;

	if (side->along_x)
	{
		cut.x_min = (short)along_min;
		cut.x_max = (short)along_max;
	}
	else
	{
		cut.y_min = (short)along_min;
		cut.y_max = (short)along_max;
	}
	return cut;
}

static void add_flicker_section(const wall_side *side, const wall_flicker *flicker, const world_rect *view,
								const wall_clip_camera *camera, bool cutaway, int rise)
{
	const int wall = side->fixed * arena_half();
	const int split = ASR(WALL_SPLIT_Z * rise, 8);
	const int top = ASR(WALL_TOP_Z * rise, 8);
	const int across_min = side->along_x ? view->y_min : view->x_min;
	const int across_max = side->along_x ? view->y_max : view->x_max;
	int along_min, along_max;

	if (wall < across_min || wall > across_max)
		return; // the wall's line isn't in view
	view_along(side, view, &along_min, &along_max);
	for (int i = 0; i < flicker->count; ++i)
	{
		const int a = flicker->along_min + i * WALL_FLICKER_PIECE;
		const int b = a + WALL_FLICKER_PIECE;
		world_point columns[2];

		if ((flicker->hidden >> i) & 1)
			continue; // dropped out this step
		if (b < along_min || a > along_max)
			continue;
		// Left to right as seen from inside the arena, as the rest of the side (dir)
		for (int k = 0; k < 2; ++k)
		{
			const int along = (side->dir > 0) == (k == 0) ? a : b;

			columns[k].x = (short)(side->along_x ? along : wall);
			columns[k].y = (short)(side->along_x ? wall : along);
		}
		if (cutaway)
			block_band_add(&block_low, &base_attributes[0], columns, 1, WALL_BOTTOM_Z, WALL_BASE_TOP_Z, camera,
						   LOW_MIN_FORWARD);
		else if ((flicker->flashed >> i) & 1)
			block_band_add(&block_low, &base_attributes[0], columns, 1, WALL_BOTTOM_Z, top, camera, HIGH_MIN_FORWARD);
		else
		{
			block_band_add(&block_low, &low_attributes[0], columns, 1, WALL_BOTTOM_Z, split, camera, LOW_MIN_FORWARD);
			block_band_add(&block_high, &high_attributes[0], columns, 1, split, top, camera, HIGH_MIN_FORWARD);
		}
	}
}

// A side, with the flicker's section in it if it's on this side
static void draw_side(wall_side *side, int s, const world_rect *view, const world_point *eye,
					  const wall_clip_camera *camera, bool cutaway, int rise, const wall_flicker *flicker)
{
	int along_min, along_max;
	int section_min, section_max;

	// On foot, the whole of the side that's in view tested at once (arena_piece_hidden): all
	// hidden, none of its pieces is worked out at all
	if (strip_seen != STRIP_SEEN_ALL)
	{
		const int half = arena_half();
		const int wall = side->fixed * half;
		world_point a, b;

		view_along(side, view, &along_min, &along_max);
		along_min = along_min < -half ? -half : along_min;
		along_max = along_max > half ? half : along_max;
		a.x = (short)(side->along_x ? along_min : wall);
		a.y = (short)(side->along_x ? wall : along_min);
		b.x = (short)(side->along_x ? along_max : wall);
		b.y = (short)(side->along_x ? wall : along_max);
		if (along_min <= along_max &&
			arena_piece_hidden(a, b, WALL_BOTTOM_Z, (WALL_TOP_Z * rise) >> 8, strip_seen == STRIP_INSIDE))
			return;
	}
	if (flicker == JO_NULL || flicker->count == 0 || flicker->side != s)
	{
		draw_side_run(side, &side->low, &side->high, view, eye, camera, cutaway, rise);
		return;
	}
	// Either side of the section: 1 short of its ends, so the piece each end falls on (a piece
	// is picked by where a point lies: arena_visible_pieces) stays the section's
	view_along(side, view, &along_min, &along_max);
	section_min = flicker->along_min;
	section_max = wall_flicker_along_max(flicker);
	if (along_min <= section_min - 1)
	{
		const world_rect before = view_cut(side, view, along_min, along_max < section_min - 1 ? along_max : section_min - 1);

		draw_side_run(side, &side->low, &side->high, &before, eye, camera, cutaway, rise);
	}
	if (along_max >= section_max + 1)
	{
		const world_rect after = view_cut(side, view, along_min > section_max + 1 ? along_min : section_max + 1, along_max);

		draw_side_run(side, &flicker_after_low, &flicker_after_high, &after, eye, camera, cutaway, rise);
	}
	add_flicker_section(side, flicker, view, camera, cutaway, rise);
}

// One face of a block: its strips added to the bands (as draw_side draws an outer side)
static void add_block_face(bool along_x, int wall, int start, int dir, int length, const world_rect *view,
						   const world_point *eye, const wall_clip_camera *camera, bool cutaway, int rise)
{
	world_point columns[ARENA_WALL_COLUMNS_MAX];
	// A face is whole 250 pieces (arena.c lays them out so). A division, but once per face, a
	// handful a frame, as arena_visible_pieces does once per side
	const int count = run_columns(along_x, wall, start, dir, length / (2 * ARENA_PIECE_HALF), view, eye, columns);

	if (count == 0)
		return;
	if (cutaway)
	{
		block_band_add(&block_low, &base_attributes[0], columns, count, WALL_BOTTOM_Z, WALL_BASE_TOP_Z, camera,
					   LOW_MIN_FORWARD);
		return;
	}
	{
		int split = ASR(WALL_SPLIT_Z * rise, 8);
		int top = ASR(WALL_TOP_Z * rise, 8);

		block_band_add(&block_low, &low_attributes[0], columns, count, WALL_BOTTOM_Z, split, camera,
					   LOW_MIN_FORWARD);
		block_band_add(&block_high, &high_attributes[0], columns, count, split, top, camera, HIGH_MIN_FORWARD);
	}
}

/*
 * Every block's faces. In 1st person (a camera) only the faces turned towards the eye: the
 * others are hidden behind the block, so they'd be drawn for nothing (at most 2 of 4 a block).
 * In the iso and debug cameras the eye isn't the camera, so all four are drawn. Iso (cutaway)
 * draws them all as the glowing base, as it does the near outer walls: full height they'd hide
 * the cycles round them. Each face's columns run left to right as seen from outside the block,
 * as an outer side's are seen from inside the arena (north is -y, east -x: world.h)
 */
static void draw_blocks(const world_rect *view, const world_point *eye, const wall_clip_camera *camera, bool cutaway,
						int rise)
{
	int count;
	const world_rect *blocks = arena_blocks(&count);
	const bool cull = camera != JO_NULL;

	for (int i = 0; i < count; ++i)
	{
		const world_rect *b = &blocks[i];
		const int width = b->x_max - b->x_min;
		const int depth = b->y_max - b->y_min;

		// On foot, the block as a whole first: from outside the square it's the inside, and it's
		// tested as a box from corner to corner (arena_piece_hidden takes any two)
		if (strip_seen != STRIP_SEEN_ALL)
		{
			const world_point lo = {b->x_min, b->y_min}, hi = {b->x_max, b->y_max};

			if (arena_piece_hidden(lo, hi, WALL_BOTTOM_Z, (WALL_TOP_Z * rise) >> 8, true))
				continue;
		}

		// North face (y_min), seen from the north: east (-x) on the left, as the south side's
		if (!cull || eye->y < b->y_min)
			add_block_face(true, b->y_min, b->x_min, 1, width, view, eye, camera, cutaway, rise);
		// South face (y_max), seen from the south: west (+x) on the left, as the north side's
		if (!cull || eye->y > b->y_max)
			add_block_face(true, b->y_max, b->x_max, -1, width, view, eye, camera, cutaway, rise);
		// East face (x_min), seen from the east: south (+y) on the left, as the west side's
		if (!cull || eye->x < b->x_min)
			add_block_face(false, b->x_min, b->y_max, -1, depth, view, eye, camera, cutaway, rise);
		// West face (x_max), seen from the west: north (-y) on the left, as the east side's
		if (!cull || eye->x > b->x_max)
			add_block_face(false, b->x_max, b->y_min, 1, depth, view, eye, camera, cutaway, rise);
	}
}

/*
 * The corridor's walls (game/corridor.h): the inner faces of its two sides and its far end.
 * Only the inner faces: the outer ones are never seen (from the arena, the arena's wall hides
 * them). Not the arena's walls: no grid, no pink. Near-black glass, a little red, standing on a
 * base that glows blood red and pulses slowly, like a warning light, or something breathing.
 * Untextured (a flat colour each), so VDP1 just fills them.
 * A third of the arena's height (CORRIDOR_WALL_RISE of 256). Full height, the two walls a few
 * hundred units either side of the camera filled most of the screen, and with the glass floor as
 * well VDP1 needed two vblanks a frame (30 fps lying in it). Low, the sky's open above you: it's
 * 60, and it reads as outside the arena
 */
#define CORRIDOR_WALL_RISE 85
// On foot, risen full: a third of the arena's (corridor_walls_add)
#define CORRIDOR_TOP_ON_FOOT ((WALL_TOP_Z * CORRIDOR_WALL_RISE) >> 8)
/*
 * On foot (game/walker.h) you can walk right up to these walls: 40 from them. The arena's strips
 * start well in front of the camera (HIGH_MIN_FORWARD, 240) instead, as a tall piece nearer than
 * that reaches past VDP1's 1023 pixels above the screen, and VDP1 steps through every off-screen
 * pixel of it too (it halved the frame rate). Here, nothing that near was drawn: walking up to a
 * wall, it went missing, and the floor outside showed through.
 * So each column's top is cut off where it's sure to be above the screen: at most its distance
 * in front above the eye (a 45 degree slope up from the eye: the screen's top edge is 35 degrees
 * up), or twice that while looking up (63 degrees: up to 25 more, on foot). That's 160 pixels
 * above the middle at any distance (320 looking up), so a corner can't wrap however near, and the
 * walls can start just CORRIDOR_MIN_FORWARD in front (the base's foot, 43 under the eye, is then
 * 690 pixels down). A near piece's top slopes, off the screen: nobody sees the cut. Twice the
 * distance all the time cost a wall beside you 15 fps
 */
#define CORRIDOR_MIN_FORWARD 10
#define CORRIDOR_BODY JO_COLOR_RGB(20, 4, 10) // near black, a little red
#define CORRIDOR_PULSE_SHIFT 7				  // the base's pulse: 128 frames up, 128 down (4 s round)

/*
 * Looking down (on foot), a strip wholly below the eye is on the screen further aside than the
 * level cone reaches: in front of the camera's tilted view, a point `below` under the eye is
 * below x sin(pitch) further forward than it is level. So the cone's that much wider all along
 * (x16: below x sin x1024 >> 6). Nothing below the eye can be behind the camera looking down, so
 * no corner wraps. Cut to the level cone, the walls and boxes beside you went missing looking
 * down from up high, the white floor through the gap. `top`: the strip's top. 0 looking level
 * or up, or if any of the strip's above the eye
 */
static int corridor_cone_below(int top)
{
	const int pitch = view_look_pitch(); // + down
	const int below = -view_z - top;	 // view_z moves the world: the eye's height is -view_z

	if (pitch <= 0 || below <= 0)
		return 0;
	return (below * (jo_sin_angle((jo_angle)pitch) >> 6)) >> 6;
}

/*
 * And how near in front it can start: looking down, nearer than CORRIDOR_MIN_FORWARD, as its
 * nearest point is still well in front of the tilted camera. That's its top: in front of the
 * camera by forward x cos(pitch) + below x sin(pitch). It must be far enough in front that its
 * deepest point (`deepest` under the eye) is within VDP1's 1023 pixels of the middle: deepest x
 * 160 / 1000 (the screen's half width, 160, is one unit in front at 90 degrees). A division, once
 * per strip: (that - below x sin) / cos. Never nearer than 1: a strip behind the camera's spot
 * isn't cut to the view at all (wall_clip.c works on the floor, level)
 */
static int corridor_near_below(int top, int bottom)
{
	const int pitch = view_look_pitch();
	const int eye = -view_z;
	const int below = eye - top;
	const int deepest = eye - bottom;
	int near, cos_p;

	if (pitch <= 0 || below <= 0)
		return CORRIDOR_MIN_FORWARD;
	cos_p = jo_cos_angle((jo_angle)pitch) >> 6;
	near = ((((deepest * 164) >> 10) + 8) * 1024 - below * (jo_sin_angle((jo_angle)pitch) >> 6)) / (cos_p > 64 ? cos_p : 64);
	return near < 1 ? 1 : near > CORRIDOR_MIN_FORWARD ? CORRIDOR_MIN_FORWARD : near;
}

// Where the corridor's wall body is split looking down: this far under the eye (corridor_cone_below
// for the part below it). Split at the eye itself, the part below gained nothing: its top was
// level with the eye, as near as anything above it
#define CORRIDOR_SPLIT_BELOW 64
#define CORRIDOR_SPLIT_NEAR 16

/*
 * The camera for a strip from bottom to top, wholly below the eye: looking down from above it, its
 * view reaches further aside (corridor_cone_below), as far as its bottom's seen aside, the deepest
 * point. Sized from its top, the strip's lower part ran out of width at the screen's corners: you
 * saw the white floor past a wall's foot. Its top's nearer the eye's height, so out at that width
 * it's further off the screen: no more than 6 x its depth under the eye, which keeps it within
 * ~1000 pixels (VDP1's reach). Writes to `low`, returns it, or the camera as it is
 */
static const wall_clip_camera *corridor_strip_camera(const wall_clip_camera *camera, int top, int bottom,
													 wall_clip_camera *low)
{
	const int eye = -view_z;
	const int top_below = eye - top;
	int deepest = eye - bottom;

	if (camera == JO_NULL || top_below <= 0)
		return camera;
	if (deepest > top_below * 6)
		deepest = top_below * 6;
	*low = *camera;
	low->side_extra16 = corridor_cone_below(eye - deepest);
	return low;
}

// A flat coloured wall quad's attribute, sorted by its centre as the walls are
static void set_corridor_wall_attribute(jo_3d_polygon_attribute *a, jo_color colour)
{
	a->plane = JO_3D_DUAL_PLANE;
	a->sort = JO_3D_SORT_CENTER | ((JO_VDP1_POLYGON >> 16) & 0x1c) | JO_3D_NO_OPTION;
	a->texture_id = JO_3D_NO_TEXTURE;
	a->draw_mode = (JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((JO_VDP1_POLYGON >> 24) & 0xc0);
	a->color = colour;
	a->gouraud_table = 0;
	a->direction = JO_VDP1_POLYGON & 0x3f;
}

// The base's glow this frame: from a deep blood red up to crimson and back, a triangle wave over
// the frames counted (frame), in steps of a shift: no division
static jo_color corridor_pulse(unsigned int frame)
{
	const int phase = (int)(frame & ((2u << CORRIDOR_PULSE_SHIFT) - 1)); // 0..255
	const int up = phase < (1 << CORRIDOR_PULSE_SHIFT) ? phase : (2 << CORRIDOR_PULSE_SHIFT) - 1 - phase; // 0..127

	return JO_COLOR_RGB(110 + up, (up * 30) >> CORRIDOR_PULSE_SHIFT, 20 + ((up * 30) >> CORRIDOR_PULSE_SHIFT));
}

// Cuts the tops of the points block_band_add has just added (from `first` on: bottom, top, bottom,
// top ...) to each column's distance in front of the camera above the eye (twice it looking up).
// Looking down, the screen's top edge comes down towards level (it's ~35 degrees above the
// middle): then only tan(35 - pitch) x the distance, and at least 4 over the eye. Left at the
// level reach looking down from up high, the wall beside you was drawn far above the screen's
// top, and VDP1 walked every pixel of it (30 fps). Never below the column's bottom
#define CAP_TOP_EDGE JO_DEG_TO_ANGLE(35.0)
static void cap_band_tops(block_band *band, int first, const wall_clip_camera *camera)
{
	const int eye_height = -view_z; // view_z moves the world: the eye's height is -view_z
	const int pitch = view_look_pitch(); // + down
	// The reach above the eye, per unit in front, x16
	const int reach16 = pitch < 0 ? 32 : pitch == 0 ? 16 : pitch >= CAP_TOP_EDGE ? 0 : (angle_tan((jo_angle)(CAP_TOP_EDGE - pitch)) >> 12) + 1;

	for (int i = first + 1; i < band->mesh.data.point_count; i += 2)
	{
		const int dx = jo_fixed2int(band->points[i].x) - camera->eye.x;
		const int dy = jo_fixed2int(band->points[i].y) - camera->eye.y;
		const int forward = ASR(dx * camera->forward_x + dy * camera->forward_y, 10);
		const int bottom = jo_fixed2int(band->points[i - 1].z);
		int highest = eye_height + 4 + (ASR(reach16 * (forward > 0 ? forward : 0), 4));

		if (highest <= bottom)
			highest = bottom + 1;
		if (jo_fixed2int(band->points[i].z) > highest)
			band->points[i].z = jo_int2fixed(highest);
	}
}

/*
 * And the bottoms: each column's bottom raised to just below the screen's bottom edge. That edge
 * is a plane through the eye, CAP_BOTTOM_EDGE below the camera's middle: tan(37 + pitch) x the
 * distance in front below the eye (pitch + down), and 4 more. 37 degrees, not 35: the picture may
 * be 240 rows, not 224 (jo says 240; Mednafen shows 224), and 120 / 160 is tan 37; on foot the
 * view's 75 degrees across, narrower, so the edge is nearer level still. Standing on the low roof
 * facing the tower 40 off, its front went 150 pixels below the screen (to the roof under you, 68
 * below the eye) and VDP1 walked them all: 30 fps. Looking down past 33 degrees the edge is
 * steeper than 70, and nothing's cut. Never above the column's top. Only for untextured pieces
 * (a texture would be squashed, not cut), and called after each block_band_add, for its strip.
 * A column's raised only if the ones either side of it have their bottoms at the plane or under
 * it. VDP1 draws a straight edge between two columns: from one raised to the plane to one at or
 * under it, the edge stays on or under the plane, off the screen. To one above it (its bottom on
 * the screen, left where it was), the edge cuts across the screen: a wedge of the wall went
 * missing, the floor showing through. (The arena's walls, riding, and the corridor's then. On foot
 * everything's cut to the view in 3D instead: level_face_add, which has no such edges to mind)
 */
#define CAP_BOTTOM_EDGE JO_DEG_TO_ANGLE(37.0)

// The plane's slope below the eye, per unit in front, x16 (CAP_BOTTOM_EDGE + the pitch); -1 when
// it's too steep to cut anything. Looking up far enough, the edge is above level: nothing under
// the eye is seen, but a column's kept from 4 under it up (0)
static int bottom_cap_reach16(void)
{
	const int edge = CAP_BOTTOM_EDGE + view_look_pitch(); // + down

	if (edge >= JO_DEG_TO_ANGLE(70.0))
		return -1;
	return edge <= 0 ? 0 : (angle_tan((jo_angle)edge) >> 12) + 1;
}

// The plane's height `forward` in front of the camera
static int bottom_cap_at(int forward, int reach16)
{
	return -view_z - 4 - (ASR(reach16 * (forward > 0 ? forward : 0), 4)); // -view_z: the eye's height
}

// The plane's height at column `point` (a band's point: its top's the next), but never up to its
// top: a column wholly below the plane keeps a sliver (VDP1 still has a quad to draw)
static int band_bottom_cap(const block_band *band, int point, const wall_clip_camera *camera, int reach16)
{
	const int dx = jo_fixed2int(band->points[point].x) - camera->eye.x;
	const int dy = jo_fixed2int(band->points[point].y) - camera->eye.y;
	const int lowest = bottom_cap_at(ASR(dx * camera->forward_x + dy * camera->forward_y, 10), reach16);
	const int top = jo_fixed2int(band->points[point + 1].z);

	return lowest >= top ? top - 1 : lowest;
}

static void cap_band_bottoms(block_band *band, int first, const wall_clip_camera *camera)
{
	const int reach16 = bottom_cap_reach16();
	const int end = band->mesh.data.point_count;
	// Whether a column's bottom is at the plane or under it: then an edge to it from a column
	// raised to the plane stays on or below the plane. Past the strip's ends: nothing to keep to
	int lowest, next = 0, before_ok = 1;

	if (reach16 < 0 || first + 1 >= end)
		return;
	lowest = band_bottom_cap(band, first, camera, reach16);
	for (int i = first; i + 1 < end; i += 2)
	{
		const int bottom = jo_fixed2int(band->points[i].z);
		const int ok = lowest >= bottom;
		int after_ok = 1;

		if (i + 3 < end)
		{
			next = band_bottom_cap(band, i + 2, camera, reach16);
			after_ok = next >= jo_fixed2int(band->points[i + 2].z);
		}
		if (lowest > bottom && before_ok && after_ok)
			band->points[i].z = jo_int2fixed(lowest);
		before_ok = ok; // as it was built, not as it's now
		lowest = next;
	}
}

/*
 * The grey box (corridor.h): plain boxes, flat grey. Tops light, sides darker, the two ways the
 * sides face in two shades, so a box's edges and corners read against each other in the dark
 */
#define GREY_TOP JO_COLOR_RGB(150, 150, 164)
#define GREY_SIDE_X JO_COLOR_RGB(96, 96, 110)  // sides facing along x
#define GREY_SIDE_Y JO_COLOR_RGB(70, 70, 84)   // and along y
// Every other box's sides a little lighter: stairs seen from below show only their fronts (their
// tops are above the eye), and one grey for them all read as one flat wall
#define GREY_SIDE_X_ALT JO_COLOR_RGB(116, 116, 130)
#define GREY_SIDE_Y_ALT JO_COLOR_RGB(88, 88, 102)
#define GREY_UNDERSIDE JO_COLOR_RGB(48, 48, 60) // a bar's, seen from below: in its own shadow
// A hub's tower (city.h, CITY_HUB): lit cyan the full height of it, a landmark to find your way
// back to from anywhere you can see it (docs/WORK_RAM.md, "Hubs and lifts")
#define HUB_SIDE_X JO_COLOR_RGB(40, 190, 225)
#define HUB_SIDE_Y JO_COLOR_RGB(28, 140, 180)
#define HUB_TOP JO_COLOR_RGB(150, 240, 255)

/*
 * The boxes as the world has them, worked out once when the corridor's open (and again only if
 * it moves): each one's rectangle, its middle (centre, and halfway up), and how far down each of
 * its sides is
 * seen (grey_side_bottom). Worked out every frame for 24 boxes, it was hundreds of conversions a
 * frame and the CPU ran over (30 fps).
 * The city's towers (city.h) are boxes too, after the corridor's: the same drawing, but standing
 * on the ground far below (CITY_GROUND), not on the corridor's floor. Each box keeps its height
 * and the height it stands on (floor)
 */
#define GREY_BOXES (CORRIDOR_BOXES + CITY_TOWERS)
#define GREY_X_MIN 0 // a box's sides, in grey_box.bottom
#define GREY_X_MAX 1
#define GREY_Y_MIN 2
#define GREY_Y_MAX 3
typedef struct
{
	world_rect rect;
	world_point centre;
	short middle; // halfway up, from its floor to its top
	short bottom[4];
	short height, floor;
	bool lit; // a hub's tower: drawn lit (HUB_SIDE_X ...)
} grey_box;
/*
 * The boxes in groups that stand together, each with a box round them all: tested first, as one
 * (CULLING.md: a coarse cull before the fine one). Wholly out of view, none of a group's boxes is
 * looked at; wholly in view, none of them is tested. The stairs (the corridor's first twenty boxes:
 * corridor.c lists them first), the corridor's other five, and the city's rows of three (city.c
 * lists them a row at a time). Tested one by one, every box every frame was a sixth of the frame
 */
#define GREY_STAIRS 20
/*
 * The city's in groups of a block, 2 x 2 towers (the last column's blocks 1 x 2): its boxes are
 * put in the grey box's list a block at a time (grey_boxes_work_out), so a block is a run of them.
 * A row of the plan as one group (7 towers across) was almost never wholly out of view, and with 84
 * towers every one was tested every frame: 83% of a frame (play-test 2026-11-09)
 */
#define GREY_BLOCK_COLUMNS ((CITY_COLUMNS + 1) >> 1)
#define GREY_BLOCK_ROWS (CITY_ROWS >> 1)
#define GREY_GROUPS (2 + GREY_BLOCK_COLUMNS * GREY_BLOCK_ROWS)
typedef struct
{
	unsigned short first, last; // its boxes, first to last (up to GREY_BOXES: 285, past a byte)
	frustum_point middle, half; // the box round them all: its middle, and half its size each way
	short lowest;				// its lowest box's top (the city's blocks as hiders: grey_boxes_add)
	bool hub;					// a hub's in it (lit: never left out for the fog)
} grey_group;
static world_rect grey_corridor_floor; // the corridor's floor, for grey_side_bottom
static unsigned char grey_city_order[CITY_TOWERS]; // the city's towers (city.h's index, 0 .. 255) in block order
static int grey_boxes_for = -1; // the corridor they're for: its wall and side (-1: none yet)

/*
 * The corridor's meshes and the grey box's, in Work RAM's memory (scene_memory.h): taken as the
 * breach starts, given back when the arena starts again. NULL meanwhile: nothing's drawn
 */
// The boxes' faces, sides and tops, each cut to the view: most a quad, some up to 7 (draw_corridor_boxes)
#define GREY_POINTS_MAX 1400 // 640 and 288 with the city's first 21 towers; it's 256 now (city.h).
// Up the lift every far tower's top is a quad of its own (grey_block_lid): ~250, 1000 points, and
// the near towers' sides with them (2026-11-18: was 1000 and 448, and the furthest went)
#define GREY_QUADS_MAX 640
// The pyramid's (arena_pyramid_add): its 12 faces cut (up to FRUSTUM_POLY_MAX corners, half as many
// quads each), and its white lines (PYRAMID_LINES_MAX, 2 points each)
#define PYRAMID_LINES_MAX 80
#define PYRAMID_POINTS (12 * 8 + PYRAMID_LINES_MAX * 2)
#define PYRAMID_QUADS (12 * 4 + PYRAMID_LINES_MAX)
typedef struct
{
	jo_pos3D_fixed points[CORRIDOR_POINTS_MAX]; // the glass floor's
	jo_3d_polygon polygons[CORRIDOR_QUADS_MAX];
	jo_3d_polygon_attribute attributes[CORRIDOR_QUADS_MAX];
	jo_pos3D_fixed grey_points[GREY_POINTS_MAX]; // the boxes' faces (draw_corridor_boxes)
	jo_3d_polygon grey_polygons[GREY_QUADS_MAX];
	jo_3d_polygon_attribute grey_attributes[GREY_QUADS_MAX];
	grey_box boxes[GREY_BOXES];
	grey_group groups[GREY_GROUPS];
	unsigned short block_first[GREY_GROUPS]; // each group's first box (the city's: by block)
	frustum_point stairs_ramp[4], stairs_side[4]; // the stairs far off: grey_stairs_ramp
	short stairs_open_line, stairs_open_out; // their open side: its line (x or y), and outside it, +1 or -1
	bool stairs_open_along_x;				 // the open side runs along x (it's at y = line)
	// The arena's pyramid on foot (arena_pyramid_add): its faces cut to the view, and its lines
	jo_pos3D_fixed pyramid_points[PYRAMID_POINTS];
	jo_3d_polygon pyramid_polygons[PYRAMID_QUADS];
	jo_3d_polygon_attribute pyramid_attributes[PYRAMID_QUADS];
} corridor_memory;
static corridor_memory *corridor_meshes = JO_NULL;
// The arrays by their names, as when they were static
#define corridor_points (corridor_meshes->points)
#define corridor_polygons (corridor_meshes->polygons)
#define corridor_attributes (corridor_meshes->attributes)
#define grey_mesh_points (corridor_meshes->grey_points)
#define grey_mesh_polygons (corridor_meshes->grey_polygons)
#define grey_mesh_attributes (corridor_meshes->grey_attributes)
/*
 * The slave's share of the city's faces (grey_slave_job): a block of its own, taken after the
 * corridor's. In corridor_memory it made that 108 888 bytes, too big for what's left of High Work
 * RAM's heap: jo put it all in Low Work RAM (0x0020_0008), half as quick to read, and the corridor's
 * own views lost frames on the bench (2026-11-19). Apart, the corridor's stays in High Work RAM;
 * this one goes where there's room (the slave has time to spare). NULL: no room, no share
 */
typedef struct
{
	jo_pos3D_fixed points[GREY_POINTS_MAX];
	jo_3d_polygon polygons[GREY_QUADS_MAX];
	jo_3d_polygon_attribute attributes[GREY_QUADS_MAX];
} grey_slave_memory;
static grey_slave_memory *grey_slave_meshes = JO_NULL;
#define grey_slave_points (grey_slave_meshes->points)
#define grey_slave_polygons (grey_slave_meshes->polygons)
#define grey_slave_attributes (grey_slave_meshes->attributes)
#define grey_boxes (corridor_meshes->boxes)
#define grey_groups (corridor_meshes->groups)
#define grey_block_first (corridor_meshes->block_first)
#define grey_stairs_ramp_corners (corridor_meshes->stairs_ramp)
#define grey_stairs_side_corners (corridor_meshes->stairs_side)
#define grey_stairs_open_line (corridor_meshes->stairs_open_line)
#define grey_stairs_open_out (corridor_meshes->stairs_open_out)
#define grey_stairs_open_along_x (corridor_meshes->stairs_open_along_x)

void corridor_meshes_take(void)
{
	if (corridor_meshes != JO_NULL)
		return;
	/*
	 * First fit (jo's JO_MALLOC_TRY_REUSE_BLOCK), not jo_malloc's default: that one always takes new
	 * memory at the heap's end and reuses a freed hole only once the heap's full. Taken again after
	 * the CD block room (level_city_load_step) the city went past the room's block, 0x06088780 to
	 * 0x060AC650, leaving a 112 KB hole (cd_room_memory.steps, 2026-11-25). First fit puts it back
	 * in the hole it left
	 */
	corridor_meshes = (corridor_memory *)jo_malloc_with_behaviour(sizeof(corridor_memory), JO_MALLOC_TRY_REUSE_BLOCK);
	if (corridor_meshes == JO_NULL)
	{
		jo_core_error("No memory for the corridor");
		return;
	}
	jo_memset(corridor_meshes, 0, sizeof(corridor_memory));
	grey_slave_meshes = (grey_slave_memory *)jo_malloc_with_behaviour(sizeof(grey_slave_memory), // (after: see its type)
																	   JO_MALLOC_TRY_REUSE_BLOCK);
	grey_boxes_for = -1; // worked out again, into the new memory
	// The corridor's floor, as the surround's (init_arena_walls)
	for (int q = 0; q < CORRIDOR_QUADS_MAX; ++q)
	{
		corridor_polygons[q].normal.x = JO_FIXED_0;
		corridor_polygons[q].normal.y = JO_FIXED_0;
		corridor_polygons[q].normal.z = JO_FIXED_1;
	}
	corridor_mesh.data.points = corridor_points;
	corridor_mesh.data.polygons = corridor_polygons;
	corridor_mesh.data.attributes = corridor_attributes;
	corridor_mesh.data.point_count = 0;
	corridor_mesh.data.polygon_count = 0;
	level_cd_room_glows_prepare(); // (the city's loading: the glows' first start costs a frame)
}

void corridor_meshes_release(void)
{
	if (corridor_meshes == JO_NULL)
		return;
	if (grey_slave_meshes != JO_NULL)
		jo_free(grey_slave_meshes);
	grey_slave_meshes = JO_NULL;
	jo_free(corridor_meshes);
	corridor_meshes = JO_NULL;
}

// Whether rectangle r has a side against the line (along_x ? y = line : x = line) on its outside
// `out` (-1 or 1), all along from `from` to `to`
static bool grey_against(const world_rect *r, bool along_x, int line, int from, int to, int out)
{
	const int against = along_x ? (out > 0 ? r->y_min : r->y_max) : (out > 0 ? r->x_min : r->x_max);
	const int lo = along_x ? r->x_min : r->y_min, hi = along_x ? r->x_max : r->y_max;

	return against == line && lo <= from && hi >= to;
}

// How far down a box's side is seen: to what it stands on, or to the top of a box against it all
// along (the stairs: each step's front shows only above the step before; a box as high or higher
// hides it all). The corridor's floor counts as one 0 high: the city's entry stands against its
// end, and the entry's side facing you, all of it below the floor, isn't drawn. The side's on the
// line along_x ? y = line : x = line, from `from` to `to` along it, its outside towards `out`
static int grey_side_bottom(int box, bool along_x, int line, int from, int to, int out)
{
	int bottom = grey_boxes[box].floor;

	if (bottom < 0 && grey_against(&grey_corridor_floor, along_x, line, from, to, out))
		bottom = 0;
	for (int j = 0; j < GREY_BOXES; ++j)
		if (j != box && grey_boxes[j].height > bottom && grey_against(&grey_boxes[j].rect, along_x, line, from, to, out))
			bottom = grey_boxes[j].height;
	return bottom;
}

static frustum_point grey_point(world_point p, int z); // below

static void grey_boxes_work_out(const corridor *passage)
{
	const int key = passage->wall * 4 + passage->side;

	if (key == grey_boxes_for)
		return;
	grey_boxes_for = key;
	{
		const world_point a = corridor_point(passage, 0, passage->across_min);
		const world_point b = corridor_point(passage, CORRIDOR_LENGTH, passage->across_max);

		grey_corridor_floor.x_min = JO_MIN(a.x, b.x);
		grey_corridor_floor.x_max = JO_MAX(a.x, b.x);
		grey_corridor_floor.y_min = JO_MIN(a.y, b.y);
		grey_corridor_floor.y_max = JO_MAX(a.y, b.y);
	}
	// The city's towers a block at a time (2 x 2), each block's first box noted: a group each
	{
		int i = CORRIDOR_BOXES, g = 2;

		grey_block_first[0] = 0;
		grey_block_first[1] = GREY_STAIRS;
		for (int block_row = 0; block_row < GREY_BLOCK_ROWS; ++block_row)
			for (int block_column = 0; block_column < GREY_BLOCK_COLUMNS; ++block_column)
			{
				grey_block_first[g++] = (unsigned short)i;
				for (int row = block_row * 2; row < block_row * 2 + 2; ++row)
					for (int column = block_column * 2; column < block_column * 2 + 2 && column < CITY_COLUMNS; ++column)
						grey_city_order[i++ - CORRIDOR_BOXES] = (unsigned char)(row * CITY_COLUMNS + column);
			}
		// The seen rows go by this order (city.h: city_seen_bit): each box's bit is its place here.
		// Said once, when the boxes are listed: if the two ever differ, towers vanish
		for (int k = 0; k < CITY_TOWERS; ++k)
			if (city_seen_bit(grey_city_order[k]) != k)
				jo_core_error("grey_city_order isn't city_seen_bit's order");
	}
	for (int i = 0; i < GREY_BOXES; ++i)
	{
		world_point a, b;
		world_rect *r = &grey_boxes[i].rect;

		if (i < CORRIDOR_BOXES)
		{
			corridor_box_corners(passage, &corridor_boxes[i], &a, &b);
			grey_boxes[i].height = corridor_boxes[i].height;
			grey_boxes[i].floor = corridor_boxes[i].floor; // a bar's above the floor
			grey_boxes[i].lit = false;
		}
		else
		{
			const city_tower *t = &city_towers[grey_city_order[i - CORRIDOR_BOXES]];

			city_tower_corners(passage, t, &a, &b);
			grey_boxes[i].height = t->height;
			grey_boxes[i].floor = CITY_GROUND;
			grey_boxes[i].lit = t->kind == CITY_HUB;
		}
		r->x_min = JO_MIN(a.x, b.x);
		r->x_max = JO_MAX(a.x, b.x);
		r->y_min = JO_MIN(a.y, b.y);
		r->y_max = JO_MAX(a.y, b.y);
		grey_boxes[i].centre.x = (short)((r->x_min + r->x_max) >> 1);
		grey_boxes[i].centre.y = (short)((r->y_min + r->y_max) >> 1);
		grey_boxes[i].middle = (short)((grey_boxes[i].height + grey_boxes[i].floor) >> 1);
	}
	// The stairs as a ramp (grey_stairs_ramp): its slope through the steps' front edges, from the
	// first step's top (8) up to the platform (160), and its side's profile on the open side (the
	// other's against the corridor's wall, its back against the platform: never seen)
	{
		const corridor_box *first = &corridor_boxes[0], *last = &corridor_boxes[GREY_STAIRS - 1];
		const int width = passage->across_max - passage->across_min;
		const int wall_side = passage->across_min + ((width * first->across_min) >> 4);
		const int open_side = passage->across_min + ((width * first->across_max) >> 4);
		const world_point front_wall = corridor_point(passage, first->out_min, wall_side);
		const world_point front_open = corridor_point(passage, first->out_min, open_side);
		const world_point back_wall = corridor_point(passage, last->out_max, wall_side);
		const world_point back_open = corridor_point(passage, last->out_max, open_side);

		grey_stairs_ramp_corners[0] = grey_point(front_wall, first->height);
		grey_stairs_ramp_corners[1] = grey_point(front_open, first->height);
		grey_stairs_ramp_corners[2] = grey_point(back_open, last->height);
		grey_stairs_ramp_corners[3] = grey_point(back_wall, last->height);
		grey_stairs_side_corners[0] = grey_point(front_open, 0);
		grey_stairs_side_corners[1] = grey_point(back_open, 0);
		grey_stairs_side_corners[2] = grey_point(back_open, last->height);
		grey_stairs_side_corners[3] = grey_point(front_open, first->height);
		// Which line the open side's on, and which way's outside it (away from the wall side)
		grey_stairs_open_along_x = front_open.y == back_open.y;
		grey_stairs_open_line = grey_stairs_open_along_x ? front_open.y : front_open.x;
		grey_stairs_open_out = (short)((grey_stairs_open_along_x ? front_open.y - front_wall.y : front_open.x - front_wall.x) > 0 ? 1 : -1);
	}
	for (int g = 0; g < GREY_GROUPS; ++g)
	{
		grey_group *group = &grey_groups[g];
		int x_min = 32000, x_max = -32000, y_min = 32000, y_max = -32000, z_min = 32000, z_max = -32000;

		group->first = grey_block_first[g];
		group->last = (unsigned short)((g + 1 < GREY_GROUPS ? grey_block_first[g + 1] : GREY_BOXES) - 1);
		for (int i = group->first; i <= group->last; ++i)
		{
			const grey_box *b = &grey_boxes[i];

			x_min = JO_MIN(x_min, b->rect.x_min);
			x_max = JO_MAX(x_max, b->rect.x_max);
			y_min = JO_MIN(y_min, b->rect.y_min);
			y_max = JO_MAX(y_max, b->rect.y_max);
			z_min = JO_MIN(z_min, b->floor);
			z_max = JO_MAX(z_max, b->height);
		}
		group->middle.x = (x_min + x_max) >> 1;
		group->middle.y = (y_min + y_max) >> 1;
		group->middle.z = (z_min + z_max) >> 1;
		group->half.x = ((x_max - x_min) >> 1) + 1;
		group->half.y = ((y_max - y_min) >> 1) + 1;
		group->half.z = ((z_max - z_min) >> 1) + 1;
		group->lowest = 32000;
		group->hub = false;
		for (int i = group->first; i <= group->last; ++i)
		{
			if (grey_boxes[i].height < group->lowest)
				group->lowest = grey_boxes[i].height;
			group->hub |= grey_boxes[i].lit;
		}
	}
	for (int i = 0; i < GREY_BOXES; ++i)
	{
		const world_rect *r = &grey_boxes[i].rect;

		grey_boxes[i].bottom[GREY_X_MIN] = (short)grey_side_bottom(i, false, r->x_min, r->y_min, r->y_max, -1);
		grey_boxes[i].bottom[GREY_X_MAX] = (short)grey_side_bottom(i, false, r->x_max, r->y_min, r->y_max, 1);
		grey_boxes[i].bottom[GREY_Y_MIN] = (short)grey_side_bottom(i, true, r->y_min, r->x_min, r->x_max, -1);
		grey_boxes[i].bottom[GREY_Y_MAX] = (short)grey_side_bottom(i, true, r->y_max, r->x_min, r->x_max, 1);
	}
}

/*
 * This frame's view on foot (view_frustum, game/frustum.h): the camera's planes, near and the
 * screen's edges, and the doorway's (below). Every box's sides and top are cut to them in 3D, as
 * one polygon each: no floor-plan cones, no caps, no columns added where the screen's bottom
 * crosses, nothing that depends on which way you look. Off (level_view_on false) in the other
 * views: then everything's drawn uncut, as the iso view always was
 */
static frustum level_view;
static bool level_view_on = false;

/*
 * The corridor's open end (city.h): the right half of its far end, a doorway onto Work RAM's city.
 * Two rooms joined by a portal, as a game with doors does it: from one room, the other's only
 * drawn where it's seen through the opening. The opening's three edges (its two sides, and its
 * sill: the corridor floor's far edge) are each a plane from the eye (frustum_add_edge), added to
 * this frame's view:
 *   - inside the corridor, the city's towers are cut to them. Nothing of the city can be drawn over
 *     the corridor's walls, and nothing below the sill: that's under the corridor's floor
 *   - out in the city, the corridor's boxes and floor are cut to them: seen through the doorway,
 *     and only there
 *   - in the doorway itself (GREY_DOORWAY either side of it), neither is cut: the planes from an
 *     eye in the opening are the opening itself
 * The planes are worked out once a frame (a few divisions each); each box is then tested against
 * them like the screen's edges: wholly outside one, it's not drawn at all
 */
#define GREY_DOORWAY 40
typedef struct
{
	bool inside, outside; // the eye in the corridor (the city cut to the doorway), or out in the city
	unsigned planes;	  // the doorway's planes' bits in level_view (0: none this frame)
	// From the city, the planes that can hide the corridor's floor and what stands on it (the
	// rest of planes can't: testing them is wasted). The sill is the floor's own far edge, so all
	// of the floor and everything above it is on its inside, while the eye's above the floor. The
	// right side is the corridor's side wall: it hides nothing unless you stand beyond that wall
	unsigned floor_planes;
	int eye_across; // the eye's across the corridor, as corridor_point's across
} grey_portal;
static grey_portal portal;
static int level_eye_out = 0; // how far out along the corridor the eye is this frame (on foot)
static int level_eye_across = 0; // and how far across, from its middle line (as city.h's towers)

/*
 * Deep in the city: on foot, past the doorway, and either well out from it (CITY_DEEP_OUT: off the
 * entry's block) or below the corridor's floor (CITY_DEEP_BELOW). From there the arena and the
 * corridor are far behind you and over you, mostly hidden by towers, a few pixels each: but they
 * were still worked out piece by piece, the arena's walls 9-26% of a frame and the corridor's
 * 3-12% from the CD block's hub (2026-11-13). On foot the arena's a pyramid of plain faces (arena_pyramid_add); deep, the corridor's walls are too (
 * corridor_walls_add), and the glass over the hole isn't drawn
 */
#define CITY_DEEP_OUT 1200
#define CITY_DEEP_BELOW (-200)
static bool city_deep(void)
{
	return level_view_on && view_is_on_foot() && portal.outside &&
		   (level_eye_out > CORRIDOR_LENGTH + CITY_DEEP_OUT || level_view.eye.z < CITY_DEEP_BELOW);
}

bool level_in_city(void)
{
	// Last frame's (level_view_begin sets these up as the frame's drawn): a frame late at the doorway
	return level_view_on && view_is_on_foot() && portal.outside;
}

static frustum_point grey_point(world_point p, int z)
{
	frustum_point f;

	f.x = p.x;
	f.y = p.y;
	f.z = z;
	return f;
}

static void grey_portal_set(const corridor *passage)
{
	const int middle = (passage->across_min + passage->across_max) >> 1;
	// The doorway's two sides, standing on the sill, and a point in the opening: the planes' insides
	const world_point left = corridor_point(passage, CORRIDOR_LENGTH, middle);
	const world_point right = corridor_point(passage, CORRIDOR_LENGTH, passage->across_max);
	const world_point opening = corridor_point(passage, CORRIDOR_LENGTH, (middle + passage->across_max) >> 1);
	const frustum_point in = grey_point(opening, 100);
	// The eye's across the corridor: corridor_point puts across straight into x or y, whichever
	// the corridor's across runs along (the other changes with out)
	const world_point origin = corridor_point(passage, 0, 0);
	const bool across_x = corridor_point(passage, 0, 1).x != origin.x;
	unsigned left_plane, right_plane, sill_plane;
	int out, eye_across;

	portal.inside = portal.outside = false;
	portal.planes = portal.floor_planes = 0;
	level_eye_out = 0;
	if (!level_view_on)
		return;
	{
		world_point eye;

		eye.x = (short)level_view.eye.x;
		eye.y = (short)level_view.eye.y;
		out = corridor_out(passage, eye);
		eye_across = across_x ? eye.x : eye.y;
		portal.eye_across = eye_across;
	}
	level_eye_out = out;
	level_eye_across = eye_across - ((passage->across_min + passage->across_max) >> 1);
	portal.outside = out > CORRIDOR_LENGTH + GREY_DOORWAY;
	portal.inside = out < CORRIDOR_LENGTH - GREY_DOORWAY;
	/*
	 * Between the two you're in the doorway: neither (nothing's cut to it, and the city's own
	 * things, its board, its ring of skyline, the roofs' tables, wait until you're through). But
	 * that's a band right across the city, GREY_DOORWAY either side of the doorway's line: the
	 * roofs by the CD block's hub reach it, 2900 to the side of the corridor, and stood on their
	 * edge there the board, the towers and the skyline all went, the pyramid's flat slope over
	 * everything (the user, 2026-11-13: "When up close to edge nearest to pyramid from the
	 * elevator, the pyramid walls and sky city clips out"; hub_edge.steps). Off to the side of
	 * the corridor's width you're not in its doorway: you're out in the city
	 */
	if (!portal.inside && !portal.outside &&
		(eye_across < passage->across_min - GREY_DOORWAY || eye_across > passage->across_max + GREY_DOORWAY))
		portal.outside = true;
	if (!portal.inside && !portal.outside)
		return;
	left_plane = frustum_add_edge(&level_view, grey_point(left, 0), grey_point(left, 1000), in);
	right_plane = frustum_add_edge(&level_view, grey_point(right, 0), grey_point(right, 1000), in);
	sill_plane = frustum_add_edge(&level_view, grey_point(left, 0), grey_point(right, 0), in);
	portal.planes = left_plane | right_plane | sill_plane;
	portal.floor_planes = portal.planes;
	if (level_view.eye.z > 0)
		portal.floor_planes &= ~sill_plane;
	if (eye_across <= passage->across_max)
		portal.floor_planes &= ~right_plane;
	/*
	 * From above the corridor's walls (up the CD block's lift, a tall roof), you look in over
	 * them: the doorway hides none of the floor then. Cut to it still, the floor went and what
	 * stands on it stayed (the user, 2026-11-13: "When at elevator, looking back up at the yard
	 * section, there is no floor in the yard")
	 */
	if (level_view.eye.z > CORRIDOR_TOP_ON_FOOT)
		portal.floor_planes = 0;
}

/*
 * The mirror (play-test 2026-11-09): looking back from the corridor, the hole you broke through is a
 * mirror, and you see yourself in it: as a person now, where riding you were only energy (the
 * cube). It's the standard way: the corridor drawn a second time, reflected in the glass's plane.
 *   - Drawing the world reflected is the same as cutting the world as it is to the view of your eye
 *     reflected in the glass, then reflecting what's left (game/frustum.h, frustum_reflect). So
 *     the second pass is the first's code (the floor, the boxes, the walls) run with level_view
 *     reflected, inside a matrix that reflects the world (level_mirror_matrix)
 *   - It's cut to the glass: its outline's four edges, seen from the reflected eye, take the place
 *     of the screen's four edges (planes 1 .. 4). Everything that's cut by the screen is then cut
 *     by the glass instead, with no change to the code that draws it. The guard band stays
 *   - Everything reflected is beyond the glass, further than anything in front of it: VDP1 draws
 *     far to near, so the reflection lands behind what's this side of it, with no depth buffer
 *   - It's tinted darker and cooler (mirror_colour: no cost to VDP1), so it reads as glass
 * Only from inside the corridor, with the glass in view: from the city it's far and small, and
 * the dark pane (add_breach_pane) stands in for it. The arena's inside is already hidden below
 * the glass's top (arena_culling_begin), so nothing of it is drawn where the reflection goes
 */
#define MIRROR_SHADE 3 // 3 of a channel's 31 steps darker (blue: none): the corridor's already dark,
					   // and a darker glass hid it (5 was near black)
#define MIRROR_NEAR 20 // nearer the glass than this, no reflection (you're at the glass)
// How far out from the glass the reflection's drawn: the start, its rail and duct (corridor.c), and
// no further. Beyond, a near-black wall across the corridor (mirror_far_wall), as if the glass
// darkened with depth. All of it, the stairs, the tower and the city through the far doorway, took
// 41% of a frame near the glass (cpu 104%, 57 fps)
#define MIRROR_DEPTH 2300
/*
 * And less near the glass: three times your distance from it, from MIRROR_DEPTH_NEAR. Walking up to
 * it, the pane fills the screen and the reflection's a second whole view of the corridor, as deep
 * as the first: within ~400 of it the frame took 34-44 fps, the mirror 41-57% (mi), VDP1 not
 * finishing (a black frame now and then: the user, 2026-11-14, "the whole screen glitches out";
 * mirror_slow.steps). Up close the glass shows you and the floor at your feet; past the depth, the
 * dark wall (mirror_far_wall), which moves in with it. A multiply and two compares, once a frame
 */
#define MIRROR_DEPTH_NEAR 700
static int mirror_depth = MIRROR_DEPTH; // this frame's (mirror_decide)
static bool mirror_on = false; // this frame: the glass is in view from the corridor
/*
 * Once you've slid under the duct (corridor.c: the first thing you go under, out 2050 to 2110),
 * the mirror's gone for good: it's a second pass over the corridor, up to 41% of a frame, and from
 * there on it's behind the duct and the rail, a few pixels of it left. The dark pane
 * (add_breach_pane) stands in for it, as from the city. Till you're next on the cycle
 */
#define MIRROR_GONE_OUT 2110
static bool mirror_gone = false;
static int mirror_axis;		   // 0: the corridor runs out along x, 1: along y
static int mirror_at;		   // the glass's plane: that coordinate
static int mirror_shade = 0;   // drawing the reflection: how much darker (0: not)
static frustum mirror_saved;   // level_view, while the reflection's drawn
static grey_portal mirror_saved_portal;
static int mirror_across_min, mirror_across_max; // the corridor's width, while the mirror's on

// The glass's four corners in order round it (floor to the corridor's walls' top, at out 0), and
// a point inside it
static void mirror_pane(const corridor *passage, frustum_point *pane, frustum_point *centre)
{
	const world_point a = corridor_point(passage, 0, passage->across_min);
	const world_point b = corridor_point(passage, 0, passage->across_max);

	pane[0] = grey_point(a, WALL_BOTTOM_Z);
	pane[1] = grey_point(b, WALL_BOTTOM_Z);
	pane[2] = grey_point(b, CORRIDOR_TOP_ON_FOOT);
	pane[3] = grey_point(a, CORRIDOR_TOP_ON_FOOT);
	centre->x = (a.x + b.x) >> 1;
	centre->y = (a.y + b.y) >> 1;
	centre->z = CORRIDOR_TOP_ON_FOOT >> 1;
}

// A flat colour as the glass shows it: red and green MIRROR_SHADE darker, blue as it is:
// darker and cooler (RGB555: red in bits 0 .. 4, green 5 .. 9, blue 10 .. 14)
static jo_color mirror_colour(jo_color colour)
{
	int r, g, b;

	if (mirror_shade == 0)
		return colour;
	r = (colour & 31) - mirror_shade;
	g = ((colour >> 5) & 31) - mirror_shade;
	b = (colour >> 10) & 31;
	r = r < 0 ? 0 : r;
	g = g < 0 ? 0 : g;
	b = b < 1 ? 1 : b; // never all 0 with bit 15: still not see-through
	return (jo_color)(0x8000 | (b << 10) | (g << 5) | r);
}

static void mirror_decide(const corridor *passage)
{
	const world_point origin = corridor_point(passage, 0, 0);
	frustum_point pane[4], centre;
	world_point eye;
	int out;

	mirror_on = false;
	if (!level_view_on || !view_is_on_foot())
	{
		mirror_gone = false; // a new time on foot: it's there again
		return;
	}
	eye.x = (short)level_view.eye.x;
	eye.y = (short)level_view.eye.y;
	out = corridor_out(passage, eye);
	if (out > MIRROR_GONE_OUT)
		mirror_gone = true;
	if (mirror_gone || out < MIRROR_NEAR || out > CORRIDOR_LENGTH)
		return; // not in the corridor, or past the duct
	mirror_axis = corridor_point(passage, 1, 0).x != origin.x ? 0 : 1;
	mirror_at = mirror_axis == 0 ? origin.x : origin.y;
	mirror_across_min = passage->across_min;
	mirror_across_max = passage->across_max;
	mirror_pane(passage, pane, &centre);
	mirror_on = frustum_classify(&level_view, pane, 4, FRUSTUM_SCREEN) != FRUSTUM_OUTSIDE;
	mirror_depth = out * 3;
	mirror_depth = mirror_depth < MIRROR_DEPTH_NEAR ? MIRROR_DEPTH_NEAR : mirror_depth > MIRROR_DEPTH ? MIRROR_DEPTH : mirror_depth;
}

/*
 * Whether a piece of the arena's wall, column a to b, stands in the glass: in its plane, and wholly
 * within the corridor's width. With the mirror drawn there it isn't drawn: the shattered glass was
 * 1 nearer and hid it, but the mirror's reflection is beyond the plane, and a slice of the wall at
 * the hole's edge showed in front of it, a striped post (play-test 2026-11-09). Wholly within, not
 * touching: arena_piece_hidden's runs are halved on the rule that a part of a hidden box is hidden
 */

static bool mirror_in_the_glass(world_point a, world_point b)
{
	const int along_a = mirror_axis == 0 ? a.x : a.y, along_b = mirror_axis == 0 ? b.x : b.y;
	const int across_a = mirror_axis == 0 ? a.y : a.x, across_b = mirror_axis == 0 ? b.y : b.x;
	const int low = across_a < across_b ? across_a : across_b, high = across_a < across_b ? across_b : across_a;

	return mirror_on && along_a == mirror_at && along_b == mirror_at && low >= mirror_across_min - 2 &&
		   high <= mirror_across_max + 2;
}

/*
 * Freeze view (the pause menu; the user, 2026-11-25: "Is there a pause whats drawn and move about
 * option"): paused, the debug camera flies free, and everything's drawn uncut (level_view_on off).
 * With it on, what's drawn is still what your own view sent the frame you paused: the frustum's
 * kept from then and everything's cut and left out by it, so flying round you see the faces your
 * view costs, behind you and behind towers too, and where they're cut. The game's frozen while
 * paused, so nothing it depends on moves
 */
static frustum frozen_view;
static bool frozen_view_kept = false;

const frustum *level_camera(void)
{
	return &level_view;
}

void level_view_begin(const corridor *passage, bool free_camera)
{
	if (!free_camera)
	{
		level_view_on = view_frustum(false, &level_view);
		frozen_view_kept = level_view_on;
		if (level_view_on)
			frozen_view = level_view; // (a copy a frame: 252 bytes)
	}
	else if (frozen_view_kept && settings_on(&game_settings, SETTING_FREEZE_VIEW))
	{
		level_view = frozen_view;
		level_view_on = true;
	}
	else
		level_view_on = view_frustum(free_camera, &level_view);
	portal.inside = portal.outside = false;
	portal.planes = 0;
	mirror_on = false;
	if (passage == JO_NULL || !passage->open || corridor_meshes == JO_NULL)
		return;
	grey_boxes_work_out(passage);
	grey_portal_set(passage);
	mirror_decide(passage);
}

/*
 * SG-9 (game/screen_wall.h; the user, 2026-11-18: "Start SG-9"). Only the boxes' sides near you
 * are looked at: a side further than SCREEN_WALL_NEAR can't cover the screen (a tower's 500 wide,
 * and the screen's sides spread 0.77 a unit out: at 330 one face is just the screen's width). The
 * stairs aren't: far off they're drawn as one ramp, and their open side as a profile, not as their
 * boxes. Sides facing you only, as grey_boxes_add draws them, from their foot (bottom[]) to their
 * top. A few compares a box, and screen_wall_depth for the handful near you: once a frame
 */
#define SCREEN_WALL_NEAR 400
#define SCREEN_WALL_MARGIN 16 // world units past the wall: errs towards drawing
int level_screen_wall = -1;	  // this frame's (level.h: the debug line's sw)

void level_screen_wall_limit(void)
{
	const frustum_point *e = &level_view.eye;
	int nearest = -1;

	if (SCREEN_WALL && level_view_on && view_is_on_foot() && corridor_meshes != JO_NULL && grey_boxes_for != -1)
		for (int i = GREY_STAIRS; i < GREY_BOXES; ++i)
		{
			const grey_box *b = &grey_boxes[i];
			const world_rect *r = &b->rect;
			const bool city = i >= CORRIDOR_BOXES;
			int depth = -1;

			if (e->x < r->x_min - SCREEN_WALL_NEAR || e->x > r->x_max + SCREEN_WALL_NEAR ||
				e->y < r->y_min - SCREEN_WALL_NEAR || e->y > r->y_max + SCREEN_WALL_NEAR || b->height <= e->z)
				continue; // far off, or under your eye (its top's on the screen)
			for (int which = 0; which < 4; ++which)
			{
				const bool along_x = which >= GREY_Y_MIN;
				const int line = which == GREY_X_MIN ? r->x_min : which == GREY_X_MAX ? r->x_max
								 : which == GREY_Y_MIN ? r->y_min : r->y_max;
				const int eye_across = along_x ? e->y : e->x;
				// Facing you: you're on its outside (grey_boxes_add's test)
				const bool facing = (which == GREY_X_MIN || which == GREY_Y_MIN) ? eye_across < line : eye_across > line;
				int bottom = b->bottom[which];
				int d;

				if (!facing)
					continue;
				// (as grey_side_add: with "City sides" off a tower's side stops 900 under your eye)
				if (city && !settings_on(&game_settings, SETTING_CITY_SIDES) && bottom < e->z - 900)
					bottom = e->z - 900;
				d = screen_wall_depth(&level_view, along_x, line, along_x ? r->x_min : r->y_min,
									  along_x ? r->x_max : r->y_max, bottom, b->height);
				if (d >= 0 && (depth < 0 || d < depth))
					depth = d;
			}
			if (depth >= 0 && (nearest < 0 || depth < nearest))
				nearest = depth;
		}
	// jo's depths are the world's over VIEW_WORLD_SCALE (view_push_world_matrix): a shift. -1: none
	_Static_assert(VIEW_WORLD_SCALE == 4, "the depth limit's >> 2 is VIEW_WORLD_SCALE");
	level_screen_wall = nearest;
	jo_3d_set_depth_limit(nearest < 0 ? -1 : (nearest + SCREEN_WALL_MARGIN + VIEW_WORLD_SCALE - 1) >> 2);
}

bool level_mirror_begin(const corridor *passage, const wall_clip_camera *camera, wall_clip_camera *mirrored)
{
	frustum m;
	frustum_plane guard[4];
	frustum_point pane[4], centre;

	if (!mirror_on || camera == JO_NULL)
		return false;
	frustum_reflect(&level_view, mirror_axis, mirror_at, &m);
	/*
	 * The glass's edges in place of the screen's (1 .. 4), the guard band's (5 .. 8) kept. The
	 * doorway's planes (from 9) were the real eye's: grey_portal_set adds the reflected eye's.
	 * But each side only where the glass's edge is inside the screen's: near the glass it's far
	 * bigger than the screen, and the reflection cut to its edges ran far off the screen, VDP1
	 * walking pixels nobody sees and its corners out of its 11-bit range: a garbled or black frame
	 * walking up to it (the user, 2026-11-14: "in some cases, the whole screen glitches out";
	 * mirror_slow.steps, 30 fps at 236 from it). So each glass edge is paired with the screen
	 * edge it faces most nearly (its normal's nearest), and replaces it only if the glass edge's
	 * two corners are inside that screen edge; else the screen's edge is the tighter, and stays
	 */
	for (int k = 0; k < 4; ++k)
		guard[k] = m.planes[5 + k];
	mirror_pane(passage, pane, &centre);
	{
		frustum glass = m; // the glass's four edges, worked out on their own
		bool taken[5] = {false, false, false, false, false};

		glass.count = 1;
		for (int k = 0; k < 4; ++k)
			if (frustum_add_edge(&glass, pane[k], pane[(k + 1) & 3], centre) == 0)
				return false; // the reflected eye's on an edge's line: no reflection this frame
		for (int k = 0; k < 4; ++k)
		{
			const frustum_plane *g = &glass.planes[1 + k];
			int side = 1, best = -0x7FFFFFFF;

			for (int j = 1; j <= 4; ++j)
			{
				const int facing = g->x * m.planes[j].x + g->y * m.planes[j].y + g->z * m.planes[j].z;

				if (facing > best && !taken[j])
				{
					best = facing;
					side = j;
				}
			}
			taken[side] = true;
			if (frustum_distance(&m, side, pane[k]) >= 0 || frustum_distance(&m, side, pane[(k + 1) & 3]) >= 0)
				m.planes[side] = *g; // the glass's edge is the tighter there (or crosses the screen's)
		}
	}
	for (int k = 0; k < 4; ++k)
		m.planes[5 + k] = guard[k];
	m.count = FRUSTUM_PORTAL_FIRST;
	// The near plane's no use to the reflected eye (everything's well in front of it): in its place,
	// the reflection's depth, out up to MIRROR_DEPTH. Every cut has the near plane (planes 0 ..), so
	// everything's cut to it with no change to the code. Its normal points back down the corridor
	// (-dir along the axis, dir the way out goes); it's 0 at out = MIRROR_DEPTH, measured from the eye
	{
		const world_point origin = corridor_point(passage, 0, 0), one = corridor_point(passage, 1, 0);
		const int dir = mirror_axis == 0 ? one.x - origin.x : one.y - origin.y; // 1 or -1
		const int limit = mirror_at + dir * mirror_depth;
		const int eye = mirror_axis == 0 ? m.eye.x : m.eye.y;

		m.planes[FRUSTUM_NEAR].x = mirror_axis == 0 ? -dir * FRUSTUM_ONE : 0;
		m.planes[FRUSTUM_NEAR].y = mirror_axis == 1 ? -dir * FRUSTUM_ONE : 0;
		m.planes[FRUSTUM_NEAR].z = 0;
		m.planes[FRUSTUM_NEAR].offset = -dir * FRUSTUM_ONE * (limit - eye);
	}
	mirror_saved = level_view;
	mirror_saved_portal = portal;
	level_view = m;
	grey_portal_set(passage);
	*mirrored = *camera;
	if (mirror_axis == 0)
	{
		mirrored->eye.x = (short)(2 * mirror_at - camera->eye.x);
		mirrored->forward_x = -camera->forward_x;
	}
	else
	{
		mirrored->eye.y = (short)(2 * mirror_at - camera->eye.y);
		mirrored->forward_y = -camera->forward_y;
	}
	if (object_fog_enabled)
		object_fog_set_camera(mirrored->eye, mirrored->forward_x, mirrored->forward_y);
	mirror_shade = MIRROR_SHADE;
	return true;
}

static void mirror_far_wall(const corridor *passage); // below

void level_mirror_draw(const corridor *passage, const wall_clip_camera *mirrored)
{
	draw_corridor_floor(passage, mirrored);
	draw_corridor_boxes(passage, mirrored);
	mirror_far_wall(passage);
}

void level_mirror_matrix(void)
{
	// A point p goes to 2 x mirror_at - p on the axis: moved so the glass is at 0, flipped, moved back
	if (mirror_axis == 0)
	{
		jo_3d_translate_matrix(mirror_at, 0, 0);
		matrix_scale(-JO_FIXED_1, JO_FIXED_1, JO_FIXED_1);
		jo_3d_translate_matrix(-mirror_at, 0, 0);
	}
	else
	{
		jo_3d_translate_matrix(0, mirror_at, 0);
		matrix_scale(JO_FIXED_1, -JO_FIXED_1, JO_FIXED_1);
		jo_3d_translate_matrix(0, -mirror_at, 0);
	}
}


/*
 * The breach behind you, closed (the user, 2026-11-29: the old cracked glass "needs removing from the
 * game"; and from the corridor's ledge, looking back, "the pink sky comes in ... It would be best to
 * make this black fog from this distance"). Once you're up on foot, the hole you broke through is a
 * near-black pane across the corridor, floor to the corridor walls' top, where the tunnel's back wall
 * (arena_pyramid_add) takes over up to the pyramid's top: dark from the floor to the tunnel's
 * ceiling, as if the fog had closed it. Near the glass the mirror's drawn instead (level_mirror_begin).
 * Until 2026-11-29 this was four textures of shattered glass (64 KB of VDP1 RAM, loaded at the breach)
 */
#define BREACH_PANE JO_COLOR_RGB(8, 8, 18) // as PYRAMID_INSIDE: the pane and the wall over it are one dark
static bool breach_closed = false;

void level_breach_close(void)
{
	breach_closed = true;
}

// The pane: across the hole, just inside the corridor (out 1), floor to the walls' top
static void add_breach_pane(const corridor *passage, const world_point *eye, const wall_clip_camera *camera, int top)
{
	world_point columns[2];

	if (!breach_closed || corridor_out(passage, *eye) <= 0 || mirror_on)
		return; // not closed yet, or you're not in the corridor: nothing to look back at. Or the
				// mirror's drawn there instead (level_mirror_begin)
	// Nor from deep in the city: it's at the corridor's other end, behind its far wall and under
	// its floor from down there. It's drawn with the walls' bands, not cut to the doorway, so it
	// showed in the sky from below the yard (seen in play, 2026-11-13)
	if (city_deep())
		return;
	columns[0] = corridor_point(passage, 1, passage->across_min);
	columns[1] = corridor_point(passage, 1, passage->across_max);
	{
		const int first = block_high.mesh.data.point_count;
		jo_3d_polygon_attribute pane;

		set_corridor_wall_attribute(&pane, BREACH_PANE);
		block_band_add(&block_high, &pane, columns, 1, WALL_BOTTOM_Z, top, camera, CORRIDOR_MIN_FORWARD);
		if (camera != JO_NULL)
			cap_band_tops(&block_high, first, camera);
	}
}

static void draw_corridor_walls(const corridor *passage, const world_rect *view, const world_point *eye,
								const wall_clip_camera *camera, bool cutaway, int rise)
{
	static unsigned int frame = 0; // counts the frames it's drawn: the pulse's clock
	world_point from[CORRIDOR_FACES];
	world_point to[CORRIDOR_FACES];
	jo_3d_polygon_attribute base;
	jo_3d_polygon_attribute body;
	const int top = (WALL_TOP_Z * ((rise * CORRIDOR_WALL_RISE) >> 8)) >> 8;

	const int corridor_frc = jo_time_get_frc(); // the debug line's "co" (utils/perf.h)

	if (level_view_on && view_is_on_foot())
	{
		// On foot, the walls are cut to the view in 3D with the boxes (corridor_walls_add). The pane
		// over the breach behind you keeps the floor-plan cuts (it was textured glass till 2026-11-29)
		if (!cutaway)
		{
			corridor_cone = true;
			add_breach_pane(passage, eye, camera, top);
			corridor_cone = false;
		}
		perf_part_add(PERF_CORRIDOR, corridor_frc);
		return;
	}
	set_corridor_wall_attribute(&base, corridor_pulse(frame += (unsigned)jo_core_get_framerate())); // (fields: input.c, framerate_follow)
	set_corridor_wall_attribute(&body, CORRIDOR_BODY);
	// Sorted by their furthest corner, not their middle: the corridor's walls bound it, so from
	// inside they're behind everything in it. By the middle, a wall piece (250 long) beside the
	// stairs came out nearer than the steps' fronts, and was drawn over their ends: a notch cut
	// out of the stairs where they meet the wall. (SGL's sort is the low 2 bits: SKILLS.md)
	base.sort = (unsigned char)((base.sort & ~3) | JO_3D_SORT_MAX);
	body.sort = (unsigned char)((body.sort & ~3) | JO_3D_SORT_MAX);
	corridor_faces(passage, from, to);
	for (int i = 0; i < CORRIDOR_FACES; ++i)
	{
		// Each face lies along x or along y: its line, where it starts, and which way it runs
		const bool along_x = from[i].y == to[i].y;
		const int start = along_x ? from[i].x : from[i].y;
		const int end = along_x ? to[i].x : to[i].y;
		const int length = end > start ? end - start : start - end;
		world_point columns[ARENA_WALL_COLUMNS_MAX];
		// Whole 250 pieces (corridor.h). A division, but once per face: three a frame
		const int count = run_columns(along_x, along_x ? from[i].y : from[i].x, start, end > start ? 1 : -1,
									  length / (2 * ARENA_PIECE_HALF), view, eye, columns);
		wall_clip_camera low;
		// The pieces this face adds, for cap_band_bottoms and lay_wide_pieces_flat
		const int low_point = block_low.mesh.data.point_count;
		const int low_polygon = block_low.mesh.data.polygon_count;
		const int high_polygon = block_high.mesh.data.polygon_count;

		if (count == 0)
			continue;
		// The glowing base, then the dark glass above it (the cutaway: just the base, as the walls).
		// The base is never more than 5 above the eye: only the body needs its tops cut
		corridor_cone = true;
		upright_lines = true; // flat colours: no texture to turn on its side
		block_band_add(&block_low, &base, columns, count, WALL_BOTTOM_Z, WALL_BASE_TOP_Z,
					   corridor_strip_camera(camera, WALL_BASE_TOP_Z, WALL_BOTTOM_Z, &low),
					   corridor_near_below(WALL_BASE_TOP_Z, WALL_BOTTOM_Z));
		if (!cutaway)
		{
			const int eye = -view_z;
			int first;

			// Looking down, the body below the eye is seen further aside the further below it is
			// (corridor_strip_camera): it's added in bands, each cut as widely as is safe for it:
			// up to CORRIDOR_SPLIT_BELOW under the eye, on up to CORRIDOR_SPLIT_NEAR under it, and
			// the rest (round the eye's height, and above it: near you, that's behind the tilted
			// camera, and keeps the level cut). In one, the part just under the eye beside you went
			// missing: the white floor showed through
			int cuts[4], n = 0;

			cuts[n++] = WALL_BASE_TOP_Z;
			if (camera != JO_NULL && view_look_pitch() > 0)
			{
				if (eye - CORRIDOR_SPLIT_BELOW > cuts[n - 1] && eye - CORRIDOR_SPLIT_BELOW < top)
					cuts[n++] = eye - CORRIDOR_SPLIT_BELOW;
				if (eye - CORRIDOR_SPLIT_NEAR > cuts[n - 1] && eye - CORRIDOR_SPLIT_NEAR < top)
					cuts[n++] = eye - CORRIDOR_SPLIT_NEAR;
			}
			cuts[n++] = top;
			for (int k = 0; k < n - 1; ++k)
			{
				first = block_high.mesh.data.point_count; // the last band's are the ones capped
				block_band_add(&block_high, &body, columns, count, cuts[k], cuts[k + 1],
							   corridor_strip_camera(camera, cuts[k + 1], cuts[k], &low),
							   corridor_near_below(cuts[k + 1], cuts[k]));
				if (camera != JO_NULL)
					cap_band_bottoms(&block_high, first, camera); // each band's its own strip
			}
			if (camera != JO_NULL)
				cap_band_tops(&block_high, first, camera);
		}
		// The far end's wall faces you down the corridor: lying lines, as a box's front
		if (camera != JO_NULL)
		{
			cap_band_bottoms(&block_low, low_point, camera); // the base: one strip
			lay_wide_pieces_flat(&block_low, low_polygon, along_x, camera);
			lay_wide_pieces_flat(&block_high, high_polygon, along_x, camera);
		}
		corridor_cone = false;
		upright_lines = false;
	}
	// The pane over the breach behind you (no upright lines: its corners go top first, as the walls')
	if (!cutaway)
	{
		corridor_cone = true;
		add_breach_pane(passage, eye, camera, top);
		corridor_cone = false;
	}
	perf_part_add(PERF_CORRIDOR, corridor_frc);
}

/*
 * On foot, the arena's walls that can't be seen aren't drawn (game/occluder.h). Looking down the
 * corridor from the city, all of them were drawn behind the corridor's, unseen: 65 polygons, ~22% of
 * the frame, and 30 fps. Two reasons a piece can't be seen, both worked out once a frame:
 *   - it's wholly behind one of the corridor's walls (its two sides, the far end's left half: as
 *     drawn on foot, both faces, WALL_BOTTOM_Z to CORRIDOR_TOP_ON_FOOT): arena_hiders
 *   - it's the square's inside, the eye's outside it, and lower than the walls' tops: every ray
 *     from the eye to it crosses a wall at a height under the tops, so a wall's in the way. All
 *     but where the wall's open: the hole you broke through (the flicker's section, all its pieces
 *     gone), above the glass over its bottom. So the inside is drawn only where it's seen through
 *     that, the doorway's trick again: arena_hole
 * An outer side's face seen from outside isn't the inside: it's only hidden behind the corridor.
 * Not in the iso view, the debug camera or riding (level_view off, or the eye inside the square)
 */
static occluder arena_hiders[CORRIDOR_FACES];
static occluder arena_hole;
static bool arena_culling = false;		 // on foot this frame: the rest is set
static bool arena_inside_hidden = false; // the eye's outside the square and under the walls' tops
static bool arena_hole_open = false;	 // and the hole's open: the inside's seen through arena_hole

static void arena_culling_begin(const corridor *passage, const wall_flicker *flicker, int rise)
{
	const frustum_point e = level_view.eye;
	const int half = arena_half();
	const int top = (WALL_TOP_Z * rise) >> 8;

	arena_culling = false;
	if (!level_view_on || !view_is_on_foot())
		return;
	arena_culling = true;
	arena_inside_hidden = (e.x > half || e.x < -half || e.y > half || e.y < -half) && e.z < top;
	arena_hole_open = false;
	if (arena_inside_hidden && flicker != JO_NULL && flicker->count > 0 && flicker->hidden != 0)
	{
		const wall_side *side = &sides[flicker->side];

		// The pane over the hole (add_breach_pane) is as wide as it (the corridor is the hole's
		// width, whole pieces) and as tall as the corridor's walls: the inside's seen only above it.
		// From the city, the far side's top is below the glass's (it's 16000 further): hidden
		const int glass_top = (WALL_TOP_Z * ((rise * CORRIDOR_WALL_RISE) >> 8)) >> 8;

		// The whole section, even if only some of its pieces are out: a little more than the hole
		occluder_set(&arena_hole, e, side->along_x, side->fixed * half, flicker->along_min,
					 wall_flicker_along_max(flicker), breach_closed ? glass_top : WALL_BOTTOM_Z, top);
		arena_hole_open = true;
	}
	if (passage != JO_NULL && passage->open)
	{
		world_point from[CORRIDOR_FACES], to[CORRIDOR_FACES];

		corridor_faces(passage, from, to);
		for (int i = 0; i < CORRIDOR_FACES; ++i)
		{
			const bool along_x = from[i].y == to[i].y;

			occluder_set(&arena_hiders[i], e, along_x, along_x ? from[i].y : from[i].x, along_x ? from[i].x : from[i].y,
						 along_x ? to[i].x : to[i].y, WALL_BOTTOM_Z, CORRIDOR_TOP_ON_FOOT);
		}
	}
	else
		for (int i = 0; i < CORRIDOR_FACES; ++i)
			arena_hiders[i].on = false;
}

// Whether the piece of wall from column a to b, z_bottom to z_top, can't be seen (above). inside:
// it's the square's inside
static bool arena_piece_hidden(world_point a, world_point b, int z_bottom, int z_top, bool inside)
{
	frustum_point centre, half;

	if (!arena_culling)
		return false;
	if (mirror_in_the_glass(a, b))
		return true;
	centre.x = (a.x + b.x) >> 1;
	centre.y = (a.y + b.y) >> 1;
	centre.z = (z_bottom + z_top) >> 1;
	// Rounded down, a half could be a unit short: one more keeps it the whole piece or more
	half.x = ((a.x > b.x ? a.x - b.x : b.x - a.x) >> 1) + 1;
	half.y = ((a.y > b.y ? a.y - b.y : b.y - a.y) >> 1) + 1;
	half.z = ((z_top - z_bottom) >> 1) + 1;
	if (inside && arena_inside_hidden && (!arena_hole_open || !occluder_shows(&arena_hole, centre, half)))
		return true;
	for (int i = 0; i < CORRIDOR_FACES; ++i)
		if (occluder_hides(&arena_hiders[i], centre, half))
			return true;
	return false;
}

static void arena_pyramid_add(const corridor *passage); // below, with the faces it's made of

void draw_arena_walls(const world_rect *view, const world_point *eye, const wall_clip_camera *camera, bool cutaway,
					  int rise, const wall_flicker *flicker, const corridor *passage)
{
	if (rise <= 0)
		return; // still flat in the floor
	// The blocks' bands take the flicker's pieces as well as the blocks' faces: filled by both,
	// then drawn once
	int frc = jo_time_get_frc(); // the debug line's "ar" (utils/perf.h)

	block_band_begin(&block_low);
	block_band_begin(&block_high);
	arena_culling_begin(passage, flicker, rise);
	if (view_is_on_foot() && passage != JO_NULL && passage->open)
	{
		/*
		 * On foot: the pyramid's faces, not the arena's walls piece by piece (arena_pyramid_add).
		 * Paused too (the debug camera): till 2026-11-29 this went by level_view_on, off while
		 * paused, and the arena's walls stood up round the corridor again, the user: "the sides of the
		 * arena are showing". You've left the arena: they're not drawn again till you're riding
		 */
		arena_pyramid_add(passage);
		strip_seen = STRIP_SEEN_ALL;
		perf_part_add(PERF_ARENA, frc);
		draw_corridor_walls(passage, view, eye, camera, cutaway, rise);
		// The pane over the breach (add_breach_pane) is in the bands: drawn here too. Till 2026-11-29
		// this returned without drawing them, so on foot the breach was open, VDP2's sky through it
		frc = jo_time_get_frc();
		block_band_draw(&block_high);
		perf_part_add(PERF_BANDS, frc);
		return;
	}
	for (int s = 0; s < 4; ++s)
	{
		// From outside, a side's outer face is seen if the eye's beyond its line; else it's its
		// inner face, the square's inside
		const int eye_across = sides[s].along_x ? level_view.eye.y : level_view.eye.x;

		if (arena_culling && camera != JO_NULL && !cutaway)
			strip_seen = eye_across * sides[s].fixed > arena_half() ? STRIP_OUTSIDE : STRIP_INSIDE;
		// Cutaway: the south and west walls stand between the iso camera (which sits on the +x, +y
		// side of the cycle) and the cycle. Full height they'd hide it, and their tops would rise
		// behind the camera. Just the glowing base, lower than the cycle, still marks the edge
		draw_side(&sides[s], s, view, eye, camera, cutaway && sides[s].fixed > 0, rise, flicker);
	}
	if (arena_culling && camera != JO_NULL && !cutaway)
		strip_seen = STRIP_INSIDE; // the blocks stand inside the square
	draw_blocks(view, eye, camera, cutaway, rise);
	strip_seen = STRIP_SEEN_ALL; // the corridor's walls and glass, below, are all drawn
	perf_part_add(PERF_ARENA, frc);
	if (passage != JO_NULL && passage->open)
		draw_corridor_walls(passage, view, eye, camera, cutaway, rise);
	frc = jo_time_get_frc();
	block_band_draw(&block_low);
	block_band_draw(&block_high);
	perf_part_add(PERF_BANDS, frc);
}

// A flat coloured quad's attribute, as jo_3d_set_mesh_polygon_color sets one, but sorted by its
// nearest corner (in front of everything round it) or its furthest (behind everything)
static void set_surround_attribute(jo_3d_polygon_attribute *a, jo_color colour, bool in_front)
{
	a->plane = JO_3D_DUAL_PLANE;
	a->sort = (in_front ? JO_3D_SORT_MIN : JO_3D_SORT_MAX) | ((JO_VDP1_POLYGON >> 16) & 0x1c) | JO_3D_NO_OPTION;
	a->texture_id = JO_3D_NO_TEXTURE;
	a->draw_mode = (JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((JO_VDP1_POLYGON >> 24) & 0xc0);
	a->color = colour;
	a->gouraud_table = 0;
	a->direction = JO_VDP1_POLYGON & 0x3f;
}

void draw_arena_surround(int rise, bool cutaway)
{
	surround_piece pieces[SURROUND_PIECES];
	// Its height: level with the walls' tops, rising with them. In the iso cutaway the south and
	// west walls are just their glowing base, so the ground behind them is as low
	const int top = (WALL_TOP_Z * rise) >> 8;
	world_point top_quad[4];
	world_point base_quad[4];
	// Where the camera sees each height (view.h): false when it can't see that height's top
	const bool top_seen = view_floor_quad(top, top_quad);
	const bool base_seen = cutaway && view_floor_quad(WALL_BASE_TOP_Z, base_quad);
	const int half = arena_half();
	world_point eye;
	int points = 0;
	int quads = 0;

	if (!top_seen && !base_seen)
		return; // in 1st person, the camera's always under it: nothing to work out
	eye.x = (short)view_x;
	eye.y = (short)view_y;
	surround_pieces(half, pieces);
	for (int p = 0; p < SURROUND_PIECES; ++p)
	{
		const bool low = cutaway && (pieces[p].side == SURROUND_SOUTH || pieces[p].side == SURROUND_WEST);
		const bool in_front = surround_in_front(pieces[p].side, eye, half);
		const jo_color colour = pieces[p].rim ? SURROUND_GLOW : SURROUND_GROUND;
		const jo_fixed z = jo_int2fixed(low ? WALL_BASE_TOP_Z : top);
		world_point corners[SURROUND_CLIP_MAX];
		unsigned char fog_levels[SURROUND_CLIP_MAX];
		int n;

		if (low ? !base_seen : !top_seen)
			continue;
		n = surround_clip(&pieces[p].area, low ? base_quad : top_quad, corners);
		if (n == 0)
			continue; // not on the screen
		for (int i = 0; i < n; ++i)
		{
			surround_points[points + i].x = jo_int2fixed(corners[i].x);
			surround_points[points + i].y = jo_int2fixed(corners[i].y);
			surround_points[points + i].z = z;
			fog_levels[i] = object_fog_enabled ? (unsigned char)object_fog_level(corners[i].x, corners[i].y) : 0;
		}
		// The fan: (0 1 2 3), (0 3 4 5), (0 5 6 7); past the last corner, the last again
		for (int k = 1; k < n - 1; k += 2)
		{
			jo_3d_polygon *q = &surround_polygons[quads];
			jo_3d_polygon_attribute *a = &surround_attributes[quads];
			int c2 = k + 1;
			int c3 = k + 2 < n ? k + 2 : n - 1;

			q->vertices[0] = (unsigned short)points;
			q->vertices[1] = (unsigned short)(points + k);
			q->vertices[2] = (unsigned short)(points + c2);
			q->vertices[3] = (unsigned short)(points + c3);
			set_surround_attribute(a, colour, in_front);
			if (object_fog_enabled)
				object_fog_set_quad(a, fog_levels[0], fog_levels[k], fog_levels[c2], fog_levels[c3]);
			++quads;
		}
		points += n;
	}
	if (quads == 0)
		return;
	surround_mesh.data.point_count = (unsigned short)points;
	surround_mesh.data.polygon_count = (unsigned short)quads;
	jo_3d_mesh_draw(&surround_mesh);
}

// A tile at least this far in front of the camera all over is drawn as it is. Nearer, it's cut to
// what the camera sees (corridor_clip): uncut, a tile 64 in front had corners hundreds of pixels
// off the screen's side, and VDP1 walks every off-screen pixel of a polygon too
#define GLASS_MIN_FORWARD 250
// Tiles further ahead than this aren't drawn one by one: past it the floor's one plain quad of
// glass (in the fog, a hexagon's edges no longer show). Every tile would be 300 polygons
#define GLASS_DETAIL 2000

/*
 * Where a tile stands from the 1st person camera, from its centre (every corner is within
 * CORRIDOR_HEX_R of it): 0 to leave it out (behind the camera, wholly off to one side, or past
 * the detail), 1 to draw it as it is (wholly well in front), 2 to cut it to the screen first (it's
 * at your feet). One dot product and one cross product, 32-bit, no division: cutting every tile
 * every frame (64-bit sums) took half a frame. Only the few at your feet are cut now
 */
static int glass_tile_place(const wall_clip_camera *camera, world_point centre, int below_reach)
{
	const int dx = centre.x - camera->eye.x;
	const int dy = centre.y - camera->eye.y;
	const int forward = ASR(dx * camera->forward_x + dy * camera->forward_y, 10);
	const int side = ASR(dx * camera->forward_y - dy * camera->forward_x, 10);
	// The view's half width there, and wider looking down from up high (below_reach)
	const int reach = (ASR((forward > 0 ? forward : 0) * camera->view_width, 4)) + below_reach;

	if (forward + CORRIDOR_HEX_R < 0 || forward > GLASS_DETAIL)
		return 0;
	if ((side < 0 ? -side : side) > reach + CORRIDOR_HEX_R + GLASS_MIN_FORWARD)
		return 0;
	return forward - CORRIDOR_HEX_R >= GLASS_MIN_FORWARD ? 1 : 2;
}

// A convex polygon of glass on the floor, added to the mesh as a fan, as the surround's: (0 1 2 3),
// (0 3 4 5) ...; past the last corner, the last again. The first (the far glass, or the first tile)
// is sorted by its furthest corner: the floor, behind everything stood on it. Every one after
// (on_top) is JO_3D_SORT_PREVIOUS: drawn straight after the one before, so the tiles always lie over it
// (by their own depths, a tile and the floor under it could sort either way). Returns false when
// there's no room left
// fog: GLASS_FOG_CORNERS for a fog level worked out at each corner (Gouraud: the far glass, a
// long quad), or the one level for all of it (a tile: drawn in that darker colour, no Gouraud.
// Per corner, every tile cost six fog levels and two Gouraud tables written into VDP1 RAM while
// VDP1 was drawing: the floor took a third of the frame down the corridor)
#define GLASS_FOG_CORNERS (-1)
static bool add_glass(const world_point *corners, int n, jo_color colour, int fog, bool on_top, int *points, int *quads)
{
	colour = mirror_colour(colour);
	unsigned char fog_levels[CORRIDOR_CLIP_MAX];

	if (*points + n > CORRIDOR_POINTS_MAX || *quads + (n - 1) / 2 > CORRIDOR_QUADS_MAX)
		return false;
	if (fog > 0)
		colour = object_fog_flat_colour(colour, fog);
	for (int i = 0; i < n; ++i)
	{
		corridor_points[*points + i].x = jo_int2fixed(corners[i].x);
		corridor_points[*points + i].y = jo_int2fixed(corners[i].y);
		corridor_points[*points + i].z = JO_FIXED_0; // on the floor
		if (fog == GLASS_FOG_CORNERS)
			fog_levels[i] = object_fog_enabled ? (unsigned char)object_fog_level(corners[i].x, corners[i].y) : 0;
	}
	for (int k = 1; k < n - 1; k += 2)
	{
		jo_3d_polygon *q = &corridor_polygons[*quads];
		jo_3d_polygon_attribute *a = &corridor_attributes[*quads];
		const int c2 = k + 1;
		const int c3 = k + 2 < n ? k + 2 : n - 1;

		q->vertices[0] = (unsigned short)*points;
		q->vertices[1] = (unsigned short)(*points + k);
		q->vertices[2] = (unsigned short)(*points + c2);
		q->vertices[3] = (unsigned short)(*points + c3);
		set_surround_attribute(a, colour, false);
		if (on_top || k > 1)
			a->sort = (unsigned char)((a->sort & ~3) | JO_3D_SORT_PREVIOUS); // the sort is the low 2 bits (as main.c's cube)
		if (object_fog_enabled && fog == GLASS_FOG_CORNERS)
			object_fog_set_quad(a, fog_levels[0], fog_levels[k], fog_levels[c2], fog_levels[c3]);
		++*quads;
	}
	*points += n;
	return true;
}

/*
 * Drawing the corridor and the city on foot: every face cut to this frame's view (level_view) in
 * 3D, one polygon each, by the same few lines (level_face_add). A face is a convex polygon of up to
 * 8 corners; cut, it has up to FRUSTUM_POLY_MAX, and it's added as a fan of quads (0 1 2 3),
 * (0 3 4 5) ...; past the last corner, the last again. Two meshes, each rewritten every frame (their
 * arrays in Work RAM's memory, corridor_memory): the boxes' and walls' (grey_out), and the glass
 * floor's (glass_out), whose polygons are chained to keep their order (draw_glass_floor)
 */
typedef struct
{
	jo_pos3D_fixed *points;
	jo_3d_polygon *polygons;
	jo_3d_polygon_attribute *attributes;
	int point_count, quad_count;
	int points_max, quads_max;
	/*
	 * The view its faces are cut to: JO_NULL, level_view. A landmark's faces are cut by one more
	 * plane (landmark_ring_cut), in a copy of the view: level_view isn't changed while the slave
	 * may be reading it (2026-11-24: the master had waited for the slave before the sky, ~16% of
	 * its frame in the bank's middle, so that the cut could go into level_view itself)
	 */
	const frustum *view;
} level_mesh;
static level_mesh grey_out, glass_out;
static jo_3d_mesh grey_mesh;

static void level_mesh_begin(level_mesh *m, jo_pos3D_fixed *points, jo_3d_polygon *polygons, jo_3d_polygon_attribute *attributes, int points_max,
							 int quads_max)
{
	m->points = points;
	m->polygons = polygons;
	m->attributes = attributes;
	m->point_count = m->quad_count = 0;
	m->points_max = points_max;
	m->quads_max = quads_max;
	m->view = JO_NULL;
}

// How a face is fogged: not at all, by its colour (one level for it all, its nearest corner's: no
// Gouraud table written into VDP1 RAM while VDP1 draws), or a level at each corner (Gouraud: long
// faces, the corridor's walls, whose far end is far deeper in the fog than their near one)
#define LEVEL_FOG_NONE 0
#define LEVEL_FOG_FLAT 1
#define LEVEL_FOG_CORNERS 2
/*
 * Or flat, but never past LEVEL_FOG_CAP: far off it stays a dim shape against the black, not lost
 * in it. Up the CD block's lift the city below (the user, 2026-11-18: "you cannot see much of the
 * city") and the watchdogs over it: they're fogged alike (level_fog_capped), so a far drone fades
 * as much as the roofs it patrols ("the watchdogs are very visible - but the city paths which they
 * patrol isn't. The balance is not right"). 9 of the 16 levels: ~40% of its colour left
 */
#define LEVEL_FOG_CAPPED 3
#define LEVEL_FOG_CAP 9

int level_fog_capped(int x, int y)
{
	int level;

	if (!object_fog_enabled)
		return 0;
	level = object_fog_level(x, y);
	return level > LEVEL_FOG_CAP ? LEVEL_FOG_CAP : level;
}

/*
 * One face (n corners in order round it) into mesh m, cut by the planes in `planes` (0: none, as
 * it is: level_planes_box or level_planes_rect worked them out), flat colour, sorted by `sort`
 * (JO_3D_SORT_CENTER, JO_3D_SORT_MAX, JO_3D_SORT_PREVIOUS). lie: a side (LB, LT, RT, RB) to be filled with lying lines (level_side_lies): listed from its top left instead, the same way
 * round, before it's cut. The cut keeps the order round, starting where it started, so a wide front
 * cut at the screen's edge still lies. Returns false if nothing of it was added
 */
/*
 * A face with a texture (texture: the attribute to copy into its quads; JO_NULL, a flat colour).
 * VDP1 has no UV coordinates: it stretches the whole texture over each quad, its top-left on the
 * quad's first corner, its top-right on the second. So which corner comes first decides which way
 * up the texture is. Two things here move the first corner:
 *   - lie turns the corners (LB, LT, RT, RB becomes LT, RT, RB, LB): the texture turns a quarter.
 *     The caller gives the copy of its texture for that (tools/make_deco.py: *_U and *_L)
 *   - frustum_clip keeps the corners' order, but where corner 0 is cut off the list starts at
 *     another one: a side cut by the screen's right edge came out B', LB, LT, T'. So a cut quad is
 *     turned back to start at the corner nearest the first one asked for. A cut that leaves more
 *     than 4 corners would be a fan of quads each with the whole texture: it's cut again without
 *     the screen's top and bottom, or drawn in its flat colour (below)
 * A textured face's fog is Gouraud at its corners (VDP1 ignores a textured quad's colour). Its
 * colour is still what it's drawn in if it can't be drawn textured (below)
 */
static bool level_face_textured(level_mesh *m, const frustum_point *corners, int n, unsigned planes, jo_color colour,
								int fog, int sort, bool lie, const jo_3d_polygon_attribute *texture)
{
	colour = mirror_colour(colour); // unchanged but in the mirror
	frustum_point cut[FRUSTUM_POLY_MAX];
	frustum_point turned[4];
	unsigned char levels[FRUSTUM_POLY_MAX];
	const frustum_point *p = corners;
	const int first = m->point_count;

	if (lie)
	{
		for (int k = 0; k < 4; ++k)
			turned[k] = corners[(k + 1) & 3]; // LT, RT, RB, LB
		corners = p = turned;
	}
	if (planes == FRUSTUM_OUTSIDE)
		return false;
	const bool asked_four = n == 4; // (frustum_quad_turn matches a quad to a quad)

	if (planes != 0)
	{
		const int asked = n;

		n = frustum_clip(m->view != JO_NULL ? m->view : &level_view, planes, corners, n, cut);
		p = cut;
		/*
		 * Textured, and cut into more than 4 corners: the screen's top or bottom crossed the
		 * quad's top or foot partway along (a roof edge going off the screen), and the fan of
		 * quads, each with the whole texture, leaned the piers over (2026-11-24). Or into 3: the
		 * screen's bottom across a side's near end, dipping below the view, left a triangle under
		 * the roof's edge with the whole texture on it, the piers lying along the edge (the user,
		 * 2026-11-25: "Walking along a city wall causes the texture to rotate as you near the end
		 * of the wall"; wall_along.steps, painted by path to find it). Cut again without the top
		 * and bottom (left, right and near cut a wall upright: jo cuts what's left past VDP1's
		 * reach, in tiles). Still not 4: drawn in the flat colour, whole or not at all
		 */
		if (texture != JO_NULL && n != 4 && n >= 3) // (under 3: nothing of it in view)
		{
			n = frustum_clip(m->view != JO_NULL ? m->view : &level_view, planes & ~(FRUSTUM_TOP_BOTTOM | (FRUSTUM_TOP_BOTTOM << 4)),
							 corners, asked, cut);
			if (n != 4)
				texture = JO_NULL;
		}
	}
	if (n < 3 || m->point_count + n > m->points_max || m->quad_count + (n - 1) / 2 > m->quads_max)
		return false; // gone, or no room left: a face far off missing for a frame, not a crash
	if (texture != JO_NULL && p == cut && n == 4)
	{
		// Started where the quad asked for starts (game/frustum.h, frustum_quad_turn: all four corners
		// matched, not only the first, which turned a near side's piers over)
		const int best = n == 4 && asked_four ? frustum_quad_turn(corners, cut) : 0;

		for (int k = 0; k < 4; ++k)
			turned[k] = cut[(k + best) & 3];
		p = turned; // (corners may point at turned too, but it's done with: only p is read below)
	}
	if (texture != JO_NULL && fog != LEVEL_FOG_NONE)
		fog = LEVEL_FOG_CORNERS;
	if (fog != LEVEL_FOG_NONE && object_fog_enabled)
	{
		int nearest = 255;
		// One level for a flat quad: its two columns' (corners 0 and 2 are one in each, listed
		// upright or lying), the fog going by the distance along the floor
		const int step = (fog == LEVEL_FOG_FLAT || fog == LEVEL_FOG_CAPPED) && n == 4 ? 2 : 1;

		for (int k = 0; k < n; k += step)
		{
			levels[k] = (unsigned char)object_fog_level(p[k].x, p[k].y);
			if (levels[k] < nearest)
				nearest = levels[k];
		}
		if (fog == LEVEL_FOG_CAPPED && nearest > LEVEL_FOG_CAP)
			nearest = LEVEL_FOG_CAP;
		if (fog == LEVEL_FOG_FLAT || fog == LEVEL_FOG_CAPPED)
			colour = object_fog_flat_colour(colour, nearest);
	}
	else
		fog = LEVEL_FOG_NONE;
	for (int k = 0; k < n; ++k)
	{
		m->points[first + k].x = jo_int2fixed(p[k].x);
		m->points[first + k].y = jo_int2fixed(p[k].y);
		m->points[first + k].z = jo_int2fixed(p[k].z);
	}
	for (int k = 1; k < n - 1; k += 2)
	{
		jo_3d_polygon *q = &m->polygons[m->quad_count];
		jo_3d_polygon_attribute *a = &m->attributes[m->quad_count];
		const int last = k + 2 < n ? k + 2 : n - 1;

		q->normal.x = JO_FIXED_0; // unused: unlit, both faces drawn
		q->normal.y = JO_FIXED_0;
		q->normal.z = JO_FIXED_1;
		q->vertices[0] = (unsigned short)first;
		q->vertices[1] = (unsigned short)(first + k);
		q->vertices[2] = (unsigned short)(first + k + 1);
		q->vertices[3] = (unsigned short)(first + last);
		if (texture != JO_NULL)
			*a = *texture;
		else
			set_corridor_wall_attribute(a, colour);
		a->sort = (unsigned char)((a->sort & ~3) | sort); // the sort is the low 2 bits (SKILLS.md)
		if (fog == LEVEL_FOG_CORNERS)
			object_fog_set_quad(a, levels[0], levels[k], levels[k + 1], levels[last]);
		++m->quad_count;
	}
	m->point_count += n;
	return true;
}

// A face in a flat colour (level_face_textured, without a texture)
static bool level_face_add(level_mesh *m, const frustum_point *corners, int n, unsigned planes, jo_color colour, int fog,
						   int sort, bool lie)
{
	return level_face_textured(m, corners, n, planes, colour, fog, sort, lie, JO_NULL);
}

/*
 * Whether a side, uncut (corners LB, LT, RT, RB), is filled with fewer lines lying than upright
 * (block_band_add, lay_wide_pieces_flat: the same rule, for the same reasons). On the screen a
 * column h tall at depth d is h x F / d pixels (F, 160 at 90 degrees: about the same on foot), and
 * its two ends, s0 and s1 aside, are |s1 / d1 - s0 / d0| x F apart. Times d0 x d1 / F, both:
 * column 0's h x d1, column 1's h x d0, the width |s1 x d0 - s0 x d1|. Lying when it's square on
 * to you (its columns within 5:4), wider than tall, and upright would be over 80 lines (F / 2:
 * the width x 2 over d0 x d1). Depths and asides are along the camera's own directions, so it holds
 * looking up or down too. Only within 4096: the products stay in 32 bits, and further off no front
 * is that big. And only a face across your view: one running along it (the camera's forward along
 * the face over half) has no part square on to you, and isn't measured at all
 */
static bool level_side_lies(const frustum_point *c)
{
	const frustum *v = &level_view;
	const int along = c[0].x != c[3].x ? v->forward[0] : v->forward[1]; // x1024
	int dx0, dy0, dx1, dy1, d0, d1, s0, s1, wide;

	if (along > 512 || along < -512)
		return false;
	dx0 = c[0].x - v->eye.x;
	dy0 = c[0].y - v->eye.y;
	dx1 = c[3].x - v->eye.x;
	dy1 = c[3].y - v->eye.y;
	d0 = ASR(dx0 * v->forward[0] + dy0 * v->forward[1] + (c[0].z - v->eye.z) * v->forward[2], 10);
	d1 = ASR(dx1 * v->forward[0] + dy1 * v->forward[1] + (c[3].z - v->eye.z) * v->forward[2], 10);
	if (d0 <= 0 || d1 <= 0 || d0 > 4096 || d1 > 4096)
		return false;
	if ((d0 > d1 ? d0 : d1) * 4 > (d0 > d1 ? d1 : d0) * 5)
		return false; // tapered: upright
	s0 = ASR(dx0 * v->right[0] + dy0 * v->right[1], 10);
	s1 = ASR(dx1 * v->right[0] + dy1 * v->right[1], 10);
	wide = s1 * d0 - s0 * d1;
	if (wide < 0)
		wide = -wide;
	return (c[1].z - c[0].z) * (d0 > d1 ? d1 : d0) < wide && wide * 2 > d0 * d1;
}

// The corners of a side on the line along_x ? y = line : x = line, from `from` to `to` along it,
// bottom to top: LB, LT, RT, RB
static void level_side_corners(bool along_x, int line, int from, int to, int bottom, int top, frustum_point *c)
{
	for (int k = 0; k < 4; ++k)
	{
		const int along = k < 2 ? from : to;

		c[k].x = along_x ? along : line;
		c[k].y = along_x ? line : along;
		c[k].z = (k == 1 || k == 2) ? top : bottom;
	}
}

// A top's grey: GREY_TOP at the corridor's floor and above, darker the lower it is (a step of 1 in
// 255 every 4 units down, to 100 darker), so the city's roofs one below another read apart: all one
// grey, the street between two looked like more roof
static jo_color grey_top_colour(int height)
{
	const int dim = height >= 0 ? 0 : (-height >> 2) > 100 ? 100 : (-height >> 2);

	return JO_COLOR_RGB(150 - dim, 150 - dim, 164 - (dim >> 1));
}

static unsigned level_planes_rect(const frustum_point *a, const frustum_point *b, unsigned planes); // below

/*
 * The roofs the watchdog drone's scan line lights this frame (drone_draw_prepare: game/drone.h,
 * drone_scan_lit), each the lit part of one roof, and their colour. The city's roof tops are drawn
 * as faces of their own (grey_boxes_add), and VDP1 has no depth: a lit part drawn on its own would
 * be sorted by its own middle, against the roof's, and could come out under it. So each is added
 * straight after its roof, chained to it (JO_3D_SORT_PREVIOUS), cut to the view as the roof is
 */
static drone_box scan_lit[DRONE_LIT_MAX];
static int scan_lit_count = 0;
static jo_color scan_lit_colour;

static skyline city_skyline; // this frame's towers that hide others (game/skyline.h)
// What the roof you stand on hides this frame (game/floor_hides.h): below a height for each upright
// column past it, worked out from where you look. Nothing when you're not on a roof
static floor_hides stand_floor;

/*
 * Whether a box in the world (its middle, and half its size each way) could be seen this frame: in
 * the view, and in the city not wholly behind a nearer, taller tower (the skyline the towers have
 * just been drawn by: so only after draw_corridor_boxes). For things drawn on their own (the
 * drone): jo transforms a mesh's every point whether any of it's on screen or not
 */
bool level_box_seen(frustum_point centre, frustum_point half)
{
	if (!level_view_on)
		return true;
	if (frustum_classify_box(&level_view, centre, half, FRUSTUM_SCREEN) == FRUSTUM_OUTSIDE)
		return false;
	if (portal.outside && city_skyline.count > 0)
	{
		const skyline_box b = {(short)(centre.x - half.x), (short)(centre.x + half.x), (short)(centre.y - half.y),
							   (short)(centre.y + half.y), (short)(centre.z + half.z)};

		if (skyline_hides(&city_skyline, &b))
			return false;
	}
	return true;
}

void level_scan_set(const drone_box *lit, int count, jo_color colour)
{
	scan_lit_count = count < DRONE_LIT_MAX ? count : DRONE_LIT_MAX;
	for (int i = 0; i < scan_lit_count; ++i)
		scan_lit[i] = lit[i];
	scan_lit_colour = colour;
}

// After roof r (at height) has been added: the lit parts on it, chained after it
static void scan_lit_add(level_mesh *m, const world_rect *r, int height, unsigned planes)
{
	for (int i = 0; i < scan_lit_count; ++i)
	{
		const drone_box *l = &scan_lit[i];

		if (l->top != height || l->x_min < r->x_min || l->x_max > r->x_max || l->y_min < r->y_min || l->y_max > r->y_max)
			continue;
		{
			const frustum_point c[4] = {{l->x_min, l->y_min, height}, {l->x_max, l->y_min, height}, {l->x_max, l->y_max, height},
										{l->x_min, l->y_max, height}};

			level_face_add(m, c, 4, planes != 0 ? level_planes_rect(&c[0], &c[2], planes) : 0, scan_lit_colour,
						   LEVEL_FOG_NONE, JO_3D_SORT_PREVIOUS, false);
		}
	}
}


static bool grey_stairs_profiled(int i, bool along_x, int line); // below

// One side of box i: from what hides its foot (bottom: grey_side_bottom) to its top. test: the
// planes to test it against (0: its box is wholly in view, so it is too)
/*
 * A city tower's sides ended 900 below the eye, not at the ground 3000 down: below that
 * the background's black (the VDP2 floor's off on foot), so the towers drop away into the dark, as
 * the plan has it ("the drop feels endless"). With 84 towers, sides to the ground nearly all reached
 * past the screen's bottom and were cut there, in 3D, two divisions each: the boxes took 83% of a
 * frame from the entry (play-test 2026-11-09). Ending higher, most stay inside the screen and its
 * guard band, uncut, and VDP1 has less to fill.
 * Since then the circuit board's under them (game/board.h, the VDP2 floor): ended in the air,
 * they'd float over it. So they go down to the ground again (2026-11-13), and what ends them is
 * the screen's bottom (the slopes, below: added after the depth, it does the same job, a multiply
 * a side, no cut)
 */
// (0: ended 900 under the eye, as before. Filmed both ways at the hub, hub.steps: no difference
// that the films' own run-to-run swing, 36-60 fps view by view, didn't swamp)
// (the pause menu's "City sides": game/settings.h)
/*
 * And they end where the screen does. Down in the city (the CD block's hub, 1400 down) nearly every
 * tower stands a thousand or more above you: each side reached far past the screen's top, was cut
 * there in 3D, and VDP1 was handed the lot: looking back across the city, cpu 200% and VDP1 not
 * finishing, the roof at your feet (the nearest thing, so drawn last) left half filled, a wedge
 * (play-test 2026-11-12). The view can only see so steeply up and down (frustum_slopes, once a
 * pass): a side whose far end is D along the floor from the eye can't be seen above
 * eye.z + D x up. So its top comes down to there and its foot up, a multiply each, and it's
 * still a rectangle: mostly no cut at all
 */
static int city_slope_up = FRUSTUM_STEEP, city_slope_down = -FRUSTUM_STEEP;

// Whether city box i can be seen from where you stand: seen is the patch's row of city_seen
// (NULL: no table here, everything can)
static bool grey_city_seen(const unsigned char *seen, int i)
{
	// The rows are in the boxes' own order (city.h, city_seen_bit): box i's bit is its place among
	// the city's boxes. Before, each read went through grey_city_order to the tower first
	const unsigned int bit = (unsigned int)(i - CORRIDOR_BOXES);

	// (a mask from a table, not a shift by bit & 7: a variable count is a call on the SH-2,
	// utils/fastmath.h; up to ~600 reads a frame)
	return seen == JO_NULL || BIT_SET(seen[bit >> 3], bit & 7);
}

static skyline_box grey_skyline_box(const grey_box *b)
{
	const skyline_box box = {(short)b->rect.x_min, (short)b->rect.x_max, (short)b->rect.y_min, (short)b->rect.y_max, (short)b->height};

	return box;
}

// No less than how far (x, y) is from the eye along the floor: the longer of the two ways plus
// half the shorter (at most 12% over, never under: no square root)
static int city_reach(int x, int y)
{
	int dx = x - level_view.eye.x, dy = y - level_view.eye.y;

	if (dx < 0)
		dx = -dx;
	if (dy < 0)
		dy = -dy;
	return dx > dy ? dx + (dy >> 1) : dy + (dx >> 1);
}

int level_reach(int x, int y)
{
	return city_reach(x, y);
}

/*
 * tall: the screen's top and bottom planes, if the tower's box crosses them and they were left
 * out of `test` (grey_boxes_add). A city tower's side is ended where the view does (the slopes,
 * below), so it can't reach far past the screen's top or bottom: unless it's close, when its near
 * end is much nearer than the far end the trim goes by. So a side whose far end is no more than
 * half as far again as its near end isn't tested against those two planes at all: trimmed, it's
 * within the guard band, where nothing's cut. Deep in the city every tower crosses them (they
 * stand from 3000 below to far above you), and testing every tower and then every face against
 * them, twice a face, was most of the boxes' 50% of a frame at the CD block's hub (2026-11-13)
 */
/*
 * The orange along a textured tower's roof edge (the user, 2026-11-24: "Can you add some orange?
 * Maybe around the roof edge?"): the top CITY_CORNICE of the side, a strip of its own in a flat
 * colour. Not in the piers' texture: the side's top is trimmed to the screen's whenever the roof's
 * edge is above it, and a line drawn at the texture's top would slide down the wall with the trim.
 * The side stops under the strip, so the two never overlap (two faces in one plane flicker)
 */
#define CITY_CORNICE 20
// Its orange, as 0-255 channels (city_cornice_colour fades it into the piers' body colour)
#define CITY_CORNICE_R 255
#define CITY_CORNICE_G 120
#define CITY_CORNICE_B 24
#define CITY_PIERS_BODY_R 8 // tools/make_deco.py's BODY
#define CITY_PIERS_BODY_G 10
#define CITY_PIERS_BODY_B 30
/*
 * Only on a side nearer than this. Every face costs the CPUs at 60 fps (clipped, transformed and
 * sorted, ~0.8% of a frame each): within 2000 the strips were 29 faces more looking out from the CD
 * block's hub (bench "hub q2" x12: cpu 108% to 131%, 9 frames late a view); within 1000, 2 more
 * and no frame late. So it's the towers round you that have it. It doesn't pop in at the reach: its
 * last CITY_CORNICE_FADE fades it from orange into the piers' body colour (512: a shift, no division)
 */
#define CITY_CORNICE_REACH 1000
#define CITY_CORNICE_FADE 512

static jo_color city_cornice_colour(int nearest)
{
	const int k = CITY_CORNICE_REACH - nearest; // 1 .. : how far inside the reach

	if (k >= CITY_CORNICE_FADE)
		return JO_COLOR_RGB(CITY_CORNICE_R, CITY_CORNICE_G, CITY_CORNICE_B);
	// ASR: a signed shift by 9 is a libgcc call on the SH-2 (blue's difference is negative)
	return JO_COLOR_RGB(CITY_PIERS_BODY_R + ASR((CITY_CORNICE_R - CITY_PIERS_BODY_R) * k, 9),
						CITY_PIERS_BODY_G + ASR((CITY_CORNICE_G - CITY_PIERS_BODY_G) * k, 9),
						CITY_PIERS_BODY_B + ASR((CITY_CORNICE_B - CITY_PIERS_BODY_B) * k, 9));
}

static void grey_side_add(level_mesh *m, int i, int which, bool along_x, int line, int from, int to, unsigned test, unsigned tall)
{
	const grey_box *b = &grey_boxes[i];
	frustum_point c[4];
	jo_color colour;
	int bottom = b->bottom[which], top = b->height;
	// Each end's own top and foot (a city tower's: below): the `from` end's, and the `to` end's
	int top_from, top_to, bottom_from, bottom_to;
	unsigned planes = test | tall;
	int side_nearest = 0x7fffffff; // its nearer end's distance (city_reach), for the orange strip
	/*
	 * A city tower's side's texture (the pause menu's "City walls": grey or piers). Not the
	 * hubs': lit, a flat colour of their own, to be seen from afar. Nor the corridor's boxes
	 */
	const int walls = b->floor == CITY_GROUND && !b->lit ? settings_value(&game_settings, SETTING_CITY_WALLS) : CITY_WALLS_GREY;
	const bool textured = walls != CITY_WALLS_GREY;

	top_from = top_to = top;
	bottom_from = bottom_to = bottom;
	// A city tower's side that's partly behind a nearer, taller tower: only what shows of it
	// (game/skyline.h, skyline_trim: this frame's hiders). Nothing left: not drawn
	if (b->floor == CITY_GROUND && level_view_on && city_skyline.count > 0)
	{
		int shown_from = from, shown_to = to;

		if (!skyline_trim(&city_skyline, along_x, line, &shown_from, &shown_to, top))
			return;
		/*
		 * Textured, it's drawn whole all the same: its texture is stretched over the quad, so a
		 * side cut short along its length would have its piers squeezed into what's left, and
		 * sliding along it as you walked. The tower in front is drawn after it (further first)
		 * and covers the rest. Its top and foot are still trimmed below: the pattern's the same
		 * all the way up (tools/make_deco.py), so those cuts don't show
		 */
		if (!textured)
		{
			from = shown_from;
			to = shown_to;
		}
	}
	if (b->floor == CITY_GROUND && level_view_on)
	{
		// Its further end from the eye: what's seen of it is within the slopes that far out
		const int one = along_x ? city_reach(from, line) : city_reach(line, from);
		const int other = along_x ? city_reach(to, line) : city_reach(line, to);
		const int reach = one > other ? one : other, nearest = one > other ? other : one;

		if (reach * 2 <= nearest * 3 && city_slope_up < FRUSTUM_STEEP && city_slope_down > -FRUSTUM_STEEP)
			planes = test; // trimmed, and not close: no top or bottom plane to mind
		side_nearest = nearest;
		if (!settings_on(&game_settings, SETTING_CITY_SIDES) && bottom < level_view.eye.z - 900)
			bottom = level_view.eye.z - 900;
		/*
		 * Each end's trimmed by its own distance (2026-11-13): the side's top and foot then run
		 * along the screen's top and bottom, a trapezoid in the same upright plane. Both by the
		 * further end's, the near end reached far past the screen, and VDP1 walks every pixel of
		 * what it's given, on the screen or off: once the sides went down to the board again, a
		 * side seen along its length hung a screen or two below the picture at its near end.
		 * Still errs towards drawing: along the side the distance from you is never more than
		 * the straight line between its ends' distances, and the slopes are never the wrong
		 * way (up's 0 or more, down's 0 or less: frustum_slopes).
		 * (a few units over, for the rounding. A reach is under 2^14 and a slope 2^12: 32 bits)
		 */
		/*
		 * Each is offered as a whole line, end to end, and taken only if it's above the side's own
		 * foot (or below its own top) at both ends: floor_hides_line has why. Not the higher of the
		 * two at each end: where the line crosses the side's foot partway along, a straight line
		 * between those cut a wedge out of the side (the user, 2026-11-15, 0650: a guard tower's side
		 * standing on the lower roof next to yours, the street's depths showing under it)
		 */
		if (city_slope_up < FRUSTUM_STEEP)
		{
			// The top's the same, upside down: negated, a line at or below the top is one "above" it
			int down_from = -top, down_to = -top;

			floor_hides_line(-top, &down_from, &down_to, -(level_view.eye.z + (ASR(one * city_slope_up, 8)) + 8),
							 -(level_view.eye.z + (ASR(other * city_slope_up, 8)) + 8));
			top_from = -down_from;
			top_to = -down_to;
		}
		if (city_slope_down > -FRUSTUM_STEEP)
			floor_hides_line(bottom, &bottom_from, &bottom_to, level_view.eye.z + (ASR(one * city_slope_down, 8)) - 8,
							 level_view.eye.z + (ASR(other * city_slope_down, 8)) - 8);
		/*
		 * The roof you stand on hides the side below a height at each end (game/floor_hides.h): it
		 * starts there, not at the street 3000 below. This is most of what VDP1 was drawing under
		 * your own roof, running across the city (tests/e2e/roof_cut_run.steps)
		 */
		floor_hides_line(bottom, &bottom_from, &bottom_to,
						 along_x ? floor_hides_below(&stand_floor, from, line) : floor_hides_below(&stand_floor, line, from),
						 along_x ? floor_hides_below(&stand_floor, to, line) : floor_hides_below(&stand_floor, line, to));
		// An end with nothing left comes to a point; neither: no side
		if (bottom_from > top_from)
			bottom_from = top_from;
		if (bottom_to > top_to)
			bottom_to = top_to;
		top = JO_MAX(top_from, top_to);
		bottom = JO_MIN(bottom_from, bottom_to);
		if (bottom_from >= top_from && bottom_to >= top_to)
			return;
		/*
		 * Textured, an end cut to (nearly) nothing would bring every pier to a point there: VDP1
		 * stretches the whole texture, so they'd fan out from it. A precaution: the fan filmed
		 * on 2026-11-24 (a side beside the roof you stand on) turned out to be the screen's top
		 * cutting the side into 5 corners (level_face_textured), and this didn't change it, but
		 * a point would fan the same way. Then it's drawn square, from the lower foot to the higher top at
		 * both ends, and what's in front covers the rest, as it did before these cuts. An end at
		 * least a quarter of the other's height keeps its cut: the piers stay upright on a
		 * trapezoid, only squeezed a little up and down, which a pattern the same all the way up
		 * doesn't show
		 */
		if (textured && ((top_from - bottom_from) * 4 < top_to - bottom_to || (top_to - bottom_to) * 4 < top_from - bottom_from))
		{
			top_from = top_to = top;
			bottom_from = bottom_to = bottom;
		}
	}
	if (bottom >= top || grey_stairs_profiled(i, along_x, line))
		return; // hidden all the way up (or below the depth they're drawn to), or the stairs' profile
	level_side_corners(along_x, line, from, to, bottom, top, c);
	{
		// The box it's tested against: all of it, from its lowest foot to its highest top
		const frustum_point low = c[0], high = c[2];

		c[0].z = bottom_from; // LB, LT at `from`; RT, RB at `to`
		c[1].z = top_from;
		c[2].z = top_to;
		c[3].z = bottom_to;
		if (planes != 0)
			planes = level_planes_rect(&low, &high, planes);
	}
	// The roof's edge in sight (its top not trimmed at either end), and near: its orange strip, the side under it
	if (textured && side_nearest < CITY_CORNICE_REACH && top_from == b->height && top_to == b->height && bottom_from < b->height - CITY_CORNICE &&
		bottom_to < b->height - CITY_CORNICE)
	{
		frustum_point strip[4] = {c[0], c[1], c[2], c[3]};

		strip[0].z = strip[3].z = b->height - CITY_CORNICE; // LB, RB: the strip's foot
		c[1].z = c[2].z = b->height - CITY_CORNICE;			// LT, RT: the side's top, under it
		level_face_add(m, strip, 4, planes, city_cornice_colour(side_nearest), LEVEL_FOG_FLAT, JO_3D_SORT_CENTER, false);
	}
	if (textured)
		colour = JO_COLOR_RGB(CITY_PIERS_BODY_R, CITY_PIERS_BODY_G, CITY_PIERS_BODY_B); // if it can't be textured
	else if (b->lit)
		colour = along_x ? HUB_SIDE_Y : HUB_SIDE_X;
	else if (i & 1)
		colour = along_x ? GREY_SIDE_Y_ALT : GREY_SIDE_X_ALT;
	else
		colour = along_x ? GREY_SIDE_Y : GREY_SIDE_X;
	{
		const bool lie = level_view_on && level_side_lies(c);
		/*
		 * Textured: not cut along its length, by the near plane or the screen's left and right
		 * (2026-11-24). VDP1 stretches the whole texture over what it's given, so a side beside you
		 * cut at the near plane had all its piers squeezed into the part in front of you, and they
		 * slid along with you as you walked. Given whole, as the arena's wall pieces are, VDP1 cuts it
		 * at the screen pixel by pixel and the texture stays put; jo cuts a side reaching past its own
		 * guard band, or behind you, into tiles, each with its own piece of the texture
		 * (jo_3d_set_texture_subdivision_near_only, load_arena_textures). The top and bottom are
		 * still cut here: they only cut its height, which the pattern doesn't show. Nor the portal's
		 * planes, which keep the corridor's view to its window
		 */
		const unsigned side_planes = textured && planes != FRUSTUM_OUTSIDE
										 ? planes & ~((1u << FRUSTUM_NEAR) | 0x6u | (0x6u << 4))
										 : planes;

		level_face_textured(m, c, 4, side_planes, colour, LEVEL_FOG_FLAT, JO_3D_SORT_CENTER, lie,
							textured ? &city_wall_attributes[lie ? 1 : 0] : JO_NULL);
	}
}

/*
 * The planes a box lined up with the axes needs cutting by (centre, and half its size each way; a
 * face is a box with no thickness: level_planes_rect). It's tested against the screen's edges (and
 * a portal's, in `planes`): wholly outside one, FRUSTUM_OUTSIDE, it's not drawn; wholly inside them
 * all, 0, it's drawn as it is. Crossing some, it's cut by the near plane and the portal's. And by
 * a screen's edge only if it reaches past the guard band beyond that edge (game/frustum.h:
 * FRUSTUM_GUARD): something a little over the edge is left for VDP1 (walking a few pixels off the
 * screen costs it less than the cut costs the CPU), but something reaching far past it is cut at
 * the edge itself. Cut at the guard band instead, the stairs' fronts (lying lines, each the cut
 * width) were walked out to twice the screen's width, and VDP1 went to two frames (30 fps).
 * frustum_classify_box: exact, as its corners. level_cut_exact: cut at every edge it crosses (the
 * glass floor's far quads, always far wider than the screen)
 */
static bool level_cut_exact = false;

static unsigned level_planes_box(frustum_point centre, frustum_point half, unsigned planes)
{
	const unsigned crossed = frustum_classify_box(&level_view, centre, half, planes);

	unsigned reach;

	if (crossed == 0 || crossed == FRUSTUM_OUTSIDE || level_cut_exact)
		return crossed;
	// The screen's edges are bits 1 .. 4, the guard band's 5 .. 8: four up. Which guard band edges
	// it reaches past, then the screen's edges they're beyond, four back down
	reach = frustum_classify_box(&level_view, centre, half, (crossed & ~0x1Eu) | ((crossed & 0x1Eu) << 4));
	return (reach & ~0x1E0u) | ((reach & 0x1E0u) >> 4);
}

// The same for a flat rectangle lined up with the axes, from two opposite corners of it (a box's
// side or top, a strip of the floor)
static void level_rect_box(const frustum_point *a, const frustum_point *b, frustum_point *centre, frustum_point *half)
{
	centre->x = (a->x + b->x) >> 1;
	centre->y = (a->y + b->y) >> 1;
	centre->z = (a->z + b->z) >> 1;
	// Rounded down, a half could be a unit short: one more keeps it the whole rectangle or more
	half->x = ((a->x > b->x ? a->x - b->x : b->x - a->x) >> 1) + 1;
	half->y = ((a->y > b->y ? a->y - b->y : b->y - a->y) >> 1) + 1;
	half->z = ((a->z > b->z ? a->z - b->z : b->z - a->z) >> 1) + 1;
}

static unsigned level_planes_rect(const frustum_point *a, const frustum_point *b, unsigned planes)
{
	frustum_point centre, half;

	level_rect_box(a, b, &centre, &half);
	return level_planes_box(centre, half, planes);
}

// The planes the rectangle crosses, just as they are (no guard band): for leaving things out
static unsigned level_rect_classify(const frustum_point *a, const frustum_point *b, unsigned planes)
{
	frustum_point centre, half;

	level_rect_box(a, b, &centre, &half);
	return frustum_classify_box(&level_view, centre, half, planes);
}

/*
 * The stairs far off, as a ramp: past GREY_STAIRS_RAMP each step (8 high, 12 deep) is about a
 * pixel on the screen, and the twenty of them were ~40 faces, each tested, cut and handed to SGL:
 * from the yard, looking down the corridor at them ~1700 away, a tenth of the frame. Two faces
 * now: the slope through the steps' front edges, and the open side's profile. Only how it's
 * drawn: you still walk up the steps (game/corridor.h)
 */
#define GREY_STAIRS_RAMP 1000
#define GREY_STAIRS_SLOPE JO_COLOR_RGB(106, 106, 120) // between the steps' two fronts' greys

/*
 * Nearer than that, past GREY_STAIRS_PROFILE, the stairs' open side (seen from beside them) is one
 * face, the ramp's profile, in place of the twenty steps' sides: each a whole rectangle from the
 * floor up to its own top, twenty overlapping faces for one wall (the yard's end, ~600 off: ~10%
 * of the CPU, and VDP1 filling the side twenty times over). The profile's slope edge cuts off the
 * steps' corners (8 x 12): under 3 pixels from that far. The fronts and tops stay, step by step
 */
#define GREY_STAIRS_PROFILE 400
static bool grey_stairs_profile_on = false; // this frame: the steps' open sides are left out

// Whether a step's side (box i, on a line) is the open side the profile stands in for this frame
static bool grey_stairs_profiled(int i, bool along_x, int line)
{
	// (the index first: a city tower's side, on either CPU, never reads the flag the master sets)
	return i < GREY_STAIRS && grey_stairs_profile_on && along_x == grey_stairs_open_along_x &&
		   line == grey_stairs_open_line;
}

// How far the eye is outside the box round group g, along x or y, whichever's more (no square root)
static int grey_group_distance(const grey_group *group, const frustum_point *e)
{
	const int dx = (e->x > group->middle.x ? e->x - group->middle.x : group->middle.x - e->x) - group->half.x;
	const int dy = (e->y > group->middle.y ? e->y - group->middle.y : group->middle.y - e->y) - group->half.y;

	return dx > dy ? dx : dy;
}

// Whether the stairs (group g) are far enough off to be the ramp: further than GREY_STAIRS_RAMP
static bool grey_stairs_far(const grey_group *group, const frustum_point *e)
{
	return grey_group_distance(group, e) > GREY_STAIRS_RAMP;
}

// The ramp's two faces, tested against the planes the stairs' group crosses (0: none)
static void grey_stairs_ramp(level_mesh *m, unsigned crossed)
{
	const frustum_point *ramp = grey_stairs_ramp_corners, *side = grey_stairs_side_corners;

	level_face_add(m, ramp, 4, crossed != 0 ? level_planes_rect(&ramp[0], &ramp[2], crossed) : 0,
				   GREY_STAIRS_SLOPE, LEVEL_FOG_FLAT, JO_3D_SORT_CENTER, false);
	level_face_add(m, side, 4, crossed != 0 ? level_planes_rect(&side[0], &side[2], crossed) : 0,
				   GREY_SIDE_Y, LEVEL_FOG_FLAT, JO_3D_SORT_CENTER, false);
}

/*
 * The arena seen on foot: a pyramid (the user, 2026-11-13: "slanted walls down from the arena walls
 * into the city, making it look like a pyramid ... the arena is behind the slanted walls"). From
 * the top of each of the arena's walls a face slopes out and down to the circuit board the city
 * stands on (CITY_GROUND), at 45 degrees: PYRAMID_RUN out for the same down. That's exactly the
 * corridor's length (1500 up + 3000 down = 4500), so the pyramid's foot is at the entry tower's.
 * The arena's own walls aren't drawn on foot at all (their 250 pieces, texture and flicker): from
 * outside they'd be the pyramid's top edge, nothing more. Up to a dozen plain faces instead.
 *
 * The corridor comes out of the pyramid's side. In its own measures (out from the arena's wall,
 * across; the slope's height at `out` is WALL_TOP_Z - out):
 *   - out 0 to PYRAMID_TUNNEL_OUT (1002) the slope's above the corridor's walls: it's a tunnel,
 *     the slope its ceiling, a cheek either side closing the gap over each wall, and the arena's
 *     wall over the mirror at its back
 *   - then to PYRAMID_FLOOR_OUT (1500) the corridor's walls stand out of the slope. The slope
 *     isn't drawn across the corridor's width there: it would cut through the room
 *   - from there on the slope's under the corridor's floor: the corridor's a bridge to the city
 * So that side is four faces: left and right of the corridor, the ceiling, and under the bridge.
 * All sorted by their furthest points (JO_3D_SORT_MAX): the towers, the corridor and what's in it
 * are drawn over them. A side's only drawn from outside it (but the corridor's, also seen from
 * inside as the ceiling); the top only from above it (the lift)
 */
#define PYRAMID_RUN (WALL_TOP_Z - CITY_GROUND)					 // out, for all the way down: 45 degrees
#define PYRAMID_TUNNEL_OUT (WALL_TOP_Z - CORRIDOR_TOP_ON_FOOT)	 // where the slope's down to the corridor's walls' top
#define PYRAMID_FLOOR_OUT WALL_TOP_Z							 // and to its floor
#define PYRAMID_FRONT JO_COLOR_RGB(18, 18, 38)					 // the corridor's side
#define PYRAMID_SIDE JO_COLOR_RGB(10, 10, 24)					 // the others: darker, so its edges read
#define PYRAMID_TOP JO_COLOR_RGB(24, 24, 48)
#define PYRAMID_INSIDE JO_COLOR_RGB(8, 8, 18)					 // the tunnel's cheeks and back
#define PYRAMID_FACES 12
// Its arrays are in the corridor's memory (corridor_memory: on foot only, and 0 bytes of program)
#define pyramid_points (corridor_meshes->pyramid_points)
#define pyramid_polygons (corridor_meshes->pyramid_polygons)
#define pyramid_attributes (corridor_meshes->pyramid_attributes)
static jo_3d_mesh pyramid_mesh;
/*
 * Its white lines (the user, 2026-11-29: "This pyramid should have a dark but white line texture to
 * help emphasise this structure"). Lines, not a texture: these faces are cut to the view every frame,
 * and VDP1 stretches a texture over whatever's left of a cut quad (the piers' trouble, level_face_
 * textured). Each face's edges in white, and PYRAMID_CONTOURS - 1 lines across it in a dimmer white,
 * level, evenly down its slope (a contour every 4500 / 8, ~560 down): terraces, as the city's tiers.
 * Each is chained after its face (JO_3D_SORT_PREVIOUS): drawn with it, before anything nearer, so a
 * tower in front covers it as it covers the face. Cut to the view (scan_line_add): a line crossing a
 * plane costs a division there, ~40 lines a frame at most, a few crossing (measured: bench.steps)
 */
#define PYRAMID_CONTOURS 8 // the face cut in 8 down its slope: a shift (>> 3), no division
#define PYRAMID_CONTOUR_SHIFT 3
#define PYRAMID_EDGE JO_COLOR_RGB(220, 226, 255)
#define PYRAMID_CONTOUR JO_COLOR_RGB(96, 100, 136)

// One of its faces: corners as (out, across, z) in the corridor's measures, n of them in order
// round it. Cut to the view; not at all if it's out of it
static bool pyramid_face(level_mesh *m, const corridor *passage, const int (*corners)[3], int n, jo_color colour, int sort)
{
	frustum_point c[4];
	unsigned crossed;

	for (int k = 0; k < n; ++k)
		c[k] = grey_point(corridor_point(passage, corners[k][0], corners[k][1]), corners[k][2]);
	// Paused, the debug camera's view isn't cut (level_view_on off): drawn whole, as everything is then
	crossed = level_view_on ? frustum_classify(&level_view, c, n, FRUSTUM_SCREEN) : 0;
	return crossed != FRUSTUM_OUTSIDE && level_face_add(m, c, n, crossed, colour, LEVEL_FOG_NONE, sort, false);
}

static void scan_line_add(level_mesh *m, frustum_point a, frustum_point b, unsigned planes, jo_color colour); // below

// One line on the pyramid, (out, across, z) to (out, across, z), chained after what was added last
static void pyramid_line(level_mesh *m, const corridor *passage, const int *a, const int *b, jo_color colour)
{
	const frustum_point p[2] = {grey_point(corridor_point(passage, a[0], a[1]), a[2]),
								grey_point(corridor_point(passage, b[0], b[1]), b[2])};
	const int before = m->quad_count;
	unsigned crossed = 0;

	if (m->quad_count >= m->quads_max)
		return;
	if (level_view_on)
	{
		crossed = frustum_classify(&level_view, p, 2, FRUSTUM_SCREEN);
		if (crossed == FRUSTUM_OUTSIDE)
			return;
	}
	scan_line_add(m, p[0], p[1], crossed, colour);
	if (m->quad_count > before)
		m->attributes[before].sort = (unsigned char)((m->attributes[before].sort & ~3) | JO_3D_SORT_PREVIOUS);
}

/*
 * A slope face's lines, straight after it (if it was added): corners 0 and 1 its top edge, 3 and 2
 * its foot, the same way round. Its edges, then the contours across it: the k-th of PYRAMID_CONTOURS
 * down each side edge, joined. skip: a side edge not drawn (1: 1 to 2, 3: 3 to 0; 0: none), where a
 * front face meets the corridor's wall: not one of the pyramid's ridges, and running away from you
 * along the corridor it drew as a dotted line
 */
static void pyramid_face_lines(level_mesh *m, const corridor *passage, const int (*c)[3], int skip)
{
	pyramid_line(m, passage, c[0], c[1], PYRAMID_EDGE);
	if (skip != 1)
		pyramid_line(m, passage, c[1], c[2], PYRAMID_EDGE);
	pyramid_line(m, passage, c[2], c[3], PYRAMID_EDGE);
	if (skip != 3)
		pyramid_line(m, passage, c[3], c[0], PYRAMID_EDGE);
	for (int k = 1; k < PYRAMID_CONTOURS; ++k)
	{
		int a[3], b[3];

		for (int i = 0; i < 3; ++i)
		{
			// (ASR: a signed shift by 3 is a library call on the SH-2)
			a[i] = c[0][i] + ASR((c[3][i] - c[0][i]) * k, PYRAMID_CONTOUR_SHIFT);
			b[i] = c[1][i] + ASR((c[2][i] - c[1][i]) * k, PYRAMID_CONTOUR_SHIFT);
		}
		pyramid_line(m, passage, a, b, PYRAMID_CONTOUR);
	}
}

static void arena_pyramid_add(const corridor *passage)
{
	/*
	 * How far down it's drawn: to the board. (Before 2026-11-28, from deep in the city (city_deep: among the
	 * towers, below the corridor's floor) only to PYRAMID_BELOW_EYE under your eye: what's lower is
	 * behind the towers between you and it, and VDP1 has no depth buffer, so it filled all of it
	 * anyway, a third of the screen behind the towers: looking back from the CD block's hub, 60
	 * fps became 30-44 (city_checks.steps, 2026-11-13). The faces end on the slope at that height
	 * (45 degrees: as far out as down), so they're the same planes, only shorter.
	 * Only while you're stood on a roof, though (city_roof_under: your eye at most a jump over it).
	 * The lift takes you up to 4000 over the city, still deep by city_deep's measure: up there you
	 * see over the towers, and the pyramid ended 200 under your eye, its bottom cut off in the air
	 * (the user, 2026-11-13: "the pyramid bottom clips when viewed from elevator"). Now always to
	 * the board: below)
	 */
	const int top = WALL_TOP_Z, low = CORRIDOR_TOP_ON_FOOT;
	const int a0 = passage->across_min, a1 = passage->across_max;
	// Where you are, in the corridor's measures (across from the arena's middle, not the corridor's)
	const int out = level_eye_out, across = level_eye_across + ((a0 + a1) >> 1), z = level_view.eye.z;
	/*
	 * And from inside the corridor, between its walls and under their tops, only down to the
	 * walls' tops: the walls hide everything lower. Drawn, the slope beside you came out over
	 * the wall and the floor, a dark wedge (corridor_still.steps, 2026-11-13): VDP1 draws far to
	 * near by one depth a polygon, and a piece of a face that big sorts anywhere
	 */
	const bool inside = across > a0 && across < a1 && out > 0 && out < CORRIDOR_LENGTH + GREY_DOORWAY && z < low;
	/*
	 * (Till 2026-11-28 also cut to PYRAMID_BELOW_EYE under your eye while you stood on a roof deep
	 * in the city. Up the CD block's lift it went down to the ground at once as the lift lifted you
	 * off the roof: the user, "the landscaps, the city roofs and the pyramid ... pop in and out".
	 * At 30 fps on foot (input.c, framerate_follow) the fill's affordable: bench.steps, the hub's
	 * views, as before)
	 */
	const int base = inside ? low : CITY_GROUND;
	const int run = WALL_TOP_Z - base;				  // out from the wall to where it ends
	const int half = passage->wall, far = half + run; // the arena's half width; and its foot's
	const int back = -2 * half;						  // the opposite wall, out
	level_mesh m;

	if (corridor_meshes == JO_NULL)
		return; // (its arrays are the corridor's: none yet)
	level_mesh_begin(&m, pyramid_points, pyramid_polygons, pyramid_attributes, PYRAMID_POINTS, PYRAMID_QUADS);
	{
		// The corridor's side: left and right of it (each from the arena's corner to the corridor's
		// wall at the top, from the foot's corner at the bottom),
		const int left[4][3] = {{0, -half, top}, {0, a0, top}, {run, a0, base}, {run, -far, base}};
		const int right[4][3] = {{0, a1, top}, {0, half, top}, {run, far, base}, {run, a1, base}};
		// the tunnel's ceiling, and the slope under the bridge
		const int ceiling[4][3] = {{0, a0, top}, {0, a1, top}, {PYRAMID_TUNNEL_OUT, a1, low}, {PYRAMID_TUNNEL_OUT, a0, low}};
		const int under[4][3] = {{PYRAMID_FLOOR_OUT, a0, 0}, {PYRAMID_FLOOR_OUT, a1, 0}, {run, a1, base}, {run, a0, base}};

		const int wall[4][3] = {{0, a0, low}, {0, a0, top}, {0, a1, top}, {0, a1, low}};

		if (pyramid_face(&m, passage, left, 4, PYRAMID_FRONT, JO_3D_SORT_MAX))
			pyramid_face_lines(&m, passage, left, 1);
		if (pyramid_face(&m, passage, right, 4, PYRAMID_FRONT, JO_3D_SORT_MAX))
			pyramid_face_lines(&m, passage, right, 3);
		if (base < 0) // (not if it ends above the corridor's floor)
			pyramid_face(&m, passage, under, 4, PYRAMID_FRONT, JO_3D_SORT_MAX);
		/*
		 * The tunnel's ceiling (the slope over the corridor) and its back (the arena's wall over the
		 * breach, above the pane: add_breach_pane), from anywhere they're in view. Till 2026-11-29
		 * only from under the corridor walls' tops (`inside`): from the ledge in the corridor (out
		 * 2450-2650, your eye above them), and from the city looking down the corridor, the slot over
		 * the breach was open and VDP2's pink sky showed through it (the user: "the pink sky comes in")
		 */
		pyramid_face(&m, passage, ceiling, 4, PYRAMID_FRONT, JO_3D_SORT_MAX);
		pyramid_face(&m, passage, wall, 4, PYRAMID_INSIDE, JO_3D_SORT_MAX);
		// Its cheeks (a triangle over each wall, from the arena's top down to where the slope meets
		// the wall's top), from in line with the corridor (between its walls, at any height: from the
		// ledge too, where they were left out and two corners of sky showed); from beside it they're
		// behind its walls
		if (across > a0 && across < a1)
		{
			const int cheek0[3][3] = {{0, a0, top}, {PYRAMID_TUNNEL_OUT, a0, low}, {0, a0, low}};
			const int cheek1[3][3] = {{0, a1, top}, {PYRAMID_TUNNEL_OUT, a1, low}, {0, a1, low}};

			pyramid_face(&m, passage, cheek0, 3, PYRAMID_INSIDE, JO_3D_SORT_CENTER);
			pyramid_face(&m, passage, cheek1, 3, PYRAMID_INSIDE, JO_3D_SORT_CENTER);
		}
	}
	// The other three, each from outside it: beyond its plane, which leans in at 45 degrees
	// (as far out past its wall as you're below the top, you're on it)
	if (-across - half + (z - top) > 0)
	{
		const int face[4][3] = {{back, -half, top}, {0, -half, top}, {run, -far, base}, {back - run, -far, base}};

		if (pyramid_face(&m, passage, face, 4, PYRAMID_SIDE, JO_3D_SORT_MAX))
			pyramid_face_lines(&m, passage, face, 0);
	}
	if (across - half + (z - top) > 0)
	{
		const int face[4][3] = {{0, half, top}, {back, half, top}, {back - run, far, base}, {run, far, base}};

		if (pyramid_face(&m, passage, face, 4, PYRAMID_SIDE, JO_3D_SORT_MAX))
			pyramid_face_lines(&m, passage, face, 0);
	}
	if (back - out + (z - top) > 0)
	{
		const int face[4][3] = {{back, half, top}, {back, -half, top}, {back - run, -far, base}, {back - run, far, base}};

		if (pyramid_face(&m, passage, face, 4, PYRAMID_SIDE, JO_3D_SORT_MAX))
			pyramid_face_lines(&m, passage, face, 0);
	}
	// Its flat top, over the arena: from above it (the lift)
	if (z > top)
	{
		const int face[4][3] = {{0, -half, top}, {0, half, top}, {back, half, top}, {back, -half, top}};

		pyramid_face(&m, passage, face, 4, PYRAMID_TOP, JO_3D_SORT_MAX);
	}
	if (m.quad_count == 0)
		return;
	pyramid_mesh.data.points = pyramid_points;
	pyramid_mesh.data.polygons = pyramid_polygons;
	pyramid_mesh.data.attributes = pyramid_attributes;
	pyramid_mesh.data.point_count = (unsigned short)m.point_count;
	pyramid_mesh.data.polygon_count = (unsigned short)m.quad_count;
	jo_3d_mesh_draw(&pyramid_mesh);
}

/*
 * Whether any of a group's towers is seen from your patch of roof (city_seen; true off a roof, and
 * for the corridor's groups). A block none of whose towers is seen is left out before anything
 * else: before, it was still tested against the view and the hiders, and offered as a hider,
 * every frame. From a roof patch ~70 of 256 towers are seen, so most blocks have none (the user,
 * 2026-11-16: the towers' work in the streets). Only the seen table's bytes are read, not the
 * boxes: they're 285 of them, more than the SH-2's 4 KB cache holds. A block's towers are four bits
 * side by side in the row (city_seen_bit), starting on a nibble: one byte read, one mask (2026-11-18:
 * a loop of four, each through the order table, was read twice a frame for all 64 blocks)
 */
static bool grey_group_seen(const unsigned char *seen, const grey_group *group)
{
	if (seen == JO_NULL || group->first < CORRIDOR_BOXES)
		return true;
	{
		const unsigned int bit = (unsigned int)(group->first - CORRIDOR_BOXES); // a multiple of 4 (grey_boxes_work_out)
		const int count = group->last - group->first + 1; // 4 (2 at an odd last column: none now)
		const unsigned int byte = seen[bit >> 3];
		// Its nibble, the byte's low or high half: picked, not shifted by a variable count (a call
		// on the SH-2, utils/fastmath.h). (A shift by the constant 4 is two shlr2)
		const unsigned int nibble = (bit & 4) != 0 ? byte >> 4 : byte & 15;

		return (nibble & (count == 4 ? 15u : 3u)) != 0;
	}
}

/*
 * The far city from high up, as lids (the user, 2026-11-17: "With the elevator going up and city
 * below, do a draw distance trick ... I should still understand how big the city is"). Up the CD
 * block's lift every tower is under you and none hides another, so every block is drawn: four
 * towers, each a top and the sides facing you, ~250 faces, more than the mesh holds, and the far
 * ones were dropped. From up there a far block's sides are slivers. So past GREY_LID_REACH a block
 * is its towers' tops only, flat quads in their heights' roof colours (2026-11-17 one lid at the
 * four's average; 2026-11-18 each tower's own, below). The streets between the blocks stay open,
 * so the grid reads to the city's edge: you see how big it is. A hub's block keeps its towers
 * (lit: it's where you're going).
 * Returns whether the block was drawn as tops (then its towers aren't)
 */
// The top of boxes a to b (touching, one height: one box if a is b) as one flat quad, from high up
static void grey_top_add(level_mesh *m, const grey_box *a, const grey_box *b, unsigned crossed)
{
	const int x0 = JO_MIN(a->rect.x_min, b->rect.x_min), x1 = JO_MAX(a->rect.x_max, b->rect.x_max);
	const int y0 = JO_MIN(a->rect.y_min, b->rect.y_min), y1 = JO_MAX(a->rect.y_max, b->rect.y_max);
	const frustum_point top[4] = {{x0, y0, a->height}, {x1, y0, a->height}, {x1, y1, a->height}, {x0, y1, a->height}};

	level_face_add(m, top, 4, crossed != 0 ? level_planes_rect(&top[0], &top[2], crossed) : 0,
				   grey_top_colour(a->height), LEVEL_FOG_CAPPED, JO_3D_SORT_CENTER, false);
}

#define GREY_LID_REACH 2500 // blocks further than this along the floor (level_reach) are tops only
#define GREY_TOPS_REACH 6000 // and further than this, one lid a block
static bool grey_block_lid(level_mesh *m, const grey_group *group, const frustum_point *e, unsigned crossed)
{
	const int reach = level_reach(group->middle.x, group->middle.y);

	/*
	 * Only a block wholly under your eye: from above, its sides are slivers. Each block becomes its
	 * roofs as your eye passes its top, once, not all at once at a height (till 2026-11-28 at 900
	 * over the corridor's floor, GREY_LID_EYE: the city came back in one frame up the lift)
	 */
	if (group->middle.z + group->half.z >= e->z || group->hub || group->first < CORRIDOR_BOXES || reach < GREY_LID_REACH)
		return false;
	/*
	 * Beyond GREY_TOPS_REACH, one lid at the four's average height: a block's a few pixels there,
	 * and its towers' tops cost too much. Every far block as tops took the boxes from 27-49% of a
	 * frame to 71-94% looking out over the city from the lift (38-46 fps, lift_city.steps)
	 */
	if (reach >= GREY_TOPS_REACH)
	{
		int sum = 0, count = 0;

		for (int i = group->first; i <= group->last; ++i, ++count)
			sum += grey_boxes[i].height;
		// The average: a block's 4 towers (2 at the plan's last column): a shift, not a division
		sum = count == 4 ? sum >> 2 : count == 2 ? sum >> 1 : grey_boxes[group->first].height;
		{
			const int x0 = group->middle.x - group->half.x, x1 = group->middle.x + group->half.x;
			const int y0 = group->middle.y - group->half.y, y1 = group->middle.y + group->half.y;
			const frustum_point lid[4] = {{x0, y0, sum}, {x1, y0, sum}, {x1, y1, sum}, {x0, y1, sum}};

			level_face_add(m, lid, 4, crossed != 0 ? level_planes_rect(&lid[0], &lid[2], crossed) : 0,
						   grey_top_colour(sum), LEVEL_FOG_CAPPED, JO_3D_SORT_CENTER, false);
		}
		return true;
	}
	/*
	 * Each tower's own top, not one lid at the four's average (the user, 2026-11-18: from the lift
	 * "the city paths which they patrol isn't" visible): a block's two lanes and its guard pages
	 * are different heights, so different roof colours (grey_top_colour), and the maze the
	 * watchdogs fly over reads from up there. Flat quads, no sides: one each, ~250 for the city.
	 * Fogged, but never past LEVEL_FOG_CAP: the far city stays a dim grid on the black ("you cannot
	 * see much of the city"), out to its edges (the full fog no longer leaves blocks out up here,
	 * grey_boxes_add: they came and went as you turned)
	 */
	/*
	 * Towers side by side at the same height share one quad: the whole block if all four are one
	 * height, else pairs (a row's two, or a column's), else each its own. Every tower's top is a
	 * quad of its own was ~250 quads and 1000 points up the lift: 136-163% of a frame looking out
	 * over the city (lift_city.steps), against 110-130% with one lid a block. The maze still
	 * reads: only towers of one height are joined. A block's boxes are (c, r), (c + 1, r),
	 * (c, r + 1), (c + 1, r + 1) (grey_boxes_work_out); the plan's last column's are two
	 */
	{
		const int first = group->first, count = group->last - group->first + 1;
		bool done[4] = {false, false, false, false};
		// The pairs that can join, in the order tried: a row's, then a column's
		static const unsigned char pairs[4][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};

		if (count == 4 && grey_boxes[first].height == grey_boxes[first + 1].height &&
			grey_boxes[first].height == grey_boxes[first + 2].height && grey_boxes[first].height == grey_boxes[first + 3].height)
		{
			grey_top_add(m, &grey_boxes[first], &grey_boxes[first + 3], crossed);
			return true;
		}
		if (count == 4)
			for (int k = 0; k < 4; ++k)
			{
				const int a = pairs[k][0], b = pairs[k][1];

				if (!done[a] && !done[b] && grey_boxes[first + a].height == grey_boxes[first + b].height)
				{
					grey_top_add(m, &grey_boxes[first + a], &grey_boxes[first + b], crossed);
					done[a] = done[b] = true;
				}
			}
		for (int k = 0; k < count && k < 4; ++k)
			if (!done[k])
				grey_top_add(m, &grey_boxes[first + k], &grey_boxes[first + k], crossed);
	}
	return true;
}

/*
 * The groups' faces into mesh m, nearest first (grey_frame_order: grey_boxes_add's, this frame's).
 * part -1: every group. 0 or 1: a CPU's share (the user, 2026-11-19: "What next big hitter to
 * reduce late frames to 0?"). jo's PC sampler showed the slave CPU idle 62-87% of a frame in the
 * city while the master ran at 100-120%, most of it here and in what it calls. So the city's blocks
 * are split between them, three in four to the slave (below), each CPU into its own mesh (grey_slave_job).
 * Everything read here is set before the slave's job is queued and not changed until it's done
 * (main.c waits for it before the sky, whose ring cut changes level_view): the view, the hiders
 * (city_skyline), the floor hiding (stand_floor), the seen row, the boxes, the fog's tables, the
 * scan line's roofs. Written: only m. The stairs' profile flag (grey_stairs_profile_on) is the
 * corridor's groups', and they're the master's
 */
static const unsigned char *grey_frame_seen = JO_NULL;
static bool grey_frame_corridor_hidden = false;
static unsigned char grey_frame_order[GREY_GROUPS];

static void grey_groups_draw(level_mesh *m, int part)
{
	const frustum_point *e = &level_view.eye;
	const unsigned char *seen = grey_frame_seen;
	const bool corridor_hidden = grey_frame_corridor_hidden;
	int city_rank = 0;

	for (int o = 0; o < GREY_GROUPS; ++o)
	{
		const int g = grey_frame_order[o];
		const grey_group *group = &grey_groups[g];
		const bool city = group->first >= CORRIDOR_BOXES;

		/*
		 * Which CPU's (part): the corridor's groups the master's, the city's blocks dealt out in
		 * nearest-first order (each CPU gets near ones and far ones alike), three in four to the
		 * slave (city_rank & 3: no division). Before any test, so the share doesn't depend on what's seen.
		 * Half each at first; jo's PC sampler then showed the slave 77% idle in the bank's middle
		 * (2026-11-24, 12 x bench "mid back") while the master ran at ~135%: its half took the
		 * slave a tenth of a frame, and the master has the corridor, the hiders, the sky and
		 * jo's sending besides
		 */
		if (part >= 0 && (city ? ((city_rank++ & 3) == 0 ? 0 : 1) != part : part != 0))
			continue;
		if (!city && corridor_hidden)
			continue; // the corridor's boxes, from a roof that can't see into it
		/*
		 * (A block wholly in full fog and under your eye was left out here from 2026-11-16, near
		 * black on the black floor; saved 10-20% of a frame at 0880 at 60 fps. Up the CD block's
		 * lift each block went as your eye passed its top, and all came back at once as lids at 900
		 * (the user, 2026-11-28: "As you go up the elevator, landscapes pop in and out, and so does
		 * the city. We need to ensure all these things stay, even at a low resolution"; counted in
		 * lift_city_stays.steps: up to 35 blocks gone between the roofs and 900). Now nothing's
		 * left out for the fog: a far block under your eye is its roofs only (grey_block_lid), cheap,
		 * at 30 fps on foot)
		 */
		if (!grey_group_seen(seen, group))
			continue; // none of its towers is seen from this patch of roof (city_seen)
		// The screen's edges, and the doorway's if the group is in the other room from you (from
		// the city, the corridor's boxes stand on its floor: only the planes that can hide that)
		const unsigned planes =
			FRUSTUM_SCREEN | (city ? (portal.inside ? portal.planes : 0) : (portal.outside ? portal.floor_planes : 0));
		// The planes the group crosses (0: it's all in view)
		unsigned crossed = 0;

		if (level_view_on)
		{
			crossed = frustum_classify_box(&level_view, group->middle, group->half, planes);
			if (crossed == FRUSTUM_OUTSIDE)
				continue; // none of it can be seen from here
			if (city)
			{
				// The whole block behind a nearer, taller one: none of it's drawn
				const skyline_box block = {(short)(group->middle.x - group->half.x + 1), (short)(group->middle.x + group->half.x - 1),
										   (short)(group->middle.y - group->half.y + 1), (short)(group->middle.y + group->half.y - 1),
										   (short)(group->middle.z + group->half.z)};

				if (skyline_hides(&city_skyline, &block))
					continue;
			}
			if (g == 0 && grey_stairs_far(group, e))
			{
				grey_stairs_ramp(m, crossed); // the stairs (the first group), far off
				continue;
			}
			if (city && grey_block_lid(m, group, e, crossed))
				continue; // far off and far below: one lid, not its towers
		}
		grey_stairs_profile_on = false;
		if (g == 0 && level_view_on && grey_group_distance(group, e) > GREY_STAIRS_PROFILE &&
			((grey_stairs_open_along_x ? e->y : e->x) - grey_stairs_open_line) * grey_stairs_open_out > 0)
		{
			const frustum_point *side = grey_stairs_side_corners;

			grey_stairs_profile_on = true; // you're outside the open side: its profile, once
			level_face_add(m, side, 4, crossed != 0 ? level_planes_rect(&side[0], &side[2], crossed) : 0,
						   GREY_SIDE_Y, LEVEL_FOG_FLAT, JO_3D_SORT_CENTER, false);
		}
		for (int i = group->first; i <= group->last; ++i)
		{
			const grey_box *b = &grey_boxes[i];
			const world_rect *r = &b->rect;
			// What its faces are tested against: only the planes it crosses (none if it's all in view)
			unsigned test = 0;
			// A city tower: the screen's top and bottom are left out of its test, and its sides'
			// (grey_side_add has why). One wholly above or below the view isn't turned away here:
			// its sides come out with no height once they're trimmed, and its top is tested with them
			unsigned tall = 0;

			if (city && !grey_city_seen(seen, i))
				continue; // hidden from this patch of roof (city_seen)
			if (city && floor_hides_box(&stand_floor, r->x_min, r->x_max, r->y_min, r->y_max, b->height))
				continue; // all of it below your roof's edge, behind the roof (game/floor_hides.h)
			if (crossed != 0)
			{
				const frustum_point middle = {b->centre.x, b->centre.y, b->middle};
				const frustum_point half = {((r->x_max - r->x_min) >> 1) + 1, ((r->y_max - r->y_min) >> 1) + 1,
											((b->height - b->floor) >> 1) + 1};
				unsigned against = crossed;

				if (city && city_slope_up < FRUSTUM_STEEP && city_slope_down > -FRUSTUM_STEEP)
				{
					tall = crossed & FRUSTUM_TOP_BOTTOM;
					against = crossed & ~(unsigned)FRUSTUM_TOP_BOTTOM;
				}
				if (against != 0)
				{
					test = frustum_classify_box(&level_view, middle, half, against);
					if (test == FRUSTUM_OUTSIDE)
						continue; // none of it can be seen from here
				}
			}
			if (city && level_view_on)
			{
				const skyline_box tower = grey_skyline_box(b);

				if (skyline_hides(&city_skyline, &tower))
					continue; // behind a nearer, taller tower
			}

			if (e->x < r->x_min || !level_view_on)
				grey_side_add(m, i, GREY_X_MIN, false, r->x_min, r->y_min, r->y_max, test, tall);
			if (e->x > r->x_max || !level_view_on)
				grey_side_add(m, i, GREY_X_MAX, false, r->x_max, r->y_min, r->y_max, test, tall);
			if (e->y < r->y_min || !level_view_on)
				grey_side_add(m, i, GREY_Y_MIN, true, r->y_min, r->x_min, r->x_max, test, tall);
			if (e->y > r->y_max || !level_view_on)
				grey_side_add(m, i, GREY_Y_MAX, true, r->y_max, r->x_min, r->x_max, test, tall);
			if (-view_z > b->height)
			{
				const frustum_point top[4] = {{r->x_min, r->y_min, b->height},
											  {r->x_max, r->y_min, b->height},
											  {r->x_max, r->y_max, b->height},
											  {r->x_min, r->y_max, b->height}};

				if (level_face_add(m, top, 4, (test | tall) != 0 ? level_planes_rect(&top[0], &top[2], test | tall) : 0,
								   // (fogged as the sides are: a far roof stayed lit, up the lift a grey
								   // field to the screen's top, the user, 2026-11-16. Flat: free)
								   b->lit ? HUB_TOP : grey_top_colour(b->height), b->lit ? LEVEL_FOG_NONE : LEVEL_FOG_FLAT,
								   JO_3D_SORT_CENTER, false) &&
					city && scan_lit_count > 0)
					scan_lit_add(m, r, b->height, test | tall); // the drone's scan line on it
			}
			// A bar (its floor above the corridor's): its underside, from below it
			if (b->floor > 0 && -view_z < b->floor)
			{
				const frustum_point under[4] = {{r->x_min, r->y_min, b->floor},
												{r->x_max, r->y_min, b->floor},
												{r->x_max, r->y_max, b->floor},
												{r->x_min, r->y_max, b->floor}};

				level_face_add(m, under, 4, test != 0 ? level_planes_rect(&under[0], &under[2], test) : 0,
							   GREY_UNDERSIDE, LEVEL_FOG_NONE, JO_3D_SORT_CENTER, false);
			}
		}
	}
}

/*
 * The slave's share of the city (grey_groups_draw, part 1): built and drawn on the slave, in a
 * mesh of its own (its points, polygons and attributes beside the master's, corridor_memory)
 */
static level_mesh grey_slave_out;
static jo_3d_mesh grey_slave_mesh;

static void grey_slave_job(void)
{
	level_mesh_begin(&grey_slave_out, grey_slave_points, grey_slave_polygons, grey_slave_attributes, GREY_POINTS_MAX,
					 GREY_QUADS_MAX);
	grey_groups_draw(&grey_slave_out, 1);
	if (grey_slave_out.quad_count == 0)
		return;
	grey_slave_mesh.data.points = grey_slave_points;
	grey_slave_mesh.data.polygons = grey_slave_polygons;
	grey_slave_mesh.data.attributes = grey_slave_attributes;
	grey_slave_mesh.data.point_count = (unsigned short)grey_slave_out.point_count;
	grey_slave_mesh.data.polygon_count = (unsigned short)grey_slave_out.quad_count;
	slave_draw_mesh_here(&grey_slave_mesh); // on the slave, which built it
}

static void grey_boxes_add(void)
{
	const frustum_point *e = &level_view.eye;

	floor_hides_none(&stand_floor); // (set below, if you're stood on a roof with the view worked out)

	/*
	 * What's seen from the patch of roof you're on (city.h, city_seen: worked out ahead): a tower
	 * its bit's clear for is hidden from anywhere on that patch, and is left out with that one
	 * test: not offered as a hider, not tested against the view or the hiders. NULL off a roof:
	 * then every tower's looked at, as before
	 */
	const unsigned char *seen = JO_NULL;
	int roof = -1; // the roof you're stood on (city_towers' index), if you are
	/*
	 * Out in the city, stood on a roof the corridor's doorway can't see (city_seen_doorway: worked
	 * out ahead, every point of the doorway up to CITY_DOORWAY_EYE against every tower), you can't
	 * see into the corridor either: what's between hides it both ways. Then none of its boxes is
	 * looked at, the yard's tower, stairs and crates (the first two groups): before, each was tested
	 * against the view and cut to the doorway every frame, deep in the city where it can't be seen
	 * (the user, 2026-11-14: slow at 0650-0630 and 0B40-0940, "check that objects hidden behind the
	 * city are not drawn")
	 */
	bool corridor_hidden = false;

	if (level_view_on && view_is_on_foot() && portal.outside)
	{
		roof = city_roof_under(level_eye_out, level_eye_across, e->z);
		if (roof >= 0)
		{
			seen = city_seen[roof][city_seen_patch(&city_towers[roof], level_eye_out, level_eye_across)];
			corridor_hidden = !city_seen_has(city_seen_doorway, roof);
		}
		/*
		 * Jumping a street: the piece of street you're over has its own table (city.h,
		 * city_seen_street; the user, 2026-11-18). Without it every tower was drawn, and to the
		 * ground: 606k pixels mid-jump, VDP1 missed 8-10 frames a jump and the roof ahead went
		 * missing. (There's no roof under you, so nothing for floor_hides, below; and the corridor's
		 * still looked at: the doorway's table says what it sees of the towers, not of the streets)
		 */
		else
		{
			const int street = city_street_under(level_eye_out, level_eye_across, e->z);

			if (street >= 0)
				seen = city_seen_street[street];
		}
	}
	/*
	 * Inside the corridor, only what's seen through the doorway. Every tower was looked at from in
	 * there, every frame: tested against the view and the doorway, against the hiders, its sides
	 * trimmed, to send 5-11 sides in the end. The boxes took 31-59% of a frame walking to the
	 * stairs, the frame 53-59 fps (stairs_sky.steps, 2026-11-13)
	 */
	else if (level_view_on && view_is_on_foot() && portal.inside && e->z <= CITY_DOORWAY_EYE)
		seen = city_seen_doorway; // (city.h: worked out ahead, for the widest doorway)
	if (level_view_on)
	{
		frustum_slopes(&level_view, &city_slope_up, &city_slope_down);
		/*
		 * The roof under you hides what's below it: stood H over it and at least d from its
		 * nearest edge, every line of sight leaves the roof d or more out, H lower: so nothing's
		 * seen below a slope of H / d down from your eye, whichever way you look. Stood in the
		 * middle of a roof (d 250, H 35) that's far shallower than the screen's bottom, and the
		 * towers' sides end there (grey_side_add), not at the screen's bottom behind the roof:
		 * VDP1 has no depth buffer and filled all of that, under the roof it drew last. With the
		 * skyline ring whole (2026-11-13) that was the difference between 30 fps and 60 looking
		 * back from the CD block's hub. One division, once a frame; near an edge (d small) it's
		 * steeper than the screen's and changes nothing
		 */
		floor_hides_none(&stand_floor);
		if (roof >= 0 && FLOOR_HIDES)
		{
			// The roof's box, in the world's x and y: the boxes are in the seen rows' order, so its
			// place is its bit (city_seen_bit). Before, a search of all 285
			const int i = CORRIDOR_BOXES + city_seen_bit(roof);
			const world_rect *r = &grey_boxes[i].rect;

			floor_hides_begin(&stand_floor, e->x, e->y, e->z, r->x_min, r->x_max, r->y_min, r->y_max, grey_boxes[i].height);
		}
		if (roof >= 0)
		{
			const city_tower *t = &city_towers[roof];
			const int h = e->z - t->height;
			int d = level_eye_out - t->out_min;

			d = JO_MIN(d, t->out_max - level_eye_out);
			d = JO_MIN(d, level_eye_across - t->across_min);
			d = JO_MIN(d, t->across_max - level_eye_across);
			if (h > 0 && d > 16)
			{
				// (rounded steeper, and a little more: it errs towards drawing)
				const int slope = -((h * FRUSTUM_SLOPE_ONE) / d) - 8;

				if (slope > city_slope_down)
					city_slope_down = slope;
			}
		}
		/*
		 * The towers that hide others this frame (game/skyline.h): the nearest ones in front of
		 * you that stand over your eye. A whole block (2 x 2, touching) where all four do, as one
		 * hider as low as its lowest, and every tower on its own
		 */
		skyline_begin(&city_skyline, e->x, e->y, e->z, level_view.forward[0], level_view.forward[1]);
		for (int g = 0; g < GREY_GROUPS; ++g)
		{
			const grey_group *group = &grey_groups[g];
			const int lowest = group->lowest;

			if (group->first < CORRIDOR_BOXES || !grey_group_seen(seen, group))
				continue; // (a block that's hidden itself hides nothing that's seen: as its towers, below)
			if (lowest >= e->z)
			{
				const skyline_box block = {(short)(group->middle.x - group->half.x + 1), (short)(group->middle.x + group->half.x - 1),
										   (short)(group->middle.y - group->half.y + 1), (short)(group->middle.y + group->half.y - 1),
										   (short)lowest};

				skyline_offer(&city_skyline, &block);
			}
			// (and its towers too: one guard page in a block of lower towers hides more than the
			// block does, as low as its lowest)
			for (int i = group->first; i <= group->last; ++i)
				if (grey_city_seen(seen, i) &&		 // (not one that's hidden itself: and the seen table's
													 // byte first, before the box itself is read)
					grey_boxes[i].height >= e->z) // (one you see over is turned away: don't box it up)
				{
					const skyline_box tower = grey_skyline_box(&grey_boxes[i]);

					skyline_offer(&city_skyline, &tower);
				}
		}
	}
	/*
	 * The groups nearest first (game/near_first.h): the mesh has room for so many faces, and one
	 * that doesn't fit is left out. In the plan's order it was the end of the list, the hub's rows,
	 * right under you up the CD block's lift (the user, 2026-11-16). Nearest first, it's the
	 * furthest, deep in the fog. The corridor's two groups go first (as they always did)
	 */
	_Static_assert(GREY_GROUPS <= NEAR_FIRST_MAX, "near_first.h orders up to NEAR_FIRST_MAX");
	int group_distance[GREY_GROUPS];
	unsigned char group_order[GREY_GROUPS];

	for (int g = 0; g < GREY_GROUPS; ++g)
		group_distance[g] = g < 2 ? -1 : JO_ABS(grey_groups[g].middle.x - e->x) + JO_ABS(grey_groups[g].middle.y - e->y);
	near_first_order(group_distance, GREY_GROUPS, group_order);
	// This frame's state for grey_groups_draw (both CPUs read it)
	grey_frame_seen = seen;
	grey_frame_corridor_hidden = corridor_hidden;
	for (int o = 0; o < GREY_GROUPS; ++o)
		grey_frame_order[o] = group_order[o];
	// Out in the city on foot, the blocks shared with the slave (GREY_ON_SLAVE): its share queued
	// first, so it works while this CPU does its own. Elsewhere (the corridor, the mirror's pass,
	// the arena) all of them here, as before
	if (GREY_ON_SLAVE && grey_slave_meshes != JO_NULL && level_view_on && view_is_on_foot() && portal.outside && !mirror_shade)
	{
		slave_draw_job(grey_slave_job);
		grey_groups_draw(&grey_out, 0);
	}
	else
		grey_groups_draw(&grey_out, -1);
}

/*
 * The corridor's walls on foot (corridor_faces: its two sides and the far end's left half), as
 * the boxes are: each 250 piece a quad for the glowing base and one for the dark body above it,
 * cut to the view. Sorted by their furthest corner: they bound the corridor, so from inside they're
 * behind everything in it (a piece's middle came out nearer than the stairs' fronts beside it, and
 * was drawn over their ends). Out in the city they're its outside, seen from behind (both faces are
 * drawn). Fogged a level at each corner: a 250 piece runs a long way into the fog
 */
static unsigned int corridor_frame = 0; // the frames the corridor's walls are drawn: the base's pulse

static void corridor_walls_add(const corridor *passage)
{
	world_point from[CORRIDOR_FACES], to[CORRIDOR_FACES];
	const jo_color base = corridor_pulse(corridor_frame += (unsigned)jo_core_get_framerate()); // (fields: the same pace at 30 fps)
	// Each piece's two parts, bottom to top
	const int part_bottom[2] = {WALL_BOTTOM_Z, WALL_BASE_TOP_Z};
	const int part_top[2] = {WALL_BASE_TOP_Z, CORRIDOR_TOP_ON_FOOT};

	const bool deep = city_deep();

	corridor_faces(passage, from, to);
	for (int i = 0; i < CORRIDOR_FACES; ++i)
	{
		const bool along_x = from[i].y == to[i].y;
		const int line = along_x ? from[i].y : from[i].x;
		const int start = along_x ? from[i].x : from[i].y;
		const int end = along_x ? to[i].x : to[i].y;
		const int dir = end > start ? 1 : -1;
		const int eye_along = along_x ? level_view.eye.x : level_view.eye.y;
		// From the city, a side wall you're not beyond (0: across_min's, 1: across_max's) shows
		// only its inside, and only through the doorway: the rest is behind the far end's wall. So
		// a piece wholly outside one of the doorway's planes is hidden, and isn't drawn. Only
		// left out, never cut by them (as before, the far end's wall is drawn over what's behind
		// it). The doorway's planes that can hide the floor (floor_planes) do: the sill can't hide
		// a wall that stands on the floor, and the right side hides nothing unless you're beyond
		// across_max's wall, when it's left in
		const bool beyond = i == 0 ? portal.eye_across < passage->across_min : portal.eye_across > passage->across_max;
		unsigned hiding = portal.outside && i < 2 && !beyond ? portal.floor_planes : 0;

		// The whole face first: wholly outside, none of it's drawn; wholly inside, no piece needs
		// testing
		if (hiding != 0)
		{
			frustum_point c[4];

			level_side_corners(along_x, line, start, end, WALL_BOTTOM_Z, CORRIDOR_TOP_ON_FOOT, c);
			hiding = level_rect_classify(&c[0], &c[2], hiding);
			if (hiding == FRUSTUM_OUTSIDE)
				continue;
		}

		for (int a = start; a != end;)
		{
			// The next column 250 on near you, 500 or 1000 further along (each piece's fog goes in
			// a straight line between its ends; far off, a piece is a few pixels across); or the
			// face's end if that's nearer (the far end's half). Near you, 500 too if there's no fog
			// at either end of it: it's all nearer than the fog starts (depth along a straight piece
			// goes evenly from one end to the other), so there's nothing for the fog to follow, and
			// the near pieces, always cut at the screen's edges, are halved
			const int off = a - eye_along < 0 ? eye_along - a : a - eye_along;
			// (From deep in the city: the whole face in one, 2 quads for up to 36)
			int step = deep ? end - a : dir * (off < 1000 ? 250 : off < 2000 ? 500 : 1000);
			int b;

			if (off < 1000 && !deep)
			{
				const int b2 = (dir > 0 ? a + 2 * step > end : a + 2 * step < end) ? end : a + 2 * step;

				if (object_fog_level(along_x ? a : line, along_x ? line : a) == 0 &&
					object_fog_level(along_x ? b2 : line, along_x ? line : b2) == 0)
					step *= 2;
			}
			b = (dir > 0 ? a + step > end : a + step < end) ? end : a + step;

			for (int k = 0; k < 2; ++k)
			{
				frustum_point c[4];
				unsigned planes;

				level_side_corners(along_x, line, a, b, part_bottom[k], part_top[k], c);
				if (hiding != 0 && level_rect_classify(&c[0], &c[2], hiding) == FRUSTUM_OUTSIDE)
					continue; // behind the far end's wall, from the city
				planes = level_planes_rect(&c[0], &c[2], FRUSTUM_SCREEN);
				if (planes != FRUSTUM_OUTSIDE)
					level_face_add(&grey_out, c, 4, planes, k == 0 ? base : CORRIDOR_BODY, LEVEL_FOG_CORNERS, JO_3D_SORT_MAX,
								   level_side_lies(c));
			}
			a = b;
		}
	}
}

void draw_corridor_boxes(const corridor *passage, const wall_clip_camera *camera)
{
	(void)camera; // cut to level_view, this frame's planes (level_view_begin)
	if (passage == JO_NULL || !passage->open || corridor_meshes == JO_NULL)
		return;
	grey_boxes_work_out(passage);
	level_mesh_begin(&grey_out, grey_mesh_points, grey_mesh_polygons, grey_mesh_attributes, GREY_POINTS_MAX,
					 GREY_QUADS_MAX);
	{
		int frc = jo_time_get_frc(); // the debug line's "sd": the boxes (utils/perf.h)

		grey_boxes_add();
		perf_part_add(PERF_SIDES, frc);
		frc = jo_time_get_frc(); // and "co": the corridor's walls
		if (level_view_on && view_is_on_foot())
			corridor_walls_add(passage); // else with the arena's (draw_corridor_walls)
		perf_part_add(PERF_CORRIDOR, frc);
	}
	if (grey_out.quad_count == 0)
		return;
	grey_mesh.data.points = grey_mesh_points;
	grey_mesh.data.polygons = grey_mesh_polygons;
	grey_mesh.data.attributes = grey_mesh_attributes;
	grey_mesh.data.point_count = (unsigned short)grey_out.point_count;
	grey_mesh.data.polygon_count = (unsigned short)grey_out.quad_count;
	/*
	 * In the corridor the slave draws it (slave_draw.h). Out in the city this CPU does: there the
	 * master was waiting 4 to 21 ms a frame for the slave (a whole frame is 16.7: the debug
	 * screen's "mwait", jo_core_master_wait_time), cpu 99-163% at the CD block's hub, and drawn
	 * here instead the wait went and the cpu was 48-96% (hub.steps, 2026-11-13). The towers' big
	 * near faces are what the slave was slow with; why isn't known yet (docs/BACKLOG.md)
	 */
	if (portal.outside)
		jo_3d_mesh_draw(&grey_mesh);
	else
		slave_draw_mesh(&grey_mesh);
}

/*
 * The glass floor on foot, cut to the view in 3D as everything else, and seen through the doorway
 * from the city. All in one mesh:
 *   - near you (within GLASS_OUTLINED along the corridor), the tiles, each outlined in white: the
 *     seams. They used to be the arena's floor (VDP2) showing through the gaps between the tiles,
 *     but that floor is one plane at one height: on foot it had to lie under the city, 3000 down,
 *     where its grid shimmered and fogged black (the black over the hexagons at the start). VDP2 is
 *     left the sky and a black background now (main.c). A white floor under the tiles (VDP1) took
 *     VDP1 to two frames: it filled the floor twice. Outlines are VDP1 lines, a few pixels each,
 *     on the tiles' own corners (glass_outline_add): no second fill, no extra corners for SGL
 *   - further off both ways, the glass as one quad (no seams show that far into the fog)
 * The tiles must lie over the far glass, which is under everything else. So the polygons are
 * chained (JO_3D_SORT_PREVIOUS: each drawn straight after the one before), behind a first one that's sorted
 * by its furthest corner (JO_3D_SORT_MAX): a dot at the floor's deepest point (glass_anchor)
 */
#define GLASS_SEAM JO_COLOR_RGB(255, 255, 255)
// Only tiles this near (along the corridor) are outlined: past it the seams are a pixel or two in the
// fog, and each outline is three more polygons for SGL to sort (the stairs' view went to 30 fps)
#define GLASS_OUTLINED 1000

// Which of mesh m's points from `first` to before `last` is deepest in front of the camera
static int level_deepest(const level_mesh *m, int first, int last)
{
	const frustum *v = &level_view;
	int deepest = first, depth = -32000 * FRUSTUM_ONE;

	for (int k = first; k < last; ++k)
	{
		const int d = (jo_fixed2int(m->points[k].x) - v->eye.x) * v->forward[0] +
					  (jo_fixed2int(m->points[k].y) - v->eye.y) * v->forward[1] +
					  (jo_fixed2int(m->points[k].z) - v->eye.z) * v->forward[2];

		if (d > depth)
		{
			depth = d;
			deepest = k;
		}
	}
	return deepest;
}

/*
 * A point added to mesh m straight ahead of the camera, as deep as its point `deepest`: in the middle
 * of the screen across, so jo always draws it. (The deepest point itself is usually on an edge the floor
 * was cut to: the view's sides are a little wider than the screen (frustum.h), and a dot there was
 * off the screen to jo, which then skipped it. The chain had no key of its own and took the one
 * before it in the slave's list, the nearest there is: facing across the corridor, the floor was
 * drawn over the grey boxes and the map. Play-test 2026-11-08, tests/e2e/floor_chain.steps)
 * The depth is the same dot product as level_deepest's, x FRUSTUM_ONE; the camera's forward is
 * FRUSTUM_ONE long too, so the point is eye + forward x depth / FRUSTUM_ONE^2: two shifts by 10
 * (FRUSTUM_ONE is 1024), no division. Without room for one more point, the deepest itself
 */
static int level_ahead(level_mesh *m, int deepest)
{
	const frustum *v = &level_view;
	const int depth = ASR((jo_fixed2int(m->points[deepest].x) - v->eye.x) * v->forward[0] +
							  (jo_fixed2int(m->points[deepest].y) - v->eye.y) * v->forward[1] +
							  (jo_fixed2int(m->points[deepest].z) - v->eye.z) * v->forward[2], 10); // world units
	jo_pos3D_fixed *p;

	if (m->point_count >= m->points_max)
		return deepest;
	p = &m->points[m->point_count];
	p->x = jo_int2fixed(v->eye.x + (ASR(v->forward[0] * depth, 10)));
	p->y = jo_int2fixed(v->eye.y + (ASR(v->forward[1] * depth, 10)));
	// At the deepest point's height (the floor's), not the eye's: the floor's drawn over it there, as it
	// was over the deepest point (the dot is black; in the middle of the sky it showed). Looking down
	// or up, that moves it a little nearer or further than `depth`: forward[2] x the height between
	p->z = m->points[deepest].z;
	return m->point_count++;
}

/*
 * The chain's first polygon (slot 0, kept for it): a quad with all four corners on one point, as deep
 * as the floor's deepest (a dot; drawn first, and the floor drawn over it), sorted JO_3D_SORT_MAX. Every other
 * polygon of the floor is JO_3D_SORT_PREVIOUS, drawn straight after it in the order they were added: so the
 * whole floor's drawn at its deepest point's depth, behind everything stood on it, the tiles on the
 * far glass and the outlines on the tiles. Chained off a tile instead (one moved to the front), its
 * outline had gone in before it, and the tile was drawn over it
 */
static void glass_anchor(level_mesh *m, int point)
{
	jo_3d_polygon *q = &m->polygons[0];

	for (int k = 0; k < 4; ++k)
		q->vertices[k] = (unsigned short)point;
	q->normal.x = JO_FIXED_0;
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	set_corridor_wall_attribute(&m->attributes[0], JO_COLOR_RGB(0, 0, 0));
	m->attributes[0].sort = (unsigned char)((m->attributes[0].sort & ~3) | JO_3D_SORT_MAX);
}

// The seams' white, fogged by level: twice as fast as a tile darkens (object_fog_flat_colour only
// takes off up to 16 of 31 steps: the white seams stayed grey to the far glass), so they fade out
static jo_color glass_seam_colour(int level)
{
	const int steps = 31 - (object_fog_flat_colour(GLASS_SEAM, level) & 31);

	return (jo_color)depth_fog_darken((unsigned short)GLASS_SEAM, steps * 2);
}

// One outline polygon into mesh m: a polyline (JO_VDP1_POLYLINE: a quad's four edges, nothing filled) or
// a line (JO_VDP1_LINE: from its first corner to its second), on the points given, chained (JO_3D_SORT_PREVIOUS)
static void glass_line_add(level_mesh *m, int p0, int p1, int p2, int p3, unsigned int kind, jo_color colour)
{
	colour = mirror_colour(colour);
	jo_3d_polygon *q;
	jo_3d_polygon_attribute *a;

	if (m->quad_count >= m->quads_max)
		return;
	q = &m->polygons[m->quad_count];
	a = &m->attributes[m->quad_count];
	q->normal.x = JO_FIXED_0;
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	q->vertices[0] = (unsigned short)p0;
	q->vertices[1] = (unsigned short)p1;
	q->vertices[2] = (unsigned short)p2;
	q->vertices[3] = (unsigned short)p3;
	a->plane = JO_3D_DUAL_PLANE;
	a->sort = (unsigned char)(JO_3D_SORT_PREVIOUS | ((kind >> 16) & 0x1c) | JO_3D_NO_OPTION);
	a->texture_id = JO_3D_NO_TEXTURE;
	a->draw_mode = (unsigned short)((JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((kind >> 24) & 0xc0));
	a->color = colour;
	a->gouraud_table = 0;
	a->direction = (unsigned short)(kind & 0x3f);
	++m->quad_count;
}

/*
 * A white outline on the polygon at mesh m's points first .. first + n - 1 (a tile, just added),
 * chained after it so it's drawn on it. VDP1 lines: a polyline listed a, b, c, b draws just a-b
 * and b-c (and back: the same pixels), with no line across the tile; a line (JO_VDP1_LINE) one edge.
 * whole: all of it (a tile cut by the corridor's wall or the view, or one of the scattered ones by
 * the hole). Otherwise a whole hexagon, and only its three edges from corner 2 to 5 (corridor.c
 * lists them round from its point at +out): one of each pair of opposite edges, so every seam
 * between two tiles gets exactly one line, its neighbour drawing the edge it doesn't. Outlined on
 * both sides, every seam's two lines were twice the pixels for VDP1, each drawn twice over: the
 * stairs' foot went to 30 fps
 */
static void glass_outline_add(level_mesh *m, int first, int n, bool whole, jo_color colour)
{
	if (!whole)
	{
		glass_line_add(m, first + 2, first + 3, first + 4, first + 3, JO_VDP1_POLYLINE, colour);
		glass_line_add(m, first + 4, first + 5, first + 5, first + 4, JO_VDP1_LINE, colour);
		return;
	}
	for (int k = 0; k < n; k += 2)
	{
		// An odd count: the last corner's edge back to the first, alone
		if (k + 1 >= n)
			glass_line_add(m, first + k, first, first, first, JO_VDP1_LINE, colour);
		else
			glass_line_add(m, first + k, first + k + 1, first + (k + 2 < n ? k + 2 : 0), first + k + 1, JO_VDP1_POLYLINE,
						   colour);
	}
}

/*
 * The floor's tiles are worked out on the slave (slave_draw.h, a job), not only drawn there: the
 * master was over 100% walking up the corridor while the slave idled 4-10 ms a frame, and the
 * floor was 23-28% of it (the debug line's `fl`, 2026-11-13). The master lays the far glass
 * first (its Gouraud tables come from object_fog's one count for the frame, which the master's
 * walls take from too: not to be shared between the CPUs), and leaves the job what it worked out.
 * The tiles read the corridor, the view and the fog's distances, none of which the master
 * changes before it waits for the slave (main.c's slave_draw_end), and write only glass_out and
 * the corridor's mesh
 */
static struct
{
	const corridor *passage;
	unsigned planes;
	int eye_out, near_from, near_to, tiles_from;
} glass_job;

static void glass_tiles_add(void)
{
	const corridor *passage = glass_job.passage;
	const unsigned planes = glass_job.planes;
	const int eye_out = glass_job.eye_out, near_from = glass_job.near_from, near_to = glass_job.near_to;
	const int tiles_from = glass_job.tiles_from;
	// The column of tiles being worked through (they're laid a column at a time, along out), and
	// the planes it crosses: tested once as a box, its tiles only against those
	int column_out = -1;
	unsigned column_planes = 0;

	// The tiles near you, each with its outline
	for (int t = 0; t < passage->tile_count; ++t)
	{
		const corridor_tile *tile = &passage->tiles[t];
		const int out = corridor_out(passage, tile->centre);
		frustum_point corners[CORRIDOR_TILE_CORNERS];
		// Every corner's within CORRIDOR_HEX_R of its centre: the square round that holds it
		const frustum_point centre = {tile->centre.x, tile->centre.y, 0};
		const frustum_point half = {CORRIDOR_HEX_R, CORRIDOR_HEX_R, 0};
		const int first_point = glass_out.point_count;
		unsigned need;
		int level;

		if (out < near_from - CORRIDOR_HEX_R || out > near_to + CORRIDOR_HEX_R)
			continue; // over the far glass: no tiles out there
		// A new column: the whole of it as one box, across the corridor and a hexagon along out.
		// From the city most columns are wholly outside the doorway (one test, not one a tile),
		// and a column wholly in view (0) has nothing left to test or cut. Every tile's centre in
		// a column is at the same out (corridor_open)
		if (out != column_out)
		{
			const world_point a = corridor_point(passage, out - CORRIDOR_HEX_R, passage->across_min);
			const world_point b = corridor_point(passage, out + CORRIDOR_HEX_R, passage->across_max);
			const frustum_point column_centre = {(a.x + b.x) >> 1, (a.y + b.y) >> 1, 0};
			const frustum_point column_half = {((a.x > b.x ? a.x - b.x : b.x - a.x) >> 1) + 1,
											   ((a.y > b.y ? a.y - b.y : b.y - a.y) >> 1) + 1, 0};

			column_out = out;
			column_planes = frustum_classify_box(&level_view, column_centre, column_half, planes);
		}
		if (column_planes == FRUSTUM_OUTSIDE)
			continue;
		need = column_planes != 0 ? level_planes_box(centre, half, column_planes) : 0;
		if (need == FRUSTUM_OUTSIDE)
			continue;
		if (glass_out.quad_count + 8 > glass_out.quads_max)
			break; // no room: the rest are left out this frame
		for (int k = 0; k < tile->count; ++k)
		{
			corners[k].x = tile->corners[k].x;
			corners[k].y = tile->corners[k].y;
			corners[k].z = 0;
		}
		level = object_fog_enabled ? object_fog_level(tile->centre.x, tile->centre.y) : 0;
		// (LEVEL_FOG_NONE: no Gouraud table taken, the fog's in the colour)
		if (!level_face_add(&glass_out, corners, tile->count, need, object_fog_flat_colour(glass_shades[tile->shade], level),
							LEVEL_FOG_NONE, JO_3D_SORT_PREVIOUS, false))
			continue;
		if (out > eye_out - GLASS_OUTLINED && out < eye_out + GLASS_OUTLINED)
			glass_outline_add(&glass_out, first_point, glass_out.point_count - first_point,
							  need != 0 || tile->count != 6 || out < CORRIDOR_TAIL_COLUMNS * CORRIDOR_HEX_STEP + CORRIDOR_HEX_R,
							  glass_seam_colour(level));
	}
	if (glass_out.point_count == 0)
		return; // none of the floor's on the screen
	// The deepest point of the far glass, or with none on the screen (near the corridor's end,
	// looking at it), of the tiles: the chain's first, put straight ahead of the camera at that depth
	glass_anchor(&glass_out, level_ahead(&glass_out, tiles_from > 0 ? level_deepest(&glass_out, 0, tiles_from)
																	 : level_deepest(&glass_out, 0, glass_out.point_count)));
	corridor_mesh.data.point_count = (unsigned short)glass_out.point_count;
	corridor_mesh.data.polygon_count = (unsigned short)glass_out.quad_count;
	slave_draw_mesh_here(&corridor_mesh); // on the CPU that built it
}

static void draw_glass_floor(const corridor *passage)
{
	// From the city, only the doorway's planes that can hide the floor (grey_portal)
	const unsigned planes = FRUSTUM_SCREEN | (portal.outside ? portal.floor_planes : 0);
	world_point eye_floor;
	int eye_out, near_from, near_to;

	if (level_view.eye.z <= 0)
		return; // under the floor (a roof in the city below it): its top can't be seen
	eye_floor.x = (short)level_view.eye.x;
	eye_floor.y = (short)level_view.eye.y;
	eye_out = corridor_out(passage, eye_floor);
	// Tiles only as far as they're outlined (GLASS_OUTLINED), either way: past that they're a
	// few pixels each in the fog, and the far glass in their place is a shade apart at most. Each
	// tile drawn is tested, cut and fogged: out to 1750, as before, the view looking down the
	// corridor from the yard (and in from the doorway, from the city) was a few % short of 60 fps
	near_from = JO_MAX(eye_out - GLASS_OUTLINED, 0);
	near_to = JO_MIN(eye_out + GLASS_OUTLINED, CORRIDOR_LENGTH);
	level_mesh_begin(&glass_out, corridor_points, corridor_polygons, corridor_attributes, CORRIDOR_POINTS_MAX,
					 CORRIDOR_QUADS_MAX);
	glass_out.quad_count = 1; // slot 0: the chain's first (glass_anchor)
	// The far glass either side: each a quad across the corridor, the corners fogged (Gouraud)
	for (int part = 0; part < 2; ++part)
	{
		const int from = part == 0 ? 0 : near_to;
		const int to = part == 0 ? near_from : CORRIDOR_LENGTH;
		const world_point a = corridor_point(passage, from, passage->across_min);
		const world_point b = corridor_point(passage, to, passage->across_max);
		const frustum_point c[4] = {{a.x, a.y, 0}, {b.x, a.y, 0}, {b.x, b.y, 0}, {a.x, b.y, 0}};
		unsigned need;

		if (from >= to)
			continue;
		level_cut_exact = true; // far wider than the screen: cut at its edges
		need = level_planes_rect(&c[0], &c[2], planes);
		level_cut_exact = false;
		if (need != FRUSTUM_OUTSIDE)
			level_face_add(&glass_out, c, 4, need, glass_shades[1], LEVEL_FOG_CORNERS, JO_3D_SORT_PREVIOUS, false);
	}
	// The tiles: worked out and drawn by the slave (glass_tiles_add), from what's worked out here
	glass_job.passage = passage;
	glass_job.planes = planes;
	glass_job.eye_out = eye_out;
	glass_job.near_from = near_from;
	glass_job.near_to = near_to;
	glass_job.tiles_from = glass_out.point_count;
	slave_draw_job(glass_tiles_add);
}

void draw_corridor_floor(const corridor *passage, const wall_clip_camera *camera)
{
	// What the camera sees of the floor, worked out only once something needs cutting to it:
	// then no corner is behind the camera or far off the screen (VDP1 would wrap it into a spike)
	world_point seen[4];
	bool seen_known = false;
	int points = 0;
	int quads = 0;
	// Looking down from up high (a roof), the floor's seen further aside than the level view
	// reaches (corridor_cone_below), in world units
	const int below_reach = corridor_cone_below(0) >> 4;
	// Whether the far glass is under the tiles: they're chained after it (JO_3D_SORT_PREVIOUS), all drawn
	// straight after it, far back. Without it (near the corridor's far end), the chain hung off
	// the first tile listed, by the arena's wall behind you, and the tiles were drawn over the
	// grey box's steps: each is sorted by its own furthest corner instead
	bool far_glass = false;

	if (passage == JO_NULL || !passage->open || corridor_meshes == JO_NULL)
		return;
	if (level_view_on && view_is_on_foot())
	{
		draw_glass_floor(passage); // cut to the view in 3D, and seen through the doorway from the city
		return;
	}
	if (portal.outside)
		return; // out in the city: the corridor's floor is behind its walls (grey_portal)
	// Past the detail, the rest of the corridor as one quad of glass, cut to the screen: from a
	// hexagon's width short of it, under the last tiles' jagged edge (the tiles are JO_3D_SORT_PREVIOUS after
	// it, so they lie over it). The seams between the tiles are left open: the arena's floor (VDP2)
	// shows through them, a lighter navy than the glass, for nothing. A floor quad under them all
	// in a seam colour cost VDP1 the whole floor twice over: 30 fps
	if (!view_ground_quad(seen))
		return; // the camera can't see the floor at all
	seen_known = true;
	if (camera != JO_NULL)
	{
		const int detail = corridor_out(passage, camera->eye) + GLASS_DETAIL - 2 * CORRIDOR_HEX_R;
		world_point cut[CORRIDOR_CLIP_MAX];
		int n;

		if (detail < CORRIDOR_LENGTH)
		{
			const int far_from = detail > 0 ? detail : 0;
			const world_point far[4] = {
				corridor_point(passage, far_from, passage->across_min),
				corridor_point(passage, CORRIDOR_LENGTH, passage->across_min),
				corridor_point(passage, CORRIDOR_LENGTH, passage->across_max),
				corridor_point(passage, far_from, passage->across_max),
			};

			n = corridor_clip(far, 4, seen, cut);
			if (n > 0)
				far_glass = add_glass(cut, n, glass_shades[1], GLASS_FOG_CORNERS, quads > 0, &points, &quads);
		}
	}
	for (int t = 0; t < passage->tile_count; ++t)
	{
		const corridor_tile *tile = &passage->tiles[t];
		const int place = camera != JO_NULL ? glass_tile_place(camera, tile->centre, below_reach) : 2;
		world_point cut[CORRIDOR_CLIP_MAX];
		const world_point *corners = tile->corners;
		int n = tile->count;

		if (place == 0)
			continue;
		if (place == 2)
		{
			if (!seen_known)
			{
				if (!view_ground_quad(seen))
					return; // the camera can't see the floor at all
				seen_known = true;
			}
			n = corridor_clip(tile->corners, tile->count, seen, cut);
			corners = cut;
			if (n == 0)
				continue; // not on the screen
		}
		if (!add_glass(corners, n, glass_shades[tile->shade],
					   object_fog_enabled ? object_fog_level(tile->centre.x, tile->centre.y) : 0, far_glass, &points,
					   &quads))
			break; // no room: the rest are left out this frame
	}
	if (quads == 0)
		return;
	corridor_mesh.data.point_count = (unsigned short)points;
	corridor_mesh.data.polygon_count = (unsigned short)quads;
	slave_draw_mesh(&corridor_mesh); // the slave draws it (slave_draw.h)
}

/*
 * The glass itself: two streaks of light across it, half-transparent (VDP1 reads the pixel
 * behind each of theirs: 6 times a plain pixel's cost, but they're thin), just this side of it, so
 * they're drawn over the reflection: it reads as a pane, solid, not a way through
 */
#define GLINT_POINTS 24
#define GLINT_QUADS 12
static jo_pos3D_fixed glint_points[GLINT_POINTS];
static jo_3d_polygon glint_polygons[GLINT_QUADS];
static jo_3d_polygon_attribute glint_attributes[GLINT_QUADS];
static jo_3d_mesh glint_mesh;

/*
 * You (game/body.h): the skeleton's bones, each one flat strip from a joint to the next, turned to
 * face whoever's looking (a billboard along the bone: from any side a limb looks the same width,
 * as a tube would, for one quad). Filled in the skin's colour, with a rim of light round it (a
 * VDP1 polyline chained after it: 4 thin lines).
 *
 * Drawn twice from the same joints, which is the point of it: from your own eyes, in the world's
 * matrix (level_body_draw(true): no head, you're inside it), and in the mirror's (false), where
 * level_view is the reflected eye's. So what you see of your arms is what the mirror shows.
 *
 * Finer than the world's whole units: a hand's 20 units from your eye, where a unit is 8 pixels,
 * and joints snapped to whole units would judder. The body's worked out x16 (BODY_SUB), and cut by
 * a copy of the view with its eye and its planes' distances x16 too: the same planes, in the finer
 * measure. It hangs from the camera's eye (whole units, as the camera moves), so it's steady in
 * your view.
 *
 * Call it between slave_draw_begin and slave_draw_end, each pass.
 *
 * Cost: a division a bone for the strip's across (body_across), up to two more for the edges it
 * shares with its neighbours (body_mitre): 18 bones a pass, never per pixel or per corner. And the
 * cut's, only for a bone crossing the near plane or an edge
 */
#define BODY_FAR 500 // further than this from the mirror's eye, a silhouette (level_body_draw)
#define BODY_POINTS 112
#define BODY_QUADS 80
static jo_pos3D_fixed body_points[BODY_POINTS];
static jo_3d_polygon body_polygons[BODY_QUADS];
static jo_3d_polygon_attribute body_attributes[BODY_QUADS];
static jo_3d_mesh body_mesh;
static frustum_point body_world[BODY_JOINTS]; // the joints in the world, x16
static bool body_on = false;				  // this frame: there's a body to draw
static const body_skin *body_look = &body_skin_glass;

void level_body_clear(void)
{
	body_on = false;
}

static bool body_console = false; // posed at the CD room's podium (BODY_CONSOLE): level_body_draw shows less

/*
 * Off the data bus (game/landing.h), the camera starts behind you: the body's ahead of it, not
 * round it (body_ahead_x, _y: whole units, the same the camera was moved back by), its head drawn
 * while the camera's outside it, and brightening out of nothing (body_glow_skin: the glass skin
 * scaled, 12 colours a frame)
 */
static int body_ahead_x = 0, body_ahead_y = 0;
static bool body_head = false;
static int body_glow = 256;
static body_skin body_glow_skin;

void level_body_arrival(int ahead_x, int ahead_y, int glow, bool head)
{
	body_ahead_x = ahead_x;
	body_ahead_y = ahead_y;
	body_head = head;
	body_glow = glow;
	if (glow >= 256)
	{
		body_look = &body_skin_glass;
		return;
	}
	for (int i = 0; i < BODY_PARTS; ++i)
	{
		const unsigned short colours[2] = {body_skin_glass.fill[i], body_skin_glass.rim[i]};
		unsigned short *out[2] = {&body_glow_skin.fill[i], &body_glow_skin.rim[i]};

		// Each channel (5 bits) times the glow: bit 15 kept, so never see-through. (Unsigned: a
		// signed shift is a libgcc call on the SH-2)
		for (int k = 0; k < 2; ++k)
		{
			const unsigned c = colours[k], g = (unsigned)(glow < 0 ? 0 : glow);

			*out[k] = (unsigned short)(0x8000 | (((((c >> 10) & 31) * g) >> 8) << 10) | (((((c >> 5) & 31) * g) >> 8) << 5) |
									   (((c & 31) * g) >> 8));
		}
	}
	body_look = &body_glow_skin;
}

void level_body_set(body *b, body_state *state, int yaw, int feet)
{
	// The way you face, and your right, x1024 (walker.h: yaw 0 faces north, -y; right is east, -x)
	const int forward_x = -walker_sin(yaw), forward_y = -walker_cos(yaw);
	const int right_x = forward_y, right_y = -forward_x;
	int ground;

	body_on = false;
	body_console = state->mode == BODY_CONSOLE;
	if (!level_view_on)
		return;
	// Your eye is the camera's: however high that is above your feet now (its bob, a landing's dip,
	// lying after the crash). Never lower than a head lying on the floor
	state->eye = (level_view.eye.z - feet) << BODY_SUB_SHIFT;
	// (climbing, your feet are on the ledge's top already and the eye's still below it: negative)
	if (state->eye < 10 * BODY_SUB && state->mode != BODY_CLIMB)
		state->eye = 10 * BODY_SUB;
	body_update(b, state);
	ground = (level_view.eye.z << BODY_SUB_SHIFT) - state->eye;
	for (int k = 0; k < BODY_JOINTS; ++k)
	{
		const body_point *j = &b->joint[k];

		// (round the camera's eye; off the bus, ahead of it: level_body_arrival)
		body_world[k].x = ((level_view.eye.x + body_ahead_x) << BODY_SUB_SHIFT) + (ASR(j->x * right_x + j->y * forward_x, 10));
		body_world[k].y = ((level_view.eye.y + body_ahead_y) << BODY_SUB_SHIFT) + (ASR(j->x * right_y + j->y * forward_y, 10));
		body_world[k].z = ground + j->z;
	}
	body_on = true;
}

/*
 * Across bone i, as the view (fine: x16) sees it: square to the bone and to the line of sight from
 * the eye to its middle (their cross product), 1024 long. false if it's seen end on (looking
 * straight down your own arm): nothing to show. The one division a bone: a reciprocal of the
 * cross product's length, then multiplies
 */
static bool body_across(int i, const frustum *fine, int *across)
{
	const frustum_point a = body_world[body_bones[i].from], b = body_world[body_bones[i].to];
	const int along_x = b.x - a.x, along_y = b.y - a.y, along_z = b.z - a.z;
	// From the eye to the bone's middle: only its direction matters, so it's halved until it fits
	// 10 bits (the products below stay in 32)
	int to_x = ((a.x + b.x) >> 1) - fine->eye.x, to_y = ((a.y + b.y) >> 1) - fine->eye.y, to_z = ((a.z + b.z) >> 1) - fine->eye.z;
	int x, y, z, length, recip;

	while (to_x > 1023 || to_x < -1023 || to_y > 1023 || to_y < -1023 || to_z > 1023 || to_z < -1023)
	{
		to_x >>= 1;
		to_y >>= 1;
		to_z >>= 1;
	}
	x = ASR(along_y * to_z - along_z * to_y, 6);
	y = ASR(along_z * to_x - along_x * to_z, 6);
	z = ASR(along_x * to_y - along_y * to_x, 6);
	length = frustum_isqrt((unsigned int)(x * x + y * y + z * z));
	if (length < 8)
		return false;
	recip = (1 << 24) / length;
	across[0] = ASR(x * recip, 14);
	across[1] = ASR(y * recip, 14);
	across[2] = ASR(z * recip, 14);
	return true;
}

/*
 * The edge two strips share where one bone ends and the next begins (an elbow, a knee): halfway
 * between their two acrosses, so neither strip pinches or sticks out at the bend: a mitre, as a
 * picture frame's corner. The sum of the two (each 1024 long) points the right way and is
 * 2 cos(t) long, t half the angle between them; the edge has to be 1 / cos(t), longer the sharper
 * the bend, to keep both strips their width. So it's the sum x 2 / |sum|^2 (x1024 again): one
 * division a joint, no square root. false past 120 degrees between them (the edge would be over
 * twice the width, a spike): each strip keeps its own square end there
 */
static bool body_mitre(const int *one, const int *other, int *edge)
{
	const int x = one[0] + other[0], y = one[1] + other[1], z = one[2] + other[2];
	const int size = ASR(x * x + y * y + z * z, 10); // |sum|^2, 4096 for the same across twice
	int scale;

	if (size < 1024)
		return false;
	scale = (2048 << 10) / size;
	edge[0] = ASR(x * scale, 10);
	edge[1] = ASR(y * scale, 10);
	edge[2] = ASR(z * scale, 10);
	return true;
}

static void body_build(bool own_eyes, bool in_job); // below

/*
 * In the mirror, your body's worked out on the slave as well as drawn there (slave_draw.h, a job):
 * the mirror's pass was 37-54% of a frame at the glass (cpu 116-127%, 47-51 fps), the body 8-15%
 * of it on the master, while the slave idled. Queued first in the pass (main.c), it's built while
 * the master works out the reflected boxes. It reads the joints (level_body_set, before both
 * passes), the mirror's view and its tint (set before the pass, put back after slave_draw_end),
 * and writes only the body's own mesh. From your own eyes it's built here: it's the main pass's
 * last thing, so there's nothing for the master to do meanwhile
 */
static void body_mirror_job(void)
{
	body_build(false, true);
}

// A forearm's: from an elbow (the console's pose draws only these and the hands)
static bool bone_from_elbow(int joint)
{
	return joint == BODY_ELBOW || joint == BODY_ELBOW + BODY_SIDE;
}

void level_body_draw(bool own_eyes)
{
	if (own_eyes)
		body_build(true, false);
	else
		slave_draw_job(body_mirror_job);
}

static void body_build(bool own_eyes, bool in_job)
{
	// Your own eyes: cut at the near plane and the guard band only (VDP1 clips the rest for less
	// than a cut costs). The mirror: at the glass's edges too (planes 1 .. 4 there)
	const unsigned cut_by = own_eyes ? FRUSTUM_GUARD : FRUSTUM_SCREEN | FRUSTUM_GUARD;
	frustum fine; // level_view in the body's x16
	level_mesh m;
	bool far_off = false;
	int across[BODY_BONES][3]; // each bone's across, 1024 long (body_across)
	bool seen[BODY_BONES];	   // drawn this pass, and not end on

	if (!body_on || !level_view_on || body_glow <= 0)
		return; // (off the bus, a glow of 0: not there yet)
	/*
	 * Far off in the mirror (over BODY_FAR from the reflected eye: you're under 30 pixels tall), a
	 * silhouette: each strip filled in its rim's colour, no rim drawn, no hands or feet (a pixel
	 * or two each). 11 polygons for 36: every polygon is ~0.45% of a frame of jo's work whoever
	 * draws it (the body in the mirror was 12%: film 2026-11-10), and at that size the rims were
	 * all you saw of it anyway
	 */
	if (!own_eyes)
	{
		const int dx = body_world[BODY_NECK].x - (level_view.eye.x << BODY_SUB_SHIFT);
		const int dy = body_world[BODY_NECK].y - (level_view.eye.y << BODY_SUB_SHIFT);

		far_off = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) > BODY_FAR * BODY_SUB;
	}
	fine = level_view;
	fine.eye.x <<= BODY_SUB_SHIFT;
	fine.eye.y <<= BODY_SUB_SHIFT;
	fine.eye.z <<= BODY_SUB_SHIFT;
	for (int i = 0; i < fine.count; ++i)
		fine.planes[i].offset <<= BODY_SUB_SHIFT;
	level_mesh_begin(&m, body_points, body_polygons, body_attributes, BODY_POINTS, BODY_QUADS);
	// Each bone's across first: a strip's ends need its neighbours' too
	for (int i = 0; i < BODY_BONES; ++i)
	{
		const int part = body_bones[i].part;

		/*
		 * At the CD room's podium, from your own eyes, only your forearms and hands: the rest's under
		 * the view, and your upper arms start behind your eye (cut at the near plane every frame, and
		 * big on the screen: the panel went from 83% of a frame to 99% with them, cd_bit_cpu.steps)
		 */
		const bool console_hidden = own_eyes && body_console && part != BODY_PART_HAND &&
									bone_from_elbow(body_bones[i].from) == false;

		// (the head: not from inside it. Off the bus, seen from behind, it is: body_head)
		seen[i] = !(own_eyes && !body_head && i < BODY_BONES_HEAD) && !(far_off && (part == BODY_PART_HAND || part == BODY_PART_FOOT)) &&
				  !console_hidden && body_across(i, &fine, across[i]);
	}
	for (int i = 0; i < BODY_BONES; ++i)
	{
		const body_bone *bone = &body_bones[i];
		const frustum_point a = body_world[bone->from], b = body_world[bone->to];
		const jo_color fill = (jo_color)(far_off ? body_look->rim[bone->part] : body_look->fill[bone->part]);
		int start[3], end[3], n;
		frustum_point corners[4], cut[FRUSTUM_POLY_MAX];
		const frustum_point *p = corners;
		unsigned planes;
		const int first = m.point_count;

		if (!seen[i])
			continue;
		// Its two ends' edges: shared with the bone before and the bone after in a limb (the
		// table lists a limb's bones in a row: each starts at the joint the last ended at)
		for (int k = 0; k < 3; ++k)
			start[k] = end[k] = across[i][k];
		if (i > 0 && body_bones[i - 1].to == bone->from && seen[i - 1])
			body_mitre(across[i - 1], across[i], start);
		if (i + 1 < BODY_BONES && body_bones[i + 1].from == bone->to && seen[i + 1])
			body_mitre(across[i], across[i + 1], end);
		for (int k = 0; k < 4; ++k)
		{
			const frustum_point *joint = k < 2 ? &a : &b;
			const int *edge = k < 2 ? start : end;
			const int half = (k == 0 || k == 3 ? -1 : 1) * (k < 2 ? bone->half_from : bone->half_to);

			corners[k].x = joint->x + (ASR(edge[0] * half, 10));
			corners[k].y = joint->y + (ASR(edge[1] * half, 10));
			corners[k].z = joint->z + (ASR(edge[2] * half, 10));
		}
		planes = frustum_classify(&fine, corners, 4, FRUSTUM_SCREEN | FRUSTUM_GUARD);
		if (planes == FRUSTUM_OUTSIDE)
			continue;
		n = 4;
		if (planes & cut_by)
		{
			n = frustum_clip(&fine, planes & cut_by, corners, 4, cut);
			p = cut;
		}
		if (n < 3 || m.point_count + n > m.points_max || m.quad_count + (n - 1) / 2 + n > m.quads_max)
			continue;
		// x16 to 16.16: 12 more bits
		for (int k = 0; k < n; ++k)
		{
			m.points[first + k].x = p[k].x << (16 - BODY_SUB_SHIFT);
			m.points[first + k].y = p[k].y << (16 - BODY_SUB_SHIFT);
			m.points[first + k].z = p[k].z << (16 - BODY_SUB_SHIFT);
		}
		m.point_count += n;
		// A fan of quads, as level_face_add's
		for (int k = 1; k < n - 1; k += 2)
		{
			jo_3d_polygon *q = &m.polygons[m.quad_count];
			jo_3d_polygon_attribute *at = &m.attributes[m.quad_count];
			const int last = k + 2 < n ? k + 2 : n - 1;

			q->normal.x = JO_FIXED_0;
			q->normal.y = JO_FIXED_0;
			q->normal.z = JO_FIXED_1;
			q->vertices[0] = (unsigned short)first;
			q->vertices[1] = (unsigned short)(first + k);
			q->vertices[2] = (unsigned short)(first + k + 1);
			q->vertices[3] = (unsigned short)(first + last);
			set_corridor_wall_attribute(at, mirror_colour(fill));
			at->sort = (unsigned char)((at->sort & ~3) | JO_3D_SORT_CENTER);
			++m.quad_count;
		}
		// The rim of light, drawn straight after it: one polyline round a whole strip; round a cut
		// one (more corners), a line an edge
		if (far_off)
			continue;
		if (n == 4)
			glass_line_add(&m, first, first + 1, first + 2, first + 3, JO_VDP1_POLYLINE, (jo_color)body_look->rim[bone->part]);
		else
			for (int k = 0; k < n; ++k)
			{
				const int next = first + (k + 1 < n ? k + 1 : 0);

				glass_line_add(&m, first + k, next, next, first + k, JO_VDP1_LINE, (jo_color)body_look->rim[bone->part]);
			}
	}
	if (m.quad_count == 0)
		return;
	body_mesh.data.points = body_points;
	body_mesh.data.polygons = body_polygons;
	body_mesh.data.attributes = body_attributes;
	body_mesh.data.point_count = (unsigned short)m.point_count;
	body_mesh.data.polygon_count = (unsigned short)m.quad_count;
	// The slave draws it (slave_draw.h): on the master its 28 polygons were 13% of a frame in the
	// mirror (film 2026-11-10). Its arrays aren't touched again until the slave's done: the second
	// pass comes after slave_draw_end
	if (in_job)
		slave_draw_mesh_here(&body_mesh); // on the slave, which built it
	else if (own_eyes && body_console)
		jo_3d_mesh_draw(&body_mesh); // (at the podium, this CPU: handed to the slave in the CD room, the master
									 // waited for it and the panel went from 86% to 99%, the cause not found; the glow's job did the same)
	else
		slave_draw_mesh(&body_mesh);
}

/*
 * They move as a reflection's light does: each is a band GLINT_BAND tall, slanting up the glass,
 * and how high it is on the glass goes with how far you are from it, so walking at the glass the
 * streaks slide down it, and back up as you walk away (the user, 2026-11-14: "the mirror blue
 * effect needs to scroll down when moving closer, rather than being fixed"). A unit nearer is half
 * a unit down; the band goes up the glass and off its top, and after a gap comes up from below
 * again, every GLINT_PERIOD of distance (a power of two: a mask, not a remainder). The second runs
 * half a period behind the first. Each is cut to the pane's height; where it crosses the pane is
 * the slant's across at those heights: the pane's ~506 high, taken as 512 (a shift, no division)
 */
#define GLINT_BAND 256
#define GLINT_PERIOD 1024

static void mirror_glints(const corridor *passage)
{
	// Each streak: a slanting band up the glass, from (bottom across, top across) in sixteenths of
	// its width: a sixteenth of it wide (the first), half that (the second)
	static const unsigned char streaks[2][2] = {{3, 7}, {9, 12}};
	const int width = passage->across_max - passage->across_min;
	const int band = width >> 4; // a sixteenth across: the wider streak
	world_point eye;
	int eye_out;
	level_mesh m;

	eye.x = (short)level_view.eye.x;
	eye.y = (short)level_view.eye.y;
	eye_out = corridor_out(passage, eye);
	level_mesh_begin(&m, glint_points, glint_polygons, glint_attributes, GLINT_POINTS, GLINT_QUADS);
	for (int k = 0; k < 2; ++k)
	{
		const int bottom = passage->across_min + ((width * streaks[k][0]) >> 4);
		const int top = passage->across_min + ((width * streaks[k][1]) >> 4);
		const int wide = k == 0 ? band : band >> 1;
		// The band's top, up from the glass's foot: half your distance, round the period
		const int phase = ((eye_out >> 1) + k * (GLINT_PERIOD >> 1)) & (GLINT_PERIOD - 1);
		int z_high = WALL_BOTTOM_Z + phase, z_low = z_high - GLINT_BAND;
		/*
		 * And across with it: the slant alone moved the band ~0.4 across for each unit down, nearly
		 * straight down, where a real reflection's light slides diagonally (the user, 2026-11-14).
		 * The whole slant drifts 3/8 of a unit across for each unit the band moves, the same way the
		 * slant leans: ~0.8 across a unit down in all, about 40 degrees. Centred (less 3/16 of the
		 * period), so it drifts either side of where it was drawn
		 */
		const int drift = ((phase * 3) >> 3) - ((GLINT_PERIOD * 3) >> 4);
		frustum_point corners[4];
		const int first = m.quad_count;
		int at_low, at_high;

		z_high = z_high > CORRIDOR_TOP_ON_FOOT ? CORRIDOR_TOP_ON_FOOT : z_high;
		z_low = z_low < WALL_BOTTOM_Z ? WALL_BOTTOM_Z : z_low;
		if (z_high - z_low < 8)
			continue; // off the glass, or a sliver at its edge
		// Across where the slant is at those heights, drifted; kept on the glass (a band past its
		// side would shine on the wall)
		at_low = bottom + drift + (ASR((top - bottom) * (z_low - WALL_BOTTOM_Z), 9));
		at_high = bottom + drift + (ASR((top - bottom) * (z_high - WALL_BOTTOM_Z), 9));
		at_low = at_low < passage->across_min ? passage->across_min : at_low;
		at_high = at_high > passage->across_max - wide ? passage->across_max - wide : at_high;
		if (at_low > passage->across_max - wide || at_high < passage->across_min)
			continue; // drifted right off the glass
		corners[0] = grey_point(corridor_point(passage, 1, at_low), z_low);
		corners[1] = grey_point(corridor_point(passage, 1, at_low + wide), z_low);
		corners[2] = grey_point(corridor_point(passage, 1, at_high + wide), z_high);
		corners[3] = grey_point(corridor_point(passage, 1, at_high), z_high);
		if (!level_face_add(&m, corners, 4, FRUSTUM_GUARD, JO_COLOR_RGB(70, 100, 150), LEVEL_FOG_NONE,
							JO_3D_SORT_CENTER, false))
			continue;
		for (int q = first; q < m.quad_count; ++q)
			glint_attributes[q].draw_mode =
				(unsigned short)((glint_attributes[q].draw_mode & ~7) | JO_VDP1_COLOR_CALC_HALF_TRANSPARENT);
	}
	if (m.quad_count == 0)
		return;
	glint_mesh.data.points = glint_points;
	glint_mesh.data.polygons = glint_polygons;
	glint_mesh.data.attributes = glint_attributes;
	glint_mesh.data.point_count = (unsigned short)m.point_count;
	glint_mesh.data.polygon_count = (unsigned short)m.quad_count;
	jo_3d_mesh_draw(&glint_mesh);
}

void level_mirror_end(const corridor *passage, const wall_clip_camera *camera)
{
	level_view = mirror_saved;
	portal = mirror_saved_portal;
	if (object_fog_enabled && camera != JO_NULL)
		object_fog_set_camera(camera->eye, camera->forward_x, camera->forward_y);
	mirror_shade = 0;
	// In the world's own matrix again: the glass's streaks over it all
	mirror_glints(passage);
}

// The end of the reflection: a wall across the corridor at MIRROR_DEPTH, near black, behind
// everything else reflected (sorted by its furthest corner). Drawn in the mirror's matrix, cut by
// the reflected view as the rest is
// (mirror_far_wall itself is below disc_add: it draws the disc's sectors in the glass)
#define FAR_FACES 10 // the wall, and the disc's 8 sectors (and one to spare)
#define FAR_POINTS (FAR_FACES * FRUSTUM_POLY_MAX)
#define FAR_QUADS (FAR_FACES * (FRUSTUM_POLY_MAX / 2))
static jo_pos3D_fixed far_points[FAR_POINTS];
static jo_3d_polygon far_polygons[FAR_QUADS];
static jo_3d_polygon_attribute far_attributes[FAR_QUADS];
static jo_3d_mesh far_mesh;

/*
 * The sky's furniture: the landmarks far off (game/landmarks.h) and the CD block's disc over the
 * city (game/city.h). All flat polygons through the same cut as everything on foot
 * (level_face_add), in one mesh the slave draws.
 *
 * Only when there's a view to cut to (level_view_on: 1st person, cycle or feet). The views from
 * above look down at the floor and never see the horizon, and without the cut every landmark
 * behind the camera would still go to jo to be thrown away, ~0.45% of a frame a polygon.
 * A landmark's box is tested first: out of view, none of its shapes are looked at.
 * Worst case in view at once: two or three landmarks and the disc, ~25 polygons
 */
#define SKY_POINTS 320
#define SKY_QUADS 96
static jo_pos3D_fixed sky_points[SKY_POINTS];
static jo_3d_polygon sky_polygons[SKY_QUADS];
static jo_3d_polygon_attribute sky_attributes[SKY_QUADS];
static jo_3d_mesh sky_mesh;

/*
 * Whether the corridor's walls hide all of it (the box round its corners): from inside the
 * corridor, the walls stand beside you, and their shadow (game/occluder.h, arena_hiders: set up
 * this frame by draw_arena_walls on foot) takes in nearly the whole sky but over the doorway and
 * the strip of sky above the walls' tops. The corridor had no headroom (cpu 99% at 60 fps), and
 * the sky's ~20 polygons there, most of them behind its walls, took it to 51-58 (film
 * 2026-11-12). occluder_hides wants the box within 32 000 of the eye: anything further's drawn
 */
static bool sky_hidden(const frustum_point *c, int n)
{
	int x_min = c[0].x, x_max = c[0].x, y_min = c[0].y, y_max = c[0].y, z_min = c[0].z, z_max = c[0].z;
	frustum_point centre, half;
	const frustum_point *e = &level_view.eye;

	if (!arena_culling)
		return false;
	for (int k = 1; k < n; ++k)
	{
		x_min = JO_MIN(x_min, c[k].x);
		x_max = JO_MAX(x_max, c[k].x);
		y_min = JO_MIN(y_min, c[k].y);
		y_max = JO_MAX(y_max, c[k].y);
		z_min = JO_MIN(z_min, c[k].z);
		z_max = JO_MAX(z_max, c[k].z);
	}
	if (x_min < e->x - 30000 || x_max > e->x + 30000 || y_min < e->y - 30000 || y_max > e->y + 30000)
		return false;
	centre.x = (x_min + x_max) >> 1;
	centre.y = (y_min + y_max) >> 1;
	centre.z = (z_min + z_max) >> 1;
	half.x = ((x_max - x_min) >> 1) + 1;
	half.y = ((y_max - y_min) >> 1) + 1;
	half.z = ((z_max - z_min) >> 1) + 1;
	for (int i = 0; i < CORRIDOR_FACES; ++i)
		if (occluder_hides(&arena_hiders[i], centre, half))
			return true;
	return false;
}

// A flat shape, cut to the view by the screen's edges it crosses (none: as it is; all outside
// one: not at all), unless the corridor's walls hide it. (Cut only past the guard band, as the
// towers are, VDP1 filled more off the screen and the corridor got slower: tried 2026-11-12)
// (and by any more planes: extra, their bits; a landmark's cut by the city's ring, landmark_ring_cut)
static void sky_face_sorted(level_mesh *m, const frustum_point *c, jo_color colour, unsigned extra, int sort)
{
	const unsigned crossed = frustum_classify(m->view != JO_NULL ? m->view : &level_view, c, 4, FRUSTUM_SCREEN | extra);

	if (crossed == FRUSTUM_OUTSIDE || sky_hidden(c, 4))
		return;
	level_face_add(m, c, 4, crossed, colour, LEVEL_FOG_NONE, sort, false);
}

static void sky_face_cut(level_mesh *m, const frustum_point *c, jo_color colour, unsigned extra)
{
	sky_face_sorted(m, c, colour, extra, JO_3D_SORT_CENTER);
}

static void sky_face(level_mesh *m, const frustum_point *c, jo_color colour)
{
	sky_face_cut(m, c, colour, 0);
}

/*
 * Work RAM's city, all round (Akira's Neo-Tokyo: towers to the horizon every way you look): a ring
 * of flat strips facing in, textured with the skyline (tools/make_skyline.py: three rows of towers
 * in one picture, far to near, see-through above them, solid black at their feet).
 *
 * The parallax: the ring's centred not on the arena's middle but on a point that follows you,
 * three quarters of the way. A ring that followed you all the way would be at infinity: it would
 * never move against anything, as the sky doesn't. One that didn't follow at all would be as near
 * as it's drawn. Three quarters, it seems four times as far as it is, and slides as you move
 * against the landmarks, the towers and the arena's walls, which don't follow at all. That's why
 * it's polygons and not a VDP2 picture: a VDP2 layer can only slide as you turn, not as you move,
 * and nothing in the world could stand in front of it. (Three rings, each its own layer following
 * a different share, were tried first: three times the polygons, and the user saw little of the
 * difference: one ring, the depth painted into its texture.)
 *
 * Each strip's a textured quad, so it isn't cut to the view (cut, VDP1 would stretch the whole
 * texture over the piece): it's drawn whole if it's wholly in front of you, on the screen at all,
 * and within the guard band (jo cuts what reaches past it, with the CPU, and VDP1 walks every
 * off-screen pixel of what it's given). So a strip must be narrow enough that one crossing the
 * screen's edge never reaches the guard band's (on foot the screen's edge is 37 degrees aside, the
 * guard band's 57: under 20 degrees wide). With 16 strips, up to 35 degrees each from where you
 * stand in the city, whole strips went as you turned, and looking up (a tall strip's top corners
 * swing out wide), and the sky's pink horizon showed where they'd been (the user, 2026-11-13).
 * 32 strips now, under 17 degrees each: each shows half the picture (SKYLINE.TGA's left half on
 * the even ones, its right on the odd: two sprites cut from the one file), so the skyline's
 * the same, in narrower pieces. 8 to 11 in view.
 *
 * In the arena it stands on the floor, its black foot under the walls: when the walls sink
 * between rounds there's city behind them, not a gap of sky. In the city it's nearer (a smaller
 * ring round you: SKYLINE_RADIUS_CITY) and stands higher over you, so it towers as the city's own
 * do; its foot's just under the horizon (the board's haze is below it), its top
 * SKYLINE_ABOVE_CITY over the eye. Riding the lift up past that, the top stays and the foot rises
 * with you: the city sinks below. World coordinates must stay under 32 768 (jo's 16.16): the
 * centre's at most 3/4 of 14 000 out (the city's far edge), plus the radius
 */
#define SKYLINE_STRIPS 32
#define SKYLINE_FOLLOW 192		  // of 256
#define SKYLINE_RING_CLEAR 6000	  // round the arena: this and 1.5 x its half width off (skyline_add)
#define SKYLINE_RADIUS_MAX 24000  // and no further
#define SKYLINE_RING_MARGIN 600	  // the arena's corners kept this far inside it
#define SKYLINE_TOP_X256 70		  // its height there, of its radius: 4400 at 16 000, as it was drawn
#define SKYLINE_RADIUS_CITY 10000 // on foot: nearer, 6500 off at the least
#define SKYLINE_TOP 4400		  // in the arena; and no higher on foot
#define SKYLINE_ABOVE_CITY 3600	  // on foot, its top over the eye
// and its foot under it: just under the horizon. All it has to do down there is cover the sky's
// last bright band at the horizon: below that the board fades into its fog (main.c, BOARD_HAZE),
// and every row of a strip is VDP1's to fill (from 900 under, the ring took the CD block's hub
// from 53-60 fps to 43-53: hub.steps with the sky and without, 2026-11-13)
#define SKYLINE_BELOW_CITY 400
#define SKYLINE_CORRIDOR_FOOT 1500 // in the corridor: what's lower is behind its walls
#define SKYLINE_BEYOND 4000		   // but not the strips this far out past the corridor's end (skyline_add)
/*
 * The city's ring as skyline_add drew it this frame, for the landmarks drawn after it
 * (landmark_ring_cut): its centre, radius and foot. on: the near, tall ring round you in the city
 */
static struct
{
	bool on;
	int cx, cy, r, foot, top;
} sky_ring;
static jo_3d_polygon_attribute skyline_attribute[2]; // the picture's left half, and its right
// The ring's corners: cos and sin of 0, 11.25, 22.5 ... degrees, x1024 (skyline_load fills it in
// from a quarter turn's worth)
static short skyline_round[SKYLINE_STRIPS][2];
static bool skyline_loaded = false;

static void skyline_load(void)
{
	// cos of 0, 11.25 ... 90 degrees, x1024: the rest of the circle by symmetry
	static const short quarter[9] = {1024, 1004, 946, 851, 724, 569, 392, 200, 0};
	// The picture's two halves (128 x 64: tools/make_skyline.py), each a sprite of its own
	static const jo_tile halves[2] = {{0, 0, 64, 64}, {64, 0, 64, 64}};
	jo_3d_mesh setter; // jo's texture setter works on a mesh: pointed at the one attribute
	// Magenta above the towers: see-through
	const int id = jo_sprite_add_tga_tileset(JO_ROOT_DIR, "SKYLINE.TGA", JO_COLOR_RGB(255, 0, 255), halves, 2);

	for (int k = 0; k < SKYLINE_STRIPS; ++k)
	{
		const int q = k & 7, turn = k >> 3; // which quarter turn, and how far into it
		const int c = quarter[q], sn = quarter[8 - q];

		// A quarter turn on: (cos, sin) becomes (-sin, cos)
		skyline_round[k][0] = (short)(turn == 0 ? c : turn == 1 ? -sn : turn == 2 ? -c : sn);
		skyline_round[k][1] = (short)(turn == 0 ? sn : turn == 1 ? c : turn == 2 ? -sn : -c);
	}
	if (id < 0)
		return;
	for (int h = 0; h < 2; ++h)
	{
		setter.data.polygon_count = 1;
		setter.data.attributes = &skyline_attribute[h];
		// As the glass's: jo_3d_create_plane's defaults, so jo's setter behaves the same
		JO_ZERO(skyline_attribute[h].sort);
		JO_ZERO(skyline_attribute[h].draw_mode);
		JO_ZERO(skyline_attribute[h].gouraud_table);
		skyline_attribute[h].plane = JO_3D_DUAL_PLANE;
		jo_3d_set_mesh_polygon_texture(&setter, id + h, 0);
		// High speed shrink (VDP1's manual; jo's setter): drawn smaller than its texture, VDP1 reads
		// every other texel, not all of them. The ring's nearly always drawn smaller
		jo_3d_set_mesh_polygon_high_speed_shrink(&setter, true, 0);
	}
	skyline_loaded = true;
}

// A textured quad, whole: corners as the texture's top left, top right, bottom right, bottom left
static void sky_textured(level_mesh *m, const frustum_point *c, const jo_3d_polygon_attribute *texture)
{
	jo_3d_polygon *q;

	if (m->point_count + 4 > m->points_max || m->quad_count + 1 > m->quads_max)
		return;
	q = &m->polygons[m->quad_count];
	for (int k = 0; k < 4; ++k)
	{
		m->points[m->point_count + k].x = jo_int2fixed(c[k].x);
		m->points[m->point_count + k].y = jo_int2fixed(c[k].y);
		m->points[m->point_count + k].z = jo_int2fixed(c[k].z);
		q->vertices[k] = (unsigned short)(m->point_count + k);
	}
	q->normal.x = JO_FIXED_0;
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	m->attributes[m->quad_count] = *texture;
	++m->quad_count;
	m->point_count += 4;
}

// ring_dx, ring_dy: how far the ring's slid with you (game/sky_slide.h: the quarter of a slide its
// centre doesn't follow you by)
static void skyline_add(level_mesh *m, int place, int side, int wall, int middle, int ring_dx, int ring_dy)
{
	const short (*round)[2] = skyline_round;
	const frustum_point *e = &level_view.eye;
	/*
	 * Out in the city (past the doorway: portal.outside), the near, tall ring. In the arena and in
	 * the corridor, the far one standing on the floor: from the corridor the near one filled most
	 * of the sky over its walls, and the sky there cost VDP1 every frame (busy 100%, 0 without) and
	 * the CPU 15-25%, where it had no headroom (corridor_still.steps, with and without, 2026-11-12)
	 */
	const bool city = place != PLACE_ARENA && portal.outside;
	/*
	 * Round the arena, the ring must stay outside it: the arena's walls always in front (the
	 * user, 2026-11-13: "the skyline overlaps the arena when zooming in"). Its centre follows you
	 * three quarters of the way, and on the flight down into the cycle the camera's up to 14 000
	 * out: the centre went 10 500 out with it, and the ring, 16 000 round that, cut across the
	 * arena's far side, in front of its walls. (Riding by a wall, a far corner of the arena just
	 * poked through it too.) So:
	 *   - it's further off, and more so for a bigger arena: half as far again as the arena's half
	 *     width, and 6000 (18 000 for the first rounds' arena, 16 000 across; no more than 24 000)
	 *   - its centre's kept near enough the arena's middle, each way, that the arena's furthest
	 *     corner is still inside it: 0.7 x the radius, less the half width and a margin. (A point
	 *     that far out both ways is the radius away: the ring's flat strips cut 0.5% inside that,
	 *     so the margin.) Inside that the parallax is as it was; further out it holds still
	 * And it's taller by as much as it's further, so it stands as high on the screen.
	 * World coordinates stay under 32 768 (jo's 16.16): at most 24 000 + 2400
	 */
	const int half = arena_half();
	const int r_arena = JO_MIN(half + (half >> 1) + SKYLINE_RING_CLEAR, SKYLINE_RADIUS_MAX);
	const int reach = JO_MAX(((r_arena * 181) >> 8) - half - SKYLINE_RING_MARGIN, 0); // 181 / 256: 0.707
	const int fx = ((e->x * SKYLINE_FOLLOW) >> 8) + ring_dx, fy = ((e->y * SKYLINE_FOLLOW) >> 8) + ring_dy;
	const int cx = city ? fx : JO_MAX(-reach, JO_MIN(reach, fx)), cy = city ? fy : JO_MAX(-reach, JO_MIN(reach, fy));
	const int r = city ? SKYLINE_RADIUS_CITY : r_arena;
	const int arena_top = (r_arena * SKYLINE_TOP_X256) >> 8;
	/*
	 * Its foot: in the arena the floor (its black base fills in under the walls as they sink). In
	 * the corridor, SKYLINE_CORRIDOR_FOOT: the corridor's walls hide everything lower from in
	 * there, and VDP1 has no depth buffer: drawn from the floor, it filled the whole hidden lower
	 * part of every strip behind the walls, the same polygons and VDP1 busy 100% against 0
	 * (corridor_still.steps, 2026-11-12)
	 */
	const int foot = city ? JO_MAX(e->z - SKYLINE_BELOW_CITY, CITY_GROUND) : place != PLACE_ARENA ? SKYLINE_CORRIDOR_FOOT : 0;
	const int top = city ? JO_MIN(e->z + SKYLINE_ABOVE_CITY, SKYLINE_TOP) : arena_top;

	/*
	 * But in the corridor, the strips out past its far end stand on the horizon, as the city's
	 * ring does (SKYLINE_BELOW_CITY under your eye): they're what's seen through the far doorway,
	 * over the city. Standing from SKYLINE_CORRIDOR_FOOT like the rest, the sky's pink horizon
	 * showed under them from the stairs on, until you stepped out and the city's ring took over:
	 * its black foot popped in (the user, 2026-11-13). A few strips, a band ~25 pixels high.
	 * Which they are: how far out the strip's middle is, along the corridor (wall_point to
	 * out_point is 1024 of it: a dot product against that, no division)
	 */
	const bool corridor_ring = !city && place != PLACE_ARENA;
	const world_point wall_point = corridor_point_behind(side, wall, 0, middle);
	const world_point out_point = corridor_point_behind(side, wall, 1024, middle);
	const int out_x = out_point.x - wall_point.x, out_y = out_point.y - wall_point.y; // 1024 long

	sky_ring.on = city && skyline_loaded && foot < top;
	sky_ring.cx = cx;
	sky_ring.cy = cy;
	sky_ring.r = r;
	sky_ring.foot = foot;
	sky_ring.top = top;
	if (!skyline_loaded || foot >= top)
		return;
	for (int k = 0; k < SKYLINE_STRIPS; ++k)
	{
		const int next = (k + 1) & (SKYLINE_STRIPS - 1);
		const int x0 = cx + (ASR(round[k][0] * r, 10)), y0 = cy + (ASR(round[k][1] * r, 10));
		const int x1 = cx + (ASR(round[next][0] * r, 10)), y1 = cy + (ASR(round[next][1] * r, 10));
		// (its middle's out, x1024: the two ends' halved. Under 2^15 x 2^10 each: inside 32 bits)
		const bool beyond = corridor_ring && (((x0 + x1) >> 1) - wall_point.x) * out_x + (((y0 + y1) >> 1) - wall_point.y) * out_y >
												 (CORRIDOR_LENGTH + SKYLINE_BEYOND) * 1024;
		const int strip_foot = beyond ? JO_MIN(foot, e->z - SKYLINE_BELOW_CITY) : foot;
		const frustum_point c[4] = {{x0, y0, top}, {x1, y1, top}, {x1, y1, strip_foot}, {x0, y0, strip_foot}};
		const unsigned crossed = frustum_classify(&level_view, c, 4, FRUSTUM_SCREEN);

		// On the screen at all, wholly in front of the eye, and inside the guard band
		if (crossed == FRUSTUM_OUTSIDE || (crossed & (1u << FRUSTUM_NEAR)) != 0 ||
			(crossed != 0 && frustum_classify(&level_view, c, 4, FRUSTUM_GUARD & ~1u) != 0))
			continue;
		/*
		 * In the city, not if a nearer, taller tower hides it (game/skyline.h: this frame's
		 * hiders, picked as the towers were drawn just before): the box round the strip on the
		 * plan, as high as its top
		 */
		if (city)
		{
			const skyline_box strip = {(short)JO_MIN(x0, x1), (short)JO_MAX(x0, x1), (short)JO_MIN(y0, y1), (short)JO_MAX(y0, y1),
									   (short)top};

			if (skyline_hides(&city_skyline, &strip))
				continue;
		}
		if (!sky_hidden(c, 4))
			sky_textured(m, c, &skyline_attribute[k & 1]);
	}
}

/*
 * The landmarks, and a trick played in the city (the user's idea, 2026-11-12). Down among the
 * towers you see little sky, and a landmark seen only now and then over a roof can be made bigger
 * and nearer than it is, so it towers over you: nobody can tell, as long as it's never seen
 * changing. So each has its own nearness and size (landmark_near, landmark_size, x256): its foot
 * is drawn that share of the way from you to where it is, and it's that much larger. They ease
 * towards the place's values (arena or city) only on frames when the landmark's not on the
 * screen. (Drawn nearer by a share of the way from you, it still slides against what's behind it
 * as it would where it is: the share's the same either side.)
 */
#define LANDMARK_NEAR_ARENA 256 // where they are,
#define LANDMARK_SIZE_ARENA 384 // half as big again, to stand over the skyline
#define LANDMARK_NEAR_CITY 160	// in the city: 5/8 of the way to it,
#define LANDMARK_SIZE_CITY 448	// and larger still: 2.8 times as big to the eye
#define LANDMARK_EASE 2			// a frame, while out of sight
static short landmark_near[LANDMARK_COUNT], landmark_size[LANDMARK_COUNT];
static short landmark_drawn_near[LANDMARK_COUNT]; // as drawn this frame (landmark_behind_ring): the A-bus runs to it
static bool landmark_scaled = false;

static int ease_to(int now, int to)
{
	return now < to - LANDMARK_EASE ? now + LANDMARK_EASE : now > to + LANDMARK_EASE ? now - LANDMARK_EASE : to;
}

/*
 * A landmark beyond the city's ring is behind the city: below the ring's foot, nothing of it can
 * be seen. But the ring's only a band of strips (its foot 400 under your eye, skyline_add), and
 * under it there's nothing to hide what's further. Going up the lift the foot rises with you, and
 * the sound chip's capacitors and their board showed under the skyline, stood on the black (the
 * user, 2026-11-13: "The sound landmark goes in front of the background sky when going up
 * elevator"; lift_sound.steps).
 * So it's cut, as everything's cut to the screen: by one more plane, through your eye and the foot
 * of the ring's strip it's seen over. Everything under the strip's foot, as you see it, goes; the
 * neighbouring strips' feet are the same line within a few pixels. Which strip: the one the line
 * from you to the landmark's foot crosses, in front of you (cross products' signs, multiplies
 * only: under 2^15 each side, inside 32 bits). Not if the landmark's on your side of that strip:
 * it's nearer than the ring, stood in the city.
 * Returns the plane's bit, to cut with, or 0. The plane goes in a copy of the view (landmark_view),
 * in the portal's first slot (the sky doesn't use the doorway's planes); the landmark's mesh is cut
 * to that copy until landmark_ring_cut_end. level_view itself isn't changed: the slave may be
 * reading it, building its share of the city (grey_slave_job)
 */
static frustum landmark_view;

static unsigned landmark_ring_cut(int fx, int fy, int height, bool in_front_too)
{
	const frustum_point *e = &level_view.eye;
	const int vx = fx - e->x, vy = fy - e->y;

	if (!sky_ring.on)
		return 0;
	for (int k = 0; k < SKYLINE_STRIPS; ++k)
	{
		const int next = (k + 1) & (SKYLINE_STRIPS - 1);
		const int x0 = sky_ring.cx + (ASR(skyline_round[k][0] * sky_ring.r, 10)), y0 = sky_ring.cy + (ASR(skyline_round[k][1] * sky_ring.r, 10));
		const int x1 = sky_ring.cx + (ASR(skyline_round[next][0] * sky_ring.r, 10)), y1 = sky_ring.cy + (ASR(skyline_round[next][1] * sky_ring.r, 10));
		// Which side of the line you-to-landmark each end of the strip is: the line passes between
		const int side0 = vx * (y0 - e->y) - vy * (x0 - e->x), side1 = vx * (y1 - e->y) - vy * (x1 - e->x);
		int you, it;

		if ((side0 < 0) == (side1 < 0))
			continue;
		if (vx * (((x0 + x1) >> 1) - e->x) + vy * (((y0 + y1) >> 1) - e->y) <= 0)
			continue; // the strip behind you, on the same line
		// Which side of the strip you are, and the landmark: the same side, it's nearer
		you = (x1 - x0) * (e->y - y0) - (y1 - y0) * (e->x - x0);
		it = (x1 - x0) * (fy - y0) - (y1 - y0) * (fx - x0);
		if ((you < 0) == (it < 0) && !in_front_too)
			return 0;
		{
			const frustum_point a = {x0, y0, height}, b = {x1, y1, height};
			const frustum_point above = {(x0 + x1) >> 1, (y0 + y1) >> 1, height + 1000}; // the side kept
			unsigned bit;

			landmark_view = level_view; // (a copy: ~220 bytes, once per landmark in view)
			landmark_view.count = FRUSTUM_PORTAL_FIRST;
			bit = frustum_add_edge(&landmark_view, a, b, above);
			return bit;
		}
	}
	return 0;
}

// The landmark's mesh back to level_view
static void landmark_ring_cut_end(level_mesh *m)
{
	m->view = JO_NULL;
}

/*
 * Behind the city's ring, always (the user, 2026-11-18: the sound landmark "is too close, it needs to
 * be behind the background city"). Drawn 5/8 of the way to where it stands (LANDMARK_NEAR_CITY), the
 * sound chip's capacitors were ~9800 from the CD block's lift: on the ring (SKYLINE_RADIUS_CITY,
 * round a centre that follows you), or inside it, so they stood in front of the skyline, on the
 * black under it. So its foot's pushed out to where the line to it meets the ring, and
 * LANDMARK_BEHIND_RING more, and it's made as much bigger: to the eye it's the same size, only
 * behind the skyline now (landmark_ring_cut hides its foot). From the eye e towards the landmark
 * (d away), the ring (centre c, radius r) is t = -b + sqrt(b^2 - |e - c|^2 + r^2) out, b the eye's
 * offset from c along the way. One square root and three divisions a landmark: per object, once a
 * frame. 64 bits for the squares (up to ~47 000 each way). *near and *size: x256, as landmark_near
 */
#define LANDMARK_BEHIND_RING 800
// jo's points are 16.16: a world coordinate must stay under 32 768. Pushed out and made bigger, a
// landmark's corners go further: its foot is kept so the foot and its half width stay inside this
#define LANDMARK_WORLD_LIMIT 31000

static bool landmark_behind_ring(int ax, int ay, int half_width, int *near, int *size)
{
	const frustum_point *e = &level_view.eye;
	const long long dx = ax - e->x, dy = ay - e->y;
	const long long wx = e->x - sky_ring.cx, wy = e->y - sky_ring.cy;
	long long d2, w2, r2;
	int d, b, ring, drawn, want, needed;

	if (!sky_ring.on)
		return true;
	d2 = dx * dx + dy * dy;
	if (d2 == 0 || d2 >= (1LL << 32))
		return true;
	d = frustum_isqrt((unsigned int)d2);
	if (d <= 0)
		return true;
	b = (int)((wx * dx + wy * dy) / d); // the eye's offset from the ring's centre, along the way
	w2 = wx * wx + wy * wy;
	r2 = (long long)sky_ring.r * sky_ring.r;
	if (w2 >= r2)
		return true; // outside the ring (it hasn't caught up): nothing to be behind
	{
		const long long disc = (long long)b * b - w2 + r2; // > 0: the eye's inside
		ring = disc < (1LL << 32) ? -b + frustum_isqrt((unsigned int)disc) : sky_ring.r;
	}
	drawn = (int)(((long long)d * *near) >> 8);
	// All of it behind the ring, not only its foot's middle: a wide one's ends (the sound chip's
	// board is ~5000 either side, scaled) were nearer than the ring in their own direction
	want = ring + LANDMARK_BEHIND_RING + (int)((long long)half_width * *size / 256);
	if (drawn >= want || drawn <= 0)
		return true; // beyond it already
	needed = want;
	{
		// Inside jo's range (LANDMARK_WORLD_LIMIT), its widest half included: as big as it would be
		// at `want` (an upper bound: a smaller push makes it smaller). Along each axis, the furthest
		// t the foot can go: (limit - the eye's) x d / |d along that axis|. A division an axis
		const long long extent = ((long long)half_width * *size / 256) * want / drawn;
		const long long limit = LANDMARK_WORLD_LIMIT - extent;
		const long long ex = e->x, ey = e->y;

		if (limit <= 0)
			return false;
		if (dx != 0)
		{
			const long long room = dx > 0 ? limit - ex : limit + ex;
			const long long t_max = room > 0 ? room * d / (dx > 0 ? dx : -dx) : 0;

			if (t_max < want)
				want = (int)t_max;
		}
		if (dy != 0)
		{
			const long long room = dy > 0 ? limit - ey : limit + ey;
			const long long t_max = room > 0 ? room * d / (dy > 0 ? dy : -dy) : 0;

			if (t_max < want)
				want = (int)t_max;
		}
		if (want < needed)
			return false; // no room to push it all out: in front of the ring (landmarks_add hides it below its top)
	}
	{
		const int pushed = (int)(((long long)want << 8) / d);

		*size = (int)(((long long)*size * pushed) / *near); // as much bigger: the same size to the eye
		*near = pushed;
	}
	return true;
}

// slide_out, slide_across: the sky slid with you, in the corridor's frame (game/sky_slide.h)
static void landmarks_add(level_mesh *m, int side, int slide_out, int slide_across, unsigned int frame, int place)
{
	const frustum_point *e = &level_view.eye;
	const bool city = place != PLACE_ARENA;

	if (!landmark_scaled)
	{
		for (int i = 0; i < LANDMARK_COUNT; ++i)
		{
			landmark_near[i] = LANDMARK_NEAR_ARENA;
			landmark_size[i] = LANDMARK_SIZE_ARENA;
		}
		landmark_scaled = true;
	}
	for (int i = 0; i < LANDMARK_COUNT; ++i)
	{
		const landmark *l = &landmarks[i];
		landmark_shape shapes[LANDMARK_SHAPES_MAX];
		frustum_point box[4];
		// Its foot, and the way along its plane (a unit step on x or y: corridor_point_behind is
		// a straight map), as it stands; then its foot drawn nearer, by the share
		const world_point at = corridor_point_behind(side, slide_out, l->out, l->across + slide_across);
		const world_point one = corridor_point_behind(side, slide_out, l->out + (l->faces_out ? 0 : 1),
													 l->across + slide_across + (l->faces_out ? 1 : 0));
		const int ux = one.x - at.x, uy = one.y - at.y;
		int near = landmark_near[i], size = landmark_size[i];
		int fx, fy, count;
		bool behind = true;

		// (only as drawn: what eases is landmark_near). If it can't be put behind the ring, it's
		// hidden below the ring's top instead (below): it only shows where it rises over the skyline
		if (city)
			behind = landmark_behind_ring(at.x, at.y, l->half_width, &near, &size);
		landmark_drawn_near[i] = (short)JO_MIN(near, 0x7FFF);
		fx = e->x + (int)(((long long)(at.x - e->x) * near) >> 8);
		fy = e->y + (int)(((long long)(at.y - e->y) * near) >> 8);

		if (l->place == place)
			continue; // you're there: it's all round you, not on the horizon
		// Its plane's four corners (its whole width, the ground to its height)
		for (int k = 0; k < 4; ++k)
		{
			const int along = ASR(((k == 0 || k == 3) ? -l->half_width : l->half_width) * size, 8);

			box[k].x = fx + along * ux;
			box[k].y = fy + along * uy;
			box[k].z = k < 2 ? 0 : ASR(l->height * size, 8);
		}
		// Out of view: none of it's looked at, and it may grow or shrink unseen. Behind the
		// corridor's walls: not drawn either (it doesn't change then: it may be seen any moment)
		if (frustum_classify(&level_view, box, 4, FRUSTUM_SCREEN) == FRUSTUM_OUTSIDE)
		{
			landmark_near[i] = (short)ease_to(landmark_near[i], city ? LANDMARK_NEAR_CITY : LANDMARK_NEAR_ARENA);
			landmark_size[i] = (short)ease_to(landmark_size[i], city ? LANDMARK_SIZE_CITY : LANDMARK_SIZE_ARENA);
			continue;
		}
		if (sky_hidden(box, 4))
			continue;
		count = landmark_shapes(i, frame, shapes);
		{
			// Behind the city's ring: hidden below its foot. In front of it (no room to push it out:
			// landmark_behind_ring), below its top: it can't be drawn behind the ring's towers (VDP1
			// draws far to near, and it's nearer), so only what rises over them is drawn
			const unsigned cut = landmark_ring_cut(fx, fy, behind ? sky_ring.foot : sky_ring.top, !behind);

			if (cut != 0)
				m->view = &landmark_view;

			for (int s = 0; s < count; ++s)
			{
				frustum_point c[4];

				for (int k = 0; k < 4; ++k)
				{
					const int along = ASR(shapes[s].along[k] * size, 8);

					c[k].x = fx + along * ux;
					c[k].y = fy + along * uy;
					c[k].z = ASR(shapes[s].up[k] * size, 8);
				}
				// By its furthest corner (JO_3D_SORT_MAX): drawn before the city's ring, which sorts by
				// its strips' middles, so the ring's towers stand in front of it (the user, 2026-11-18:
				// the sound landmark drawn over the skyline)
				sky_face_sorted(m, c, (jo_color)shapes[s].colour, cut, JO_3D_SORT_MAX);
			}
			landmark_ring_cut_end(m);
		}
	}
}

/*
 * The A-bus: from Backup RAM's hub (the plan's 0B30, its way in) out over the city to Backup RAM
 * itself, the cartridge on the horizon (landmarks.c), so the far landmark's tied to the place you
 * reach it from (the user, 2026-11-14: "the landmark is far away"). On the Saturn the cartridge
 * slot is on the SCU's A-bus, so that's the line here: a long dark strip, rising gently from the
 * hub's roof to the cartridge's foot, data going out along it: a short lit packet sliding along
 * it, out to the cartridge, and again. The cartridge is drawn pulled in towards you (landmarks_add:
 * its near share, and its size), so the bus runs to where it's drawn, not where it stands.
 * Two quads: the strip, the packet over it (chained after it: JO_3D_SORT_PREVIOUS, so it's never
 * under it), each cut to the view as the landmarks are. Eight segments, the packet one of them,
 * cost the approach in drone.steps 52-54 fps where it had been 57-60. Out in the city only.
 * The strip's width is across its line: the line's length is found once a frame (a square root,
 * frustum_isqrt, and a division: per object, not per point)
 *
 * Not joined to the city, for now (the user, 2026-11-15: "looks like it's accessible, when it needs
 * to be blocked"): it starts ABUS_GAP out from the hub's middle, its roof's edge 250 out and then a
 * gap far wider than a jump clears (~225, walker.h), so it reads as out of reach. When Backup RAM
 * opens, set ABUS_GAP to 0 and it runs from the hub's roof again
 */
#define ABUS_GAP 900 // from the hub's middle to where the bus starts: its roof's half (250), then 650 of air
#define ABUS_HALF 120						 // half its width (5.5 m wide)
#define ABUS_DARK JO_COLOR_RGB(62, 74, 104)	 // the cartridge's slate, lighter: it reads over the dark city
#define ABUS_LIT JO_COLOR_RGB(120, 240, 170) // the data on it: the cartridge's label's green
#define ABUS_PACKET_SHIFT 4					 // the packet's a sixteenth of the bus long
#define ABUS_RUN_SHIFT 8					 // and runs its length in 256 frames (~4 s)

static void abus_add(level_mesh *m, int side, int wall, int middle, unsigned int frame)
{
	const city_tower *hub = city_tower_at(CITY_BACKUP_COLUMN, CITY_BACKUP_ROW); // Backup RAM's
	const world_point from = corridor_point_behind(side, wall, (hub->out_min + hub->out_max) >> 1,
												   middle + ((hub->across_min + hub->across_max) >> 1));
	const frustum_point *e = &level_view.eye;
	int which = -1;

	for (int i = 0; i < LANDMARK_COUNT; ++i)
		if (landmarks[i].place == PLACE_BACKUP_RAM)
			which = i;
	if (which < 0)
		return;
	{
		// The cartridge's foot as it's drawn now (landmarks_add's own sums)
		const landmark *l = &landmarks[which];
		const world_point at = corridor_point_behind(side, 0, l->out, l->across);
		const int near = landmark_drawn_near[which] > 0 ? landmark_drawn_near[which] : landmark_near[which];
		const int to_x = e->x + (int)(((long long)(at.x - e->x) * near) >> 8), to_y = e->y + (int)(((long long)(at.y - e->y) * near) >> 8);
		const int dx = to_x - from.x, dy = to_y - from.y;
		const int length = frustum_isqrt((unsigned)(dx * dx + dy * dy)); // under 32 000 each way: fits
		// Where the bus starts, x 256 of the way: ABUS_GAP out (a division, once a frame)
		const int start = length > ABUS_GAP ? (ABUS_GAP << 8) / length : 256;
		// Where the packet is: from the bus's start to its own length short of the far end, over 256
		// frames, round again (a mask; never past the cartridge)
		const int run = start + (int)(((frame & ((1 << ABUS_RUN_SHIFT) - 1)) * (240 - start)) >> 8);
		int across_x, across_y;

		if (length == 0 || start >= 240)
			return;
		across_x = (-dy * ABUS_HALF) / length; // square to the line, ABUS_HALF long
		across_y = (dx * ABUS_HALF) / length;
		for (int part = 0; part < 2; ++part)
		{
			// The strip from end to end; the packet from run / 256 of the way to a sixteenth on
			const int t0 = part == 0 ? start : run, t1 = part == 0 ? 256 : run + (256 >> ABUS_PACKET_SHIFT);
			const int ax = from.x + (ASR(dx * t0, 8)), ay = from.y + (ASR(dy * t0, 8));
			const int bx = from.x + (ASR(dx * t1, 8)), by = from.y + (ASR(dy * t1, 8));
			const int az = hub->height + (ASR((-hub->height) * t0, 8)), bz = hub->height + (ASR((-hub->height) * t1, 8));
			const frustum_point c[4] = {{ax - across_x, ay - across_y, az + 1}, {bx - across_x, by - across_y, bz + 1},
										{bx + across_x, by + across_y, bz + 1}, {ax + across_x, ay + across_y, az + 1}};

			if (part == 0)
				sky_face(m, c, ABUS_DARK);
			else
			{
				const int before = m->quad_count;

				sky_face(m, c, ABUS_LIT);
				for (int q = before; q < m->quad_count; ++q)
					m->attributes[q].sort = (unsigned char)((m->attributes[q].sort & ~3) | JO_3D_SORT_PREVIOUS);
			}
		}
	}
}

/*
 * A box of the drive's works, lined up with the world's axes, between two opposite corners on the
 * floor plan and two heights: the sides turned to the eye, and its underside if the eye's below it
 * (they hang in the sky: nobody's above one yet). Not from inside its plan with the eye between
 * its heights (the lift's beam, when it has you)
 */
static void sky_box(level_mesh *m, world_point a, world_point b, int bottom, int top, jo_color side_x, jo_color side_y, jo_color under)
{
	const int x_min = JO_MIN(a.x, b.x), x_max = JO_MAX(a.x, b.x), y_min = JO_MIN(a.y, b.y), y_max = JO_MAX(a.y, b.y);
	const frustum_point *e = &level_view.eye;
	frustum_point c[4];

	if (e->x < x_min || e->x > x_max)
	{
		const int line = e->x < x_min ? x_min : x_max;

		level_side_corners(false, line, y_min, y_max, bottom, top, c);
		sky_face(m, c, side_x);
	}
	if (e->y < y_min || e->y > y_max)
	{
		const int line = e->y < y_min ? y_min : y_max;

		level_side_corners(true, line, x_min, x_max, bottom, top, c);
		sky_face(m, c, side_y);
	}
	if (e->z < bottom)
	{
		const frustum_point face[4] = {{x_min, y_min, bottom}, {x_max, y_min, bottom}, {x_max, y_max, bottom}, {x_min, y_max, bottom}};

		sky_face(m, face, under);
	}
}

/*
 * The CD block: the disc, and under it the drive (city.h has the measures).
 *
 * The disc is an octagon ring of 8 flat sectors in two dull slates, turn about, lying flat. It
 * doesn't turn: the sector passing the laser does, one a little paler stepping round it (only a
 * colour changes: no point moves, no sine). Dull, as the landmarks are: it's most of the city's
 * sky, and nothing to look at while you're riding or running.
 * Under its hole, the spindle. From the spindle out past the hub, the rail, and on the rail over
 * the hub the pickup: a box, its underside the hatch the lift comes up to, and from its top a thin
 * red beam up to the disc: the laser, the one bright thing here. From the hub's roof up to the
 * hatch, the lift's beam of light.
 * 8 sectors, and 2 or 3 faces each for the spindle, rail, pickup, laser and beam: under 22
 */
#define DISC_SLATE JO_COLOR_RGB(58, 66, 96)
#define DISC_SLATE_ALT JO_COLOR_RGB(46, 52, 80)
#define DISC_READING JO_COLOR_RGB(96, 108, 146)
#define DISC_READ_SHIFT 3 // the sector at the laser moves on every 8 frames: round in about a second
/*
 * Until the CD block's puzzle is solved, the disc isn't right (the user, 2026-11-28: "Can this disc
 * on the landmark show red sectors, maybe flashing, to show that its not working quite right - then
 * when the puzzle is solved, it can show as it does now"): three of its sectors are damaged, flashing
 * between a bright and a dark red, a beat of 16 frames each (the flash's the one change: no point
 * moves). Solved (level_cd_mended), it's whole again
 */
#define DISC_DAMAGED JO_COLOR_RGB(200, 30, 36)
#define DISC_DAMAGED_DIM JO_COLOR_RGB(84, 16, 22)
#define DISC_DAMAGED_SECTORS 0x52 // which (a bit each): 1, 4 and 6, spread round it
#define DISC_FLASH_SHIFT 4
static bool disc_mended = false;
static unsigned int disc_frame = 0; // the sky's frame, for the mirror's copy of the disc (it has none)

void level_cd_mended(bool mended)
{
	disc_mended = mended;
}

// A sector's colour: its slate (two, turn about), the read's paler one at `reading`, or, while it's
// not mended, a damaged one's flashing red
static jo_color disc_sector_colour(int k, int reading)
{
	static const unsigned char sector_bit[8] = {1, 2, 4, 8, 16, 32, 64, 128}; // (no shift by a variable)

	if (!disc_mended && (DISC_DAMAGED_SECTORS & sector_bit[k]))
		return ((disc_frame >> DISC_FLASH_SHIFT) & 1) ? DISC_DAMAGED : DISC_DAMAGED_DIM;
	return k == reading ? DISC_READING : (k & 1) ? DISC_SLATE_ALT : DISC_SLATE;
}
#define DRIVE_SIDE_X JO_COLOR_RGB(40, 44, 66)
#define DRIVE_SIDE_Y JO_COLOR_RGB(30, 34, 54)
#define DRIVE_UNDER JO_COLOR_RGB(22, 24, 40)
#define DRIVE_HATCH JO_COLOR_RGB(120, 150, 170) // the pickup's underside: where the lift arrives
#define DRIVE_LASER JO_COLOR_RGB(190, 40, 50)
#define DRIVE_BEAM JO_COLOR_RGB(110, 170, 190) // the lift's
#define DRIVE_RAIL_HALF 70
#define DRIVE_LASER_HALF 30
#define DRIVE_BEAM_HALF 12
#define DRIVE_SPINDLE_HALF 250
#define DRIVE_DETAIL 3000 // the spindle and rail only from nearer than this to the hub

static void disc_add(level_mesh *m, int side, int wall, int middle, unsigned int frame, int place, bool in_lift)
{
	// An octagon's corners: cos and sin of 0, 45, 90 ... degrees, x1024
	static const short round[8][2] = {{1024, 0}, {724, 724}, {0, 1024}, {-724, 724}, {-1024, 0}, {-724, -724}, {0, -1024}, {724, -724}};
	const int reading = (int)((frame >> DISC_READ_SHIFT) & 7);
	const world_point centre = city_hub_point(side, wall, middle, 0, CITY_DISC_OFFSET);

	disc_frame = frame;
	// The beam's foot: the hub's roof, 1400 under the arena's floor. From the arena that part is
	// underground: drawn, it showed as a line down across the floor in front of the wall (the
	// floor's VDP2, behind every polygon: film 2026-11-12). There it starts at the floor's height
	const int hub_roof = city_tower_at(CITY_HUB_COLUMN, CITY_HUB_ROW)->height;
	/*
	 * And from inside the corridor (on foot, not out in the city), from its walls' top: the walls
	 * hide everything under that, and the far end of the walls is near as far as the beam, so VDP1
	 * (sorting by middles, no depth) can draw a low part of it over them (the user, 2026-11-14: "The
	 * elevator beam from CD ROM drive is visible from the yard after crashing"; not caught on film)
	 */
	const int roof = place == PLACE_ARENA && hub_roof < 0 ? 0
					 : place == PLACE_WORK_RAM && !portal.outside ? CORRIDOR_TOP_ON_FOOT
																 : hub_roof;

	for (int k = 0; k < 8; ++k)
	{
		const int next = (k + 1) & 7;
		// A sector: from the hole's edge out to the rim, between two corners of the octagon
		const frustum_point c[4] = {
			{centre.x + (ASR(round[k][0] * CITY_DISC_HOLE, 10)), centre.y + (ASR(round[k][1] * CITY_DISC_HOLE, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[k][0] * CITY_DISC_RADIUS, 10)), centre.y + (ASR(round[k][1] * CITY_DISC_RADIUS, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[next][0] * CITY_DISC_RADIUS, 10)), centre.y + (ASR(round[next][1] * CITY_DISC_RADIUS, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[next][0] * CITY_DISC_HOLE, 10)), centre.y + (ASR(round[next][1] * CITY_DISC_HOLE, 10)), CITY_DISC_HEIGHT}};

		sky_face(m, c, disc_sector_colour(k, reading));
	}
	/*
	 * The spindle and the rail only near the hub (within DRIVE_DETAIL along the floor): from
	 * further they're a few pixels under the disc, and each is 2 or 3 polygons of jo's work; the
	 * corridor, which had no headroom, ran at 48-51 fps with the sky (film 2026-11-12). The pickup
	 * and its red laser always: they're what says this is a drive
	 */
	{
		const world_point hub = city_hub_middle(side, wall, middle);
		const int dx = level_view.eye.x - hub.x, dy = level_view.eye.y - hub.y;

		if ((dx < 0 ? -dx : dx) < DRIVE_DETAIL && (dy < 0 ? -dy : dy) < DRIVE_DETAIL)
		{
			// The spindle, under the hole
			sky_box(m, city_hub_point(side, wall, middle, -DRIVE_SPINDLE_HALF, CITY_DISC_OFFSET - DRIVE_SPINDLE_HALF),
					city_hub_point(side, wall, middle, DRIVE_SPINDLE_HALF, CITY_DISC_OFFSET + DRIVE_SPINDLE_HALF), CITY_PICKUP_BOTTOM,
					CITY_DISC_HEIGHT, DRIVE_SIDE_X, DRIVE_SIDE_Y, DRIVE_UNDER);
			// The rail: from the spindle out past the pickup, through its middle
			sky_box(m, city_hub_point(side, wall, middle, -DRIVE_RAIL_HALF, -1700),
					city_hub_point(side, wall, middle, DRIVE_RAIL_HALF, CITY_DISC_OFFSET), CITY_PICKUP_BOTTOM + 120,
					CITY_PICKUP_BOTTOM + 230, DRIVE_SIDE_X, DRIVE_SIDE_Y, DRIVE_UNDER);
		}
	}
	// The pickup, over the hub: its underside's the hatch
	sky_box(m, city_hub_point(side, wall, middle, -CITY_PICKUP_HALF, -CITY_PICKUP_HALF),
			city_hub_point(side, wall, middle, CITY_PICKUP_HALF, CITY_PICKUP_HALF), CITY_PICKUP_BOTTOM, CITY_PICKUP_TOP, DRIVE_SIDE_X,
			DRIVE_SIDE_Y, DRIVE_HATCH);
	// The laser: from the pickup's top up to the disc
	sky_box(m, city_hub_point(side, wall, middle, -DRIVE_LASER_HALF, -DRIVE_LASER_HALF),
			city_hub_point(side, wall, middle, DRIVE_LASER_HALF, DRIVE_LASER_HALF), CITY_PICKUP_TOP, CITY_DISC_HEIGHT, DRIVE_LASER,
			DRIVE_LASER, DRIVE_LASER);
	// The lift's beam, from the hub's roof up to the hatch: not while you're in it
	if (!in_lift)
	{
		const world_point a = city_hub_point(side, wall, middle, -DRIVE_BEAM_HALF, -DRIVE_BEAM_HALF);
		const world_point b = city_hub_point(side, wall, middle, DRIVE_BEAM_HALF, DRIVE_BEAM_HALF);
		const frustum_point *e = &level_view.eye;

		// (nor from right beside it, inside the pad: its sides would be at your nose)
		if (e->x < JO_MIN(a.x, b.x) - 100 || e->x > JO_MAX(a.x, b.x) + 100 || e->y < JO_MIN(a.y, b.y) - 100 ||
			e->y > JO_MAX(a.y, b.y) + 100)
			sky_box(m, a, b, roof, CITY_PICKUP_BOTTOM, DRIVE_BEAM, DRIVE_BEAM, DRIVE_BEAM);
	}
}

/*
 * The end of the reflection (declared above, with the mirror): a near-black wall across the
 * corridor at MIRROR_DEPTH, and what the glass shows over it.
 * The wall stood only as high as the corridor's walls, and from near the glass its top is well
 * under the glass's: in the gap, the real landmarks behind the arena showed through the mirror
 * (the user, 2026-11-13: "The landmarks are incorrect in the mirror section: it should show the CD
 * ROM"). So it's MIRROR_SKY_TOP high now (cut to the glass like the rest: it fills the pane), and
 * on it the one thing in the sky behind you: the CD block's disc over the city, its eight sectors
 * seen by the reflected eye. They're far beyond the wall, and VDP1 would draw them first and the
 * wall over them: so each is chained to the wall (JO_3D_SORT_PREVIOUS: drawn straight after it,
 * in the order added). Not cut by the reflection's depth plane (the near plane's stand-in, at the
 * wall): only by the glass's four edges.
 * And it's far wider than the corridor, and taller: the reflected corridor has openings at the
 * side, and through them, where the wall didn't reach, the real world behind the glass showed: the
 * pink of the sky's horizon and the video output's landmark (the user, 2026-11-13: "Fix Landmarks
 * in mirror to be only of the CD Rom, the video output landmark is shown"; mirror_sky.steps,
 * ms_01). Cut to the glass, only what's seen through it is drawn: one polygon however wide it is.
 * Near the glass the glass's view of the wall spreads 2300 / (your distance) times its size, so
 * it's MIRROR_SKY_WIDE either side: from 50 or more from the glass it fills the pane. Kept inside a
 * short (world_point) wherever the corridor is
 */
#define MIRROR_SKY_TOP 12000
#define MIRROR_SKY_WIDE 6000

static void mirror_far_wall(const corridor *passage)
{
	static const short round[8][2] = {{1024, 0}, {724, 724}, {0, 1024}, {-724, 724}, {-1024, 0}, {-724, -724}, {0, -1024}, {724, -724}};
	const world_point a = corridor_point(passage, mirror_depth, passage->across_min - MIRROR_SKY_WIDE);
	const world_point b = corridor_point(passage, mirror_depth, passage->across_max + MIRROR_SKY_WIDE);
	const int middle = (passage->across_min + passage->across_max) >> 1;
	const world_point centre = city_hub_point(passage->side, passage->wall, middle, 0, CITY_DISC_OFFSET);
	const unsigned edges = FRUSTUM_SCREEN & ~(1u << FRUSTUM_NEAR);
	frustum_point corners[4];
	level_mesh m;

	level_mesh_begin(&m, far_points, far_polygons, far_attributes, FAR_POINTS, FAR_QUADS);
	corners[0] = grey_point(a, MIRROR_SKY_TOP);
	corners[1] = grey_point(b, MIRROR_SKY_TOP);
	corners[2] = grey_point(b, WALL_BOTTOM_Z);
	corners[3] = grey_point(a, WALL_BOTTOM_Z);
	if (!level_face_add(&m, corners, 4, FRUSTUM_SCREEN | FRUSTUM_GUARD, JO_COLOR_RGB(16, 16, 32), LEVEL_FOG_NONE,
						JO_3D_SORT_MAX, false))
		return;
	for (int k = 0; k < 8; ++k)
	{
		const int next = (k + 1) & 7;
		const frustum_point c[4] = {
			{centre.x + (ASR(round[k][0] * CITY_DISC_HOLE, 10)), centre.y + (ASR(round[k][1] * CITY_DISC_HOLE, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[k][0] * CITY_DISC_RADIUS, 10)), centre.y + (ASR(round[k][1] * CITY_DISC_RADIUS, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[next][0] * CITY_DISC_RADIUS, 10)), centre.y + (ASR(round[next][1] * CITY_DISC_RADIUS, 10)), CITY_DISC_HEIGHT},
			{centre.x + (ASR(round[next][0] * CITY_DISC_HOLE, 10)), centre.y + (ASR(round[next][1] * CITY_DISC_HOLE, 10)), CITY_DISC_HEIGHT}};
		const unsigned crossed = frustum_classify(&level_view, c, 4, edges);

		if (crossed != FRUSTUM_OUTSIDE)
			level_face_add(&m, c, 4, crossed, disc_sector_colour(k, -1), LEVEL_FOG_NONE, JO_3D_SORT_PREVIOUS, false);
	}
	far_mesh.data.points = far_points;
	far_mesh.data.polygons = far_polygons;
	far_mesh.data.attributes = far_attributes;
	far_mesh.data.point_count = (unsigned short)m.point_count;
	far_mesh.data.polygon_count = (unsigned short)m.quad_count;
	jo_3d_mesh_draw(&far_mesh);
}

/*
 * The two data buses to High Work RAM (docs/WORK_RAM.md, "Draft 2": tools/ram_banks_plan.py draws
 * them): from Low's corners by the pyramid (column 0, rows 0 and E), out north and south round the
 * pyramid, across past the arena, and back in to High's same corners, mirrored. High Work RAM isn't
 * built, so they're seen, not walked: each starts BUS_GAP out from its corner tower's middle (its
 * roof's edge, then air no jump clears), as the A-bus does (abus_add). They rise from the roofs to
 * BUS_TOP as they leave Low (over the guard pages: seen across the city, and from the lift) and come
 * back down to High's roofs.
 *
 * Each bus is a row of sectors, BUS_SECTORS of them, numbered from Low's end: 4 up the first leg,
 * 10 across, 4 down the last. What they show is what's been loaded (the user, 2026-11-29: "Before
 * the CD ROM level, we need to indicate that that part of the city level 'has not loaded'. The
 * design language should be clear from the completion animation that those areas are now
 * unlocked"):
 *
 *  - Not loaded (the CD block's puzzle not solved): grey sectors, the grey of a sector the window's
 *    not read yet (cd_window.h), now and then one dimming, as if it was tried and failed. Or, with
 *    the pause menu's "Not loaded" at wireframe, the same sectors as outlines only.
 *  - Loading: solved, the sectors go green one after another from Low's end, one every
 *    BUS_FILL_EVERY fields, as the window's map showed them doing ("LOADING"). Only while a sector's
 *    in view does it go on: it waits for you to look (you solve it in the room, where the city's
 *    not drawn; it's seen on the ride down, or whenever you first turn to a bus).
 *  - Loaded: the buses as the A-bus is, the cartridge's slate, data on them: a green sector
 *    running from Low's end out, again and again.
 *
 * Each sector's one quad, cut to the view as the landmarks are (sky_face). Their corners are sums:
 * the legs run along the world's axes (the plan's: x out, y across), so a sector's ends are its
 * leg's start plus its number times a step (no square root, no division but the one step a frame
 * of the long leg, as its length depends on the arena's wall). A sector more than BUS_SEEN from the
 * eye isn't drawn: past ~32 000 jo's 16.16 numbers overflow (the far ends are ~47 000 apart), and
 * there a sector 240 wide is a pixel
 */
#define BUS_GAP 900				   // from the corner tower's middle to the bus: its roof's half (250), then 650 of air
#define BUS_BEYOND_WALL 5500	   // across from the corridor's line: past the arena's wall by the pyramid's foot (4500) and 1000
#define BUS_TOP 1500			   // its height across: the arena walls' top (the pyramid's at 8000 from the middle there)
#define BUS_HALF 200			   // half its width (wider than the A-bus: its sectors must read from Low)
#define BUS_SECTOR_GAP 600		   // between two sectors along it: a quarter of one, so they read as sectors from afar (160 closed up: buses_not_loaded.steps)
#define BUS_RAMP_SECTORS 4		   // up the first leg, and down the last (a power of 2: the rise is a shift)
#define BUS_RAMP_SHIFT 2
#define BUS_ACROSS_SECTORS 10	   // along the leg across
#define BUS_SECTORS (2 * BUS_RAMP_SECTORS + BUS_ACROSS_SECTORS)
#define BUS_FILL_SHIFT 4		   // loading: a sector every 16 fields (18 in ~5 s)
#define BUS_SEEN 24000			   // drawn within this of the eye, each way
#define BUS_UNREAD JO_COLOR_RGB(110, 120, 150)	   // not loaded: the window's grey of a sector not read
#define BUS_UNREAD_DIM JO_COLOR_RGB(52, 58, 78)	   // one tried and failed, a moment
#define BUS_READ JO_COLOR_RGB(90, 255, 130)		   // loaded: the window's green of a sector read
#define BUS_LOADED_DARK JO_COLOR_RGB(62, 74, 104) // loaded, between the data: the A-bus's slate (ABUS_DARK)

static int bus_fill = 0; // fields of loading seen (BUS_FILL_SHIFT: the sectors green so far)

/*
 * A sector's colour, by its number from Low's end: not loaded, loading or loaded (above). `outline`
 * is set for a sector that's to be drawn as its outline (not loaded, in the wireframe look)
 */
static jo_color data_bus_colour(int k, unsigned int frame, bool *outline)
{
	const int green = bus_fill >> BUS_FILL_SHIFT;

	*outline = false;
	if (disc_mended && green > BUS_SECTORS + 2)
	{
		// Loaded: data along it, a green sector from Low's end out every 32 steps of 8 fields (the
		// count past the last sector is the wait before the next)
		return (int)((frame >> 3) & 31) == k ? BUS_READ : BUS_LOADED_DARK;
	}
	if (disc_mended && k < green)
		return BUS_READ;
	*outline = settings_value(&game_settings, SETTING_NOT_LOADED) == NOT_LOADED_WIREFRAME;
	// Not loaded: one sector in 32 dims for 4 fields, a different one each time (7 apart: a mask)
	return (((frame >> 2) + (unsigned)k * 7) & 31) == 0 ? BUS_UNREAD_DIM : BUS_UNREAD;
}

static void data_bus_add(level_mesh *m, int side, int wall, int middle, unsigned int frame)
{
	const frustum_point *e = &level_view.eye;
	// Low's column 0 and High's, out from the arena's wall (High's mirrored behind the arena)
	const int low_out = (city_tower_at(0, 0)->out_min + city_tower_at(0, 0)->out_max) >> 1;
	const int high_out = -2 * wall - low_out;
	// The long leg's step: its length depends on the wall (one division a frame, for both buses)
	const int across_step = (low_out - high_out - 2 * BUS_HALF) / BUS_ACROSS_SECTORS;
	bool seen = false;

	for (int bus = 0; bus < 2; ++bus)
	{
		const city_tower *corner = city_tower_at(0, bus == 0 ? 0 : CITY_ROWS - 2); // rows 0 and E
		const int sign = bus == 0 ? -1 : 1;										  // north: less across
		const int start = middle + ((corner->across_min + corner->across_max) >> 1) + sign * BUS_GAP;
		const int line = middle + sign * (wall + BUS_BEYOND_WALL); // the long leg's middle line
		const int far = line + sign * BUS_HALF;					   // the ramps run to its far edge
		const int ramp_step = ASR(far - start, BUS_RAMP_SHIFT); // (negative going north)
		const int low = corner->height;

		for (int k = 0; k < BUS_SECTORS; ++k)
		{
			// The sector's two ends along its leg (o: out, a: across), its two heights, and its width
			int o0, o1, a0, a1, z0, z1;
			frustum_point c[4];
			bool outline;
			jo_color colour;

			if (k < BUS_RAMP_SECTORS)
			{
				// Up out of Low: along across, rising
				o0 = o1 = low_out;
				a0 = start + k * ramp_step;
				a1 = a0 + ramp_step - sign * BUS_SECTOR_GAP;
				z0 = low + ASR((BUS_TOP - low) * k, BUS_RAMP_SHIFT);
				z1 = low + ASR((BUS_TOP - low) * (k + 1), BUS_RAMP_SHIFT);
			}
			else if (k < BUS_RAMP_SECTORS + BUS_ACROSS_SECTORS)
			{
				// Across, past the arena, at the top: along out, from Low's side to High's
				const int i = k - BUS_RAMP_SECTORS;

				a0 = a1 = line;
				o0 = low_out - BUS_HALF - i * across_step;
				o1 = o0 - across_step + BUS_SECTOR_GAP;
				z0 = z1 = BUS_TOP;
			}
			else
			{
				// Down into High: the first leg mirrored, from the far edge back in
				const int i = k - BUS_RAMP_SECTORS - BUS_ACROSS_SECTORS;

				o0 = o1 = high_out;
				a0 = far - i * ramp_step;
				a1 = a0 - ramp_step + sign * BUS_SECTOR_GAP;
				z0 = BUS_TOP - ASR((BUS_TOP - low) * i, BUS_RAMP_SHIFT);
				z1 = BUS_TOP - ASR((BUS_TOP - low) * (i + 1), BUS_RAMP_SHIFT);
			}
			{
				// Its corners in the world: the ends' middles, then BUS_HALF either side of the leg
				const world_point p0 = corridor_point_behind(side, wall, o0, a0), p1 = corridor_point_behind(side, wall, o1, a1);
				const int along_x = p0.x != p1.x; // which world axis the leg runs along
				const int wx = along_x ? 0 : BUS_HALF, wy = along_x ? BUS_HALF : 0;

				if (JO_ABS(((p0.x + p1.x) >> 1) - e->x) > BUS_SEEN || JO_ABS(((p0.y + p1.y) >> 1) - e->y) > BUS_SEEN)
					continue;
				c[0] = (frustum_point){p0.x - wx, p0.y - wy, z0};
				c[1] = (frustum_point){p1.x - wx, p1.y - wy, z1};
				c[2] = (frustum_point){p1.x + wx, p1.y + wy, z1};
				c[3] = (frustum_point){p0.x + wx, p0.y + wy, z0};
			}
			colour = data_bus_colour(k, frame, &outline);
			{
				const int before = m->quad_count;

				sky_face(m, c, colour);
				seen |= m->quad_count > before;
				/*
				 * The wireframe look: jo draws a polygon and a polyline from the same corners, and
				 * only the command differs (jo_3d_set_mesh_polygon_wireframe sets the same; it also
				 * resets the sort, and checks the mesh's polygon count, which isn't set till the end)
				 */
				if (outline)
					for (int q = before; q < m->quad_count; ++q)
						m->attributes[q].direction = JO_VDP1_DIRECTION_COMMAND(JO_VDP1_POLYLINE);
			}
		}
	}
	// Loading goes on while a sector's in sight (and stops once all are green: it stays loaded).
	// Not mended (a fresh puzzle), it starts again from none
	if (!disc_mended)
		bus_fill = 0;
	else if (seen && (bus_fill >> BUS_FILL_SHIFT) <= BUS_SECTORS + 2)
		bus_fill += jo_core_get_framerate();
}

// How far the sky's slid with you (game/sky_slide.h): set as you're moved, eased back a frame at a time
static sky_slide the_sky_slide = {0, 0};

void level_sky_slide(int dx, int dy)
{
	sky_slide_add(&the_sky_slide, dx, dy);
}

void level_sky_draw(int side, int wall, int middle, unsigned int frame, int place, bool in_lift, bool extras)
{
	level_mesh m;
	int slide_out, slide_across;

	/*
	 * The sky slid with you (game/sky_slide.h): in the arena only, where the rounds move you. Out of
	 * it (the corridor, the city) everything stands where it is: the slide's gone by then anyway
	 * (eased away within ~22 s), and if a round's ended early it goes now, under the breach
	 */
	if (place != PLACE_ARENA)
		sky_slide_init(&the_sky_slide);
	sky_slide_frame(&the_sky_slide, side, &slide_out, &slide_across);

	/*
	 * On the flight down into the cycle there's no view (level_view_on: nothing else is cut to it
	 * then), and the sky's furniture wasn't drawn until you'd landed: the skyline and the
	 * landmarks popped in as play began (the user, 2026-11-13). The flight's own view is borrowed
	 * for this one pass: level_view's free then (everything else that reads it asks level_view_on
	 * first), and the corridor's walls, which hide the sky from inside it, aren't up
	 */
	if (!level_view_on && !view_arrival_frustum(&level_view))
		return;
	level_mesh_begin(&m, sky_points, sky_polygons, sky_attributes, SKY_POINTS, SKY_QUADS);
	sky_ring.on = false; // (skyline_add sets it)
	// (the ring's centre follows you three quarters of the way already: it's slid by the rest)
	skyline_add(&m, place, side, wall, middle, (the_sky_slide.x * (256 - SKYLINE_FOLLOW)) >> 8,
				(the_sky_slide.y * (256 - SKYLINE_FOLLOW)) >> 8); // always: without it the sky's pink horizon shows
	// The landmarks and the A-bus: what the draw budget may leave out (game/draw_budget.h). Not the
	// skyline above, nor the CD block's disc below: those are the background itself, and leaving
	// the skyline out showed VDP2's pink horizon where the city should be (the user, 2026-11-15)
	if (extras)
	{
		landmarks_add(&m, side, slide_out, slide_across, frame, place);
		if (place == PLACE_WORK_RAM && portal.outside)
			abus_add(&m, side, wall, middle, frame); // out to Backup RAM
	}
	if (place != PLACE_CD_BLOCK)
		disc_add(&m, side, wall + slide_out, middle + slide_across, frame, place, in_lift);
	/*
	 * The data buses to High Work RAM (loaded once the CD's read), after the disc: up to 36 faces
	 * more, and if the sky's mesh fills (SKY_QUADS), it's their sectors that go, not the disc's
	 */
	if (extras && place == PLACE_WORK_RAM && portal.outside)
		data_bus_add(&m, side, wall, middle, frame);
	for (int f = 0; f < jo_core_get_framerate(); ++f) // (a step a field: the same pace at 30 fps)
		sky_slide_step(&the_sky_slide); // a step back to where everything stands, each frame
	if (m.quad_count == 0)
		return;
	sky_mesh.data.points = sky_points;
	sky_mesh.data.polygons = sky_polygons;
	sky_mesh.data.attributes = sky_attributes;
	sky_mesh.data.point_count = (unsigned short)m.point_count;
	sky_mesh.data.polygon_count = (unsigned short)m.quad_count;
	/*
	 * Drawn by this CPU (it made no difference against handing it to the slave, measured in
	 * corridor_still.steps, 2026-11-12), so the debug line's poly counts it
	 */
	jo_3d_mesh_draw(&sky_mesh);
}

/*
 * A watchdog drone's beam (drone_draw.c): a square pyramid of light, and its edges.
 *
 * Its apex is the sensor, its base a square on the roofs ahead (game/drone.h, drone_beam). Each
 * side facing you is drawn, a triangle cut to the view as every face on foot is (level_face_add),
 * with VDP1's mesh: only the pixels where x + y is
 * even, a screen door you see through. That's the Saturn's own see-through, and the one that works
 * here: VDP1's half-transparency blends only over pixels VDP1 has drawn (their MSB set: SKILLS.md),
 * and behind a drone in the air there's mostly VDP2, the floor and the sky, where it would come out
 * solid. And it reads the frame buffer, 6 times the cost a pixel; mesh writes half the pixels.
 * Then its outline, solid: the two outer rays from the sensor and the line along the rays' ends,
 * each a VDP1 line (one pixel wide however near or far), cut to the view by each of its planes in
 * turn. That's where a cut line's new end is found: a division, but per line (~11 of them), once a
 * frame, not per pixel
 */
#define SCAN_POINTS 128
#define SCAN_QUADS 64
static jo_pos3D_fixed scan_points[SCAN_POINTS];
static jo_3d_polygon scan_polygons[SCAN_QUADS];
static jo_3d_polygon_attribute scan_attributes[SCAN_QUADS];
static jo_3d_mesh scan_mesh;

/*
 * A line from a to b, cut to the view's planes in `planes`: false if none of it's in view. Only the
 * planes the whole beam crosses are passed (level_beam_draw): most frames none, and there's nothing
 * to work out. The planes' bits are walked with a bit moved on by one (bit <<= 1), not made as
 * 1 << i: a shift by a variable count is a library call on the SH-2 (frustum.c has the same)
 */
static bool scan_line_cut(frustum_point *a, frustum_point *b, unsigned planes)
{
	unsigned bit = 1;

	for (int i = 0; planes != 0; ++i, bit <<= 1)
	{
		int da, db;

		if (!(planes & bit))
			continue;
		planes &= ~bit; // (the loop ends after the last plane asked for)
		da = frustum_distance(&level_view, i, *a);
		db = frustum_distance(&level_view, i, *b);
		if (da < 0 && db < 0)
			return false;
		if (da < 0 || db < 0)
		{
			// The point where the line crosses the plane: a share da / (da - db) of the way from
			// a to b (the one division, see above). The distances are x1024 (FRUSTUM_ONE): a
			// line 1500 long is ~1.5 million, and times a difference of 3000 that's past 32 bits.
			// So both are taken down 8 bits first: the share's the same, to a few units in 1500
			frustum_point *out = da < 0 ? a : b;
			const frustum_point from = *a, to = *b;
			const int d = ASR(da - db, 8);

			da >>= 8;
			if (d == 0)
				continue; // the line lies along the plane: nothing to cut
			out->x = from.x + (to.x - from.x) * da / d;
			out->y = from.y + (to.y - from.y) * da / d;
			out->z = from.z + (to.z - from.z) * da / d;
		}
	}
	return true;
}

static void scan_line_add(level_mesh *m, frustum_point a, frustum_point b, unsigned planes, jo_color colour)
{
	jo_3d_polygon *q;
	jo_3d_polygon_attribute *at;

	if (m->point_count + 2 > m->points_max || m->quad_count + 1 > m->quads_max || !scan_line_cut(&a, &b, planes))
		return;
	m->points[m->point_count].x = jo_int2fixed(a.x);
	m->points[m->point_count].y = jo_int2fixed(a.y);
	m->points[m->point_count].z = jo_int2fixed(a.z);
	m->points[m->point_count + 1].x = jo_int2fixed(b.x);
	m->points[m->point_count + 1].y = jo_int2fixed(b.y);
	m->points[m->point_count + 1].z = jo_int2fixed(b.z);
	q = &m->polygons[m->quad_count];
	at = &m->attributes[m->quad_count];
	q->normal.x = JO_FIXED_0;
	q->normal.y = JO_FIXED_0;
	q->normal.z = JO_FIXED_1;
	q->vertices[0] = q->vertices[3] = (unsigned short)m->point_count;
	q->vertices[1] = q->vertices[2] = (unsigned short)(m->point_count + 1);
	set_corridor_wall_attribute(at, colour);
	// A line, not a polygon: VDP1's own command (its first two corners)
	at->sort = JO_3D_SORT_CENTER | ((JO_VDP1_LINE >> 16) & 0x1c) | JO_3D_NO_OPTION;
	at->draw_mode = (JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((JO_VDP1_LINE >> 24) & 0xc0);
	at->direction = JO_VDP1_LINE & 0x3f;
	m->point_count += 2;
	m->quad_count++;
}

void level_beam_draw(const drone_beam *beam, jo_color sheet, jo_color edge)
{
	level_mesh m;
	frustum_point apex, base[4];
	unsigned facing;

	if (!level_view_on)
		return;
	apex.x = beam->apex.x;
	apex.y = beam->apex.y;
	apex.z = beam->apex.z;
	for (int k = 0; k < 4; ++k)
	{
		base[k].x = beam->base[k].x;
		base[k].y = beam->base[k].y;
		base[k].z = beam->base[k].z;
	}
	// The sides you're outside of are the ones that face you (game/drone.h): the back ones would
	// only lie under the front ones, the same screen door twice, at twice VDP1's time
	facing = drone_beam_outside(beam, level_view.eye.x, level_view.eye.y, level_view.eye.z);
	/*
	 * Inside it (it has you), no side faces you from outside: you'd see only its edges, a wireframe,
	 * just when it matters most. So from inside, every side is drawn, seen from within: the walls of
	 * light round you, red (the user, 2026-11-17: "switched to inward facing when detected")
	 */
	const bool inside = facing == 0;

	if (inside)
		facing = 0xF;
	level_mesh_begin(&m, scan_points, scan_polygons, scan_attributes, SCAN_POINTS, SCAN_QUADS);
	for (int k = 0; k < 4; ++k)
	{
		const frustum_point triangle[3] = {apex, base[k], base[(k + 1) & 3]};
		unsigned crossed;
		int first;

		if (!(facing & (1u << k)))
			continue;
		/*
		 * Cut to the screen's edges, not left for VDP1 past them as the city's faces are: tried
		 * (2026-11-24), a see-through side a little over the edge, its screen door walked off the
		 * screen too, took VDP1's overruns at the CD block's hub from 19 to 148 (12 x "hub q0")
		 */
		crossed = frustum_classify(&level_view, triangle, 3, FRUSTUM_SCREEN);
		first = m.quad_count;
		/*
		 * Outside, not a side that reaches behind the eye (one the near plane would cut): that's
		 * you right by it, and it filled the screen as it passed your eye, 42 fps; left out, the
		 * approach in drone.steps went from 46-52 fps to 54-59 (2026-11-14). Its edges still show.
		 * Inside too: cut to the near plane and drawn, the sides passing your eye filled the screen
		 * twice over (watchdogs.steps, 2026-11-17: 53 fps, VDP1 missed 8 frames a second). The
		 * sides ahead of you, that don't reach behind the eye, are the walls you see
		 */
		if (crossed != FRUSTUM_OUTSIDE && !(crossed & (1u << FRUSTUM_NEAR)) &&
			level_face_add(&m, triangle, 3, crossed, sheet, LEVEL_FOG_CAPPED, JO_3D_SORT_CENTER, false))
			for (int i = first; i < m.quad_count; ++i)
				scan_attributes[i].draw_mode |= JO_VDP1_MESH; // the screen door
	}
	// Its edges, solid, every one (seen through the sides, the glass's): the four rays from the
	// sensor, and the square round the base. Fogged as the drone is, by where its sensor is
	edge = object_fog_flat_colour(edge, level_fog_capped(apex.x, apex.y));
	{
		/*
		 * The planes the whole beam crosses, once (its five corners: every edge lies between two of
		 * them, so it can't cross a plane they don't). Before, each of the 8 edges was tested against
		 * all five planes at both ends: 2.8% of the master's frame at the CD block's hub with a drone
		 * in view (the PC sampler, 2026-11-24). Wholly in view, no edge is cut at all
		 */
		const frustum_point corners[5] = {apex, base[0], base[1], base[2], base[3]};
		const unsigned edges = frustum_classify(&level_view, corners, 5, FRUSTUM_SCREEN);

		/*
		 * 8 lines, each its own polygon for jo: they were 123 of 359 late frames at the CD block's hub
		 * (12 x "hub q0", 2026-11-24). Tried: cut to the guard band, not the screen (no change: it's
		 * the polygons, not the cutting); 3 polylines (VDP1's closed outlines of 4 corners: the base's
		 * square, the rays two at a time), 50 late frames fewer, but a polyline has one depth for its
		 * four edges: by its middle, the far edges went behind the see-through sides and showed
		 * through their screen door, dotted; by its nearest corner, they were drawn over a roof in
		 * front of them. Lines, each sorted by its own middle, are right
		 */
		if (edges != FRUSTUM_OUTSIDE)
			for (int k = 0; k < 4; ++k)
			{
				scan_line_add(&m, apex, base[k], edges, edge);
				scan_line_add(&m, base[k], base[(k + 1) & 3], edges, edge);
			}
	}
	if (m.quad_count == 0)
		return;
	scan_mesh.data.points = scan_points;
	scan_mesh.data.polygons = scan_polygons;
	scan_mesh.data.attributes = scan_attributes;
	scan_mesh.data.point_count = (unsigned short)m.point_count;
	scan_mesh.data.polygon_count = (unsigned short)m.quad_count;
	// Drawn by the master: handed to the slave it was worse out in the city (drone_draw.c)
	jo_3d_mesh_draw(&scan_mesh);
}

/*
 * The CD block's control room (game/cd_room.h; docs/CD_BLOCK.md), in place of the city once you're
 * up the lift: a box seen from inside, the panel's desk along its far end, the end wall over it with
 * the window, the lift's pad in the floor by the hatch's end and the post beside it with its button.
 * No fog (it's all near). The window is dark glass and the panel bare for now: its controls and the
 * disc behind the glass come later.
 *
 * VDP1 has no depth: the room's shell (floor, ceiling, walls) is a convex box, and from inside a
 * convex box no face of it ever covers another, so the shell's faces go in any order. What stands in
 * it (the desk, the post, the tubes) must go after them: the shell's sorted by its farthest point and
 * those by their nearest. The floor stops at the desk's front and round the pad, and the end wall at
 * the desk's top and round the window: nothing laid over anything (AGENTS.md, 3D without glitches)
 *
 * The light (game/tube_light.h): two strip lights hung under the ceiling, across the room, one over
 * the panel's zone and one over the pad. The room's cut in two bays at CD_ROOM_BAY_SPLIT, and each
 * bay's ceiling, walls and floor are lit by its own tube: their flat colour mixed from a dark one
 * to a lit one by the tube's level, as it flickers (cd_room_lit). That's the whole cost of the light: one colour
 * worked out per surface per frame, and a few more faces where the bays meet. No Gouraud (it costs
 * VDP1 time per pixel on faces this big and near: SKILLS.md), no VDP2 colour offset (it would dim
 * the text, and the seen glow uses it). What gives off light (the tubes, the button) isn't lit:
 * it's its own colour, and it reads in the dark
 */
#define CD_ROOM_FACES (56 + CD_ROOM_SIGN_STROKES + 3 + CD_PODIUM_FACES) // the shell and what stands in it; the sign's letters; the manual's 3; the podium
#define CD_PODIUM_FACES 6 // its post's 4 sides, its top's lip, its top (cd_podium_add)
#define CD_ROOM_SIGN_RECTS 3					 // "CD", and "ROM" in two: a textured quad each (cd_room_sign)
#define CD_ROOM_SIGN_STROKES 24					 // or, where a piece can't be drawn whole, its strokes: 7, 10 and 7 at most
// Each surface's colour dark (its tube off) and lit (on full): cool white light on the city's navy
#define CD_ROOM_WALL_DARK JO_COLOR_RGB(10, 12, 32)
#define CD_ROOM_WALL_LIT JO_COLOR_RGB(62, 74, 128)
#define CD_ROOM_END_DARK JO_COLOR_RGB(8, 10, 28)
#define CD_ROOM_END_LIT JO_COLOR_RGB(44, 52, 104)
#define CD_ROOM_FLOOR_DARK JO_COLOR_RGB(14, 16, 38)
#define CD_ROOM_FLOOR_LIT JO_COLOR_RGB(84, 92, 140)
#define CD_ROOM_CEILING_DARK JO_COLOR_RGB(4, 4, 14)
#define CD_ROOM_CEILING_LIT JO_COLOR_RGB(40, 46, 80)
#define CD_ROOM_DESK_TOP_DARK JO_COLOR_RGB(20, 22, 50)
#define CD_ROOM_DESK_TOP_LIT JO_COLOR_RGB(120, 130, 180)
#define CD_ROOM_DESK_FRONT_DARK JO_COLOR_RGB(12, 14, 36)
#define CD_ROOM_DESK_FRONT_LIT JO_COLOR_RGB(54, 62, 118)
#define CD_ROOM_PAD_DARK JO_COLOR_RGB(30, 32, 62)
#define CD_ROOM_PAD_LIT JO_COLOR_RGB(110, 118, 170)
#define CD_ROOM_POST_DARK JO_COLOR_RGB(16, 18, 42)
#define CD_ROOM_POST_LIT JO_COLOR_RGB(70, 78, 130)
#define CD_ROOM_SHAFT JO_COLOR_RGB(6, 6, 18)  // the lift's shaft, under the floor: no light gets there
#define CD_ROOM_GLASS JO_COLOR_RGB(2, 4, 16)
#define CD_ROOM_GLASS_LIT JO_COLOR_RGB(8, 14, 44) // the disc behind it, lit by the laser (game/cd_window.h)
#define CD_ROOM_BUTTON JO_COLOR_RGB(255, 120, 24) // the city's orange: what's live
#define CD_ROOM_BUTTON_HOT JO_COLOR_RGB(255, 240, 200) // pulsing to it: press me
#define CD_ROOM_BUTTON_DIM JO_COLOR_RGB(120, 40, 8)	   // flickering with it: busy (the city's loading)
// The manual's clipboard on the floor (game/cd_manual.h): a graphite board, a pale card, lit by the
// hatch's tube (it lies in its bay); its clip is the button's orange, its own light
#define CD_ROOM_MANUAL_BOARD_DARK JO_COLOR_RGB(8, 8, 16)
#define CD_ROOM_MANUAL_BOARD_LIT JO_COLOR_RGB(40, 44, 62)
#define CD_ROOM_MANUAL_CARD_DARK JO_COLOR_RGB(20, 20, 28)
#define CD_ROOM_MANUAL_CARD_LIT JO_COLOR_RGB(226, 230, 220)
// A tube: grey glass off, white on; its sides a little dimmer than its underside
#define CD_ROOM_TUBE_OFF JO_COLOR_RGB(26, 28, 38)
#define CD_ROOM_TUBE_ON JO_COLOR_RGB(225, 240, 255)
#define CD_ROOM_TUBE_SIDE_ON JO_COLOR_RGB(150, 170, 215)
// The window in the end wall (across CD_ROOM_PANEL_END), over the desk: out either way, and up
#define CD_ROOM_WINDOW_HALF 160
#define CD_ROOM_WINDOW_BOTTOM 100 // over the floor: the panel's seek row under it (game/cd_panel.h)
#define CD_ROOM_WINDOW_TOP 230
#define CD_ROOM_WINDOW_DEPTH 20 // the glass this far behind the wall: the wall round it is a frame
// The post by the pad, its button on top (where: game/cd_room.h, CD_ROOM_POST_OUT), this high
#define CD_ROOM_POST_HEIGHT 50
// The bays: the panel's from its end to here, the hatch's from here to the hatch's end
#define CD_ROOM_BAY_SPLIT -220
// The tubes, across the room: out either way, their width along the room, hung this far under the
// ceiling (their underside) and this thick. Where along the room each is (game/tube_light.h's order)
#define CD_ROOM_TUBE_HALF 150
#define CD_ROOM_TUBE_WIDTH 8
#define CD_ROOM_TUBE_DROP 16
#define CD_ROOM_TUBE_THICK 8
static const short cd_room_tube_across[TUBE_LIGHT_TUBES] = {-500, -20}; // over the zone; over the pad
/*
 * Its mesh's memory. Up there the city's drawing memory is freed (corridor_meshes_release: input.c,
 * cd_room_enter), and the room has a block of its own from jo's heap (level_cd_room_memory_take),
 * given back once the city's taken again going down (the user, 2026-11-25: "Is the city taking up
 * any RAM while in the CD ROM? If so, make it unallocated"). While the lift carries you through the
 * hatch, the city still in memory and the room already seen, the room borrows the city's towers'
 * arrays instead (corridor_memory's grey_points ...): none of the city's drawn those frames.
 * (Static arrays of its own were 31 KB and, with jo's glows linked in, took the program into the
 * stack.) Sized for the room's worst: CD_ROOM_FACES faces each cut to FRUSTUM_POLY_MAX corners, and
 * the panel's controls (cd_panel_add), CD_PANEL_FACES at most, small and all in front of you at the
 * panel, so counted as uncut quads. A face that doesn't fit is dropped (level_face_add), not
 * written past the arrays. The towers' arrays are as big or bigger (checked below)
 */
// 31 plates, 9 moving parts, the switch's lamp, the hold's gauge, 18 labels, the cursor's 4; and
// the readout over the window, one quad (cd_window_readout_add). (The capacitors' plates and
// needles, 4, are now their power displays and the laser's, 3: cd_power_add)
#define CD_PANEL_FACES (66 + 1)
/*
 * The room's faces are only cut to the screen (cd_room_quad: FRUSTUM_SCREEN, the near plane and the
 * 4 edges), and each plane adds a corner at most: 9 corners, 4 quads (level_face_textured's fan),
 * not FRUSTUM_POLY_MAX's 20 (counted till 2026-11-26: the arrays were near the towers' with no room
 * for the window). The window's rectangles (game/cd_window.h) are counted as cut too: from the pad,
 * looking round, the screen's edge goes through them
 */
#define CD_ROOM_CUT_MAX (4 + 5)
#define CD_ROOM_POINTS ((CD_ROOM_FACES + CD_WINDOW_RECTS) * CD_ROOM_CUT_MAX + CD_PANEL_FACES * 4)
#define CD_ROOM_QUADS ((CD_ROOM_FACES + CD_WINDOW_RECTS) * ((CD_ROOM_CUT_MAX - 1) / 2) + CD_PANEL_FACES)
#if CD_ROOM_POINTS > GREY_POINTS_MAX || CD_ROOM_QUADS > GREY_QUADS_MAX
#error "The CD block room's mesh no longer fits in the towers' arrays (borrowed on the ride)"
#endif
// The readout's picture (cd_window_readout_add), in texels: a lamp column and 10 characters across,
// 4 rows down. Drawn in the room's memory, then copied into its sprite
#define CD_READOUT_WIDTH (8 + CD_WINDOW_COLUMNS * 8)
#define CD_READOUT_HEIGHT 40
// The power column's displays (cd_power_add), in texels: 5 characters, 6 apart (29), a texel either
// side and a multiple of 8 for VDP1: 32; the letters' 7 rows, 2 over and 3 under
#define CD_POWER_WIDTH 32
#define CD_POWER_HEIGHT 12
// On the wall, at 2 units a texel as the labels
#define CD_POWER_HALF_X (CD_POWER_WIDTH * CD_PANEL_LABEL_UNITS / 2)	 // 32 units: the meters' own (game/cd_panel.c)
#define CD_POWER_HALF_AT (CD_POWER_HEIGHT * CD_PANEL_LABEL_UNITS / 2) // 12
#define CD_POWER_LASER_RISE 31 // the laser's over C1's, as C1's is over C2's
typedef struct
{
	jo_pos3D_fixed points[CD_ROOM_POINTS];
	jo_3d_polygon polygons[CD_ROOM_QUADS];
	jo_3d_polygon_attribute attributes[CD_ROOM_QUADS];
	jo_color readout[CD_READOUT_WIDTH * CD_READOUT_HEIGHT];
	jo_color power[CD_WINDOW_POWERS][CD_POWER_WIDTH * CD_POWER_HEIGHT];
} cd_room_memory;
static cd_room_memory *cd_room_meshes = JO_NULL;
static jo_3d_mesh cd_room_mesh;

void level_cd_room_memory_take(void)
{
	if (cd_room_meshes == JO_NULL) // (NULL: the room's not drawn) First fit: in the city's hole
		cd_room_meshes = (cd_room_memory *)jo_malloc_with_behaviour(sizeof(cd_room_memory), JO_MALLOC_TRY_REUSE_BLOCK);
}

void level_cd_room_memory_release(void)
{
	if (cd_room_meshes != JO_NULL)
		jo_free(cd_room_meshes);
	cd_room_meshes = JO_NULL;
}

/*
 * The city's drawing memory back, a step a frame (input.c calls it each frame till it says it's
 * done, and only then lets the lift go down): its blocks taken and cleared (corridor_meshes_take);
 * then its boxes worked out for the corridor (grey_boxes_work_out: else the first frame that draws
 * the city would). The city's tables themselves never left: they're fixed data
 */
bool level_city_load_step(const corridor *passage)
{
	if (corridor_meshes == JO_NULL)
	{
		// The room's block given back first, then the city's taken, first fit: into the hole both
		// left, where the city was. The room's drawn in the city's arrays from this frame on
		level_cd_room_memory_release();
		corridor_meshes_take();
		return false;
	}
	if (passage != JO_NULL && passage->open && grey_boxes_for != passage->wall * 4 + passage->side)
	{
		grey_boxes_work_out(passage);
		return false;
	}
	return true;
}

void level_memory_report(level_memory *r)
{
	r->city = corridor_meshes;
	r->city_slave = grey_slave_meshes;
	r->room = cd_room_meshes;
	r->city_bytes = (int)(sizeof(corridor_memory) + sizeof(grey_slave_memory));
	r->room_bytes = (int)sizeof(cd_room_memory);
}

/*
 * One face square to the hub's measures, given by two opposite corners (out, across, z): one of
 * the three is the same at both, and that's which way it lies (a floor, a wall across, a wall
 * along). Heights over the room's floor. Cut to the view; not at all if it's out of it
 */
// Any quad in the room's measures: its four corners (out, across, z over the floor), in order
static bool cd_room_quad(level_mesh *m, const cd_room *room, const int *o, const int *a, const int *z, jo_color colour, int sort)
{
	frustum_point c[4];
	unsigned crossed;

	for (int k = 0; k < 4; ++k)
		c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, o[k], a[k]), room->floor_z + z[k]);
	crossed = frustum_classify(&level_view, c, 4, FRUSTUM_SCREEN);
	return crossed != FRUSTUM_OUTSIDE && level_face_add(m, c, 4, crossed, colour, LEVEL_FOG_NONE, sort, false);
}

static bool cd_room_face(level_mesh *m, const cd_room *room, int out0, int across0, int z0, int out1, int across1, int z1,
						 jo_color colour, int sort)
{
	int o[4], a[4], z[4];

	if (z0 == z1) // flat
	{
		o[0] = out0, a[0] = across0, o[1] = out1, a[1] = across0, o[2] = out1, a[2] = across1, o[3] = out0, a[3] = across1;
		z[0] = z[1] = z[2] = z[3] = z0;
	}
	else if (out0 == out1) // upright, along across
	{
		o[0] = o[1] = o[2] = o[3] = out0;
		a[0] = a[1] = across0, a[2] = a[3] = across1;
		z[0] = z[3] = z0, z[1] = z[2] = z1;
	}
	else // upright, along out
	{
		a[0] = a[1] = a[2] = a[3] = across0;
		o[0] = o[1] = out0, o[2] = o[3] = out1;
		z[0] = z[3] = z0, z[1] = z[2] = z1;
	}
	return cd_room_quad(m, room, o, a, z, colour, sort);
}

/*
 * A surface's colour by its tube's light, 0 (dark) to TUBE_LIGHT_FULL (lit, 16): each 5-bit channel
 * dark + (lit - dark) x level / 16. Every lit colour here is at least the dark one in each channel,
 * so it's all unsigned and / 16 is a plain shift (SHLR2 twice). jo_color_mix does the same with a
 * signed >> 8, which the SH-2 does with a libgcc routine, a bit at a time (tools/slow_calls.py)
 */
static jo_color cd_room_lit(jo_color dark, jo_color lit, unsigned level)
{
	const unsigned d = dark, l = lit;
	const unsigned r = (d & 31) + ((((l & 31) - (d & 31)) * level) >> 4);
	const unsigned g = ((d >> 5) & 31) + (((((l >> 5) & 31) - ((d >> 5) & 31)) * level) >> 4);
	const unsigned b = ((d >> 10) & 31) + (((((l >> 10) & 31) - ((d >> 10) & 31)) * level) >> 4);

	return (jo_color)JO_COLOR_SATURN_RGB(r, g, b);
}

static void cd_panel_add(level_mesh *m, const cd_room *room, const cd_panel *panel, const cd_window *window, bool cursor,
						 int light); // below
static void cd_room_sign(level_mesh *m, const cd_room *room, int light);
static void cd_room_sign_paint(int light);
static void cd_podium_add(level_mesh *m, const cd_room *room, int light, bool at_it);
static void cd_podium_paint(int light);
static void cd_sprite_attribute(jo_3d_polygon_attribute *attribute, int sprite);
static void cd_window_add(level_mesh *m, const cd_room *room, const cd_window *window);
static void cd_window_readout_add(level_mesh *m, const cd_room *room, const cd_window *window);
static bool cd_power_add(level_mesh *m, const cd_room *room, const cd_window *window, int display, int x, int t);
static void cd_readout_load(void);

void level_cd_room_draw(const cd_room *room, int pad_z, const unsigned char *light, const cd_panel *controls, bool cursor,
						int button, const cd_window *window, int manual)
{
	static unsigned char beat = 0; // the button's pulse
	const int w = CD_ROOM_OUT_HALF, back = CD_ROOM_HATCH_END, end = CD_ROOM_PANEL_END, split = CD_ROOM_BAY_SPLIT;
	const int high = room->ceiling_z - room->floor_z, desk = end + CD_ROOM_DESK_DEPTH, pad = CITY_LIFT_PAD;
	// Each bay's light: the panel's (0) and the hatch's (1), as game/tube_light.h numbers the tubes
	const int panel = light[TUBE_LIGHT_PANEL], hatch = light[TUBE_LIGHT_HATCH];
	const jo_color wall0 = cd_room_lit(CD_ROOM_WALL_DARK, CD_ROOM_WALL_LIT, panel);
	const jo_color wall1 = cd_room_lit(CD_ROOM_WALL_DARK, CD_ROOM_WALL_LIT, hatch);
	const jo_color floor0 = cd_room_lit(CD_ROOM_FLOOR_DARK, CD_ROOM_FLOOR_LIT, panel);
	const jo_color floor1 = cd_room_lit(CD_ROOM_FLOOR_DARK, CD_ROOM_FLOOR_LIT, hatch);
	const jo_color ceiling0 = cd_room_lit(CD_ROOM_CEILING_DARK, CD_ROOM_CEILING_LIT, panel);
	const jo_color ceiling1 = cd_room_lit(CD_ROOM_CEILING_DARK, CD_ROOM_CEILING_LIT, hatch);
	const jo_color end_wall = cd_room_lit(CD_ROOM_END_DARK, CD_ROOM_END_LIT, panel);
	const jo_color desk_top = cd_room_lit(CD_ROOM_DESK_TOP_DARK, CD_ROOM_DESK_TOP_LIT, panel);
	level_mesh m;

	jo_pos3D_fixed *points;
	jo_3d_polygon *polygons;
	jo_3d_polygon_attribute *attributes;

	if (!level_view_on)
		return; // (paused, the debug camera: Freeze view keeps level_view_on, level_view_begin)
	// Its own memory up there; the towers' arrays on the ride (cd_room_memory, above)
	if (cd_room_meshes != JO_NULL)
	{
		points = cd_room_meshes->points;
		polygons = cd_room_meshes->polygons;
		attributes = cd_room_meshes->attributes;
	}
	else if (corridor_meshes != JO_NULL)
	{
		points = grey_mesh_points;
		polygons = grey_mesh_polygons;
		attributes = grey_mesh_attributes;
	}
	else
		return;
	level_mesh_begin(&m, points, polygons, attributes, CD_ROOM_POINTS, CD_ROOM_QUADS);
	// The shell, by its farthest points. The ceiling and the side walls, a piece in each bay; the
	// hatch's end wall
	cd_room_face(&m, room, -w, end, high, w, split, high, ceiling0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, split, high, w, back, high, ceiling1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, end, 0, -w, split, high, wall0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, split, 0, -w, back, high, wall1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, w, end, 0, w, split, high, wall0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, w, split, 0, w, back, high, wall1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, back, 0, w, back, high, wall1, JO_3D_SORT_MAX);
	// The floor, from the desk's front to the hatch's end, round the pad: the panel's bay, then
	// the hatch's in four pieces, the pad between them
	cd_room_face(&m, room, -w, desk, 0, w, split, 0, floor0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, split, 0, w, -pad, 0, floor1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, pad, 0, w, back, 0, floor1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, -pad, 0, -pad, pad, 0, floor1, JO_3D_SORT_MAX);
	cd_room_face(&m, room, pad, -pad, 0, w, pad, 0, floor1, JO_3D_SORT_MAX);
	/*
	 * The pad, where the lift has it: in the floor once it's up; under it, rising or sinking, in its
	 * shaft through the hatch, whose four walls go from the pad up to the floor. (The shaft and the
	 * pad are inside the shell's box too, seen from above the floor: the convex rule still holds,
	 * from below the eye's not in the room: foot_cd_room). Lit by the hatch's tube once it's up
	 */
	{
		const int below = pad_z - room->floor_z; // 0 up, negative on its way

		cd_room_face(&m, room, -pad, -pad, below, pad, pad, below,
					 below < 0 ? CD_ROOM_PAD_DARK : cd_room_lit(CD_ROOM_PAD_DARK, CD_ROOM_PAD_LIT, hatch), JO_3D_SORT_MAX);
		if (below < 0)
		{
			cd_room_face(&m, room, -pad, -pad, below, -pad, pad, 0, CD_ROOM_SHAFT, JO_3D_SORT_MAX);
			cd_room_face(&m, room, pad, -pad, below, pad, pad, 0, CD_ROOM_SHAFT, JO_3D_SORT_MAX);
			cd_room_face(&m, room, -pad, -pad, below, pad, -pad, 0, CD_ROOM_SHAFT, JO_3D_SORT_MAX);
			cd_room_face(&m, room, -pad, pad, below, pad, pad, 0, CD_ROOM_SHAFT, JO_3D_SORT_MAX);
		}
	}
	// The end wall over the desk, round the window: below it, above it, either side; the glass set back
	cd_room_face(&m, room, -w, end, CD_ROOM_DESK_HEIGHT, w, end, CD_ROOM_WINDOW_BOTTOM, end_wall, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, end, CD_ROOM_WINDOW_TOP, w, end, high, end_wall, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -w, end, CD_ROOM_WINDOW_BOTTOM, -CD_ROOM_WINDOW_HALF, end, CD_ROOM_WINDOW_TOP, end_wall,
				 JO_3D_SORT_MAX);
	cd_room_face(&m, room, CD_ROOM_WINDOW_HALF, end, CD_ROOM_WINDOW_BOTTOM, w, end, CD_ROOM_WINDOW_TOP, end_wall,
				 JO_3D_SORT_MAX);
	/*
	 * The glass, and what's seen through it (game/cd_window.h: the disc, the beam's spot, the
	 * sectors), each straight after it (JO_3D_SORT_PREVIOUS: in the order they're listed, on the
	 * glass's depth): one plane, so sorted by their own depths they'd flicker. Only if the glass
	 * itself is there: else they'd be chained to whatever came before it. The disc's lit behind it
	 * once the laser's been on
	 */
	if (cd_room_face(&m, room, -CD_ROOM_WINDOW_HALF, end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_BOTTOM, CD_ROOM_WINDOW_HALF,
					 end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_TOP,
					 window != JO_NULL && window->lit ? CD_ROOM_GLASS_LIT : CD_ROOM_GLASS, JO_3D_SORT_MAX) &&
		window != JO_NULL)
		cd_window_add(&m, room, window);
	// The window's reveal: its four sides, from the wall back to the glass
	cd_room_face(&m, room, -CD_ROOM_WINDOW_HALF, end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_BOTTOM, CD_ROOM_WINDOW_HALF, end,
				 CD_ROOM_WINDOW_BOTTOM, desk_top, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -CD_ROOM_WINDOW_HALF, end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_TOP, CD_ROOM_WINDOW_HALF, end,
				 CD_ROOM_WINDOW_TOP, ceiling0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, -CD_ROOM_WINDOW_HALF, end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_BOTTOM, -CD_ROOM_WINDOW_HALF, end,
				 CD_ROOM_WINDOW_TOP, wall0, JO_3D_SORT_MAX);
	cd_room_face(&m, room, CD_ROOM_WINDOW_HALF, end - CD_ROOM_WINDOW_DEPTH, CD_ROOM_WINDOW_BOTTOM, CD_ROOM_WINDOW_HALF, end,
				 CD_ROOM_WINDOW_TOP, wall0, JO_3D_SORT_MAX);
	// What stands in it, by its nearest points: the desk (its top, its front) ...
	cd_room_face(&m, room, -w, end, CD_ROOM_DESK_HEIGHT, w, desk, CD_ROOM_DESK_HEIGHT, desk_top, JO_3D_SORT_MIN);
	cd_room_face(&m, room, -w, desk, 0, w, desk, CD_ROOM_DESK_HEIGHT,
				 cd_room_lit(CD_ROOM_DESK_FRONT_DARK, CD_ROOM_DESK_FRONT_LIT, panel), JO_3D_SORT_MIN);
	// ... the post by the pad, its button on top (the way down: "A: down", stood on the pad) ...
	{
		const int o0 = CD_ROOM_POST_OUT - CD_ROOM_POST_HALF, o1 = CD_ROOM_POST_OUT + CD_ROOM_POST_HALF;
		const int a0 = CD_ROOM_POST_ACROSS - CD_ROOM_POST_HALF, a1 = CD_ROOM_POST_ACROSS + CD_ROOM_POST_HALF;
		const jo_color post = cd_room_lit(CD_ROOM_POST_DARK, CD_ROOM_POST_LIT, hatch);

		cd_room_face(&m, room, o0, a0, 0, o0, a1, CD_ROOM_POST_HEIGHT, post, JO_3D_SORT_MIN);
		cd_room_face(&m, room, o1, a0, 0, o1, a1, CD_ROOM_POST_HEIGHT, post, JO_3D_SORT_MIN);
		cd_room_face(&m, room, o0, a0, 0, o1, a0, CD_ROOM_POST_HEIGHT, post, JO_3D_SORT_MIN);
		cd_room_face(&m, room, o0, a1, 0, o1, a1, CD_ROOM_POST_HEIGHT, post, JO_3D_SORT_MIN);
		/*
		 * Its button, the room's only way to say what it does (no prompts: main.c). Lit orange, as
		 * all that's live in the city. Stood on the pad facing it, it pulses to white and back every
		 * half second: press it (cd_room_facing_button). Pressed, it flickers every other frame while the city's loaded again, and
		 * the lift goes once it is (input.c)
		 */
		const int pulse = (beat & 31) < 16 ? (beat & 15) : 15 - (beat & 15); // 0 .. 15 and back
		const jo_color top = button == 2   ? ((beat & 2) ? CD_ROOM_BUTTON_HOT : CD_ROOM_BUTTON_DIM)
							 : button == 1 ? cd_room_lit(CD_ROOM_BUTTON, CD_ROOM_BUTTON_HOT, (unsigned)pulse)
										   : CD_ROOM_BUTTON;

		beat++;
		cd_room_face(&m, room, o0, a0, CD_ROOM_POST_HEIGHT, o1, a1, CD_ROOM_POST_HEIGHT, top, JO_3D_SORT_MIN);
		/*
		 * ... the manual's clipboard on the floor (game/cd_manual.h), unless you're holding it: its
		 * board, the card on it, the clip at its far end from the pad (its near end's under the
		 * view's foot once it's in reach: the clip there was never seen pulse, cd_manual.steps). The card and clip are chained
		 * to the board (JO_3D_SORT_PREVIOUS: drawn straight after it), as the window's are to the
		 * glass: sorted by their own nearest points the board, bigger, came nearer and covered them.
		 * The clip says it can be taken as the post's button says it can be pressed: the city's
		 * orange, pulsing to white while it's in your reach (the same pulse: no prompts)
		 */
		if (manual > 0)
		{
			const int mo = CD_ROOM_MANUAL_OUT, ma = CD_ROOM_MANUAL_ACROSS;

			if (cd_room_face(&m, room, mo - 14, ma - 18, 1, mo + 14, ma + 18, 1,
							 cd_room_lit(CD_ROOM_MANUAL_BOARD_DARK, CD_ROOM_MANUAL_BOARD_LIT, hatch), JO_3D_SORT_MIN))
			{
				cd_room_face(&m, room, mo - 11, ma - 12, 2, mo + 11, ma + 15, 2,
							 cd_room_lit(CD_ROOM_MANUAL_CARD_DARK, CD_ROOM_MANUAL_CARD_LIT, hatch), JO_3D_SORT_PREVIOUS);
				cd_room_face(&m, room, mo - 7, ma - 16, 3, mo + 7, ma - 11, 3,
							 manual == 2 ? cd_room_lit(CD_ROOM_BUTTON, CD_ROOM_BUTTON_HOT, (unsigned)pulse) : CD_ROOM_BUTTON,
							 JO_3D_SORT_PREVIOUS);
			}
		}
	}
	// ... the podium you work the panel from (game/podium.h) ...
	cd_podium_add(&m, room, panel, cursor);
	// ... and the tubes, hung under the ceiling: from below you see the underside and a long side.
	// Their own light: grey glass off, white as they strike
	for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
	{
		const int a0 = cd_room_tube_across[i] - CD_ROOM_TUBE_WIDTH, a1 = cd_room_tube_across[i] + CD_ROOM_TUBE_WIDTH;
		const int under = high - CD_ROOM_TUBE_DROP, over = under + CD_ROOM_TUBE_THICK;
		const jo_color side = cd_room_lit(CD_ROOM_TUBE_OFF, CD_ROOM_TUBE_SIDE_ON, light[i]);

		cd_room_face(&m, room, -CD_ROOM_TUBE_HALF, a0, under, CD_ROOM_TUBE_HALF, a1, under,
					 cd_room_lit(CD_ROOM_TUBE_OFF, CD_ROOM_TUBE_ON, light[i]), JO_3D_SORT_MIN);
		cd_room_face(&m, room, -CD_ROOM_TUBE_HALF, a0, under, CD_ROOM_TUBE_HALF, a0, over, side, JO_3D_SORT_MIN);
		cd_room_face(&m, room, -CD_ROOM_TUBE_HALF, a1, under, CD_ROOM_TUBE_HALF, a1, over, side, JO_3D_SORT_MIN);
	}
	// ... the room's name, big on its side walls (cd_room_sign) ...
	cd_room_sign(&m, room, panel);
	// ... and the panel's controls, on the end wall and the desk (game/cd_panel.h)
	if (controls != JO_NULL)
		cd_panel_add(&m, room, controls, window, cursor, panel);
	// ... and the drive's readout over the window
	if (window != JO_NULL)
		cd_window_readout_add(&m, room, window);
	if (m.quad_count == 0)
		return;
	cd_room_mesh.data.points = points;
	cd_room_mesh.data.polygons = polygons;
	cd_room_mesh.data.attributes = attributes;
	cd_room_mesh.data.point_count = (unsigned short)m.point_count;
	cd_room_mesh.data.polygon_count = (unsigned short)m.quad_count;
	jo_3d_mesh_draw(&cd_room_mesh);
}

/*
 * The CD block room's control panel (game/cd_panel.h): each control a plate standing a little proud
 * of the end wall or the desk (never on it: one depth for two faces flickers), and what moves on it
 * (a needle, a lever, a knob, a gauge) a little prouder again, chained to its plate
 * (JO_3D_SORT_PREVIOUS: drawn straight after it, whatever the sort makes of its own depth). A part
 * whose plate is out of view isn't drawn either. Lit by the panel's tube like the room (its plates
 * dark till it's on); lamps, a pushed button's flash and the cursor give off their own light.
 *
 * Positions are cd_panel's: `out` across the wall, and up the wall or deep into the desk from it.
 * Each frame the cursor's frame pulses (orange to white), so it reads as live
 */
#define CD_PANEL_PROUD 3	// a plate in front of the wall (or over the desk)
#define CD_PANEL_PART 5		// what's on it
#define CD_PANEL_FRAME 7	// the cursor's frame, in front of them all
#define CD_PANEL_FRAME_GAP 4	// round the plate
#define CD_PANEL_FRAME_WIDTH 3
// The plates are dark glass on the lit wall (the first film's navy on navy didn't read)
#define CD_PANEL_PLATE_DARK JO_COLOR_RGB(6, 6, 14)
#define CD_PANEL_PLATE_LIT JO_COLOR_RGB(18, 20, 38)
#define CD_PANEL_BUTTON_DARK JO_COLOR_RGB(18, 20, 44)
#define CD_PANEL_BUTTON_LIT JO_COLOR_RGB(100, 112, 170)
#define CD_PANEL_FLASH JO_COLOR_RGB(255, 140, 40)		// a press: the city's orange
// Unlit lamps and the needles follow the panel's tube (cd_room_lit), as the plates: in the dark
// before it strikes they were the brightest things in the room. A lit lamp, a flash and the cursor
// give off their own light
#define CD_PANEL_LAMP_DARK JO_COLOR_RGB(4, 8, 14)
#define CD_PANEL_LAMP_OFF JO_COLOR_RGB(24, 44, 64)
#define CD_PANEL_NEEDLE_DARK JO_COLOR_RGB(30, 24, 16)
#define CD_PANEL_LAMP_ON JO_COLOR_RGB(110, 230, 255)	// cyan: a lit lamp
#define CD_PANEL_NEEDLE JO_COLOR_RGB(255, 200, 120)		// warm white: needles and knobs
#define CD_PANEL_SWITCH_ON JO_COLOR_RGB(90, 255, 130)	// a switch's lamp, on
#define CD_PANEL_GAUGE JO_COLOR_RGB(110, 230, 255)
#define CD_PANEL_CURSOR_A JO_COLOR_RGB(255, 120, 24)
#define CD_PANEL_CURSOR_B JO_COLOR_RGB(255, 250, 230)

/*
 * A rectangle on a control's surface, from (x0, t0) to (x1, t1): x across as you face the panel (the
 * room's out is -x: cd_panel.h), and up the wall or deep into the desk. `proud`: how far in front
 * of the wall, or over the desk's top
 */
static bool cd_panel_rect(level_mesh *m, const cd_room *room, int surface, int x0, int t0, int x1, int t1, int proud,
						  jo_color colour, int sort)
{
	const int o0 = -x1, o1 = -x0;

	if (surface == CD_PANEL_WALL)
		return cd_room_face(m, room, o0, CD_ROOM_PANEL_END + proud, t0, o1, CD_ROOM_PANEL_END + proud, t1, colour, sort);
	return cd_room_face(m, room, o0, CD_ROOM_PANEL_END + t0, CD_ROOM_DESK_HEIGHT + proud, o1, CD_ROOM_PANEL_END + t1,
						CD_ROOM_DESK_HEIGHT + proud, colour, sort);
}

/*
 * A needle: a thin quad from (o, t) `length` long at angle (0: straight up the wall, or straight
 * away from you into the desk; clockwise as you look at it), 3 wide. jo's sine table, x65536 cut
 * to x256 by shifts
 */
static void cd_panel_needle(level_mesh *m, const cd_room *room, int surface, int o, int t, int length, int angle,
							jo_color colour)
{
	// (ASR: a signed >> by a constant is otherwise libgcc's routine, a bit at a time: fastmath.h)
	const int s = ASR(jo_sin_angle((jo_angle)angle), 8), c = ASR(jo_cos_angle((jo_angle)angle), 8); // x256
	const int tip_o = o + ASR(length * s, 8), tip_t = t + ASR(length * c, 8);
	const int side_o = ASR(2 * c, 8), side_t = -ASR(2 * s, 8); // half its width, across it
	int qo[4], qa[4], qz[4];
	// The four corners in (out, along): the desk's "along" runs into it (deep goes the other way)
	const int ends_o[4] = {o - side_o, tip_o - side_o, tip_o + side_o, o + side_o};
	const int ends_t[4] = {t - side_t, tip_t - side_t, tip_t + side_t, t + side_t};

	for (int k = 0; k < 4; ++k)
	{
		qo[k] = -ends_o[k]; // (x to the room's out: cd_panel.h)
		if (surface == CD_PANEL_WALL)
		{
			qa[k] = CD_ROOM_PANEL_END + CD_PANEL_PART;
			qz[k] = ends_t[k];
		}
		else
		{
			qa[k] = CD_ROOM_PANEL_END + (2 * t - ends_t[k]); // up the screen is into the desk: deep less
			qz[k] = CD_ROOM_DESK_HEIGHT + CD_PANEL_PART;
		}
	}
	cd_room_quad(m, room, qo, qa, qz, colour, JO_3D_SORT_PREVIOUS);
}

/*
 * A dial's needle angle for its value (x16): its range over 270 degrees (-135 to 135), worked out
 * once a control (the one division, at the first frame); the jog a sixteenth of a turn a notch,
 * round and round (it has no ends you'd see); a meter's its range over 120 degrees
 */
static int cd_panel_angle(const cd_panel_control *c, int index, int needle)
{
	static int per_x16[CD_PANEL_CONTROLS]; // angle per x16 of value, x256; 0: not worked out yet
	const int middle = (c->min + c->max) * 8;	// x16

	if (index == CD_PANEL_JOG)
		return needle << 8; // 4096 (a sixteenth of a turn) a notch: 256 an x16
	if (per_x16[index] == 0)
		per_x16[index] = (c->kind == CD_PANEL_METER ? 0x5555 : 0xC000) * 256 / ((c->max - c->min) * 16);
	return ASR((needle - middle) * per_x16[index], 8);
}

/*
 * The panel's labels (tools/make_labels.py): its names printed on it, as a real desk has them. Part
 * of the room, not text over the screen (docs/CD_BLOCK.md, "No prompts"). Short words on the wall
 * (LASER, FOCUS, PARITY, SLED, TRK ...), each zone's first minute along the sled, and signs on the
 * power buttons and the lock: at the panel a world unit's about 0.6 of a pixel, so a letter needs
 * 2 units a texel to be read at all, and words don't fit on a 28-unit button.
 *
 * Each label's a sprite of its own, cut from one picture (jo_sprite_add_tga_tileset: one file read).
 * VDP1 ignores a textured quad's colour, so the tube's light can't colour them as it does the
 * plates (cd_room_lit): they're dimmed by a Gouraud table instead, the fog's (object_fog_quad),
 * the same darkening at all four corners. Under a quarter of the tube's light they aren't drawn.
 */
#define CD_PANEL_LABEL_PROUD 1 // printed on the wall: just in front of it (never on it: one depth for two faces flickers)
#define CD_PANEL_SIGN_PROUD 4  // on a button's face: over the plate (3), under its moving parts (5)
#define CD_PANEL_LABEL_DEAD 11 // a dead button's sign darkened at least this much (of the fog's 15), as its face goes dark
#define CD_PANEL_LABEL_LIGHT 4 // the tube's light (of 16) under which they aren't drawn at all
static jo_3d_polygon_attribute cd_panel_label_attributes[CD_PANEL_LABELS];
static bool cd_panel_labels_loaded = false;

static void cd_panel_labels_load(void)
{
	static const jo_tile tiles[CD_PANEL_LABELS] = CD_PANEL_LABEL_TILES;
	jo_3d_mesh setter; // jo's texture setter works on a mesh: pointed at one attribute at a time
	// Magenta's see-through, as the skyline's
	const int id = jo_sprite_add_tga_tileset(JO_ROOT_DIR, "LABELS.TGA", JO_COLOR_RGB(255, 0, 255), tiles, CD_PANEL_LABELS);

	if (id < 0)
		return; // (no labels: the panel's drawn without them)
	setter.data.polygon_count = 1;
	for (int k = 0; k < CD_PANEL_LABELS; ++k)
	{
		setter.data.attributes = &cd_panel_label_attributes[k];
		// As the glass's: jo_3d_create_plane's defaults, so jo's setter behaves the same. No high
		// speed shrink: it skips every other texel, and a letter's strokes are one texel wide
		JO_ZERO(cd_panel_label_attributes[k].sort);
		JO_ZERO(cd_panel_label_attributes[k].draw_mode);
		JO_ZERO(cd_panel_label_attributes[k].gouraud_table);
		cd_panel_label_attributes[k].plane = JO_3D_DUAL_PLANE;
		jo_3d_set_mesh_polygon_texture(&setter, id + k, 0); // (the tiles' sprites are numbered in a row)
	}
	cd_panel_labels_loaded = true;
	cd_readout_load(); // and the readout's picture over the window
}

/*
 * A label centred on (x, t) on the wall: x across as you face it, t up. Its sprite's top-left
 * first, then clockwise as you see it: VDP1 puts the texture's top-left on the first corner, its
 * top-right on the second. (cd_room_face lists an upright face from its bottom right: the text
 * would come out on its side.) `dark`: the fog's darkening, 0 (none) to 15. `sort`: JO_3D_SORT_MIN
 * on the wall, JO_3D_SORT_PREVIOUS on a button (drawn straight after its face)
 */
static void cd_panel_label(level_mesh *m, const cd_room *room, int label, int x, int t, int proud, int dark, int sort)
{
	static const jo_tile tiles[CD_PANEL_LABELS] = CD_PANEL_LABEL_TILES;
	// Its size: the tile's texels, 2 units each. The letters fill its top 7 rows, the 8th is clear,
	// so the letters' middle is a texel over the tile's: (8 / 2 + 1 / 2) texels up from its foot
	const int half_w = tiles[label].width * CD_PANEL_LABEL_UNITS / 2;
	const int t0 = t - (CD_PANEL_LABEL_ROWS + 1) * CD_PANEL_LABEL_UNITS / 2, t1 = t0 + CD_PANEL_LABEL_ROWS * CD_PANEL_LABEL_UNITS;
	const int across[4] = {x - half_w, x + half_w, x + half_w, x - half_w}; // TL, TR, BR, BL
	const int up[4] = {t1, t1, t0, t0};
	frustum_point c[4];
	unsigned crossed;

	if (!cd_panel_labels_loaded)
		return;
	for (int k = 0; k < 4; ++k)
		c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, -across[k], CD_ROOM_PANEL_END + proud),
						  room->floor_z + up[k]); // (x to the room's out: cd_panel.h)
	/*
	 * Whole, or not at all. A cut quad VDP1 fills with the whole texture (the letters squeezed into
	 * what's left), and one cut into more than 4 corners level_face_textured draws in a flat colour:
	 * a solid block where the label was. A label's small: at the screen's edge it's just not drawn
	 */
	crossed = frustum_classify(&level_view, c, 4, FRUSTUM_SCREEN);
	if (crossed != 0)
		return;
	if (!level_face_textured(m, c, 4, 0, CD_PANEL_PLATE_DARK, LEVEL_FOG_NONE, sort, false, &cd_panel_label_attributes[label]))
		return;
	// Dimmed with the tube: the same darkening at all four corners (no Gouraud at all when none)
	if (object_fog_enabled)
		object_fog_set_quad(&m->attributes[m->quad_count - 1], dark, dark, dark, dark);
}

// Which sign a power button or the lock carries; -1 none (game/cd_panel.h's controls)
static int cd_panel_sign(int control)
{
	switch (control)
	{
	case CD_PANEL_C1_CHARGE:
	case CD_PANEL_C2_CHARGE:
		return CD_PANEL_LABEL_CHARGE;
	case CD_PANEL_C1_DUMP:
	case CD_PANEL_C2_DUMP:
		return CD_PANEL_LABEL_DUMP;
	case CD_PANEL_POUR_1_TO_2:
		return CD_PANEL_LABEL_POUR_DOWN; // C1's meter is over C2's: down into it
	case CD_PANEL_POUR_2_TO_1:
		return CD_PANEL_LABEL_POUR_UP;
	case CD_PANEL_FOCUS_LOCK:
		return CD_PANEL_LABEL_LOCK;
	default:
		return -1;
	}
}

/*
 * The words on the wall, placed by the controls they name (cd_panel.c's positions), each by its
 * letters' middle: over a group, beside a meter, under a row, or along the sled's notches
 */
static void cd_panel_wall_labels(level_mesh *m, const cd_room *room, const cd_panel_control *controls, int dark)
{
	const int p = CD_PANEL_LABEL_PROUD, s = JO_3D_SORT_MIN;
	const cd_panel_control *c1 = &controls[CD_PANEL_C1_METER], *c2 = &controls[CD_PANEL_C2_METER];
	const cd_panel_control *focus = &controls[CD_PANEL_FOCUS_DIAL], *sled = &controls[CD_PANEL_SLED];
	const cd_panel_control *corner = &controls[CD_PANEL_PARITY + 15]; // the grid's bottom right
	const cd_panel_control *bit = &controls[CD_PANEL_BIT];
	// Under the seek row's dials: the letters (14 units) up to the dials' foot. Not lower: at a
	// unit or two over the desk's top, the desk's edge cut their last row
	const int seek_under = sled->at - 21;

	// Over the power column and the focus column: their group's name, over its top plate (the
	// laser's display, over C1's), clear of the cursor's frame round the focus dial (7 out from it)
	cd_panel_label(m, room, CD_PANEL_LABEL_LASER, c1->x, c1->at + CD_POWER_LASER_RISE + c1->half_at + 10, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_FOCUS, focus->x, focus->at + focus->half_at + 15, p, dark, s);
	// The capacitors' numbers, left of their meters: the button rows under them go in the same order.
	// Clear of the display (15: at 11 the 2 sat against "11/11" and read as "211/11")
	cd_panel_label(m, room, CD_PANEL_LABEL_ONE, c1->x - c1->half_x - 15, c1->at, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_TWO, c2->x - c2->half_x - 15, c2->at, p, dark, s);
	// Under the parity grid, across its middle
	cd_panel_label(m, room, CD_PANEL_LABEL_PARITY, corner->x - 27, corner->at - corner->half_at - 8, p, dark, s);
	// The sled: its name left of it, and each zone's first minute by its notch, the even zones' over
	// it (up to the window's foot) and the odd ones' under it (side by side, the numbers would
	// touch: 16 units a zone)
	// (each row's letters 14 high, clear of the knob, which stands 2 over and under the track; the
	// even row's top at the window's foot. A unit nearer and the plate hid their last row)
	cd_panel_label(m, room, CD_PANEL_LABEL_SLED, sled->x - sled->half_x - 26, sled->at, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_ZONES_EVEN, sled->x, sled->at + sled->half_at + 9, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_ZONES_ODD, sled->x, sled->at - sled->half_at - 10, p, dark, s);
	// The dials' names under them; bit's over its switch (shorter: room up to the window's foot)
	cd_panel_label(m, room, CD_PANEL_LABEL_TRACK, controls[CD_PANEL_JOG].x, seek_under, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_SPIN, controls[CD_PANEL_SPINDLE].x, seek_under, p, dark, s);
	cd_panel_label(m, room, CD_PANEL_LABEL_BIT, bit->x, bit->at + bit->half_at + 8, p, dark, s);
}

/*
 * The room's name, painted big on its side walls: "CD" on the left wall, "ROM" on the right, as you
 * face the panel (the user, 2026-11-26: "Its not clear to the user that they are dealing with the
 * CD ROM ... write CD on the left side of the wall in big letters and ROM on the other side"; then:
 * "on the left wall and the right wall of the room split, not on the front wall"). A sign in the
 * room, as the city's are, not a caption.
 *
 * Block letters, bold geometry: each word a tiny texture, a texel a cell of its letters (5 high,
 * 3 wide, D 4, M 5, a cell apart), stretched over one quad. VDP1 stretches without smoothing:
 * crisp blocks. Two quads for the two words. (A flat quad a stroke, 21 of them, cost the master
 * CPU more than their pixels: each face is placed and cut on its own. Looking up at a bare corner
 * went from 86% of a frame to 100%, peaks 121%, frames late: cd_room_lights.steps.) Rows from the
 * top:
 *
 *    C       D        R       O       M
 *   ###     ###.     ##.     ###     #...#
 *   #..     #..#     #.#     #.#     ##.##
 *   #..     #..#     ##.     #.#     #.#.#
 *   #..     #..#     #.#     #.#     #...#
 *   ###     ###.     #.#     ###     #...#
 *
 * Seen from above, the panel at the bottom (across runs down the page to it, out to the left):
 *
 *            hatch's end
 *        +------------------+
 *        |       pad        |
 *        |                  |   bay split (-220)
 *      C |                  | R        each word centred at CD_ROOM_SIGN_MIDDLE across,
 *      D |                  | O        the panel's bay: lit by its tube
 *        |                  | M
 *        |      panel       |
 *        +------------------+
 *
 * Cells 26 along and 28 up (taller than wide: block capitals), from 70 to 210 up: square on from
 * the room's middle, the screen shows ~150 above the eye (first at 110 to 270, their tops were
 * cut there: cd_sign.steps). "CD" 208 long, "ROM" 338. Read left to right facing its wall, a word runs towards the
 * panel on the left wall and towards the hatch on the right one (facing +out, your right hand is
 * -across). From the pad both are in view at once, ahead either side; walking up, they slide out
 * of the sides of the screen.
 *
 * Painted, so lit by the panel's tube as its bay is (dark till it strikes), in the labels' ink:
 * the textures' ink set again when the tube's light changes (as it strikes; never after)
 */
#define CD_ROOM_SIGN_ALONG 26
#define CD_ROOM_SIGN_UP 28
#define CD_ROOM_SIGN_FOOT 70
#define CD_ROOM_SIGN_MIDDLE (-430) // across: the middle of the panel's bay (-650 .. -220)
#define CD_ROOM_SIGN_DARK JO_COLOR_RGB(14, 16, 40)
#define CD_ROOM_SIGN_LIT JO_COLOR_RGB(200, 214, 236)
/*
 * Each word's texture in pieces of 8 texels, a quad each: "CD" one, "ROM" two ("RO", then "M" and 3
 * clear). A textured quad can only be drawn whole (VDP1 stretches its whole texture over what's
 * left of a cut one), and "ROM" whole was 416 long: turning by it, the end nearest you left the
 * guard band (or went behind you) while the rest was still on the screen, and the whole word went
 * (the user, 2026-11-28: "'ROM' text pops in and out of view when turning"). In pieces of 208, it
 * went less often, and still did ("The CD ROM text does still clip, surely its possible to make it
 * not so?"). So a piece that can't be drawn whole is drawn as its strokes instead: each run of ink
 * in its rows a flat quad of the same ink, and a flat quad is cut at the screen's edges as the
 * walls are. Seen whole, one textured quad (cheap); at the edge of the view, up to 10 flat ones
 * for that piece, never gone
 */
#define CD_ROOM_SIGN_TEXELS 8	  // a piece's texture: 8 texels, VDP1's multiple of 8
#define CD_ROOM_SIGN_PIECES 3	  // CD_ROOM_SIGN_RECTS
static const char *const cd_room_sign_rows[CD_ROOM_SIGN_PIECES][5] = {
	// "CD": 8 cells (the D 4 wide: 3, its corners cut, read as an O from afar: cd_glow.steps)
	{"###.###.", "#...#..#", "#...#..#", "#...#..#", "###.###."},
	// "ROM"'s first 8 cells, "RO" and the gap after it
	{"##..###.", "#.#.#.#.", "##..#.#.", "#.#.#.#.", "#.#.###."},
	// then its M: 5 cells, and 3 clear to make the texture's 8 (past the word's end: see-through)
	{"#...#...", "##.##...", "#.#.#...", "#...#...", "#...#..."},
};
static const unsigned char cd_room_sign_word[CD_ROOM_SIGN_PIECES] = {0, 1, 1};	   // the word it's in: 0 "CD", 1 "ROM"
static const unsigned char cd_room_sign_first[CD_ROOM_SIGN_PIECES] = {0, 0, 8};	   // its first cell in its word
static const unsigned char cd_room_sign_letters[2] = {8, 13}; // the cells each word fills (to centre it)

// Whether cells x .. e - 1 of a row are a whole run of ink: all '#', and neither neighbour is
static bool cd_room_sign_run(const char *row, int x, int e)
{
	for (int i = x; i < e; ++i)
		if (row[i] != '#')
			return false;
	return (x == 0 || row[x - 1] != '#') && (e == CD_ROOM_SIGN_TEXELS || row[e] != '#');
}

/*
 * A piece as its strokes, in flat quads (cd_room_sign: where its textured quad can't be drawn
 * whole). Each run of '#' in a row is a stroke, carried down while the rows under it have the same
 * run: the C's back is one quad, not three. `start` and `reads`: where along the wall its first
 * cell is and which way it reads, `out` its wall
 */
static void cd_room_sign_strokes(level_mesh *m, const cd_room *room, int piece, int out, int start, int reads, jo_color ink)
{
	const char *const *rows = cd_room_sign_rows[piece];

	for (int y = 0; y < 5; ++y)
		for (int x = 0; x < CD_ROOM_SIGN_TEXELS; ++x)
		{
			int e = x, y1 = y + 1;

			if (rows[y][x] != '#' || (x > 0 && rows[y][x - 1] == '#'))
				continue; // not where a run starts
			while (e < CD_ROOM_SIGN_TEXELS && rows[y][e] == '#')
				++e;
			if (y > 0 && cd_room_sign_run(rows[y - 1], x, e))
				continue; // the row above's: drawn with it
			while (y1 < 5 && cd_room_sign_run(rows[y1], x, e))
				++y1;
			// Cells x .. e - 1 along, rows y .. y1 - 1 down from the top (row 0 is the top: 5 rows of
			// CD_ROOM_SIGN_UP from the foot)
			cd_room_face(m, room, out, start + reads * x * CD_ROOM_SIGN_ALONG, CD_ROOM_SIGN_FOOT + (5 - y1) * CD_ROOM_SIGN_UP,
						 out, start + reads * e * CD_ROOM_SIGN_ALONG, CD_ROOM_SIGN_FOOT + (5 - y) * CD_ROOM_SIGN_UP, ink,
						 JO_3D_SORT_MIN);
		}
}
/*
 * Which wall each word's on: its `out`, a plate's step in from the wall (CD_PANEL_PROUD, as the
 * panel's plates are: never laid on the wall itself), and which way across it reads: -1 towards the
 * panel, +1 towards the hatch. The left wall as you face the panel is +out (x left is +out:
 * cd_panel.h)
 */
static const short cd_room_sign_out[2] = {CD_ROOM_OUT_HALF - 3, -(CD_ROOM_OUT_HALF - 3)};
static const signed char cd_room_sign_reads[2] = {-1, 1};
static int cd_room_sign_sprite[CD_ROOM_SIGN_PIECES] = {-1, -1, -1};
static jo_3d_polygon_attribute cd_room_sign_attribute[CD_ROOM_SIGN_PIECES];
static int cd_room_sign_shown = -1; // the light its ink's for

// The pieces' textures, with the ink for the panel's tube's light (at start-up, blank: -1)
static void cd_room_sign_paint(int light)
{
	jo_color px[CD_ROOM_SIGN_TEXELS * 5];
	const jo_color ink = light < 0 ? CD_ROOM_SIGN_DARK : cd_room_lit(CD_ROOM_SIGN_DARK, CD_ROOM_SIGN_LIT, (unsigned)light);

	for (int w = 0; w < CD_ROOM_SIGN_PIECES; ++w)
	{
		jo_img img;

		for (int y = 0; y < 5; ++y)
			for (int x = 0; x < CD_ROOM_SIGN_TEXELS; ++x)
				px[y * CD_ROOM_SIGN_TEXELS + x] = cd_room_sign_rows[w][y][x] == '#' ? ink : JO_COLOR_Transparent;
		img.width = CD_ROOM_SIGN_TEXELS;
		img.height = 5;
		img.data = px;
		if (cd_room_sign_sprite[w] < 0)
		{
			cd_room_sign_sprite[w] = jo_sprite_add(&img);
			if (cd_room_sign_sprite[w] >= 0)
				cd_sprite_attribute(&cd_room_sign_attribute[w], cd_room_sign_sprite[w]);
		}
		else
			jo_sprite_replace(&img, cd_room_sign_sprite[w]);
	}
	cd_room_sign_shown = light;
}

static void cd_room_sign(level_mesh *m, const cd_room *room, int light)
{
	for (int w = 0; w < CD_ROOM_SIGN_PIECES; ++w)
		if (cd_room_sign_sprite[w] < 0)
			return;
	if (light != cd_room_sign_shown)
		cd_room_sign_paint(light);
	for (int w = 0; w < CD_ROOM_SIGN_PIECES; ++w)
	{
		unsigned crossed;
		const int word = cd_room_sign_word[w], reads = cd_room_sign_reads[word];
		// The word's first cell, so its letters (not its texture's clear end) sit round the middle,
		// then this piece's along from it
		const int start = CD_ROOM_SIGN_MIDDLE - reads * (cd_room_sign_letters[word] * CD_ROOM_SIGN_ALONG / 2) +
						  reads * cd_room_sign_first[w] * CD_ROOM_SIGN_ALONG;
		const int finish = start + reads * CD_ROOM_SIGN_TEXELS * CD_ROOM_SIGN_ALONG; // (constants: no division at run time)
		const int t0 = CD_ROOM_SIGN_FOOT, t1 = CD_ROOM_SIGN_FOOT + 5 * CD_ROOM_SIGN_UP;
		const int along[4] = {start, finish, finish, start}, up[4] = {t1, t1, t0, t0}; // TL, TR, BR, BL
		frustum_point c[4];

		for (int k = 0; k < 4; ++k)
			c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, cd_room_sign_out[word], along[k]),
							  room->floor_z + up[k]);
		/*
		 * Whole, textured, if all of it's within the guard band, ~3 screens wide (VDP1 clips it at the
		 * screen's edge itself: the readout's way). From the room's middle, square on, a piece's well
		 * inside it. Partly out of it (turning by it, walking along its wall): its strokes, flat, cut
		 * to the screen. Off the screen (beside or behind you, at the panel): nothing, tested first,
		 * so no strokes are built only to be thrown away
		 */
		if (frustum_classify(&level_view, c, 4, FRUSTUM_SCREEN) == FRUSTUM_OUTSIDE)
			continue;
		crossed = frustum_classify(&level_view, c, 4, FRUSTUM_GUARD);
		if (crossed == 0)
			level_face_textured(m, c, 4, 0, CD_ROOM_SIGN_LIT, LEVEL_FOG_NONE, JO_3D_SORT_MIN, false, &cd_room_sign_attribute[w]);
		else
			cd_room_sign_strokes(m, room, w, cd_room_sign_out[word], start, reads,
								 light < 0 ? CD_ROOM_SIGN_DARK : cd_room_lit(CD_ROOM_SIGN_DARK, CD_ROOM_SIGN_LIT, (unsigned)light));
	}
}

/*
 * The podium (game/podium.h): where you stand to work the panel, your hands on its top. The user,
 * 2026-11-28: "Could a podium be present at the control panel, with an interface - as the players
 * arms cannot extend to the actual control panel". A post, and a top reaching back over it towards
 * you, at chest height. The top's the interface: one textured quad, the desk's colours, a cross of
 * four keys under your left hand (the d-pad's: the cursor) and two buttons under your right (A in the
 * city's orange, what's live; B a dim red, step back), a cyan rim. Lit by the panel's tube as the
 * desk is: its texture painted again when that light changes (as the sign's: while the tube strikes)
 */
#define CD_PODIUM_TEXELS_X 32 // its top's texture: 32 units across, 28 deep
#define CD_PODIUM_TEXELS_Y 24
#define CD_PODIUM_RIM_DARK JO_COLOR_RGB(10, 30, 40)
#define CD_PODIUM_RIM_LIT JO_COLOR_RGB(60, 200, 230)
static int cd_podium_sprite = -1;
static jo_3d_polygon_attribute cd_podium_attribute;
static int cd_podium_shown = -2; // the light its texture's for

static void cd_podium_paint(int light)
{
	static jo_color px[CD_PODIUM_TEXELS_X * CD_PODIUM_TEXELS_Y]; // (1.5 KB: static, not on the stack)
	const unsigned lit = light < 0 ? 0 : (unsigned)light;
	const jo_color plate = cd_room_lit(CD_ROOM_DESK_TOP_DARK, CD_ROOM_DESK_TOP_LIT, lit);
	const jo_color key = cd_room_lit(CD_ROOM_DESK_FRONT_DARK, CD_ROOM_DESK_FRONT_LIT, lit);
	const jo_color rim = cd_room_lit(CD_PODIUM_RIM_DARK, CD_PODIUM_RIM_LIT, lit);
	jo_img img;

	for (int y = 0; y < CD_PODIUM_TEXELS_Y; ++y)
		for (int x = 0; x < CD_PODIUM_TEXELS_X; ++x)
		{
			// (row 0 is the far edge. A texel's a unit across: the hands 6 either side of the middle,
			// x 10 and 22; the fingers' tips ~10 in from the near edge: row ~15. Left is x 0)
			const int kx = x - 10, ky = y - 15, ax = x - 22, ay = y - 16, bx = x - 27, by = y - 12;
			jo_color c = plate;

			if (x == 0 || y == 0 || x == CD_PODIUM_TEXELS_X - 1 || y == CD_PODIUM_TEXELS_Y - 1)
				c = rim;
			else if ((kx >= -1 && kx <= 1 && ky >= -4 && ky <= 4) || (ky >= -1 && ky <= 1 && kx >= -4 && kx <= 4))
				c = key; // the cross of keys
			else if (ax * ax + ay * ay <= 5)
				c = CD_ROOM_BUTTON; // A: its own light
			else if (bx * bx + by * by <= 3)
				c = JO_COLOR_RGB(130, 26, 30); // B
			px[y * CD_PODIUM_TEXELS_X + x] = c;
		}
	img.width = CD_PODIUM_TEXELS_X;
	img.height = CD_PODIUM_TEXELS_Y;
	img.data = px;
	if (cd_podium_sprite < 0)
	{
		cd_podium_sprite = jo_sprite_add(&img);
		if (cd_podium_sprite >= 0)
			cd_sprite_attribute(&cd_podium_attribute, cd_podium_sprite);
	}
	else
		jo_sprite_replace(&img, cd_podium_sprite);
	cd_podium_shown = light;
}

static void cd_podium_add(level_mesh *m, const cd_room *room, int light, bool at_it)
{
	const int stand = CD_ROOM_PANEL_END + CD_ROOM_DESK_DEPTH + CD_ROOM_STAND; // across: where you stand at it
	const int near = stand - PODIUM_NEAR, far = stand - PODIUM_FAR;
	const int post_near = stand - PODIUM_POST_NEAR, post_far = stand - PODIUM_POST_FAR;
	const int top = PODIUM_TOP, under = PODIUM_TOP - PODIUM_THICK, h = PODIUM_HALF, ph = PODIUM_POST_HALF;
	const jo_color side = cd_room_lit(CD_ROOM_DESK_FRONT_DARK, CD_ROOM_DESK_FRONT_LIT, (unsigned)light);
	// The top's corners, as its texture's: far left, far right, near right, near left (left is +out)
	const int out[4] = {h, -h, -h, h}, across[4] = {far, far, near, near};
	frustum_point c[4];

	if (cd_podium_sprite < 0)
		return;
	if (light != cd_podium_shown)
		cd_podium_paint(light);
	/*
	 * The post: its four sides, from the floor to the top's underside. Not while you're at it: from
	 * there it's under the top, out of sight, and each face is ~half a point of a frame of jo's work
	 * (the panel went from 83% to 99% with the podium and your hands: cd_bit_cpu.steps)
	 */
	if (!at_it)
	{
		cd_room_face(m, room, -ph, post_near, 0, ph, post_near, under, side, JO_3D_SORT_MIN);
		cd_room_face(m, room, -ph, post_far, 0, ph, post_far, under, side, JO_3D_SORT_MIN);
		cd_room_face(m, room, -ph, post_far, 0, -ph, post_near, under, side, JO_3D_SORT_MIN);
		cd_room_face(m, room, ph, post_far, 0, ph, post_near, under, side, JO_3D_SORT_MIN);
	}
	// The top's lip, facing you (by its far point too: under your wrists)
	cd_room_face(m, room, -h, near, under, h, near, top, side, JO_3D_SORT_MAX);
	/*
	 * The top: whole or not at all, as the sign (within the guard band VDP1 clips it itself). Sorted
	 * by its far edge, not its nearest point: your hands rest on it, and by its near edge (nearer than
	 * they are) it was drawn over them (cd_podium.steps)
	 */
	for (int k = 0; k < 4; ++k)
		c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, out[k], across[k]), room->floor_z + top);
	if (frustum_classify(&level_view, c, 4, FRUSTUM_GUARD) == 0)
		level_face_textured(m, c, 4, 0, CD_ROOM_DESK_TOP_LIT, LEVEL_FOG_NONE, JO_3D_SORT_MAX, false, &cd_podium_attribute);
}

static void cd_panel_add(level_mesh *m, const cd_room *room, const cd_panel *panel, const cd_window *window, bool cursor,
						 int light)
{
	static unsigned char pulse = 0; // the cursor's
	const cd_panel_control *controls = cd_panel_controls();
	const jo_color plate = cd_room_lit(CD_PANEL_PLATE_DARK, CD_PANEL_PLATE_LIT, light);
	const jo_color button = cd_room_lit(CD_PANEL_BUTTON_DARK, CD_PANEL_BUTTON_LIT, light);
	const jo_color live_part = cd_room_lit(CD_PANEL_NEEDLE_DARK, CD_PANEL_NEEDLE, light);
	const jo_color lamp_off = cd_room_lit(CD_PANEL_LAMP_DARK, CD_PANEL_LAMP_OFF, light);
	/*
	 * The labels' darkening (the fog's 0 to 15): none with the tube full on (16), the most by half
	 * light, and under a quarter none drawn. Twice as steep as the light: the fog's table takes off
	 * at most half a colour's brightness, and the labels stayed pale while the plates went black
	 * (cd_room_lights.steps, the flicker)
	 */
	const int label_dark = JO_MIN(2 * (TUBE_LIGHT_FULL - light), 15);
	const bool labels = light >= CD_PANEL_LABEL_LIGHT;

	pulse++;
	if (labels)
		cd_panel_wall_labels(m, room, controls, label_dark);
	for (int i = 0; i < CD_PANEL_CONTROLS; ++i)
	{
		const cd_panel_control *c = &controls[i];
		const int o0 = c->x - c->half_x, o1 = c->x + c->half_x;
		const int t0 = c->at - c->half_at, t1 = c->at + c->half_at;
		const int needle = panel->needle[i];
		/*
		 * Working (game/cd_puzzle.h says which: until the laser's on, only the power's): a dead
		 * button's face is the plate's, a dead dial's pointer dim. The panel's dark but for what you
		 * can use, and a press on the rest buzzes (cd_panel.c)
		 */
		const bool live = (panel->live & cd_panel_bit(i)) != 0;
		const jo_color part = live ? live_part : lamp_off;
		jo_color face = plate;

		// The capacitors' meters: their numbers (cd_power_add), not a needle
		if (window != JO_NULL && (i == CD_PANEL_C1_METER || i == CD_PANEL_C2_METER))
		{
			cd_power_add(m, room, window, i == CD_PANEL_C1_METER ? CD_WINDOW_POWER_C1 : CD_WINDOW_POWER_C2, c->x, c->at);
			continue;
		}
		if (c->kind == CD_PANEL_BUTTON || c->kind == CD_PANEL_HOLD)
			face = panel->flash[i] > 0 ? CD_PANEL_FLASH : live ? button : plate;
		else if (c->kind == CD_PANEL_LAMP)
			face = panel->flash[i] > 0 ? CD_PANEL_CURSOR_B : panel->value[i] ? CD_PANEL_LAMP_ON : lamp_off;
		if (!cd_panel_rect(m, room, c->surface, o0, t0, o1, t1, CD_PANEL_PROUD, face, JO_3D_SORT_MIN))
			continue; // (out of view: its parts too)
		// A power button's sign, on its face (the lock's goes over its gauge, below). A dead one's
		// dim, as its face is
		if (c->kind == CD_PANEL_BUTTON && labels && cd_panel_sign(i) >= 0)
			cd_panel_label(m, room, cd_panel_sign(i), c->x, c->at, CD_PANEL_SIGN_PROUD,
						   live ? label_dark : JO_MAX(label_dark, CD_PANEL_LABEL_DEAD), JO_3D_SORT_PREVIOUS);
		switch (c->kind)
		{
		case CD_PANEL_DIAL:
			cd_panel_needle(m, room, c->surface, c->x, c->at, c->half_at - 3, cd_panel_angle(c, i, needle), part);
			break;
		case CD_PANEL_METER:
			// Pivoted at its foot's middle, swinging 60 degrees each way
			cd_panel_needle(m, room, c->surface, c->x, t0 + 2, 2 * c->half_at - 4, cd_panel_angle(c, i, needle), part);
			break;
		case CD_PANEL_SLIDER:
		{
			// Its knob: 8 zones along 112 (7 notches of 16: the needle's x16 is the distance itself)
			const int knob = c->x - 56 + needle;

			// (a little over the track's edges: no more, its zones' numbers are just over and under)
			cd_panel_rect(m, room, c->surface, knob - 6, t0 - 2, knob + 6, t1 + 2, CD_PANEL_PART, part,
						  JO_3D_SORT_PREVIOUS);
			break;
		}
		case CD_PANEL_SWITCH:
		{
			// Its lever, thrown up (on: away from you) or down, and its lamp beside
			const int lever_t = panel->value[i] ? t0 : c->at;

			cd_panel_rect(m, room, c->surface, c->x - 3, lever_t, c->x + 3, lever_t + c->half_at, CD_PANEL_PART,
						  part, JO_3D_SORT_PREVIOUS);
			cd_panel_rect(m, room, c->surface, o1 + 3, t0, o1 + 9, t0 + 6, CD_PANEL_PROUD,
						  panel->value[i] ? CD_PANEL_SWITCH_ON : lamp_off, JO_3D_SORT_MIN);
			break;
		}
		case CD_PANEL_HOLD:
			// Its gauge, filling across its face from the left as A's held: the width x hold / 60,
			// as x 17 / 1024. (Over it, the cursor's frame hid it: cd_panel.steps)
			if (panel->hold > 0)
				cd_panel_rect(m, room, c->surface, o0 + 2, t0 + 2, o0 + 2 + (int)(((unsigned)((2 * c->half_x - 4) * panel->hold * 17)) >> 10),
							  t1 - 2, CD_PANEL_PART, CD_PANEL_GAUGE, JO_3D_SORT_PREVIOUS);
			// Its sign, the padlock, over the gauge (so it's still seen as it fills)
			if (labels)
				cd_panel_label(m, room, CD_PANEL_LABEL_LOCK, c->x, c->at, CD_PANEL_PART + 1,
							   live ? label_dark : JO_MAX(label_dark, CD_PANEL_LABEL_DEAD), JO_3D_SORT_PREVIOUS);
			break;
		default:
			break;
		}
	}
	// The laser's display, over C1's: C2 out of the power it reads at
	if (window != JO_NULL)
		cd_power_add(m, room, window, CD_WINDOW_POWER_LASER, controls[CD_PANEL_C1_METER].x,
					 controls[CD_PANEL_C1_METER].at + CD_POWER_LASER_RISE);
	// The cursor's frame, round the control it's on: four bars, its colour pulsing
	if (cursor)
	{
		const cd_panel_control *c = &controls[panel->cursor];
		const int g = CD_PANEL_FRAME_GAP, w = CD_PANEL_FRAME_WIDTH;
		const int o0 = c->x - c->half_x - g, o1 = c->x + c->half_x + g;
		const int t0 = c->at - c->half_at - g, t1 = c->at + c->half_at + g;
		// A triangle wave, 0 .. 16 and back, over 32 frames: the mix's share
		const int beat = pulse & 31, mix = beat < 16 ? beat : 32 - beat;
		const jo_color colour = cd_room_lit(CD_PANEL_CURSOR_A, CD_PANEL_CURSOR_B, (unsigned)mix);

		cd_panel_rect(m, room, c->surface, o0 - w, t1, o1 + w, t1 + w, CD_PANEL_FRAME, colour, JO_3D_SORT_MIN);
		cd_panel_rect(m, room, c->surface, o0 - w, t0 - w, o1 + w, t0, CD_PANEL_FRAME, colour, JO_3D_SORT_MIN);
		cd_panel_rect(m, room, c->surface, o0 - w, t0, o0, t1, CD_PANEL_FRAME, colour, JO_3D_SORT_MIN);
		cd_panel_rect(m, room, c->surface, o1, t0, o1 + w, t1, CD_PANEL_FRAME, colour, JO_3D_SORT_MIN);
	}
}

/*
 * The tubes' glow (jo's glow.h): a soft halo of light round each, as a camera sees a bright lamp.
 * VDP1 can't do it cheaply: it blends at 50% only, and over a big area half-transparency is 6
 * times slower a pixel (SKILLS.md). jo draws the glows on VDP2 instead, on a layer of its own
 * (NBG2) over the 3D picture, its colour added to it: no VDP1 time at all, and the CPU's is
 * placing a few discs a frame. Each tube's a row of soft discs along it (JO_3D_GLOW_DISC), their
 * light added where they meet: each disc is placed at its own point, so the row lies along the tube
 * however it's seen. (At first it was one JO_3D_GLOW_RECT a tube, sized to how long the tube looked:
 * VDP2's cells can't turn, so its rectangle stayed square to the screen, and turned and looking up,
 * the tube ran across it on a slant. The user, 2026-11-26: "The rectangle glow on the light bulbs do
 * not orient correctly when turned at an angle looking up"; cd_glow.steps.) Their intensity is the
 * tube's level, so they flicker with it.
 *
 * The cost: the layer reads VDP2's VRAM bank B0, where the rotating floor's (RBG0) data is, so jo
 * hides the floor while the glows are on. Fine in here, where nothing looks out, but they have to
 * be off the moment the city's floor shows again: main.c turns them off every frame you're not up
 * there (level_cd_room_glows_off), before anything's drawn
 */
/*
 * One soft disc at each tube's middle, as wide as the tube is long: a halo, round, so it's the same
 * at any angle. (2026-11-26, the user: the rectangle glow "do not orient correctly when turned at an
 * angle looking up": jo's JO_3D_GLOW_RECT is VDP2 cells, always square to the screen. Then 3 discs
 * along each tube, 100 apart: the user saw "a absence box around them": where jo's glows overlap it
 * adds their light only in the middle half of each disc (jo_glow_core_box), elsewhere the brighter
 * one's cells are drawn over the other's, an 8 pixel edge cut through the halo. One disc each
 * overlaps nothing: no edge, and cheaper: looking up 84%, peaks 95% (3 discs: 87%, 102%):
 * cd_glow.steps. 4 discs of 48 had read as a row of beads)
 */
/*
 * 1: a bar a tube instead of the disc, the glow turned along the tube's line on the screen: the
 * game's own (tube_glow.h, game/glow_bar.h), not jo's. History: tried first inside jo (2026-11-27,
 * a JO_3D_GLOW_BAR in a worktree, ../joengine-glow-bar): it turned with the tube, but writing its
 * cells' pixels each frame cost too much (looking up 94-99%, peaks 106-111%, against the disc's 84%,
 * 95%). jo's author suggested its transparency layer, which needs 30 fps: the room holds 60 (the
 * user, 2026-11-28: "not in jo-engine ... I don't want to revert to 30fps"). The game's own copy,
 * cells written each frame: 96%, peak 111% (on the slave CPU worse). Then (the user: "Look into
 * making the glow a bit cheaper") ready-made cells, made once at a load, each frame only the map's
 * names: looking up 61-85%, peaks 92% (the disc: 47-80%, peaks 87-91%); at the panel with bit 81-83%,
 * peaks 89-91% (cd_glow.steps, cd_bit_cpu.steps). The halo's width is fixed in pixels now. 0: jo's
 * disc, as before, and jo's glow module linked in again (~25 KB of program and memory): with the
 * podium in, that no longer fits (the link fails 2.5 KB over the limit, 2026-11-28)
 */
#define CD_ROOM_GLOW_BAR 1
#define CD_ROOM_GLOW_SPOTS 1		// discs along each tube (2 tubes: 2 glows, of the 15 jo shows at once)
#define CD_ROOM_GLOW_APART 100		// world units between them, were there more than one
#define CD_ROOM_GLOW_RADIUS 150		// world units: a disc's light, the tube's half length
/*
 * jo's glow sizes are in the units of the matrix it's drawn with, not the world's: jo moves a
 * glow's position through the matrix, but takes its width, height and radius as they are. The
 * world's matrix shrinks everything to 1 / VIEW_WORLD_SCALE (view.c: depths jo can handle), so the
 * sizes are shrunk the same, a quarter (a shift by 2). Not shrunk, each glow was 4 times too big:
 * a band of light across the whole screen
 */
#if VIEW_WORLD_SCALE != 4
#error "The tubes' glow sizes are shrunk by a shift of 2: VIEW_WORLD_SCALE has changed"
#endif
#define CD_ROOM_GLOW_SHRINK 2
/*
 * A tube near the camera's plane (the one over the pad, as you stand under it) would be a huge
 * rectangle: jo sizes it by its distance, so at a few dozen units it smeared a band of light across
 * the whole top of the screen (cd_room_lights.steps, 2026-11-25). Its glow fades in from this depth
 * (along the view) over the next 256: a shift by 4 gives the fade's 16 steps, no division
 */
#define CD_ROOM_GLOW_NEAR 128
#if CD_ROOM_GLOW_SPOTS != 1
#error "cd_room_glows' starting ids are written for one disc a tube"
#endif
#if !CD_ROOM_GLOW_BAR
static int cd_room_glows[TUBE_LIGHT_TUBES][CD_ROOM_GLOW_SPOTS] = {{-1}, {-1}}; // (jo's discs)
#endif
static bool cd_room_glows_on = false;
static bool cd_room_glows_failed = false; // jo found no room for them in VDP2's memory: not tried again

/*
 * jo builds the glows' cells in VDP2's VRAM the first time they're turned on: that took a frame
 * too long (cd_room_ride.steps, the late count up one as you rose through the hatch). Done once
 * as the city's memory is taken (corridor_meshes_take, a load), on and straight off again: the
 * cells stay, and the layer's registers are put back before they're ever shown
 */
void level_cd_room_glows_prepare(void)
{
	static bool prepared = false;

	if (prepared || cd_room_glows_failed)
		return;
	prepared = true;
#if CD_ROOM_GLOW_BAR
	if (!tube_glow_prepare())
		cd_room_glows_failed = true;
#else
	if (!jo_3d_glows_enable(true))
	{
		cd_room_glows_failed = true;
		return;
	}
	jo_3d_glows_enable(false);
#endif
}

void level_cd_room_glows(const cd_room *room, const unsigned char *light)
{
	const int high = room->ceiling_z - room->floor_z;

	if (cd_room_glows_failed || !level_view_on)
		return;
#if CD_ROOM_GLOW_BAR
	{
		// Each tube's two ends (out -+ its half length, at its across, just under it), and their light
		jo_pos3D_fixed ends[TUBE_LIGHT_TUBES][2];
		unsigned char lit[TUBE_LIGHT_TUBES];

		if (!cd_room_glows_on)
		{
			tube_glow_show(true);
			cd_room_glows_on = true;
		}
		for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
		{
			for (int e = 0; e < 2; ++e)
			{
				const frustum_point c = grey_point(city_hub_point(room->side, room->wall, room->middle,
																  e == 0 ? -CD_ROOM_TUBE_HALF : CD_ROOM_TUBE_HALF,
																  cd_room_tube_across[i]),
												   room->floor_z + high - CD_ROOM_TUBE_DROP + (CD_ROOM_TUBE_THICK >> 1));

				ends[i][e].x = jo_int2fixed(c.x);
				ends[i][e].y = jo_int2fixed(c.y);
				ends[i][e].z = jo_int2fixed(c.z);
			}
			lit[i] = light[i];
		}
		// (its light's width fixed in pixels: game/glow_bar.h)
		tube_glow_draw(ends, TUBE_LIGHT_TUBES, lit);
	}
#else
	if (!cd_room_glows_on)
	{
		if (!jo_3d_glows_enable(true))
		{
			cd_room_glows_failed = true;
			return;
		}
		cd_room_glows_on = true;
	}
	for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
		for (int k = 0; k < CD_ROOM_GLOW_SPOTS; ++k)
		{
			// Along the tube (the room's out), spread about its middle (one: at it)
			const int out = ((2 * k - (CD_ROOM_GLOW_SPOTS - 1)) * CD_ROOM_GLOW_APART) >> 1;
			const frustum_point c = grey_point(city_hub_point(room->side, room->wall, room->middle, out, cd_room_tube_across[i]),
											   room->floor_z + high - CD_ROOM_TUBE_DROP + (CD_ROOM_TUBE_THICK >> 1));
			int *id = &cd_room_glows[i][k];
			jo_pos3D_fixed at;

			at.x = jo_int2fixed(c.x);
			at.y = jo_int2fixed(c.y);
			at.z = jo_int2fixed(c.z);
			if (*id < 0)
			{
				// Added once, the first time up: cool white, the tubes' own colour; a soft disc, no rays
				*id = jo_3d_glow_add(&at, 150, 170, 220, CD_ROOM_GLOW_RADIUS >> CD_ROOM_GLOW_SHRINK, 0);
				if (*id < 0)
					continue;
				jo_3d_glow_set_shape(*id, JO_3D_GLOW_DISC, 0, 0);
			}
			jo_3d_glow_set_position(*id, &at); // (a no-op unless the room moved: one per round)
			{
				// Each disc faded by its own depth: one near the camera's plane would be huge (below)
				const frustum *v = &level_view;
				const int depth = ASR((c.x - v->eye.x) * v->forward[0] + (c.y - v->eye.y) * v->forward[1] +
										  (c.z - v->eye.z) * v->forward[2],
									  10);
				const int fade = depth <= CD_ROOM_GLOW_NEAR				 ? 0
								 : depth >= CD_ROOM_GLOW_NEAR + 256 ? 16
																	 : ASR(depth - CD_ROOM_GLOW_NEAR, 4);

				// 0 .. 256: the tube's level (0 .. 16) times the fade (0 .. 16)
				jo_3d_glow_set_intensity(*id, light[i] * fade);
			}
		}
	{
		// The eye: jo aims its rays at the lamps from it (none set here: every lamp's seen, but it reads it)
		jo_pos3D_fixed eye;

		eye.x = jo_int2fixed(level_view.eye.x);
		eye.y = jo_int2fixed(level_view.eye.y);
		eye.z = jo_int2fixed(level_view.eye.z);
		jo_3d_glows_draw(&eye);
	}
#endif
}

void level_cd_room_glows_off(void)
{
	if (!cd_room_glows_on)
		return;
#if CD_ROOM_GLOW_BAR
	tube_glow_show(false); // the floor (RBG0) shown again
#else
	jo_3d_glows_enable(false); // the floor (RBG0) shown again
#endif
	cd_room_glows_on = false;
}

/*
 * The window's rectangles (game/cd_window.h), on the glass's plane, straight after it in the order
 * the window lists them (JO_3D_SORT_PREVIOUS): the disc's marks, then the beam's spot over them.
 * Window x runs left to right as you face the panel (the room's out the other way: cd_panel.h), y
 * up from the glass's foot.
 *
 * Cheap: the glass is tested against the view once. Inside the guard band (the screen's reach and
 * then some: VDP1 only needs corners within its 1023 pixels, and clips to the screen itself), its
 * rectangles go as they are, each corner a multiply and an add along the glass, no test and no
 * cut of their own. Only when the glass crosses the guard band (stood close and turned) is each one
 * tested and cut as the room's faces are. (Each with its own corners worked out, tested and cut,
 * the window and the readout cost a fifth of a frame: cd_window_cpu.steps, 2026-11-26)
 */
static void cd_window_add(level_mesh *m, const cd_room *room, const cd_window *window)
{
	static const jo_color colours[CD_WINDOW_COLOURS] = {
		JO_COLOR_RGB(0, 0, 4),		  // the scratch: darker than the disc
		JO_COLOR_RGB(255, 120, 24),	  // a file read: its track, the city's orange (what's live)
		JO_COLOR_RGB(70, 110, 190),	  // the track under the spot
		JO_COLOR_RGB(110, 120, 150),  // a sector going by: grey
		JO_COLOR_RGB(90, 255, 130),	  // read: green (bit's switch's)
		JO_COLOR_RGB(255, 40, 40),	  // failed: red
		JO_COLOR_RGB(170, 210, 255),  // read, empty: pale
		JO_COLOR_RGB(90, 30, 70),	  // the spot under power: dim
		JO_COLOR_RGB(200, 140, 255),  // at it: the laser's violet-white
		JO_COLOR_RGB(255, 150, 60),	  // over it: hot
		JO_COLOR_RGB(255, 255, 255),  // focused: its middle
		JO_COLOR_RGB(255, 250, 220),  // a flare
	};
	const int glass = CD_ROOM_PANEL_END - CD_ROOM_WINDOW_DEPTH, z0 = room->floor_z + CD_ROOM_WINDOW_BOTTOM;
	// The glass's plane: its middle at the foot, and a step of 1 across it (x is the room's -out:
	// the room's square to the world, so the step's 1 or -1 along one axis)
	const world_point o = city_hub_point(room->side, room->wall, room->middle, 0, glass);
	const world_point one = city_hub_point(room->side, room->wall, room->middle, -1, glass);
	const int dx = one.x - o.x, dy = one.y - o.y;
	frustum_point c[4];
	unsigned glass_planes;

	for (int k = 0; k < 4; ++k)
	{
		const int x = k == 0 || k == 1 ? -CD_WINDOW_HALF : CD_WINDOW_HALF, y = k == 1 || k == 2 ? CD_WINDOW_HEIGHT : 0;

		c[k] = grey_point((world_point){o.x + x * dx, o.y + x * dy}, z0 + y);
	}
	glass_planes = frustum_classify(&level_view, c, 4, FRUSTUM_GUARD);
	if (glass_planes == FRUSTUM_OUTSIDE)
		return;
	for (int k = 0; k < window->count; ++k)
	{
		const cd_window_rect *r = &window->rects[k];
		// Corners as cd_room_face lists an upright face: foot, top, then the other side's top, foot
		const int xs[4] = {r->x0, r->x0, r->x1, r->x1}, ys[4] = {r->y0, r->y1, r->y1, r->y0};

		for (int i = 0; i < 4; ++i)
			c[i] = grey_point((world_point){o.x + xs[i] * dx, o.y + xs[i] * dy}, z0 + ys[i]);
		level_face_add(m, c, 4, glass_planes == 0 ? 0 : frustum_classify(&level_view, c, 4, FRUSTUM_SCREEN),
					   colours[r->colour], LEVEL_FOG_NONE, JO_3D_SORT_PREVIOUS, false);
	}
}

/*
 * The drive's readout over the window (game/cd_window.h): one textured quad, its picture drawn by
 * the program (cd_readout_draw) from the panel's letters (tools/make_labels.py: their bits,
 * CD_PANEL_GLYPH_BITS) only when its text changes, and copied into its sprite in VDP1's memory
 * (jo_sprite_replace). The plate, the letters, a lamp left of each file's row (green once it's
 * read): all in the picture. At first it was a quad a character (40), and with the window the room
 * went from 79% of a frame to 117%, 51 fps (cd_window_cpu.steps).
 *
 * Its own light: not dimmed with the tube. The pickup's row in the city's orange (live), a damaged
 * entry red, the rest the labels' ink. 2 units a texel, as the labels
 */
#define CD_READOUT_TOP 316 // up the wall: the window's top is 230, the screen's ~324 from where you stand
#define CD_READOUT_PLATE JO_COLOR_RGB(2, 3, 8)
#define CD_READOUT_INK JO_COLOR_RGB(200, 214, 236) // the labels' (make_labels.py's INK)
#define CD_READOUT_LIVE JO_COLOR_RGB(255, 140, 40)
#define CD_READOUT_DAMAGED JO_COLOR_RGB(255, 60, 50)
#define CD_READOUT_LAMP_OFF JO_COLOR_RGB(10, 24, 16)
#define CD_READOUT_LAMP_ON JO_COLOR_RGB(90, 255, 130)
// In the picture: a lamp column 8 wide, then the rows of 10 characters 8 apart (each 5 wide, a
// texel in); the rows 9 apart, 3 texels in from the top
#define CD_READOUT_CHARS_X 8
#define CD_READOUT_ROWS_Y 3
#define CD_READOUT_ROW_PITCH 9
static int cd_readout_sprite = -1;
static jo_3d_polygon_attribute cd_readout_attribute;
// What the picture shows now (it's drawn again when the window's readout differs)
static char cd_readout_shown[CD_WINDOW_ROWS][CD_WINDOW_COLUMNS + 1];
static bool cd_readout_shown_read[CD_WINDOW_ROWS], cd_readout_shown_damaged[CD_WINDOW_ROWS];

/*
 * The power column's displays (game/cd_window.h: each capacitor's charge out of its size, and the
 * laser's C2 out of the power it reads at), each a textured quad as the readout is: its picture drawn
 * when its text or colour changes (cd_power_add). They stand where the capacitors' needles were: on a
 * plate 44 units wide a needle couldn't say 4 from 5. Their own light, as the readout's, lit from the
 * start: the first layer's played with them
 */
#define CD_POWER_UNDER JO_COLOR_RGB(110, 120, 160) // the laser's under its power: a cool grey
static int cd_power_sprite[CD_WINDOW_POWERS] = {-1, -1, -1};
static jo_3d_polygon_attribute cd_power_attribute[CD_WINDOW_POWERS];
// What each picture shows now (drawn again when the window's differs)
static char cd_power_shown[CD_WINDOW_POWERS][CD_WINDOW_POWER_COLUMNS + 1];
static unsigned char cd_power_shown_ink[CD_WINDOW_POWERS];

// A sprite's attribute for a textured quad: as the glass's (jo_3d_create_plane's defaults)
static void cd_sprite_attribute(jo_3d_polygon_attribute *attribute, int sprite)
{
	jo_3d_mesh setter; // jo's texture setter works on a mesh: pointed at the one attribute

	setter.data.polygon_count = 1;
	setter.data.attributes = attribute;
	JO_ZERO(attribute->sort);
	JO_ZERO(attribute->draw_mode);
	JO_ZERO(attribute->gouraud_table);
	attribute->plane = JO_3D_DUAL_PLANE;
	jo_3d_set_mesh_polygon_texture(&setter, sprite, 0);
}

// Its sprite, and the power displays', at start-up (cd_panel_labels_load): blank, the plate's
// colour all over (one blank picture, the readout's size, for all: the displays' are smaller)
static void cd_readout_load(void)
{
	jo_color *blank = (jo_color *)jo_malloc(CD_READOUT_WIDTH * CD_READOUT_HEIGHT * sizeof(jo_color));

	if (blank == JO_NULL)
		return;
	for (int i = 0; i < CD_READOUT_WIDTH * CD_READOUT_HEIGHT; ++i)
		blank[i] = CD_READOUT_PLATE;
	cd_readout_sprite = jo_sprite_add_rgb(blank, CD_READOUT_WIDTH, CD_READOUT_HEIGHT);
	for (int k = 0; k < CD_WINDOW_POWERS; ++k)
	{
		cd_power_sprite[k] = jo_sprite_add_rgb(blank, CD_POWER_WIDTH, CD_POWER_HEIGHT);
		if (cd_power_sprite[k] >= 0)
			cd_sprite_attribute(&cd_power_attribute[k], cd_power_sprite[k]);
		cd_power_shown[k][0] = '\0'; // (differs from any display: drawn the first time)
	}
	jo_free(blank);
	cd_room_sign_paint(-1); // the sign's words (cd_room_sign), dark till the tube's light is known
	cd_podium_paint(-1);	// and the podium's top (cd_podium_add)
	if (cd_readout_sprite < 0)
		return;
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
		cd_readout_shown[r][0] = '\0'; // (differs from any readout: drawn the first time)
	cd_sprite_attribute(&cd_readout_attribute, cd_readout_sprite);
}

/*
 * A row of text into a picture `width` texels wide: `count` characters from `text`, the first's
 * top-left at (x, y), each `pitch` texels on from the last, in the panel's 5 x 7 letters (their
 * bits: CD_PANEL_GLYPH_BITS). A space, or a character that isn't a glyph, is left as it is. No shift
 * by a variable: a column's bit from a table. (The readout's and the power displays')
 */
static void cd_glyphs_draw(jo_color *px, int width, int x, int y, const char *text, int count, int pitch, jo_color ink)
{
	// (One copy of the string, searched and counted from: two uses of the literal needn't be one copy,
	// and a place found in one and counted from the other is nonsense: game/cd_manual.c, text)
	static const char glyphs[] = CD_PANEL_GLYPH_CHARS;
	static const unsigned char bits[sizeof glyphs - 1][7] = CD_PANEL_GLYPH_BITS;
	static const unsigned char column[5] = {0x10, 0x08, 0x04, 0x02, 0x01};

	for (int c = 0; c < count; ++c)
	{
		const char *g = text[c] == ' ' ? JO_NULL : strchr(glyphs, text[c]);

		if (g == JO_NULL)
			continue;
		for (int gy = 0; gy < 7; ++gy)
		{
			const unsigned char row = bits[g - glyphs][gy];
			jo_color *p = &px[(y + gy) * width + x + c * pitch];

			for (int gx = 0; gx < 5; ++gx)
				if (row & column[gx])
					p[gx] = ink;
		}
	}
}

// The picture of a readout, into px (CD_READOUT_WIDTH x CD_READOUT_HEIGHT)
static void cd_readout_draw(jo_color *px, const cd_window *window)
{
	for (int i = 0; i < CD_READOUT_WIDTH * CD_READOUT_HEIGHT; ++i)
		px[i] = CD_READOUT_PLATE;
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
	{
		const int y0 = CD_READOUT_ROWS_Y + r * CD_READOUT_ROW_PITCH;
		const jo_color ink = r == 0 ? CD_READOUT_LIVE : window->damaged[r] ? CD_READOUT_DAMAGED : CD_READOUT_INK;

		// Each character 8 apart, a texel into its 8
		cd_glyphs_draw(px, CD_READOUT_WIDTH, CD_READOUT_CHARS_X + 1, y0, window->readout[r], CD_WINDOW_COLUMNS, 8, ink);
		// A file's lamp, 4 x 4 by its letters' middle (row 0 is the pickup's: none). From the start,
		// listed or not: red till its file's read, then green (cd_window.h, read[])
		if (r > 0)
			for (int ly = 2; ly < 6; ++ly)
				for (int lx = 2; lx < 6; ++lx)
					px[(y0 + ly) * CD_READOUT_WIDTH + lx] = window->read[r] ? CD_READOUT_LAMP_ON : CD_READOUT_DAMAGED;
	}
}

static void cd_window_readout_add(level_mesh *m, const cd_room *room, const cd_window *window)
{
	const int half_w = CD_READOUT_WIDTH * CD_PANEL_LABEL_UNITS / 2, high = CD_READOUT_HEIGHT * CD_PANEL_LABEL_UNITS;
	const int across[4] = {-half_w, half_w, half_w, -half_w}; // TL, TR, BR, BL: the picture's top-left first
	const int up[4] = {CD_READOUT_TOP, CD_READOUT_TOP, CD_READOUT_TOP - high, CD_READOUT_TOP - high};
	frustum_point c[4];

	if (cd_readout_sprite < 0)
		return;
	/*
	 * Drawn again when it says something else: into the room's own memory (on the ride up the room
	 * borrows the city's arrays and there's none: it waits), then copied into its sprite. A few
	 * thousand pixels and a 7 KB copy, a few times a second at most (the jog turned)
	 */
	if (cd_room_meshes != JO_NULL &&
		(memcmp(cd_readout_shown, window->readout, sizeof cd_readout_shown) != 0 ||
		 memcmp(cd_readout_shown_read, window->read, sizeof cd_readout_shown_read) != 0 ||
		 memcmp(cd_readout_shown_damaged, window->damaged, sizeof cd_readout_shown_damaged) != 0))
	{
		jo_img img;

		cd_readout_draw(cd_room_meshes->readout, window);
		img.width = CD_READOUT_WIDTH;
		img.height = CD_READOUT_HEIGHT;
		img.data = cd_room_meshes->readout;
		jo_sprite_replace(&img, cd_readout_sprite);
		jo_memcpy(cd_readout_shown, window->readout, sizeof cd_readout_shown);
		jo_memcpy(cd_readout_shown_read, window->read, sizeof cd_readout_shown_read);
		jo_memcpy(cd_readout_shown_damaged, window->damaged, sizeof cd_readout_shown_damaged);
	}
	for (int k = 0; k < 4; ++k)
		c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, -across[k], CD_ROOM_PANEL_END + CD_PANEL_LABEL_PROUD),
						  room->floor_z + up[k]);
	// Whole or not at all (cd_panel_label): within the guard band VDP1 clips it to the screen itself
	if (frustum_classify(&level_view, c, 4, FRUSTUM_GUARD) != 0)
		return;
	level_face_textured(m, c, 4, 0, CD_READOUT_PLATE, LEVEL_FOG_NONE, JO_3D_SORT_MIN, false, &cd_readout_attribute);
}

/*
 * A power display (cd_window_power) centred on (x, t) on the wall, as a meter's plate stands. Its
 * picture's drawn again first if it says something else (into the room's memory, then copied into
 * its sprite: 768 bytes, when a button's pressed). False: not drawn (no sprite, or out past the
 * guard band)
 */
static bool cd_power_add(level_mesh *m, const cd_room *room, const cd_window *window, int display, int x, int t)
{
	const int across[4] = {x - CD_POWER_HALF_X, x + CD_POWER_HALF_X, x + CD_POWER_HALF_X, x - CD_POWER_HALF_X}; // TL, TR, BR, BL
	const int up[4] = {t + CD_POWER_HALF_AT, t + CD_POWER_HALF_AT, t - CD_POWER_HALF_AT, t - CD_POWER_HALF_AT};
	frustum_point c[4];

	if (cd_power_sprite[display] < 0)
		return false;
	if (cd_room_meshes != JO_NULL && (strcmp(cd_power_shown[display], window->power[display]) != 0 ||
									  cd_power_shown_ink[display] != window->power_ink[display]))
	{
		static const jo_color inks[] = {CD_READOUT_INK, CD_POWER_UNDER, CD_READOUT_LAMP_ON, CD_READOUT_LIVE,
										CD_READOUT_DAMAGED}; // cd_window_ink's
		jo_color *px = cd_room_meshes->power[display];
		jo_img img;

		for (int i = 0; i < CD_POWER_WIDTH * CD_POWER_HEIGHT; ++i)
			px[i] = CD_READOUT_PLATE;
		// 5 characters 6 apart (29 texels), a texel in from the left; the letters' 7 rows 2 down
		cd_glyphs_draw(px, CD_POWER_WIDTH, 1, 2, window->power[display], CD_WINDOW_POWER_COLUMNS, 6,
					   inks[window->power_ink[display]]);
		img.width = CD_POWER_WIDTH;
		img.height = CD_POWER_HEIGHT;
		img.data = px;
		jo_sprite_replace(&img, cd_power_sprite[display]);
		jo_memcpy(cd_power_shown[display], window->power[display], sizeof cd_power_shown[display]);
		cd_power_shown_ink[display] = window->power_ink[display];
	}
	for (int k = 0; k < 4; ++k)
		c[k] = grey_point(city_hub_point(room->side, room->wall, room->middle, -across[k], CD_ROOM_PANEL_END + CD_PANEL_PROUD),
						  room->floor_z + up[k]); // (x to the room's out: cd_panel.h)
	// Within the guard band VDP1 clips it to the screen itself (as the readout): at the screen's edge
	// it's cut, not gone (no plate's drawn behind it: a display gone would leave bare wall)
	if (frustum_classify(&level_view, c, 4, FRUSTUM_GUARD) != 0)
		return false;
	return level_face_textured(m, c, 4, 0, CD_READOUT_PLATE, LEVEL_FOG_NONE, JO_3D_SORT_MIN, false, &cd_power_attribute[display]);
}

/*
 * The manual held up to read (game/cd_manual.h): its page over the view, a texel a pixel (stretched,
 * VDP1 doubled some rows of the readout's letters: SKILLS.md), 240 x 208 of the screen's 320 x 240.
 * A texture of 16 colours (4 bits a texel: jo_sprite_add_4bits_lut, 25 KB of VDP1's memory, a
 * quarter of an RGB one's), a sprite of its own only while it's held: given back when it's put down.
 *
 * Its picture's drawn when it's picked up and at each turn of a page, a part a frame
 * (CD_MANUAL_PARTS), then put into VDP1's memory the frame after: done at once it took over two
 * frames' worth of the master CPU, a frame late at every turn (cd_manual.steps: peaks of 235%).
 * Meanwhile the page before stays up (picked up, nothing for 4 frames: 1/15 s). The picture's
 * memory is taken when it's picked up and given back when it's put down, not each frame
 */
// Its depth among the room's: over everything, as the HUD's parts are (hud.c: 2.4 to 6). At 100 the
// room's own faces were sorted over it (cd_manual.steps: held, VDP1 busy and nothing seen)
#define CD_MANUAL_Z 3
static int cd_manual_sprite = -1;
static int cd_manual_shown = -1;			 // the page in it
static unsigned char *cd_manual_px = JO_NULL; // the picture being drawn (CD_MANUAL_BYTES), while it's held
static int cd_manual_building = -1;			 // the page being drawn into it
static int cd_manual_part = 0;				 // and its next part (CD_MANUAL_PARTS: done, to VDP1 next)

void level_cd_manual_draw(const cd_manual *manual)
{
	// Each ink's colour (game/cd_manual.h's order; 0 see-through, never 15: VDP1's end code)
	static const jo_color lut[16] = {
		// (a blueprint since 2026-11-28: its paper blueprint blue, its grid a lighter blue, the text
		// near white, headings and what matters amber, the drawings' lines white, the damage red)
		JO_COLOR_Transparent,	   JO_COLOR_RGB(40, 44, 62),	JO_COLOR_RGB(80, 88, 112),	 JO_COLOR_RGB(18, 52, 128),
		JO_COLOR_RGB(40, 82, 160),  JO_COLOR_RGB(206, 222, 250), JO_COLOR_RGB(255, 196, 64),  JO_COLOR_RGB(255, 255, 255),
		JO_COLOR_RGB(176, 182, 196), JO_COLOR_RGB(96, 102, 118), JO_COLOR_RGB(255, 56, 48), 0, 0, 0, 0, 0};

	if (manual == JO_NULL || !manual->held)
	{
		// Given back only while it's still the last sprite: freeing from it frees all after it too.
		// (Something added since, its 25 KB are lost till the next free from before it: never yet)
		if (cd_manual_sprite >= 0 && jo_get_last_sprite_id() == cd_manual_sprite)
			jo_sprite_free_from(cd_manual_sprite);
		cd_manual_sprite = -1;
		cd_manual_shown = -1;
		cd_manual_building = -1;
		if (cd_manual_px != JO_NULL)
			jo_free(cd_manual_px);
		cd_manual_px = JO_NULL;
		return;
	}
	if (cd_manual_px == JO_NULL && (cd_manual_px = (unsigned char *)jo_malloc(CD_MANUAL_BYTES)) == JO_NULL)
		return;
	// A page to draw (picked up, or turned, even mid-way through the last: started again)
	if (manual->page != cd_manual_shown && manual->page != cd_manual_building)
	{
		cd_manual_building = manual->page;
		cd_manual_part = 0;
	}
	if (cd_manual_building >= 0)
	{
		if (cd_manual_part < CD_MANUAL_PARTS)
			cd_manual_draw_part(cd_manual_px, cd_manual_building, cd_manual_part++);
		else
		{
			// Drawn: into VDP1's memory, in the place of the page before
			if (cd_manual_sprite >= 0 && jo_get_last_sprite_id() == cd_manual_sprite)
				jo_sprite_free_from(cd_manual_sprite);
			cd_manual_sprite = jo_sprite_add_4bits_lut(cd_manual_px, CD_MANUAL_WIDTH, CD_MANUAL_HEIGHT, lut);
			cd_manual_shown = cd_manual_building;
			cd_manual_building = -1;
		}
	}
	if (cd_manual_sprite < 0)
		return;
	jo_sprite_change_sprite_scale_fixed(JO_FIXED_1); // (a texel a pixel; the float version's emulated)
	jo_sprite_draw3D(cd_manual_sprite, 0, 0, CD_MANUAL_Z);
}
