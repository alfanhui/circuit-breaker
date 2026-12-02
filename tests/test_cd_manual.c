#define _CRT_SECURE_NO_WARNINGS // (MSVC: fopen, for the previews)
#include "test.h"
#include <stdio.h>
#include <string.h>
#include "../src/game/cd_manual.h"
#include "../src/game/cd_panel.h"
#include "../src/game/cd_panel_labels.h"

/*
 * The CD block room's manual (game/cd_manual.h): reaching it, picking it up, turning its pages,
 * putting it down; and its pages: every line fits the card and every character has a glyph
 */

static world_point point(int x, int y)
{
	world_point p;

	p.x = (short)x;
	p.y = (short)y;
	return p;
}

/*
 * Reach: the walker faces -y at yaw 0 (forward is (-sin, -cos): walker.c). Ahead and near: yes;
 * behind, beside (90 degrees), too far: no; at your feet: whichever way you face
 */
static void it_is_reached_ahead_and_near(void)
{
	const world_point you = point(1000, 1000);

	CHECK(cd_manual_in_reach(point(1000, 1000 - 50), you, 0));					  // straight ahead
	CHECK(cd_manual_in_reach(point(1000 + 25, 1000 - 50), you, 0));			  // ahead, a little aside (27 degrees)
	CHECK(!cd_manual_in_reach(point(1000 + 50, 1000 - 20), you, 0));			  // mostly aside (68 degrees)
	CHECK(!cd_manual_in_reach(point(1000, 1000 + 50), you, 0));				  // behind
	CHECK(!cd_manual_in_reach(point(1000, 1000 - CD_MANUAL_REACH - 2), you, 0)); // too far
	CHECK(cd_manual_in_reach(point(1000 + 5, 1000 + 5), you, 0));				  // at your feet
	CHECK(cd_manual_in_reach(point(1000 - 50, 1000), you, 0x4000));			  // a quarter turn: -x is ahead
	CHECK(!cd_manual_in_reach(point(1000 + 50, 1000), you, 0x4000));
}

// Picked up only in reach, with A; held, A and right turn on, left back, B puts it down
static void it_is_picked_up_read_and_put_down(void)
{
	cd_manual m;

	cd_manual_init(&m);
	cd_manual_step(&m, false, CD_PANEL_PAD_A);
	CHECK(!m.held);
	CHECK_EQ(CD_MANUAL_NONE, m.event);
	cd_manual_step(&m, true, 0);
	CHECK(!m.held);
	cd_manual_step(&m, true, CD_PANEL_PAD_A);
	CHECK(m.held);
	CHECK_EQ(CD_MANUAL_PICKED_UP, m.event);
	CHECK_EQ(0, m.page);

	cd_manual_step(&m, true, CD_PANEL_PAD_LEFT); // back from the first: nothing
	CHECK_EQ(CD_MANUAL_STUCK, m.event);
	CHECK_EQ(0, m.page);
	cd_manual_step(&m, true, CD_PANEL_PAD_A);
	CHECK_EQ(CD_MANUAL_TURNED, m.event);
	CHECK_EQ(1, m.page);
	cd_manual_step(&m, false, CD_PANEL_PAD_RIGHT); // held, reach doesn't matter
	CHECK_EQ(2, m.page);
	cd_manual_step(&m, true, CD_PANEL_PAD_L);
	CHECK_EQ(1, m.page);
	while (m.page < CD_MANUAL_PAGES - 1) // (on to the last, however many sheets)
		cd_manual_step(&m, true, CD_PANEL_PAD_R);
	CHECK_EQ(CD_MANUAL_PAGES - 1, m.page);
	cd_manual_step(&m, true, CD_PANEL_PAD_RIGHT); // right on the last: nothing
	CHECK_EQ(CD_MANUAL_STUCK, m.event);
	CHECK(m.held);
	cd_manual_step(&m, true, CD_PANEL_PAD_A); // A on the last: done with it
	CHECK_EQ(CD_MANUAL_PUT_DOWN, m.event);
	CHECK(!m.held);

	// B puts it down from any page; picked up again, it's open where it was
	cd_manual_step(&m, true, CD_PANEL_PAD_A);
	cd_manual_step(&m, true, CD_PANEL_PAD_LEFT);
	cd_manual_step(&m, true, CD_PANEL_PAD_B);
	CHECK_EQ(CD_MANUAL_PUT_DOWN, m.event);
	CHECK(!m.held);
	cd_manual_step(&m, true, CD_PANEL_PAD_A);
	CHECK_EQ(CD_MANUAL_PAGES - 2, m.page);
}

// Every line of every page fits the card, and has a glyph for each of its characters
static void every_line_fits_and_prints(void)
{
	for (int p = 0; p < CD_MANUAL_PAGES; ++p)
		for (int l = 0; l <= CD_MANUAL_LINES; ++l)
		{
			const char *s = cd_manual_line(p, l);
			const int heading = s[0] == '#';

			CHECK(s != 0);
			CHECK((int)strlen(s) - heading <= CD_MANUAL_COLUMNS);
			for (const char *c = s + heading; *c != '\0'; ++c)
				CHECK(*c == ' ' || strchr(CD_PANEL_GLYPH_CHARS, *c) != 0);
		}
}

static int texel(const unsigned char *px, int x, int y)
{
	const unsigned char b = px[(y * CD_MANUAL_WIDTH + x) >> 1];

	return (x & 1) ? (b & 15) : (b >> 4);
}

/*
 * Each page's picture: every texel an ink (never 15, VDP1's end code in 16 colour textures), the
 * corners see-through, a few words and a drawing on the card, and the pages different from each other
 */
/*
 * A preview of each page to look at on the PC: build/manual_N.ppm (the inks in level.c's colours,
 * copied here: a picture to look at, not a check)
 */
static void write_preview(const unsigned char *px, int page)
{
	static const unsigned char rgb[CD_MANUAL_INKS][3] = {{0, 0, 0},		  {40, 44, 62},	  {80, 88, 112},
														 {18, 52, 128},	  {40, 82, 160},  {206, 222, 250},
														 {255, 196, 64},  {255, 255, 255}, {176, 182, 196},
														 {96, 102, 118},  {255, 56, 48}};
	char name[32];
	FILE *f;

	snprintf(name, sizeof name, "build/manual_%d.ppm", page + 1);
	f = fopen(name, "wb");
	if (f == NULL)
		return;
	fprintf(f, "P6 %d %d 255\n", CD_MANUAL_WIDTH, CD_MANUAL_HEIGHT);
	for (int y = 0; y < CD_MANUAL_HEIGHT; ++y)
		for (int x = 0; x < CD_MANUAL_WIDTH; ++x)
			fwrite(rgb[texel(px, x, y)], 1, 3, f);
	fclose(f);
}

static void each_page_draws(void)
{
	static unsigned char px[CD_MANUAL_PAGES][CD_MANUAL_BYTES];

	for (int p = 0; p < CD_MANUAL_PAGES; ++p)
	{
		int text = 0, drawn = 0;

		memset(px[p], 0xFF, CD_MANUAL_BYTES); // (anything left unwritten shows as 15)
		cd_manual_draw(px[p], p);
		for (int y = 0; y < CD_MANUAL_HEIGHT; ++y)
			for (int x = 0; x < CD_MANUAL_WIDTH; ++x)
			{
				const int ink = texel(px[p], x, y);

				CHECK(ink < CD_MANUAL_INKS);
				text += ink == CD_MANUAL_TEXT || ink == CD_MANUAL_HEADING;
				drawn += ink == CD_MANUAL_CURVE;
			}
		CHECK_EQ(CD_MANUAL_CLEAR, texel(px[p], 0, 0));
		CHECK_EQ(CD_MANUAL_CLEAR, texel(px[p], CD_MANUAL_WIDTH - 1, CD_MANUAL_HEIGHT - 1));
		CHECK_EQ(CD_MANUAL_BOARD, texel(px[p], 6, CD_MANUAL_HEIGHT / 2));
		CHECK(text > 150);	// a title and labels (a blueprint: no sentences since 2026-11-28)
		CHECK(drawn > 400); // and a drawing, white lines
		if (p > 0)
			CHECK(memcmp(px[p], px[p - 1], CD_MANUAL_BYTES) != 0);
		write_preview(px[p], p);
	}
}

void run_cd_manual_tests(void)
{
	RUN(it_is_reached_ahead_and_near);
	RUN(it_is_picked_up_read_and_put_down);
	RUN(every_line_fits_and_prints);
	RUN(each_page_draws);
}
