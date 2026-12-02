#ifndef __GLOW_BAR_H__
#define __GLOW_BAR_H__

/*
 * A glow along a line on the screen: a strip light's halo, turned with the tube (docs/CD_BLOCK.md,
 * "The tubes' glow"). The pure part: which 8 x 8 cells of a VDP2 layer it lights, and their pixels.
 *
 * Why it's the game's: jo's glows (jo/glow.h) are discs and rectangles kept square to the screen. A
 * tube seen on a slant ran across its rectangle (johannes-fetz/joengine#115). A bar shape was tried
 * inside jo (2026-11-27) and worked; jo's author suggested its transparency layer instead, which
 * needs 30 fps, and the CD room holds 60. So the bar lives here (the user, 2026-11-28: "Lets put
 * back our glow modification, but not in jo-engine"), and src/tube_glow.c puts it on the screen.
 *
 * How it's lit. Each pixel near the line gets a level (0 dark to 15 full) by its distance to the
 * line: full within `core` pixels of it (the tube itself), then falling as (1 - d)^2 to dark at
 * `reach` pixels further out. Beyond the line's ends, the distance to the end (an octagon's: the
 * larger plus 3/8 of the smaller, no square root). The levels are dithered (a 4 x 4 ordered dither,
 * as jo's glows), so 16 levels read as a smooth fall.
 *
 * Cheap enough to write every frame: the light's computed once for 4 pixels (they share a distance
 * to within a pixel), read from a table already dithered (glow_bar_table: 4 pixels in a load), and
 * only the cells near the line are written: a row of cells at a time, from where the line crosses
 * that row, its reach either side. Divisions: three per bar per frame (its direction and its slope),
 * none per cell or pixel.
 *
 * A cell is 8 rows of 8 pixels, 4 bits a pixel: a 32 bit word a row, the leftmost pixel in the top
 * 4 bits (VDP2's 16 colour characters). Pure C, tested on the PC (tests/test_glow_bar.c).
 */

#define GLOW_BAR_STEPS 64	   // the light's steps, from the line's edge (0, full) to dark (GLOW_BAR_STEPS)
#define GLOW_BAR_ROWS_MAX 32   // rows of cells: the screen's 224 lines are 28
#define GLOW_BAR_CELL_WORDS 8  // a cell: 8 rows of 8 pixels, a 32 bit word each

// The cells a bar lit this frame, row by row of its box (only those near its line)
typedef struct
{
	short box[4];								 // its box in cells: first column, first row, last column, last row
	unsigned char x0[GLOW_BAR_ROWS_MAX];		 // each row's first cell (a column of the screen)
	unsigned char n[GLOW_BAR_ROWS_MAX];			 // and how many (0: none in that row)
	unsigned short first[GLOW_BAR_ROWS_MAX];	 // the character (cell number) of the row's first cell
} glow_bar_rows;

/*
 * The light by the distance to the line, its 4 pixels already dithered: table[(y & 3) *
 * (GLOW_BAR_STEPS + 1) + step], a 16 bit word of 4 levels (the leftmost pixel in the top 4 bits).
 * The last step is dark. Built once (at a load), 520 bytes
 */
#define GLOW_BAR_TABLE (4 * (GLOW_BAR_STEPS + 1))
void glow_bar_table(unsigned short *table);

/*
 * Writes the cells of a bar from (x0, y0) to (x1, y1) (pixels from the screen's top left; either end
 * may be off the screen): `core` pixels either side of its line full, then its light falling over
 * `reach` pixels. The screen's `cols` x `rows` cells (at most GLOW_BAR_ROWS_MAX rows).
 *
 * `pool`: room for `left` cells (GLOW_BAR_CELL_WORDS words each), the first of them character
 * `first_char`: on the Saturn, a frame's part of the layer's cells in VDP2's memory. Returns the
 * cells written (0: none of it on the screen), or -1 if they wouldn't fit (nothing to show then)
 */
int glow_bar_write(glow_bar_rows *out, volatile unsigned int *pool, unsigned short first_char, int left,
				   const unsigned short *table, int x0, int y0, int x1, int y1, int core, int reach, int cols, int rows);

/*
 * The cheap way (2026-11-28, the user: "Look into making the glow a bit cheaper"): the cells made
 * ONCE, at a load, and each frame only the layer's map written, a cell's number each.
 *
 * Why it works: inside one 8 x 8 cell a straight line's light depends on two things only, the line's
 * direction and how far the cell's middle is from it. So there's a set of ready-made cells, one for
 * each direction (GLOW_BAR_ANGLES of them over half a turn: a line has no front or back) and each
 * distance in whole pixels (GLOW_BAR_OFFSETS: from -GLOW_BAR_SPAN to +GLOW_BAR_SPAN). Each frame,
 * each cell near the bar is just "which ready-made cell": two products and a table index. Writing
 * the cells' pixels each frame (glow_bar_write) cost ~16% of a frame; this, a few hundred names.
 *
 * What it gives up: the light's width is fixed in pixels (GLOW_BAR_CORE, GLOW_BAR_REACH) instead of
 * shrinking with distance (a far tube's halo as wide as a near one's), and the bar's ends are
 * square-ish (the larger of the distance to the line and past the end, not the rounded octagon).
 * The direction's to 5.6 degrees, the distance to a pixel: within a cell, under half a pixel off
 */
#define GLOW_BAR_ANGLES 32												 // directions over half a turn (a power of 2)
#define GLOW_BAR_CORE 2													 // pixels either side of the line: full
#define GLOW_BAR_REACH 12												 // then the light's fall to dark, pixels
#define GLOW_BAR_SPAN (GLOW_BAR_CORE + GLOW_BAR_REACH + 6)				 // a cell's middle further than this: dark (6: half its diagonal)
#define GLOW_BAR_OFFSETS (2 * GLOW_BAR_SPAN + 1)						 // distances, -SPAN to +SPAN
#define GLOW_BAR_PATTERNS (GLOW_BAR_ANGLES * GLOW_BAR_OFFSETS)			 // ready-made cells: 1312 (42 KB of VDP2 memory)

/*
 * The ready-made cells, GLOW_BAR_PATTERNS of them, GLOW_BAR_CELL_WORDS words each: direction j (the
 * line's normal at j / GLOW_BAR_ANGLES of half a turn) and distance o (o - GLOW_BAR_SPAN pixels from
 * the cell's middle to the line, along that normal) at cell j * GLOW_BAR_OFFSETS + o. `table` from
 * glow_bar_table. Once, at a load
 */
void glow_bar_patterns(volatile unsigned int *cells, const unsigned short *table);

/*
 * A bar's map names this frame: as glow_bar_write's rows, but out->first[i] is where row i's names
 * start in `names` (n[i] of them), each `palette << 12 | (first_char + its ready-made cell)`: the
 * VBlank writes them into the map. `left`: room in names. Returns the names written, 0 if none of
 * it's on the screen, -1 if they wouldn't fit
 */
int glow_bar_names(glow_bar_rows *out, unsigned short *names, int left, unsigned short first_char, int palette, int x0,
				   int y0, int x1, int y1, int cols, int rows);

#endif
