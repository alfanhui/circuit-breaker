#include "cd_window.h"

/*
 * The window's pieces (cd_window.h says what each shows). All sizes in window units: from where
 * you stand at the panel a unit's ~0.6 of a pixel, so nothing here is thinner than 2
 */
#define SCRATCH_PIECES 4  // the scratch: a slanted line in steps, each two zones wide ...
#define SCRATCH_SLANT 18  // ... each this much further round the disc than the last ...
#define SCRATCH_THICK 4	  // ... and this thick
#define SECTOR_APART 32	  // the sector marks along the track (a power of 2: a mask)
#define SECTOR_STEADY 16  // their drift at the right speed: a unit a frame down (x16)
#define SECTOR_PER_NOTCH 12 // and each notch of the spindle off adds or takes this (x16)
#define SECTOR_LONG 2	  // their half length, and each notch off smears them this much longer
#define SECTOR_SMEAR 30	  // at most
#define SPOT_SHARP 3	  // the spot's half size at focus ...
#define SPOT_PER_NOTCH 4  // ... and each notch of the focus dial off makes it this much broader
#define SPOT_BROAD 36	  // at most
#define FLARE_HALF 44	  // a flare's
/*
 * The solved loop (cd_window.h, "Solved"): CD_WINDOW_LOOP steps round. First the disc, its 16
 * sectors (8 zones, 2 rows) going from grey to green one every LOOP_SECTOR_EVERY steps, the middle
 * out, as a disc reads; then from LOOP_MAP the city's map: Low Work RAM (orange: live, you're in
 * it) on the left, High on the right, the pyramid between, and the two data buses round it (one
 * over, one under), their LOOP_BUS_TILES sectors each going green from Low's end out, one every
 * LOOP_BUS_EVERY steps; once they're all green, High is too. Every count a power of 2: shifts
 */
#define LOOP_SECTOR_SHIFT 3 // a disc sector every 8 steps: 16 in 128
#define LOOP_MAP 192		// the map from here (the disc held green a second first)
#define LOOP_BUS_SHIFT 4	// a bus sector every 16 steps
#define LOOP_BUS_TILES 6
#define LOOP_BUS_X 100		// the buses from -100 (Low's end) to 100 (High's)
#define LOOP_BUS_STEP 34	// a sector's place along it: 30 lit, a gap of 4

// Checked as it's compiled (an array of -1 won't): the 8 zones fill the strip, the strip's clear of
// the glass's sides by more than the reveal hides, and a zone's 9 tracks fit in it
typedef char cd_window_strip_fits[8 * CD_WINDOW_ZONE == 2 * CD_WINDOW_STRIP && CD_WINDOW_STRIP + 12 <= CD_WINDOW_HALF &&
										  CD_PUZZLE_ZONE_TRACKS * CD_WINDOW_TRACK <= CD_WINDOW_ZONE
									  ? 1
									  : -1];

static int absolute(int v)
{
	return v < 0 ? -v : v;
}

static void add(cd_window *w, int x0, int y0, int x1, int y1, int colour)
{
	cd_window_rect *r;

	// Kept inside the glass, and nothing that's left empty
	if (x0 < -CD_WINDOW_HALF)
		x0 = -CD_WINDOW_HALF;
	if (x1 > CD_WINDOW_HALF)
		x1 = CD_WINDOW_HALF;
	if (y0 < 0)
		y0 = 0;
	if (y1 > CD_WINDOW_HEIGHT)
		y1 = CD_WINDOW_HEIGHT;
	if (x0 >= x1 || y0 >= y1 || w->count >= CD_WINDOW_RECTS)
		return;
	r = &w->rects[w->count++];
	r->x0 = (short)x0;
	r->y0 = (short)y0;
	r->x1 = (short)x1;
	r->y1 = (short)y1;
	r->colour = (unsigned char)colour;
}

int cd_window_track_x(int zone, int track)
{
	// The zone's left edge, then a track's 4 from 2 in: track 0 at 2, track 8 at 34 of the 36
	const int x = -CD_WINDOW_STRIP + zone * CD_WINDOW_ZONE + CD_WINDOW_TRACK / 2 + track * CD_WINDOW_TRACK;

	return x < -CD_WINDOW_STRIP + 2 ? -CD_WINDOW_STRIP + 2 : x > CD_WINDOW_STRIP - 2 ? CD_WINDOW_STRIP - 2 : x;
}

// Whether a result's a read's (the lock's hold done): the ones the sectors answer. (SOLVED is the
// last file's read: it comes after the grid's results in the list)
static bool is_read(int result)
{
	return (result >= CD_PUZZLE_FLARE && result <= CD_PUZZLE_DAMAGED) || result == CD_PUZZLE_SOLVED;
}

// The colour a read's sectors take: what it gave (or will give); mixed, every other one failed
static int sector_colour(int result, bool mixed, int k)
{
	switch (result)
	{
	case CD_PUZZLE_FLARE:
		return CD_WINDOW_SECTOR_FAILED;
	case CD_PUZZLE_READ_TOC:
	case CD_PUZZLE_READ_FILE:
	case CD_PUZZLE_SOLVED:
	case CD_PUZZLE_DAMAGED:
		return mixed && (k & 1) ? CD_WINDOW_SECTOR_FAILED : CD_WINDOW_SECTOR_READ;
	case CD_PUZZLE_BLANK:
		return CD_WINDOW_SECTOR_EMPTY;
	default:
		return CD_WINDOW_SECTOR; // dim, smeared: nothing read off them
	}
}

void cd_window_init(cd_window *w)
{
	w->turn = 0;
	w->sectors = 0;
	w->after = 0;
	w->answer = CD_PUZZLE_NOTHING;
	w->mixed = false;
	w->lit = false;
	w->flash = 0;
	w->loop = 0;
	w->count = 0;
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
	{
		for (int c = 0; c < CD_WINDOW_COLUMNS; ++c)
			w->readout[r][c] = ' ';
		w->readout[r][CD_WINDOW_COLUMNS] = '\0';
		w->read[r] = false;
		w->damaged[r] = false;
	}
	for (int k = 0; k < CD_WINDOW_POWERS; ++k)
	{
		for (int c = 0; c < CD_WINDOW_POWER_COLUMNS; ++c)
			w->power[k][c] = ' ';
		w->power[k][CD_WINDOW_POWER_COLUMNS] = '\0';
		w->power_ink[k] = CD_WINDOW_INK_PLAIN;
	}
}

// Two digits of n (0 to 99) at s: the tens counted off (no division: at most 9 subtractions)
static void two_digits(char *s, int n)
{
	int tens = 0;

	while (n >= 10)
	{
		n -= 10;
		++tens;
	}
	s[0] = (char)('0' + tens);
	s[1] = (char)('0' + n);
}

// A row: its first character, then "mm:ss:ff" (or dashes for each part that's < 0)
static void row(char *s, char first, int minutes, int seconds, int frames)
{
	const int parts[3] = {minutes, seconds, frames};

	s[0] = first;
	s[1] = ' ';
	for (int k = 0; k < 3; ++k)
	{
		if (parts[k] < 0)
			s[2 + 3 * k] = s[3 + 3 * k] = '-';
		else
			two_digits(&s[2 + 3 * k], parts[k]);
		if (k < 2)
			s[4 + 3 * k] = ':';
	}
}

static void readout(cd_window *w, const cd_puzzle *z, const cd_panel *p)
{
	const int zone = p->value[CD_PANEL_SLED], track = p->value[CD_PANEL_JOG];

	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
	{
		for (int c = 0; c < CD_WINDOW_COLUMNS; ++c)
			w->readout[r][c] = ' ';
		w->read[r] = false;
		w->damaged[r] = false;
	}
	// The files' lamps, from the start: red till each is read (level.c draws rows 1 to 3's always)
	for (int f = 0; f < CD_PUZZLE_FILES; ++f)
		w->read[1 + f] = (z->files & (f == 0 ? 1 : f == 1 ? 2 : 4)) != 0;
	if (!z->powered)
		return; // the drive's display is dark till the laser's on (but for its lamps)
	if (cd_puzzle_solved(z) && w->after == 0)
	{
		// The solved loop's words (they change three times a turn of it: the readout's picture is
		// only drawn again when its text changes)
		const char *const word = w->loop < LOOP_MAP												? "READ OK   "
								 : w->loop < LOOP_MAP + (LOOP_BUS_TILES << LOOP_BUS_SHIFT) ? "LOADING   "
																						   : "LOAD OK   ";

		for (int c = 0; c < CD_WINDOW_COLUMNS; ++c)
			w->readout[0][c] = word[c];
	}
	/*
	 * Else the pickup's row: what's stopping it reading, as a real drive's display says it, or once
	 * it can, where it is. It's the next thing to put right, in the drive's own words, on the drive's
	 * own display (no prompt over the screen). The user, 2026-11-26: "It is unclear after power is
	 * enabled what goal the player is trying to reach"
	 */
	else
	{
		static const char *const words[] = {"NO LASER  ", "FOCUS ERR ", "SPIN ERR  "};
		const int which = z->c2 == 0													  ? 0
						  : p->value[CD_PANEL_FOCUS_DIAL] != CD_PUZZLE_FOCUS			  ? 1
						  : p->value[CD_PANEL_SPINDLE] != cd_puzzle_zone_speed(zone) ? 2
																					  : -1;

		if (which >= 0)
		{
			for (int c = 0; c < CD_WINDOW_COLUMNS; ++c)
				w->readout[0][c] = words[which][c];
		}
		// The pickup: its minute, the zone's first and the track. Off the zone's tracks (the jog
		// turns further), none: the plate's minutes are only good within a zone
		else if (track >= 0 && track < CD_PUZZLE_ZONE_TRACKS)
			row(w->readout[0], '>', zone * CD_PUZZLE_ZONE_TRACKS + track, -1, -1);
		else
			row(w->readout[0], '>', -1, -1, -1);
	}
	for (int f = 0; f < CD_PUZZLE_FILES; ++f)
		if (cd_puzzle_listed(z, f))
		{
			const cd_puzzle_msf a = cd_puzzle_toc_entry(z, f);

			row(w->readout[1 + f], (char)('A' + f), a.minutes, a.seconds, a.frames);
			w->damaged[1 + f] = f == CD_PUZZLE_FILE_B && !z->toc_repaired;
		}
}

// A power display: the charge right-aligned in two characters, '/', then `of` (" 3/7 ", "11/11")
static void power_text(char *s, int charge, int of)
{
	two_digits(s, charge);
	if (s[0] == '0')
		s[0] = ' ';
	s[2] = '/';
	if (of >= 10)
		two_digits(&s[3], of);
	else
	{
		s[3] = (char)('0' + of);
		s[4] = ' ';
	}
	s[CD_WINDOW_POWER_COLUMNS] = '\0';
}

// The power column's displays (cd_window.h): each frame, as cheap as the readout's
static void powers(cd_window *w, const cd_puzzle *z)
{
	const int power = CD_PUZZLE_POWER; // the laser's: one for every zone

	power_text(w->power[CD_WINDOW_POWER_C1], z->c1, CD_PUZZLE_C1_SIZE);
	power_text(w->power[CD_WINDOW_POWER_C2], z->c2, CD_PUZZLE_C2_SIZE);
	power_text(w->power[CD_WINDOW_POWER_LASER], z->c2, power);
	w->power_ink[CD_WINDOW_POWER_C1] = CD_WINDOW_INK_PLAIN;
	w->power_ink[CD_WINDOW_POWER_C2] = CD_WINDOW_INK_PLAIN;
	// The laser's: under, at or over its power, and till it's on, flashing red in between
	// (CD_WINDOW_FLASH frames each)
	w->flash++;
	w->power_ink[CD_WINDOW_POWER_LASER] = (unsigned char)(!z->powered && (w->flash & CD_WINDOW_FLASH) == 0 ? CD_WINDOW_INK_ALARM
														  : z->c2 < power								   ? CD_WINDOW_INK_UNDER
														  : z->c2 > power								   ? CD_WINDOW_INK_OVER
																										   : CD_WINDOW_INK_AT);
}

/*
 * The solved loop's rectangles (in place of everything live: there's nothing left to read). The
 * same grey and green as the sectors while you played: grey not read yet, green read. And the same
 * as the city's data buses outside (level.c, data_bus_add): a row of grey sectors that haven't
 * loaded, going green as they do
 */
static void solved_loop(cd_window *w)
{
	const int t = w->loop;

	if (t < LOOP_MAP)
	{
		// The disc: 8 zones across the strip, 2 sectors each, read the middle (left) out
		const int read = t >> LOOP_SECTOR_SHIFT; // sectors green so far (16 by step 128: then held)

		for (int k = 0; k < 16; ++k)
		{
			const int zone = k >> 1, x0 = -CD_WINDOW_STRIP + zone * CD_WINDOW_ZONE + 3, y0 = (k & 1) ? 70 : 30;

			add(w, x0, y0, x0 + CD_WINDOW_ZONE - 6, y0 + 30, k < read ? CD_WINDOW_SECTOR_READ : CD_WINDOW_SECTOR);
		}
		return;
	}
	{
		// The map: Low, the pyramid, High, and the buses' sectors filling from Low's end
		const int loaded = (t - LOOP_MAP) >> LOOP_BUS_SHIFT; // each bus's sectors green so far

		add(w, -CD_WINDOW_STRIP, 25, -CD_WINDOW_STRIP + 40, 105, CD_WINDOW_FOUND); // Low: you're in it
		add(w, -18, 50, 18, 80, CD_WINDOW_TRACK_LINE);							   // the pyramid
		add(w, CD_WINDOW_STRIP - 40, 25, CD_WINDOW_STRIP, 105,
			loaded > LOOP_BUS_TILES ? CD_WINDOW_SECTOR_READ : CD_WINDOW_SECTOR); // High: loaded once both are
		for (int k = 0; k < LOOP_BUS_TILES; ++k)
		{
			const int x0 = -LOOP_BUS_X + k * LOOP_BUS_STEP + 2, colour = k < loaded ? CD_WINDOW_SECTOR_READ : CD_WINDOW_SECTOR;

			add(w, x0, 98, x0 + LOOP_BUS_STEP - 4, 110, colour); // the north bus, over the pyramid
			add(w, x0, 20, x0 + LOOP_BUS_STEP - 4, 32, colour);	 // the south, under it
		}
	}
}

void cd_window_step(cd_window *w, const cd_puzzle *z, const cd_panel *p, int result)
{
	const int zone = p->value[CD_PANEL_SLED], track = p->value[CD_PANEL_JOG];
	const int spindle = p->value[CD_PANEL_SPINDLE];
	const int off = spindle - cd_puzzle_zone_speed(zone); // the spindle's notches too fast (+) or slow (-)
	const int focus = absolute(p->value[CD_PANEL_FOCUS_DIAL] - CD_PUZZLE_FOCUS);
	const int x = cd_window_track_x(zone, track), y = CD_WINDOW_SPOT_Y;

	// The disc turns at the spindle's speed (it's 0 till the laser's on: the dial's dead), and the
	// sectors drift by how far off it is (negative wraps the same: a mask, not a remainder)
	w->turn = (unsigned short)((w->turn + spindle) & (CD_WINDOW_TURN - 1));
	w->sectors = (unsigned short)((w->sectors + SECTOR_STEADY + off * SECTOR_PER_NOTCH) & (SECTOR_APART * 32 - 1));
	// A read's answer, held on the sectors a moment (a result's only there the frame it came)
	if (is_read(result))
	{
		w->answer = (unsigned char)result;
		w->after = CD_WINDOW_AFTER;
		w->mixed = z->damage != CD_PUZZLE_NO_DAMAGE; // it stopped at a damaged sector (the TOC's, or C's)
	}
	else if (w->after > 0)
		w->after--;
	w->lit = z->powered;
	w->count = 0;
	// Solved, once the last read's answer has shown: the loop, round and round (a mask), a step a
	// field (the room's at 60 fps: input.c steps the window once a field)
	if (cd_puzzle_solved(z) && w->after == 0)
		w->loop = (unsigned short)((w->loop + 1) & (CD_WINDOW_LOOP - 1));
	readout(w, z, p);
	powers(w, z);
	if (cd_puzzle_solved(z) && w->after == 0)
	{
		solved_loop(w);
		return;
	}

	// What's been read, each a line along its track: the TOC, and the files
	if (z->toc)
	{
		const int t = cd_window_track_x(0, 0);

		add(w, t - 1, 0, t + 1, CD_WINDOW_HEIGHT, CD_WINDOW_FOUND);
	}
	for (int f = 0; f < CD_PUZZLE_FILES; ++f)
		if (w->read[1 + f])
		{
			const int t = cd_window_track_x(cd_puzzle_file_zone(f), cd_puzzle_file_track(f));

			add(w, t - 1, 0, t + 1, CD_WINDOW_HEIGHT, CD_WINDOW_FOUND);
		}
	// The scratch, a piece every two zones, each further round than the last: it slides down as the
	// disc turns, and comes round again
	for (int k = 0; k < SCRATCH_PIECES; ++k)
	{
		const int at = (k * SCRATCH_SLANT - w->turn) & (CD_WINDOW_TURN - 1);

		add(w, -CD_WINDOW_STRIP + k * 2 * CD_WINDOW_ZONE, at - SCRATCH_THICK, -CD_WINDOW_STRIP + (k + 1) * 2 * CD_WINDOW_ZONE,
			at, CD_WINDOW_SCRATCH);
	}
	if (w->after > 0 && w->answer == CD_PUZZLE_FLARE)
	{
		// Blown up, flickering: C2's dumped itself
		const int h = FLARE_HALF + ((w->after & 4) ? 8 : 0);

		add(w, x - h, y - h, x + h, y + h, (w->after & 2) ? CD_WINDOW_FLARE : CD_WINDOW_SPOT_HOT);
		return;
	}
	if (!z->powered || z->c2 == 0)
		return; // no beam
	if (focus == 0)
	{
		// Focused: the track under the spot, and its sectors going by
		const int phase = (w->sectors >> 4) & (SECTOR_APART - 1);
		// Which marks are odd ones (a red one of a damaged read's): the drift's next bit, so a mark
		// keeps its colour as the five's numbering moves on by one each time the drift wraps
		const int odd = (w->sectors >> 9) & 1;
		const int smear = SECTOR_LONG + SECTOR_LONG * absolute(off);
		const int half = smear > SECTOR_SMEAR ? SECTOR_SMEAR : smear;
		/*
		 * Reading: the lock held, not yet full. Full, the read's done and its answer's latched: A
		 * still down, the hold stays full, and checking again would ask of the state the read just
		 * changed (the TOC's damage found, all green). A new hold, even straight after, is its own
		 */
		const bool holding = p->hold > 0 && p->hold < CD_PANEL_HOLD_FRAMES;
		int check = CD_PUZZLE_NOTHING, file;
		bool mixed = false;

		if (holding)
		{
			check = cd_puzzle_check(z, p, &file);
			mixed = check == CD_PUZZLE_DAMAGED || (check == CD_PUZZLE_READ_TOC && !z->toc);
		}
		add(w, x - 1, 0, x + 1, CD_WINDOW_HEIGHT, CD_WINDOW_TRACK_LINE);
		for (int k = 0; k < 5; ++k)
		{
			// Down the glass as the drift grows: from over the top (160 - 0) to under the foot
			const int at = CD_WINDOW_HEIGHT + SECTOR_APART - 2 - (phase + k * SECTOR_APART);
			int colour = CD_WINDOW_SECTOR;

			if (holding && at < y)
				colour = sector_colour(check, mixed, k + odd); // past the spot: read
			else if (!holding && w->after > 0)
				colour = sector_colour(w->answer, w->mixed, k + odd);
			add(w, x - 2, at - half, x + 2, at + half, colour);
		}
	}
	{
		// The spot: a plus of two rectangles, broader the further off focus; its colour the power
		const int power = CD_PUZZLE_POWER;
		const int colour = z->c2 < power ? CD_WINDOW_SPOT_DIM : z->c2 > power ? CD_WINDOW_SPOT_HOT : CD_WINDOW_SPOT;
		const int broad = SPOT_SHARP + SPOT_PER_NOTCH * focus;
		const int h = broad > SPOT_BROAD ? SPOT_BROAD : broad, n = (h * 3) >> 2; // its arms' width: 3/4

		/*
		 * Broad, it's kept whole on the strip: at zone 0 (or 7) its middle's moved in from the
		 * track by as much as it would hang over. Cut by the strip's edge, it was a pink block,
		 * its size (the focus) half hidden: the user, 2026-11-26, couldn't tell what it was for.
		 * As it sharpens it comes back onto its track
		 */
		// (4 past the strip: the sharp spot on the end tracks hangs a unit over it, and stays put. The
		// reveal hides the glass's outer 10: 160 - 148 is clear of it)
		const int edge = CD_WINDOW_STRIP + 4;
		const int sx = x < -edge + h ? -edge + h : x > edge - h ? edge - h : x;

		add(w, sx - h, y - n, sx + h, y + n, colour);
		add(w, sx - n, y - h, sx + n, y + h, colour);
		if (focus == 0)
			add(w, sx - 1, y - 1, sx + 1, y + 1, CD_WINDOW_SPOT_CORE);
	}
}
