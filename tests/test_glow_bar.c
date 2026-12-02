#include "test.h"
#include "../src/game/glow_bar.h"

/*
 * A bar of light's cells (game/glow_bar.h): the tubes' glow, turned with them. Each test writes a
 * bar into a pool as the Saturn's layer would hold it, then puts the screen back together from the
 * rows it says it lit, and looks at the pixels: bright on the line, falling off, dark past its
 * reach, and nothing written outside the cells it listed.
 */

#define COLS 40 // the screen: 320 x 224 pixels
#define ROWS 28
#define POOL 400
#define FIRST 100 // the pool's first character (any: the rows give characters, the test turns them back)

static unsigned short table[GLOW_BAR_TABLE];
static unsigned int pool[POOL * GLOW_BAR_CELL_WORDS];
static unsigned char screen[ROWS * 8][COLS * 8];

// The screen from the bar's rows: each listed cell's pixels where it is, the rest 0
static void rebuild(const glow_bar_rows *r)
{
	for (int y = 0; y < ROWS * 8; ++y)
		for (int x = 0; x < COLS * 8; ++x)
			screen[y][x] = 0;
	for (int row = r->box[1]; row <= r->box[3]; ++row)
	{
		const int i = row - r->box[1];

		for (int k = 0; k < r->n[i]; ++k)
		{
			const int cell = r->first[i] - FIRST + k, col = r->x0[i] + k;

			CHECK(cell >= 0 && cell < POOL);
			CHECK(col >= r->box[0] && col <= r->box[2]);
			for (int y = 0; y < 8; ++y)
				for (int x = 0; x < 8; ++x)
					screen[row * 8 + y][col * 8 + x] =
						(unsigned char)((pool[cell * GLOW_BAR_CELL_WORDS + y] >> (28 - 4 * x)) & 15);
		}
	}
}

static int write(glow_bar_rows *r, int x0, int y0, int x1, int y1, int core, int reach)
{
	return glow_bar_write(r, pool, FIRST, POOL, table, x0, y0, x1, y1, core, reach, COLS, ROWS);
}

// The table: bright at the line, dark at its last step, never brighter further out
static void the_light_falls_away(void)
{
	glow_bar_table(table);
	for (int n = 0; n < 4; ++n)
	{
		int before = 1000;

		for (int k = 0; k <= GLOW_BAR_STEPS; ++k)
		{
			const unsigned short w = table[n * (GLOW_BAR_STEPS + 1) + k];
			const int sum = (w >> 12) + ((w >> 8) & 15) + ((w >> 4) & 15) + (w & 15);

			CHECK(sum <= before);
			before = sum;
			if (k == 0)
				CHECK(sum >= 4 * 14); // full at the line (14 or 15 a pixel, dithered)
		}
		CHECK_EQ(0, table[n * (GLOW_BAR_STEPS + 1) + GLOW_BAR_STEPS]);
	}
}

// Level, across the middle: lit along it, dark past its reach, its ends rounded off
static void a_level_bar_lights_its_line(void)
{
	glow_bar_rows r;
	const int used = write(&r, 60, 100, 260, 100, 2, 16);

	CHECK(used > 0);
	rebuild(&r);
	for (int x = 70; x <= 250; x += 10) // (its end pixels are a little dimmer: sampled 4 at a time)
	{
		CHECK(screen[100][x] >= 14);
		CHECK(screen[101][x] >= 14);
		CHECK(screen[100 + 2 + 17][x] == 0); // past the core and the reach
		CHECK(screen[100 - 2 - 17][x] == 0);
		CHECK(screen[100 + 8][x] > 0 && screen[100 + 8][x] < 14); // in its fall
	}
	CHECK(screen[100][60 - 20] == 0); // past its ends
	CHECK(screen[100][260 + 20] == 0);
	CHECK(screen[100][60 - 6] > 0);	  // its end's light, rounded off past it
	// Cells: the rows its light reaches (5 of 8 pixels), each the line's 27 cells and its ends: not
	// the whole screen
	CHECK(used < 5 * 32);
}

// On a slant: lit along its line, the cells only near it (not the whole of its box)
static void a_slanted_bar_lights_only_near_its_line(void)
{
	glow_bar_rows r;
	const int used = write(&r, 40, 30, 280, 200, 3, 12);
	int boxed = 0;

	CHECK(used > 0);
	rebuild(&r);
	for (int k = 1; k < 16; ++k) // (not its very ends: sampled 4 pixels at a time, a little dimmer)
	{
		const int x = 40 + (240 * k) / 16, y = 30 + (170 * k) / 16;

		CHECK(screen[y][x] >= 13);
	}
	// Far off the line, inside its box: dark, and those cells never written
	CHECK(screen[180][60] == 0);
	CHECK(screen[40][260] == 0);
	boxed = (r.box[2] - r.box[0] + 1) * (r.box[3] - r.box[1] + 1);
	CHECK(used * 3 < boxed); // a third of its box at most: the rest's left alone
	printf("  slanted: %d cells of its box's %d\n", used, boxed);
}

// Every pixel's level is what its distance to the bar says: dark only past the reach, lit within it
static void each_pixel_by_its_distance(void)
{
	glow_bar_rows r;
	const int ax = 50, ay = 180, bx = 250, by = 60, core = 2, reach = 14;
	int checked = 0;

	write(&r, ax, ay, bx, by, core, reach);
	rebuild(&r);
	for (int y = 0; y < ROWS * 8; y += 3)
		for (int x = 0; x < COLS * 8; x += 3)
		{
			// The distance to the segment, squared, against the light's edge (floats: the PC's test only)
			const double vx = bx - ax, vy = by - ay, wx = x - ax, wy = y - ay;
			double t = (vx * wx + vy * wy) / (vx * vx + vy * vy), ex, ey, d;

			t = t < 0 ? 0 : t > 1 ? 1 : t;
			ex = ax + t * vx - x;
			ey = ay + t * vy - y;
			d = ex * ex + ey * ey;
			if (d > (core + reach + 6) * (core + reach + 6))
				CHECK_EQ(0, screen[y][x]);
			else if (d < core * core)
				CHECK(screen[y][x] >= 12);
			++checked;
		}
	CHECK(checked > 5000);
}

// Off the screen: nothing; its ends off the screen: the part on it, clipped to the screen's cells
static void off_the_screen_it_is_cut(void)
{
	glow_bar_rows r;

	CHECK_EQ(0, write(&r, -400, -300, -100, -200, 2, 16));
	CHECK(write(&r, -2000, 112, 3000, 112, 2, 16) > 0);
	CHECK(r.box[0] == 0 && r.box[2] == COLS - 1);
	rebuild(&r);
	CHECK(screen[112][0] >= 14 && screen[112][319] >= 14);
	CHECK(write(&r, 160, -8000, 160, 8000, 2, 16) > 0);
	CHECK(r.box[1] == 0 && r.box[3] == ROWS - 1);
}

// A pool too small for it: -1 (nothing to show), never past its end
static void a_full_pool_says_so(void)
{
	glow_bar_rows r;

	pool[5 * GLOW_BAR_CELL_WORDS] = 0xDEADBEEFu;
	CHECK_EQ(-1, glow_bar_write(&r, pool, FIRST, 5, table, 0, 0, 319, 223, 4, 32, COLS, ROWS));
	CHECK_EQ(0xDEADBEEFu, pool[5 * GLOW_BAR_CELL_WORDS]);
}

/*
 * The cheap way (ready-made cells, glow_bar_names): the screen it makes, against the per-pixel bar's
 * with the same widths. Between the ends, the two agree to within a few levels nearly everywhere
 * (the direction's to 5.6 degrees, the distance to a pixel, the dither the same); past the light,
 * both dark
 */
static unsigned int patterns[GLOW_BAR_PATTERNS * GLOW_BAR_CELL_WORDS];
static unsigned char reference[ROWS * 8][COLS * 8];

static void rebuild_names(const glow_bar_rows *r, const unsigned short *names)
{
	for (int y = 0; y < ROWS * 8; ++y)
		for (int x = 0; x < COLS * 8; ++x)
			screen[y][x] = 0;
	for (int row = r->box[1]; row <= r->box[3]; ++row)
	{
		const int i = row - r->box[1];

		for (int k = 0; k < r->n[i]; ++k)
		{
			const int name = names[r->first[i] + k], cell = (name & 0xFFF) - FIRST, col = r->x0[i] + k;

			CHECK_EQ(3, name >> 12); // its palette
			CHECK(cell >= 0 && cell < GLOW_BAR_PATTERNS);
			for (int y = 0; y < 8; ++y)
				for (int x = 0; x < 8; ++x)
					screen[row * 8 + y][col * 8 + x] =
						(unsigned char)((patterns[cell * GLOW_BAR_CELL_WORDS + y] >> (28 - 4 * x)) & 15);
		}
	}
}

static void ready_made_cells_match_the_pixels(void)
{
	static const short bars[][4] = {{60, 100, 260, 100}, {40, 30, 280, 200}, {300, 20, 30, 210}, {160, 10, 170, 215},
									{20, 180, 300, 150}};
	static unsigned short names[2000];

	glow_bar_table(table);
	glow_bar_patterns(patterns, table);
	for (unsigned b = 0; b < sizeof bars / sizeof bars[0]; ++b)
	{
		glow_bar_rows r;
		const int x0 = bars[b][0], y0 = bars[b][1], x1 = bars[b][2], y1 = bars[b][3];
		const double vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy;
		int used, written, close = 0, compared = 0, worst = 0;

		written = write(&r, x0, y0, x1, y1, GLOW_BAR_CORE, GLOW_BAR_REACH);
		CHECK(written > 0);
		rebuild(&r);
		for (int y = 0; y < ROWS * 8; ++y)
			for (int x = 0; x < COLS * 8; ++x)
				reference[y][x] = screen[y][x];
		used = glow_bar_names(&r, names, 2000, FIRST, 3, x0, y0, x1, y1, COLS, ROWS);
		CHECK(used > 0);
		rebuild_names(&r, names);
		for (int y = 0; y < ROWS * 8; ++y)
			for (int x = 0; x < COLS * 8; ++x)
			{
				// (between the ends only: past them the two round off differently)
				const double t = ((x - x0) * vx + (y - y0) * vy) / len2;
				const int diff = screen[y][x] > reference[y][x] ? screen[y][x] - reference[y][x] : reference[y][x] - screen[y][x];

				if (t < 0.05 || t > 0.95)
					continue;
				++compared;
				close += diff <= 3;
				worst = diff > worst ? diff : worst;
			}
		CHECK(close * 100 >= compared * 98);
		printf("  bar %u: %d names (the pixels' way: %d cells), %d of %d pixels within 3 levels, worst %d\n", b, used,
			   written, close, compared, worst);
	}
}

void run_glow_bar_tests(void)
{
	RUN(the_light_falls_away);
	RUN(a_level_bar_lights_its_line);
	RUN(a_slanted_bar_lights_only_near_its_line);
	RUN(each_pixel_by_its_distance);
	RUN(off_the_screen_it_is_cut);
	RUN(a_full_pool_says_so);
	RUN(ready_made_cells_match_the_pixels);
}
