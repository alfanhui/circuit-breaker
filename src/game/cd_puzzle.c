#include "cd_puzzle.h"

/*
 * The numbers (cd_puzzle.h has the rules). Chosen with a breadth-first search over each layer
 * (Python first, then tests/test_cd_puzzle.c against this code):
 *
 *  - C1 7, C2 11, the power 9: 16 presses at the fewest from empty (not the textbook 3 and 5,
 *    whose 4 is 6 presses).
 *  - The parity patterns need 6, 7 and 8 presses (any 4 x 4 pattern needs 0 to 16, most 7 to 9).
 *
 * No division anywhere: the zones' tables are constants, the S curve's a table, the grid's flips
 * a table of masks (no shift by a variable: AGENTS.md)
 */

// The spindle's speed (a notch of the dial, 0 to 15) for each zone: CLV, faster in the middle. Not
// in a line, so it's found by looking (the window: the sectors smear until it's right), not worked out
static const signed char zone_speed[8] = {14, 12, 11, 9, 8, 7, 5, 4};

// The files' addresses (MSF), and from them their zones and tracks: minutes 9 to a zone
static const cd_puzzle_msf file_address[CD_PUZZLE_FILES] = {
	{13, 24, 51}, // A: zone 1 (09-17), track 4
	{32, 7, 12},  // B: zone 3 (27-35), track 5
	{60, 41, 30}  // C: zone 6 (54-62), track 6
};
static const unsigned char file_zone[CD_PUZZLE_FILES] = {1, 3, 6};
static const unsigned char file_track[CD_PUZZLE_FILES] = {4, 5, 6};

// What B's TOC entry reads as while its sector's damaged
static const cd_puzzle_msf garbage = {88, 88, 88};

/*
 * The damaged sectors' patterns on the grid (bit r * 4 + c). Shown row by row from the top:
 *
 *   TOC (6 presses)   C's first (7)   C's second (8)
 *       . # . #          # . . .         . # # #
 *       # . # .          . . . #         . # . .
 *       . # . .          . . # #         . # # #
 *       . # . .          # . . .         # . . .
 */
static const unsigned short damage_pattern[4] = {0, 0x225A, 0x1C81, 0x1E2E};

/*
 * The S curve (a focus error signal): the needle against the dial's error, notches past focus.
 * Steep through focus, its peaks 3 notches either side, then falling away to 0 far off, as a real
 * one does: so far from focus it reads as if in focus, and the window's blurred spot says it's not.
 * Short of focus (error < 0) it swings up, past it down: index error + 16
 */
static const signed char s_curve[33] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // -16 .. -7: too far off to see
	3, 7, 11,					  // -6 .. -4
	15, 10, 5,					  // -3 .. -1
	0,							  // focused
	-5, -10, -15,				  // 1 .. 3
	-11, -7, -3,				  // 4 .. 6
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0  // 7 .. 16
};

// A lamp's cross: its row and its column, itself once (bit r * 4 + c)
static const unsigned short cross[16] = {
	0x111F, 0x222F, 0x444F, 0x888F, 0x11F1, 0x22F2, 0x44F4, 0x88F8,
	0x1F11, 0x2F22, 0x4F44, 0x8F88, 0xF111, 0xF222, 0xF444, 0xF888};

// Each lamp's own bit, and each file's (tables: no shift by a variable)
static const unsigned short lamp_bit[16] = {0x1,   0x2,	  0x4,	 0x8,	0x10,	0x20,	0x40,	0x80,
											0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000};
static const unsigned char file_bit[CD_PUZZLE_FILES] = {1, 2, 4};

int cd_puzzle_zone_speed(int zone)
{
	return zone_speed[zone & 7];
}

int cd_puzzle_s_curve(int error)
{
	return error < -16 || error > 16 ? 0 : s_curve[error + 16];
}

unsigned short cd_puzzle_cross(int lamp)
{
	return cross[lamp & 15];
}

cd_puzzle_msf cd_puzzle_file_address(int file)
{
	return file_address[file];
}

int cd_puzzle_file_zone(int file)
{
	return file_zone[file];
}

int cd_puzzle_file_track(int file)
{
	return file_track[file];
}

unsigned short cd_puzzle_damage_pattern(int damage)
{
	return damage_pattern[damage & 3];
}

bool cd_puzzle_listed(const cd_puzzle *z, int file)
{
	return file == CD_PUZZLE_FILE_C ? (z->files & file_bit[CD_PUZZLE_FILE_B]) != 0 : z->toc;
}

cd_puzzle_msf cd_puzzle_toc_entry(const cd_puzzle *z, int file)
{
	return file == CD_PUZZLE_FILE_B && !z->toc_repaired ? garbage : file_address[file];
}

bool cd_puzzle_solved(const cd_puzzle *z)
{
	return z->files == 7;
}

// The power buttons' and the seek row's controls, a bit each in the panel's live mask
static unsigned power_controls(void)
{
	return cd_panel_bit(CD_PANEL_C1_CHARGE) | cd_panel_bit(CD_PANEL_C1_DUMP) | cd_panel_bit(CD_PANEL_C2_CHARGE) |
		   cd_panel_bit(CD_PANEL_C2_DUMP) | cd_panel_bit(CD_PANEL_POUR_1_TO_2) | cd_panel_bit(CD_PANEL_POUR_2_TO_1);
}

/*
 * Puts the panel right by the puzzle: the meters, the lamps, which controls work. Every step, so
 * whatever the panel did on its own (a lamp toggles itself when pressed) is put back to the
 * puzzle's: the puzzle owns the grid
 */
static void show(const cd_puzzle *z, cd_panel *p)
{
	/*
	 * The meters and bit's switch (slice 5): always. (The meters can't be pressed: live, they're
	 * drawn bright, level.c.) The power buttons only until the laser's on: then their job's done,
	 * and dark they say so (pressed, the buzz), as the rest of the panel did before
	 */
	unsigned live = cd_panel_bit(CD_PANEL_C1_METER) | cd_panel_bit(CD_PANEL_C2_METER);

	// Bit's switch, till the puzzle's solved: then bit's switched itself off for good (game/cd_bit.h,
	// `retired`), and its switch is dead (a press buzzes)
	if (!cd_puzzle_solved(z))
		live |= cd_panel_bit(CD_PANEL_BIT);

	if (!z->powered)
		live |= power_controls();

	cd_panel_set_meter(p, CD_PANEL_C1_METER, z->c1);
	cd_panel_set_meter(p, CD_PANEL_C2_METER, z->c2);
	// No signal from the focus until the laser's on
	cd_panel_set_meter(p, CD_PANEL_S_METER,
					   z->powered ? cd_puzzle_s_curve(p->value[CD_PANEL_FOCUS_DIAL] - CD_PUZZLE_FOCUS) : 0);
	for (int k = 0; k < 16; ++k)
		p->value[CD_PANEL_PARITY + k] = (signed char)((z->grid & lamp_bit[k]) != 0);
	if (z->powered)
	{
		live |= cd_panel_bit(CD_PANEL_FOCUS_DIAL) | cd_panel_bit(CD_PANEL_S_METER) | cd_panel_bit(CD_PANEL_SLED) | cd_panel_bit(CD_PANEL_JOG) |
				cd_panel_bit(CD_PANEL_SPINDLE);
		if (z->damage == CD_PUZZLE_NO_DAMAGE)
			live |= cd_panel_bit(CD_PANEL_FOCUS_LOCK); // the drive's free to read
		else
			for (int k = 0; k < 16; ++k)
				live |= cd_panel_bit(CD_PANEL_PARITY + k); // the grid waits for you
	}
	p->live = live;
}

void cd_puzzle_init(cd_puzzle *z, cd_panel *p)
{
	z->c1 = z->c2 = 0;
	z->powered = z->toc = z->toc_repaired = false;
	z->files = 0;
	z->damage = CD_PUZZLE_NO_DAMAGE;
	z->c_sectors = 0;
	z->grid = 0;
	z->result = CD_PUZZLE_NOTHING;
	z->result_file = 0;
	show(z, p);
}

// A sector's damaged: the grid lights with its pattern, and waits for it
static void damaged(cd_puzzle *z, int damage)
{
	z->damage = (unsigned char)damage;
	z->grid = damage_pattern[damage];
}

/*
 * What a read where the pickup is would give now (the order: cd_puzzle.h), changing nothing. The
 * read itself (below) is this, then what comes of it; the window shows it while the lock's held
 * (game/cd_window.h)
 */
int cd_puzzle_check(const cd_puzzle *z, const cd_panel *p, int *file)
{
	const int zone = p->value[CD_PANEL_SLED], track = p->value[CD_PANEL_JOG];

	*file = 0;
	if (z->c2 > CD_PUZZLE_POWER)
		return CD_PUZZLE_FLARE;
	if (z->c2 < CD_PUZZLE_POWER)
		return CD_PUZZLE_DIM;
	if (p->value[CD_PANEL_FOCUS_DIAL] != CD_PUZZLE_FOCUS)
		return CD_PUZZLE_BLUR;
	if (p->value[CD_PANEL_SPINDLE] != zone_speed[zone])
		return CD_PUZZLE_SMEAR;
	if (zone == 0 && track == 0)
		return CD_PUZZLE_READ_TOC;
	for (int f = 0; f < CD_PUZZLE_FILES; ++f)
	{
		// Found where it's listed (B's entry repaired: its garbage address leads nowhere)
		if (!cd_puzzle_listed(z, f) || (f == CD_PUZZLE_FILE_B && !z->toc_repaired) || zone != file_zone[f] ||
			track != file_track[f])
			continue;
		*file = f;
		if (f == CD_PUZZLE_FILE_C && z->c_sectors < 2)
			return CD_PUZZLE_DAMAGED; // (it stops at a damaged sector: read, below)
		return (z->files | file_bit[f]) == 7 ? CD_PUZZLE_SOLVED : CD_PUZZLE_READ_FILE;
	}
	return CD_PUZZLE_BLANK;
}

// The focus lock held till it's full: a read where the pickup is, and what comes of it
static void read(cd_puzzle *z, const cd_panel *p)
{
	int f;

	z->result = (unsigned char)cd_puzzle_check(z, p, &f);
	switch (z->result)
	{
	case CD_PUZZLE_FLARE:
		break; // (it dumped C2 once: with the power buttons dead after power-on, that was a dead end)
	case CD_PUZZLE_READ_TOC:
		// Read (the glassy strike): A's entry and B's, whose sector's under the scratch, the first time
		if (!z->toc)
		{
			z->toc = true;
			damaged(z, CD_PUZZLE_DAMAGE_TOC);
		}
		break;
	case CD_PUZZLE_DAMAGED:
		// C's read stops at a damaged sector (one cursor: the lock can't be held while you press
		// the lamps), and goes on from there once it's repaired and the lock's held again
		damaged(z, z->c_sectors == 0 ? CD_PUZZLE_DAMAGE_C1 : CD_PUZZLE_DAMAGE_C2);
		break;
	case CD_PUZZLE_READ_FILE:
	case CD_PUZZLE_SOLVED:
		z->files |= file_bit[f];
		z->result_file = (unsigned char)f;
		break;
	default:
		break; // dim, blurred, smeared, blank: nothing changes
	}
}

bool cd_puzzle_jug(int control, unsigned char *c1, unsigned char *c2)
{
	int move;

	switch (control)
	{
	case CD_PANEL_C1_CHARGE:
		*c1 = CD_PUZZLE_C1_SIZE;
		break;
	case CD_PANEL_C1_DUMP:
		*c1 = 0;
		break;
	case CD_PANEL_C2_CHARGE:
		*c2 = CD_PUZZLE_C2_SIZE;
		break;
	case CD_PANEL_C2_DUMP:
		*c2 = 0;
		break;
	case CD_PANEL_POUR_1_TO_2:
		// Until C1's empty or C2's full: the less of the two
		move = CD_PUZZLE_C2_SIZE - *c2;
		if (move > *c1)
			move = *c1;
		*c1 = (unsigned char)(*c1 - move);
		*c2 = (unsigned char)(*c2 + move);
		break;
	case CD_PANEL_POUR_2_TO_1:
		move = CD_PUZZLE_C1_SIZE - *c1;
		if (move > *c2)
			move = *c2;
		*c2 = (unsigned char)(*c2 - move);
		*c1 = (unsigned char)(*c1 + move);
		break;
	default:
		return false;
	}
	return true;
}

// A power button: the water jugs' six moves
static void power(cd_puzzle *z, int control)
{
	if (!cd_puzzle_jug(control, &z->c1, &z->c2))
		return;
	// Layer 1: the first time C2's at the power, the laser's on (and stays on: show() puts the
	// power buttons out, so C2 stays at it)
	if (!z->powered && z->c2 == CD_PUZZLE_POWER)
	{
		z->powered = true;
		z->result = CD_PUZZLE_POWERED;
	}
}

void cd_puzzle_step(cd_puzzle *z, cd_panel *p)
{
	const int c = p->event_control;

	z->result = CD_PUZZLE_NOTHING;
	switch (p->event)
	{
	case CD_PANEL_PRESSED:
		if (c >= CD_PANEL_PARITY && c < CD_PANEL_PARITY + 16)
		{
			// A lamp: its cross flips (show, below, puts the panel's lamps to the grid)
			z->grid ^= cross[c - CD_PANEL_PARITY];
			z->result = CD_PUZZLE_FLIPPED;
			if (z->grid == 0)
			{
				// Put out: the sector's read
				if (z->damage == CD_PUZZLE_DAMAGE_TOC)
					z->toc_repaired = true;
				else
					z->c_sectors++;
				z->damage = CD_PUZZLE_NO_DAMAGE;
				z->result = CD_PUZZLE_REPAIRED;
			}
		}
		else
			power(z, c);
		break;
	case CD_PANEL_NOTCHED:
		if (c == CD_PANEL_SLED)
			cd_panel_set_meter(p, CD_PANEL_JOG, 0); // a new zone: the track counter from its start
		break;
	case CD_PANEL_HOLD_DONE:
		if (c == CD_PANEL_FOCUS_LOCK)
			read(z, p);
		break;
	default:
		break;
	}
	show(z, p);
}
