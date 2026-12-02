#include "test.h"
#include <string.h>
#include "../src/game/cd_window.h"

/*
 * The CD block panel's window and readout (game/cd_window.h): what each state of the puzzle shows.
 * The puzzle and the panel are set straight (their fields), not played: the puzzle's own tests
 * play it (test_cd_puzzle.c), and check that cd_puzzle_check gives what each read did
 */

typedef struct
{
	cd_panel p;
	cd_puzzle z;
	cd_window w;
} desk;

// Fresh, then the laser on with C2 at zone 0's power, focused, at zone 0's speed: all ready to read
static void ready(desk *d)
{
	cd_panel_init(&d->p);
	cd_puzzle_init(&d->z, &d->p);
	cd_window_init(&d->w);
	d->z.powered = true;
	d->z.c2 = CD_PUZZLE_POWER;
	d->p.value[CD_PANEL_FOCUS_DIAL] = CD_PUZZLE_FOCUS;
	d->p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(0);
}

static int count(const cd_window *w, int colour)
{
	int n = 0;

	for (int k = 0; k < w->count; ++k)
		n += w->rects[k].colour == colour;
	return n;
}

// The first rect of a colour (or -1)
static int first(const cd_window *w, int colour)
{
	for (int k = 0; k < w->count; ++k)
		if (w->rects[k].colour == colour)
			return k;
	return -1;
}

// The spot's colour (its first rect's: one of the four), or -1 for none
static int spot(const cd_window *w)
{
	for (int k = 0; k < w->count; ++k)
		if (w->rects[k].colour >= CD_WINDOW_SPOT_DIM && w->rects[k].colour <= CD_WINDOW_SPOT_HOT)
			return w->rects[k].colour;
	return -1;
}

static int spot_width(const cd_window *w)
{
	const int k = first(w, spot(w));

	return k < 0 ? 0 : w->rects[k].x1 - w->rects[k].x0;
}

// Every rect inside the glass, the right way round, a colour that's there
static void all_inside(const cd_window *w)
{
	CHECK(w->count <= CD_WINDOW_RECTS);
	for (int k = 0; k < w->count; ++k)
	{
		const cd_window_rect *r = &w->rects[k];

		CHECK(r->x0 >= -CD_WINDOW_HALF && r->x1 <= CD_WINDOW_HALF && r->x0 < r->x1);
		CHECK(r->y0 >= 0 && r->y1 <= CD_WINDOW_HEIGHT && r->y0 < r->y1);
		CHECK(r->colour < CD_WINDOW_COLOURS);
	}
}

// Dark till the laser's on: the scratch (the disc's there), no beam, no readout
static void dark_till_the_laser_is_on(void)
{
	desk d;

	cd_panel_init(&d.p);
	cd_puzzle_init(&d.z, &d.p);
	cd_window_init(&d.w);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	all_inside(&d.w);
	CHECK(!d.w.lit);
	CHECK(count(&d.w, CD_WINDOW_SCRATCH) > 0);
	CHECK_EQ(-1, spot(&d.w));
	CHECK_EQ(0, count(&d.w, CD_WINDOW_SECTOR));
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
		CHECK(strcmp(d.w.readout[r], "          ") == 0);
	// (but the files' lamps are there from the start, red: none read. level.c draws rows 1 to 3's)
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
		CHECK(!d.w.read[r]);
	// The disc's still: the spindle's dead at 0
	CHECK_EQ(0, d.w.turn);
}

/*
 * The laser's display flashes red till the laser's on: CD_WINDOW_FLASH frames red, as many in its own
 * ink (under: nothing's charged). Once it's on, its own ink for good. The capacitors' stay plain
 */
static void the_laser_flashes_till_it_is_on(void)
{
	desk d;
	int red = 0, plain = 0, flips = 0, was = -1;

	cd_panel_init(&d.p);
	cd_puzzle_init(&d.z, &d.p);
	cd_window_init(&d.w);
	for (int f = 0; f < 4 * CD_WINDOW_FLASH; ++f)
	{
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		CHECK_EQ(CD_WINDOW_INK_PLAIN, d.w.power_ink[CD_WINDOW_POWER_C1]);
		CHECK_EQ(CD_WINDOW_INK_PLAIN, d.w.power_ink[CD_WINDOW_POWER_C2]);
		red += d.w.power_ink[CD_WINDOW_POWER_LASER] == CD_WINDOW_INK_ALARM;
		plain += d.w.power_ink[CD_WINDOW_POWER_LASER] == CD_WINDOW_INK_UNDER;
		flips += was >= 0 && was != d.w.power_ink[CD_WINDOW_POWER_LASER];
		was = d.w.power_ink[CD_WINDOW_POWER_LASER];
	}
	CHECK_EQ(2 * CD_WINDOW_FLASH, red);
	CHECK_EQ(2 * CD_WINDOW_FLASH, plain);
	CHECK(flips >= 3 && flips <= 4); // (a flip every CD_WINDOW_FLASH frames: no flicker)
	d.z.powered = true;
	for (int f = 0; f < 4 * CD_WINDOW_FLASH; ++f)
	{
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		CHECK(d.w.power_ink[CD_WINDOW_POWER_LASER] != CD_WINDOW_INK_ALARM);
		CHECK_EQ(CD_WINDOW_INK_PLAIN, d.w.power_ink[CD_WINDOW_POWER_C1]);
	}
}

// The files' lamps follow the files read, laser on or not
static void the_lamps_show_each_file_read(void)
{
	desk d;

	cd_panel_init(&d.p);
	cd_puzzle_init(&d.z, &d.p);
	cd_window_init(&d.w);
	d.z.files = 2; // B read (whatever the rest)
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(!d.w.read[0] && !d.w.read[1] && d.w.read[2] && !d.w.read[3]);
	d.z.files = 7;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(d.w.read[1] && d.w.read[2] && d.w.read[3]);
}

// The spot's colour is C2 against the power: under, at, over, in any zone
static void the_spot_shows_the_power(void)
{
	static const struct
	{
		int zone, c2, colour;
	} cases[] = {
		{0, 8, CD_WINDOW_SPOT_DIM}, {0, 9, CD_WINDOW_SPOT},		{0, 10, CD_WINDOW_SPOT_HOT},
		{4, 8, CD_WINDOW_SPOT_DIM}, {4, 9, CD_WINDOW_SPOT},		{7, 11, CD_WINDOW_SPOT_HOT},
		{0, 0, -1}, // empty: no beam
	};

	for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i)
	{
		desk d;

		ready(&d);
		d.p.value[CD_PANEL_SLED] = (signed char)cases[i].zone;
		d.z.c2 = (unsigned char)cases[i].c2;
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		all_inside(&d.w);
		CHECK_EQ(cases[i].colour, spot(&d.w));
	}
}

/*
 * The focus: a sharp dot with the track and its sectors under it at focus; off it, none of those,
 * and the spot broader the further off. Far off the S meter reads 0 as it does at focus: the
 * window tells the two apart
 */
static void the_spot_shows_the_focus(void)
{
	desk d;
	int last = 0;

	ready(&d);
	d.p.value[CD_PANEL_SLED] = 3; // (in the strip's middle: zone 0's spot is cut by the glass's edge)
	d.p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(3);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(1, count(&d.w, CD_WINDOW_TRACK_LINE));
	CHECK_EQ(1, count(&d.w, CD_WINDOW_SPOT_CORE));
	CHECK(count(&d.w, CD_WINDOW_SECTOR) >= 4);
	last = spot_width(&d.w);
	for (int off = 1; off <= 8; ++off)
	{
		d.p.value[CD_PANEL_FOCUS_DIAL] = (signed char)(CD_PUZZLE_FOCUS - off);
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		all_inside(&d.w);
		CHECK_EQ(0, count(&d.w, CD_WINDOW_TRACK_LINE));
		CHECK_EQ(0, count(&d.w, CD_WINDOW_SPOT_CORE));
		CHECK_EQ(0, count(&d.w, CD_WINDOW_SECTOR));
		CHECK(spot_width(&d.w) >= last); // broader, up to its most
		last = spot_width(&d.w);
	}
	CHECK(last >= 60);					// far off it's broad ...
	CHECK_EQ(0, cd_puzzle_s_curve(-8)); // ... where the meter can't tell it from focus
}

// The whole sector mark nearest a height: its middle (or 1000 for none)
static int mark_near(const cd_window *w, int near)
{
	int at = 1000;

	for (int k = 0; k < w->count; ++k)
		if (w->rects[k].colour >= CD_WINDOW_SECTOR && w->rects[k].colour <= CD_WINDOW_SECTOR_EMPTY &&
			w->rects[k].y0 > 0 && w->rects[k].y1 < CD_WINDOW_HEIGHT) // (a clipped one's middle moves with the clip)
		{
			const int middle = (w->rects[k].y0 + w->rects[k].y1) / 2;
			const int d = middle > near ? middle - near : near - middle, best = at > near ? at - near : near - at;

			if (d < best)
				at = middle;
		}
	return at;
}

static int mark_length(const cd_window *w)
{
	int longest = 0;

	for (int k = 0; k < w->count; ++k)
		if (w->rects[k].colour == CD_WINDOW_SECTOR && w->rects[k].y0 > 0 && w->rects[k].y1 < CD_WINDOW_HEIGHT &&
			w->rects[k].y1 - w->rects[k].y0 > longest)
			longest = w->rects[k].y1 - w->rects[k].y0;
	return longest;
}

/*
 * The spindle: at its zone's speed the sectors tick down steadily, short and sharp. Too fast they
 * go down faster; too slow, slower, then up; and the further off, the longer their smear. One mark
 * followed for 16 frames from the window's middle (it moves less than a frame than the marks' 32
 * apart, so the nearest to where it was is it)
 */
static int drift(desk *d, int off)
{
	int at, moved = 0;

	d->p.value[CD_PANEL_SPINDLE] = (signed char)(cd_puzzle_zone_speed(0) + off);
	cd_window_step(&d->w, &d->z, &d->p, CD_PUZZLE_NOTHING);
	at = mark_near(&d->w, 80);
	for (int f = 0; f < 16; ++f)
	{
		int now;

		cd_window_step(&d->w, &d->z, &d->p, CD_PUZZLE_NOTHING);
		now = mark_near(&d->w, at);
		moved += now - at;
		at = now;
	}
	return moved; // up the glass: + ; down: -
}

static void the_sectors_show_the_speed(void)
{
	desk d;
	int right, length;

	ready(&d);
	right = drift(&d, 0);
	length = mark_length(&d.w);
	CHECK_EQ(-16, right); // a unit a frame, down
	CHECK(drift(&d, 1) < right);
	CHECK(mark_length(&d.w) > length);
	CHECK(drift(&d, -1) > right && drift(&d, -1) < 0); // slower, still down
	CHECK(drift(&d, -2) > 0);						   // backwards
	CHECK(mark_length(&d.w) > length);
}

// While the lock's held, the marks past the spot take the colour of what the read will give
static int held_colour(desk *d)
{
	d->p.hold = 30;
	// A few frames: every mark under the spot has been past it
	for (int f = 0; f < 3; ++f)
		cd_window_step(&d->w, &d->z, &d->p, CD_PUZZLE_NOTHING);
	for (int k = 0; k < d->w.count; ++k)
	{
		const cd_window_rect *r = &d->w.rects[k];

		if (r->colour >= CD_WINDOW_SECTOR && r->colour <= CD_WINDOW_SECTOR_EMPTY && r->y1 < CD_WINDOW_SPOT_Y - 4)
			return r->colour;
	}
	return -1;
}

static void a_held_read_shows_on_the_sectors(void)
{
	desk d;

	ready(&d); // zone 0, track 0: the TOC, the first time (its entry's damaged: red and green)
	{
		const int c = held_colour(&d);

		CHECK(c == CD_WINDOW_SECTOR_READ || c == CD_WINDOW_SECTOR_FAILED);
	}
	d.z.toc = true; // read before: all green
	CHECK_EQ(CD_WINDOW_SECTOR_READ, held_colour(&d));
	d.p.value[CD_PANEL_JOG] = 3; // nothing there: empty
	CHECK_EQ(CD_WINDOW_SECTOR_EMPTY, held_colour(&d));
	d.z.c2 = 10; // over power: failing
	CHECK_EQ(CD_WINDOW_SECTOR_FAILED, held_colour(&d));
	d.z.c2 = 9;
	d.p.value[CD_PANEL_SPINDLE] = 3; // the wrong speed: nothing read off them
	CHECK_EQ(CD_WINDOW_SECTOR, held_colour(&d));
	// The marks over the spot, not yet past it, are as they were
	d.p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(0);
	held_colour(&d);
	for (int k = 0; k < d.w.count; ++k)
		if (d.w.rects[k].colour >= CD_WINDOW_SECTOR && d.w.rects[k].colour <= CD_WINDOW_SECTOR_EMPTY &&
			d.w.rects[k].y0 > CD_WINDOW_SPOT_Y + 4)
			CHECK_EQ(CD_WINDOW_SECTOR, d.w.rects[k].colour);
}

// A read's answer stays on the marks a moment, then they're plain again
static void a_read_answer_stays_a_moment(void)
{
	desk d;

	ready(&d);
	d.z.toc = true;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_READ_TOC);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_READ) >= 4);
	CHECK_EQ(0, count(&d.w, CD_WINDOW_SECTOR_FAILED));
	for (int f = 1; f < CD_WINDOW_AFTER; ++f)
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_READ) > 0);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(0, count(&d.w, CD_WINDOW_SECTOR_READ));
	CHECK(count(&d.w, CD_WINDOW_SECTOR) >= 4);
	// Stopped at a damaged sector: red and green
	d.z.damage = CD_PUZZLE_DAMAGE_C1;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_DAMAGED);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_READ) > 0);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_FAILED) > 0);
	// ... and so it stays with A still down after the read (the hold stays full): the answer, not
	// a check of the state the read left
	d.p.hold = CD_PANEL_HOLD_FRAMES;
	for (int f = 0; f < 10; ++f)
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_FAILED) > 0);
	// A new hold straight after (the answer still showing): the marks past the spot follow it
	d.z.damage = CD_PUZZLE_NO_DAMAGE;
	d.z.toc = true;
	d.p.hold = 10;
	for (int f = 0; f < 3; ++f)
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(d.w.after > 0);
	for (int k = 0; k < d.w.count; ++k)
		if (d.w.rects[k].colour >= CD_WINDOW_SECTOR && d.w.rects[k].colour <= CD_WINDOW_SECTOR_EMPTY &&
			d.w.rects[k].y1 < CD_WINDOW_SPOT_Y - 4)
			CHECK_EQ(CD_WINDOW_SECTOR_READ, d.w.rects[k].colour); // the TOC again: all read
	// The last file's read is an answer too
	ready(&d);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_SOLVED);
	CHECK(count(&d.w, CD_WINDOW_SECTOR_READ) >= 4);
}

// A flare: the spot blown up (C2's dumped: no beam after), for a moment
static void a_flare_blows_the_spot_up(void)
{
	desk d;

	ready(&d);
	d.z.c2 = 0; // (the read dumped it)
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_FLARE);
	all_inside(&d.w);
	CHECK(count(&d.w, CD_WINDOW_FLARE) + count(&d.w, CD_WINDOW_SPOT_HOT) == 1);
	CHECK(spot_width(&d.w) > 0 || count(&d.w, CD_WINDOW_FLARE) == 1);
	for (int f = 1; f < CD_WINDOW_AFTER; ++f)
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(0, count(&d.w, CD_WINDOW_FLARE));
	CHECK_EQ(-1, spot(&d.w)); // C2's empty
}

// Every result a read gives looks different on the sectors after it (or on the spot, a flare)
static void each_answer_looks_different(void)
{
	static const int results[] = {CD_PUZZLE_FLARE, CD_PUZZLE_DIM, CD_PUZZLE_BLANK, CD_PUZZLE_READ_FILE, CD_PUZZLE_DAMAGED,
								  CD_PUZZLE_SOLVED};
	int seen[CD_WINDOW_COLOURS][sizeof results / sizeof results[0]];

	memset(seen, 0, sizeof seen);
	for (unsigned i = 0; i < sizeof results / sizeof results[0]; ++i)
	{
		desk d;

		ready(&d);
		d.z.toc = true;
		if (results[i] == CD_PUZZLE_DAMAGED)
			d.z.damage = CD_PUZZLE_DAMAGE_C1;
		cd_window_step(&d.w, &d.z, &d.p, results[i]);
		for (int c = 0; c < CD_WINDOW_COLOURS; ++c)
			seen[c][i] = count(&d.w, c) > 0;
	}
	for (unsigned i = 0; i < sizeof results / sizeof results[0]; ++i)
		for (unsigned j = i + 1; j < sizeof results / sizeof results[0]; ++j)
		{
			bool differ = false;

			for (int c = 0; c < CD_WINDOW_COLOURS; ++c)
				differ |= seen[c][i] != seen[c][j];
			// (a file read and the last one look the same: both read. Every other pair differs)
			if (!(results[i] == CD_PUZZLE_READ_FILE && results[j] == CD_PUZZLE_SOLVED))
				CHECK(differ);
		}
}

// A file read: its track lit along the strip, at its zone and track
static void a_read_file_lights_its_track(void)
{
	desk d;

	ready(&d);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(0, count(&d.w, CD_WINDOW_FOUND));
	d.z.toc = true;
	d.z.files = 1; // A
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(2, count(&d.w, CD_WINDOW_FOUND));
	{
		const int x = cd_window_track_x(cd_puzzle_file_zone(CD_PUZZLE_FILE_A), cd_puzzle_file_track(CD_PUZZLE_FILE_A));
		bool found = false;

		for (int k = 0; k < d.w.count; ++k)
			found |= d.w.rects[k].colour == CD_WINDOW_FOUND && d.w.rects[k].x0 < x && d.w.rects[k].x1 > x;
		CHECK(found);
	}
}

// The track's x: 8 zones of 36 across the strip, track 0 near a zone's left edge (the strip's sizes
// are checked as it's compiled: cd_window.c)
static void tracks_across_the_strip(void)
{
	CHECK_EQ(-CD_WINDOW_STRIP + 2, cd_window_track_x(0, 0));
	CHECK_EQ(-CD_WINDOW_STRIP + CD_WINDOW_ZONE + 2 + 4 * CD_WINDOW_TRACK, cd_window_track_x(1, 4));
	CHECK(cd_window_track_x(7, 8) < CD_WINDOW_STRIP);
	CHECK_EQ(-CD_WINDOW_STRIP + 2, cd_window_track_x(0, -99)); // off the strip: kept at its edge
	CHECK_EQ(CD_WINDOW_STRIP - 2, cd_window_track_x(7, 99));
}

// The scratch slides down as the disc turns, and comes round once a turn
static void the_scratch_comes_round(void)
{
	desk d;
	int passes = 0, was = 0;

	ready(&d);
	// At zone 0's speed (14 a frame), two turns of the disc
	for (int f = 0; f < 2 * CD_WINDOW_TURN / 14 + 1; ++f)
	{
		int over = 0;

		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		for (int k = 0; k < d.w.count; ++k)
			if (d.w.rects[k].colour == CD_WINDOW_SCRATCH && d.w.rects[k].x0 == -CD_WINDOW_STRIP &&
				d.w.rects[k].y1 >= CD_WINDOW_SPOT_Y && d.w.rects[k].y0 <= CD_WINDOW_SPOT_Y + 14)
				over = 1;
		passes += over && !was;
		was = over;
	}
	CHECK_EQ(2, passes);
}

// The readout: the pickup's minute, then the files the drive knows of, as they read now
static void the_readout_says_where_and_what(void)
{
	desk d;

	ready(&d);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> 00:--:--") == 0);
	CHECK(strcmp(d.w.readout[1], "          ") == 0); // the TOC's not read yet
	d.p.value[CD_PANEL_SLED] = 1;
	d.p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(1); // (else it can't read: SPIN ERR)
	d.p.value[CD_PANEL_JOG] = 4;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> 13:--:--") == 0);
	d.p.value[CD_PANEL_JOG] = 9; // off the zone's tracks
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> --:--:--") == 0);
	d.p.value[CD_PANEL_JOG] = -1;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> --:--:--") == 0);
	d.p.value[CD_PANEL_SLED] = 7;
	d.p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(7);
	d.p.value[CD_PANEL_JOG] = 8;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> 71:--:--") == 0);
	// The TOC read: A, and B's damaged entry
	d.z.toc = true;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[1], "A 13:24:51") == 0);
	CHECK(strcmp(d.w.readout[2], "B 88:88:88") == 0);
	CHECK(strcmp(d.w.readout[3], "          ") == 0);
	CHECK(!d.w.read[1] && !d.w.read[2]);
	CHECK(!d.w.damaged[1] && d.w.damaged[2]);
	// Repaired, B's own; B read, C's listed; A read, its lamp
	d.z.toc_repaired = true;
	d.z.files = 1 | 2;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[2], "B 32:07:12") == 0);
	CHECK(strcmp(d.w.readout[3], "C 60:41:30") == 0);
	CHECK(d.w.read[1] && d.w.read[2] && !d.w.read[3] && !d.w.read[0]);
	CHECK(!d.w.damaged[2]);
	// Only characters the panel's font has
	for (int r = 0; r < CD_WINDOW_ROWS; ++r)
		for (int c = 0; c < CD_WINDOW_COLUMNS; ++c)
			CHECK(strchr("0123456789:->ABC/EFILNOPRSU ", d.w.readout[r][c]) != NULL);
}

/*
 * The pickup's row says what's stopping a read, in the order they'd be put right: C2 empty (no
 * beam), out of focus, the wrong spindle speed for the sled's zone; then, all right, the address.
 * The files' rows go on as they were (the TOC's known whatever the pickup's doing)
 */
static void the_readout_says_what_stops_a_read(void)
{
	desk d;

	ready(&d);
	d.z.toc = true;
	d.z.c2 = 0;
	d.p.value[CD_PANEL_FOCUS_DIAL] = CD_PUZZLE_FOCUS + 2;
	d.p.value[CD_PANEL_SPINDLE] = 0;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "NO LASER  ") == 0);
	CHECK(strcmp(d.w.readout[1], "A 13:24:51") == 0);
	d.z.c2 = 3; // under power: a beam all the same (the spot's dim)
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "FOCUS ERR ") == 0);
	d.p.value[CD_PANEL_FOCUS_DIAL] = CD_PUZZLE_FOCUS;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "SPIN ERR  ") == 0);
	d.p.value[CD_PANEL_SPINDLE] = (signed char)cd_puzzle_zone_speed(0);
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "> 00:--:--") == 0);
	// A new zone: its own speed
	d.p.value[CD_PANEL_SLED] = 5;
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK(strcmp(d.w.readout[0], "SPIN ERR  ") == 0);
}

/*
 * Out of focus at the strip's ends (zone 0, zone 7), the spot's broad blur is kept whole on the
 * strip, its middle moved in; focused, it's back on its track
 */
static void the_blurred_spot_stays_on_the_strip(void)
{
	static const int zones[2] = {0, 7}, tracks[2] = {0, 8};

	for (int i = 0; i < 2; ++i)
	{
		desk d;
		int left = CD_WINDOW_HALF, right = -CD_WINDOW_HALF;

		ready(&d);
		d.p.value[CD_PANEL_SLED] = (signed char)zones[i];
		d.p.value[CD_PANEL_JOG] = (signed char)tracks[i];
		d.p.value[CD_PANEL_FOCUS_DIAL] = CD_PUZZLE_FOCUS + 6; // far off: broad
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		for (int k = 0; k < d.w.count; ++k)
			if (d.w.rects[k].colour >= CD_WINDOW_SPOT_DIM && d.w.rects[k].colour <= CD_WINDOW_SPOT_HOT)
			{
				left = d.w.rects[k].x0 < left ? d.w.rects[k].x0 : left;
				right = d.w.rects[k].x1 > right ? d.w.rects[k].x1 : right;
			}
		CHECK(left >= -CD_WINDOW_STRIP - 4 && right <= CD_WINDOW_STRIP + 4); // (4 over at most: cd_window.c)
		CHECK(right - left >= 40); // still broad: not cut down
		// Focused: on its track
		d.p.value[CD_PANEL_FOCUS_DIAL] = CD_PUZZLE_FOCUS;
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		for (int k = 0; k < d.w.count; ++k)
			if (d.w.rects[k].colour == CD_WINDOW_SPOT_CORE)
				CHECK_EQ(cd_window_track_x(zones[i], tracks[i]), (d.w.rects[k].x0 + d.w.rects[k].x1) / 2);
	}
}

// Whatever the panel's at, the window's rects stay inside it and within their number
static void anything_stays_inside(void)
{
	unsigned seed = 12345;
	desk d;

	ready(&d);
	for (int f = 0; f < 20000; ++f)
	{
		seed = seed * 1103515245u + 12345u;
		switch ((seed >> 16) & 7)
		{
		case 0:
			d.p.value[CD_PANEL_SLED] = (signed char)((seed >> 20) & 7);
			break;
		case 1:
			d.p.value[CD_PANEL_JOG] = (signed char)((int)((seed >> 20) % 199) - 99);
			break;
		case 2:
			d.p.value[CD_PANEL_SPINDLE] = (signed char)((seed >> 20) & 15);
			break;
		case 3:
			d.p.value[CD_PANEL_FOCUS_DIAL] = (signed char)((int)((seed >> 20) % 17) - 8);
			break;
		case 4:
			d.z.c2 = (unsigned char)((seed >> 20) % 12);
			break;
		case 5:
			d.p.hold = (unsigned char)((seed >> 20) & 1 ? 20 : 0);
			break;
		case 6:
			d.z.files = (unsigned char)((seed >> 20) & 7);
			d.z.toc = (seed >> 23) & 1;
			break;
		default:
			break;
		}
		cd_window_step(&d.w, &d.z, &d.p, (seed >> 24) % 13);
		all_inside(&d.w);
	}
}

/*
 * The power column's displays: each capacitor's charge out of its size, and the laser's C2 out of
 * the power it reads at, coloured under / at / over. Lit before the laser's on: the first layer's
 * played with them. The laser's power is 9 in every zone
 */
static void the_power_displays_say_how_much(void)
{
	static const struct
	{
		bool powered;
		int zone, c1, c2;
		const char *one, *two, *laser;
		int ink;
	} cases[] = {
		{false, 0, 0, 0, " 0/7 ", " 0/11", " 0/9 ", CD_WINDOW_INK_UNDER}, // the start
		{false, 0, 7, 4, " 7/7 ", " 4/11", " 4/9 ", CD_WINDOW_INK_UNDER},
		{false, 0, 0, 11, " 0/7 ", "11/11", "11/9 ", CD_WINDOW_INK_OVER}, // C2 charged full: over
		{false, 6, 7, 9, " 7/7 ", " 9/11", " 9/9 ", CD_WINDOW_INK_AT},	  // the sled anywhere: 9 turns it on
		{true, 3, 0, 9, " 0/7 ", " 9/11", " 9/9 ", CD_WINDOW_INK_AT},
		{true, 7, 5, 9, " 5/7 ", " 9/11", " 9/9 ", CD_WINDOW_INK_AT}, // one power, every zone
	};

	for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i)
	{
		desk d;

		ready(&d);
		d.z.powered = cases[i].powered;
		d.p.value[CD_PANEL_SLED] = (signed char)cases[i].zone;
		d.z.c1 = (unsigned char)cases[i].c1;
		d.z.c2 = (unsigned char)cases[i].c2;
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
		CHECK(strcmp(d.w.power[CD_WINDOW_POWER_C1], cases[i].one) == 0);
		CHECK(strcmp(d.w.power[CD_WINDOW_POWER_C2], cases[i].two) == 0);
		CHECK(strcmp(d.w.power[CD_WINDOW_POWER_LASER], cases[i].laser) == 0);
		// (the laser's ink before it's on: its own or, flashing, red: its own test)
		CHECK(cases[i].ink == d.w.power_ink[CD_WINDOW_POWER_LASER] ||
			  (!cases[i].powered && d.w.power_ink[CD_WINDOW_POWER_LASER] == CD_WINDOW_INK_ALARM));
		CHECK_EQ(CD_WINDOW_INK_PLAIN, d.w.power_ink[CD_WINDOW_POWER_C1]);
		CHECK_EQ(CD_WINDOW_INK_PLAIN, d.w.power_ink[CD_WINDOW_POWER_C2]);
	}
}

/*
 * Solved (cd_window.h, "Solved"): the last read's answer shows first, then the loop in place of the
 * live view. The disc's 16 sectors go green the middle out, never back to grey while it's on the
 * disc; then the map, the buses' sectors green from Low's end (the left), High green only once both
 * buses are, the readout's words in step. Then round again, the same
 */
static void solved_it_loops_the_disc_then_the_buses(void)
{
	desk d;
	int green_before = 0, words_changed = 0;
	char word[CD_WINDOW_COLUMNS + 1] = "";
	bool saw_map = false, saw_high = false;

	ready(&d);
	d.z.toc = d.z.toc_repaired = true;
	d.z.files = 7; // all three: solved
	cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_SOLVED);
	CHECK(d.w.after > 0);
	CHECK(spot(&d.w) >= 0); // the answer, on the live view still
	for (int f = 0; f < CD_WINDOW_AFTER; ++f)
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	CHECK_EQ(0, d.w.after);
	for (int t = 0; t < CD_WINDOW_LOOP - 1; ++t) // (its first step is 1: a turn of it, then the wrap to 0)
	{
		const int green = count(&d.w, CD_WINDOW_SECTOR_READ);

		CHECK(d.w.count <= CD_WINDOW_RECTS);
		CHECK_EQ(-1, spot(&d.w)); // nothing live: no spot, no scratch
		CHECK_EQ(0, count(&d.w, CD_WINDOW_SCRATCH));
		if (strcmp(word, d.w.readout[0]) != 0)
		{
			memcpy(word, d.w.readout[0], sizeof word);
			++words_changed;
		}
		if (count(&d.w, CD_WINDOW_FOUND) == 0)
		{
			// The disc: 16 sectors, green growing, the green ones the leftmost
			CHECK_EQ(16, d.w.count);
			CHECK(green >= green_before);
			for (int k = 0; k < d.w.count; ++k)
				for (int j = 0; j < d.w.count; ++j)
					if (d.w.rects[k].colour == CD_WINDOW_SECTOR_READ && d.w.rects[j].colour == CD_WINDOW_SECTOR)
						CHECK(d.w.rects[k].x0 <= d.w.rects[j].x0);
			CHECK(!saw_map);
		}
		else
		{
			// The map: Low (orange) left, High (grey till the buses are in) right, 12 bus sectors
			const int low = first(&d.w, CD_WINDOW_FOUND);
			int bus_green = 0, high_green = 0;

			if (!saw_map)
				green_before = 0;
			saw_map = true;
			CHECK(d.w.rects[low].x0 < 0);
			for (int k = 0; k < d.w.count; ++k)
			{
				const cd_window_rect *r = &d.w.rects[k];
				const bool bus = r->y1 - r->y0 < 20;

				if (r->colour == CD_WINDOW_SECTOR_READ)
				{
					bus_green += bus;
					high_green += !bus;
				}
				for (int j = 0; j < d.w.count; ++j)
					if (bus && r->colour == CD_WINDOW_SECTOR_READ && d.w.rects[j].colour == CD_WINDOW_SECTOR &&
						d.w.rects[j].y1 - d.w.rects[j].y0 < 20)
						CHECK(r->x0 <= d.w.rects[j].x0); // filled from Low's end
			}
			CHECK(bus_green >= green_before);
			CHECK(high_green == 0 || bus_green == 12);
			saw_high |= high_green > 0;
			green_before = bus_green;
		}
		if (!saw_map)
			green_before = green;
		cd_window_step(&d.w, &d.z, &d.p, CD_PUZZLE_NOTHING);
	}
	CHECK(saw_map);
	CHECK(saw_high);
	CHECK_EQ(3, words_changed); // READ OK, LOADING, LOAD OK
	// And round again: the disc, from grey
	CHECK_EQ(0, count(&d.w, CD_WINDOW_FOUND));
	CHECK(count(&d.w, CD_WINDOW_SECTOR_READ) <= 1);
	CHECK_EQ(0, strncmp(d.w.readout[0], "READ OK", 7));
}

void run_cd_window_tests(void)
{
	RUN(solved_it_loops_the_disc_then_the_buses);
	RUN(the_power_displays_say_how_much);
	RUN(the_readout_says_what_stops_a_read);
	RUN(the_blurred_spot_stays_on_the_strip);
	RUN(dark_till_the_laser_is_on);
	RUN(the_laser_flashes_till_it_is_on);
	RUN(the_lamps_show_each_file_read);
	RUN(the_spot_shows_the_power);
	RUN(the_spot_shows_the_focus);
	RUN(the_sectors_show_the_speed);
	RUN(a_held_read_shows_on_the_sectors);
	RUN(a_read_answer_stays_a_moment);
	RUN(a_flare_blows_the_spot_up);
	RUN(each_answer_looks_different);
	RUN(a_read_file_lights_its_track);
	RUN(tracks_across_the_strip);
	RUN(the_scratch_comes_round);
	RUN(the_readout_says_where_and_what);
	RUN(anything_stays_inside);
}
