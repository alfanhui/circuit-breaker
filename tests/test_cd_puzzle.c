#include "test.h"
#include <string.h>
#include "../src/game/cd_puzzle.h"

/*
 * The CD block's puzzle (game/cd_puzzle.h), played through the real panel (game/cd_panel.h) as
 * input.c does: the panel steps on the pad, then the puzzle on the panel's event. With a
 * breadth-first solver over each layer: it proves the puzzle can be solved, gives the fewest
 * presses, and shows no state's a dead end. (The 20 minutes the design asks for can't be tested:
 * only playing it gives that. What's tested is that the shortest way through is long)
 */

typedef struct
{
	cd_panel p;
	cd_puzzle z;
} desk;

#define HOLD 0x100 // act's pad: the focus lock held till it's full

static void desk_init(desk *d)
{
	cd_panel_init(&d->p);
	cd_puzzle_init(&d->z, &d->p);
}

// One frame, as input.c runs it: the panel, then the puzzle. Returns the puzzle's result
static int frame(desk *d, unsigned struck, unsigned held)
{
	cd_panel_step(&d->p, struck, held);
	cd_puzzle_step(&d->z, &d->p);
	return d->z.result;
}

/*
 * One press of `control`: the cursor put on it (moving it's slice 2's, tested there), the pad
 * pressed for a frame (or A held till the hold's done), then let go. The result the press gave
 * (the frame something came of it)
 */
static void film_walk(desk *d, int control);
static void film_press(unsigned pad);
static bool filming; // the_film_plays_it_through: each press written as the film's lines too

static int act(desk *d, int control, unsigned pad)
{
	int result = CD_PUZZLE_NOTHING;

	if (filming)
		film_walk(d, control); // there by the d-pad, as a player gets there
	else
		d->p.cursor = (unsigned char)control;
	if (filming)
		film_press(pad);
	if (pad == HOLD)
	{
		// What the window says the read will give (cd_puzzle_check), as it starts: what it gives
		int file;
		const int will = cd_puzzle_check(&d->z, &d->p, &file);

		for (int f = 0; f < CD_PANEL_HOLD_FRAMES; ++f)
		{
			const int r = frame(d, f == 0 ? CD_PANEL_PAD_A : 0, CD_PANEL_PAD_A);

			if (r != CD_PUZZLE_NOTHING)
				result = r;
		}
		if (control == CD_PANEL_FOCUS_LOCK && result != CD_PUZZLE_NOTHING)
			CHECK_EQ(will, result);
	}
	else
		result = frame(d, pad, pad);
	frame(d, 0, 0);
	return result;
}

// ---------------------------------------------------------------------------------------------
// The jug layer: (C1, C2) states, the six power buttons as moves, through the real code

static const int power_buttons[6] = {CD_PANEL_C1_CHARGE,   CD_PANEL_C1_DUMP,	 CD_PANEL_C2_CHARGE,
									 CD_PANEL_C2_DUMP,	   CD_PANEL_POUR_1_TO_2, CD_PANEL_POUR_2_TO_1};

#define JUG_STATES ((CD_PUZZLE_C1_SIZE + 1) * (CD_PUZZLE_C2_SIZE + 1))

static int jug_key(int c1, int c2)
{
	return c1 * (CD_PUZZLE_C2_SIZE + 1) + c2;
}

// Where a power button takes (c1, c2): the real step's answer
static int jug_move(int c1, int c2, int button)
{
	desk d;
	const bool was_filming = filming;

	desk_init(&d);
	d.z.c1 = (unsigned char)c1;
	d.z.c2 = (unsigned char)c2;
	filming = false; // (the search's tries on a desk of its own: not the film's presses)
	act(&d, power_buttons[button], CD_PANEL_PAD_A);
	filming = was_filming;
	return jug_key(d.z.c1, d.z.c2);
}

/*
 * Breadth first from (c1, c2) to C2 at `target`: the fewest presses (-1 if it can't), and the
 * buttons in order into path (if it's given)
 */
static int jug_solve(int c1, int c2, int target, int *path)
{
	int from[JUG_STATES], by[JUG_STATES], queue[JUG_STATES], head = 0, tail = 0;

	for (int s = 0; s < JUG_STATES; ++s)
		from[s] = -2;
	from[jug_key(c1, c2)] = -1;
	queue[tail++] = jug_key(c1, c2);
	while (head < tail)
	{
		const int s = queue[head++];

		if (s % (CD_PUZZLE_C2_SIZE + 1) == target)
		{
			int n = 0;

			for (int t = s; from[t] >= 0; t = from[t])
				++n;
			if (path)
			{
				int i = n;

				for (int t = s; from[t] >= 0; t = from[t])
					path[--i] = by[t];
			}
			return n;
		}
		for (int b = 0; b < 6; ++b)
		{
			const int t = jug_move(s / (CD_PUZZLE_C2_SIZE + 1), s % (CD_PUZZLE_C2_SIZE + 1), b);

			if (from[t] == -2)
			{
				from[t] = s;
				by[t] = b;
				queue[tail++] = t;
			}
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------------------------
// The parity layer: a pattern's presses. Any pattern on the 4 x 4 cross has one way out: press the
// lamps whose cross holds an odd number of lit ones (checked below against a search of all 65536)

static int parity_presses(unsigned grid, int *lamps)
{
	int n = 0;

	for (int k = 0; k < 16; ++k)
	{
		unsigned lit = grid & cd_puzzle_cross(k), odd = 0;

		for (; lit; lit &= lit - 1)
			odd ^= 1;
		if (odd)
			lamps[n++] = k;
	}
	return n;
}

// ---------------------------------------------------------------------------------------------
// The planner: from any state, plays the rest of the puzzle. Counts the presses it made

static int presses;

static void press(desk *d, int control, unsigned pad)
{
	act(d, control, pad);
	++presses;
}

static void jug_to(desk *d, int target)
{
	int path[JUG_STATES];
	const int n = jug_solve(d->z.c1, d->z.c2, target, path);

	CHECK(n >= 0);
	for (int i = 0; i < n; ++i)
		press(d, power_buttons[path[i]], CD_PANEL_PAD_A);
	CHECK_EQ(target, d->z.c2);
}

// A slider or dial notched to `value` (L down, R up)
static void turn_to(desk *d, int control, int value)
{
	while (d->p.value[control] < value)
		press(d, control, CD_PANEL_PAD_R);
	while (d->p.value[control] > value)
		press(d, control, CD_PANEL_PAD_L);
}

static void repair(desk *d)
{
	int lamps[16];
	const int n = parity_presses(d->z.grid, lamps);

	for (int i = 0; i < n; ++i)
		press(d, CD_PANEL_PARITY + lamps[i], CD_PANEL_PAD_A);
	CHECK_EQ(0, d->z.grid);
	CHECK_EQ(CD_PUZZLE_NO_DAMAGE, d->z.damage);
}

// Set up a read at (zone, track) and hold the lock: its result
static int read_at(desk *d, int zone, int track)
{
	CHECK_EQ(CD_PUZZLE_POWER, d->z.c2); // powered, it never moves off it
	turn_to(d, CD_PANEL_FOCUS_DIAL, CD_PUZZLE_FOCUS);
	turn_to(d, CD_PANEL_SLED, zone); // (resets the jog: so the jog after)
	turn_to(d, CD_PANEL_JOG, track);
	turn_to(d, CD_PANEL_SPINDLE, cd_puzzle_zone_speed(zone));
	++presses;
	return act(d, CD_PANEL_FOCUS_LOCK, HOLD);
}

/*
 * One move of the planner (a repair, the power, or a read): the next thing to do from wherever it
 * is. The files in `order` (three of CD_PUZZLE_FILE_*), the first that's listed and not yet read
 */
static void plan_step(desk *d, const int *order)
{
	if (d->z.damage != CD_PUZZLE_NO_DAMAGE)
		repair(d);
	else if (!d->z.powered)
		jug_to(d, CD_PUZZLE_POWER);
	else if (!d->z.toc)
		read_at(d, 0, 0);
	else
		for (int i = 0; i < CD_PUZZLE_FILES; ++i)
		{
			const int f = order[i];

			if (!(d->z.files & (1 << f)) && cd_puzzle_listed(&d->z, f))
			{
				read_at(d, cd_puzzle_file_zone(f), cd_puzzle_file_track(f));
				return;
			}
		}
}

static const int in_order[CD_PUZZLE_FILES] = {CD_PUZZLE_FILE_A, CD_PUZZLE_FILE_B, CD_PUZZLE_FILE_C};

static void finish(desk *d)
{
	for (int guard = 0; guard < 20 && !cd_puzzle_solved(&d->z); ++guard)
		plan_step(d, in_order);
	CHECK(cd_puzzle_solved(&d->z));
}

// ---------------------------------------------------------------------------------------------

/*
 * A fresh panel solves nothing: C2's empty, the dial's not at focus, zone 0's speed isn't the
 * spindle's 0, the TOC's damage isn't an already dark grid. And it's dark but for the power: the
 * focus dial, the lock, the seek row, the grid all denied (the buzz), their values unmoved
 */
static void fresh_it_solves_nothing(void)
{
	desk d;

	desk_init(&d);
	CHECK(!d.z.powered);
	CHECK(!cd_puzzle_solved(&d.z));
	CHECK(d.z.c2 != CD_PUZZLE_POWER);
	CHECK(d.p.value[CD_PANEL_FOCUS_DIAL] != CD_PUZZLE_FOCUS);
	CHECK(cd_puzzle_zone_speed(0) != 0);
	CHECK(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_TOC) != 0);
	CHECK(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C1) != 0);
	CHECK(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C2) != 0);

	d.p.cursor = CD_PANEL_FOCUS_DIAL;
	frame(&d, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_DENIED, d.p.event);
	CHECK_EQ(0, d.p.value[CD_PANEL_FOCUS_DIAL]);
	d.p.cursor = CD_PANEL_SLED;
	frame(&d, CD_PANEL_PAD_R, CD_PANEL_PAD_R);
	CHECK_EQ(CD_PANEL_DENIED, d.p.event);
	CHECK_EQ(0, d.p.value[CD_PANEL_SLED]);
	d.p.cursor = CD_PANEL_PARITY + 5;
	frame(&d, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
	CHECK_EQ(CD_PANEL_DENIED, d.p.event);
	CHECK_EQ(0, d.p.value[CD_PANEL_PARITY + 5]);
	// The lock held a whole second: it doesn't fill, nothing's read
	CHECK_EQ(CD_PUZZLE_NOTHING, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	CHECK_EQ(0, d.p.hold);
	CHECK(!d.z.toc);
	// The power buttons work, and the meters show the charges
	CHECK_EQ(CD_PUZZLE_NOTHING, act(&d, CD_PANEL_C2_CHARGE, CD_PANEL_PAD_A));
	CHECK_EQ(CD_PUZZLE_C2_SIZE, d.p.value[CD_PANEL_C2_METER]);
	CHECK_EQ(0, d.p.value[CD_PANEL_C1_METER]);
	CHECK_EQ(0, d.p.value[CD_PANEL_S_METER]); // no laser, no focus signal
}

/*
 * The jugs: each button does what it says, through the real step (a pour stops when one's empty
 * or the other's full)
 */
static void the_power_buttons_are_the_jugs(void)
{
	CHECK_EQ(jug_key(7, 3), jug_move(2, 3, 0));	  // C1 charged full
	CHECK_EQ(jug_key(0, 3), jug_move(2, 3, 1));	  // C1 dumped
	CHECK_EQ(jug_key(2, 11), jug_move(2, 3, 2));  // C2 charged
	CHECK_EQ(jug_key(2, 0), jug_move(2, 3, 3));	  // C2 dumped
	CHECK_EQ(jug_key(0, 5), jug_move(2, 3, 4));	  // C1 into C2: C1 empty first
	CHECK_EQ(jug_key(3, 11), jug_move(7, 7, 4));  // C2 full first
	CHECK_EQ(jug_key(5, 0), jug_move(2, 3, 5));	  // C2 into C1: C2 empty first
	CHECK_EQ(jug_key(7, 6), jug_move(2, 11, 5));  // C1 full first
}

/*
 * Layer 1's numbers: from empty, the power takes 16 presses at the fewest; not a short cut (a full
 * capacitor, one pour). And no dead ends: from every state, it can still be reached
 */
static void the_jugs_are_long_and_never_stuck(void)
{
	const int fewest = jug_solve(0, 0, CD_PUZZLE_POWER, NULL);

	CHECK_EQ(16, fewest);
	printf("  fewest presses to power: %d from empty\n", fewest);
	for (int c1 = 0; c1 <= CD_PUZZLE_C1_SIZE; ++c1)
		for (int c2 = 0; c2 <= CD_PUZZLE_C2_SIZE; ++c2)
			CHECK(jug_solve(c1, c2, CD_PUZZLE_POWER, NULL) >= 0); // (a dump always leads back to empty)
}

/*
 * Once the laser's on, the power buttons are dark (the user, 2026-11-26: "not now part of the next
 * section"): each pressed is denied, the charges unmoved, the laser's power for good
 */
static void powered_the_jugs_go_dark(void)
{
	desk d;

	desk_init(&d);
	presses = 0;
	jug_to(&d, CD_PUZZLE_POWER);
	CHECK(d.z.powered);
	for (int b = 0; b < 6; ++b)
	{
		const int c1 = d.z.c1;

		CHECK(!(d.p.live & cd_panel_bit(power_buttons[b])));
		d.p.cursor = (unsigned char)power_buttons[b];
		frame(&d, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
		CHECK_EQ(CD_PANEL_DENIED, d.p.event);
		CHECK_EQ(c1, d.z.c1);
		CHECK_EQ(CD_PUZZLE_POWER, d.z.c2);
	}
	// The meters still show (live, drawn bright), the rest of the panel's alive
	CHECK(d.p.live & cd_panel_bit(CD_PANEL_C2_METER));
	CHECK(d.p.live & cd_panel_bit(CD_PANEL_FOCUS_LOCK));
}

/*
 * The parity grid: each lamp's cross is its row and its column (checked against the layout), a
 * press flips exactly that on the panel's lamps (the panel toggles the lamp itself: not twice),
 * and a search over all 65536 patterns finds every one can be put out, the odd-count rule's way
 * the shortest. The three patterns: 6, 7 and 8 presses
 */
static void the_grid_flips_crosses_and_all_go_out(void)
{
	static unsigned char dist[65536];
	static unsigned short queue[65536];
	int head = 0, tail = 0, reached = 0;

	for (int k = 0; k < 16; ++k)
	{
		unsigned want = 0;

		for (int i = 0; i < 4; ++i)
			want |= (1u << ((k & 12) + i)) | (1u << ((k & 3) + 4 * i));
		CHECK_EQ(want, cd_puzzle_cross(k));
	}

	memset(dist, 0xFF, sizeof dist);
	dist[0] = 0;
	queue[tail++] = 0;
	while (head < tail)
	{
		const unsigned g = queue[head++];

		++reached;
		for (int k = 0; k < 16; ++k)
		{
			const unsigned h = g ^ cd_puzzle_cross(k);

			if (dist[h] == 0xFF)
			{
				dist[h] = (unsigned char)(dist[g] + 1);
				queue[tail++] = (unsigned short)h;
			}
		}
	}
	CHECK_EQ(65536, reached);
	for (unsigned g = 0; g < 65536; g += 97) // (a spread of them: the rule's count is the search's)
	{
		int lamps[16];

		CHECK_EQ(dist[g], parity_presses(g, lamps));
	}
	CHECK_EQ(6, dist[cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_TOC)]);
	CHECK_EQ(7, dist[cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C1)]);
	CHECK_EQ(8, dist[cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C2)]);
}

// Powered, at the TOC with everything right, one thing wrong at a time: each read's result
static void a_read_says_the_first_wrong_thing(void)
{
	desk d;

	desk_init(&d);
	presses = 0;
	jug_to(&d, CD_PUZZLE_POWER);
	CHECK(d.z.powered);
	CHECK(d.p.live & cd_panel_bit(CD_PANEL_FOCUS_LOCK));
	turn_to(&d, CD_PANEL_FOCUS_DIAL, CD_PUZZLE_FOCUS);
	turn_to(&d, CD_PANEL_SPINDLE, cd_puzzle_zone_speed(0));
	CHECK_EQ(0, d.p.value[CD_PANEL_S_METER]); // at focus: 0

	// Over the power (set by hand: the buttons are dark now): the flare, C2 left as it was
	d.z.c2 = CD_PUZZLE_C2_SIZE;
	CHECK_EQ(CD_PUZZLE_FLARE, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	CHECK_EQ(CD_PUZZLE_C2_SIZE, d.z.c2);
	// Under: dim
	d.z.c2 = CD_PUZZLE_POWER - 1;
	CHECK_EQ(CD_PUZZLE_DIM, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	d.z.c2 = CD_PUZZLE_POWER;
	// Off focus: blur (and the S curve says which way: up short of it, down past it)
	turn_to(&d, CD_PANEL_FOCUS_DIAL, CD_PUZZLE_FOCUS - 1);
	CHECK(d.p.value[CD_PANEL_S_METER] > 0);
	CHECK_EQ(CD_PUZZLE_BLUR, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	turn_to(&d, CD_PANEL_FOCUS_DIAL, CD_PUZZLE_FOCUS + 1);
	CHECK(d.p.value[CD_PANEL_S_METER] < 0);
	turn_to(&d, CD_PANEL_FOCUS_DIAL, CD_PUZZLE_FOCUS);
	// The wrong speed: smear
	turn_to(&d, CD_PANEL_SPINDLE, cd_puzzle_zone_speed(0) - 1);
	CHECK_EQ(CD_PUZZLE_SMEAR, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	turn_to(&d, CD_PANEL_SPINDLE, cd_puzzle_zone_speed(0));
	// Off the TOC's track: nothing listed
	turn_to(&d, CD_PANEL_JOG, 1);
	CHECK_EQ(CD_PUZZLE_BLANK, act(&d, CD_PANEL_FOCUS_LOCK, HOLD));
	turn_to(&d, CD_PANEL_JOG, 0);
	// File A's place, before the TOC's read: not listed yet
	CHECK_EQ(CD_PUZZLE_BLANK, read_at(&d, cd_puzzle_file_zone(0), cd_puzzle_file_track(0)));
	// The TOC: read (a success: the glassy strike), and B's entry damaged; the lock's dead, the grid's alive
	CHECK(!cd_puzzle_listed(&d.z, CD_PUZZLE_FILE_A));
	CHECK_EQ(CD_PUZZLE_READ_TOC, read_at(&d, 0, 0));
	CHECK(cd_puzzle_listed(&d.z, CD_PUZZLE_FILE_A));
	CHECK(cd_puzzle_listed(&d.z, CD_PUZZLE_FILE_B));
	CHECK(!cd_puzzle_listed(&d.z, CD_PUZZLE_FILE_C)); // in B, the directory
	CHECK(d.z.toc);
	CHECK_EQ(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_TOC), d.z.grid);
	CHECK(!(d.p.live & cd_panel_bit(CD_PANEL_FOCUS_LOCK)));
	CHECK(d.p.live & cd_panel_bit(CD_PANEL_PARITY));
	CHECK_EQ(88, cd_puzzle_toc_entry(&d.z, CD_PUZZLE_FILE_B).minutes); // garbage
	CHECK_EQ(13, cd_puzzle_toc_entry(&d.z, CD_PUZZLE_FILE_A).minutes);
}

// The sled moved: the jog's counter back to 0 (it counts from the zone's start)
static void the_sled_resets_the_jog(void)
{
	desk d;

	desk_init(&d);
	presses = 0;
	jug_to(&d, CD_PUZZLE_POWER);
	turn_to(&d, CD_PANEL_JOG, 3);
	CHECK_EQ(3, d.p.value[CD_PANEL_JOG]);
	act(&d, CD_PANEL_SLED, CD_PANEL_PAD_R);
	CHECK_EQ(1, d.p.value[CD_PANEL_SLED]);
	CHECK_EQ(0, d.p.value[CD_PANEL_JOG]);
}

/*
 * A lamp pressed flips its cross, on the panel as in the puzzle: every lamp's shown as the grid
 * has it, the pressed one once (not toggled by the panel and again by the puzzle)
 */
static void a_lamp_flips_its_cross_once(void)
{
	desk d;

	desk_init(&d);
	presses = 0;
	jug_to(&d, CD_PUZZLE_POWER);
	read_at(&d, 0, 0);
	for (int k = 0; k < 16; ++k)
	{
		const unsigned before = d.z.grid;

		CHECK_EQ(CD_PUZZLE_FLIPPED, act(&d, CD_PANEL_PARITY + k, CD_PANEL_PAD_A));
		CHECK_EQ(before ^ cd_puzzle_cross(k), d.z.grid);
		for (int j = 0; j < 16; ++j)
			CHECK_EQ((d.z.grid >> j) & 1, d.p.value[CD_PANEL_PARITY + j]);
	}
}

/*
 * The whole puzzle, the planner's way: power, focus, the TOC, its repair, A, B, C and its two
 * repairs. Solved, and how many presses at the fewest, layer by layer
 * as the planner goes (the d-pad's moves between controls not counted)
 */
static void the_whole_puzzle_solves(void)
{
	// The orders the files can go in (C's always after B: B lists it). A first is the shortest
	static const int orders[2][CD_PUZZLE_FILES] = {{CD_PUZZLE_FILE_A, CD_PUZZLE_FILE_B, CD_PUZZLE_FILE_C},
												   {CD_PUZZLE_FILE_B, CD_PUZZLE_FILE_A, CD_PUZZLE_FILE_C}};
	int took[2];

	for (int o = 0; o < 2; ++o)
	{
		desk d;

		desk_init(&d);
		presses = 0;
		for (int guard = 0; guard < 20 && !cd_puzzle_solved(&d.z); ++guard)
			plan_step(&d, orders[o]);
		CHECK(cd_puzzle_solved(&d.z));
		CHECK(d.z.toc_repaired);
		CHECK_EQ(2, d.z.c_sectors);
		took[o] = presses;
	}
	printf("  solved in %d presses, A first (%d B first), and the cursor's moves\n", took[0], took[1]);
	CHECK(took[0] <= took[1]);
	CHECK(took[0] >= 80); // long: the jugs from empty, three grids, the seek row
}

// B's read lists C (and drains nothing: one power); C's read stops twice for the grid, then reads
static void b_lists_c_and_c_stops_twice(void)
{
	desk d;

	desk_init(&d);
	presses = 0;
	jug_to(&d, CD_PUZZLE_POWER);
	read_at(&d, 0, 0);
	repair(&d);
	CHECK(d.z.toc_repaired);
	CHECK_EQ(32, cd_puzzle_toc_entry(&d.z, CD_PUZZLE_FILE_B).minutes);
	// C's place before B's read: not listed (B's the directory that lists it)
	CHECK_EQ(CD_PUZZLE_BLANK, read_at(&d, cd_puzzle_file_zone(2), cd_puzzle_file_track(2)));
	CHECK_EQ(CD_PUZZLE_READ_FILE, read_at(&d, cd_puzzle_file_zone(1), cd_puzzle_file_track(1)));
	CHECK(cd_puzzle_listed(&d.z, CD_PUZZLE_FILE_C));
	CHECK_EQ(CD_PUZZLE_POWER, d.z.c2); // still at the power: C's read needs no second jug
	CHECK_EQ(CD_PUZZLE_READ_FILE, read_at(&d, cd_puzzle_file_zone(0), cd_puzzle_file_track(0)));
	CHECK_EQ(CD_PUZZLE_DAMAGED, read_at(&d, cd_puzzle_file_zone(2), cd_puzzle_file_track(2)));
	CHECK_EQ(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C1), d.z.grid);
	repair(&d);
	CHECK_EQ(CD_PUZZLE_DAMAGED, read_at(&d, cd_puzzle_file_zone(2), cd_puzzle_file_track(2)));
	CHECK_EQ(cd_puzzle_damage_pattern(CD_PUZZLE_DAMAGE_C2), d.z.grid);
	repair(&d);
	CHECK_EQ(CD_PUZZLE_SOLVED, read_at(&d, cd_puzzle_file_zone(2), cd_puzzle_file_track(2)));
	CHECK(cd_puzzle_solved(&d.z));
}

/*
 * Random play from one state: n presses of anything, anywhere (an LCG from the seed: the same every
 * run), checking nothing done is ever undone (powered, the TOC, the files only go one way), then
 * the planner finishes from there
 */
static void wander_then_finish(const desk *from, unsigned seed, int n)
{
	{
		desk d = *from;
		unsigned r = seed * 2654435761u;
		bool was_powered = d.z.powered, was_toc = d.z.toc;
		unsigned char had = d.z.files;

		for (int i = 0; i < n; ++i)
		{
			static const unsigned pads[4] = {CD_PANEL_PAD_A, CD_PANEL_PAD_L, CD_PANEL_PAD_R, HOLD};

			r = r * 1103515245u + 12345u;
			const int control = (int)((r >> 8) % CD_PANEL_CONTROLS);
			r = r * 1103515245u + 12345u;
			act(&d, control, pads[(r >> 8) & 3]);
			CHECK(d.z.powered || !was_powered);
			CHECK(d.z.toc || !was_toc);
			CHECK((d.z.files & had) == had);
			was_powered = d.z.powered;
			was_toc = d.z.toc;
			had = d.z.files;
		}
		presses = 0;
		finish(&d);
	}
}

/*
 * No dead ends, at every stage. Random play from the start gets past the power only by luck (a
 * read needs the power, focus, speed and track all right at once), so it's started from each of
 * the planner's stops on the way through as well (the power on, the TOC read with its grid lit,
 * repaired, A, B, each of C's stops)
 */
static void after_anything_it_can_still_be_solved(void)
{
	desk d;
	int stops = 0;

	desk_init(&d);
	for (int guard = 0; guard < 20 && !cd_puzzle_solved(&d.z); ++guard)
	{
		for (unsigned seed = 1; seed <= 3; ++seed)
			wander_then_finish(&d, seed + 16 * (unsigned)guard, 1500);
		plan_step(&d, in_order);
		++stops;
	}
	CHECK(stops >= 9);
	printf("  random play from %d stops on the way, solved from each\n", stops);
}

// ---------------------------------------------------------------------------------------------
/*
 * Slice 6 (docs/CD_BLOCK.md, "Built in slices"): the film that plays the whole solution in the game,
 * tests/e2e/cd_solve.steps. Its presses aren't written by hand: this plays the planner's way
 * through (A, B, C) on the real panel and puzzle, the cursor moved with the d-pad as a player moves
 * it (cd_panel_neighbour, the shortest way: a breadth-first search over the 31 controls), and
 * writes each press as a film line. The film's file holds them between two marker lines; if they
 * aren't what this makes (the panel's layout or the puzzle changed), the test fails and writes the
 * film as it should be to tests/build/cd_solve.steps, to look at and copy over
 */

#define FILM_BEGIN "# --- the presses: made by tests/test_cd_puzzle.c (the_film_plays_it_through) ---\n"
#define FILM_END "# --- end of the presses ---\n"
#define FILM_MAX 32768

static char film[FILM_MAX];
static int film_length;
static char film_last[16]; // the last "press" line's key, to fold repeats into "press r 5"
static int film_repeats;

static void film_flush(void)
{
	if (film_repeats == 1)
		film_length += snprintf(film + film_length, FILM_MAX - film_length, "press %s\n", film_last);
	else if (film_repeats > 1)
		film_length += snprintf(film + film_length, FILM_MAX - film_length, "press %s %d\n", film_last, film_repeats);
	film_repeats = 0;
}

static void film_line(const char *line)
{
	film_flush();
	film_length += snprintf(film + film_length, FILM_MAX - film_length, "%s\n", line);
}

// A tap of `key`, folded with the ones before it if they were the same
static void film_tap(const char *key)
{
	if (film_repeats > 0 && strcmp(film_last, key) != 0)
		film_flush();
	snprintf(film_last, sizeof film_last, "%s", key);
	++film_repeats;
}

// The pad's press (act's pad: one button, or HOLD): A held a little longer than the hold needs
static void film_press(unsigned pad)
{
	if (pad == HOLD)
	{
		film_line("keydown a");
		film_line("wait 1.3");
		film_line("keyup a");
		film_line("wait 0.3");
	}
	else
		film_tap(pad == CD_PANEL_PAD_A ? "a" : pad == CD_PANEL_PAD_L ? "l" : "r");
}

/*
 * The cursor to `control` by the d-pad: the fewest presses (breadth first over cd_panel_neighbour),
 * each pressed on the real panel as the game would (a frame down, one up), so the film's way is
 * the panel's own. Checked: it gets there
 */
static void film_walk(desk *d, int control)
{
	static const signed char way[4][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};
	static const char *const key[4] = {"left", "right", "up", "down"};
	static const unsigned pad[4] = {CD_PANEL_PAD_LEFT, CD_PANEL_PAD_RIGHT, CD_PANEL_PAD_UP, CD_PANEL_PAD_DOWN};
	int from[CD_PANEL_CONTROLS], by[CD_PANEL_CONTROLS], queue[CD_PANEL_CONTROLS], head = 0, tail = 0;
	int path[CD_PANEL_CONTROLS], n = 0;

	for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
		from[c] = -2;
	from[d->p.cursor] = -1;
	queue[tail++] = d->p.cursor;
	while (head < tail && from[control] == -2)
	{
		const int c = queue[head++];

		for (int w = 0; w < 4; ++w)
		{
			const int t = cd_panel_neighbour(c, way[w][0], way[w][1]);

			if (from[t] == -2)
			{
				from[t] = c;
				by[t] = w;
				queue[tail++] = t;
			}
		}
	}
	CHECK(from[control] != -2); // every control can be reached
	for (int c = control; from[c] >= 0; c = from[c])
		path[n++] = by[c];
	while (n > 0)
	{
		const int w = path[--n];

		film_tap(key[w]);
		frame(d, pad[w], pad[w]);
		frame(d, 0, 0);
	}
	CHECK_EQ(control, d->p.cursor);
}

// The planner's way through, filmed: a shot after each of its moves (named for what it did)
static void film_make(void)
{
	desk d;
	int shot = 0;

	film_length = 0;
	film_repeats = 0;
	film_line(FILM_BEGIN "wait 0.3");
	desk_init(&d);
	filming = true;
	for (int guard = 0; guard < 20 && !cd_puzzle_solved(&d.z); ++guard)
	{
		const cd_puzzle was = d.z;
		char line[64];
		const char *what;

		plan_step(&d, in_order);
		// Named for what the move changed (its result's gone by now: act lets go for a frame after)
		what = cd_puzzle_solved(&d.z)										? "solved"
			   : !was.powered && d.z.powered								? "powered"
			   : d.z.damage != CD_PUZZLE_NO_DAMAGE && was.damage != d.z.damage ? "damaged"
			   : was.damage != CD_PUZZLE_NO_DAMAGE && d.z.damage == CD_PUZZLE_NO_DAMAGE ? "repaired"
			   : (d.z.files & ~was.files) == 1								? "file_a"
			   : (d.z.files & ~was.files) == 2								? "file_b"
			   : !was.toc && d.z.toc										? "toc"
																			: "moved";
		film_line("wait 0.5");
		snprintf(line, sizeof line, "shot solve_%02d_%s", shot++, what);
		film_line(line);
	}
	filming = false;
	CHECK(cd_puzzle_solved(&d.z));
	film_line(FILM_END);
	film[--film_length] = '\0'; // (FILM_END's own newline, not a blank line after it)
}

static void the_film_plays_it_through(void)
{
	static char file[65536], should[65536];
	FILE *f = fopen("e2e/cd_solve.steps", "rb");
	size_t n = 0;
	const char *begin, *end;

	film_make();
	if (f)
	{
		n = fread(file, 1, sizeof file - 1, f);
		fclose(f);
	}
	file[n] = '\0';
	begin = strstr(file, FILM_BEGIN);
	end = begin ? strstr(begin, FILM_END) : NULL;
	CHECK(begin != NULL && end != NULL);
	if (begin == NULL || end == NULL)
		return;
	// The film as it should be: the file's own lines round the presses this made
	snprintf(should, sizeof should, "%.*s%s%s", (int)(begin - file), file, film, end + strlen(FILM_END));
	if (strcmp(should, file) != 0)
	{
		FILE *out = fopen("build/cd_solve.steps", "wb");

		if (out)
		{
			fputs(should, out);
			fclose(out);
		}
		printf("  the film's presses aren't the solution's: see tests/build/cd_solve.steps\n");
		CHECK(false);
	}
	printf("  the film: %d characters of presses\n", film_length);
}

void run_cd_puzzle_tests(void)
{
	RUN(the_film_plays_it_through);
	RUN(fresh_it_solves_nothing);
	RUN(the_power_buttons_are_the_jugs);
	RUN(the_jugs_are_long_and_never_stuck);
	RUN(powered_the_jugs_go_dark);
	RUN(the_grid_flips_crosses_and_all_go_out);
	RUN(a_read_says_the_first_wrong_thing);
	RUN(the_sled_resets_the_jog);
	RUN(a_lamp_flips_its_cross_once);
	RUN(the_whole_puzzle_solves);
	RUN(b_lists_c_and_c_stops_twice);
	RUN(after_anything_it_can_still_be_solved);
}
