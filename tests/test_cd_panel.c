#include "test.h"
#include "../src/game/cd_panel.h"

/*
 * The CD block room's control panel (game/cd_panel.h): the cursor reaches everything, each kind of
 * control answers as it should, one thing happens a step, and the needles swing and settle
 */

static bool selectable(int c)
{
	return cd_panel_controls()[c].kind != CD_PANEL_METER;
}

/*
 * From every control, by the d-pad alone, every other selectable control can be reached (a walk
 * over the four directions from each), and the cursor's never on a meter
 */
static void the_cursor_reaches_every_control(void)
{
	for (int from = 0; from < CD_PANEL_CONTROLS; ++from)
	{
		bool seen[CD_PANEL_CONTROLS] = {false};
		int queue[CD_PANEL_CONTROLS], head = 0, tail = 0;

		if (!selectable(from))
			continue;
		seen[from] = true;
		queue[tail++] = from;
		while (head < tail)
		{
			const int c = queue[head++];
			static const int ways[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

			for (int w = 0; w < 4; ++w)
			{
				const int to = cd_panel_neighbour(c, ways[w][0], ways[w][1]);

				CHECK(selectable(to));
				if (!seen[to])
				{
					seen[to] = true;
					queue[tail++] = to;
				}
			}
		}
		for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
			CHECK(seen[c] == selectable(c));
	}
}

// The parity grid moves as a grid: right along a row, down a column, and stuck at its right edge
static void the_parity_grid_moves_as_a_grid(void)
{
	for (int row = 0; row < 4; ++row)
		for (int col = 0; col < 4; ++col)
		{
			const int c = CD_PANEL_PARITY + row * 4 + col;

			if (col < 3)
				CHECK_EQ(c + 1, cd_panel_neighbour(c, 1, 0));
			else
				CHECK_EQ(c, cd_panel_neighbour(c, 1, 0)); // the room's wall: nothing further right
			if (row < 3)
				CHECK_EQ(c + 4, cd_panel_neighbour(c, 0, -1));
			if (row > 0)
				CHECK_EQ(c - 4, cd_panel_neighbour(c, 0, 1));
		}
}

static cd_panel at(int control)
{
	cd_panel p;

	cd_panel_init(&p);
	p.cursor = (unsigned char)control;
	return p;
}

// A: a button flashes, a lamp and a switch flip; each says so once
static void a_presses_flips_and_lights(void)
{
	cd_panel p = at(CD_PANEL_C1_CHARGE);

	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_PRESSED, p.event);
	CHECK_EQ(CD_PANEL_C1_CHARGE, p.event_control);
	CHECK(p.flash[CD_PANEL_C1_CHARGE] > 0);
	cd_panel_step(&p, 0, CD_PANEL_PAD_A); // still held: nothing more
	CHECK_EQ(CD_PANEL_NONE, p.event);

	p = at(CD_PANEL_BIT);
	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_FLIPPED, p.event);
	CHECK_EQ(1, p.value[CD_PANEL_BIT]);
	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(0, p.value[CD_PANEL_BIT]);

	p = at(CD_PANEL_PARITY + 5);
	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_PRESSED, p.event);
	CHECK_EQ(1, p.value[CD_PANEL_PARITY + 5]);
	CHECK_EQ(0, p.value[CD_PANEL_PARITY + 4]); // only its own (the rule's slice 3's)
}

// L / R: a notch each, stopped at the ends with a deny, the value unchanged there
static void sliders_and_dials_notch_and_stop(void)
{
	cd_panel p = at(CD_PANEL_SLED);

	cd_panel_step(&p, CD_PANEL_PAD_L, CD_PANEL_PAD_L);
	CHECK_EQ(CD_PANEL_DENIED, p.event);
	CHECK_EQ(0, p.value[CD_PANEL_SLED]);
	for (int k = 1; k <= 7; ++k)
	{
		cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
		CHECK_EQ(CD_PANEL_NOTCHED, p.event);
		CHECK_EQ(k, p.value[CD_PANEL_SLED]);
	}
	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_DENIED, p.event);
	CHECK_EQ(7, p.value[CD_PANEL_SLED]);

	// The dials start at 0: the jog (-99 to 99) turns either way at once
	p = at(CD_PANEL_JOG);
	CHECK_EQ(0, p.value[CD_PANEL_JOG]);
	cd_panel_step(&p, CD_PANEL_PAD_L, CD_PANEL_PAD_L);
	CHECK_EQ(CD_PANEL_NOTCHED, p.event);
	CHECK_EQ(-1, p.value[CD_PANEL_JOG]);
	p = at(CD_PANEL_FOCUS_DIAL);
	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_NOTCHED, p.event);
	CHECK_EQ(1, p.value[CD_PANEL_FOCUS_DIAL]);
}

/*
 * One thing a step: A and R together on a button is the press (R means nothing to it); on a dial
 * it's the notch (A means nothing to it). The d-pad with A moves the cursor, A isn't taken by the
 * control it left or the one it arrived on. B over everything
 */
static void one_thing_a_step(void)
{
	cd_panel p = at(CD_PANEL_C1_DUMP);

	cd_panel_step(&p, CD_PANEL_PAD_A | CD_PANEL_PAD_R, CD_PANEL_PAD_A | CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_PRESSED, p.event);

	p = at(CD_PANEL_SPINDLE);
	cd_panel_step(&p, CD_PANEL_PAD_A | CD_PANEL_PAD_R, CD_PANEL_PAD_A | CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_NOTCHED, p.event);
	CHECK_EQ(1, p.value[CD_PANEL_SPINDLE]);

	p = at(CD_PANEL_BIT);
	cd_panel_step(&p, CD_PANEL_PAD_A | CD_PANEL_PAD_LEFT, CD_PANEL_PAD_A | CD_PANEL_PAD_LEFT);
	CHECK_EQ(CD_PANEL_MOVED, p.event);
	CHECK_EQ(0, p.value[CD_PANEL_BIT]);
	CHECK_EQ(0, p.flash[p.cursor]);

	p = at(CD_PANEL_BIT);
	cd_panel_step(&p, CD_PANEL_PAD_B | CD_PANEL_PAD_A | CD_PANEL_PAD_UP, CD_PANEL_PAD_B | CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_LEFT, p.event);
	CHECK_EQ(CD_PANEL_BIT, p.cursor);
	CHECK_EQ(0, p.value[CD_PANEL_BIT]);
}

// The hold button: a start, done after a second held (once), dropped if let go before; full stays
static void the_hold_fills_and_drains(void)
{
	cd_panel p = at(CD_PANEL_FOCUS_LOCK);
	int done = 0;

	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_HOLD_START, p.event);
	for (int f = 0; f < 30; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_A);
	cd_panel_step(&p, 0, 0); // let go halfway
	CHECK_EQ(CD_PANEL_HOLD_DROP, p.event);
	CHECK_EQ(0, p.hold);
	cd_panel_step(&p, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	for (int f = 0; f < 3 * CD_PANEL_HOLD_FRAMES; ++f)
	{
		cd_panel_step(&p, 0, CD_PANEL_PAD_A);
		done += p.event == CD_PANEL_HOLD_DONE;
	}
	CHECK_EQ(1, done);
	CHECK_EQ(CD_PANEL_HOLD_FRAMES, p.hold);
	cd_panel_step(&p, 0, 0); // let go once done: no drop
	CHECK_EQ(CD_PANEL_NONE, p.event);
	CHECK_EQ(0, p.hold);
}

/*
 * L / R held on a dial or slider: one notch when pressed, nothing more for CD_PANEL_REPEAT_WAIT
 * steps (a tap's one notch), then one every CD_PANEL_REPEAT_EVERY. Let go, it stops. Held at an end
 * stop it's silent (no buzz each repeat). Moved to another dial still holding R: no repeat there
 */
static void held_notches_repeat(void)
{
	cd_panel p = at(CD_PANEL_JOG);
	int notches = 0;

	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	CHECK_EQ(1, p.value[CD_PANEL_JOG]);
	for (int f = 1; f < CD_PANEL_REPEAT_WAIT; ++f)
	{
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
		CHECK_EQ(CD_PANEL_NONE, p.event);
	}
	CHECK_EQ(1, p.value[CD_PANEL_JOG]); // the wait: still the tap's one
	for (int f = 0; f < 4 * CD_PANEL_REPEAT_EVERY; ++f)
	{
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
		notches += p.event == CD_PANEL_NOTCHED;
	}
	CHECK_EQ(4, notches);
	CHECK_EQ(5, p.value[CD_PANEL_JOG]);
	cd_panel_step(&p, 0, 0); // let go
	for (int f = 0; f < 60; ++f)
		cd_panel_step(&p, 0, 0);
	CHECK_EQ(5, p.value[CD_PANEL_JOG]);

	// L held the other way, the same
	cd_panel_step(&p, CD_PANEL_PAD_L, CD_PANEL_PAD_L);
	for (int f = 1; f < CD_PANEL_REPEAT_WAIT + CD_PANEL_REPEAT_EVERY; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_L);
	CHECK_EQ(3, p.value[CD_PANEL_JOG]);

	// Held into the end: it stops there, without a buzz each repeat
	p = at(CD_PANEL_SPINDLE);
	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	notches = 0;
	for (int f = 0; f < 200; ++f)
	{
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
		CHECK(p.event != CD_PANEL_DENIED);
		notches += p.event == CD_PANEL_NOTCHED;
	}
	CHECK_EQ(15, p.value[CD_PANEL_SPINDLE]);
	CHECK_EQ(14, notches);

	// R pressed on the jog and held while the cursor moves on to the spindle: no repeat there, for
	// as long as it's held, till it's pressed again
	p = at(CD_PANEL_JOG);
	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	for (int f = 0; f < CD_PANEL_REPEAT_WAIT - 2; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
	cd_panel_step(&p, CD_PANEL_PAD_RIGHT, CD_PANEL_PAD_RIGHT | CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_SPINDLE, p.cursor);
	for (int f = 0; f < 3 * CD_PANEL_REPEAT_WAIT; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
	CHECK_EQ(0, p.value[CD_PANEL_SPINDLE]);

	// R held as you come to the panel (strafing onto its strip), never pressed there: nothing turns
	p = at(CD_PANEL_SPINDLE);
	for (int f = 0; f < 3 * CD_PANEL_REPEAT_WAIT; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
	CHECK_EQ(0, p.value[CD_PANEL_SPINDLE]);
	// Let go and pressed: the repeat as before
	cd_panel_step(&p, 0, 0);
	cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	for (int f = 1; f < CD_PANEL_REPEAT_WAIT + CD_PANEL_REPEAT_EVERY; ++f)
		cd_panel_step(&p, 0, CD_PANEL_PAD_R);
	CHECK_EQ(2, p.value[CD_PANEL_SPINDLE]); // the press's notch and the first repeat
}

// A needle swings past its new value (it has weight), comes back, and is still on it in a second
static void needles_overshoot_and_settle(void)
{
	cd_panel p = at(CD_PANEL_SPINDLE);
	bool past = false;

	for (int k = 0; k < 8; ++k)
		cd_panel_step(&p, CD_PANEL_PAD_R, CD_PANEL_PAD_R); // 8 notches at once, near enough
	for (int f = 0; f < 60; ++f)
	{
		cd_panel_step(&p, 0, 0);
		past |= p.needle[CD_PANEL_SPINDLE] > 8 * 16;
	}
	CHECK(past);
	CHECK_EQ(8 * 16, p.needle[CD_PANEL_SPINDLE]);
	CHECK_EQ(0, p.swing[CD_PANEL_SPINDLE]);
	// A meter the same, set from outside
	cd_panel_set_meter(&p, CD_PANEL_C1_METER, -12);
	for (int f = 0; f < 60; ++f)
		cd_panel_step(&p, 0, 0);
	CHECK_EQ(-12 * 16, p.needle[CD_PANEL_C1_METER]);
	cd_panel_set_meter(&p, CD_PANEL_C1_METER, 40); // past its end: held at it
	CHECK_EQ(16, p.value[CD_PANEL_C1_METER]);
}

void run_cd_panel_tests(void)
{
	RUN(the_cursor_reaches_every_control);
	RUN(the_parity_grid_moves_as_a_grid);
	RUN(a_presses_flips_and_lights);
	RUN(sliders_and_dials_notch_and_stop);
	RUN(one_thing_a_step);
	RUN(the_hold_fills_and_drains);
	RUN(held_notches_repeat);
	RUN(needles_overshoot_and_settle);
}
