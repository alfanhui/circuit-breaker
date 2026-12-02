#include "glow_bar.h"

/*
 * The cells of a bar of light (glow_bar.h). Ported from the bar tried inside jo (2026-11-27, the
 * glow-bar worktree), as the game's own: the same light, the same table, the grid fixed to the
 * screen (no scroll to the pixel: the light's worked out to the pixel anyway).
 */

// The 4 x 4 ordered dither, x 4096 (jo's glows': a level between two shown as a pattern of both)
static const unsigned short bayer[16] = {0 << 12,  8 << 12, 2 << 12,  10 << 12, 12 << 12, 4 << 12,
										 14 << 12, 6 << 12, 3 << 12,  11 << 12, 1 << 12,  9 << 12,
										 15 << 12, 7 << 12, 13 << 12, 5 << 12};

#define LEVELS 15 // a pixel's levels: 0 (see-through: nothing added) to 15

void glow_bar_table(unsigned short *table)
{
	for (int n = 0; n < 4; ++n)
	{
		for (int k = 0; k < GLOW_BAR_STEPS; ++k)
		{
			/*
			 * The light at step k: (1 - d)^2, d the step's middle over the steps, (2k + 1) / 128, in
			 * x65536. (127 - 2k)^2 x 4 is exactly that: no division. Then x the levels, rounded (the
			 * dither adds 0 to 15/16 of a level: the pixel shows the level above that often)
			 */
			const unsigned q = (unsigned)((2 * GLOW_BAR_STEPS - 1 - 2 * k) * (2 * GLOW_BAR_STEPS - 1 - 2 * k)) << 2;
			const unsigned base = q * LEVELS + (1u << 11);
			unsigned short word = 0;

			for (int x = 0; x < 4; ++x)
			{
				unsigned level = (base + bayer[n * 4 + x]) >> 16;

				word = (unsigned short)((word << 4) | (level > LEVELS ? LEVELS : level));
			}
			table[n * (GLOW_BAR_STEPS + 1) + k] = word;
		}
		table[n * (GLOW_BAR_STEPS + 1) + GLOW_BAR_STEPS] = 0; // past the light's edge: dark
	}
}

// An integer square root (bit by bit: once a bar, for its length)
static unsigned root(unsigned v)
{
	unsigned r = 0, bit = 1u << 30;

	while (bit > v)
		bit >>= 2;
	while (bit != 0)
	{
		if (v >= r + bit)
		{
			v -= r + bit;
			r = (r >> 1) + bit;
		}
		else
			r >>= 1;
		bit >>= 2;
	}
	return r;
}

// The cell a pixel's in, the pixel kept a cell off either side of the screen (no shift of a
// negative number: a call of libgcc's routine on the SH-2, compiled for size)
static int cell_of(int x, int cells)
{
	x = x < -8 ? -8 : x > cells * 8 + 8 ? cells * 8 + 8 : x;
	return ((x + 8) >> 3) - 1;
}

/*
 * The light's step for 4 pixels between the bar's ends: by their distance to its line only. All
 * x256: d across the line, core its half width. `scale` turns a distance into steps (x65536)
 */
static inline int side(int d, int core, int reach, int scale)
{
	int a = (d < 0 ? -d : d) - core;

	a = a < 0 ? 0 : a > reach ? reach : a; // (kept within the light: the product below can't overflow)
	a = (int)(((unsigned)a * (unsigned)scale) >> 16);
	return a > GLOW_BAR_STEPS ? GLOW_BAR_STEPS : a;
}

// The same past an end: the distance to the end too (t along it from the first end, far its length),
// the two put together as an octagon's (the larger and 3/8 of the smaller: no square root)
static inline int step(int t, int d, int core, int far, int reach, int scale)
{
	int a = (d < 0 ? -d : d) - core;
	const int e = t < 0 ? -t : t > far ? t - far : 0;

	a = a < 0 ? 0 : a;
	if (e > 0)
	{
		const int lo = a < e ? a : e;

		a = (a > e ? a : e) + (lo >> 2) + (lo >> 3);
	}
	a = a > reach ? reach : a;
	a = (int)(((unsigned)a * (unsigned)scale) >> 16);
	return a > GLOW_BAR_STEPS ? GLOW_BAR_STEPS : a;
}

int glow_bar_write(glow_bar_rows *out, volatile unsigned int *pool, unsigned short first_char, int left,
				   const unsigned short *table, int x0, int y0, int x1, int y1, int core, int reach, int cols, int rows)
{
	const int dx = x1 - x0, dy = y1 - y0;
	const int all = reach + core;
	const int len = (int)root((unsigned)(dx * dx + dy * dy));
	int ux = 256, uy = 0, slope = 0, scale, far, used = 0;
	int lo_y = y0 < y1 ? y0 : y1, hi_y = y0 < y1 ? y1 : y0;

	// Its box in cells: its ends and its light, on the screen
	out->box[0] = (short)cell_of((x0 < x1 ? x0 : x1) - all, cols);
	out->box[1] = (short)cell_of(lo_y - all, rows);
	out->box[2] = (short)cell_of((x0 < x1 ? x1 : x0) + all, cols);
	out->box[3] = (short)cell_of(hi_y + all, rows);
	out->box[0] = out->box[0] < 0 ? 0 : out->box[0];
	out->box[1] = out->box[1] < 0 ? 0 : out->box[1];
	out->box[2] = out->box[2] > cols - 1 ? (short)(cols - 1) : out->box[2];
	out->box[3] = out->box[3] > rows - 1 ? (short)(rows - 1) : out->box[3];
	if (out->box[2] < out->box[0] || out->box[3] < out->box[1] || rows > GLOW_BAR_ROWS_MAX)
		return 0;
	/*
	 * Its direction x256, its slope (x along it for each line, x65536) and the light's scale: the
	 * bar's only divisions, once a frame (on the slave CPU: src/tube_glow.c). None for its cells
	 */
	if (len > 0)
	{
		ux = (dx * 256) / len;
		uy = (dy * 256) / len;
	}
	if (dy != 0)
		slope = (dx * 65536) / dy; // (the ends are kept within +-8192 pixels: dx x 65536 fits)
	far = len * 256;
	scale = (GLOW_BAR_STEPS << 16) / (reach * 256);
	core *= 256;
	reach *= 256;
	for (int r = out->box[1]; r <= out->box[3]; ++r)
	{
		const int i = r - out->box[1];
		const int ya = r * 8, yb = ya + 7;
		// The part of the bar within reach of this row of cells, and where it is across
		const int lo = ya - all > lo_y ? ya - all : lo_y, hi = yb + all < hi_y ? yb + all : hi_y;
		int xa, xb, c0, c1;

		if (dy == 0 || lo > hi)
		{
			// (level, or the row's past its ends: its whole width; past an end, that end)
			xa = x0 < x1 ? x0 : x1;
			xb = x0 < x1 ? x1 : x0;
			if (dy != 0)
				xa = xb = (lo > hi_y) == (y1 > y0) ? x1 : x0;
		}
		else
		{
			xa = x0 + (int)(((long long)(lo - y0) * slope) >> 16);
			xb = x0 + (int)(((long long)(hi - y0) * slope) >> 16);
			if (xa > xb)
			{
				const int swap = xa;

				xa = xb;
				xb = swap;
			}
		}
		c0 = cell_of(xa - all, cols);
		c1 = cell_of(xb + all, cols);
		c0 = c0 < out->box[0] ? out->box[0] : c0;
		c1 = c1 > out->box[2] ? out->box[2] : c1;
		out->x0[i] = (unsigned char)c0;
		out->n[i] = 0;
		out->first[i] = (unsigned short)(first_char + used);
		if (c1 < c0)
			continue;
		if (used + (c1 - c0 + 1) > left)
			return -1;
		out->n[i] = (unsigned char)(c1 - c0 + 1);
		{
			// The middle of the first 4 pixels, from the first end: 2 pixels in
			const int gx = c0 * 8 + 2 - x0;

			for (int y = 0; y < 8; ++y)
			{
				const unsigned short *light = table + (y & 3) * (GLOW_BAR_STEPS + 1);
				volatile unsigned int *dst = pool + (used * GLOW_BAR_CELL_WORDS) + y;
				const int py = ya + y - y0;
				int t = gx * ux + py * uy, d = py * ux - gx * uy;

				for (int c = c0; c <= c1; ++c, dst += GLOW_BAR_CELL_WORDS)
				{
					unsigned word;

					/*
					 * Between the ends (both halves' t within 0 .. far: unsigned, so a t below 0 is
					 * past far too), only the distance to the line counts: most of a bar's cells. Near
					 * an end, the whole test
					 */
					if ((unsigned)t <= (unsigned)far && (unsigned)(t + 4 * ux) <= (unsigned)far)
					{
						word = (unsigned)light[side(d, core, reach, scale)] << 16;
						d -= 4 * uy;
						word |= light[side(d, core, reach, scale)];
					}
					else
					{
						word = (unsigned)light[step(t, d, core, far, reach, scale)] << 16;
						d -= 4 * uy;
						word |= light[step(t + 4 * ux, d, core, far, reach, scale)];
					}
					d -= 4 * uy;
					t += 8 * ux;
					*dst = word;
				}
			}
		}
		used += c1 - c0 + 1;
	}
	return used;
}

/*
 * The ready-made cells (glow_bar.h, "The cheap way"). Directions as 64 over a whole turn, cos x256:
 * cos(j x 5.625 degrees); sin is the same table a quarter turn on (j + 48, as a mask)
 */
static const short cosine[64] = {256,  255,	 251,  245,	 237,  226,	 213,  198,	 181,  162,	 142,  121,	 98,
								 74,   50,	 25,   0,	 -25,  -50,	 -74,  -98,	 -121, -142, -162, -181, -198,
								 -213, -226, -237, -245, -251, -255, -256, -255, -251, -245, -237, -226, -213,
								 -198, -181, -162, -142, -121, -98,	 -74,  -50,	 -25,  0,	 25,   50,	 74,
								 98,   121,	 142,  162,	 181,  198,	 213,  226,	 237,  245,	 251,  255};
#define SINE(j) cosine[((j) + 48) & 63]

// The light's steps by the distance past the core (x256): GLOW_BAR_STEPS at the reach (a constant)
#define FIXED_SCALE ((GLOW_BAR_STEPS << 16) / (GLOW_BAR_REACH * 256))

void glow_bar_patterns(volatile unsigned int *cells, const unsigned short *table)
{
	for (int j = 0; j < GLOW_BAR_ANGLES; ++j)
	{
		const int nx = cosine[j], ny = SINE(j); // (the first half turn: j 0 to 31 of 64)

		for (int o = 0; o < GLOW_BAR_OFFSETS; ++o)
		{
			volatile unsigned int *cell = cells + (j * GLOW_BAR_OFFSETS + o) * GLOW_BAR_CELL_WORDS;

			for (int py = 0; py < 8; ++py)
			{
				const unsigned short *light = table + (py & 3) * (GLOW_BAR_STEPS + 1);
				unsigned word = 0;

				for (int px = 0; px < 8; ++px)
				{
					// The pixel's distance to the line, x256: the cell middle's (o - SPAN pixels) and the
					// pixel's from the middle (half pixels: 2 px - 7) along the normal
					const int d = (o - GLOW_BAR_SPAN) * 256 + (((2 * px - 7) * nx + (2 * py - 7) * ny) / 2);
					int a = (d < 0 ? -d : d) - GLOW_BAR_CORE * 256, step;

					a = a < 0 ? 0 : a;
					step = (int)(((unsigned)a * FIXED_SCALE) >> 16);
					step = step > GLOW_BAR_STEPS ? GLOW_BAR_STEPS : step;
					// (the table's word holds the 4 dither columns' levels: this pixel's column's)
					word = (word << 4) | ((light[step] >> (12 - 4 * (px & 3))) & 15u);
				}
				cell[py] = word;
			}
		}
	}
}

/*
 * The nearest of the 64 directions to (x, y) (any length): the largest dot product. 64 products,
 * once a bar a frame
 */
static int direction(int x, int y)
{
	int best = 0, most = -0x7FFFFFFF;

	for (int j = 0; j < 64; ++j)
	{
		const int dot = x * cosine[j] + y * SINE(j);

		if (dot > most)
		{
			most = dot;
			best = j;
		}
	}
	return best;
}

// Pixels from a sum in half pixels x256 (x512), rounded: kept positive by a bias, so the shift's a
// logical one (a signed shift by 9 is a call of libgcc's routine on the SH-2)
#define BIAS 32768 // pixels: more than any cell's distance can be below 0 (the ends are within +-8192)
static inline int pixels(int halves)
{
	return (int)(((unsigned)(halves + (BIAS << 9) + 256)) >> 9) - BIAS;
}

int glow_bar_names(glow_bar_rows *out, unsigned short *names, int left, unsigned short first_char, int palette, int x0,
				   int y0, int x1, int y1, int cols, int rows)
{
	const int dx = x1 - x0, dy = y1 - y0;
	const int all = GLOW_BAR_CORE + GLOW_BAR_REACH;
	const int len = (int)root((unsigned)(dx * dx + dy * dy));
	const int lo_y = y0 < y1 ? y0 : y1, hi_y = y0 < y1 ? y1 : y0;
	int ux = 256, uy = 0, slope = 0, used = 0;
	int line, start_cap, end_cap; // the ready-made cells' directions: the line's normal, its ends'

	out->box[0] = (short)cell_of((x0 < x1 ? x0 : x1) - all, cols);
	out->box[1] = (short)cell_of(lo_y - all, rows);
	out->box[2] = (short)cell_of((x0 < x1 ? x1 : x0) + all, cols);
	out->box[3] = (short)cell_of(hi_y + all, rows);
	out->box[0] = out->box[0] < 0 ? 0 : out->box[0];
	out->box[1] = out->box[1] < 0 ? 0 : out->box[1];
	out->box[2] = out->box[2] > cols - 1 ? (short)(cols - 1) : out->box[2];
	out->box[3] = out->box[3] > rows - 1 ? (short)(rows - 1) : out->box[3];
	if (out->box[2] < out->box[0] || out->box[3] < out->box[1] || rows > GLOW_BAR_ROWS_MAX)
		return 0;
	// Its true direction x256 (a cell's distance is measured with it: the ready-made cell's direction
	// is only the nearest, and 2.8 degrees off along 300 pixels would be 15 pixels). Three divisions a
	// bar, none a cell
	if (len > 0)
	{
		ux = (dx * 256) / len;
		uy = (dy * 256) / len;
	}
	if (dy != 0)
		slope = (dx * 65536) / dy;
	line = direction(-uy, ux);			  // the normal: u turned a quarter
	start_cap = (line + 16) & 63;		  // -u: out of the first end
	end_cap = (line + 48) & 63;			  // +u: out of the last
	for (int r = out->box[1]; r <= out->box[3]; ++r)
	{
		const int i = r - out->box[1];
		const int ya = r * 8, yb = ya + 7;
		const int lo = ya - all > lo_y ? ya - all : lo_y, hi = yb + all < hi_y ? yb + all : hi_y;
		int xa, xb, c0, c1;

		if (dy == 0 || lo > hi)
		{
			xa = x0 < x1 ? x0 : x1;
			xb = x0 < x1 ? x1 : x0;
			if (dy != 0)
				xa = xb = (lo > hi_y) == (y1 > y0) ? x1 : x0;
		}
		else
		{
			xa = x0 + (int)(((long long)(lo - y0) * slope) >> 16);
			xb = x0 + (int)(((long long)(hi - y0) * slope) >> 16);
			if (xa > xb)
			{
				const int swap = xa;

				xa = xb;
				xb = swap;
			}
		}
		c0 = cell_of(xa - all, cols);
		c1 = cell_of(xb + all, cols);
		c0 = c0 < out->box[0] ? out->box[0] : c0;
		c1 = c1 > out->box[2] ? out->box[2] : c1;
		out->x0[i] = (unsigned char)c0;
		out->n[i] = 0;
		out->first[i] = (unsigned short)used;
		if (c1 < c0)
			continue;
		if (used + (c1 - c0 + 1) > left)
			return -1;
		out->n[i] = (unsigned char)(c1 - c0 + 1);
		{
			// The cell's middle from the first end, in half pixels: (16 c + 7 - 2 x0, 16 r + 7 - 2 y0)
			const int hy = 16 * r + 7 - 2 * y0;
			int hx = 16 * c0 + 7 - 2 * x0;

			for (int c = c0; c <= c1; ++c, hx += 16)
			{
				const int d = pixels(hx * -uy + hy * ux); // across the line (along its normal)
				const int t = pixels(hx * ux + hy * uy);	 // along it from the first end
				const int past = t < 0 ? -t : t > len ? t - len : 0;
				const int across = d < 0 ? -d : d;
				int j, o;

				if (past > across)
				{
					// Past an end, further than across: the end's own light (its normal out of it)
					j = t < 0 ? start_cap : end_cap;
					o = past;
				}
				else
				{
					j = line;
					o = d;
				}
				// (the cells are for the first half turn: the other half is the same cell, the
				// distance's sign turned)
				if (j >= GLOW_BAR_ANGLES)
				{
					j -= GLOW_BAR_ANGLES;
					o = -o;
				}
				o += GLOW_BAR_SPAN;
				o = o < 0 ? 0 : o >= GLOW_BAR_OFFSETS ? GLOW_BAR_OFFSETS - 1 : o; // (the far ones dark)
				names[used++] = (unsigned short)((palette << 12) | (first_char + j * GLOW_BAR_OFFSETS + o));
			}
		}
	}
	return used;
}
