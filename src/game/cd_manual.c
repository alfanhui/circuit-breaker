#include <string.h>
#include "cd_manual.h"
#include "cd_panel.h"		 // the pad's bits
#include "cd_panel_labels.h" // the 5 x 7 letters' bits (tools/make_labels.py)
#include "walker.h"			 // walker_sin, walker_cos: the way you face
#include "../utils/fastmath.h" // ASR: a signed shift without libgcc's routine

/*
 * The card's sheets: a title each, then a drawing with its labels, no sentences (the user,
 * 2026-11-28: "fewer texts, read a bit more like a ... blueprint, that provides some idea of what's
 * needed to get laser up and running again"; then: "more connection to the Disc. It should just
 * contain the diagrams and labels. At least 1 diagram that contains a pseudo mechanism of the laser
 * reading the disc"). White line drawings on blue, a grid behind, amber for what matters, red for the
 * damage (the disc's red sectors in the sky: level.c). Upper case, as the panel's labels: the one
 * font. A sheet for each thing the laser needs: its power, the drive itself (the mechanism: what each
 * control on the panel moves), its focus, the disc's zones, the read and its repair. Each says what an
 * instrument means, never what to set it to (the power's 9 is the drive's own number, not a setting)
 */
static const char *const titles[CD_MANUAL_PAGES] = {
	"SHEET 1: LASER POWER", "SHEET 2: THE DRIVE", "SHEET 3: FOCUS", "SHEET 4: THE DISC", "SHEET 5: READ",
};

/*
 * Each sheet's drawing, as data (one small routine draws them all: cheaper in the program than a
 * routine for each drawing): marks, then labels. In texels, on the card (x 12 to 227, y 16 to 199):
 * under the title's rule (y 36), over the page's number (y 188)
 */
enum
{
	MARK_END,
	MARK_LINE,	// a line, 2 texels thick
	MARK_BOX,	// a filled rectangle (a highlight, under the lines drawn after it)
	MARK_FRAME, // a rectangle's outline
	MARK_SCALE, // an outline with a tick every 9 up its left side: a capacitor's charge, a unit a tick
	MARK_RING	// a circle round (x0, y0), radius x1, 2 texels thick: the disc seen from above
};

typedef struct
{
	unsigned char kind, ink, x0, y0, x1, y1;
} mark;

typedef struct
{
	unsigned char x, y, ink;
	const char *s; // 0: the end
} label;

#define W CD_MANUAL_CURVE	// white: the drawing's lines
#define A CD_MANUAL_HEADING // amber: what matters
#define T CD_MANUAL_TEXT
#define R CD_MANUAL_DAMAGE	// red: the damage
#define END {MARK_END, 0, 0, 0, 0, 0}
#define LABELS_END {0, 0, 0, 0}

// Sheet 1: C1 (7) and C2 (11) as scales, 9 texels a unit; charge into their tops, dump out of their
// feet, pour between them; C2's 9 marked, wired to the laser, its beam up to the disc
static const mark power_marks[] = {
	{MARK_SCALE, W, 36, 117, 66, 180},	 {MARK_SCALE, W, 110, 81, 140, 180},  {MARK_LINE, A, 104, 99, 146, 99},
	{MARK_LINE, W, 51, 100, 51, 112},	 {MARK_LINE, W, 51, 112, 47, 108},	  {MARK_LINE, W, 51, 112, 55, 108},
	{MARK_LINE, W, 125, 64, 125, 76},	 {MARK_LINE, W, 125, 76, 121, 72},	  {MARK_LINE, W, 125, 76, 129, 72},
	{MARK_LINE, W, 51, 183, 51, 193},	 {MARK_LINE, W, 51, 193, 47, 189},	  {MARK_LINE, W, 51, 193, 55, 189},
	{MARK_LINE, W, 125, 183, 125, 193},	 {MARK_LINE, W, 125, 193, 121, 189},  {MARK_LINE, W, 125, 193, 129, 189},
	{MARK_LINE, W, 70, 140, 104, 140},	 {MARK_LINE, W, 104, 140, 99, 136},	  {MARK_LINE, W, 104, 140, 99, 144},
	{MARK_LINE, W, 70, 156, 104, 156},	 {MARK_LINE, W, 70, 156, 75, 152},	  {MARK_LINE, W, 70, 156, 75, 160},
	{MARK_FRAME, W, 176, 160, 216, 180}, {MARK_LINE, W, 142, 170, 175, 170},  {MARK_FRAME, W, 156, 62, 222, 68},
	{MARK_LINE, A, 196, 70, 196, 158},	 END};
static const label power_labels[] = {{40, 102, T, "+"},	   {57, 104, W, "C1 7"},   {114, 66, T, "+"},
									 {131, 68, W, "C2 11"}, {146, 95, A, "9:FIRE"}, {57, 186, T, "-"},
									 {131, 186, T, "-"},	{76, 128, T, "POUR"},	{182, 167, W, "LASER"},
									 {178, 50, A, "DISC"},	LABELS_END};

/*
 * Sheet 2: the drive, cut through (the mechanism): the disc on its spindle's motor (SPN, its speed),
 * the laser on the sled's rail under it (SLED: the middle to the edge), its lens moved up and down
 * (FOCUS) and side to side (TRK, the track), its beam up to the disc's underside and back. Each
 * thing the panel works, where it is in the drive
 */
static const mark drive_marks[] = {
	{MARK_FRAME, W, 28, 62, 216, 68},	 {MARK_LINE, W, 44, 69, 44, 110},	 {MARK_FRAME, W, 28, 110, 60, 134},
	{MARK_LINE, W, 76, 160, 212, 160},	 {MARK_LINE, W, 76, 160, 81, 156},	 {MARK_LINE, W, 76, 160, 81, 164},
	{MARK_LINE, W, 212, 160, 207, 156},	 {MARK_LINE, W, 212, 160, 207, 164}, {MARK_FRAME, W, 114, 128, 158, 156},
	{MARK_BOX, W, 126, 112, 146, 116},	 {MARK_LINE, W, 128, 117, 128, 127}, {MARK_LINE, W, 144, 117, 144, 127},
	{MARK_LINE, A, 133, 70, 133, 110},	 {MARK_LINE, W, 139, 70, 139, 110},	 {MARK_LINE, W, 104, 102, 104, 126},
	{MARK_LINE, W, 104, 102, 100, 106},	 {MARK_LINE, W, 104, 102, 108, 106}, {MARK_LINE, W, 104, 126, 100, 122},
	{MARK_LINE, W, 104, 126, 108, 122},	 {MARK_LINE, W, 150, 96, 176, 96},	 {MARK_LINE, W, 150, 96, 154, 92},
	{MARK_LINE, W, 150, 96, 154, 100},	 {MARK_LINE, W, 176, 96, 172, 92},	 {MARK_LINE, W, 176, 96, 172, 100},
	{MARK_LINE, W, 159, 142, 188, 142},	 END};
static const label drive_labels[] = {{100, 50, A, "DISC"},	 {36, 119, W, "SPN"},	 {20, 140, T, "MIDDLE"},
									 {190, 72, T, "EDGE"},	 {131, 168, T, "SLED"},	 {121, 138, W, "LASER"},
									 {70, 111, T, "FOCUS"},	 {180, 93, T, "TRK"},	 {192, 139, A, "C2"},
									 LABELS_END};

// Sheet 3: the spot on the disc as the focus turns (wide short of it, a dot at it, wide past it),
// over the S meter's needle against the dial: up short of focus, down past it, 0 at it and far off
static const mark focus_marks[] = {
	{MARK_BOX, W, 70, 56, 92, 78},		{MARK_BOX, A, 117, 64, 123, 70},	{MARK_BOX, W, 146, 56, 168, 78},
	{MARK_LINE, T, 24, 136, 216, 136},	{MARK_LINE, A, 120, 112, 120, 160}, {MARK_LINE, W, 24, 136, 84, 136},
	{MARK_LINE, W, 84, 136, 100, 118},	{MARK_LINE, W, 100, 118, 108, 116}, {MARK_LINE, W, 108, 116, 120, 136},
	{MARK_LINE, W, 120, 136, 132, 156}, {MARK_LINE, W, 132, 156, 140, 154}, {MARK_LINE, W, 140, 154, 156, 136},
	{MARK_LINE, W, 156, 136, 216, 136}, END};
static const label focus_labels[] = {{18, 64, T, "SPOT"},	   {106, 103, A, "FOCUS"},	  {66, 142, T, "SHORT"},
									 {144, 123, T, "PAST"},	   {24, 166, T, "FAR OFF: 0"}, {156, 166, T, "FAR OFF: 0"},
									 {18, 124, T, "NEEDLE"},	   LABELS_END};

/*
 * Sheet 4: the disc seen from above: its 8 zones, the middle to the edge (zone 2 lit: 20:00:00 is in
 * it, 2 minutes on from its first, 18:00:00), the spin fast inside and slow outside, and its damaged
 * sectors in red, as the disc in the sky shows them
 */
static const mark disc_marks[] = {
	{MARK_RING, W, 82, 110, 6, 0},		{MARK_RING, W, 82, 110, 12, 0},		{MARK_RING, W, 82, 110, 18, 0},
	{MARK_RING, W, 82, 110, 24, 0},		{MARK_RING, A, 82, 110, 27, 0},		{MARK_RING, W, 82, 110, 30, 0},
	{MARK_RING, W, 82, 110, 35, 0},		{MARK_RING, W, 82, 110, 41, 0},		{MARK_RING, W, 82, 110, 47, 0},
	{MARK_RING, W, 82, 110, 52, 0},		{MARK_RING, W, 82, 110, 58, 0},		{MARK_LINE, R, 111, 89, 128, 78},
	{MARK_LINE, R, 109, 86, 124, 73},	{MARK_LINE, R, 106, 83, 119, 68},	{MARK_LINE, R, 102, 80, 113, 64},
	{MARK_LINE, W, 89, 110, 150, 110},	{MARK_LINE, W, 150, 110, 145, 106}, {MARK_LINE, W, 150, 110, 145, 114},
	{MARK_LINE, A, 108, 103, 158, 92},	END};
static const label disc_labels[] = {{124, 50, R, "DAMAGED"},	 {154, 107, W, "SLED"},		 {162, 89, A, "ZONE 2"},
									{160, 126, T, "20:00:00"}, {160, 136, T, "= 18 + 2"}, {18, 176, T, "IN FAST"},
									{120, 176, T, "OUT SLOW"},
									LABELS_END};

/*
 * Sheet 5: the read: the lock's gauge held till it's full; the TOC first (zone 0, track 0: it lists
 * the files); a damaged sector to the parity grid, where one press flips its row and its column (lit
 * amber), till every lamp's out
 */
static const mark read_marks[] = {
	{MARK_FRAME, W, 24, 50, 104, 62},	{MARK_BOX, A, 27, 53, 80, 59},		{MARK_LINE, W, 80, 66, 102, 66},
	{MARK_LINE, W, 102, 66, 98, 62},	{MARK_LINE, W, 102, 66, 98, 70},	{MARK_LINE, R, 64, 118, 82, 128},
	{MARK_LINE, R, 82, 128, 76, 128},	{MARK_LINE, R, 82, 128, 78, 123},	{MARK_BOX, A, 84, 137, 148, 151},
	{MARK_BOX, A, 101, 104, 115, 168},	{MARK_FRAME, W, 84, 104, 148, 168}, {MARK_LINE, W, 100, 104, 100, 168},
	{MARK_LINE, W, 116, 104, 116, 168}, {MARK_LINE, W, 132, 104, 132, 168}, {MARK_LINE, W, 84, 120, 148, 120},
	{MARK_LINE, W, 84, 136, 148, 136},	{MARK_LINE, W, 84, 152, 148, 152},	{MARK_LINE, W, 156, 144, 110, 144},
	{MARK_LINE, W, 110, 144, 115, 140}, {MARK_LINE, W, 110, 144, 115, 148}, END};
static const label read_labels[] = {{110, 53, W, "LOCK"},	 {40, 68, T, "HOLD"},		  {106, 68, A, "FULL"},
									{18, 82, A, "1 TOC"},	 {60, 82, T, "ZONE 0 TRK 0"}, {18, 92, A, "2 FILES"},
									{72, 92, T, "A  B  C"},	 {18, 108, R, "DAMAGED"},	  {160, 141, W, "PRESS"},
									{94, 174, A, "ALL OUT"}, LABELS_END};

static const mark *const sheet_marks[CD_MANUAL_PAGES] = {power_marks, drive_marks, focus_marks, disc_marks, read_marks};
static const label *const sheet_labels[CD_MANUAL_PAGES] = {power_labels, drive_labels, focus_labels, disc_labels,
														   read_labels};

#undef W
#undef A
#undef T
#undef R
#undef END
#undef LABELS_END

const char *cd_manual_line(int page, int line)
{
	// (line 0 its title, then its labels; "" past them)
	if (line == 0)
		return titles[page];
	for (const label *l = sheet_labels[page]; l->s != 0; ++l)
		if (--line == 0)
			return l->s;
	return "";
}

void cd_manual_init(cd_manual *m)
{
	m->held = false;
	m->page = 0;
	m->event = CD_MANUAL_NONE;
}

bool cd_manual_in_reach(world_point it, world_point you, int yaw)
{
	const int dx = it.x - you.x, dy = it.y - you.y;
	const int far2 = dx * dx + dy * dy;
	// The way you face, x1024 (as the walker moves: walker.c), cut to x64 so the squares below fit
	const int fx = ASR(-walker_sin(yaw), 4), fy = ASR(-walker_cos(yaw), 4); // (ASR: a signed >> 4 is a libgcc call)
	const int along = dx * fx + dy * fy; // how far ahead it is, x64

	if (far2 > CD_MANUAL_REACH * CD_MANUAL_REACH)
		return false;
	if (far2 < 16 * 16)
		return true; // at your feet: whichever way you face (you're stood over it)
	/*
	 * Within 60 degrees of ahead: along / distance >= cos 60 = 1/2, so (squaring, both sides
	 * positive) 4 along^2 >= distance^2 x 64^2. At most 4 x (120 x 64)^2 ~ 236 million: fits an int
	 */
	return along > 0 && 4 * along * along >= far2 * 64 * 64;
}

void cd_manual_step(cd_manual *m, bool in_reach, unsigned struck)
{
	m->event = CD_MANUAL_NONE;
	if (!m->held)
	{
		if (in_reach && (struck & CD_PANEL_PAD_A))
		{
			m->held = true;
			m->event = CD_MANUAL_PICKED_UP;
		}
		return;
	}
	if ((struck & CD_PANEL_PAD_B) || ((struck & CD_PANEL_PAD_A) && m->page == CD_MANUAL_PAGES - 1))
	{
		m->held = false;
		m->event = CD_MANUAL_PUT_DOWN;
		return;
	}
	if (struck & (CD_PANEL_PAD_A | CD_PANEL_PAD_RIGHT | CD_PANEL_PAD_R))
	{
		if (m->page < CD_MANUAL_PAGES - 1)
		{
			m->page++;
			m->event = CD_MANUAL_TURNED;
		}
		else
			m->event = CD_MANUAL_STUCK; // (right on the last page: A puts it down, above)
	}
	else if (struck & (CD_PANEL_PAD_LEFT | CD_PANEL_PAD_L))
	{
		if (m->page > 0)
		{
			m->page--;
			m->event = CD_MANUAL_TURNED;
		}
		else
			m->event = CD_MANUAL_STUCK;
	}
}

/*
 * The picture. Where things are, in texels: the board all of it (its corners cut round), the card
 * on it 12 in from its sides, the clip over the card's top, the heading under the clip, the lines
 * 9 apart, the page's number at the foot
 */
#define CARD_X0 12
#define CARD_X1 227
#define CARD_Y0 16
#define CARD_Y1 199
#define CLIP_X0 92
#define CLIP_X1 147
#define CLIP_Y0 4
#define CLIP_Y1 22
#define TEXT_X 18
#define HEADING_Y 27
#define FOOT_Y 188

// A texel: the left of each pair in the high 4 bits. (x >> 1: a constant shift)
static void dot(unsigned char *px, int x, int y, int ink)
{
	unsigned char *b;

	if (x < 0 || x >= CD_MANUAL_WIDTH || y < 0 || y >= CD_MANUAL_HEIGHT)
		return;
	b = &px[(y * CD_MANUAL_WIDTH + x) >> 1];
	*b = (x & 1) ? (unsigned char)((*b & 0xF0) | ink) : (unsigned char)((*b & 0x0F) | (ink << 4));
}

/*
 * A rectangle, inclusive: each row's odd ends a texel at a time, the pairs between a byte at a time
 * (the card's 216 x 184 a texel each was ~40,000 calls of dot() at each turn of a page: frames on
 * the SH-2). Clipped to the picture
 */
static void fill(unsigned char *px, int x0, int y0, int x1, int y1, int ink)
{
	const unsigned char pair = (unsigned char)((ink << 4) | ink);

	x0 = x0 < 0 ? 0 : x0;
	y0 = y0 < 0 ? 0 : y0;
	x1 = x1 >= CD_MANUAL_WIDTH ? CD_MANUAL_WIDTH - 1 : x1;
	y1 = y1 >= CD_MANUAL_HEIGHT ? CD_MANUAL_HEIGHT - 1 : y1;
	for (int y = y0; y <= y1; ++y)
	{
		int a = x0, b = x1;

		if (a & 1)
			dot(px, a++, y, ink); // (the right of a pair)
		if (!(b & 1) && b >= a)
			dot(px, b--, y, ink); // (the left of a pair)
		if (b > a)
			memset(&px[(y * CD_MANUAL_WIDTH + a) >> 1], pair, (size_t)((b - a + 1) >> 1));
	}
}

// A line, two texels thick (one would break up as the diagonals of the '/' did: SKILLS.md)
static void line(unsigned char *px, int x0, int y0, int x1, int y1, int ink)
{
	const int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0; // dy <= 0
	const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;

	// Bresenham's: adds and compares only. Both tests on the error as it was before this step (e2):
	// testing the second on the error the first had just changed overshot the end on some slopes,
	// and never stopped (the blueprint's arrowheads, 2026-11-28: the tests hung)
	for (;;)
	{
		const int e2 = 2 * err;

		dot(px, x0, y0, ink);
		dot(px, x0, y0 + 1, ink);
		if (x0 == x1 && y0 == y1)
			return;
		if (e2 >= dy)
		{
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx)
		{
			err += dx;
			y0 += sy;
		}
	}
}

// Text from (x, y), its top left, 6 texels a character: the glyphs' bits (a column's from a table)
static void text(unsigned char *px, int x, int y, const char *s, int ink)
{
	/*
	 * One copy of the glyphs' string, searched and counted from: two uses of the literal can be two
	 * copies (MSVC keeps them apart), and then a glyph's place found in one and counted from the
	 * other is nonsense (the first pages drawn on the PC were all garbled letters)
	 */
	static const char glyphs[] = CD_PANEL_GLYPH_CHARS;
	static const unsigned char bits[sizeof glyphs - 1][7] = CD_PANEL_GLYPH_BITS;
	static const unsigned char column[5] = {0x10, 0x08, 0x04, 0x02, 0x01};

	for (; *s != '\0'; ++s, x += 6)
	{
		const char *g = *s == ' ' ? 0 : strchr(glyphs, *s);

		if (g == 0)
			continue;
		for (int r = 0; r < 7; ++r)
			for (int c = 0; c < 5; ++c)
				if (bits[g - glyphs][r] & column[c])
					dot(px, x + c, y + r, ink); // (clipped: a label near the card's edge can't write past the picture)
	}
}

// A circle round (cx, cy): the midpoint way, adds and compares only, a texel in each of its 8 octants
static void ring(unsigned char *px, int cx, int cy, int r, int ink)
{
	int x = r, y = 0, err = 1 - r;

	while (x >= y)
	{
		dot(px, cx + x, cy + y, ink);
		dot(px, cx - x, cy + y, ink);
		dot(px, cx + x, cy - y, ink);
		dot(px, cx - x, cy - y, ink);
		dot(px, cx + y, cy + x, ink);
		dot(px, cx - y, cy + x, ink);
		dot(px, cx + y, cy - x, ink);
		dot(px, cx - y, cy - x, ink);
		++y;
		if (err < 0)
			err += 2 * y + 1;
		else
		{
			--x;
			err += 2 * (y - x) + 1;
		}
	}
}

// A sheet's marks (above): its first half (half 0) or the rest (1), a frame each (cd_manual_draw_part)
static void marks(unsigned char *px, int page, int half)
{
	int n = 0, k = 0;

	for (const mark *m = sheet_marks[page]; m->kind != MARK_END; ++m)
		++n;
	for (const mark *m = sheet_marks[page]; m->kind != MARK_END; ++m, ++k)
		if ((k < (n >> 1)) == (half == 0))
		switch (m->kind)
		{
		case MARK_LINE:
			line(px, m->x0, m->y0, m->x1, m->y1, m->ink);
			break;
		case MARK_BOX:
			fill(px, m->x0, m->y0, m->x1, m->y1, m->ink);
			break;
		case MARK_FRAME:
		case MARK_SCALE: // (and a scale's ticks)
			line(px, m->x0, m->y0, m->x1, m->y0, m->ink);
			line(px, m->x0, m->y1, m->x1, m->y1, m->ink);
			line(px, m->x0, m->y0, m->x0, m->y1, m->ink);
			line(px, m->x1, m->y0, m->x1, m->y1, m->ink);
			if (m->kind == MARK_SCALE)
				for (int y = m->y1 - 9; y > m->y0; y -= 9)
					line(px, m->x0, y, m->x0 + 6, y, m->ink);
			break;
		case MARK_RING: // (two radii, 2 texels thick, as the lines)
			ring(px, m->x0, m->y0, m->x1, m->ink);
			ring(px, m->x0, m->y0, m->x1 - 1, m->ink);
			break;
		}
}

void cd_manual_draw_part(unsigned char *px, int page, int part)
{
	char foot[6] = "1/5 >";

	if (page < 0 || page >= CD_MANUAL_PAGES)
		return;
	switch (part)
	{
	case 0:
		// The board, its corners cut by 2 (a rounded board's look), its edge a shade lighter
		memset(px, (CD_MANUAL_BOARD << 4) | CD_MANUAL_BOARD, CD_MANUAL_BYTES);
		fill(px, 0, 0, CD_MANUAL_WIDTH - 1, 1, CD_MANUAL_BOARD_EDGE);
		fill(px, 0, 0, 1, CD_MANUAL_HEIGHT - 1, CD_MANUAL_BOARD_EDGE);
		fill(px, CD_MANUAL_WIDTH - 2, 0, CD_MANUAL_WIDTH - 1, CD_MANUAL_HEIGHT - 1, CD_MANUAL_BOARD_EDGE);
		fill(px, 0, CD_MANUAL_HEIGHT - 2, CD_MANUAL_WIDTH - 1, CD_MANUAL_HEIGHT - 1, CD_MANUAL_BOARD_EDGE);
		for (int k = 0; k < 2; ++k)
		{
			const int far = 1 - k; // 2 texels in at the very corner, 1 the next row
			fill(px, 0, k, far, k, CD_MANUAL_CLEAR);
			fill(px, CD_MANUAL_WIDTH - 1 - far, k, CD_MANUAL_WIDTH - 1, k, CD_MANUAL_CLEAR);
			fill(px, 0, CD_MANUAL_HEIGHT - 1 - k, far, CD_MANUAL_HEIGHT - 1 - k, CD_MANUAL_CLEAR);
			fill(px, CD_MANUAL_WIDTH - 1 - far, CD_MANUAL_HEIGHT - 1 - k, CD_MANUAL_WIDTH - 1, CD_MANUAL_HEIGHT - 1 - k,
				 CD_MANUAL_CLEAR);
		}
		// The card, a blueprint: its grid, every 12 texels; the clip, a bar over the card's top, a
		// shade along its foot, its hinge
		fill(px, CARD_X0, CARD_Y0, CARD_X1, CARD_Y1, CD_MANUAL_PAPER);
		for (int x = CARD_X0 + 6; x < CARD_X1; x += 12)
			fill(px, x, CARD_Y0, x, CARD_Y1, CD_MANUAL_RULE);
		for (int y = CARD_Y0 + 6; y < CARD_Y1; y += 12)
			fill(px, CARD_X0, y, CARD_X1, y, CD_MANUAL_RULE);
		fill(px, CLIP_X0, CLIP_Y0, CLIP_X1, CLIP_Y1, CD_MANUAL_CLIP);
		fill(px, CLIP_X0, CLIP_Y1 - 2, CLIP_X1, CLIP_Y1, CD_MANUAL_CLIP_SHADE);
		fill(px, CLIP_X0 + 20, CLIP_Y0 + 4, CLIP_X1 - 20, CLIP_Y0 + 7, CD_MANUAL_CLIP_SHADE);
		// The heading, a rule under it
		text(px, TEXT_X, HEADING_Y, titles[page], CD_MANUAL_HEADING);
		fill(px, TEXT_X - 2, HEADING_Y + 9, CARD_X1 - 6, HEADING_Y + 9, CD_MANUAL_HEADING);
		break;
	case 1:
	case 2:
		marks(px, page, part - 1);
		break;
	default:
		for (const label *l = sheet_labels[page]; l->s != 0; ++l)
			text(px, l->x, l->y, l->s, l->ink);
		// The page's number at the foot, and an arrow while there's another page: "2/5 >"
		foot[0] = (char)('1' + page);
		foot[2] = (char)('0' + CD_MANUAL_PAGES);
		foot[4] = page < CD_MANUAL_PAGES - 1 ? '>' : '\0';
		text(px, CARD_X1 - 6 - 6 * 5, FOOT_Y, foot, CD_MANUAL_TEXT);
		break;
	}
}

void cd_manual_draw(unsigned char *px, int page)
{
	for (int part = 0; part < CD_MANUAL_PARTS; ++part)
		cd_manual_draw_part(px, page, part);
}
