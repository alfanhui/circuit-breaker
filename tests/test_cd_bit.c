#include "test.h"
#include "../src/game/cd_bit.h"

/*
 * Bit, the CD block's helper (game/cd_bit.h): asked about a control, yes (touching it now gets you
 * nearer) or no. Played through the real panel and puzzle, as input.c runs them. What makes it a
 * help and not a liar:
 *
 *  - pressing only what bit says yes to solves the whole puzzle, from the start and after any
 *    random play (so it never says yes into a dead end, and never goes quiet before the end);
 *  - it's never a yes for a dark control, a meter or its own switch;
 *  - its jug answers are the fewest presses, and its grid answers put out every one of the 65,536
 *    patterns.
 */

typedef struct
{
	cd_panel p;
	cd_puzzle z;
	cd_bit *bit;		// stepped each frame too, if there is one (a_solved_part_gets_a_cheer)
	int parts, cheers; // then: the parts solved, and its "YES!"es
} desk;

#define HOLD 0x100 // the focus lock held till it's full

static void desk_init(desk *d)
{
	cd_panel_init(&d->p);
	cd_puzzle_init(&d->z, &d->p);
	d->bit = NULL;
	d->parts = d->cheers = 0;
}

// One frame, as input.c runs it: the panel, then the puzzle
static void frame(desk *d, unsigned struck, unsigned held)
{
	cd_panel_step(&d->p, struck, held);
	cd_puzzle_step(&d->z, &d->p);
	if (d->bit != NULL)
	{
		const int r = d->z.result;

		cd_bit_step(d->bit, &d->z, &d->p, true);
		if (d->bit->retired)
			d->p.value[CD_PANEL_BIT] = 0; // (as input.c: solved, it's switched itself off)
		d->parts += r == CD_PUZZLE_POWERED || r == CD_PUZZLE_READ_TOC || r == CD_PUZZLE_READ_FILE ||
					r == CD_PUZZLE_REPAIRED || r == CD_PUZZLE_SOLVED;
		d->cheers += d->bit->said == CD_BIT_SAID_CHEER;
	}
}

// One press of `control` with `pad` (or the lock held till it's done), then let go
static void act(desk *d, int control, unsigned pad)
{
	d->p.cursor = (unsigned char)control;
	if (pad == HOLD)
		for (int f = 0; f < CD_PANEL_HOLD_FRAMES; ++f)
			frame(d, f == 0 ? CD_PANEL_PAD_A : 0, CD_PANEL_PAD_A);
	else
		frame(d, pad, pad);
	frame(d, 0, 0);
}

/*
 * What a player told "yes" does next: bit says yes or no, not which way, so the test turns a dial
 * the way it should go (the player finds that from the window and the meters)
 */
static unsigned the_way(const desk *d, int control)
{
	int zone, track, want;

	cd_bit_aim(&d->z, &d->p, &zone, &track);
	switch (control)
	{
	case CD_PANEL_FOCUS_DIAL:
		want = CD_PUZZLE_FOCUS;
		break;
	case CD_PANEL_SLED:
		want = zone;
		break;
	case CD_PANEL_JOG:
		want = track;
		break;
	case CD_PANEL_SPINDLE:
		want = cd_puzzle_zone_speed(d->p.value[CD_PANEL_SLED]);
		break;
	case CD_PANEL_FOCUS_LOCK:
		return HOLD;
	default:
		return CD_PANEL_PAD_A;
	}
	return want > d->p.value[control] ? CD_PANEL_PAD_R : CD_PANEL_PAD_L;
}

// The controls bit says yes to now (a mask: one bit each), checking none's dark
static unsigned yeses(const desk *d)
{
	unsigned mask = 0;

	for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
		if (cd_bit_yes(&d->z, &d->p, c))
		{
			CHECK(d->p.live & cd_panel_bit(c));
			CHECK(c != CD_PANEL_C1_METER && c != CD_PANEL_C2_METER && c != CD_PANEL_S_METER && c != CD_PANEL_BIT);
			mask |= cd_panel_bit(c);
		}
	return mask;
}

/*
 * Press only what bit says yes to, one of them each time (picked by an LCG from the seed, so the
 * order changes run to run but not between runs), until it's solved. Every state on the way has a
 * yes. Returns the presses (-1 if it didn't solve within the guard)
 */
static int follow_bit(desk *d, unsigned seed)
{
	unsigned r = seed * 2654435761u + 1;
	int presses = 0;

	while (!cd_puzzle_solved(&d->z))
	{
		const unsigned mask = yeses(d);
		int pick, n = 0;

		CHECK(mask != 0);
		if (mask == 0 || presses > 2000)
			return -1;
		for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
			n += (mask & cd_panel_bit(c)) != 0;
		r = r * 1103515245u + 12345u;
		pick = (int)((r >> 8) % (unsigned)n);
		for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
			if ((mask & cd_panel_bit(c)) && pick-- == 0)
			{
				act(d, c, the_way(d, c));
				break;
			}
		++presses;
	}
	return presses;
}

// ---------------------------------------------------------------------------------------------

static void fresh_it_says_charge(void)
{
	desk d;

	desk_init(&d);
	// From empty, the fewest presses to 9 start with a charge: C2's (11, pour into C1: 4 left ...)
	// or C1's. Nothing else on the dark panel is a yes, and nothing that's empty is
	CHECK(cd_bit_yes(&d.z, &d.p, CD_PANEL_C1_CHARGE) || cd_bit_yes(&d.z, &d.p, CD_PANEL_C2_CHARGE));
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_C1_DUMP));
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_POUR_1_TO_2));
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_FOCUS_DIAL)); // dark
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_BIT));
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_C2_METER));
}

// The jugs' fewest presses, worked out here on their own: breadth first over (C1, C2)
#define JUG_STATES ((CD_PUZZLE_C1_SIZE + 1) * (CD_PUZZLE_C2_SIZE + 1))

static int jug_fewest(int c1, int c2)
{
	static const int buttons[6] = {CD_PANEL_C1_CHARGE, CD_PANEL_C1_DUMP,	 CD_PANEL_C2_CHARGE,
								   CD_PANEL_C2_DUMP,   CD_PANEL_POUR_1_TO_2, CD_PANEL_POUR_2_TO_1};
	int depth[JUG_STATES], queue[JUG_STATES], head = 0, tail = 0;

	for (int i = 0; i < JUG_STATES; ++i)
		depth[i] = -1;
	depth[c1 * (CD_PUZZLE_C2_SIZE + 1) + c2] = 0;
	queue[tail++] = c1 * (CD_PUZZLE_C2_SIZE + 1) + c2;
	while (head < tail)
	{
		const int s = queue[head++];

		if (s % (CD_PUZZLE_C2_SIZE + 1) == CD_PUZZLE_POWER)
			return depth[s];
		for (int b = 0; b < 6; ++b)
		{
			unsigned char n1 = (unsigned char)(s / (CD_PUZZLE_C2_SIZE + 1)), n2 = (unsigned char)(s % (CD_PUZZLE_C2_SIZE + 1));
			int n;

			cd_puzzle_jug(buttons[b], &n1, &n2);
			n = n1 * (CD_PUZZLE_C2_SIZE + 1) + n2;
			if (depth[n] < 0)
			{
				depth[n] = depth[s] + 1;
				queue[tail++] = n;
			}
		}
	}
	return -1;
}

// From every pair of charges, following bit powers the laser in the fewest presses there are
static void the_jugs_go_the_shortest_way(void)
{
	int longest = 0;

	for (int c1 = 0; c1 <= CD_PUZZLE_C1_SIZE; ++c1)
		for (int c2 = 0; c2 <= CD_PUZZLE_C2_SIZE; ++c2)
		{
			desk d;
			int presses = 0;
			const int fewest = jug_fewest(c1, c2);

			if (c2 == CD_PUZZLE_POWER)
				continue; // (powered the moment it's reached: never a state to ask in)
			desk_init(&d);
			d.z.c1 = (unsigned char)c1;
			d.z.c2 = (unsigned char)c2;
			CHECK(fewest > 0);
			while (!d.z.powered && presses <= fewest)
			{
				int yes = -1;

				for (int c = 0; c < CD_PANEL_CONTROLS && yes < 0; ++c)
					if (cd_bit_yes(&d.z, &d.p, c))
						yes = c;
				CHECK(yes >= 0);
				if (yes < 0)
					break;
				act(&d, yes, CD_PANEL_PAD_A);
				++presses;
			}
			CHECK(d.z.powered);
			CHECK_EQ(fewest, presses);
			if (presses > longest)
				longest = presses;
		}
	printf("  the longest way to the power: %d presses\n", longest);
}

// Every grid pattern: pressing bit's yes lamps, once each, puts it out
static void the_grid_answer_puts_every_pattern_out(void)
{
	desk d;
	int most = 0;

	desk_init(&d);
	d.z.powered = true;
	d.z.c2 = CD_PUZZLE_POWER;
	d.z.toc = true;
	d.z.damage = CD_PUZZLE_DAMAGE_TOC;
	frame(&d, 0, 0); // (the panel's live mask: the grid's lamps, while a sector waits)
	d.z.grid = 1;
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_FOCUS_DIAL)); // nothing but the grid while it waits
	CHECK(!cd_bit_yes(&d.z, &d.p, CD_PANEL_SLED));
	for (unsigned g = 1; g < 0x10000; ++g)
	{
		unsigned short grid = (unsigned short)g;
		int presses = 0;

		d.z.grid = (unsigned short)g;
		for (int k = 0; k < 16; ++k)
			if (cd_bit_yes(&d.z, &d.p, CD_PANEL_PARITY + k))
			{
				grid ^= cd_puzzle_cross(k);
				++presses;
			}
		CHECK_EQ(0, grid);
		if (grid != 0)
			break; // (one failure says it: not 65,535 lines)
		if (presses > most)
			most = presses;
	}
	printf("  every pattern out, the most presses %d\n", most);
}

// Pressing only what bit says yes to solves it all, whichever of its yeses is taken
static void following_bit_solves_it(void)
{
	int fewest = 9999, most = 0;

	for (unsigned seed = 1; seed <= 20; ++seed)
	{
		desk d;
		int presses;

		desk_init(&d);
		presses = follow_bit(&d, seed);
		CHECK(presses > 0);
		CHECK(cd_puzzle_solved(&d.z));
		if (presses > 0 && presses < fewest)
			fewest = presses;
		if (presses > most)
			most = presses;
	}
	printf("  solved following bit alone, 20 ways: %d to %d presses\n", fewest, most);
}

/*
 * After any play, bit still leads to the end: random presses (anything, anywhere), then bit alone.
 * Started part way along bit's own path too, as random play from the start rarely gets the laser on
 */
static void after_anything_bit_still_leads_home(void)
{
	int runs = 0;

	for (int along = 0; along <= 120; along += 10)
		for (unsigned seed = 1; seed <= 4; ++seed)
		{
			static const unsigned pads[4] = {CD_PANEL_PAD_A, CD_PANEL_PAD_L, CD_PANEL_PAD_R, HOLD};
			desk d;
			unsigned r = seed * 40503u + (unsigned)along;

			desk_init(&d);
			// bit's own way, `along` presses of it
			for (int i = 0; i < along && !cd_puzzle_solved(&d.z); ++i)
			{
				int yes = -1;

				for (int c = 0; c < CD_PANEL_CONTROLS && yes < 0; ++c)
					if (cd_bit_yes(&d.z, &d.p, c))
						yes = c;
				if (yes < 0)
					break;
				act(&d, yes, the_way(&d, yes));
			}
			// then anything, anywhere
			for (int i = 0; i < 300; ++i)
			{
				int control;

				r = r * 1103515245u + 12345u;
				control = (int)((r >> 8) % CD_PANEL_CONTROLS);
				r = r * 1103515245u + 12345u;
				act(&d, control, pads[(r >> 8) & 3]);
			}
			// then bit alone
			CHECK(follow_bit(&d, seed) >= 0);
			CHECK(cd_puzzle_solved(&d.z));
			++runs;
		}
	printf("  %d runs of random play, each finished by bit\n", runs);
}

// ---------------------------------------------------------------------------------------------
// Bit's own life: off, it's nothing; on, it keeps by you, and after a move says something true

// A desk at the panel with the laser on and the TOC to read (a state with yeses and noes about)
static void desk_powered(desk *d)
{
	desk_init(d);
	d->z.c2 = CD_PUZZLE_POWER;
	d->z.powered = true;
	frame(d, 0, 0);
}

static void off_it_does_nothing(void)
{
	desk d;
	cd_bit b;

	desk_powered(&d);
	cd_bit_init(&b, 1);
	for (int f = 0; f < 3000; ++f)
	{
		d.p.event = (f & 63) == 0 ? CD_PANEL_MOVED : CD_PANEL_NONE;
		cd_bit_step(&b, &d.z, &d.p, true);
		CHECK_EQ(CD_BIT_SAID_NOTHING, b.said);
		CHECK_EQ(0, b.morph);
	}
	CHECK(!b.on);
}

/*
 * Over a long run, the cursor moved to another control every `rest` frames (a move: the panel's
 * event that frame): every word bit says is true when it's said (about the control the cursor's on,
 * the answer cd_bit_yes gives then, its body in that answer's shape), its first comes 0.2 to 2 s after
 * the move it answers, it stays by its spot in your view, and its pitch never falls within a
 * performance. Counts what it did, for the other tests
 */
typedef struct
{
	int moves, words, parts, fizzles, performances, repeats, drawn_out, wakes, soonest, latest;
} bit_tally;

static void live_a_while(unsigned seed, int frames, int rest, bit_tally *t)
{
	desk d;
	cd_bit b;
	unsigned r = seed * 7919u;
	int on_control = 0, words_this_time = 0, last_pitch = 0, since_move = 0;

	desk_powered(&d);
	cd_bit_init(&b, seed);
	d.p.value[CD_PANEL_BIT] = 1;
	if (t->soonest == 0)
		t->soonest = 9999;
	for (int f = 0; f < frames; ++f)
	{
		d.p.event = CD_PANEL_NONE;
		if (++on_control >= rest)
		{
			// the cursor to another control (not a meter: it can't be on one; not the same one)
			const unsigned char was = d.p.cursor;

			do
			{
				r = r * 1103515245u + 12345u;
				d.p.cursor = (unsigned char)((r >> 8) % CD_PANEL_CONTROLS);
			} while (d.p.cursor == was || d.p.cursor == CD_PANEL_C1_METER || d.p.cursor == CD_PANEL_C2_METER ||
					 d.p.cursor == CD_PANEL_S_METER);
			d.p.event = CD_PANEL_MOVED;
			on_control = 0;
			since_move = 0;
			t->moves++;
		}
		else
			since_move++;
		cd_bit_step(&b, &d.z, &d.p, true);
		// by its spot: its drift, its lean as it talks, and a little swing past them
		CHECK(b.x / 256 - CD_BIT_HOME_X < 24 && CD_BIT_HOME_X - b.x / 256 < 24);
		CHECK(b.up / 256 - CD_BIT_HOME_UP < 24 && CD_BIT_HOME_UP - b.up / 256 < 24);
		CHECK(b.out / 256 - CD_BIT_HOME_OUT < 24 && CD_BIT_HOME_OUT - b.out / 256 < 24);
		CHECK(b.said != CD_BIT_SAID_CHEER); // nothing's solved here
		switch (b.said)
		{
		case CD_BIT_SAID_ON:
			t->wakes++;
			break;
		case CD_BIT_SAID_WORD:
		case CD_BIT_SAID_PART:
			CHECK_EQ(b.control, d.p.cursor);
			CHECK_EQ(cd_bit_yes(&d.z, &d.p, b.control), b.answer);
			CHECK_EQ(b.answer ? CD_BIT_YES : CD_BIT_NO, b.shape);
			CHECK(d.p.value[CD_PANEL_BIT] != 0);
			if (b.said == CD_BIT_SAID_WORD)
			{
				t->words++;
				if (++words_this_time == 2)
					t->repeats++;
				t->drawn_out += b.beats[b.beat].frames >= 32;
			}
			else
				t->parts++;
			if (b.beat == 0)
			{
				// its first sound: 0.2 to 2 s after the move it answers
				CHECK(since_move >= 12 && since_move <= 120); // 0.2 to 2 s
				t->soonest = since_move < t->soonest ? since_move : t->soonest;
				t->latest = since_move > t->latest ? since_move : t->latest;
				t->performances++;
				words_this_time = b.said == CD_BIT_SAID_WORD;
				last_pitch = b.pitch;
			}
			// its pitch never falls within a performance: it doesn't end lower than it began
			CHECK(b.pitch >= last_pitch && b.pitch <= 3);
			last_pitch = b.pitch;
			break;
		case CD_BIT_SAID_FIZZLE:
			t->fizzles++;
			break;
		default:
			break;
		}
	}
}

/*
 * Moves far apart (4 s: time to answer and finish): it wakes once, answers most moves, lets about
 * one in CD_BIT_IGNORE_IN go by, and its waits spread over the whole 0.2 to 2 s
 */
static void it_answers_most_moves_in_its_own_time(void)
{
	bit_tally t = {0};

	for (unsigned seed = 1; seed <= 8; ++seed)
		live_a_while(seed, 20000, 240, &t);
	CHECK_EQ(8, t.wakes);
	CHECK_EQ(0, t.fizzles); // nothing moved while it talked
	CHECK(t.performances < t.moves);										  // some go by...
	CHECK(t.performances > t.moves - t.moves / CD_BIT_IGNORE_IN - t.moves / 8); // ...about 1 in 4
	CHECK(t.soonest < 24 && t.latest > 100);
	CHECK(t.soonest >= 12); // never sooner than 0.2 s
	printf("  %d moves: %d answered (%d words, %d stutters), waits %d to %d frames\n", t.moves, t.performances,
		   t.words, t.parts, t.soonest, t.latest);
}

// Its ways of saying it: a stutter, in quick succession, drawn out after a long wait, all turn up
static void it_says_it_its_own_way_each_time(void)
{
	bit_tally t = {0};

	for (unsigned seed = 1; seed <= 8; ++seed)
		live_a_while(seed, 20000, 240, &t);
	CHECK(t.parts > 0);		// a stutter
	CHECK(t.repeats > 0);	// in quick succession
	CHECK(t.drawn_out > 0); // for effect
	CHECK(t.words >= t.performances); // each ends with a word (nothing fizzled)
}

// Moving on faster than its shortest wait, it never gets a word in: each move starts the wait again
static void a_move_while_it_waits_starts_it_again(void)
{
	bit_tally t = {0};

	live_a_while(3, 20000, CD_BIT_REACT_MIN - 2, &t);
	CHECK_EQ(0, t.words + t.parts);
}

// Moved off mid-way (the cursor gone before it's all said), it fizzles rather than say it of another
static void moved_off_it_fizzles(void)
{
	bit_tally t = {0};

	// the next move often comes while it's still talking about the last
	for (unsigned seed = 1; seed <= 4; ++seed)
		live_a_while(seed, 20000, CD_BIT_REACT_MIN + CD_BIT_REACT_SPREAD + 10, &t);
	CHECK(t.fizzles > 0);
}

// The same seed, the same bit: a film plays the same each run
static void the_same_seed_does_the_same(void)
{
	desk d;
	cd_bit a, b;

	desk_powered(&d);
	d.p.value[CD_PANEL_BIT] = 1;
	cd_bit_init(&a, 9);
	cd_bit_init(&b, 9);
	for (int f = 0; f < 5000; ++f)
	{
		d.p.event = (f % 150) == 0 ? CD_PANEL_MOVED : CD_PANEL_NONE;
		cd_bit_step(&a, &d.z, &d.p, true);
		cd_bit_step(&b, &d.z, &d.p, true);
		CHECK_EQ(a.x, b.x);
		CHECK_EQ(a.said, b.said);
	}
}

/*
 * As a player does it: the switch flipped with A, the cursor left on it, the panel and puzzle
 * stepping each frame. Within 2 s it says no about the switch, or nothing at all; over 16 seeds,
 * both happen
 */
static void switched_on_it_may_speak_up(void)
{
	int spoke = 0, quiet = 0;

	for (unsigned seed = 1; seed <= 16; ++seed)
	{
		desk d;
		cd_bit b;
		int first = -1;

		desk_powered(&d);
		cd_bit_init(&b, seed);
		d.bit = &b;
		act(&d, CD_PANEL_BIT, CD_PANEL_PAD_A);
		CHECK_EQ(1, d.p.value[CD_PANEL_BIT]);
		for (int f = 0; f < 3 * 60 && first < 0; ++f)
		{
			frame(&d, 0, 0);
			if (b.said == CD_BIT_SAID_WORD || b.said == CD_BIT_SAID_PART)
				first = f;
		}
		if (first >= 0)
		{
			CHECK(first <= 120);
			CHECK_EQ(CD_PANEL_BIT, b.control);
			CHECK(!b.answer);
			spoke++;
		}
		else
			quiet++;
	}
	CHECK(spoke > 0 && quiet > 0);
	printf("  16 switches: %d answered, %d let go by\n", spoke, quiet);
}

/*
 * Played through from the start, bit on, pressing only its yeses: every part solved (the laser on,
 * the TOC, each file, the grid put out) gets one "YES!", and it comes straight away
 */
static void a_solved_part_gets_a_cheer(void)
{
	for (unsigned seed = 1; seed <= 6; ++seed)
	{
		desk d;
		cd_bit b;
		int since = -1;

		desk_init(&d);
		cd_bit_init(&b, seed);
		d.p.value[CD_PANEL_BIT] = 1;
		d.bit = &b;
		CHECK(follow_bit(&d, seed) >= 0);
		for (int f = 0; f < 60; ++f)
			frame(&d, 0, 0);
		CHECK(d.parts >= 5); // the laser, the TOC, the grid, three files (the last: solved)
		CHECK_EQ(d.parts, d.cheers);
		// and one on its own, the puzzle not solved yet (solved, it's retired: below): in
		// CD_BIT_CHEER_DELAY frames, whatever it was doing
		desk_init(&d);
		cd_bit_init(&b, seed);
		d.p.value[CD_PANEL_BIT] = 1;
		for (int f = 0; f < 30; ++f)
			cd_bit_step(&b, &d.z, &d.p, true);
		d.z.result = CD_PUZZLE_REPAIRED;
		cd_bit_step(&b, &d.z, &d.p, true);
		d.z.result = CD_PUZZLE_NOTHING;
		for (int f = 1; f <= CD_BIT_CHEER_DELAY + 1 && since < 0; ++f)
		{
			cd_bit_step(&b, &d.z, &d.p, true);
			if (b.said == CD_BIT_SAID_CHEER)
				since = f;
		}
		CHECK(since > 0 && since <= CD_BIT_CHEER_DELAY);
		CHECK_EQ(CD_BIT_YES, b.shape);
		// moved off straight after: the "YES!" isn't fizzled (it's not about a control)
		d.p.cursor = (unsigned char)(d.p.cursor == CD_PANEL_SLED ? CD_PANEL_JOG : CD_PANEL_SLED);
		d.p.event = CD_PANEL_MOVED;
		cd_bit_step(&b, &d.z, &d.p, true);
		CHECK(b.said != CD_BIT_SAID_FIZZLE);
		CHECK(b.talking);
	}
}

/*
 * Solved, bit on: its last "YES!", then it switches itself off (a fizz), and stays off: its switch
 * shows off and is dead (a press buzzes, it doesn't wake). Off when it was solved: it stays off,
 * silent, and can't be switched on (the user, 2026-11-28: "The bit should turn off (and cannot be
 * turned back on) once puzzle is complete")
 */
static void solved_it_switches_itself_off(void)
{
	for (unsigned seed = 1; seed <= 6; ++seed)
	{
		for (int was_on = 0; was_on <= 1; ++was_on)
		{
			desk d;
			cd_bit b;
			int cheer_at = -1, off_at = -1, woke = 0;

			desk_init(&d);
			cd_bit_init(&b, seed);
			d.p.value[CD_PANEL_BIT] = (signed char)was_on;
			d.bit = &b;
			CHECK(follow_bit(&d, seed) >= 0);
			CHECK(cd_puzzle_solved(&d.z));
			for (int f = 0; f < 120; ++f)
			{
				frame(&d, 0, 0);
				if (b.said == CD_BIT_SAID_CHEER)
					cheer_at = f;
				if (b.said == CD_BIT_SAID_OFF)
					off_at = f;
			}
			CHECK(b.retired);
			CHECK_EQ(0, d.p.value[CD_PANEL_BIT]);
			CHECK((d.p.live & cd_panel_bit(CD_PANEL_BIT)) == 0);
			if (was_on)
				CHECK(off_at >= 0 && (cheer_at < 0 || cheer_at < off_at)); // (the last cheer may fall in follow_bit's last frames)
			else
				CHECK_EQ(-1, off_at);
			// Pressed now: it buzzes, the switch stays off, bit stays asleep
			d.p.cursor = CD_PANEL_BIT;
			frame(&d, CD_PANEL_PAD_A, CD_PANEL_PAD_A);
			CHECK_EQ(CD_PANEL_DENIED, d.p.event);
			for (int f = 0; f < 120; ++f)
			{
				frame(&d, f == 0 ? 0 : (f & 7) == 0 ? CD_PANEL_PAD_A : 0, 0);
				woke += b.said != CD_BIT_SAID_NOTHING;
			}
			CHECK_EQ(0, d.p.value[CD_PANEL_BIT]);
			CHECK_EQ(0, woke);
			CHECK(!b.on);
		}
	}
}

void run_cd_bit_tests(void)
{
	RUN(fresh_it_says_charge);
	RUN(the_jugs_go_the_shortest_way);
	RUN(the_grid_answer_puts_every_pattern_out);
	RUN(following_bit_solves_it);
	RUN(after_anything_bit_still_leads_home);
	RUN(off_it_does_nothing);
	RUN(it_answers_most_moves_in_its_own_time);
	RUN(it_says_it_its_own_way_each_time);
	RUN(a_move_while_it_waits_starts_it_again);
	RUN(moved_off_it_fizzles);
	RUN(the_same_seed_does_the_same);
	RUN(switched_on_it_may_speak_up);
	RUN(a_solved_part_gets_a_cheer);
	RUN(solved_it_switches_itself_off);
}
