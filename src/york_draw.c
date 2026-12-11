#include <jo/jo.h>
#include "york_draw.h"
#include "slave_draw.h"
#include "utils/fastmath.h" // ASR
#include "utils/perf.h"		// the town's parts timed (the debug readout)
#include "game/figure.h"
#include "york_atlas.h"

/*
 * The town's textures (tools/make_york.py), in the order of the looks they're for (york.h: the
 * textured looks first), then the fronts again, their windows cut out (see-through): near you (the
 * sector you're in), on the ground and first floors, where each window's set back behind its front
 * (york.h's YORK_DETAIL_NEAR: its glass and reveals, drawn first). Then the puddle's other
 * frames (its rings further on). All of them tiles of two pictures on the disc (york_atlas.h):
 * two file reads going in, not 34
 */
#define HOLED_RANK 2
typedef char atlas_has_the_looks[YORK_ATLAS_TEXTURES == YORK_TEXTURES + YORK_FRONTS + YORK_PUDDLE_FRAMES - 1 ? 1
																												 : -1];

/*
 * The puddles (the user, 2026-12-09: "The puddles look roads, they can just be water effects. If
 * they can grow in size over the course of 10 minutes, that be great"): water, drawn half
 * see-through (VDP1's half transparency: the wet stones under it show through, lightened by the
 * sky's glow on it), its rings spreading frame by frame, each puddle its own frame in turn; each
 * its corners drawn in toward its middle as far as the rain's grown it so far (york_puddle_grown)
 */
#define PUDDLES_MAX 48
typedef struct
{
	unsigned short face, point; // its face and its first corner (its own four), in the near faces' arrays
	short x[4], y[4], z[4];		// its corners at its full size
} puddle_face;

/*
 * How much of the town's drawn, and how. A frame holds ~1000 VDP1 commands (jo's
 * JO_VDP1_MAX_COMMANDS), and every corner drawn is the CPUs' (both of them) to turn and project:
 * the whole town's 3168 faces. So only the sectors that can be seen from Jamie's (york_seen: up
 * a straight, its end's a house front), and of them only the parts on the screen (the camera's
 * frustum, game/frustum.h) whose rows of houses face the camera (a row's backs are never seen: it
 * stands in its block). Textured within TEXTURED_SECTORS, flat colour beyond, and further into the
 * dusk's haze the further off (dim_for). The windows' depth (a third of the town's faces) only in
 * the sector you're in. Each face lit by the street's lamps and tinted its own way: a gouraud table
 * each, written once (york_quad's tint and dark)
 */
#define TEXTURED_SECTORS 2
/*
 * From this many sectors off, a sector's far copy is drawn (york_far_quads: what's too small to
 * see from there left out, its floors and roofs joined into bigger faces where the lamps' light
 * allows): a third fewer faces
 */
#define FAR_SECTORS 3

/*
 * No z-buffer: VDP1 draws the farthest polygon first, each by its centre's depth. The street's
 * floor is under everything on it, but its big tiles' centres are often nearer than what stands
 * on them: drawn first, all of it, by sorting it this much further off (jo_3d_set_depth_bias).
 * The river further still: its faces are huge, and lie under the bridge's deck. And the open
 * places' floors (the squares', the bridge's foot's, the bridge's, the Bar's) before the straights': a
 * square's goes on a little under the straights' pavements where they come in (under the houses'
 * fronts set back), a kerb lower
 */
#define FLOOR_BIAS 8000
#define OPEN_FLOOR_BIAS 10000
#define WATER_BIAS 18000
/*
 * What's wholly under the ground (z 0: the riverside's, down past the quay's edge and beside the
 * bridge: the staith, the quays' walls and the staith's steps, the bridge's arches), with the camera up over the
 * ground: before all of that, after the water. From there it can't hide anything up there (a line
 * from over the ground to a point on it or over it never goes under it), and sorted with it, by its
 * faces' middles, VDP1 drew it over the bridge's deck (the user, 2026-12-09: "the walls down beside
 * the bridge are visable over the bridge floor"). With the camera down there, sorted as the rest
 */
#define UNDER_FLOOR_BIAS 14000
#define UNDER_BIAS 12000
// A face's rank's top bit (york_memory's ranks): seen from its front only (york_quad's one_sided)
#define ONE_SIDED 0x80

/*
 * The lamps' light past the faces' darkness (docs/BACKLOG.md, "York looking real"): a wet street at
 * night shows each lamp twice, its light running down the stones toward you in a long broken
 * streak; and round each lantern its halo, the drops falling through it bright. VDP1's both: it
 * blends at half only, never darker than what's under it so long as what's drawn is brighter, so
 * the streak's colour stays well over the stones', and the halo's a picture thinning out to its
 * edge (make_york.py's GLOW).
 *
 * The streak lies on the ground from under the lamp toward the eye, round where the lamp's mirrored
 * in it (a flat wet street mirrors it at the point dividing the way from its foot to you as its
 * height to yours), in dashes that shift as the rain falls on it: fewer further off and as the rain
 * arrives, the far ones from the mirrored point going first. Down the slope with the street
 * (york_ground), stopped at an edge (the staith's quay). Sorted after the floors (their bias less a
 * little), before everything stood on them. The people's shadows the same way: under each one
 * shown, stretched away from the nearest lamp the nearer it is (make_york.py's SHADW, half
 * see-through: the stones under it halved)
 */
#define GROUND_BIAS (FLOOR_BIAS - 1000)
#define STREAK_LAMPS 6
#define STREAK_DASHES 5
#define STREAK_REACH 1100 // the lamps no further than this from the eye (on the ground) streak...
#define STREAK_FULL 700	  // ... all their dashes up to this
#define STREAK_BEFORE 220 // the streak toward the lamp from where it's mirrored, at most
#define STREAK_AFTER 200  // and toward you
#define STREAK_NEAREST 90 // never nearer the eye than this
#define STREAK_EDGE 24	  // the ground this much higher or lower dash to dash: it stops there (a quay's edge)
#define STREAK_COLOUR 0xFFD890 // the lantern's
#define HALOS_MAX 8
#define HALO_REACH 2000
#define HALO_SIZE 28   // its half width near you (world units), a little more for each 40 further off
#define HALO_TOWARD 12 // in front of the lantern, toward the eye: sorted over it
#define RAIN_LIT JO_COLOR_RGB(224, 214, 178)
#define RAIN_LIT_REACH 64 // a drop this near a halo's lantern (each way, half that up and down): lit
#define SHADOW_NEAR 340	  // a lamp nearer than this stretches a shadow away from it
#define SHADOW_HALF 12	  // its half width; its half length from this to this + SHADOW_STRETCH
#define SHADOW_STRETCH 22
#define GROUND_FACES (STREAK_LAMPS * STREAK_DASHES + YORK_PEOPLE)
/*
 * Jamie in the rain (the same row): a heel landing in a puddle splashes, a crown of short strokes
 * thrown up and out round it and falling back (SPLASH_FRAMES drawn frames); and over the rain's ten
 * minutes his hair and his jacket darken as they get wet (WET_STEPS of it, as the puddles grow:
 * york_puddle_grown's), each step of it this much darker (of 256)
 */
#define SPLASH_STROKES 6
#define SPLASH_FRAMES 8
#define WET_STEPS 15
#define WET_DARKER 4
/*
 * Signs of life in the houses (the same row: "upstairs windows lit and going dark now and then, a
 * television's blue flicker in one or two"). Of the upstairs fronts textured near you, one in
 * LIFE_ONE (by a hash of which it is) has someone in: its window lit, then dark, then lit, each its
 * own way (LIFE_PERIOD to twice that each), and one in LIFE_TV of those (one a sector at most) a
 * television's, always lit, its light flickering bluish: its gouraud table its own, its lamplight's
 * shifted toward blue and flickering (TV_TABLES of them, one a sector by its number). Found as a
 * sector's looks are written (list_sector), LIFE_MAX a sector at most; set each frame before the
 * slave's handed them
 */
#define LIFE_MAX 4
#define LIFE_ONE 5
#define LIFE_TV 3
#define LIFE_PERIOD 3000
#define TV_TABLES 8
/*
 * And now and then a car's headlights sweeping across the end of the straight you're in (its
 * square's north row's front, in line with it), the car not seen: a soft patch of light (the halo's
 * picture, wide) low across the front, every SWEEP_EVERY steps for each straight (at its own time
 * in it), over SWEEP_STEPS; one of the halos' faces (HALO_FACES: theirs and it)
 */
#define SWEEP_EVERY 1500
#define SWEEP_STEPS 96
#define SWEEP_WIDE 64
#define SWEEP_LOW 14
#define SWEEP_HIGH 70
#define HALO_FACES (HALOS_MAX + 1)
/*
 * The hanging signs swinging in the gusts (york_signs): each board turned about its bracket away
 * from the wind across it (york_wind's, SIGN_LAG steps ago: a heavy board's slow to follow), up to
 * SIGN_SWING, and rocking (a pendulum's ~1.6 s) as much as the wind's strong, each its own way.
 * A mesh of their own (in their sectors' faces they'd be still), lit where they hang (a gouraud
 * table each, written going in), sorted as they were: in front of the walls
 */
#define SIGN_LAG 24
#define SIGN_SWING 0x0E00 // ~20 degrees, in a full gust
#define SIGN_ROCK 0x0500  // ~7
#define SIGN_RATE 680	  // ANGLE a step: its rocking's
enum
{
	GROUP_WATER,
	GROUP_FLOOR,
	GROUP_UNDER_FLOOR, // the floors wholly under the ground (UNDER_FLOOR_BIAS)
	GROUP_UNDER,	   // the rest wholly under it (UNDER_BIAS)
	GROUP_REST,
	GROUP_NEAR,	   // drawn only in the sector you're in (YORK_DETAIL_NEAR)
	GROUP_SKYLINE, // drawn from anywhere (YORK_DETAIL_SKYLINE: the last sector's; none in York's)
	GROUP_FACING,  // a row of houses' faces, by the way it faces: + YORK_FACING_PX - 1 ...
	GROUPS = GROUP_FACING + 4
};

// The HUD's rectangles: in front of the 3D (jo's fighters sample: its sort key 0)
#define HUD_Z 500

// The load-in's outlines: the arena's cyan (the user's light cycle's)
#define OUTLINE_COLOUR JO_COLOR_RGB(0, 220, 255)
#define RAIN_COLOUR JO_COLOR_RGB(120, 132, 156)

/*
 * A part of a group of a sector's faces, seen or not on its own: a group's parts lie along its
 * longest way (CHUNKS_MAX at most, CHUNK_LENGTH long at least), each face in the part its middle's
 * in. Its faces (from its group's first: by rank, the load-in's first in) and how many of them
 * are in now; the corners they use (from its group's first: theirs alone, each shared by the faces
 * round it); its box
 */
#define CHUNKS_MAX 4
#define CHUNK_LENGTH 128
typedef struct
{
	unsigned short first, count, shown;
	unsigned short point_first, point_end;
	short low[3], high[3];
} town_chunk;

// Faces: the town's near you (all of it), or its far copy (FAR_SECTORS). Their corners, polygons
// and looks; each face's look (york.h) and rank (| ONE_SIDED); the groups' parts
typedef struct
{
	jo_pos3D_fixed *points;
	jo_3d_polygon *polygons;
	jo_3d_polygon_attribute *attributes;
	unsigned char *looks, *ranks;
	town_chunk *chunks;
} face_set;

// A sector's faces: a mesh a group (water, floor, the rest, its rows of houses by the way they
// face), each group's faces by part, each part's by rank (york_look: lower ranks come in first,
// so the load-in's faces shown so far are always each part's first). Each group's box round it
// (the frustum's test, and which side of it the camera's on), then its parts'
typedef struct
{
	jo_3d_mesh mesh[GROUPS];
	const face_set *set;
	unsigned short first[GROUPS]; // each group's first face (in its set)
	unsigned short chunk[GROUPS]; // its first part (in its set), and how many
	unsigned char chunks[GROUPS];
	short low[GROUPS][3], high[GROUPS][3]; // its box: x, y, z
	unsigned int key; // its looks as last written: the load-in's step for each rank, its distance
	// Its faces' gouraud tables in VDP1's VRAM (address / 8: + a face's index from the sector's
	// first; 0: none, out of room): each face's tint and light (york_quad's), written once
	unsigned short gouraud;
} sector_draw;

// A group of a sector's to draw this frame: of its parts those seen, ranges of their faces in now,
// and the corners they use; its depth bias
typedef struct
{
	const jo_3d_mesh *mesh;
	unsigned short bias, faces, first_point, end_point;
	int range_count;
	jo_3d_polygon_range ranges[CHUNKS_MAX];
} town_draw;
#define DRAWS_MAX (YORK_SECTORS * GROUPS)
// The slave CPU's share of the faces going in (%): then moved a point a frame towards the two CPUs
// finishing together (york_draw)
#define SLAVE_SHARE 60

/*
 * A man (game/figure.h): his corners and his faces' looks his own, their corners his hair style's
 * (everyone's with that style). Near and far off (the lighter body, of every other corner of his:
 * the first of them) a mesh each. This frame's: drawn or not, the lighter body or not, where, his
 * eyes open or shut; his pose's corners worked out on the slave CPU (draw_people)
 */
typedef struct
{
	jo_pos3D_fixed points[FIGURE_MOST_POINTS];
	jo_3d_polygon_attribute attributes[FIGURE_MOST_FACES], far_attributes[FIGURE_FAR_FACES];
	jo_3d_mesh mesh, far_mesh;
	const fight_fighter *who;	// whose colours and pictures its faces have now
	const figure_build *build; // and whose build (their look's)
	unsigned int key;
	// Its faces' gouraud tables in VDP1's VRAM (address / 8, a face's + its index; 0: none)
	unsigned short gouraud, far_gouraud;
	const boxman *man;
	bool shown, is_far;
	bool blinking; // his eyes' faces the shut pictures now
	int x, y, z;
	jo_angle turn;
} man_draw;

typedef struct
{
	sector_draw sectors[2 * YORK_SECTORS]; // near, then far (FAR_SECTORS)
	man_draw men[YORK_PEOPLE];
	// The men's faces and their corners, each hair style's (and how many), the lighter body's; the
	// near faces of the row with the eyes, his face's two halves (the same in every style); the
	// people's pictures (cd/YK_FOLK.BIN: the first's sprite id, -1 none)
	figure_face man_faces[FIGURE_STYLES][FIGURE_MOST_FACES], man_far_faces[FIGURE_FAR_FACES];
	jo_3d_polygon man_polygons[FIGURE_STYLES][FIGURE_MOST_FACES], man_far_polygons[FIGURE_FAR_FACES];
	short man_face_count[FIGURE_STYLES];
	short eyes[2];
	int folk;
	// This frame's groups to draw (the slave's share first), and the slave's share (%)
	town_draw draws[DRAWS_MAX];
	int share;
	jo_pos3D_fixed rain_points[2 * YORK_DROPS];
	jo_3d_polygon rain_polygons[YORK_DROPS];
	jo_3d_polygon_attribute rain_attributes[YORK_DROPS];
	jo_3d_mesh rain_mesh;
	// The litter: a face a scrap, its kind's picture, both sides; lit where it is (a gouraud table
	// each, written as it goes: litter_gouraud + its index, 0 none)
	jo_pos3D_fixed litter_points[4 * YORK_SCRAPS];
	jo_3d_polygon litter_polygons[YORK_SCRAPS];
	jo_3d_polygon_attribute litter_attributes[YORK_SCRAPS];
	jo_3d_mesh litter_mesh;
	unsigned short litter_gouraud;
	// The far bank's traffic: each car's faces (york_car_quads), seen from outside; lit where it is
	// (a gouraud table a face: car_gouraud + its index, 0 none), its lamps and a bus's windows their
	// own light
	jo_pos3D_fixed car_points[4 * YORK_CARS_MAX * YORK_CAR_FACES];
	jo_3d_polygon car_polygons[YORK_CARS_MAX * YORK_CAR_FACES];
	jo_3d_polygon_attribute car_attributes[YORK_CARS_MAX * YORK_CAR_FACES];
	jo_3d_mesh car_mesh;
	unsigned short car_gouraud;
	// The lamps (york_lamps) and their light past the faces': the streaks and the people's shadows on
	// the ground (a mesh, GROUND_BIAS), the halos (a mesh), whose lanterns light the rain
	york_lamp lamps[YORK_LAMPS_MAX];
	int lamp_count;
	jo_pos3D_fixed ground_points[4 * GROUND_FACES];
	jo_3d_polygon ground_polygons[GROUND_FACES];
	jo_3d_polygon_attribute ground_attributes[GROUND_FACES];
	jo_3d_mesh ground_mesh;
	jo_pos3D_fixed halo_points[4 * HALO_FACES];
	jo_3d_polygon halo_polygons[HALO_FACES];
	jo_3d_polygon_attribute halo_attributes[HALO_FACES];
	jo_3d_mesh halo_mesh;
	short halo_lanterns[HALO_FACES][3];
	int halo_count;
	jo_3d_polygon_attribute streak, halo, shadow; // (each half see-through)
	bool has_halo, has_shadow;
	// A splash at Jamie's heel: its strokes, where (its ground) and how far on (-1: none); his step's
	// phase last frame (-1: not walking)
	jo_pos3D_fixed splash_points[2 * SPLASH_STROKES];
	jo_3d_polygon splash_polygons[SPLASH_STROKES];
	jo_3d_polygon_attribute splash_attributes[SPLASH_STROKES];
	jo_3d_mesh splash_mesh;
	int splash_x, splash_y, splash_z, splash_age, last_stride;
	// The houses' signs of life (a sector's: its face, its front's dry look, its hash, whether it's a
	// television and its lamplight as written: its gouraud table's corners), the televisions' tables
	struct
	{
		unsigned short face;
		unsigned char dry, tv;
		unsigned int seed;
		jo_color base[4];
	} life[2 * YORK_SECTORS][LIFE_MAX];
	unsigned char life_count[2 * YORK_SECTORS];
	unsigned short tv_gouraud;
	// The hanging signs: where each hangs, its board's corners now, its gouraud table (+ its index)
	york_sign signs[YORK_SIGNS_MAX];
	int sign_count;
	jo_pos3D_fixed sign_points[4 * YORK_SIGNS_MAX];
	jo_3d_polygon sign_polygons[YORK_SIGNS_MAX];
	jo_3d_polygon_attribute sign_attributes[YORK_SIGNS_MAX];
	jo_3d_mesh sign_mesh;
	unsigned short sign_gouraud;
	jo_color cloud_colours[255]; // the clouds' palette as loaded (CLOUD_COLOURS: faded from them)
	// Each look's attribute, copied onto a face as it changes: textured, flat (its colour set on
	// the face), the outline
	jo_3d_polygon_attribute textured[YORK_TEXTURES], holed[YORK_FRONTS];
	bool has_texture[YORK_TEXTURES], has_holed[YORK_FRONTS];
	jo_3d_polygon_attribute flat, outline, line; // (line: a wire's)
	// The puddles: each frame's look (half see-through, drawn just after its tile), and their faces
	jo_3d_polygon_attribute puddle_frames[YORK_PUDDLE_FRAMES];
	bool has_puddle_frames;
	puddle_face puddles[PUDDLES_MAX];
	int puddle_count;
	int puddle_grown; // how far grown their corners were last written (-1: not yet)
	// Every sector's faces, near and far (the second and third blocks, all of them the town's)
	face_set near_set, far_set;
} york_memory;

static york_memory *memory = JO_NULL;
static void *faces_block = JO_NULL, *far_block = JO_NULL;
static int faces_block_bytes = 0; // (the debug readout's: york_draw_memory, both blocks)
static int first_sprite = -1; // VDP1's sprites before the textures: given back from it (-1: none)
static int glyph_first = -1;  // the block letters' sprites (add_glyphs), -1: drawn from rectangles
static int add_glyphs(void);
static unsigned int vram_before = 0; // (the debug readout's: VDP1's texture memory free before the town took any)

/*
 * Where the town lies on the disc, for the title card: its textures' bytes, the first one's first
 * to the last one's last ("0X00123800-0X0014A7FF", the disc's own addresses: a sector's 2048
 * bytes from FAD 150 on). jo's internals (jo_engine/internal/fs.h: a file's place, read from the
 * directory jo keeps, without reading the file), not its API, so declared here
 */
int __jo_fs_get_file_id(const char *const filename);
void *__jo_fs_open(const int file_id);
void __jo_fs_close(void *handle);
int __jo_fs_get_file_size(void *handle);
unsigned int __jo_fs_get_fad(void *handle);
static char disc_range[24];
static int sky_key = -1; // the sky as last sent (york_draw_sky), -1: none since coming in

// --- Building the town

static void set_sort(jo_3d_polygon_attribute *a, int sort);

// A polygon's command and look: flat colour or a line, both faces drawn (kept_draw.c's)
static void set_attribute(jo_3d_polygon_attribute *a, unsigned int command, jo_color colour)
{
	a->plane = JO_3D_DUAL_PLANE;
	a->texture_id = JO_3D_NO_TEXTURE;
	a->gouraud_table = 0;
	a->sort = JO_3D_SORT_CENTER | ((command >> 16) & 0x1c) | JO_3D_NO_OPTION;
	a->draw_mode = (JO_VDP1_COLOR_MODE_RGB | JO_VDP1_NO_GOURAUD) | ((command >> 24) & 0xc0);
	a->direction = command & 0x3f;
	a->color = colour;
}

// A textured one: jo's setter works on a mesh, so one pointed at this one attribute (level.c's)
static void set_texture(jo_3d_polygon_attribute *a, int texture_id)
{
	jo_3d_mesh setter;

	jo_memset(&setter, 0, sizeof(setter));
	setter.data.attributes = a;
	setter.data.polygon_count = 1;
	JO_ZERO(a->sort);
	JO_ZERO(a->draw_mode);
	JO_ZERO(a->gouraud_table);
	a->plane = JO_3D_DUAL_PLANE;
	jo_3d_set_mesh_polygon_texture(&setter, texture_id, 0);
}

static void set_polygon(jo_3d_polygon *p, int a, int b, int c, int d)
{
	p->normal.x = JO_FIXED_0;
	p->normal.y = JO_FIXED_0;
	p->normal.z = JO_FIXED_1;
	p->vertices[0] = (unsigned short)a;
	p->vertices[1] = (unsigned short)b;
	p->vertices[2] = (unsigned short)c;
	p->vertices[3] = (unsigned short)d;
}

static void set_point(jo_pos3D_fixed *p, int x, int y, int z)
{
	p->x = jo_int2fixed(x);
	p->y = jo_int2fixed(y);
	p->z = jo_int2fixed(z);
}

static void set_mesh(jo_3d_mesh *m, jo_pos3D_fixed *points, jo_3d_polygon *polygons, jo_3d_polygon_attribute *attributes)
{
	jo_memset(m, 0, sizeof(*m));
	m->data.points = points;
	m->data.polygons = polygons;
	m->data.attributes = attributes;
}

// Wholly under the ground: none of it over z 0, and some of it under
static bool under_ground(const york_quad *q)
{
	int top = q->z[0], low = q->z[0];

	for (int k = 1; k < 4; ++k)
	{
		top = q->z[k] > top ? q->z[k] : top;
		low = q->z[k] < low ? q->z[k] : low;
	}
	return top <= 0 && low < 0;
}

static int group_of(const york_quad *q)
{
	return q->look == YORK_LOOK_WATER					? GROUP_WATER
		   : q->floor									? (under_ground(q) ? GROUP_UNDER_FLOOR : GROUP_FLOOR)
		   : q->detail == YORK_DETAIL_NEAR			? GROUP_NEAR
		   : q->detail == YORK_DETAIL_SKYLINE		? GROUP_SKYLINE
		   : q->facing != YORK_FACING_NONE	? GROUP_FACING + q->facing - YORK_FACING_PX
		   : under_ground(q)							? GROUP_UNDER
												: GROUP_REST;
}

/*
 * A face's gouraud table: its tint, and each corner's darkness. VDP1 adds each corner's to the
 * face's own colour, 16 nothing; only ever taken down (over 16, a channel would wrap round to dark).
 * The darkness taken off each channel as bright as it is in the face's colour (its look's, tinted),
 * the brightest by all of it: a colour darkens as itself. (The same off each, a brick's green and
 * blue went first, and in the dark it was a pure deep red: the user, 2026-12-09, "The whole colour
 * pallet needs to be adjusted to be more realistic".) Blue a third less (the night's)
 */
static void write_gouraud(jo_color *table, const york_quad *q)
{
	const unsigned char *tint = york_tints[q->tint < YORK_TINTS ? q->tint : YORK_TINT_NONE];
	const unsigned int rgb = york_look_colour[q->look < YORK_LOOKS ? q->look : YORK_LOOK_COBBLES];
	int c[3], top = 1;

	for (int i = 0; i < 3; ++i)
	{
		// (of 31, as VDP1's)
		c[i] = (int)((rgb >> (16 - 8 * i)) & 0xFFu) / 8 - tint[i];
		c[i] = c[i] < 1 ? 1 : c[i];
		top = c[i] > top ? c[i] : top;
	}
	for (int k = 0; k < 4; ++k)
	{
		const int dark = q->dark[k];
		const int dr = (dark * c[0] + top / 2) / top, dg = (dark * c[1] + top / 2) / top;
		const int db = (dark * c[2] + top / 2) / top;
		int r = 16 - tint[0] - dr, g = 16 - tint[1] - dg, b = 16 - tint[2] - (db - db / 3);

		r = r < 0 ? 0 : r;
		g = g < 0 ? 0 : g;
		b = b < 0 ? 0 : b;
		table[k] = JO_COLOR_SATURN_RGB(r, g, b);
	}
}

/*
 * Built going in, never a frame's work: compiled for size, down to york_draw_release (the program
 * is near its limit)
 */
#ifdef __GNUC__
#pragma GCC push_options
#pragma GCC optimize("Os")
#endif

// Grown to take in a face's corners
static void grow(short *low, short *high, const york_quad *q)
{
	for (int k = 0; k < 4; ++k)
	{
		const short corner[3] = {q->x[k], q->y[k], q->z[k]};

		for (int a = 0; a < 3; ++a)
		{
			low[a] = corner[a] < low[a] ? corner[a] : low[a];
			high[a] = corner[a] > high[a] ? corner[a] : high[a];
		}
	}
}

static void empty_box(short *low, short *high)
{
	for (int a = 0; a < 3; ++a)
	{
		low[a] = 32767;
		high[a] = -32768;
	}
}

// Whether a corner of the near faces is a puddle's (its own: never shared, it moves as it grows)
static bool puddle_corner(int point)
{
	for (int i = 0; i < memory->puddle_count; ++i)
		if ((unsigned int)(point - memory->puddles[i].point) < 4u)
			return true;
	return false;
}

/*
 * A sector's faces (quads, n of them) into a set, from its face at[0], corner at[1] and part at[2]
 * on (each moved on past them): by group, each group's by part, each part's by rank, each corner
 * shared within its part (but a puddle's: its own four, grown as it rains: step_puddles). A
 * picture on the face before it (YORK_ON_PREVIOUS) in that face's part, so just after it still.
 * tag, list: room for n (each face's group and part; a part's faces)
 */
static void build_sector(sector_draw *d, const face_set *set, const york_quad *quads, int n, int at[3],
						 unsigned char *tag, unsigned short *list)
{
	const int first = at[0];
	int face = first, point = at[1], chunk = at[2];

	d->set = set;
	d->key = 0; // (0: never written. A written key has its top bit set)
	// Its gouraud tables (VDP1's sprites: given back with the textures)
	d->gouraud = n > 0 ? jo_3d_add_gouraud_tables(JO_NULL, (unsigned int)n) : 0;
	for (int i = 0; i < n; ++i)
		tag[i] = (unsigned char)(group_of(&quads[i]) * CHUNKS_MAX);
	for (int g = 0; g < GROUPS; ++g)
	{
		const int start = face, start_point = point;
		int axis, extent, parts;

		empty_box(d->low[g], d->high[g]);
		for (int i = 0; i < n; ++i)
			if (tag[i] == g * CHUNKS_MAX)
				grow(d->low[g], d->high[g], &quads[i]);
		axis = d->high[g][1] - d->low[g][1] > d->high[g][0] - d->low[g][0] ? 1 : 0;
		extent = d->high[g][axis] - d->low[g][axis] + 1;
		parts = extent < 1 ? 0 : extent < 2 * CHUNK_LENGTH ? 1 : extent / CHUNK_LENGTH;
		parts = parts > CHUNKS_MAX ? CHUNKS_MAX : parts;
		for (int i = 0; i < n; ++i)
			if (tag[i] == g * CHUNKS_MAX)
			{
				const short *c = axis ? quads[i].y : quads[i].x;
				const int part = YORK_ON_PREVIOUS(quads[i].look) && i > 0
									 ? tag[i - 1] % CHUNKS_MAX
									 : ((c[0] + c[2]) / 2 - d->low[g][axis]) * parts / extent;

				tag[i] = (unsigned char)(g * CHUNKS_MAX + part);
			}
		d->first[g] = (unsigned short)start;
		d->chunk[g] = (unsigned short)chunk;
		for (int p = 0; p < parts; ++p)
		{
			town_chunk *c = &set->chunks[chunk];
			const int part_face = face, part_point = point;
			int listed = 0;

			for (int i = 0; i < n; ++i)
				if (tag[i] == g * CHUNKS_MAX + p)
					list[listed++] = (unsigned short)i;
			empty_box(c->low, c->high);
			for (int r = 0; r < YORK_RANKS; ++r)
				for (int l = 0; l < listed; ++l)
				{
					const york_quad *q = &quads[list[l]];
					int v[4];

					if (q->rank != r)
						continue;
					grow(c->low, c->high, q);
					for (int k = 0; k < 4; ++k)
					{
						jo_pos3D_fixed corner;
						int j = q->look == YORK_LOOK_PUDDLE ? point : part_point;

						set_point(&corner, q->x[k], q->y[k], q->z[k]);
						while (j < point && (set->points[j].x != corner.x || set->points[j].y != corner.y ||
											 set->points[j].z != corner.z ||
											 (set == &memory->near_set && puddle_corner(j))))
							++j;
						if (j == point)
							set->points[point++] = corner;
						v[k] = j - start_point;
					}
					set_polygon(&set->polygons[face], v[0], v[1], v[2], v[3]);
					set->looks[face] = q->look;
					set->ranks[face] = (unsigned char)(q->rank | (q->one_sided ? ONE_SIDED : 0));
					if (q->look == YORK_LOOK_PUDDLE && memory->puddle_count < PUDDLES_MAX)
					{
						puddle_face *pf = &memory->puddles[memory->puddle_count++];

						pf->face = (unsigned short)face;
						pf->point = (unsigned short)(start_point + v[0]);
						for (int k = 0; k < 4; ++k)
						{
							pf->x[k] = q->x[k];
							pf->y[k] = q->y[k];
							pf->z[k] = q->z[k];
						}
					}
					if (d->gouraud != 0)
						write_gouraud((jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(d->gouraud + face - first))), q);
					++face;
				}
			if (face == part_face)
				continue; // (none in it)
			c->first = (unsigned short)(part_face - start);
			c->count = (unsigned short)(face - part_face);
			c->shown = 0;
			c->point_first = (unsigned short)(part_point - start_point);
			c->point_end = (unsigned short)(point - start_point);
			++chunk;
		}
		d->chunks[g] = (unsigned char)(chunk - d->chunk[g]);
		set_mesh(&d->mesh[g], &set->points[start_point], &set->polygons[start], &set->attributes[start]);
		d->mesh[g].data.point_count = (unsigned short)(point - start_point);
		d->mesh[g].data.polygon_count = (unsigned short)(face - start);
	}
	at[0] = face;
	at[1] = point;
	at[2] = chunk;
}

/*
 * A block of faces' room: their corners (4 each at most: shared, fewer), polygons and looks, the
 * groups' parts (JO_NULL: no room)
 */
static void *set_alloc(face_set *set, int faces)
{
	const int parts = YORK_SECTORS * GROUPS * CHUNKS_MAX;
	const int bytes = faces * (int)(4 * sizeof(jo_pos3D_fixed) + sizeof(jo_3d_polygon) + sizeof(jo_3d_polygon_attribute) + 2) +
					  parts * (int)sizeof(town_chunk);
	unsigned char *block = (unsigned char *)jo_malloc((unsigned int)bytes);

	if (block == JO_NULL)
		return JO_NULL;
	faces_block_bytes += bytes;
	set->points = (jo_pos3D_fixed *)block;
	set->polygons = (jo_3d_polygon *)(set->points + 4 * faces);
	set->attributes = (jo_3d_polygon_attribute *)(set->polygons + faces);
	set->chunks = (town_chunk *)(set->attributes + faces);
	set->looks = (unsigned char *)(set->chunks + parts);
	set->ranks = set->looks + faces;
	return block;
}

// The men's faces (game/figure.h), the same corners for each of them; each its own corners and looks.
// figure_points' corners are jo's points: three ints each (x BOXMAN_SUB, scaled once there)
typedef char points_are_jo_points[sizeof(boxman_point) == sizeof(jo_pos3D_fixed) ? 1 : -1];

static void build_men(void)
{
	for (int s = 0; s < FIGURE_STYLES; ++s)
	{
		const int count = figure_faces(s, memory->man_faces[s], (boxman_point *)memory->men[0].points);

		memory->man_face_count[s] = (short)count;
		for (int i = 0; i < count; ++i)
		{
			const figure_face *f = &memory->man_faces[s][i];

			set_polygon(&memory->man_polygons[s][i], f->corner[0], f->corner[1], f->corner[2], f->corner[3]);
			for (int h = 0; h < 2; ++h)
				if (s == 0 && f->tex == FIGURE_TEX_FACE_AT(2, h))
					memory->eyes[h] = (short)i;
		}
	}
	figure_far_faces(memory->man_far_faces, (boxman_point *)memory->men[0].points);
	for (int i = 0; i < FIGURE_FAR_FACES; ++i)
	{
		const unsigned char *c = memory->man_far_faces[i].corner;

		set_polygon(&memory->man_far_polygons[i], c[0], c[1], c[2], c[3]);
	}
	for (int m = 0; m < YORK_PEOPLE; ++m)
	{
		man_draw *d = &memory->men[m];

		set_mesh(&d->mesh, d->points, memory->man_polygons[0], d->attributes);
		d->mesh.data.point_count = FIGURE_POINTS;
		d->mesh.data.polygon_count = (unsigned int)memory->man_face_count[0];
		set_mesh(&d->far_mesh, d->points, memory->man_far_polygons, d->far_attributes);
		d->far_mesh.data.point_count = FIGURE_FAR_POINTS;
		d->far_mesh.data.polygon_count = FIGURE_FAR_FACES;
		d->who = JO_NULL;
		d->build = &figure_plain;
		d->key = 0;
		d->blinking = false;
	}
}

static void hex_into(char *out, unsigned int v)
{
	out[0] = '0';
	out[1] = 'X';
	for (int k = 0; k < 8; ++k)
		out[2 + k] = "0123456789ABCDEF"[(v >> (28 - 4 * k)) & 15u];
}

static void find_disc_range(void)
{
	unsigned int first = 0xFFFFFFFFu, last = 0;

	for (int t = 0; t < YORK_ATLAS_FILES; ++t)
	{
		void *file = __jo_fs_open(__jo_fs_get_file_id(york_atlas_files[t]));

		if (file == JO_NULL)
			continue;
		{
			const unsigned int at = (__jo_fs_get_fad(file) - 150) * 2048u;
			const unsigned int end = at + (unsigned int)__jo_fs_get_file_size(file) - 1;

			first = at < first ? at : first;
			last = end > last ? end : last;
		}
		__jo_fs_close(file);
	}
	disc_range[0] = '\0';
	if (last == 0)
		return; // (none on the disc: no line)
	hex_into(disc_range, first);
	disc_range[10] = '-';
	hex_into(disc_range + 11, last);
	disc_range[21] = '\0';
}

// The phone box's prompt, on the text layer (it keeps it: cleared when you go from its door)
#define PHONE_PROMPT "A  PHONE: LEAVE YORK"
#define PHONE_CLEAR "                    "
#define PHONE_COLUMN 10
#define PHONE_ROW 25
static bool phone_prompted = false;

/*
 * The rain's low cloud (york_draw_sky): a picture of it (cd/YK_SKY.TGA, tools/make_york.py's),
 * CLOUD_WIDE pixels round (it wraps: the layer's 512) and CLOUD_HIGH up from the horizon, on VDP2's
 * NBG3 (its own palette; under the sprites, over the back screen's sky: jo's priorities). Nothing
 * for VDP1 or the CPUs to draw: each frame only where it's scrolled to, its window (only its band
 * over the horizon: the layer repeats down the screen), and through the load-in its colours faded
 * up with the sky's
 */
#define CLOUD_WIDE 512
#define CLOUD_HIGH 96
#define CLOUD_COLOURS 255
// Its scroll: the screen's pixels for an ANGLE of turn (the on-foot camera's focal length, 208
// pixels a radian: 10430 ANGLE), x256 000; and the wind's drift (x256 a step: a pixel in ~4 seconds)
#define CLOUD_TURN_X256000 5106
#define CLOUD_DRIFT_X256 2
jo_palette *my_tga_palette_handling(void); // (main.c's)
jo_palette *scene_palette(void); // (main.c's: the kept state's pool's too, never shown with them)
static bool clouds_loaded = false;
static int cloud_fade = -1, cloud_last_yaw = 0, cloud_x256 = 0, cloud_steps = -1;

static jo_palette *cloud_palette_handling(void)
{
	return scene_palette();
}

static void load_clouds(void)
{
	jo_img_8bits img;

	clouds_loaded = false;
	if (scene_palette()->data == JO_NULL)
		return;
	img.data = JO_NULL;
	jo_set_tga_palette_handling(cloud_palette_handling);
	jo_tga_8bits_loader(&img, JO_ROOT_DIR, "YK_SKY.TGA", 0);
	jo_set_tga_palette_handling(my_tga_palette_handling);
	if (img.data == JO_NULL)
		return;
	if (img.width == CLOUD_HIGH && img.height == CLOUD_WIDE) // (stored turned: jo's NBG3 takes it so)
	{
		for (int i = 0; i < CLOUD_COLOURS; ++i)
			memory->cloud_colours[i] = scene_palette()->data[i];
		jo_vdp2_set_nbg3_8bits_image(&img, scene_palette()->id, false, false);
		clouds_loaded = true;
	}
	jo_free_img(&img);
	cloud_fade = -1;
	cloud_steps = -1;
}

/*
 * The people's pictures (tools/make_folk.py, cd/YK_FOLK.BIN): each look's in turn, in the order of
 * figure.h's FIGURE_TEX_... from its first, then the row with their eyes shut (its two halves).
 * Painted in their colours at FOLK_REFERENCE / 256 of them: VDP1's gouraud takes each face from
 * there up into the light or down into the dark by as much as a flat face's (its table each
 * corner's light less that), within the 15 either way it can
 */
// (a man's key: his looks as last written, wet << 16 | phase << 12 | k: man_phase reads it)
#define man_phase(d) ((int)(((d)->key >> 12) & 0xFu))
#define FOLK_FILE "YK_FOLK.BIN"
#define FOLK_SLOTS (FIGURE_TEX_SLOTS - 1)
#define FOLK_BLINK FOLK_SLOTS
#define FOLK_PER_LOOK (FOLK_SLOTS + 2)
#define FOLK_REFERENCE 160

/*
 * Textures of 14 colours or fewer, from a file of them (tools/make_york.py's write_four_bits): 4 bits
 * a texel, each with its colour lookup table (jo_sprite_add_4bits_lut: drawn as an RGB texture is,
 * its gouraud too, in a quarter of VDP1's memory). Read once, each a sprite in the file's order: the
 * first's id, or -1 if the file's not there, isn't count long or they didn't all fit
 */
static int add_four_bit_set(const char *file, int count)
{
	int length = 0, first = -1, at = 4;
	unsigned char *data = (unsigned char *)jo_fs_read_file(file, &length);

	if (data == JO_NULL)
		return -1;
	if (length >= 4 && (data[0] << 8 | data[1]) == count)
		for (int i = 0; i < count; ++i)
		{
			const int width = data[at] << 8 | data[at + 1], height = data[at + 2] << 8 | data[at + 3];
			const int bytes = 36 + width * height / 2;
			int id;

			if (at + bytes > length)
				break;
			id = jo_sprite_add_4bits_lut(data + at + 36, (unsigned short)width, (unsigned short)height,
										 (const jo_color *)(void *)(data + at + 4));
			if (id < 0)
				break;
			if (i == 0)
				first = id;
			at += bytes;
			if (i == count - 1)
			{
				jo_free(data);
				return first;
			}
		}
	jo_free(data);
	return -1;
}

bool york_draw_take(void)
{
	int total = 0, far_total = 0, start[YORK_SECTORS + 1], far_count[YORK_SECTORS], at[3] = {0, 0, 0};
	york_quad *quads;
	unsigned short *list;
	unsigned char *tag;

	if (memory != JO_NULL)
		return true;
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		start[s] = total;
		total += york_sector_quads(s, JO_NULL, 0);
	}
	start[YORK_SECTORS] = total;
	memory = (york_memory *)jo_malloc(sizeof(york_memory));
	// (only while building: every sector's faces, a part's list of them, each one's group and part)
	quads = (york_quad *)jo_malloc((unsigned int)total * (sizeof(york_quad) + 3));
	if (memory != JO_NULL)
		jo_memset(memory, 0, sizeof(york_memory));
	faces_block_bytes = 0;
	faces_block = memory != JO_NULL && quads != JO_NULL ? set_alloc(&memory->near_set, total) : JO_NULL;
	if (faces_block == JO_NULL)
	{
		if (quads != JO_NULL)
			jo_free(quads);
		york_draw_release();
		return false;
	}
	list = (unsigned short *)(quads + total);
	tag = (unsigned char *)(list + total);
	memory->puddle_grown = -1;
	memory->share = SLAVE_SHARE;
	memory->folk = -1;
	first_sprite = jo_sprite_count(); // (the sectors' gouraud tables, then the textures)
	vram_before = jo_sprite_free_memory();
	// Each sector near, then its far copy (in place: the same faces, lighter)
	for (int s = 0; s < YORK_SECTORS; ++s)
	{
		const int n = start[s + 1] - start[s];

		york_sector_quads(s, quads + start[s], n);
		build_sector(&memory->sectors[s], &memory->near_set, quads + start[s], n, at, tag, list);
		far_count[s] = york_far_quads(quads + start[s], n);
		far_total += far_count[s];
	}
	far_block = set_alloc(&memory->far_set, far_total);
	at[0] = at[1] = at[2] = 0;
	for (int s = 0; s < YORK_SECTORS && far_block != JO_NULL; ++s)
		build_sector(&memory->sectors[YORK_SECTORS + s], &memory->far_set, quads + start[s], far_count[s], at, tag,
					 list);
	jo_free(quads);
	if (far_block == JO_NULL)
	{
		york_draw_release();
		return false;
	}
	build_men();
	find_disc_range();
	// The rain: a line a drop (its quad the two points, then the same two back: kept_draw.c's)
	for (int i = 0; i < YORK_DROPS; ++i)
	{
		set_polygon(&memory->rain_polygons[i], 2 * i, 2 * i + 1, 2 * i + 1, 2 * i);
		set_attribute(&memory->rain_attributes[i], JO_VDP1_LINE, RAIN_COLOUR);
	}
	set_mesh(&memory->rain_mesh, memory->rain_points, memory->rain_polygons, memory->rain_attributes);
	for (int i = 0; i < YORK_SCRAPS; ++i)
		set_polygon(&memory->litter_polygons[i], 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3);
	set_mesh(&memory->litter_mesh, memory->litter_points, memory->litter_polygons, memory->litter_attributes);
	for (int i = 0; i < YORK_CARS_MAX * YORK_CAR_FACES; ++i)
		set_polygon(&memory->car_polygons[i], 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3);
	set_mesh(&memory->car_mesh, memory->car_points, memory->car_polygons, memory->car_attributes);
	// The lamps' light: the streaks and shadows, the halos
	memory->lamp_count = york_lamps(memory->lamps, YORK_LAMPS_MAX);
	for (int i = 0; i < GROUND_FACES; ++i)
		set_polygon(&memory->ground_polygons[i], 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3);
	set_mesh(&memory->ground_mesh, memory->ground_points, memory->ground_polygons, memory->ground_attributes);
	for (int i = 0; i < HALO_FACES; ++i)
		set_polygon(&memory->halo_polygons[i], 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3);
	set_mesh(&memory->halo_mesh, memory->halo_points, memory->halo_polygons, memory->halo_attributes);
	set_attribute(&memory->streak, JO_VDP1_POLYGON, JO_COLOR_White);
	memory->streak.draw_mode |= JO_VDP1_COLOR_CALC_HALF_TRANSPARENT;
	for (int i = 0; i < SPLASH_STROKES; ++i)
	{
		set_polygon(&memory->splash_polygons[i], 2 * i, 2 * i + 1, 2 * i + 1, 2 * i);
		set_attribute(&memory->splash_attributes[i], JO_VDP1_LINE, RAIN_LIT);
	}
	set_mesh(&memory->splash_mesh, memory->splash_points, memory->splash_polygons, memory->splash_attributes);
	memory->splash_age = -1;
	memory->last_stride = -1;
	// The looks
	set_attribute(&memory->flat, JO_VDP1_POLYGON, JO_COLOR_Black);
	set_attribute(&memory->outline, JO_VDP1_POLYLINE, OUTLINE_COLOUR);
	set_attribute(&memory->line, JO_VDP1_LINE, JO_COLOR_Black);
	{
		// The two pictures, each cut into its textures (a sprite each, in a row: the first's id on), and
		// the 4-bit ones (the same, from their own file)
		const int first[YORK_ATLAS_FILES] = {
			jo_sprite_add_tga_tileset(JO_ROOT_DIR, york_atlas_files[0], JO_COLOR_Transparent, york_atlas_solid,
									  YORK_ATLAS_SOLID_TILES),
			jo_sprite_add_tga_tileset(JO_ROOT_DIR, york_atlas_files[1], JO_COLOR_Transparent, york_atlas_alpha,
									  YORK_ATLAS_ALPHA_TILES),
			add_four_bit_set(york_atlas_files[YORK_ATLAS_FOUR_BITS], YORK_ATLAS_FOUR_BIT_TEXTURES)};

		memory->has_puddle_frames = true;
		for (int t = 0; t < YORK_ATLAS_TEXTURES; ++t)
		{
			const int picture = york_atlas_tile[t][0];
			const int id = first[picture] < 0 ? -1 : first[picture] + york_atlas_tile[t][1];
			const int frame = t == YORK_LOOK_PUDDLE						? 0
							  : t >= YORK_TEXTURES + YORK_FRONTS ? t - (YORK_TEXTURES + YORK_FRONTS) + 1
																	 : -1;

			// The puddle's frames: half see-through, drawn just after its tile, cut up near you
			if (frame >= 0 && frame < YORK_PUDDLE_FRAMES)
			{
				memory->has_puddle_frames = memory->has_puddle_frames && id >= 0;
				if (id >= 0)
				{
					jo_3d_polygon_attribute *a = &memory->puddle_frames[frame];

					set_texture(a, id);
					a->draw_mode |= JO_VDP1_COLOR_CALC_HALF_TRANSPARENT;
					set_sort(a, JO_3D_SORT_PREVIOUS);
					jo_3d_set_texture_subdivision_near_only(id);
				}
				if (frame > 0)
					continue;
			}
			// (not on the disc: that look's flat colour)
			if (t >= YORK_TEXTURES)
			{
				memory->has_holed[t - YORK_TEXTURES] = id >= 0;
				if (id >= 0)
					set_texture(&memory->holed[t - YORK_TEXTURES], id);
				continue;
			}
			memory->has_texture[t] = id >= 0;
			if (id < 0)
				continue;
			set_texture(&memory->textured[t], id);
			// The floors cross the camera's near plane under its feet: drawn there in parts, each
			// its piece of the texture, not the whole of it squeezed into what's left (jo's 3d.h)
			if (t == YORK_LOOK_COBBLES || t == YORK_LOOK_STAITH || t == YORK_LOOK_PAVE || t == YORK_LOOK_PUDDLE ||
				(t >= YORK_LOOK_ROAD && t <= YORK_LOOK_GIVE_WAY))
				jo_3d_set_texture_subdivision_near_only(id);
		}
		// The people's: each look's faces, ears, hair and clothes (4 bits each, their own colours)
		memory->folk = add_four_bit_set(FOLK_FILE, FIGHT_LOOKS * FOLK_PER_LOOK);
		// The halo half see-through, the shadow not (no face's: the lamps' light's own, the people's)
		memory->has_halo = memory->has_texture[YORK_LOOK_GLOW];
		memory->has_shadow = memory->has_texture[YORK_LOOK_SHADOW];
		memory->halo = memory->textured[YORK_LOOK_GLOW];
		memory->shadow = memory->textured[YORK_LOOK_SHADOW];
		memory->halo.draw_mode |= JO_VDP1_COLOR_CALC_HALF_TRANSPARENT;
		// (opaque: its own pixels thinning out. Half see-through, black over the dark wet stones was
		// all but lost: film york_street, 2026-12-10)
	}
	// The men's gouraud tables, a set each (their colours are theirs): VDP1's sprites, given back
	// with the textures. Out of room, a man's drawn a light a face
	for (int m = 0; m < YORK_PEOPLE; ++m)
	{
		memory->men[m].gouraud = jo_3d_add_gouraud_tables(JO_NULL, FIGURE_MOST_FACES);
		memory->men[m].far_gouraud = jo_3d_add_gouraud_tables(JO_NULL, FIGURE_FAR_FACES);
	}
	memory->litter_gouraud = jo_3d_add_gouraud_tables(JO_NULL, YORK_SCRAPS);
	memory->car_gouraud = jo_3d_add_gouraud_tables(JO_NULL, YORK_CARS_MAX * YORK_CAR_FACES);
	memory->tv_gouraud = jo_3d_add_gouraud_tables(JO_NULL, TV_TABLES);
	glyph_first = add_glyphs();
	// The hanging signs, each lit where it hangs (as it hangs still: it swings a little)
	memory->sign_count = york_signs(memory->signs, YORK_SIGNS_MAX);
	memory->sign_gouraud = jo_3d_add_gouraud_tables(JO_NULL, memory->sign_count);
	for (int i = 0; i < memory->sign_count; ++i)
	{
		const york_sign *g = &memory->signs[i];
		york_quad q;

		set_polygon(&memory->sign_polygons[i], 4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3);
		jo_memset(&q, 0, sizeof(q));
		q.look = g->look;
		q.tint = YORK_TINT_NONE;
		q.dark[0] = (unsigned char)york_dark_at(g->x0, g->y0, g->top);
		q.dark[1] = (unsigned char)york_dark_at(g->x1, g->y1, g->top);
		q.dark[2] = (unsigned char)york_dark_at(g->x1, g->y1, g->top - g->high);
		q.dark[3] = (unsigned char)york_dark_at(g->x0, g->y0, g->top - g->high);
		if (memory->sign_gouraud != 0)
			write_gouraud((jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(memory->sign_gouraud + i))), &q);
	}
	set_mesh(&memory->sign_mesh, memory->sign_points, memory->sign_polygons, memory->sign_attributes);
	load_clouds();
	return true;
}

void york_draw_release(void)
{
	if (first_sprite >= 0)
		jo_sprite_free_from(first_sprite); // (the textures, and their parts' tiles after them)
	first_sprite = -1;
	glyph_first = -1;
	if (faces_block != JO_NULL)
		jo_free(faces_block);
	if (far_block != JO_NULL)
		jo_free(far_block);
	faces_block = JO_NULL;
	far_block = JO_NULL;
	sky_key = -1; // (sent again coming back: main.c puts the back colour back on leaving)
	clouds_loaded = false;
	if (phone_prompted)
		jo_printf(PHONE_COLUMN, PHONE_ROW, "%s", PHONE_CLEAR);
	phone_prompted = false;
	if (memory != JO_NULL)
		jo_free(memory);
	memory = JO_NULL;
}
#ifdef __GNUC__
#pragma GCC pop_options
#endif

// --- Looks

// A colour (0xRRGGBB) at k / 256 of its brightness
static jo_color rgb_at(unsigned int rgb, int k)
{
	const unsigned int r = ((rgb >> 16) & 0xFFu) * (unsigned int)k >> 8;
	const unsigned int g = ((rgb >> 8) & 0xFFu) * (unsigned int)k >> 8;
	const unsigned int b = (rgb & 0xFFu) * (unsigned int)k >> 8;

	return JO_COLOR_RGB(r, g, b);
}

// A colour (0xRRGGBB) k / 256 of the way from the dusk's haze to it: further off, the town fades
// into the dark blue of the evening, not to black (the sky's behind it: york_draw_sky)
#define HAZE 0x2C2C3C
static jo_color haze_at(unsigned int rgb, int k)
{
	unsigned int c = 0;

	for (int shift = 0; shift <= 16; shift += 8)
	{
		const int a = (int)((rgb >> shift) & 0xFFu), b = (int)((HAZE >> shift) & 0xFFu);

		c |= (unsigned int)(b + ASR((a - b) * k, 8)) << shift;
	}
	return JO_COLOR_RGB(c >> 16, (c >> 8) & 0xFFu, c & 0xFFu);
}

// The dusk: how much of its own colour a sector this far from Jamie's keeps (of 256). The street's
// lamps are near you. (With the fog, all of it: the fog fades each corner by its depth)
static int dim_for(int distance)
{
	const int k = 256 - (distance - 1) * 26;

#if YORK_FOG
	(void)k;
	return 256;
#else
	return distance <= 1 ? 256 : k < 40 ? 40 : k;
#endif
}

#if YORK_FOG
/*
 * The fog (jo's: jo_3d_set_fog): into the haze's colour (the sky's at the horizon) from FOG_START
 * on, smoothly, as dim_for's steps did: never all of it, a sixth of a face's own colour kept at
 * FOG_END and past it (the curve's last 216 of 256), so nothing's dropped there either (the sky
 * behind isn't the fog's colour: jo_3d_set_fog_culling off). FOG_POLYGONS faces a frame in it, of
 * both CPUs: past that, jo gives them a grey fog
 */
#define FOG_START 640
#define FOG_END (9 * YORK_SECTOR)
#define FOG_POLYGONS 512
void york_draw_fog(bool on)
{
	static const unsigned short curve[JO_3D_FOG_CURVE_POINTS] = {0,	  2,   9,	20,	 34,  50,  68,	88, 108,
																 128, 148, 166, 182, 196, 207, 214, 216};
	static bool fogging = false;

	if (on && !fogging)
	{
		if (!jo_3d_set_fog(JO_COLOR_RGB((HAZE >> 16) & 0xFF, (HAZE >> 8) & 0xFF, HAZE & 0xFF), jo_int2fixed(FOG_START),
						   jo_int2fixed(FOG_END), FOG_POLYGONS))
			return;
		jo_3d_set_fog_custom_curve(curve);
		jo_3d_set_fog_culling(false);
		fogging = true;
	}
	else if (!on && fogging)
	{
		jo_3d_disable_fog();
		fogging = false;
	}
}
#else
void york_draw_fog(bool on)
{
	(void)on;
}
#endif

// Whether a look's lit: it keeps its colour from the bottom of the street, no light or dark on it
// (the Bar, the walls, the Minster floodlit; the phone box, its own light inside it; a puddle, the sky's glow in it)
static bool lit_look(int look)
{
	return look == YORK_LOOK_FLOODLIT || look == YORK_LOOK_LAMP || look == YORK_LOOK_DOOR ||
		   look == YORK_LOOK_WINDOW_LIT || look == YORK_LOOK_WALLS || look == YORK_LOOK_KIOSK ||
		   look == YORK_LOOK_PUDDLE || look == YORK_LOOK_TAIL || look == YORK_LOOK_HEADLAMP || look == YORK_LOOK_SIGNAL ||
		   look == YORK_LOOK_PUFFIN;
}

static void set_sort(jo_3d_polygon_attribute *a, int sort)
{
	a->sort = (unsigned char)((a->sort & ~JO_3D_SORT_MASK) | sort);
}

/*
 * A face in a look at the load-in's step for it (YORK_LOOK_OUTLINE ...), this far off, of its
 * rank; its gouraud table (0: none). Near you a front's low down is its holed picture, its window
 * set back behind it. A see-through picture (a bicycle, a puddle) its picture from any distance,
 * never its flat colour (that'd be the whole of its face): its outline till it's textured
 */
static void face_look(jo_3d_polygon_attribute *a, int look, int phase, int distance, int rank, unsigned short table)
{
	bool line = false;

	if (phase == YORK_LOOK_OUTLINE || (phase == YORK_LOOK_FLAT && YORK_SEE_THROUGH(look)))
	{
		*a = memory->outline;
		return;
	}
	if (YORK_SEE_THROUGH(look))
		distance = 0;
	if (phase == YORK_LOOK_TEXTURED && YORK_IS_FRONT(look) && distance == 0 && rank <= HOLED_RANK &&
		memory->has_holed[(look - YORK_LOOK_BRICK) % YORK_FRONTS])
		*a = memory->holed[(look - YORK_LOOK_BRICK) % YORK_FRONTS];
	else if (phase == YORK_LOOK_TEXTURED && look < YORK_TEXTURES && memory->has_texture[look] &&
			 distance <= TEXTURED_SECTORS)
		*a = memory->textured[look];
	else
	{
		// (railings far off: a line along their top, as a wire is)
		line = look == YORK_LOOK_WIRE || look == YORK_LOOK_RAIL;
		*a = line ? memory->line : memory->flat;
		a->color = haze_at(york_look_colour[look], lit_look(look) ? 256 : dim_for(distance));
	}
	/*
	 * A picture on the face before it (a drain, a stall riser's weeds, a door): sorted with it, drawn
	 * just after it. The street's furniture, its signs and its railings by their nearest corner: they
	 * stand out in front of the walls. A window's glass and reveals by their farthest: behind its
	 * front, seen through it
	 */
	if (YORK_ON_PREVIOUS(look))
		set_sort(a, JO_3D_SORT_PREVIOUS);
	// A puddle's water: the stones under it show through (its frames, puddle_frames)
	if (look == YORK_LOOK_PUDDLE && a->texture_id != JO_3D_NO_TEXTURE)
		a->draw_mode |= JO_VDP1_COLOR_CALC_HALF_TRANSPARENT;
	else if (look >= YORK_LOOK_LAMP || look == YORK_LOOK_SIGN_SHIP || look == YORK_LOOK_SIGN_KEY ||
			 look == YORK_LOOK_RAIL || look == YORK_LOOK_BIKE || look == YORK_LOOK_BIN)
		set_sort(a, JO_3D_SORT_MIN);
	else if (look == YORK_LOOK_WINDOW || look == YORK_LOOK_WINDOW_LIT || look == YORK_LOOK_REVEAL)
		set_sort(a, JO_3D_SORT_MAX);
	// Its tint and the lamps' light
	if (table != 0 && !line && !lit_look(look))
	{
		a->gouraud_table = table;
		a->draw_mode |= JO_VDP1_COLOR_CALC_GOURAUD;
	}
}

// The load-in's step for each rank of a sector this far off, and the distance: what its faces'
// looks depend on (0 never: the top bit's set)
static unsigned int sector_key(int load, int distance, unsigned char phases[YORK_RANKS])
{
	unsigned int key = 0x80000000u | (unsigned int)(distance > 15 ? 15 : distance) << 16;

	for (int r = 0; r < YORK_RANKS; ++r)
	{
		phases[r] = (unsigned char)york_look(load, distance, r);
		key |= (unsigned int)phases[r] << (2 * r);
	}
	return key;
}

// --- Drawing the town

/*
 * The groups to draw this frame (memory's draws), in the order listed, each with its depth bias:
 * the slave CPU draws the first slave_count of them (about its share of the faces; the people
 * before them), while the master draws the rest, then the litter and the rain. jo sorts both CPUs'
 * commands together. The slave reads these and the meshes' arrays until slave_draw_end (main.c's
 * draw_york): written before it's handed them, not changed until then (slave_draw.h)
 */
static int draw_count = 0, slave_count = 0;
static int listed_faces = 0, slave_faces = 0; // (the debug readout's: york_draw_counts)

// The slave's job: its share of the list (on the master if no slave pass is on: slave_draw.h's
// "here" calls draw on the CPU running the job. The master's own share doesn't use them: their
// flag is the slave's, set while it runs a job)
static void draw_slave_share(void)
{
	for (int i = 0; i < slave_count; ++i)
	{
		const town_draw *t = &memory->draws[i];

		slave_draw_set_depth_bias_here(t->bias);
		slave_draw_ranges_here(t->mesh, t->first_point, t->end_point, t->ranges, t->range_count);
	}
	slave_draw_set_depth_bias_here(0);
}

// What of a box can be seen: FRUSTUM_OUTSIDE, or which of the planes given it crosses (0: none)
static unsigned int box_planes(const frustum *view, const short *low, const short *high, unsigned int planes)
{
	const frustum_point centre = {(low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2};
	const frustum_point half = {(high[0] - low[0]) / 2 + 1, (high[1] - low[1]) / 2 + 1, (high[2] - low[2]) / 2 + 1};

	return frustum_classify_box(view, centre, half, planes);
}

/*
 * A group of a sector's faces listed, of its parts those that can be seen: on the screen (the
 * frustum's planes: the group's box, then its parts' against the planes it crosses), and a row of
 * houses from in front (the camera on its fronts' side of its box's far edge: its roofs' backs).
 * Everything, without a frustum (the debug camera). Their faces in now as ranges, one where they
 * run on
 */
static void list_group(const sector_draw *d, int g, const frustum *view, int bias)
{
	town_draw *t = &memory->draws[draw_count];
	unsigned int planes = 0;

	if (draw_count >= DRAWS_MAX)
		return;
	if (view != JO_NULL)
	{
		const int facing = g - GROUP_FACING + YORK_FACING_PX;

		if ((facing == YORK_FACING_PX && view->eye.x < d->low[g][0]) ||
			(facing == YORK_FACING_NX && view->eye.x > d->high[g][0]) ||
			(facing == YORK_FACING_PY && view->eye.y < d->low[g][1]) ||
			(facing == YORK_FACING_NY && view->eye.y > d->high[g][1]))
			return;
		planes = box_planes(view, d->low[g], d->high[g], FRUSTUM_SCREEN);
		if (planes == FRUSTUM_OUTSIDE)
			return;
	}
	t->range_count = 0;
	t->faces = 0;
	for (int i = d->chunk[g]; i < d->chunk[g] + d->chunks[g]; ++i)
	{
		const town_chunk *c = &d->set->chunks[i];
		jo_3d_polygon_range *r = &t->ranges[t->range_count > 0 ? t->range_count - 1 : 0];

		if (c->shown == 0 || (planes != 0 && box_planes(view, c->low, c->high, planes) == FRUSTUM_OUTSIDE))
			continue;
		if (t->range_count == 0)
			t->first_point = c->point_first;
		t->end_point = c->point_end;
		t->faces = (unsigned short)(t->faces + c->shown);
		if (t->range_count > 0 && r->first + r->count == c->first)
			r->count = (unsigned short)(r->count + c->shown);
		else
		{
			t->ranges[t->range_count].first = c->first;
			t->ranges[t->range_count].count = c->shown;
			++t->range_count;
		}
	}
	if (t->range_count == 0)
		return;
	t->mesh = &d->mesh[g];
	t->bias = (unsigned short)bias;
	++draw_count;
}

/*
 * A sector's looks brought up to date, and its groups listed that can be seen: the water under
 * the floor, under the rest; its near detail only in the sector you're in; its far copy from
 * FAR_SECTORS off. Out of sight up the street, only its skyline (skyline_only)
 */
static unsigned int life_hash(unsigned int n)
{
	n ^= n >> 15;
	n *= 0x2C1B3C6Du;
	n ^= n >> 12;
	n *= 0x297A2D39u;
	return n ^ (n >> 15);
}

// The gouraud table at a VDP1 address / 8
#define GOURAUD_AT(table) ((jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(table))))

// Sector d's upstairs front f, just written textured (not holed): someone in, one in LIFE_ONE
static void life_found(sector_draw *d, int f)
{
	const int di = (int)(d - memory->sectors), look = d->set->looks[f];
	const int dry = YORK_LOOK_BRICK + (look - YORK_LOOK_BRICK) % YORK_FRONTS;
	const unsigned int seed = life_hash((unsigned int)(di * 4099 + f));
	int n = memory->life_count[di];

	if (n >= LIFE_MAX || seed % LIFE_ONE != 0 || !memory->has_texture[dry] || !memory->has_texture[YORK_LIT(dry)] ||
		d->set->attributes[f].texture_id != memory->textured[look].texture_id)
		return;
	memory->life[di][n].face = (unsigned short)f;
	memory->life[di][n].dry = (unsigned char)dry;
	memory->life[di][n].seed = seed;
	memory->life[di][n].tv = 0;
	if ((seed >> 8) % LIFE_TV == 0 && d->gouraud != 0 && memory->tv_gouraud != 0)
	{
		bool other = false;

		for (int k = 0; k < n; ++k)
			other = other || memory->life[di][k].tv;
		if (!other)
		{
			const jo_color *table = GOURAUD_AT(d->gouraud + f - d->first[0]);

			memory->life[di][n].tv = 1;
			for (int k = 0; k < 4; ++k)
				memory->life[di][n].base[k] = table[k];
		}
	}
	memory->life_count[di] = (unsigned char)(n + 1);
}

/*
 * The signs of life now, in the sectors seen near enough to be textured: each window lit or dark
 * as its time says; each television's light its own lamplight, bluer, flickering (a new flicker
 * every 4 steps: its pictures changing)
 */
static void life_step(int steps, int here, int first, int last)
{
	for (int s = first; s <= last; ++s)
	{
		const int distance = s > here ? s - here : here - s;
		sector_draw *d = &memory->sectors[s]; // (textured: near FAR_SECTORS)

		if (distance > TEXTURED_SECTORS)
			continue;
		for (int i = 0; i < memory->life_count[s]; ++i)
		{
			const unsigned int seed = memory->life[s][i].seed;
			const int dry = memory->life[s][i].dry, period = LIFE_PERIOD + (int)(seed % LIFE_PERIOD);
			jo_3d_polygon_attribute *a = &d->set->attributes[memory->life[s][i].face];
			const bool tv = memory->life[s][i].tv != 0;
			const bool lit = tv || (((steps + (int)((seed >> 12) % (unsigned int)period)) / period) & 1) != 0;

			a->texture_id = memory->textured[lit ? YORK_LIT(dry) : dry].texture_id;
			if (tv)
			{
				const unsigned short table = (unsigned short)(memory->tv_gouraud + s % TV_TABLES);
				const unsigned int n = life_hash(seed + (unsigned int)(steps >> 2));
				const int flick = (int)(n % 5) - 2, cut = (n >> 8) % 7 == 0 ? 2 : 0; // (now and then a brighter picture)
				jo_color *out = GOURAUD_AT(table);

				for (int k = 0; k < 4; ++k)
				{
					const jo_color c = memory->life[s][i].base[k];
					int r = (c & 31) - 2 + flick / 2 + cut, g = ((c >> 5) & 31) - 1 + flick / 2 + cut;
					int b = ((c >> 10) & 31) + 3 + flick + cut;

					r = r < 0 ? 0 : r > 31 ? 31 : r;
					g = g < 0 ? 0 : g > 31 ? 31 : g;
					b = b < 0 ? 0 : b > 31 ? 31 : b;
					out[k] = JO_COLOR_SATURN_RGB(r, g, b);
				}
				a->gouraud_table = table;
			}
		}
	}
}

static void list_sector(int s, int load, int distance, const frustum *view, bool skyline_only)
{
	sector_draw *d = &memory->sectors[distance >= FAR_SECTORS ? YORK_SECTORS + s : s];
	const face_set *set = d->set;
	unsigned char phases[YORK_RANKS];
	const unsigned int key = sector_key(load, distance, phases);
	const bool straight = s >= 2 && s < YORK_SECTORS - 1 && !york_square(s - 2);
	const int floor_bias = straight ? FLOOR_BIAS : OPEN_FLOOR_BIAS;
	const bool above = view != JO_NULL && view->eye.z > 0; // (the camera over the ground: UNDER_BIAS)

	if (key != d->key)
	{
		// Its looks have changed (the load-in, or you've walked into another sector): its faces
		// written again, and how many of each part are in yet (the first ones: by rank)
		d->key = key;
		memory->life_count[d - memory->sectors] = 0;
		for (int g = 0; g < GROUPS; ++g)
			for (int i = d->chunk[g]; i < d->chunk[g] + d->chunks[g]; ++i)
			{
				town_chunk *c = &set->chunks[i];
				int f = d->first[g] + c->first;

				for (c->shown = 0; c->shown < c->count; ++c->shown, ++f)
				{
					const int rank = set->ranks[f] & ~ONE_SIDED, phase = phases[rank];

					if (phase == YORK_LOOK_NONE)
						break;
					face_look(&set->attributes[f], set->looks[f], phase, distance, rank,
							  d->gouraud != 0 ? (unsigned short)(d->gouraud + f - d->first[0]) : 0);
					if (set->ranks[f] & ONE_SIDED)
						set->attributes[f].plane = JO_3D_SINGLE_PLANE;
					if (phase == YORK_LOOK_TEXTURED && rank >= 2 && YORK_IS_FRONT(set->looks[f]))
						life_found(d, f);
				}
			}
	}
	for (int g = 0; g < GROUPS; ++g)
		if (d->chunks[g] > 0 && (g == GROUP_SKYLINE || !skyline_only) && (g != GROUP_NEAR || distance == 0))
			list_group(d, g, view,
					   g == GROUP_WATER			  ? WATER_BIAS
					   : g == GROUP_UNDER_FLOOR ? (above ? UNDER_FLOOR_BIAS : floor_bias)
					   : g == GROUP_FLOOR		  ? floor_bias
					   : g == GROUP_UNDER		  ? (above ? UNDER_BIAS : 0)
												  : 0);
}

/*
 * The puddles now: their corners as far grown as the rain's made them (written again only as that
 * changes: a few hundred times in its ten minutes), and each one's rings their next frame, each
 * puddle its own way through them. Before the slave's handed its share (it reads these)
 */
static void step_puddles(int steps)
{
	const int rain = steps - YORK_TITLE_STEPS - york_load_steps();
	const int grown = york_puddle_grown(rain);
	const int frame = (rain < 0 ? 0 : rain) / YORK_PUDDLE_FRAME_STEPS;

	for (int i = 0; i < memory->puddle_count; ++i)
	{
		const puddle_face *p = &memory->puddles[i];
		jo_3d_polygon_attribute *a = &memory->near_set.attributes[p->face];

		if (grown != memory->puddle_grown)
		{
			const int cx = (p->x[0] + p->x[1] + p->x[2] + p->x[3]) / 4, cy = (p->y[0] + p->y[1] + p->y[2] + p->y[3]) / 4;
			const int cz = (p->z[0] + p->z[1] + p->z[2] + p->z[3]) / 4;

			for (int k = 0; k < 4; ++k)
				set_point(&memory->near_set.points[p->point + k], cx + ASR((p->x[k] - cx) * grown, 10),
						  cy + ASR((p->y[k] - cy) * grown, 10), cz + ASR((p->z[k] - cz) * grown, 10));
		}
		// (textured now: not its outline in the load-in)
		if (memory->has_puddle_frames &&
			(a->draw_mode & JO_VDP1_COLOR_CALC_MASK) == JO_VDP1_COLOR_CALC_HALF_TRANSPARENT)
		{
			const unsigned char plane = a->plane;

			*a = memory->puddle_frames[(frame + 5 * i) % YORK_PUDDLE_FRAMES];
			a->plane = plane;
		}
	}
	memory->puddle_grown = grown;
}

// --- People

#define BOOTS_COLOUR 0x1A1A1C

/*
 * His faces in his colours (or the load-in's outline), this bright. Seen from outside only: the
 * faces behind him VDP1 never draws. Each face its own light, and its gouraud table the way from
 * that to each of its corners' (figure.h): VDP1 adds a corner's to the face's colour (16 nothing,
 * each of red, green and blue on its own), so a corner's the same colour on every face round it
 * and the light runs smooth over him. Within 0..31 always: it doesn't saturate, it wraps
 */
// A colour (0xRRGGBB) at k / 256 of its brightness, as a colour
static unsigned int rgb_scaled(unsigned int rgb, int k)
{
	const unsigned int r = ((rgb >> 16) & 0xFFu) * (unsigned int)k >> 8;
	const unsigned int g = ((rgb >> 8) & 0xFFu) * (unsigned int)k >> 8;

	return r << 16 | g << 8 | ((rgb & 0xFFu) * (unsigned int)k >> 8);
}

// A picture's sprite id for someone, or -1 (none, or not loaded)
static int folk_texture(const fight_fighter *who, int tex)
{
	return memory->folk < 0 || tex == FIGURE_TEX_NONE ? -1 : memory->folk + who->look * FOLK_PER_LOOK + tex - 1;
}

static void man_looks(const figure_face *faces, int count, jo_3d_mesh *mesh, unsigned short gouraud,
					  const fight_fighter *who, int phase, int k, int wet, bool far)
{
	const figure_build *build = &figure_builds[who->look];

	for (int i = 0; i < count; ++i)
	{
		const figure_face *f = &faces[i];
		// (his head's hair or his skin as his build has it: a beard, a shaved head, a fringe)
		const bool hair = f->head != FIGURE_NOT_HEAD &&
						  (far ? FIGURE_FAR_IS_HAIR(build, f->head) : FIGURE_IS_HAIR(build, f->head));
		const int part = hair ? BOXMAN_PART_HAIR : f->part;
		const int tex = far ? FIGURE_TEX_NONE : hair ? FIGURE_TEX_HAIR : f->tex;
		const unsigned int dry = part == BOXMAN_PART_BOOTS ? BOOTS_COLOUR : who->colours[part];
		// (his hair and his jacket darker as they get wet)
		const unsigned int colour = (part == BOXMAN_PART_HAIR || part == BOXMAN_PART_JACKET) && wet > 0
										? rgb_scaled(dry, 256 - wet * WET_DARKER)
										: dry;
		const int id = phase == YORK_LOOK_TEXTURED ? folk_texture(who, tex) : -1;
		jo_3d_polygon_attribute *a = &mesh->data.attributes[i];
		jo_color reference;

		if (phase == YORK_LOOK_OUTLINE)
		{
			*a = memory->outline;
			continue;
		}
		if (id >= 0)
		{
			set_texture(a, id);
			a->plane = JO_3D_SINGLE_PLANE;
			reference = rgb_at(dry, FOLK_REFERENCE);
		}
		else
		{
			*a = memory->flat;
			a->plane = JO_3D_SINGLE_PLANE;
			a->color = rgb_at(colour, f->shade * k >> 8);
			reference = a->color;
		}
		if (gouraud != 0)
		{
			jo_color *table = (jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(gouraud + i)));

			for (int c = 0; c < 4; ++c)
			{
				const jo_color corner = rgb_at(colour, f->corner_shade[c] * k >> 8);
				int step[3];

				for (int ch = 0; ch < 3; ++ch)
				{
					step[ch] = 16 + (int)((corner >> (5 * ch)) & 31u) - (int)((reference >> (5 * ch)) & 31u);
					step[ch] = step[ch] < 0 ? 0 : step[ch] > 31 ? 31 : step[ch];
				}
				table[c] = JO_COLOR_SATURN_RGB(step[0], step[1], step[2]);
			}
			jo_3d_set_mesh_polygon_gouraud(mesh, (unsigned short)(gouraud + i), (unsigned int)i);
		}
	}
}

/*
 * His eyes shut or open (their row's two halves: the pictures with them shut, or his own): a blink
 * every 3 to 4 s, a tenth of a second long, each man his own time (the waiting one now and then
 * twice)
 */
static void blink(man_draw *d, int m, int steps)
{
	const int period = 197 + 53 * m, t = (steps + 89 * m) % period;
	const bool shut = t < 6 || (m == 1 && t >= 12 && t < 17);

	if (shut == d->blinking || man_phase(d) != YORK_LOOK_TEXTURED || memory->folk < 0)
		return;
	d->blinking = shut;
	for (int h = 0; h < 2; ++h)
	{
		const int i = memory->eyes[h];
		const unsigned short table = d->mesh.data.attributes[i].gouraud_table;

		if (FIGURE_IS_HAIR(d->build, memory->man_faces[0][i].head))
			continue;
		jo_3d_set_mesh_polygon_texture(&d->mesh,
									   shut ? memory->folk + d->who->look * FOLK_PER_LOOK + FOLK_BLINK + h
											: folk_texture(d->who, FIGURE_TEX_FACE_AT(2, h)),
									   (unsigned int)i);
		if (table != 0)
			jo_3d_set_mesh_polygon_gouraud(&d->mesh, table, (unsigned int)i);
	}
}

/*
 * Whether someone's drawn this frame, and how (the master's, before the slave's handed anything):
 * not when he's off the screen (his box round his feet: as far as he reaches, lying), the lighter
 * body further off than PERSON_FAR (whole units), his looks brought up to date
 */
#define PERSON_FAR 448
#define PERSON_REACH 96
static void plan_person(man_draw *d, int m, const york_person *p, int load, int distance, const frustum *view, int wet,
						int steps)
{
	const int phase = york_look(load, distance, 3);
	const int k = dim_for(distance);
	const unsigned int key = 0x80000000u | (unsigned int)wet << 16 | (unsigned int)phase << 12 | (unsigned int)k;
	const frustum_point centre = {p->x, p->y, p->z + 40}, reach = {PERSON_REACH, PERSON_REACH, 48};
	const int dx = view != JO_NULL ? p->x - view->eye.x : 0, dy = view != JO_NULL ? p->y - view->eye.y : 0;

	d->shown = p->on && phase != YORK_LOOK_NONE && p->man != JO_NULL && p->who != JO_NULL &&
			   (view == JO_NULL || frustum_classify_box(view, centre, reach, FRUSTUM_SCREEN) != FRUSTUM_OUTSIDE);
	if (!d->shown)
		return;
	d->is_far = dx * dx + dy * dy > PERSON_FAR * PERSON_FAR;
	if (key != d->key || p->who != d->who)
	{
		const figure_build *build = &figure_builds[p->who->look];
		const int style = build->style;

		d->key = key;
		d->who = p->who;
		d->build = build;
		d->blinking = false;
		d->mesh.data.polygons = memory->man_polygons[style];
		d->mesh.data.polygon_count = (unsigned int)memory->man_face_count[style];
		d->mesh.data.point_count = FIGURE_POINTS_FOR(style);
		man_looks(memory->man_faces[style], memory->man_face_count[style], &d->mesh, d->gouraud, p->who, phase, k, wet,
				  false);
		man_looks(memory->man_far_faces, FIGURE_FAR_FACES, &d->far_mesh, d->far_gouraud, p->who, phase, k, wet, true);
	}
	blink(d, m, steps);
	d->man = p->man;
	d->x = p->x;
	d->y = p->y;
	d->z = p->z;
	// His own +y (forward) the way he faces, his +x to his right (walker.h: yaw 0 faces -y)
	d->turn = (jo_angle)(32768 - p->yaw);
}

/*
 * The people drawn where they stand, each posed first: his corners as jo's fixed point (x 65536 /
 * BOXMAN_SUB), each his build's height (x its height / 1024: a man of 1024 is the box man's 77);
 * the lighter body's every other one of his, the first of them. The slave's early job
 * (slave_draw_early): done while the master lists the town (it needs nothing of the list, and the
 * slave's matrix is the world's already: main.c's slave_draw_begin), in the time it'd wait for its
 * share of it. (The litter and the rain too were tried there: the master lists for only ~3 ms, the
 * slave was still at them after, and the balance left it 5 % of the town, at its floor)
 */
static void draw_people(void)
{
	for (int m = 0; m < YORK_PEOPLE; ++m)
	{
		man_draw *d = &memory->men[m];
		const int count = d->is_far ? FIGURE_FAR_POINTS : (int)d->mesh.data.point_count, step = d->is_far ? 2 : 1;
		const int scale = 4 * d->build->height;

		if (!d->shown)
			continue;
		figure_points(d->man, d->build, (boxman_point *)d->points, JO_NULL);
		for (int i = 0; i < count; ++i)
		{
			const jo_pos3D_fixed p = d->points[step * i];

			d->points[i].x = p.x * scale;
			d->points[i].y = p.y * scale;
			d->points[i].z = p.z * scale;
		}
		slave_draw_mesh_placed_here(d->is_far ? &d->far_mesh : &d->mesh, d->x, d->y, d->z, d->turn);
	}
}

// --- The litter, and the rain

/*
 * The litter (game/york.h's york_litter): a sprite a scrap, its kind's picture on a face as it
 * lies or tumbles, seen from both sides, by its nearest corner (it lies on the ground, in front of
 * the walls' feet). Lit as where it is: a gouraud table each, written as it goes (as a face's are:
 * write_gouraud). Its outline in the load-in, as the rest
 */
static void draw_litter(const york_litter *l)
{
	int n = 0;

	if (l == JO_NULL)
		return;
	for (int i = 0; i < l->count; ++i)
	{
		const york_scrap *s = &l->scraps[i];
		const int look = YORK_LOOK_NEWS + s->kind;
		jo_3d_polygon_attribute *a = &memory->litter_attributes[n];
		int x[4], y[4], z[4];

		if (s->hidden)
			continue;
		york_scrap_corners(s, x, y, z);
		for (int k = 0; k < 4; ++k)
			set_point(&memory->litter_points[4 * n + k], x[k], y[k], z[k]);
		if (memory->has_texture[look])
			*a = memory->textured[look];
		else
		{
			*a = memory->flat;
			a->color = haze_at(york_look_colour[look], 256);
		}
		a->plane = JO_3D_DUAL_PLANE;
		set_sort(a, JO_3D_SORT_MIN);
		if (memory->litter_gouraud != 0)
		{
			york_quad q;
			const int dark = york_dark_at((x[0] + x[2]) / 2, (y[0] + y[2]) / 2, z[0]);

			q.look = (unsigned char)look;
			q.tint = YORK_TINT_NONE;
			for (int k = 0; k < 4; ++k)
				q.dark[k] = (unsigned char)dark;
			write_gouraud((jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(memory->litter_gouraud + n))), &q);
			a->gouraud_table = (unsigned short)(memory->litter_gouraud + n);
			a->draw_mode |= JO_VDP1_COLOR_CALC_GOURAUD;
		}
		++n;
	}
	if (n == 0)
		return;
	memory->litter_mesh.data.point_count = (unsigned short)(4 * n);
	memory->litter_mesh.data.polygon_count = (unsigned short)n;
	jo_3d_mesh_draw(&memory->litter_mesh);
}

/*
 * The far bank's traffic (york_traffic): each car on the screen (its box against the frustum's), its
 * faces lit where it is (one darkness for all of it, from its middle), its lamps and a bus's
 * windows their own light
 */
static void draw_traffic(int steps, const frustum *view)
{
	york_car cars[YORK_CARS_MAX];
	const int count = york_traffic(steps, cars, YORK_CARS_MAX);
	int n = 0;

	for (int i = 0; i < count; ++i)
	{
		const york_car *c = &cars[i];
		york_quad q[YORK_CAR_FACES];
		int length, width, faces, dark;

		york_car_size(c->kind, &length, &width);
		if (view != JO_NULL)
		{
			const short reach = (short)(length / 2 + 4);
			const short low[3] = {(short)(c->x - reach), (short)(c->y - reach), 0};
			const short high[3] = {(short)(c->x + reach), (short)(c->y + reach), 140};

			if (box_planes(view, low, high, FRUSTUM_SCREEN) == FRUSTUM_OUTSIDE)
				continue;
		}
		faces = york_car_quads(c, q);
		dark = york_dark_at(c->x, c->y, 40);
		for (int f = 0; f < faces; ++f)
		{
			jo_3d_polygon_attribute *a = &memory->car_attributes[n];
			const int look = q[f].look;
			// Its roof, its bonnet, its boot: the wet paint has the sky's glow on it, its sides the
			// street's dark (all as dark, a dark car went by as its shadow)
			const int level = q[f].z[0] == q[f].z[1] && q[f].z[1] == q[f].z[2];

			for (int k = 0; k < 4; ++k)
			{
				set_point(&memory->car_points[4 * n + k], q[f].x[k], q[f].y[k], q[f].z[k]);
				q[f].dark[k] = (unsigned char)(level ? dark / 3 : dark);
			}
			*a = memory->flat;
			a->color = haze_at(york_look_colour[look], 256);
			a->plane = JO_3D_SINGLE_PLANE;
			set_sort(a, JO_3D_SORT_MIN);
			if (memory->car_gouraud != 0 && !lit_look(look))
			{
				write_gouraud((jo_color *)(JO_VDP1_VRAM + JO_MULT_BY_8((unsigned int)(memory->car_gouraud + n))), &q[f]);
				a->gouraud_table = (unsigned short)(memory->car_gouraud + n);
				a->draw_mode |= JO_VDP1_COLOR_CALC_GOURAUD;
			}
			++n;
		}
	}
	if (n == 0)
		return;
	memory->car_mesh.data.point_count = (unsigned short)(4 * n);
	memory->car_mesh.data.polygon_count = (unsigned short)n;
	jo_3d_mesh_draw(&memory->car_mesh);
}

// --- The lamps' light past the faces' darkness (GROUND_BIAS's comment), and the people's shadows

// A length on the ground, near enough (an octagon's: the longer side and 3/8 of the shorter)
static int length2d(int dx, int dy)
{
	const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;

	return ax > ay ? ax + (3 * ay >> 3) : ay + (3 * ax >> 3);
}

// A few bits that look random, the same for the same three numbers
static unsigned int scatter(unsigned int a, unsigned int b, unsigned int c)
{
	unsigned int x = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;

	x ^= x >> 15;
	x *= 0x2C1B3C6Du;
	return x ^ (x >> 12);
}

// Whether a box (its middle, its half sizes) is on the screen
static bool box_seen(const frustum *view, int x, int y, int z, int hx, int hy, int hz)
{
	const short low[3] = {(short)(x - hx), (short)(y - hy), (short)(z - hz)};
	const short high[3] = {(short)(x + hx), (short)(y + hy), (short)(z + hz)};

	return box_planes(view, low, high, FRUSTUM_SCREEN) != FRUSTUM_OUTSIDE;
}

/*
 * Lamp l's streak (its index li: its dashes' own shimmer) into the ground faces from n, seen from
 * the eye; fade (of 256) how much of it's in: the rain's come, it's near enough. The faces now
 */
static int add_streak(int n, const york_lamp *l, int li, const frustum *view, int steps, int fade)
{
	const int dx = view->eye.x - l->x, dy = view->eye.y - l->y, d = length2d(dx, dy);
	const int high = l->z - l->ground, h = view->eye.z - l->ground;
	int mirror, t0, t1, span, ax, ay;

	if (d <= STREAK_NEAREST + 60 || h < 16 || fade <= 0)
		return n; // (under it, or the eye under its ground)
	// Where it's mirrored, along the way from its foot to you (x1024), and the streak round it
	mirror = high * 1024 / (high + h);
	t0 = mirror - STREAK_BEFORE * 1024 / d;
	t1 = mirror + STREAK_AFTER * 1024 / d;
	t0 = t0 < 64 ? 64 : t0; // (not from under its own post)
	{
		const int nearest = 1024 - STREAK_NEAREST * 1024 / d;

		t1 = t1 > nearest ? nearest : t1;
	}
	if (t1 - t0 < 48)
		return n;
	span = mirror - t0 > t1 - mirror ? mirror - t0 : t1 - mirror;
	span = span < 1 ? 1 : span;
	{
		// On the screen: its box
		const int mx = l->x + ASR(dx * (t0 + t1), 11), my = l->y + ASR(dy * (t0 + t1), 11);
		const int hx = ASR((dx < 0 ? -dx : dx) * (t1 - t0), 11) + 8, hy = ASR((dy < 0 ? -dy : dy) * (t1 - t0), 11) + 8;

		if (!box_seen(view, mx, my, york_ground(mx, my), hx, hy, 60))
			return n;
	}
	// Across it, x1024
	ax = -dy * 1024 / d;
	ay = dx * 1024 / d;
	/*
	 * Each dash on the ground under it (the street climbs: ~12% up the straights, a streak's middle a
	 * few hundred units downhill of its lamp's foot). It stops where the ground steps from one dash
	 * to the next (a quay's edge, a raised pavement's wall), not as it climbs. It was the lamp's
	 * ground it went by, STREAK_EDGE at most from it: on Micklegate's slopes no streak showed at all
	 * (film york_street, 2026-12-10)
	 */
	for (int k = 0, before = -30000; k < STREAK_DASHES && n < GROUND_FACES; ++k)
	{
		const int seg = (t1 - t0) / STREAK_DASHES;
		const unsigned int r = scatter((unsigned int)li, (unsigned int)k, (unsigned int)steps >> 2);
		int a = t0 + k * seg + (int)(r & 31u) * seg / 128, b = t0 + (k + 1) * seg - (int)((r >> 5) & 63u) * seg / 160;
		const int mid = (a + b) >> 1, off = mid > mirror ? mid - mirror : mirror - mid;
		const int bright = 256 - off * 256 / span; // (256 where it's mirrored)
		const int sway = (int)((r >> 11) % 7u) - 3;
		int x[2], y[2], z[2], w[2];
		jo_3d_polygon_attribute *at;

		if (bright < 256 - fade)
			continue; // (fading: the ends first)
		b = b - a < seg / 4 ? a + seg / 4 : b;
		for (int e = 0; e < 2; ++e)
		{
			const int t = e == 0 ? a : b;

			x[e] = l->x + ASR(dx * t, 10) + ASR(ax * sway, 10);
			y[e] = l->y + ASR(dy * t, 10) + ASR(ay * sway, 10);
			z[e] = york_ground(x[e], y[e]);
			w[e] = 5 - (t * 3 >> 10); // (5 at the lamp, 3 at you: near you it was a solid strip)
		}
		if (z[1] - z[0] > STREAK_EDGE || z[0] - z[1] > STREAK_EDGE ||
			(before > -30000 && (z[0] - before > STREAK_EDGE || before - z[0] > STREAK_EDGE)))
			break; // (off its ground: past a quay's edge)
		before = z[1];
		set_point(&memory->ground_points[4 * n], x[0] - ASR(ax * w[0], 10), y[0] - ASR(ay * w[0], 10), z[0] + 1);
		set_point(&memory->ground_points[4 * n + 1], x[0] + ASR(ax * w[0], 10), y[0] + ASR(ay * w[0], 10), z[0] + 1);
		set_point(&memory->ground_points[4 * n + 2], x[1] + ASR(ax * w[1], 10), y[1] + ASR(ay * w[1], 10), z[1] + 1);
		set_point(&memory->ground_points[4 * n + 3], x[1] - ASR(ax * w[1], 10), y[1] - ASR(ay * w[1], 10), z[1] + 1);
		at = &memory->ground_attributes[n];
		*at = memory->streak;
		at->color = rgb_at(STREAK_COLOUR, 96 + bright * 112 / 256); // (half of it over the stones: dimmer, the wet's not a mirror)
		++n;
	}
	return n;
}

// Lamp l's halo into the halo faces from n: facing you, in front of its lantern. The faces now
static int add_halo(int n, const york_lamp *l, const frustum *view)
{
	const int dx = view->eye.x - l->x, dy = view->eye.y - l->y, d = length2d(dx, dy);
	const int size = HALO_SIZE + d / 40;
	const int cx = d > 0 ? l->x + dx * HALO_TOWARD / d : l->x, cy = d > 0 ? l->y + dy * HALO_TOWARD / d : l->y;
	const int rx = ASR(view->right[0] * size, 10), ry = ASR(view->right[1] * size, 10), rz = ASR(view->right[2] * size, 10);
	const int ux = ASR(view->up[0] * size, 10), uy = ASR(view->up[1] * size, 10), uz = ASR(view->up[2] * size, 10);
	jo_pos3D_fixed *p = &memory->halo_points[4 * n];

	if (n >= HALOS_MAX || d > HALO_REACH || !box_seen(view, cx, cy, l->z, size, size, size))
		return n;
	// Its corners: top left, top right, bottom right, bottom left as you see it
	set_point(&p[0], cx - rx + ux, cy - ry + uy, l->z - rz + uz);
	set_point(&p[1], cx + rx + ux, cy + ry + uy, l->z + rz + uz);
	set_point(&p[2], cx + rx - ux, cy + ry - uy, l->z + rz - uz);
	set_point(&p[3], cx - rx - ux, cy - ry - uy, l->z - rz - uz);
	memory->halo_attributes[n] = memory->halo;
	memory->halo_lanterns[n][0] = l->x;
	memory->halo_lanterns[n][1] = l->y;
	memory->halo_lanterns[n][2] = l->z;
	return n + 1;
}

/*
 * A car's headlights across the end of the straight you're in (sector here), now and then: the
 * halos' face n (the last of them), across its square's north row's front, low, growing as it
 * comes in and shrinking as it goes, one way then the other next time. The faces now
 */
static int add_sweep(int n, const york_scene *sc, const frustum *view, int here)
{
	const int j = here - 2, r = j >> 2, square = 4 * r + 3, clock = sc->steps + r * 557;
	const int t = clock % SWEEP_EVERY;

	if (n >= HALO_FACES || j < 0 || j >= YORK_STREET_SECTORS || york_square(j) || square >= YORK_STREET_SECTORS - 1 ||
		t >= SWEEP_STEPS)
		return n;
	{
		// (west is +x: its front's from its west end to its east, or back)
		const int c = york_street_x(j), y = YORK_Y_OF(square) - YORK_SECTOR - 10, on = t * 1024 / SWEEP_STEPS;
		const int across = ((clock / SWEEP_EVERY) & 1) ? 1024 - on : on;
		const int x = c + YORK_STREET_HALF - 2 * YORK_STREET_HALF * across / 1024;
		const int w = 16 + SWEEP_WIDE * walker_sin(on * 32) / 1024, z = york_ground(x, y);
		jo_pos3D_fixed *p = &memory->halo_points[4 * n];

		if (!box_seen(view, x, y, z + (SWEEP_LOW + SWEEP_HIGH) / 2, w, 4, (SWEEP_HIGH - SWEEP_LOW) / 2))
			return n;
		set_point(&p[0], x + w, y, z + SWEEP_HIGH);
		set_point(&p[1], x - w, y, z + SWEEP_HIGH);
		set_point(&p[2], x - w, y, z + SWEEP_LOW);
		set_point(&p[3], x + w, y, z + SWEEP_LOW);
		memory->halo_attributes[n] = memory->halo;
		memory->halo_lanterns[n][0] = (short)x;
		memory->halo_lanterns[n][1] = (short)y;
		memory->halo_lanterns[n][2] = (short)(z + (SWEEP_LOW + SWEEP_HIGH) / 2);
		return n + 1;
	}
}

/*
 * The hanging signs in the sectors seen (as their brackets are: each its sector's load-in's look for
 * its rank), each swung by the wind across it, rocking; drawn as a mesh of their own
 */
static void draw_signs(const york_scene *sc, const frustum *view, int load, int here, int first, int last)
{
	int n = 0;

	for (int i = 0; i < memory->sign_count; ++i)
	{
		const york_sign *g = &memory->signs[i];
		const int s = york_sector_of(g->y0), distance = s > here ? s - here : here - s;
		const int phase = s < first || s > last ? YORK_LOOK_NONE : york_look(york_load_for(load, s, here), distance, 3);
		const int mx = (g->x0 + g->x1) / 2, my = (g->y0 + g->y1) / 2;
		int wx, wy, across, swing, dx, dy, dz;
		jo_pos3D_fixed *p = &memory->sign_points[4 * n];

		if (phase == YORK_LOOK_NONE ||
			(view != JO_NULL && !box_seen(view, mx, my, g->top - g->high / 2, 24, 24, g->high / 2 + 4)))
			continue;
		// The wind across it a little while ago (x16 a step, YORK_WIND_GUST at most): its board
		// away from it, rocking as it gusts
		york_wind(sc->steps - SIGN_LAG, mx, my, &wx, &wy);
		across = wx * g->sx + wy * g->sy;
		swing = across * SIGN_SWING / YORK_WIND_GUST +
				ASR(walker_sin(sc->steps * SIGN_RATE + i * 0x3100) * (across < 0 ? -across : across) * SIGN_ROCK /
						YORK_WIND_GUST,
					10);
		// Its bottom edge: down from its top, out along the way it swings
		dz = -ASR(walker_cos(swing) * g->high, 10);
		dx = ASR(walker_sin(swing) * g->high * g->sx, 10);
		dy = ASR(walker_sin(swing) * g->high * g->sy, 10);
		set_point(&p[0], g->x0, g->y0, g->top);
		set_point(&p[1], g->x1, g->y1, g->top);
		set_point(&p[2], g->x1 + dx, g->y1 + dy, g->top + dz);
		set_point(&p[3], g->x0 + dx, g->y0 + dy, g->top + dz);
		face_look(&memory->sign_attributes[n], g->look, phase, distance, 3,
				  memory->sign_gouraud != 0 ? (unsigned short)(memory->sign_gouraud + i) : 0);
		set_polygon(&memory->sign_polygons[n], 4 * n, 4 * n + 1, 4 * n + 2, 4 * n + 3);
		++n;
	}
	if (n == 0)
		return;
	memory->sign_mesh.data.point_count = (unsigned short)(4 * n);
	memory->sign_mesh.data.polygon_count = (unsigned short)n;
	jo_3d_mesh_draw(&memory->sign_mesh);
}

// Person m's shadow into the ground faces from n (shown and textured: as he's drawn). The faces now
static int add_shadow(int n, const york_scene *sc, int m)
{
	const york_person *p = &sc->people[m];
	const man_draw *d = &memory->men[m];
	const int li = york_lamp_nearest(memory->lamps, memory->lamp_count, p->x, p->y);
	int vx = 1024, vy = 0, half = SHADOW_HALF, ahead = 0;
	jo_pos3D_fixed *q = &memory->ground_points[4 * n];

	if (n >= GROUND_FACES || !d->shown || man_phase(d) != YORK_LOOK_TEXTURED)
		return n;
	if (li >= 0)
	{
		// Away from the lamp, the longer the nearer it is (round, far from them all)
		const int lx = p->x - memory->lamps[li].x, ly = p->y - memory->lamps[li].y, dl = length2d(lx, ly);

		if (dl > 0 && dl < SHADOW_NEAR)
		{
			vx = lx * 1024 / dl;
			vy = ly * 1024 / dl;
			half = SHADOW_HALF + SHADOW_STRETCH * (SHADOW_NEAR - dl) / SHADOW_NEAR;
			ahead = half - SHADOW_HALF;
		}
	}
	{
		const int cx = p->x + ASR(vx * ahead, 10), cy = p->y + ASR(vy * ahead, 10), z = p->z + 1;
		const int lx = ASR(vx * half, 10), ly = ASR(vy * half, 10);
		const int wx = ASR(-vy * SHADOW_HALF, 10), wy = ASR(vx * SHADOW_HALF, 10);

		// Its picture's width along its length
		set_point(&q[0], cx - lx + wx, cy - ly + wy, z);
		set_point(&q[1], cx + lx + wx, cy + ly + wy, z);
		set_point(&q[2], cx + lx - wx, cy + ly - wy, z);
		set_point(&q[3], cx - lx - wx, cy - ly - wy, z);
	}
	memory->ground_attributes[n] = memory->shadow;
	return n + 1;
}

/*
 * The lamps' light and the shadows this frame (the master's, after its own share of the town):
 * the lamps in the sectors seen (first to last), textured by now in the load-in; the rain's share
 * of 256 come so far (the streaks)
 */
static void draw_lamps_light(const york_scene *sc, const frustum *view, int load, int here, int first, int last)
{
	const int rain = sc->rain != JO_NULL ? sc->rain->falling * 256 / YORK_DROPS : 0;
	int ground = 0, streaks = 0;

	memory->halo_count = 0;
	if (view == JO_NULL)
		return; // (the debug camera: no eye)
	for (int i = 0; i < memory->lamp_count; ++i)
	{
		const york_lamp *l = &memory->lamps[i];
		const int s = york_sector_of(l->y), distance = s > here ? s - here : here - s;
		const int d = length2d(view->eye.x - l->x, view->eye.y - l->y);

		if (s < first || s > last || york_look(york_load_for(load, s, here), distance, 2) != YORK_LOOK_TEXTURED)
			continue;
		if (memory->has_halo)
			memory->halo_count = add_halo(memory->halo_count, l, view);
		if (streaks < STREAK_LAMPS && d < STREAK_REACH)
		{
			const int near = d <= STREAK_FULL ? 256 : (STREAK_REACH - d) * 256 / (STREAK_REACH - STREAK_FULL);
			const int before = ground;

			ground = add_streak(ground, l, i, view, sc->steps, ASR(rain * near, 8));
			streaks += ground > before;
		}
	}
	if (memory->has_shadow)
		for (int m = 0; m < YORK_PEOPLE; ++m)
			ground = add_shadow(ground, sc, m);
	if (memory->has_halo)
		memory->halo_count = add_sweep(memory->halo_count, sc, view, here);
	if (ground > 0)
	{
		memory->ground_mesh.data.point_count = (unsigned short)(4 * ground);
		memory->ground_mesh.data.polygon_count = (unsigned short)ground;
		jo_3d_set_depth_bias(GROUND_BIAS);
		jo_3d_mesh_draw(&memory->ground_mesh);
		jo_3d_set_depth_bias(0);
	}
	if (memory->halo_count > 0)
	{
		memory->halo_mesh.data.point_count = (unsigned short)(4 * memory->halo_count);
		memory->halo_mesh.data.polygon_count = (unsigned short)memory->halo_count;
		jo_3d_mesh_draw(&memory->halo_mesh);
	}
}

// Whether (x, y) is in a puddle as far as it's grown now (its corners' box, drawn in toward its middle)
static bool in_puddle(int x, int y)
{
	const int grown = memory->puddle_grown < 0 ? 0 : memory->puddle_grown;

	for (int i = 0; i < memory->puddle_count; ++i)
	{
		const puddle_face *p = &memory->puddles[i];
		const int cx = (p->x[0] + p->x[1] + p->x[2] + p->x[3]) / 4, cy = (p->y[0] + p->y[1] + p->y[2] + p->y[3]) / 4;
		int hx = 0, hy = 0;

		for (int k = 0; k < 4; ++k)
		{
			const int ax = p->x[k] > cx ? p->x[k] - cx : cx - p->x[k], ay = p->y[k] > cy ? p->y[k] - cy : cy - p->y[k];

			hx = ax > hx ? ax : hx;
			hy = ay > hy ? ay : hy;
		}
		// (its picture's water is ~3/4 of its face)
		hx = ASR(hx * grown * 3, 12);
		hy = ASR(hy * grown * 3, 12);
		if (x > cx - hx && x < cx + hx && y > cy - hy && y < cy + hy)
			return true;
	}
	return false;
}

// Whether the step's phase went past heel (ANGLE) from a to b, forwards or backwards
static bool stride_past(int a, int b, int heel)
{
	const int ahead = (b - a) & 0xFFFF;

	if (ahead == 0)
		return false;
	if (ahead < 0x8000)
		return ((heel - a) & 0xFFFF) != 0 && ((heel - a) & 0xFFFF) <= ahead;
	return ((a - heel) & 0xFFFF) < ((a - b) & 0xFFFF);
}

/*
 * Jamie's heels (game/boxman.h: his left lands at a quarter turn of his step, his right at three
 * quarters, each ~BOXMAN_WALK_SWING in front of his middle and a little to its side): one landing
 * in a puddle since last frame throws up a splash there. Then the splash, if one's going: its
 * strokes out from where it landed, up and falling back as it spreads
 */
static void draw_splash(const york_scene *sc)
{
	const york_person *p = &sc->people[0];

	if (sc->stride >= 0 && memory->last_stride >= 0 && p->on && memory->has_puddle_frames)
		for (int k = 0; k < 2; ++k)
			if (stride_past(memory->last_stride, sc->stride, k == 0 ? 0x4000 : 0xC000))
			{
				// (walker.h: facing (-sin, -cos); its left (-fy, fx))
				const int fx = -walker_sin(p->yaw), fy = -walker_cos(p->yaw), side = k == 0 ? 5 : -5;
				const int x = p->x + ASR(fx * BOXMAN_WALK_SWING - fy * side, 10);
				const int y = p->y + ASR(fy * BOXMAN_WALK_SWING + fx * side, 10);

				if (in_puddle(x, y))
				{
					memory->splash_x = x;
					memory->splash_y = y;
					memory->splash_z = p->z;
					memory->splash_age = 0;
				}
			}
	memory->last_stride = sc->stride;
	if (memory->splash_age < 0)
		return;
	{
		// Six ways out (cos, sin x1024), each stroke from half way out to its tip, up then falling
		static const short out[SPLASH_STROKES][2] = {{1024, 0}, {512, 887}, {-512, 887}, {-1024, 0}, {-512, -887}, {512, -887}};
		const int age = memory->splash_age, reach = 3 + 2 * age, up = 3 * age * (SPLASH_FRAMES - age) / SPLASH_FRAMES;

		for (int i = 0; i < SPLASH_STROKES; ++i)
		{
			const int ox = ASR(out[i][0] * reach, 10), oy = ASR(out[i][1] * reach, 10);

			set_point(&memory->splash_points[2 * i], memory->splash_x + ox / 2, memory->splash_y + oy / 2,
					  memory->splash_z + 1 + up / 2);
			set_point(&memory->splash_points[2 * i + 1], memory->splash_x + ox, memory->splash_y + oy,
					  memory->splash_z + 1 + up);
		}
		memory->splash_mesh.data.point_count = 2 * SPLASH_STROKES;
		memory->splash_mesh.data.polygon_count = SPLASH_STROKES;
		jo_3d_mesh_draw(&memory->splash_mesh);
		memory->splash_age = age + 1 >= SPLASH_FRAMES ? -1 : age + 1;
	}
}

// Whether a drop's lit: in a halo's lantern's light
static bool drop_lit(const york_drop *d)
{
	for (int h = 0; h < memory->halo_count; ++h)
	{
		const int dx = d->x - memory->halo_lanterns[h][0], dy = d->y - memory->halo_lanterns[h][1];
		const int dz = d->z - memory->halo_lanterns[h][2];

		if (dx > -RAIN_LIT_REACH && dx < RAIN_LIT_REACH && dy > -RAIN_LIT_REACH && dy < RAIN_LIT_REACH &&
			dz > -2 * RAIN_LIT_REACH && dz < RAIN_LIT_REACH)
			return true;
	}
	return false;
}

/*
 * The rain: a line a drop, slanting with the wind (its top upwind of its foot: a little in the
 * calm, more in a gust), a splash a short stroke; the drops by a halo's lantern bright with it
 */
static void draw_rain(const york_rain *r, const york_litter *l, world_point at)
{
	int wx = 0, wy = 0;

	if (r == JO_NULL || r->falling <= 0)
		return;
	if (l != JO_NULL)
		york_wind(l->steps, at.x, at.y, &wx, &wy);
	wx = -(wx * 3 / 16) - 1; // (its top's from its foot: upwind)
	wy = -(wy * 3 / 16);
	for (int i = 0; i < r->falling; ++i)
	{
		const york_drop *d = &r->drops[i];
		jo_pos3D_fixed *p = &memory->rain_points[2 * i];

		memory->rain_attributes[i].color = memory->halo_count > 0 && drop_lit(d) ? RAIN_LIT : RAIN_COLOUR;

		if (d->splash > 0)
		{
			// A splash: a short flat stroke, shrinking as it dies away
			set_point(&p[0], d->x - d->splash, d->y, d->z + 1);
			set_point(&p[1], d->x + d->splash, d->y, d->z + 1);
		}
		else
		{
			// Slanted: the wind's off the river
			set_point(&p[0], d->x, d->y, d->z);
			set_point(&p[1], d->x + wx, d->y + wy, d->z + YORK_DROP_LENGTH);
		}
	}
	memory->rain_mesh.data.point_count = (unsigned short)(2 * r->falling);
	memory->rain_mesh.data.polygon_count = (unsigned short)r->falling;
	jo_3d_mesh_draw(&memory->rain_mesh);
}

void york_draw(const york_scene *sc, const frustum *view)
{
	const int load = sc->steps - YORK_TITLE_STEPS - sc->unload;
	const int here = york_sector_of(sc->centre.y);
	const int rain = sc->steps - YORK_TITLE_STEPS - york_load_steps(); // (since it came: Jamie wetter)
	const int wet = rain <= 0 ? 0 : rain >= YORK_PUDDLE_STEPS ? WET_STEPS : rain * WET_STEPS / YORK_PUDDLE_STEPS;
	int faces = 0, share = 0, first, last, frc = jo_time_get_frc();

	if (memory == JO_NULL || load < 0)
		return; // (the title card's on: nothing behind it)
	// Who's drawn, and how; the slave CPU working out their poses meanwhile
	for (int i = 0; i < YORK_PEOPLE; ++i)
	{
		const int s = york_sector_of(sc->people[i].y);

		plan_person(&memory->men[i], i, &sc->people[i], york_load_for(load, s, here), s > here ? s - here : here - s,
					view, i == 0 ? wet : 0, sc->steps);
	}
	slave_draw_early(draw_people);
	perf_part_add(PERF_TOWN_PEOPLE, frc);
	draw_count = 0;
	york_seen(here, &first, &last);
	for (int s = first; s <= last; ++s)
		list_sector(s, york_load_for(load, s, here), s > here ? s - here : here - s, view, false);
	// The last sector's skyline, from anywhere (none in York's: what stands over its roofs is seen
	// only from near it)
	if (last < YORK_SECTORS - 1)
		list_sector(YORK_SECTORS - 1, york_load_for(load, YORK_SECTORS - 1, here), YORK_SECTORS - 1 - here, view, true);
	step_puddles(sc->steps);
	life_step(sc->steps, here, first, last);
	// The slave's share: the first groups, up to its share of the faces. The master's the rest
	for (int i = 0; i < draw_count; ++i)
		faces += memory->draws[i].faces;
	for (slave_count = 0; slave_count < draw_count && share * 100 < faces * memory->share; ++slave_count)
		share += memory->draws[slave_count].faces;
	listed_faces = faces;
	slave_faces = share;
	perf_part_add(PERF_TOWN_LIST, frc);
	perf_part_add(PERF_TOWN_HANDED, perf_frame_start_frc());
	slave_draw_job(draw_slave_share);
	frc = jo_time_get_frc();
	for (int i = slave_count; i < draw_count; ++i)
	{
		const town_draw *t = &memory->draws[i];

		jo_3d_set_depth_bias(t->bias);
		__jo_3d_draw_ranges_from(&t->mesh->data, t->first_point, t->end_point, t->ranges, t->range_count);
	}
	jo_3d_set_depth_bias(0);
	perf_part_add(PERF_TOWN_OWN, frc);
	frc = jo_time_get_frc();
	draw_litter(sc->litter);
	// The far bank's the bridge's sector's: seen only from near it, once its street's come in flat
	if (first == 0 && york_look(york_load_for(load, 0, here), here, 0) >= YORK_LOOK_FLAT)
		draw_traffic(sc->steps, view);
	draw_signs(sc, view, load, here, first, last);
	draw_lamps_light(sc, view, load, here, first, last);
	draw_rain(sc->rain, sc->litter, sc->centre);
	draw_splash(sc);
	perf_part_add(PERF_TOWN_RAIN, frc);
	// The two CPUs balanced: the slave's given a point more of the faces next frame if it's done
	// already (the master would wait for nothing), a point less if not (it would wait for it)
	memory->share += slave_draw_done() ? 1 : -1;
	memory->share = memory->share < 5 ? 5 : memory->share > 95 ? 95 : memory->share;
}

void york_draw_counts(int *meshes, int *faces, int *slave)
{
	*meshes = draw_count;
	*faces = listed_faces;
	*slave = slave_faces;
}

unsigned int york_draw_vram_before(void)
{
	return vram_before;
}

void york_draw_memory(unsigned int *at, int *bytes, unsigned int *faces_at, int *faces_bytes)
{
	*at = (unsigned int)memory;
	*bytes = memory != JO_NULL ? (int)sizeof(york_memory) : 0;
	*faces_at = (unsigned int)faces_block;
	*faces_bytes = faces_block != JO_NULL ? faces_block_bytes : 0;
}

// --- The sky: dusk behind the town (VDP2's back screen, a colour a line)

/*
 * An overcast dusk in the rain: near black overhead, through slate grey to a dull, warm glow low
 * down (the cloud lit from under; it was a sunset's violet, rose and orange), the ground below it
 * the haze. Its lines from the horizon's (each stop this many lines above it, + up). Black
 * on the title card, coming up over the load-in's first SKY_FADE_STEPS
 */
#define SKY_FADE_STEPS 90
#define SKY_STOPS 7
static const short sky_above[SKY_STOPS] = {150, 80, 36, 12, 2, 0, -3};
static const unsigned int sky_rgb[SKY_STOPS] = {0x10141E, 0x1E2232, 0x363646, 0x58505A, 0x7A6A66, 0x8E8070, HAZE};
static jo_color sky_lines[JO_TV_HEIGHT]; // (high Work RAM: jo DMAs it to VDP2's)

/*
 * The clouds: turned with the camera (its heading's change since last frame, so a whole turn round
 * never jumps: where they are after it no one can tell, they're blown along), their band's foot on
 * the horizon (the layer's line l shows its row l + its scroll: their picture's last row there), the
 * window round the band; their colours faded up with the sky's
 */
static void draw_clouds(const york_scene *sc, int line, int k)
{
	const int turn = ((sc->view_yaw - cloud_last_yaw + 0x8000) & 0xFFFF) - 0x8000;
	const int top = line - CLOUD_HIGH + 1 < 0 ? 0 : line - CLOUD_HIGH + 1;
	const int bottom = line + 1 > JO_TV_HEIGHT ? JO_TV_HEIGHT : line + 1;

	if (!clouds_loaded)
		return;
	if (cloud_steps < 0)
		cloud_last_yaw = sc->view_yaw; // (coming in: no turn yet)
	else
		cloud_x256 += turn * CLOUD_TURN_X256000 / 1000 + (sc->steps - cloud_steps) * CLOUD_DRIFT_X256;
	cloud_last_yaw = sc->view_yaw;
	cloud_steps = sc->steps;
	jo_vdp2_move_nbg3((cloud_x256 >> 8) & (CLOUD_WIDE - 1), (CLOUD_HIGH - 1 - line) & 511);
	if (bottom > top)
		jo_vdp2_set_window(JO_VDP2_WINDOW_0, 0, top, JO_TV_WIDTH, bottom - top);
	else
		jo_vdp2_set_window(JO_VDP2_WINDOW_0, 0, 0, 0, 0); // (the horizon's off the screen: none)
	jo_vdp2_enable_window(JO_NBG3_SCREEN, JO_VDP2_WINDOW_0, JO_VDP2_WINDOW_SHOW_INSIDE);
	if (k != cloud_fade)
	{
		jo_color faded[CLOUD_COLOURS];

		for (int i = 0; i < CLOUD_COLOURS; ++i)
		{
			const unsigned int c = memory->cloud_colours[i];
			const unsigned int r = (c & 0x1Fu) << 3, g = ((c >> 5) & 0x1Fu) << 3, b = ((c >> 10) & 0x1Fu) << 3;

			faded[i] = rgb_at((r << 16) | (g << 8) | b, k);
		}
		jo_palette_set_colors(scene_palette(), 1, faded, CLOUD_COLOURS);
		cloud_fade = k;
	}
}

int york_draw_clouds_screen(void)
{
	return clouds_loaded ? JO_NBG3_SCREEN : 0;
}

void york_draw_clouds_off(void)
{
	jo_vdp2_disable_window(JO_NBG3_SCREEN);
	cloud_steps = -1;
}

void york_draw_sky(const york_scene *sc, int horizon)
{
	const int load = sc->steps - YORK_TITLE_STEPS - sc->unload;
	const int k = load <= 0 ? 0 : load >= SKY_FADE_STEPS ? 256 : load * 256 / SKY_FADE_STEPS;
	const int line = JO_TV_HEIGHT / 2 + (horizon < -400 ? -400 : horizon > 400 ? 400 : horizon);
	const int key = (line + 512) * 512 + k;
	jo_color_stop stops[SKY_STOPS];

	draw_clouds(sc, line, k);
	if (key == sky_key)
		return; // (as it is: the table's only sent when it changes)
	sky_key = key;
	for (int i = 0; i < SKY_STOPS; ++i)
	{
		stops[i].line = line - sky_above[i];
		stops[i].color = rgb_at(sky_rgb[i], k);
	}
	jo_color_gradient(stops, SKY_STOPS, sky_lines, JO_TV_HEIGHT);
	jo_set_background_line_colors(sky_lines);
}

// --- The HUD: block letters from rectangles

// 5 x 7 letters (tools/font5x7.py's), each row's 5 bits, the left column the high one
static const char glyph_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.!<>v-";
static const unsigned char glyph_rows[][7] = {
	{0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
	{0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
	{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
	{0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
	{0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},
	{0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
	{0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},
	{0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
	{0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
	{0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
	{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
	{0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
	{0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
	{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
	{0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
	{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
	{0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
	{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
	{0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},
	{0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01}, {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10},
	{0x04, 0x04, 0x04, 0x04, 0x15, 0x0E, 0x04}, {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},
};

static void rect(int x, int y, int w, int h, jo_color colour)
{
	if (w > 0 && h > 0)
		jo_sprite_draw_rectangle(x, y, w, h, colour, HUD_Z);
}

/*
 * The letters as sprites, a sprite each (8 x 8, 4 bits a texel: the letter's 5 x 7 in its top left),
 * scaled up and tinted: a letter's one VDP1 command, not a rectangle for each run of its rows (the
 * fight's words, its counters and the lock's prompts were up to ~250 of a frame's ~990; with the
 * people's faces, film york_walk 2026-12-10 went over jo's limit in the lock). Mid grey (16 of 31),
 * the gouraud shading adds its colour less 16: the colour itself. The first's id, or -1 (from
 * rectangles, as before)
 */
#define GLYPH_SIZE 8
static int add_glyphs(void)
{
	static const jo_color lut[16] = {0, JO_COLOR_RGB(128, 128, 128)};
	int first = -1;

	for (int g = 0; glyph_chars[g] != '\0'; ++g)
	{
		unsigned char pixels[GLYPH_SIZE * GLYPH_SIZE / 2];
		int id;

		jo_memset(pixels, 0, sizeof(pixels));
		for (int row = 0; row < 7; ++row)
			for (int column = 0; column < 5; ++column)
				if (glyph_rows[g][row] & (0x10u >> column))
					pixels[(row * GLYPH_SIZE + column) / 2] |= (unsigned char)((column & 1) != 0 ? 0x01 : 0x10);
		id = jo_sprite_add_4bits_lut(pixels, GLYPH_SIZE, GLYPH_SIZE, lut);
		if (id < 0 || (first >= 0 && id != first + g))
			return -1; // (those added are given back with the rest: first_sprite)
		if (first < 0)
			first = id;
	}
	return first;
}

// A letter scale pixels to its texel at (x, y), its top left: its sprite (the colour's set: block_text),
// or each row's runs as one rectangle
static void block_glyph(char c, int x, int y, int scale, jo_color colour)
{
	for (int g = 0; glyph_chars[g] != '\0'; ++g)
	{
		if (glyph_chars[g] != c)
			continue;
		if (glyph_first >= 0)
		{
			// (a sprite's placed by its middle, from the screen's)
			jo_sprite_draw3D(glyph_first + g, x + GLYPH_SIZE / 2 * scale - JO_TV_WIDTH / 2,
							 y + GLYPH_SIZE / 2 * scale - JO_TV_HEIGHT / 2, HUD_Z);
			return;
		}
		for (int row = 0; row < 7; ++row)
		{
			const unsigned int bits = glyph_rows[g][row];
			int column = 0;

			while (column < 5)
			{
				int run = 0;

				while (column + run < 5 && (bits & (0x10u >> (column + run))))
					++run;
				if (run > 0)
				{
					rect(x + column * scale, y + row * scale, run * scale, scale, colour);
					column += run;
				}
				else
					++column;
			}
		}
		return;
	}
}

static int text_length(const char *s)
{
	int n = 0;

	while (s[n] != '\0')
		++n;
	return n;
}

// A line of block letters, its first count of them (a space: a gap), from x (or centred: x < 0)
static void block_text(const char *s, int x, int y, int scale, jo_color colour, int count)
{
	const int advance = 6 * scale;
	const int n = text_length(s);

	if (x < 0)
		x = (JO_TV_WIDTH - (n * advance - scale)) / 2;
	if (glyph_first >= 0)
	{
		jo_set_gouraud_shading_colors(colour, colour, colour, colour);
		jo_sprite_enable_gouraud_shading();
		jo_sprite_change_sprite_scale_fixed((jo_fixed)scale << 16);
	}
	for (int i = 0; i < n && i < count; ++i)
		block_glyph(s[i], x + i * advance, y, scale, colour);
	if (glyph_first >= 0)
	{
		jo_sprite_restore_sprite_scale();
		jo_sprite_disable_gouraud_shading();
	}
}

// A number's digits into out (at most 3)
static void digits(int n, char *out)
{
	int k = 0;

	if (n < 0)
		n = 0;
	if (n >= 100)
		out[k++] = (char)('0' + n / 100);
	if (n >= 10)
		out[k++] = (char)('0' + n / 10 % 10);
	out[k++] = (char)('0' + n % 10);
	out[k] = '\0';
}

#define TEXT_COLOUR JO_COLOR_RGB(232, 226, 208)

/*
 * The title card: black; YORK typed on, a letter at a time; under it, typed on faster, where the
 * town lies on the disc (find_disc_range); black again before the town comes in
 */
static void draw_title(int steps)
{
	if (steps < 40 || steps >= YORK_TITLE_STEPS - 25)
		return;
	block_text("YORK", -1, 90, 4, TEXT_COLOUR, 1 + (steps - 40) / 8);
	if (steps >= 100)
		block_text(disc_range, -1, 130, 2, JO_COLOR_RGB(150, 146, 134), 1 + (steps - 100) / 2);
}

// --- The fight's HUD

#define BAR_Y 18
#define BAR_HEIGHT 8
#define BAR_WIDTH 120 // a full Grit's
#define BAR_EDGE 16

// One side's bar: its Grit (the frame, out of its full), its Wind in it (the fill)
static void draw_bar(const fight *f, int side)
{
	const int full = f->side[side].who->grit;
	const int grit = BAR_WIDTH * fight_grit(f, side) / full;
	const int wind = BAR_WIDTH * fight_wind(f, side) / full;
	const int x = side == 0 ? BAR_EDGE : JO_TV_WIDTH - BAR_EDGE - BAR_WIDTH;
	const jo_color fill = f->side[side].gassed ? JO_COLOR_RGB(90, 110, 150) : JO_COLOR_RGB(240, 196, 70);

	rect(x - 1, BAR_Y - 1, BAR_WIDTH + 2, BAR_HEIGHT + 2, JO_COLOR_RGB(70, 70, 76));
	rect(x, BAR_Y, BAR_WIDTH, BAR_HEIGHT, JO_COLOR_RGB(8, 8, 10));
	// Each grows from the outside edge in: Jamie's from the left, theirs from the right
	if (side == 0)
	{
		rect(x, BAR_Y, grit, BAR_HEIGHT, JO_COLOR_RGB(130, 30, 22));
		rect(x, BAR_Y + 2, wind, BAR_HEIGHT - 4, fill);
	}
	else
	{
		rect(x + BAR_WIDTH - grit, BAR_Y, grit, BAR_HEIGHT, JO_COLOR_RGB(130, 30, 22));
		rect(x + BAR_WIDTH - wind, BAR_Y + 2, wind, BAR_HEIGHT - 4, fill);
	}
	// The rounds won: a pip each, under the bar's outside end
	for (int r = 0; r < FIGHT_ROUNDS_TO_WIN; ++r)
	{
		const int px = side == 0 ? x + r * 10 : x + BAR_WIDTH - 6 - r * 10;

		rect(px, BAR_Y + BAR_HEIGHT + 4, 6, 4,
			 r < f->side[side].rounds ? JO_COLOR_RGB(240, 196, 70) : JO_COLOR_RGB(50, 50, 56));
	}
}

// A prompt's label: its button's letter (a mash: with a !), or a roll's quarter circle
static void prompt_label(const fight_prompt *p, int side, char *out)
{
	static const unsigned short buttons[6] = {FIGHT_PAD_A, FIGHT_PAD_B, FIGHT_PAD_C,
											  FIGHT_PAD_X, FIGHT_PAD_Y, FIGHT_PAD_Z};
	static const char names[6] = {'A', 'B', 'C', 'X', 'Y', 'Z'};

	out[0] = '?';
	out[1] = '\0';
	if (p->kind == FIGHT_PROMPT_ROLL)
	{
		// Down, then forward or back: on the screen, toward or away from the other (Jamie's
		// forward is right)
		const bool right = (p->button == FIGHT_PAD_FORWARD) == (side == 0);

		out[0] = 'v';
		out[1] = right ? '>' : '<';
		out[2] = '\0';
		return;
	}
	for (int i = 0; i < 6; ++i)
		if (p->button == buttons[i])
			out[0] = names[i];
	if (p->kind == FIGHT_PROMPT_MASH)
	{
		out[1] = '!';
		out[2] = '\0';
	}
}

// A side's prompts in a lock: the current one big over a flash (red wrong, green right), the next
// ones small beside it (not when a thumb's in their eye). Never how many are left. Through the
// lock's lead-in, dimmed: to read, not to press yet
static void draw_prompts(const fight *f, int side)
{
	const fight_racer *r = &f->lock.racer[side];
	const int shown = fight_prompts_visible(f, side);
	const int x = side == 0 ? 36 : JO_TV_WIDTH - 36 - 60;
	const int y = 150;
	char label[3];

	if (r->wrong > 0)
		rect(x - 6, y - 6, 60, 40, JO_COLOR_RGB(150, 20, 20));
	else if (r->right > 0)
		rect(x - 6, y - 6, 60, 40, JO_COLOR_RGB(20, 120, 50));
	prompt_label(&r->shown[0], side, label);
	block_text(label, x, y, 4, f->lock.lead > 0 ? JO_COLOR_RGB(140, 136, 124) : TEXT_COLOUR, 2);
	for (int k = 1; k < shown && k < FIGHT_PROMPTS_SHOWN; ++k)
	{
		const int sx = side == 0 ? x + 56 + (k - 1) * 28 : x - 28 - (k - 1) * 28;

		prompt_label(&r->shown[k], side, label);
		block_text(label, sx, y + 14, 2, JO_COLOR_RGB(140, 136, 124), 2);
	}
}

static void draw_fight_hud(const fight *f, int steps)
{
	char text[24];

	draw_bar(f, 0);
	draw_bar(f, 1);
	// The round's counter: whole seconds, no gauge
	digits(fight_seconds_left(f), text);
	block_text(text, -1, 12, 3, f->sudden_death ? JO_COLOR_RGB(220, 60, 50) : TEXT_COLOUR, 3);
	switch (f->phase)
	{
	case FIGHT_READY:
		if (f->phase_timer < FIGHT_READY_STEPS - 36)
		{
			text[0] = 'R', text[1] = 'O', text[2] = 'U', text[3] = 'N', text[4] = 'D', text[5] = ' ';
			digits(f->round, &text[6]);
			block_text(text, -1, 80, 4, TEXT_COLOUR, 8);
		}
		else
			block_text("FIGHT", -1, 80, 5, JO_COLOR_RGB(240, 196, 70), 5);
		break;
	case FIGHT_LOCK_RACE:
	{
		// The lock's counter: from 5.0, in tenths
		const int tenths = fight_lock_tenths(f);

		text[0] = (char)('0' + tenths / 10 % 10);
		text[1] = '.';
		text[2] = (char)('0' + tenths % 10);
		text[3] = '\0';
		block_text(text, -1, 96, 4, tenths <= 10 ? JO_COLOR_RGB(220, 60, 50) : TEXT_COLOUR, 3);
		// Its lead-in: the grab named (gold yours, red theirs), then GO
		if (f->lock.lead > FIGHT_LOCK_GO_STEPS)
		{
			static const char *const names[3] = {"ARM HOOK", "SCRUFF", "HEADLOCK"};
			const char *name = names[f->lock.move - FIGHT_ARM_HOOK];

			block_text(name, -1, 60, 4, f->lock.holder == 0 ? JO_COLOR_RGB(240, 196, 70) : JO_COLOR_RGB(220, 60, 50),
					   text_length(name));
		}
		else if (f->lock.lead > 0)
			block_text("GO", -1, 60, 5, JO_COLOR_RGB(240, 196, 70), 2);
		draw_prompts(f, 0);
		draw_prompts(f, 1);
		break;
	}
	case FIGHT_KO:
		// Jamie down, his get-up's not been used: tap A (how many's never shown)
		if (f->down_side == 0 && !f->getup_used && f->side[0].who->signature == FIGHT_SIG_SECOND_WIND)
		{
			if ((steps >> 3) & 1)
				block_text("TAP A", -1, 90, 5, JO_COLOR_RGB(240, 196, 70), 5);
		}
		else
			block_text("DOWN", -1, 90, 5, TEXT_COLOUR, 4);
		break;
	case FIGHT_ROUND_OVER:
	case FIGHT_OVER:
	{
		const int w = f->phase == FIGHT_OVER ? f->winner : f->round_winner;

		if (w >= 0)
		{
			const char *name = f->side[w].who->name;
			int n = 0;

			while (name[n] != '\0' && n < 12)
			{
				text[n] = name[n];
				++n;
			}
			text[n++] = ' ';
			text[n++] = 'W', text[n++] = 'I', text[n++] = 'N', text[n++] = 'S';
			text[n] = '\0';
			block_text(text, -1, 84, 3, w == 0 ? JO_COLOR_RGB(240, 196, 70) : JO_COLOR_RGB(200, 70, 60), n);
		}
		break;
	}
	default:
		break;
	}
}

void york_draw_hud(const york_scene *sc)
{
	static bool named = false; // the fighters' names are printed (the text layer keeps them)

	if (sc->phone != phone_prompted)
	{
		jo_printf(PHONE_COLUMN, PHONE_ROW, "%s", sc->phone ? PHONE_PROMPT : PHONE_CLEAR);
		phone_prompted = sc->phone;
	}

	jo_3d_set_depth_bias(-HUD_Z);
	if (sc->steps < YORK_TITLE_STEPS)
		draw_title(sc->steps);
	if (sc->fight != JO_NULL)
	{
		const char *you = sc->fight->side[0].who->name, *them = sc->fight->side[1].who->name;

		draw_fight_hud(sc->fight, sc->steps);
		if (!named)
		{
			jo_printf(2, 1, "%s", you);
			jo_printf(38 - text_length(them), 1, "%s", them);
			named = true;
		}
	}
	else if (named)
	{
		jo_printf(0, 1, "%s", "                                       ");
		named = false;
	}
	jo_3d_set_depth_bias(0);
}
