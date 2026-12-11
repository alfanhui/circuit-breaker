#ifndef __YORK_H__
#define __YORK_H__

#include <stdbool.h>
#include "world.h"
#include "walker.h"
#include "fight.h"

/*
 * York (the lost game's save in Backup RAM: the SCRUFF design doc, docs/STORY.md). The prototype
 * (the user, 2026-12-08: "lets do prototype of the first fight and do the level design and walk
 * about sections. Add the starting effect"), first as Totnes; York since 2026-12-09 (the user: "I
 * think York is a better english town for this section of the game than totnes, its got the gates,
 * cobblee street, corners for helping performance. Adjust the level so its a bit more york like,
 * take inspiration from open maps. I still want some gradient on height"): at night, in the rain,
 * from Ouse Bridge up Micklegate to Micklegate Bar, with its five fights on the way.
 *
 * Its lie from OpenStreetMap (© OpenStreetMap contributors, ODbL) and its heights from EU-DEM:
 * Micklegate runs ~430 m from the bridge's west end to the Bar, bending right off Bridge Street and
 * then left round Holy Trinity up to the Bar, its side streets coming in at George Hudson Street,
 * Barker Lane and Trinity Lane, and Priory Street; it climbs ~8 m from the river, steepest off the
 * bridge, level along the top and down a little to the Bar. Here it's shorter (each straight's
 * sector ~12 m at the houses' scale: the street a little under half its length) and its climb
 * steeper, as the walk wants (the user: "different elevations, steeps and slopes").
 *
 * The place, south to north (+y is south, downhill; yaw 0 faces north, up the hill; +x is west:
 * north here is York's west-south-west, up Micklegate):
 *
 *   Ouse Bridge (sector 0): its deck over the river, its parapets, three stone arches each side
 *     (the middle one the widest). Jamie starts at its east end, facing up the town. Across the
 *     river behind him its far bank's houses; upstream at the river's bend the Minster's west front
 *     floodlit, its towers and the central tower behind them; downstream Clifford's Tower on its
 *     mound. Its east end comes out on the far bank's road, along the river in front of its houses:
 *     its traffic going by (york_traffic), as far as you go that way (the user, 2026-12-10: "If there
 *     are any openings, put a road with cars driving past so that the player cannot proceed - like
 *     in Shenmue"). Across it, Low Ousegate's mouth between the houses.
 *   The bridge's foot (sector 1): where Bridge Street meets North Street and Skeldergate, cobbled,
 *     a phone box, its lamps, houses round it. Down a flight of steps beside the bridge,
 *     Queen's Staith: the riverside's flags (York's river isn't tidal: no mud), its iron bollards.
 *     Shaz waits there (fight 1).
 *   Micklegate (sectors 2..17): one street up one hill, 16 sectors of 512, the houses' fronts
 *     Georgian brick, older brick, render, stone, and timber-framed with their upper floors jettied
 *     out over the pavement; some shops, each its own front. Not straight: four straights (reaches)
 *     of 4 sectors, each across from the last (YORK_REACH_X: right, then left, then left again, as
 *     Micklegate bends), joined by a little square (the last sector of each of the first three)
 *     where a side street comes in: up a straight, its end's a house front, never the whole street
 *     (the user, 2026-12-08: "Long views kill framerate.. we will need to consider tactical level
 *     design to prevent long draw distances, such as curves and junctions"). The fights' places
 *     are the squares: Kieran outside the boxing club (fight 2), Terry by the pub (3: Micklegate's
 *     known for its pubs), Dunc at the lane (4). Over the second square's roofs, Holy Trinity's
 *     tower.
 *   Micklegate Bar (sector 18): across the top of the street, its gatehouse of pale magnesian
 *     limestone, battlemented, a turret at each corner, floodlit; the city walls off either side on
 *     their grass banks, the houses stopping short of them. Zhou under it (fight 5). Through it,
 *     outside the walls, the banks going down again and Blossom Street's houses beyond, a terrace
 *     across its end.
 *
 * The street climbs the hill, not evenly (the user, 2026-12-08: "flat geometry is boring. We need
 * different elevations, steeps and slopes"): each straight its own steepness (YORK_RISE_0..3: steep
 * up off the bridge, easier, easier still, then down a little to the Bar), each square a level
 * landing between them. The walker only knows level floors, so it's strips YORK_STRIP long, each up
 * on the last by its straight's rise (never more than walker.h's 16); the drawn street's the true
 * slope through them (never more than 4 off). Up the second and third straights one pavement's
 * raised (YORK_RAISED): it keeps up its own easier slope behind a stone wall and railings, the road
 * climbing up to meet it at the top, a flight of steps up onto it from the square at its foot. Its
 * lamps and poles stand on the other side (a post on it would leave no way past).
 *
 * A straight's road's cobbled between its kerbs (York's setts: OpenStreetMap has them on Micklegate
 * itself), a drain in each gutter; its pavements are flagged, a kerb up (the walker steps up onto
 * them), the houses standing on them, the shops' stall risers weedy and grimed at their feet; a
 * street lamp a sector, on one side then the other, and up the east side telephone poles, wired on
 * up the street and across to the houses (the user, 2026-12-08). The squares and the bridge's foot
 * are cobbled all over, in small setts.
 *
 * The houses' roofs pitched up to a ridge, slate or pantile, chimney stacks on their party walls,
 * the narrow ones gable-fronted; some windows lit, front doors between the shops, hanging signs out
 * over the pavements. Near you (the sector you're in) each window's set back in its front: its
 * glass, its reveals (YORK_DETAIL_NEAR); the doors have their steps. The street lamps light pools
 * round them, on the cobbles and up the fronts, the dark between (each corner's darkness from the
 * lights: york_quad's dark, a gouraud table a face).
 *
 * The street lived in (the user, 2026-12-09): a K6 phone box at the bridge's foot, its glazing lit
 * from inside under its domed roof; five bicycles, against the staith's wall, a lamp post, a raised
 * pavement's railings, a square's lamp and the end terrace past the Bar; six cast iron litter bins
 * by the lamps; a puddle round every drain, and in the low places (the bridge's foot, the squares
 * where the straights come down into them, the bridge, under the Bar); and litter round you, blown
 * along the ground by the wind's gusts, now and then lifted, tumbling, piling against the walls
 * (york_litter: newspapers, crisp packets, leaves, each a sprite: a textured face). The puddles
 * water, not a picture of it: see-through, the wet stones under them, the sky's glow on them and
 * the drops' rings spreading across them (york_draw.c), each growing as the rain goes on
 * (york_puddle_grown)
 *
 * Each sector's faces (york_sector_quads) are what york_draw.c makes its meshes from, and what
 * the load-in brings in, nearest sector first (york_look): outlines, then flat colour, then the
 * textures, a face at a time up each sector (floors first, roofs last).
 *
 * Pure C, unit-tested on the PC (tests/test_york.c). input.c takes you in and out, and runs the
 * walk and the fights; york_draw.c draws it all
 */

#define YORK_SECTOR 512			// a sector's length along the street
#define YORK_STRIP 64			// the walker's level strips up the slope
#define YORK_RISE_0 8			// each strip's step up, up the first straight (1 in 8: off the bridge, steep)
#define YORK_RISE_1 7			// the second
#define YORK_RISE_2 3			// the third, to the top of the hill (Holy Trinity's)
#define YORK_RISE_3 (-2)		// the last, down a little to the Bar
#define YORK_STREET_HALF 180	// Micklegate's half width, front to front (~8 m)
#define YORK_KERB_OUT 120		// a straight's kerbs, out from its middle: its pavements from them to the houses
#define YORK_KERB 5				// their height (~11 cm)
#define YORK_FOOT_NORTH (-700)	// where Micklegate starts, off the bridge's foot
#define YORK_FOOT_HALF 560		// the bridge's foot's half width
#define YORK_BRIDGE_HALF 150
#define YORK_BRIDGE_SOUTH 700	// its east end: the far bank
#define YORK_STREET_SECTORS 16
#define YORK_BAR_Y (YORK_FOOT_NORTH - YORK_STREET_SECTORS * YORK_SECTOR) // its south face (in the town)
#define YORK_BAR_DEPTH 160
#define YORK_BAR_HALF 80		// its arch's half width
#define YORK_BAR_OPENING 240	// its height
#define YORK_BAR_TOP 520		// its battlements', over the street
#define YORK_BAR_WIDE 270		// its gatehouse's half width (wider than the street: the banks either side)
#define YORK_END_Y (YORK_BAR_Y - YORK_BAR_DEPTH - 560) // Blossom Street's as far as you go
#define YORK_STAITH_Z (-110)
#define YORK_WATER_Z (-130)
#define YORK_SECTORS 19
#define YORK_START_Y 520 // on the bridge, room behind for the camera before its east end

/*
 * The street's height at y (north of the bridge's foot): up each straight at its rise a strip,
 * level across each square. A constant expression (the fights' places are in a table)
 */
#define YORK_Y_OF(j) (YORK_FOOT_NORTH - (j) * YORK_SECTOR) // the street's sector j's south edge
#define YORK_CLIMB(rise) (3 * YORK_SECTOR * (rise) / YORK_STRIP) // up a straight of three sectors
#define YORK_SQUARE_Z(k) /* square k (0..2: the street's sectors 3, 7, 11) */                                          \
	(YORK_CLIMB(YORK_RISE_0) + ((k) > 0 ? YORK_CLIMB(YORK_RISE_1) : 0) + ((k) > 1 ? YORK_CLIMB(YORK_RISE_2) : 0))
#define YORK_STREET_Z(y)                                                                                               \
	((y) >= YORK_Y_OF(0)	? 0                                                                                        \
	 : (y) >= YORK_Y_OF(3)	? (YORK_Y_OF(0) - (y)) * YORK_RISE_0 / YORK_STRIP                                          \
	 : (y) >= YORK_Y_OF(4)	? YORK_SQUARE_Z(0)                                                                         \
	 : (y) >= YORK_Y_OF(7)	? YORK_SQUARE_Z(0) + (YORK_Y_OF(4) - (y)) * YORK_RISE_1 / YORK_STRIP                       \
	 : (y) >= YORK_Y_OF(8)	? YORK_SQUARE_Z(1)                                                                         \
	 : (y) >= YORK_Y_OF(11) ? YORK_SQUARE_Z(1) + (YORK_Y_OF(8) - (y)) * YORK_RISE_2 / YORK_STRIP                       \
	 : (y) >= YORK_Y_OF(12) ? YORK_SQUARE_Z(2)                                                                         \
							: YORK_SQUARE_Z(2) + (YORK_Y_OF(12) - (y)) * YORK_RISE_3 / YORK_STRIP)
// The raised pavements: up straight r (1 and 2, climbing), this side (0 west, 1 east), this much
// over the kerb at the straight's foot, nothing at its head (never more than the road climbs)
#define YORK_RAISED(r) ((r) == 1 ? 80 : (r) == 2 ? 48 : 0)
#define YORK_RAISED_SIDE(r) ((r) == 1 ? 0 : 1)
#define YORK_STEPS 6		 // the flight up onto one from the square at its foot
#define YORK_STEP_TREAD 20 // each step's

// The looks a face can have: textured ones first (in the order york_draw.c loads them), then flat
enum
{
	YORK_LOOK_COBBLES,
	YORK_LOOK_STAITH, // Queen's Staith's flags
	// The houses' fronts, a bay a face (a window in each)...
	YORK_LOOK_BRICK,
	YORK_LOOK_LIME,
	YORK_LOOK_CREAM, // render: its tint the house's (york_tints)
	YORK_LOOK_BLUE,
	YORK_LOOK_GEORGIAN, // Georgian brick: Flemish bond, its sash's gauged brick head
	YORK_LOOK_TUDOR,	// timber-framed
	// ... and the same, its window lit (YORK_LIT: in the same order)
	YORK_LOOK_BRICK_LIT,
	YORK_LOOK_LIME_LIT,
	YORK_LOOK_CREAM_LIT,
	YORK_LOOK_BLUE_LIT,
	YORK_LOOK_GEORGIAN_LIT,
	YORK_LOOK_TUDOR_LIT,
	YORK_LOOK_SHOP,
	YORK_LOOK_PAVE,	 // a pavement's flags, its kerbstones along one side
	YORK_LOOK_GRIME,	 // weeds and grime at a stall riser's foot (see-through but for them)
	YORK_LOOK_GRATE,	 // a drain
	YORK_LOOK_ASHLAR,	 // limestone blocks: the bridge's sides, the staith's, a raised pavement's wall, steps
	YORK_LOOK_WINDOW,	 // a window's glass, set back in its front (near you)
	YORK_LOOK_WINDOW_LIT,
	YORK_LOOK_FRONT_DOOR, // shut, on its front (its paint: its tint)
	YORK_LOOK_DOOR,		 // a lit doorway, open (the fights' places)
	YORK_LOOK_GABLE,		 // a gable's triangle over a front, limewashed (tinted the front's way)
	YORK_LOOK_RAIL,		 // iron railings, see-through between (far off, a line along their top)
	YORK_LOOK_WALLS,		 // magnesian limestone, floodlit: the Bar, the walls, Holy Trinity's tower
	YORK_LOOK_SIGN_SHIP,	 // hanging signs: they stand out in front of the walls
	YORK_LOOK_SIGN_KEY,
	YORK_LOOK_KIOSK,		 // the phone box's sides: a K6, its glazing lit from inside (its own light)
	YORK_LOOK_BIN,		 // a litter bin's side: cast iron, its gold band
	YORK_LOOK_BIKE,		 // a bicycle side on, leaning (see-through but for it)
	YORK_LOOK_PUDDLE,		 // rain lying on the cobbles: on the tile before it, half see-through, its rings moving
	YORK_LOOK_NEWS,		 // the litter the wind blows about (york_litter): a newspaper's sheet...
	YORK_LOOK_PACKET,		 // ... a crisp packet
	YORK_LOOK_LEAF,		 // ... a leaf
	// No face's: york_draw.c's own, round the lamps and under the people (see-through, drawn half so)
	YORK_LOOK_GLOW,	  // a lamp's halo in the rain
	YORK_LOOK_SHADOW, // the ground's shadow under someone
	/*
	 * The far bank's road, its tiles' markings (the user, 2026-12-10: "Add DVLA road markings (white
	 * line parkingnbays, bus stops, double yellow lines, traffic lights etc)"): its centre line and
	 * double yellow lines; at a side street's mouth; a crossing's approach, its zigzags and stop line;
	 * the crossing; a bus stop's box; a side street's give way (floors, all of them)
	 */
	YORK_LOOK_ROAD,
	YORK_LOOK_ROAD_JOIN,
	YORK_LOOK_ZIGZAG,
	YORK_LOOK_CROSSING,
	YORK_LOOK_BUS_BOX,
	YORK_LOOK_GIVE_WAY,
	/*
	 * The signs (and street signs: "street signs (parking signs, pedestrian access etc) around the
	 * road and in the city"), each a picture on the face before it (YORK_ON_PREVIOUS: a sign's
	 * back, a wall): a traffic signal's head (on green, lit); the crossing's box at the kerb (its red
	 * man lit); a bus stop's flag; Micklegate's PEDESTRIAN ZONE; a parking sign...
	 */
	YORK_LOOK_SIGNAL,
	YORK_LOOK_PUFFIN,
	YORK_LOOK_BUS_FLAG,
	YORK_LOOK_ZONE,
	YORK_LOOK_PARKING,
	// ... and the streets' name plates ("Add Street names on side of buildings, street posts and
	// lower level street name signs as found in britian"): tools/make_york.py's NAMES, in order
	YORK_LOOK_NAME_BRIDGE,
	YORK_LOOK_NAME_MICKLEGATE,
	YORK_LOOK_NAME_NORTH,
	YORK_LOOK_NAME_SKELDERGATE,
	YORK_LOOK_NAME_STAITH,
	YORK_LOOK_NAME_LOW_OUSEGATE,
	YORK_LOOK_NAME_SPURRIERGATE,
	YORK_LOOK_NAME_NESSGATE,
	YORK_LOOK_NAME_BARKER,
	YORK_LOOK_STONE, // (the first flat one)
	YORK_LOOK_SLATE,
	YORK_LOOK_PANTILE, // a roof's clay pantiles
	YORK_LOOK_WATER,
	YORK_LOOK_FLOODLIT, // floodlit stone, far off: the Minster, Clifford's Tower
	YORK_LOOK_RED,  // the phone box's roof
	YORK_LOOK_DARK, // the lane's gate, the yard's
	YORK_LOOK_MOUND,	// grass at night: the walls' banks, Clifford's Tower's mound
	// A shopfront's paint: its fascia, its cheeks
	YORK_LOOK_GREEN,
	YORK_LOOK_OXBLOOD,
	YORK_LOOK_NAVY,
	YORK_LOOK_BLACK,
	YORK_LOOK_PUTTY,
	YORK_LOOK_KERB,
	YORK_LOOK_REVEAL,	 // a window's reveals, in its front
	YORK_LOOK_CHIMNEY, // a stack, sooty
	YORK_LOOK_TARMAC,  // the far bank's road, wet
	YORK_LOOK_PAINT,   // a white line on the cobbles: Low Ousegate's parking bays (on the tile before it)
	// The traffic's own (york_car_quads): a car's paint (and the others' paints above), its lamps
	YORK_LOOK_SILVER,
	YORK_LOOK_WHITE,
	YORK_LOOK_TAIL,	  // a tail lamp, lit
	YORK_LOOK_HEADLAMP, // a headlamp, lit
	YORK_LOOK_CAR_GLASS, // a car's glass: the dusk's sky in it (a house's window's dark: the cars went by as shadows)
	// The street's furniture: stands out in front of the walls
	YORK_LOOK_LAMP, // a lamp's lantern, lit
	YORK_LOOK_IRON, // its post, a sign's bracket
	YORK_LOOK_WOOD, // a telephone pole
	YORK_LOOK_WIRE, // its wires: a line, from a face's first corner to its second
	YORK_LOOKS
};
#define YORK_TEXTURES YORK_LOOK_STONE
#define YORK_FRONTS 6 // the fronts' looks, YORK_LOOK_BRICK on
#define YORK_LIT(look) ((look) + YORK_FRONTS)
#define YORK_IS_FRONT(look) ((look) >= YORK_LOOK_BRICK && (look) < YORK_LOOK_SHOP)
// A picture with nothing round it (see-through): never a flat colour (that'd be its whole face)
#define YORK_SEE_THROUGH(look)                                                                                       \
	((look) == YORK_LOOK_BIKE || (look) == YORK_LOOK_PUDDLE || ((look) >= YORK_LOOK_NEWS && (look) <= YORK_LOOK_LEAF))
// Each look's flat colour (0xRRGGBB): the load-in's flat pass, and far off
extern const unsigned int york_look_colour[YORK_LOOKS];

/*
 * A face's tint and light, VDP1's gouraud: how far each of red, green and blue is taken down from
 * the texture's or the flat colour's own (of 16: VDP1 adds a table's corner, 16 nothing, to each;
 * over 16 it'd wrap round to dark). A tint for the whole face (a house's paint, a door's), and each
 * corner's darkness: 0 under a lamp, YORK_DARK at most (blue a third less: the night's)
 */
enum
{
	YORK_TINT_NONE,
	YORK_TINT_PINK,
	YORK_TINT_SAGE,
	YORK_TINT_OCHRE,
	YORK_TINT_RED, // a gable over brick
	YORK_TINT_STONE,
	YORK_TINT_BLUE,
	YORK_TINT_GREY,
	YORK_TINT_DOOR_RED, // (oxblood)
	YORK_TINT_DOOR_GREEN,
	YORK_TINT_DOOR_NAVY,
	YORK_TINT_DOOR_BLACK,
	YORK_TINTS
};
extern const unsigned char york_tints[YORK_TINTS][3];
#define YORK_DARK 7

/*
 * A face: four corners in the world (top left, top right, bottom right, bottom left as seen from
 * the front: a texture's way up), its look, its turn in the load-in's sweep up the sector (0, the
 * floor, first), whether it's a floor (drawn under everything else: no z-buffer; a kerb's face
 * too), whether it's
 * seen from its front only (a wall that goes down past a floor's edge, the staith's, the bridge's
 * sides, which from behind would show through that floor; a shopfront's cheeks and top) and which
 * way the row of houses it's part of faces (YORK_FACING_...): seen only from that side of it
 * (york_draw.c leaves out a row whose backs are to the camera). A drain, a stall riser's weeds and
 * a front door are pictures on the face before them (the road's tile, the shop's window, the bay's
 * front): drawn just after it. Its tint and each corner's darkness (york_tints); whether it's
 * drawn only near you, or from everywhere (YORK_DETAIL_...)
 */
typedef struct
{
	short x[4], y[4], z[4];
	unsigned char look;
	unsigned char rank;
	unsigned char floor;
	unsigned char one_sided;
	unsigned char facing;
	unsigned char tint;
	unsigned char dark[4];
	unsigned char detail;
} york_quad;
#define YORK_FACING_NONE 0
#define YORK_FACING_PX 1 // its fronts face +x (west), seen from there
#define YORK_FACING_NX 2
#define YORK_FACING_PY 3 // south
#define YORK_FACING_NY 4
#define YORK_DETAIL_NONE 0
#define YORK_DETAIL_NEAR 1	// only in the sector you're in: a window's set back in its front (its front's
								// picture has the window cut out there), a door's step
#define YORK_DETAIL_SKYLINE 2 // over the roofs from anywhere (none in York: the Minster and Clifford's Tower
							  // are the bridge's sector's, Holy Trinity's tower its square's)
#define YORK_RANKS 7

/*
 * A sector's faces into out (max of them at most): how many. With out JO_NULL / NULL, only the
 * count (to size the meshes)
 */
int york_sector_quads(int sector, york_quad *out, int max);
/*
 * A picture on the face before it (a drain on the road's tile, a stall riser's weeds, a door on its
 * front, a puddle, a sign on its back or its wall, a line painted on the cobbles): drawn just after
 * that face, whatever's in front of it (york_draw.c), so the face before it in a sector's list is
 * always the one it's on (and of its rank)
 */
#define YORK_IS_SIGN(look) ((look) >= YORK_LOOK_SIGNAL && (look) <= YORK_LOOK_NAME_BARKER)
#define YORK_ON_PREVIOUS(look)                                                                                      \
	((look) == YORK_LOOK_GRIME || (look) == YORK_LOOK_GRATE || (look) == YORK_LOOK_FRONT_DOOR ||                \
	 (look) == YORK_LOOK_DOOR || (look) == YORK_LOOK_PUDDLE || YORK_IS_SIGN(look) || (look) == YORK_LOOK_PAINT)
/*
 * A sector's faces as they're drawn far off (york_draw.c: three sectors or more from you, every
 * face a flat colour in the haze), in place: how many are left. Gone: what's drawn only near you,
 * what's too small to see from there (a drain, a puddle, a stall riser's weeds, posts and
 * brackets), and the tops over everyone's heads (a flat face looking up, all of it higher than
 * YORK_FAR_TOP: seen only from above). The floors, the roofs and the river each joined with their
 * neighbours wherever two make one flat quad: the same look, tint, rank and the rest, sharing a
 * whole edge, the edges either side of it running straight on, the lamps' light the same along
 * it (a pool of it keeps its tiles).
 * Nothing that stands in front of those is sorted against them (the floors and the river are drawn
 * under everything; a roof's stacks stand behind it), so a bigger face changes nothing in front
 * of it. A face with a picture after it (YORK_ON_PREVIOUS) isn't joined into the face before
 * it, and the rest keep their order: each picture still follows its face
 */
#define YORK_FAR_TOP 250
int york_far_quads(york_quad *q, int n);
// The sector a point's in (by its y)
int york_sector_of(int y);
// How dark a point is: 0 under a lamp, YORK_DARK out of every light's reach (a face's corners')
int york_dark_at(int x, int y, int z);

/*
 * The lamps' lanterns: the street's lamps, the squares', the bridge's foot's, the staith's, the far
 * bank's, the Bar's lantern in its arch and Blossom Street's. What their light does past the faces'
 * darkness is york_draw.c's: its streak in the wet street toward you, its halo, the rain bright in
 * it, the people's shadows away from it. Each lantern's middle (x, y, z) and the ground under it
 */
#define YORK_LAMPS_MAX 24
typedef struct
{
	short x, y, z;
	short ground;
} york_lamp;
// Into out (max at most): how many, south to north
int york_lamps(york_lamp *out, int max);
// The lamp nearest (x, y) (on the ground, whole units) of those in lamps: its index (-1: none)
int york_lamp_nearest(const york_lamp *lamps, int count, int x, int y);

/*
 * Micklegate's doglegs: reach r (0..3) of the street runs up the middle at YORK_REACH_X(r), each
 * across from the last as Micklegate bends (OpenStreetMap: off Bridge Street it bears right, ~40 m
 * off the bridge's line by Holy Trinity, then curves left, ~60 m the other side of it at the Bar).
 * The squares between them are the street's sectors 3, 7 and 11, each as wide as both reaches'
 * streets and the jog between them, at least YORK_JOG_MIN (more than a street across: up a
 * straight its end's a house front)
 */
#define YORK_JOG_MIN 400
#define YORK_REACH_X(r) ((r) == 1 ? -700 : (r) == 2 ? -280 : (r) == 3 ? 400 : 0)
// Whether the street's sector j (0..15) is a square
bool york_square(int j);
// The street's middle (x) in its sector j (0..15; past them, the Bar's): a square's, the reach's below it
int york_street_x(int j);
// The sectors that can be seen from sector s, first to last (all of them in between): its
// straight, the squares at its ends, and round a square's corner only from its next sector
void york_seen(int s, int *first, int *last);
// Its middle, along the street (y)
int york_sector_middle(int sector);

// What you can walk on: the bridge, its foot, the steps down to the staith and the staith, Micklegate's
// strips, through the Bar; walls round it all
bool york_area(walker_area *a);
// The street's surface where you stand (the slope: what's drawn), whole units
int york_ground(int x, int y);
// Where Jamie starts: on the bridge, facing up the town (yaw 0)
world_point york_start(void);

/*
 * The load-in (the doc's "The town builds itself"): step counts from its start. A face's look at
 * that step: 0 nothing yet, 1 its outline, 2 flat colour, 3 textured. distance: its sector's from
 * Jamie's (sectors); rank its own (floors first)
 */
#define YORK_TITLE_STEPS 210 // black, then the card: YORK, and under it where it lies on the disc
/*
 * Drawn out (~10 seconds; it was 4) and yours before it's done: walking from YORK_HANDOVER_STEPS
 * before its end, the far sectors still coming in (the user, 2026-12-10: "The loading effect at the
 * start of this game needs to be more drawn out (slower). The player should be able to move a few
 * secounds by the time the effect finishes")
 */
#define YORK_RING_STEPS 20	   // each sector further out starts this much later
#define YORK_FLAT_STEPS 70	   // from its outline to flat
#define YORK_TEXTURE_STEPS 70 // from flat to textured
#define YORK_RANK_STEPS 7	   // each rank up the sector a little later
#define YORK_HANDOVER_STEPS 180 // you walk this long before it's over (3 seconds), the camera down by then
#define YORK_LOOK_NONE 0
#define YORK_LOOK_OUTLINE 1
#define YORK_LOOK_FLAT 2
#define YORK_LOOK_TEXTURED 3
int york_look(int step, int distance, int rank);
// The step a sector's at now: as from where you came in (york_start), you being in sector here
// since (walking on before it's over, nothing goes back a step)
int york_load_for(int step, int sector, int here);
// Steps until every sector's textured (then the rain arrives)
int york_load_steps(void);

/*
 * The phone box: York's way out when you'd leave it unfinished (the user, 2026-12-10: "The
 * telephone booth needs to be usable. - this is how the player will exit the level when not
 * wanting to complete this section"). At its door (its south side, toward the bridge you came up
 * from), facing it: A, and he's in it, the town unloads round it in reverse (the rain first, the
 * far end, the street, the box's own square last), and you're back in Backup RAM's kept state,
 * York's save unfinished (input.c)
 */
bool york_at_phone(int x, int y, int yaw);
#define YORK_UNLOAD_SPEED 2 // the load-in's steps a step, in reverse

// The fights on the way up, in order
#define YORK_STOPS 5
typedef struct
{
	const fight_fighter *who;
	short x, y, z;	// the middle of the fight's line (it runs along x), on the ground
	short half;		// the line's half length
	short wait_x;	// where they wait for you (y: the line's)
	short reach_y;	// you reach it going north past this (or onto the staith, for the first)
	unsigned short seed;
} york_stop;
extern const york_stop york_stops[YORK_STOPS];
// Whether you, there (feet at z), have reached the stop
bool york_stop_reached(int stop, world_point feet, int z);

/*
 * The third person camera: how far back from Jamie's eye it can go, up to YORK_CAMERA_BACK,
 * along the way he faces, without going into a house (a roof higher than the camera, at the point
 * or YORK_CAMERA_CLEAR round it): in a narrow street it mustn't swing into the shop fronts
 */
#define YORK_CAMERA_BACK 130
#define YORK_CAMERA_CLEAR 24
int york_camera_back(const walker_area *a, world_point feet, int yaw, int camera_z);
// The way up from a run to a rise (ANGLE, + up): a camera's pitch to something above or below it
int york_angle(int rise, int run);

/*
 * The flights of steps: the staith's down from the bridge's foot, and up onto the two raised pavements.
 * Each runs along y, from its foot (its first riser, foot_y) up its risers to its head; across it
 * (x) from x_lo to x_hi, climbed in its lane (clear of its walls, the railings, the houses)
 */
#define YORK_FLIGHTS 3
typedef struct
{
	short x_lo, x_hi;
	short lane_lo, lane_hi;
	short foot_y;
	signed char up; // the way up it along y: -1 north, 1 south
	unsigned char risers;
	short tread;
	short z_foot, z_head;
	bool from_head;	  // its treads' heights rounded from its head down (the staith's), not its foot up
	signed char open; // its open side, where the climb's camera stands: -1 past x_lo, 1 past x_hi
} york_flight;
void york_flight_get(int k, york_flight *f);
// Tread j's height: 0 its foot's ground, 1 its first tread, ..., risers its head's ground (and on)
int york_flight_z(const york_flight *f, int j);

/*
 * Climbing one, as Shenmue's stairs (the user, 2026-12-09: "a defined animation for those steps,
 * where the player can continue forward, stop, or go backwards to get off steps. No steps can be
 * gone diagonagally since the animation takes over. lock camera in place. Allow running to speed
 * up. Ensure footing is placed on each step"). Come onto a flight's treads any way (from its foot,
 * its head, or its side) and the climb takes the walk over: square to the flight, in its lane,
 * a foot on each tread in turn, the other passing it to the next. Forward held, on a stair at a
 * time (quicker running); let go, he finishes the stair he's on and stands, a foot on each of two
 * treads; back pressed, he turns about on them and goes the other way. Off its foot or its head,
 * a tread's length on, the walk's his again.
 *
 * Where he is along it: p, in treads from its foot (0 its foot's ground, 1 its first tread, ...,
 * risers its head's ground), his middle between his feet: stood, a foot on each of two treads, p's
 * a half (p2 = 2p, odd). A stair: p a whole tread on, his planted foot on the tread between, the
 * other from the tread behind to the one ahead. t through it, 0..1024
 */
#define YORK_CLIMB_STAIR 18	  // steps a stair, walking (a tread in 0.3 s)
#define YORK_CLIMB_RUN_STAIR 11 // running
#define YORK_CLIMB_TURN 18	  // a turn about, stood on two treads
/*
 * The camera while he climbs (york_climb_camera): behind him, as walking (the user, 2026-12-09:
 * "The camera goes to the side profile of character when going up stairs, it must remain behind
 * the player: but angle up or down to get a slightly better perspective when on stairs"). This far
 * back along the flight; over the flight's line there (its treads' slope, the ground past its ends)
 * by at least CLEAR, clear of the treads between; and no lower than LIFT under his chest (AIM up
 * from his feet). Going up, that's under him on the treads behind, looking up at him (~15
 * degrees); going down, over them, looking down the flight (as steep as it is: ~40 degrees on the
 * quay's). Turned to his chest. Turning about, it goes round him by the flight's open side, no
 * further out to that side than SIDE (over the flight still: at the quay's head, its edge's low
 * wall is beside it), and up to OVER higher half way round (over a raised pavement's railing, by
 * its flight's head)
 */
#define YORK_CLIMB_CAMERA_BACK 120
#define YORK_CLIMB_CAMERA_SIDE 60
#define YORK_CLIMB_CAMERA_OVER 30
#define YORK_CLIMB_CAMERA_CLEAR 50
#define YORK_CLIMB_CAMERA_AIM 44
#define YORK_CLIMB_CAMERA_LIFT 30
typedef struct
{
	signed char flight;		// YORK_FLIGHTS: which (-1: not on one)
	signed char way;		// 1 up it, -1 down: the way he faces
	short p2;				// where the stair he's on started (or where he stands): 2 p, odd
	short t;				// through it, 0..1024 (0: stood)
	bool moving;			// on a stair now
	bool turn_wanted;		// back pressed mid-stair: he turns about once he's on it
	unsigned char turn;		// steps left of a turn about
	unsigned char upper;	// the foot on the higher of his two treads (0 left, 1 right)
	int x;					// his line across it, easing into its lane
	int yaw;				// where he faces (ANGLE), easing square to it
} york_climb;
/*
 * Whether the walker, at (x, y) with feet at z, moving (dx, dy) this step and facing yaw, is on a
 * flight's treads (or at its edge): if it is, the climb's begun (c), the way he was going
 */
bool york_climb_start(york_climb *c, int x, int y, int z, int dx, int dy, int yaw);
// One step: forward held, on; back pressed (a press, not held), turn about; run held, quicker.
// false once he's off it: walk on from where he is (york_climb_where)
bool york_climb_step(york_climb *c, bool forward, bool back, bool run);
// Where he is: his middle on the ground (x, y), his body's height, where he faces
void york_climb_where(const york_climb *c, int *x, int *y, int *z, int *yaw);
// His feet (boxman_pose_steps): each forward of his middle, up from his body's height (x BOXMAN_SUB)
void york_climb_feet(const york_climb *c, int foot_y[2], int foot_z[2]);
// The camera (YORK_CLIMB_CAMERA_BACK): where it is, which way it faces (yaw), how far down (pitch:
// + down, - up), all ANGLE
void york_climb_camera(const york_climb *c, int *x, int *y, int *z, int *yaw, int *pitch);

/*
 * The rain: drops round your eye, falling, splashing, falling again. It arrives last (the load-in's
 * done): the drops come in a few a step until all are falling
 */
#define YORK_DROPS 96
#define YORK_RAIN_TOP 160
#define YORK_RAIN_RADIUS 256 // a power of two: a mask picks the place
#define YORK_RAIN_SPEED 9
#define YORK_DROP_LENGTH 14
#define YORK_SPLASH_STEPS 6
typedef struct
{
	short x, y, z;		  // its lower end (z: the world's)
	unsigned char splash; // > 0: it's hit the ground, a splash for this many more steps
} york_drop;
typedef struct
{
	york_drop drops[YORK_DROPS];
	unsigned int seed;
	int falling; // how many are in play (the rain arriving)
} york_rain;
void york_rain_init(york_rain *r, unsigned int seed);
// One step round eye (its ground: ground_z): arriving, a few more drops join in; not (in the phone
// box, the town going), each that lands is gone
void york_rain_step(york_rain *r, world_point eye, int ground_z, bool arriving);

/*
 * The puddles grow as it rains: how far across each is (of 1024: as big as it's put) this many
 * steps since the rain came. The water comes at a steady rate, so its area grows steadily: a tenth
 * of it to begin with (a third across), all of it YORK_PUDDLE_STEPS on (ten minutes: 60 a
 * second). Each puddle's picture its rings spreading (YORK_PUDDLE_FRAMES of them in turn, each
 * YORK_PUDDLE_FRAME_STEPS: york_draw.c)
 */
#define YORK_PUDDLE_STEPS 36000
#define YORK_PUDDLE_FRAMES 6
#define YORK_PUDDLE_FRAME_STEPS 5
int york_puddle_grown(int steps);

/*
 * The wind at a place, a step since you came in: the way it blows and how hard (x16 a step). Off
 * the river, up the town and to the west (the rain slants with it: york_draw.c), from near still
 * to gusts that carry the litter faster than you walk, each gust travelling up the street
 */
#define YORK_WIND_CALM 8
#define YORK_WIND_GUST 52
void york_wind(int steps, int x, int y, int *wx, int *wy);

/*
 * The storm over the town (docs/BACKLOG.md, "Lightning and thunder"): every minute or two once the
 * rain's come (the first sooner), a flash, flickering over a few steps (the whole screen lit:
 * york_draw.c, VDP2's colour offset), as bright as it's near (far 0: overhead, to 3: over the
 * Vale); its thunder heard a second or so after for each step of far, fainter and lower. The
 * same storm every time for a seed. york_storm_step: what's heard this step, the thunder's far + 1
 * (0: nothing)
 */
#define YORK_STORM_FIRST 1200 // steps after the rain's come (20 s), and a random as much again
#define YORK_STORM_EVERY 3600 // then each a minute after the last, and up to a minute more
#define YORK_FLASH_STEPS 9	// a flash's flicker
#define YORK_FLASH_FULL 255 // its light overhead (VDP2's offset: every colour this much brighter)
#define YORK_FARS 4
#define YORK_THUNDER_AFTER 50 // steps for each far (and 40, and a random up to 30 more)
typedef struct
{
	unsigned int seed;
	int wait;	  // steps till the next flash
	int flash;	  // steps into the flash going on (-1: none)
	int far;	  // the last flash's
	int thunder;  // steps till its thunder's heard (-1: none on its way)
} york_storm;
void york_storm_init(york_storm *s, unsigned int seed);
// One step: raining (the rain's come, and you're out in it: not in the phone box)
int york_storm_step(york_storm *s, bool raining);
// The flash's light this step: 0 (none) to YORK_FLASH_FULL
int york_storm_light(const york_storm *s);

/*
 * How sheltered a place is from the rain (the rain heard there: sound.c): 0 out in it; under a
 * timber-framed house's jettied upper floors (on the pavement, close to its front) YORK_SHELTER_EAVES;
 * through Micklegate Bar's arch YORK_SHELTER_FULL
 */
#define YORK_SHELTER_EAVES 128
#define YORK_SHELTER_FULL 256
int york_shelter(int x, int y);

// The pub's front door (Terry's square's: the fight's place), on its step (whole units)
void york_pub_door(int *x, int *y);

/*
 * The shops' hanging signs (docs/BACKLOG.md, "The hanging signs swinging in the gusts"): each
 * board hangs from its iron bracket out over the pavement. The brackets are in their sectors'
 * faces; the boards aren't (york_draw.c swings them in the wind, york_wind's). A board's top edge
 * from (x0, y0) by the front to (x1, y1) out over the pavement, at top; how high it is; its look;
 * the way it swings (sx, sy: its row's, across the board). South to north
 */
#define YORK_SIGNS_MAX 16
typedef struct
{
	short x0, y0, x1, y1, top, high;
	signed char sx, sy;
	unsigned char look;
} york_sign;
int york_signs(york_sign *out, int max);

/*
 * The litter round you, blown about by the wind (as Half-Life 2's and GTA III's streets: the user,
 * 2026-12-09). Each scrap lies where the wind left it till a gust's strong enough to move it (a
 * leaf the least, a newspaper the most), slides along the ground with it, turning, flipping over;
 * the strongest lift it, tumbling, and it flutters down again. Walls, kerbs too high for it, bins
 * and railings stop it (the walker's area: it piles against them); off a kerb or down the steps,
 * it falls. Kept within YORK_LITTER_RADIUS of you: one blown or left further than that comes in
 * on the far side, somewhere there's ground. It arrives with the rain, a scrap at a time
 */
#define YORK_SCRAPS 10
#define YORK_LITTER_RADIUS 384
#define YORK_LITTER_ROOFS 160 // the area's roofs near enough to matter (the most there are: tested)
#define YORK_SCRAP_ROOFS 16	// a scrap's own: the roofs round it (more there, all those round you)
enum
{
	YORK_SCRAP_NEWS, // (in the looks' order: YORK_LOOK_NEWS + its kind)
	YORK_SCRAP_PACKET,
	YORK_SCRAP_LEAF,
	YORK_SCRAP_KINDS
};
typedef struct
{
	int x, y, z;		  // its middle, x16 (z: its underside's height)
	short vx, vy, vz;	  // x16 a step
	unsigned short spin;  // the way its long side lies (ANGLE)
	unsigned short flip;  // turned over its long side (ANGLE: 0 face up, 0x8000 face down)
	short spin_v, flip_v; // ANGLE a step
	short floor;		  // the ground under it (whole units)
	unsigned char kind;
	unsigned char stuck; // how long it's been pinned against something (up 2 a step blocked, down 1 not)
	bool hidden;		 // nowhere to come in yet (the far side all houses): tried again next step
	// Its own roofs (the area's rectangles round it: all a move of its tests), found round where it
	// was (whole units); found again once it's gone a little way from there. More than
	// YORK_SCRAP_ROOFS round it: roof_count's one more, and those round you are tested
	short roofs_x, roofs_y;
	unsigned char roof_count;
	short roofs[YORK_SCRAP_ROOFS];
} york_scrap;
typedef struct
{
	york_scrap scraps[YORK_SCRAPS];
	unsigned int seed;
	int steps; // since you came in: the wind's
	int count; // in play (arriving)
	short roofs[YORK_LITTER_ROOFS]; // the area's roofs near you: what it lies on and piles against
	int roof_count;					  // (-1: not found yet)
	world_point roofs_round;		  // where they were found round
	int placings;					  // placed this step (one a step: each tests all the roofs round you)
} york_litter;
void york_litter_init(york_litter *l, unsigned int seed);
// One step round you (round): the wind blows it about the area's ground. Arriving, a scrap more
// every few steps till all are in
void york_litter_step(york_litter *l, const walker_area *a, world_point round, bool arriving);
// Its four corners (whole units: a face, top left first), its kind's size, lying or tumbling
void york_scrap_corners(const york_scrap *s, int x[4], int y[4], int z[4]);


/*
 * The far bank's traffic: the road along the river in front of its houses, past the bridge's east
 * end (as far as you go that way: the bridge's end is its kerb). Two lanes, keeping left: toward
 * the houses going west (+x), by the river going east. Each lane's cars come down the side street
 * at one end (from far up it, where it can't be seen from anywhere you can stand: its outer side a
 * long wall past the last house), turn onto the road, go along it past the bridge and turn up the
 * side street at the other end, out of sight again. Saloons, hatchbacks, a van now and then. A
 * step's cars are worked out from the step alone: each lane's timetable, the two in step round
 * and round (YORK_TRAFFIC_PERIOD), set so that no two cars ever meet where the lanes cross (a car
 * by the river turning across the other lane into a side street: tests/test_york.c tries every
 * step of it). The same every time, nothing to keep
 */
#define YORK_ROAD_NEAR (YORK_BRIDGE_SOUTH + 12)	  // the road, from the river's parapet...
#define YORK_ROAD_FAR (YORK_BRIDGE_SOUTH + 262)	  // ... to the kerb across it
#define YORK_FAR_FRONTS (YORK_ROAD_FAR + 38)	  // the houses' fronts, behind their pavement
#define YORK_SIDE_X 1030						  // the side streets' middles (east -, west +)...
#define YORK_SIDE_HALF 130						  // ... their half width...
#define YORK_SIDE_END (YORK_FAR_FRONTS + 1120)	  // ... and how far up them they go
#define YORK_TRAFFIC_PERIOD 1440				  // steps: 48 seconds, then the same again
#define YORK_CARS_MAX 10						  // on the road at once, both lanes
enum
{
	YORK_CAR_SALOON,
	YORK_CAR_HATCH,
	YORK_CAR_VAN,
	YORK_CAR_KINDS
};
typedef struct
{
	int x, y;				   // its middle, on the road
	int fx, fy;				   // the way it faces (x1024)
	int lane;				   // 0 west, toward the houses; 1 east, by the river
	unsigned char kind, paint; // (paint: its body's look)
} york_car;
// The cars on the road at this step (since you came in): how many (max at most), into out
int york_traffic(int steps, york_car *out, int max);
// Its length and width; how far along its lane's way a car is d steps after it comes out, and
// where it is then (york_traffic's), and how many steps its way takes
void york_car_size(int kind, int *length, int *width);
void york_lane_place(int lane, int steps, york_car *c);
int york_lane_steps(int lane);
// A car's faces (its body and its glass, its lamps): how many, into out
#define YORK_CAR_FACES 16
int york_car_quads(const york_car *c, york_quad *out);

#endif
