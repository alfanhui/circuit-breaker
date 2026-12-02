#ifndef __CD_PUZZLE_H__
#define __CD_PUZZLE_H__

#include <stdbool.h>
#include "cd_panel.h"

/*
 * The CD block's puzzle (docs/CD_BLOCK.md, "The puzzle, layer by layer"): what the panel's
 * controls mean. Pure C, unit-tested on the PC with a breadth-first solver (tests/test_cd_puzzle.c).
 * game/cd_panel.h knows the controls and how each answers a press, and nothing of this; this reads
 * what the panel says happened each step (its event, its values) and answers: the meters' values,
 * the parity grid's lamps, which controls work, and what came of it (cd_puzzle.result: for the
 * sound now, the window and the room's display later).
 *
 * The layers, each opening the next:
 *
 *  1. Power. Two capacitors, C1 (holds 7) and C2 (holds 11): charge either full, dump either, pour
 *     one into the other until it's empty or the other's full (the water jug problem, as it is).
 *     The laser fires from C2. The first time C2 holds exactly the read power (9), the laser's on
 *     and the rest of the panel comes alive. Until then only the power buttons work; after, only
 *     they don't: C2 stays at 9 for good, and the buttons go dark (the user, 2026-11-26: they're
 *     "not now part of the next section of the puzzle"). One jug puzzle, then the drive.
 *  2. Focus. The focus dial, and its S-curve meter: it swings one way short of focus, the other
 *     way past it, and reads 0 at focus, and again far off (the window's spot tells those apart).
 *  3. Seek and read. The sled (8 zones, the middle to the edge), the tracking jog (the track in
 *     the zone, from its start: it's back to 0 when the sled moves), the spindle (its speed: each
 *     zone needs its own, faster in the middle). Holding the focus lock till it's full is a read,
 *     where the pickup is.
 *
 * A read (the focus lock's hold done) is tested in this order, the first wrong thing its result:
 *
 *  - C2 over the read power: a flare; under it: the spot's dim, nothing read. (Neither can happen
 *    once the laser's on, as the power buttons are dead then and C2's at 9: kept first, so the
 *    check and the window still say the truth of any C2 a test gives them);
 *  - the focus off: a blur;
 *  - the spindle's speed wrong for the zone: the sectors smear;
 *  - nothing listed there (the drive only seeks to what the TOC lists, once it's been read);
 *  - else it reads what's there.
 *
 * (Over the power, C2 doesn't dump itself while you pour: the jug puzzle as it is. If it did, 9
 * couldn't be reached at all: it only ever held 0, 3 or 7: a breadth-first search in Python)
 *
 * What there is to read:
 *
 *  - The TOC, zone 0, track 0. It lists A and B, an address each (MSF: minutes, seconds, frames).
 *    B's is under the scratch: its sector reads with errors, the parity grid lights with its
 *    pattern, and the entry's garbage until the grid's put back to dark.
 *  - File A (zone 1), file B (zone 3), file C (zone 6). A file's zone and track are its address's
 *    minutes: 9 to a zone (the zones' plate: 00-08, 09-17 ...), its track the minutes from the
 *    zone's start. Every zone reads at the one power. (Until 2026-11-26 the outer zones 4 to 7 read
 *    at a second power, 2, and B's long read drained both capacitors, so C's read started a second
 *    jug puzzle from empty. Taken out with the power buttons going dead after power-on)
 *  - B is a directory (as a real disc's are): it lists C.
 *  - C runs under the scratch: its read stops twice at a damaged sector, the grid lit with that
 *    sector's pattern; repair it, hold the lock again, and the read goes on.
 *
 * The parity grid (4 x 4 lamps, a sector's crossed parity): pressing a lamp flips it, and its row
 * and column. Lit only while a sector waits for it, and only then do its lamps work; while one
 * waits, the focus lock's dead (the drive's correcting). Any pattern can be put out (the solver
 * proves it), each one way only.
 *
 * Each of the three files read loads a district of the city (later: its gate). All three: solved,
 * and the data buses to High Work RAM load (level.c, data_bus_add; the window's loop: cd_window.h)
 */

#define CD_PUZZLE_C1_SIZE 7
#define CD_PUZZLE_C2_SIZE 11
#define CD_PUZZLE_FOCUS 5		   // the focus dial's notch where the beam's focused (-8 to 8)
#define CD_PUZZLE_ZONE_TRACKS 9	   // tracks (minutes) to a zone
#define CD_PUZZLE_POWER 9		   // C2's charge the laser reads at (every zone)

// The files (and the bits of cd_puzzle.files)
enum
{
	CD_PUZZLE_FILE_A,
	CD_PUZZLE_FILE_B,
	CD_PUZZLE_FILE_C,
	CD_PUZZLE_FILES
};

// What came of this step (cd_puzzle.result)
typedef enum
{
	CD_PUZZLE_NOTHING,
	CD_PUZZLE_POWERED,	  // C2 at the read power for the first time: the laser's on, the panel's alive, the power's dark
	CD_PUZZLE_FLARE,	  // read over power (can't happen once powered: cd_puzzle.h)
	CD_PUZZLE_DIM,		  // read under power
	CD_PUZZLE_BLUR,		  // read out of focus
	CD_PUZZLE_SMEAR,	  // read at the wrong speed
	CD_PUZZLE_BLANK,	  // read where nothing's listed
	CD_PUZZLE_READ_TOC,	  // the TOC read (the first time, B's entry's damaged: the grid lights)
	CD_PUZZLE_READ_FILE,  // a file read (result_file)
	CD_PUZZLE_DAMAGED,	  // C's read stopped at a damaged sector: the grid's lit
	CD_PUZZLE_FLIPPED,	  // a parity lamp pressed: its row and column flipped
	CD_PUZZLE_REPAIRED,	  // the grid put out: the sector's read
	CD_PUZZLE_SOLVED	  // the third file read: all three
} cd_puzzle_result;

// Which sector waits for the grid (cd_puzzle.damage)
enum
{
	CD_PUZZLE_NO_DAMAGE,
	CD_PUZZLE_DAMAGE_TOC, // the TOC's entry for B
	CD_PUZZLE_DAMAGE_C1,  // C's first damaged sector
	CD_PUZZLE_DAMAGE_C2	  // and its second
};

typedef struct
{
	unsigned char c1, c2;	  // the capacitors' charges
	bool powered;			  // the laser's been on (layer 1 done: it stays done)
	bool toc;				  // the TOC's been read
	bool toc_repaired;		  // and its damaged entry put right
	unsigned char files;	  // the files read, a bit each (1 A, 2 B, 4 C)
	unsigned char damage;	  // the sector the grid waits for (CD_PUZZLE_NO_DAMAGE or one)
	unsigned char c_sectors;  // C's damaged sectors repaired (0 to 2)
	unsigned short grid;	  // the parity lamps lit, bit r * 4 + c (row by row from the top left)
	unsigned char result;	  // this step's (cd_puzzle_result)
	unsigned char result_file; // the file, for CD_PUZZLE_READ_FILE / SOLVED
} cd_puzzle;

// A file's (or a TOC entry's) address, as the TOC lists it
typedef struct
{
	unsigned char minutes, seconds, frames;
} cd_puzzle_msf;

// The start: both capacitors empty, nothing read, the panel dark but for the power
void cd_puzzle_init(cd_puzzle *z, cd_panel *p);

// One step, after cd_panel_step: reads the panel's event, answers it, and puts the panel's meters,
// lamps and live controls right. Sets z->result
void cd_puzzle_step(cd_puzzle *z, cd_panel *p);

// What a read (the focus lock's hold done) would give now, where the pickup is: a cd_puzzle_result,
// and the file for READ_FILE, DAMAGED and SOLVED. Changes nothing (the window shows it during the
// hold: game/cd_window.h); the read itself is this, then what comes of it
int cd_puzzle_check(const cd_puzzle *z, const cd_panel *p, int *file);

// A power button's move on the capacitors' charges (the water jugs' six moves): false, and nothing
// changed, if `control` isn't one. The puzzle's own moves, shared with bit (game/cd_bit.h), which
// looks ahead with them
bool cd_puzzle_jug(int control, unsigned char *c1, unsigned char *c2);

// The spindle's speed for a zone (the dial's notch)
int cd_puzzle_zone_speed(int zone);

// The S-curve meter's reading for the focus dial `error` notches past focus (-16 to 16)
int cd_puzzle_s_curve(int error);

// The lamps a parity lamp's press flips: itself, its row and its column (a mask of the grid's bits)
unsigned short cd_puzzle_cross(int lamp);

// A file's address, and where it is (its zone, its track in the zone)
cd_puzzle_msf cd_puzzle_file_address(int file);
int cd_puzzle_file_zone(int file);
int cd_puzzle_file_track(int file);

// Whether a file's listed yet (A and B once the TOC's read, B's entry repaired or not; C once B's
// read), and its address as it reads now (B's garbage until its entry's repaired). For the room's
// display (no text over the screen: docs/CD_BLOCK.md, "No prompts")
bool cd_puzzle_listed(const cd_puzzle *z, int file);
cd_puzzle_msf cd_puzzle_toc_entry(const cd_puzzle *z, int file);

// The grid's pattern for a damaged sector (CD_PUZZLE_DAMAGE_*)
unsigned short cd_puzzle_damage_pattern(int damage);

// All three read
bool cd_puzzle_solved(const cd_puzzle *z);

#endif
