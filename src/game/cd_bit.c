/* Compiled for size: bit decides once a word and draws 8 corners, never a hot path, and the program
 * is near its limit (bit first took 4.4 KB at -O2, leaving 1.4) */
#ifdef __GNUC__ // (GCC's: the PC tests' MSVC doesn't know it)
#pragma GCC optimize("Os")
#endif

#include "cd_bit.h"

/*
 * Bit's answers (cd_bit.h says what each layer's yes is). Worked out on a question, not each frame:
 * input.c asks once a press of C. No division, no shift by a variable (AGENTS.md)
 */

// The six power buttons (the jugs' moves: cd_puzzle_jug)
static const unsigned char power_buttons[6] = {CD_PANEL_C1_CHARGE, CD_PANEL_C1_DUMP,	 CD_PANEL_C2_CHARGE,
											   CD_PANEL_C2_DUMP,   CD_PANEL_POUR_1_TO_2, CD_PANEL_POUR_2_TO_1};

// Each file's bit in cd_puzzle.files (a table: no shift by a variable)
static const unsigned char file_bit[CD_PUZZLE_FILES] = {1, 2, 4};

#define JUG_FAR 255 // a charge C2's 9 can't be reached from (none: every state reaches it, tested)

/*
 * The fewest presses from each pair of charges (C1, C2) to C2 at the power: 8 x 12 = 96 bytes,
 * worked out the first time bit's asked. Every state starts "far", those with C2 at the power at
 * 0; then, over and over, a state is one more than the best of where its six buttons take it,
 * until nothing changes (at most the longest path's length of passes: ~16, of 96 x 6 moves each)
 */
static unsigned char jug_distance[CD_PUZZLE_C1_SIZE + 1][CD_PUZZLE_C2_SIZE + 1];
static bool jug_ready = false;

static void jug_work_out(void)
{
	bool changed = true;

	for (int c1 = 0; c1 <= CD_PUZZLE_C1_SIZE; ++c1)
		for (int c2 = 0; c2 <= CD_PUZZLE_C2_SIZE; ++c2)
			jug_distance[c1][c2] = c2 == CD_PUZZLE_POWER ? 0 : JUG_FAR;
	while (changed)
	{
		changed = false;
		for (int c1 = 0; c1 <= CD_PUZZLE_C1_SIZE; ++c1)
			for (int c2 = 0; c2 <= CD_PUZZLE_C2_SIZE; ++c2)
				for (int b = 0; b < 6; ++b)
				{
					unsigned char n1 = (unsigned char)c1, n2 = (unsigned char)c2;

					cd_puzzle_jug(power_buttons[b], &n1, &n2);
					if (jug_distance[n1][n2] != JUG_FAR && jug_distance[n1][n2] + 1 < jug_distance[c1][c2])
					{
						jug_distance[c1][c2] = (unsigned char)(jug_distance[n1][n2] + 1);
						changed = true;
					}
				}
	}
	jug_ready = true;
}

// Whether a 16 bit mask has an odd number of bits set (folded in halves: shifts by constants)
static bool odd(unsigned v)
{
	v ^= v >> 8;
	v ^= v >> 4;
	v ^= v >> 2;
	v ^= v >> 1;
	return (v & 1) != 0;
}

// A file the drive could read now and hasn't: listed, not read yet, and B only once its TOC entry's
// repaired (its garbage address leads nowhere: cd_puzzle_check)
static bool readable(const cd_puzzle *z, int f)
{
	return cd_puzzle_listed(z, f) && !(z->files & file_bit[f]) && (f != CD_PUZZLE_FILE_B || z->toc_repaired);
}

int cd_bit_aim(const cd_puzzle *z, const cd_panel *p, int *zone, int *track)
{
	const int sled = p->value[CD_PANEL_SLED];
	int aim = CD_BIT_AIM_NONE;

	*zone = *track = 0;
	if (!z->toc)
		return CD_BIT_AIM_TOC;
	for (int f = 0; f < CD_PUZZLE_FILES; ++f)
	{
		if (!readable(z, f))
			continue;
		if (cd_puzzle_file_zone(f) == sled)
		{
			aim = f; // in the sled's zone: this one
			break;
		}
		if (aim == CD_BIT_AIM_NONE)
			aim = f; // else the first
	}
	if (aim != CD_BIT_AIM_NONE)
	{
		*zone = cd_puzzle_file_zone(aim);
		*track = cd_puzzle_file_track(aim);
	}
	return aim;
}

bool cd_bit_yes(const cd_puzzle *z, const cd_panel *p, int control)
{
	int zone, track, file;

	// Dark on the panel: never (pressed, it buzzes)
	if (control < 0 || control >= CD_PANEL_CONTROLS || !(p->live & cd_panel_bit(control)))
		return false;
	// 1. The laser off: a power button whose move brings C2's 9 nearer
	if (!z->powered)
	{
		unsigned char c1 = z->c1, c2 = z->c2;

		if (!cd_puzzle_jug(control, &c1, &c2))
			return false;
		if (!jug_ready)
			jug_work_out();
		return jug_distance[c1][c2] < jug_distance[z->c1][z->c2];
	}
	// 2. A sector waiting: a lamp of the grid's one answer (its cross holds an odd number lit)
	if (z->damage != CD_PUZZLE_NO_DAMAGE)
		return control >= CD_PANEL_PARITY && control < CD_PANEL_PARITY + 16 &&
			   odd(z->grid & cd_puzzle_cross(control - CD_PANEL_PARITY));
	// 3. A read to make
	if (cd_bit_aim(z, p, &zone, &track) == CD_BIT_AIM_NONE)
		return false;
	switch (control)
	{
	case CD_PANEL_FOCUS_DIAL:
		return p->value[CD_PANEL_FOCUS_DIAL] != CD_PUZZLE_FOCUS;
	case CD_PANEL_SLED:
		return p->value[CD_PANEL_SLED] != zone;
	case CD_PANEL_JOG:
		return p->value[CD_PANEL_SLED] == zone && p->value[CD_PANEL_JOG] != track;
	case CD_PANEL_SPINDLE:
		return p->value[CD_PANEL_SLED] == zone && p->value[CD_PANEL_SPINDLE] != cd_puzzle_zone_speed(zone);
	case CD_PANEL_FOCUS_LOCK:
	{
		// A read here would get something new: the TOC the first time, a file not read yet, or the
		// next of C's damaged sectors (the grid lights: progress too)
		const int result = cd_puzzle_check(z, p, &file);

		if (result == CD_PUZZLE_READ_TOC)
			return !z->toc;
		return (result == CD_PUZZLE_READ_FILE || result == CD_PUZZLE_SOLVED || result == CD_PUZZLE_DAMAGED) &&
			   !(z->files & file_bit[file]);
	}
	default:
		return false;
	}
}

// ---------------------------------------------------------------------------------------------
// Bit's own life (cd_bit.h): its drift by you, when it talks, and its performance

// Its random numbers: an LCG, the high bits (the low ones of an LCG repeat quickly)
static unsigned next_random(cd_bit *b)
{
	b->random = b->random * 1103515245u + 12345u;
	return b->random >> 8;
}

// Done talking (or never started): its resting body again
static void go_quiet(cd_bit *b)
{
	b->talking = false;
	b->shape = CD_BIT_REST_SHAPE;
}

void cd_bit_init(cd_bit *b, unsigned seed)
{
	if (!jug_ready)
		jug_work_out();
	b->on = false;
	b->retired = false;
	b->random = seed * 2654435761u + 1;
	b->x = CD_BIT_HOME_X * 256;
	b->up = CD_BIT_HOME_UP * 256;
	b->out = CD_BIT_HOME_OUT * 256;
	b->vx = b->vup = b->vout = 0;
	b->to_x = b->to_up = b->to_out = 0;
	b->wander = 0;
	b->react = 0;
	b->waited = 0;
	b->cheer = false;
	b->control = 0;
	b->answer = false;
	b->beat = b->beat_count = b->beat_left = 0;
	b->morph = 0;
	b->said = CD_BIT_SAID_NOTHING;
	b->pitch = 0;
	b->phase = 0;
	go_quiet(b);
}

static void add_beat(cd_bit *b, int kind, int frames)
{
	if (b->beat_count >= CD_BIT_BEATS)
		return;
	b->beats[b->beat_count].kind = (unsigned char)kind;
	b->beats[b->beat_count].frames = (unsigned char)frames;
	b->beat_count++;
}

/*
 * Its performance this time (cd_bit.h): plainly, a stutter, or in quick succession; or "YES!". The
 * wait before it was its pause for effect: after a long one, a plain word's drawn out. Beats of
 * frames (60 a second): a word's 20 (its spoken word's 0.33 s), a bit of one 5, a quick one 12 (the
 * next cuts it off: sound.c), the cheer's 30
 */
static void plan(cd_bit *b)
{
	const unsigned r = next_random(b);
	int n;

	b->beat_count = 0;
	b->pitch = (unsigned char)((r >> 16) & 1); // where it starts: its own note, or a step up (start_beat)
	if (b->cheer)
	{
		b->cheer = false;
		add_beat(b, CD_BIT_BEAT_CHEER, 30);
		return;
	}
	switch (r & 3)
	{
	case 1: // a stutter: 1 to 3 bits of it, then the word
		n = 1 + (int)((r >> 8) & 1) + (int)((r >> 9) & 1);
		{
			unsigned gaps = r >> 10; // each gap's length, two bits at a time (a constant shift each)

			for (int i = 0; i < n; ++i, gaps >>= 2)
			{
				add_beat(b, CD_BIT_BEAT_PART, 5);
				add_beat(b, CD_BIT_BEAT_PAUSE, 4 + (int)(gaps & 3));
			}
		}
		add_beat(b, CD_BIT_BEAT_WORD, 20);
		break;
	case 2: // in quick succession: 2 to 4 times
		n = 2 + (int)((r >> 8) & 1) + (int)((r >> 9) & 1);
		for (int i = 0; i < n; ++i)
		{
			if (i > 0)
				add_beat(b, CD_BIT_BEAT_PAUSE, 3);
			add_beat(b, CD_BIT_BEAT_WORD, 12);
		}
		break;
	default: // plainly (half the time): drawn out after a long wait, for effect
		add_beat(b, CD_BIT_BEAT_WORD, b->waited >= CD_BIT_DRAWN_OUT ? 32 : 20);
		break;
	}
}

// A beat starts: a word (or a bit of one) said, if it's still true; else it fizzles and stops
static void start_beat(cd_bit *b, const cd_puzzle *z, const cd_panel *p)
{
	const cd_bit_beat *beat = &b->beats[b->beat];

	b->beat_left = beat->frames;
	if (beat->kind == CD_BIT_BEAT_PAUSE)
		return;
	if (beat->kind == CD_BIT_BEAT_CHEER)
	{
		// (true when it was planned: it's about what was just done, not about a control)
		b->said = CD_BIT_SAID_CHEER;
		b->shape = CD_BIT_YES;
		return;
	}
	if (p->cursor != b->control || cd_bit_yes(z, p, b->control) != b->answer)
	{
		b->said = CD_BIT_SAID_FIZZLE;
		go_quiet(b);
		return;
	}
	b->said = beat->kind == CD_BIT_BEAT_PART ? CD_BIT_SAID_PART : CD_BIT_SAID_WORD;
	b->shape = b->answer ? CD_BIT_YES : CD_BIT_NO;
	/*
	 * Its pitch (sound.c: four steps up a chord): each word a step over the last of the same
	 * performance, never under it, so it never ends lower than it started (the user, 2026-11-28, of
	 * the lights: "ending flats make it feel uneasy"). A stutter's bits stay where it starts
	 */
	if (beat->kind == CD_BIT_BEAT_WORD && b->beat > 0 && b->pitch < 3)
		++b->pitch;
}

/*
 * Its drift round its spot in your view: eased towards where it's drifting to, a damped spring: each
 * frame its speed gains a 64th of the way left and loses an eighth of itself (a little under
 * critical: a lazy float, a small swing). Talking, it leans in a little towards the middle
 */
static void drift(cd_bit *b)
{
	int tx = CD_BIT_HOME_X + b->to_x, tup = CD_BIT_HOME_UP + b->to_up;

	if (b->wander == 0)
	{
		const unsigned r = next_random(b);

		// (each 0 to 15, less 7: -7 to 8, a mask and no %)
		b->to_x = (signed char)((int)(r & 15) - CD_BIT_DRIFT);
		b->to_up = (signed char)((int)((r >> 4) & 15) - CD_BIT_DRIFT);
		b->to_out = (signed char)((int)((r >> 8) & 15) - CD_BIT_DRIFT);
		b->wander = (unsigned char)(60 + ((r >> 12) & 63)); // 1 to 2 s at each
	}
	else
		b->wander--;
	if (b->talking)
		tx -= 6; // (not up: its yes, a tall spike, reached the panel's controls)
	// (Compiled for size, GCC makes each >> 6 a call to libgcc's __ashiftrt_r4_6, which
	// slow_calls.py lists: a fixed shift, ~10 cycles, 3 a frame. Not a shift by a variable)
	b->vx += ((tx * 256 - b->x) >> 6) - (b->vx >> 3);
	b->vup += ((tup * 256 - b->up) >> 6) - (b->vup >> 3);
	b->vout += (((CD_BIT_HOME_OUT + b->to_out) * 256 - b->out) >> 6) - (b->vout >> 3);
	b->x += b->vx;
	b->up += b->vup;
	b->out += b->vout;
}

// What a part of the puzzle solved looks like this step (cd_puzzle.result): worth a "YES!"
static bool solved_a_part(int result)
{
	return result == CD_PUZZLE_POWERED || result == CD_PUZZLE_READ_TOC || result == CD_PUZZLE_READ_FILE ||
		   result == CD_PUZZLE_REPAIRED || result == CD_PUZZLE_SOLVED;
}

void cd_bit_step(cd_bit *b, const cd_puzzle *z, const cd_panel *p, bool listening)
{
	b->said = CD_BIT_SAID_NOTHING;
	b->phase++;
	/*
	 * The puzzle solved: once its last "YES!" is said (not the step that solved it, which sets that
	 * cheer going, below; nor while it's waiting to say it or saying it), it switches itself off, a
	 * fizz as it goes, and stays off: retired. Off already when it was solved, it just stays off
	 */
	if (!b->retired && cd_puzzle_solved(z) && !solved_a_part(z->result) &&
		(p->value[CD_PANEL_BIT] == 0 || (!b->talking && !b->cheer)))
	{
		b->retired = true;
		if (b->on)
			b->said = CD_BIT_SAID_OFF;
	}
	// Off (or retired): nothing (it's not drawn), and the next time it's on it wakes
	if (p->value[CD_PANEL_BIT] == 0 || b->retired)
	{
		b->on = false;
		b->react = 0;
		b->cheer = false;
		b->morph = 0;
		go_quiet(b);
		return;
	}
	if (!b->on)
	{
		b->on = true;
		b->said = CD_BIT_SAID_ON;
	}
	/*
	 * What you did this step. A part solved: "YES!" in a moment, whatever it was saying (cut short:
	 * this matters more). Otherwise a move (anything the panel did but a d-pad press that went
	 * nowhere): answered after a wait of 0.2 to 2 s, or, one time in CD_BIT_IGNORE_IN, not at all. A
	 * move while it waits starts it again (it answers the last). The cursor moved off while it's
	 * talking: it fizzles there and then, and answers the new move. A control it's talking about
	 * worked: it talks on (each word's checked again: if that made it untrue, it fizzles). Its "YES!"
	 * isn't about a control: a move doesn't stop it (the move's still answered, after). Away from the
	 * panel, it's quiet
	 */
	if (!listening)
	{
		b->react = 0;
		b->cheer = false;
	}
	else if (solved_a_part(z->result))
	{
		go_quiet(b);
		b->cheer = true;
		b->react = CD_BIT_CHEER_DELAY;
	}
	else if (p->event != CD_PANEL_NONE && p->event != CD_PANEL_STUCK && !b->cheer &&
			 (!b->talking || (p->cursor != b->control && b->beats[0].kind != CD_BIT_BEAT_CHEER)))
	{
		const unsigned r = next_random(b);

		if (b->talking)
		{
			b->said = CD_BIT_SAID_FIZZLE;
			go_quiet(b);
		}

		b->react = (r & (CD_BIT_IGNORE_IN - 1)) == 0
					   ? 0
					   : (unsigned char)(CD_BIT_REACT_MIN + ((int)((r >> 2) & 127) * CD_BIT_REACT_SPREAD >> 7));
		b->waited = b->react;
	}
	if (b->talking)
	{
		// Performing: a beat at a time
		if (b->beat_left > 0)
			b->beat_left--;
		if (b->beat_left == 0)
		{
			if (++b->beat >= b->beat_count)
				go_quiet(b);
			else
				start_beat(b, z, p);
		}
	}
	// Its wait done (not while a hold's filling: it doesn't talk over that, it waits on), it answers:
	// about the control you're on now, what's true now
	else if (b->react > 0 && (b->cheer || p->hold == 0) && --b->react == 0)
	{
		b->control = p->cursor;
		b->answer = cd_bit_yes(z, p, b->control);
		plan(b);
		b->talking = true;
		b->beat = 0;
		start_beat(b, z, p);
	}
	drift(b);
	// Its body: quickly into the answer's shape on a word, and back between them
	if (b->talking && b->beats[b->beat].kind != CD_BIT_BEAT_PAUSE)
		b->morph = (unsigned short)(b->morph + 64 > 256 ? 256 : b->morph + 64);
	else
		b->morph = (unsigned short)(b->morph < 32 ? 0 : b->morph - 32);
}
