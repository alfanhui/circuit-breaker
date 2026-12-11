#include "fight.h"

/*
 * The sheets: Grit, Wind refilled a second, grip in locks, signature, and the box man's colours
 * (jacket, legs, skin, hair). The doc's "Fighters and arenas" table
 */
const fight_fighter fight_jamie = {"JAMIE", 100, 26, 0, FIGHT_SIG_SECOND_WIND, {0x4E5634, 0x2C3650, 0xD8B090, 0xF0E8B8}, FIGHT_LOOK_JAMIE};
const fight_fighter fight_shaz = {"SHAZ", 90, 30, 0, FIGHT_SIG_HAIR_PULL, {0x7A2038, 0x1C1C24, 0xE0B898, 0x3A2418}, FIGHT_LOOK_SHAZ};
const fight_fighter fight_kieran = {"KIERAN", 95, 28, 1, FIGHT_SIG_NONE, {0x6C7074, 0x4A4E54, 0xC89A78, 0x1A1410}, FIGHT_LOOK_KIERAN};
const fight_fighter fight_terry = {"TERRY", 100, 25, -1, FIGHT_SIG_NONE, {0x1E1E22, 0x343E58, 0xD0A080, 0xB08868}, FIGHT_LOOK_TERRY};
const fight_fighter fight_dunc = {"DUNC", 120, 18, -1, FIGHT_SIG_NONE, {0x18191C, 0x28282E, 0xC09070, 0x2A2018}, FIGHT_LOOK_DUNC};
const fight_fighter fight_zhou = {"ZHOU", 110, 30, -1, FIGHT_SIG_CLEAN, {0xD8D8D0, 0x1E1E1E, 0xD8B088, 0x101010}, FIGHT_LOOK_ZHOU};

/*
 * The move list: startup, active, recovery (frames); Wind cost; Grit (a strike's damage, a grab's
 * payoff); reach (whole units between the fighters' middles); stun on a hit; a grab's prompts owed
 * (holder, defender). A whiffed grab's recovery is long: it's the one to punish
 */
const fight_move fight_moves[FIGHT_MOVES] = {
	{0, 0, 0, 0, 0, 0, 0, {0, 0}},
	{6, 3, 8, 3, 2, 62, 12, {0, 0}},	// jab: the fastest thing in the game
	{14, 3, 16, 8, 7, 56, 22, {0, 0}},	// hook: turns them, opening a side grab
	{12, 3, 14, 6, 4, 64, 16, {0, 0}},	// low kick: a dead leg
	{10, 3, 12, 5, 1, 58, 14, {0, 0}},	// thumb to the eye: hides their preview
	{18, 3, 20, 12, 9, 44, 26, {0, 0}}, // headbutt: costs you 3 Grit too
	{10, 2, 20, 6, 5, 50, 0, {4, 5}},	// arm hook: elbows
	{12, 2, 22, 6, 9, 50, 0, {5, 6}},	// scruff: three jabs to the face
	{14, 2, 24, 8, 8, 50, 0, {6, 7}},	// headlock: punches to the head
};

#define WALK_FORWARD 32		 // x FIGHT_SUB a step: 2 units (~2.8 m a second)
#define WALK_BACK 26		 // backing off's slower
#define WIND_WALKING 10		 // a second, walking forward
#define BREATH_STEPS 60		 // DOWN held this long, still: catching your breath (refill twice)
#define BUFFER_STEPS 8		 // a press made early is kept this long
#define STAGGER_STEPS 30	 // a holder who lost the lock: 0.5 s
#define GASSED_UNTIL 20		 // Wind a gassed fighter must get back to
#define SECOND_WIND_AT 10	 // Jamie's, the first time a round
#define PROMPT_WIND 2		 // each prompt done
#define WRONG_WIND 6		 // each wrong press
#define LOCK_LOST_WIND 15	 // losing a lock
#define LOCK_BROKE_WIND 10	 // both, when the 5 s run out
#define ROLL_STEPS 20		 // a roll's down, then its way within this
#define SIDE_OPEN_STEPS 45	 // a hook's turn: a grab now is from the side
#define DEAD_LEG_STEPS 120	 // a low kick's
#define BLIND_STEPS 300		 // a thumb to the eye's: 5 s
#define HEADBUTT_SELF 3		 // Grit a headbutt costs you
#define PUSH_HIT 6			 // whole units a hit knocks them back
#define PUSH_BLOCK 4
#define LOCK_CLOSE 38		 // a lock pulls them this close
// The CPU on Normal (the doc: 5 prompts a second, 10% mistakes)
#define CPU_PRESS_STEPS 16 // (12 was a race you'd lost before you'd read the first prompt)
#define CPU_MASH_STEPS 3
#define CPU_WRONG_PERCENT 10
#define CPU_MASH_WRONG_PERCENT 3
#define CPU_BLOCK_PERCENT 30 // seeing a strike start, how often it holds back

static unsigned int next_random(unsigned int *seed)
{
	*seed = *seed * 1664525u + 1013904223u;
	return *seed;
}

// 0 .. n - 1 (n small): the top bits, scaled. No division
static int random_below(unsigned int *seed, int n)
{
	return (int)(((next_random(seed) >> 16) * (unsigned int)n) >> 16);
}

// Forward along the line, for a side: side 0 faces +x, side 1 -x
static int forward_of(int side)
{
	return side == 0 ? 1 : -1;
}

static int apart(const fight *f)
{
	return (int)((unsigned int)(f->side[1].x - f->side[0].x) >> 4); // (side 1's never below side 0)
}

static void spend_wind(fight_side *s, int units)
{
	s->wind -= units * FIGHT_UNIT;
	if (s->wind <= 0)
	{
		s->wind = 0;
		if (!s->gassed)
		{
			s->gassed = true;
			++s->gassings;
		}
	}
}

static void lose_grit(fight_side *s, int sixtieths)
{
	s->grit -= sixtieths;
	if (s->grit < 0)
		s->grit = 0;
	if (s->wind > s->grit)
		s->wind = s->grit;
}

static void push_back(fight_side *s, int side, int units)
{
	s->x -= forward_of(side) * units * FIGHT_SUB;
}

// Two bodies never overlap, and both stay inside the arena
static void separate(fight *f)
{
	fight_side *a = &f->side[0], *b = &f->side[1];
	const int gap = FIGHT_CLOSEST * FIGHT_SUB;

	if (a->x < f->line_min)
		a->x = f->line_min;
	if (b->x > f->line_max)
		b->x = f->line_max;
	if (b->x - a->x < gap)
	{
		const int over = gap - (b->x - a->x);

		a->x -= (int)((unsigned int)over >> 1);
		b->x = a->x + gap;
		if (a->x < f->line_min)
		{
			a->x = f->line_min;
			b->x = a->x + gap;
		}
		if (b->x > f->line_max)
		{
			b->x = f->line_max;
			a->x = b->x - gap;
		}
	}
}

static void place_apart(fight *f, int units)
{
	const int middle = (f->side[0].x + f->side[1].x) / 2;

	f->side[0].x = middle - units * FIGHT_SUB / 2;
	f->side[1].x = middle + units * FIGHT_SUB / 2;
	separate(f);
}

static void stand(fight_side *s)
{
	s->state = FIGHT_STAND;
	s->move = FIGHT_MOVE_NONE;
	s->timer = 0;
	s->blocking = false;
	s->walking = false;
	s->breathing = false;
	s->down_held = 0;
}

static void side_start(fight_side *s, const fight_fighter *who, int x)
{
	s->who = who;
	s->x = x;
	s->grit = who->grit * FIGHT_UNIT;
	s->wind = s->grit;
	stand(s);
	s->gassed = false;
	s->gassings = 0;
	s->dead_leg = s->blind = s->side_open = s->stun_for = 0;
	s->behind_next = false;
	s->buffered = 0;
	s->buffer_left = 0;
	s->hit_checked = false;
	s->startup = 0;
}

static void round_start(fight *f)
{
	const int middle = (f->line_min + f->line_max) / 2;

	for (int i = 0; i < 2; ++i)
	{
		fight_side *s = &f->side[i];

		s->x = middle + forward_of(1 - i) * (FIGHT_START_APART * FIGHT_SUB / 2);
		stand(s);
		s->gassed = false;
		s->gassings = 0;
		s->dead_leg = s->blind = s->side_open = s->stun_for = 0;
		s->buffer_left = 0;
		if (s->wind > s->grit)
			s->wind = s->grit;
	}
	f->lock.on = false;
	f->clock = FIGHT_ROUND_STEPS;
	f->sudden_death = false;
	f->phase = FIGHT_READY;
	f->phase_timer = 0;
	f->cpu_think = 30;
	f->cpu_hold = 0;
	f->cpu_hold_left = 0;
}

void fight_init(fight *f, const fight_fighter *you, const fight_fighter *them, int line_min, int line_max,
				unsigned int seed)
{
	f->line_min = line_min * FIGHT_SUB;
	f->line_max = line_max * FIGHT_SUB;
	side_start(&f->side[0], you, 0);
	side_start(&f->side[1], them, 0);
	f->side[0].rounds = f->side[1].rounds = 0;
	f->seed = seed;
	f->round = 1;
	f->round_winner = -1;
	f->winner = -1;
	f->down_side = -1;
	f->getup_used = false;
	f->getup_taps = 0;
	f->dirty = you->signature != FIGHT_SIG_CLEAN;
	f->events = 0;
	f->cpu_idle = false;
	round_start(f);
}

// --- Rounds

static void round_over(fight *f, int winner)
{
	f->lock.on = false;
	++f->side[winner].rounds;
	f->round_winner = (signed char)winner;
	f->phase = FIGHT_ROUND_OVER;
	f->phase_timer = 0;
	f->events |= FIGHT_EVENT_ROUND;
}

static void next_round(fight *f)
{
	for (int i = 0; i < 2; ++i)
	{
		fight_side *s = &f->side[i];
		const int full = s->who->grit * FIGHT_UNIT;

		// Grit only halfway back: a beating shows in the next round. Wind all the way (to Grit)
		s->grit += (full - s->grit) / 2;
		s->wind = s->grit;
	}
	++f->round;
	round_start(f);
}

static void knock_down(fight *f, int side)
{
	fight_side *s = &f->side[side];

	s->grit = 0;
	s->wind = 0;
	s->state = FIGHT_DOWN;
	s->timer = 0;
	f->lock.on = false;
	f->down_side = (signed char)side;
	f->getup_taps = 0;
	f->phase = FIGHT_KO;
	f->phase_timer = 0;
	f->events |= FIGHT_EVENT_DOWN;
}

static bool check_down(fight *f, int side)
{
	if (f->side[side].grit > 0)
		return false;
	knock_down(f, side);
	return true;
}

// --- Locks

static fight_prompt deal(const fight_lock *lock, fight_racer *r)
{
	fight_prompt p;
	// The kind: the same for both racers' n-th prompt (the same mix for both, in the same order)
	unsigned int k = lock->kinds ^ ((unsigned int)r->next * 2654435761u);
	unsigned int roll;

	k = k * 1664525u + 1013904223u;
	roll = k >> 24; // 0..255
	++r->next;
	p.kind = FIGHT_PROMPT_TAP;
	if (lock->move == FIGHT_SCRUFF && roll < 96)
		p.kind = FIGHT_PROMPT_MASH;
	else if (lock->move == FIGHT_HEADLOCK && roll < 96)
		p.kind = FIGHT_PROMPT_ROLL;
	// The button: the racer's own
	if (p.kind == FIGHT_PROMPT_ROLL)
		p.button = (unsigned short)(random_below(&r->seed, 2) ? FIGHT_PAD_FORWARD : FIGHT_PAD_BACK);
	else
		p.button = (unsigned short)(FIGHT_PAD_A << random_below(&r->seed, p.kind == FIGHT_PROMPT_MASH ? 3 : 6));
	return p;
}

static void racer_start(fight *f, int side, int owed)
{
	fight_racer *r = &f->lock.racer[side];

	r->owed = (unsigned char)(owed < 1 ? 1 : owed);
	r->done = 0;
	r->doubled = 0;
	r->mash = 0;
	r->rolling = 0;
	r->freeze = 0;
	r->wrong = 0;
	r->right = 0;
	r->next = 0;
	r->seed = next_random(&f->seed);
	r->cpu_wait = (unsigned char)(CPU_PRESS_STEPS + random_below(&f->seed, 8));
	for (int k = 0; k < FIGHT_PROMPTS_SHOWN; ++k)
		r->shown[k] = deal(&f->lock, r);
	// Gassed as it starts: every prompt owed counts twice
	if (f->side[side].gassed)
	{
		r->owed = (unsigned char)(r->owed * 2);
		r->doubled = 1;
	}
}

static void lock_start(fight *f, int holder)
{
	const int defender = 1 - holder;
	fight_side *h = &f->side[holder], *d = &f->side[defender];
	const fight_move *m = &fight_moves[h->move];
	// From the side (their hook's turn) or behind (Shaz's hair pull): the holder owes one fewer
	const int angle = d->side_open > 0 || h->behind_next ? 1 : 0;

	f->lock.on = true;
	f->lock.move = h->move;
	f->lock.holder = (unsigned char)holder;
	f->lock.left = FIGHT_LOCK_STEPS;
	f->lock.lead = FIGHT_LOCK_LEAD_STEPS;
	f->lock.kinds = next_random(&f->seed);
	h->behind_next = false;
	racer_start(f, holder, m->owed[0] + h->who->grip - angle);
	racer_start(f, defender, m->owed[1] + d->who->grip);
	for (int i = 0; i < 2; ++i)
	{
		fight_side *s = &f->side[i];

		s->state = FIGHT_LOCKED;
		s->timer = 0;
		s->blocking = false;
		s->walking = false;
		s->breathing = false;
		s->buffer_left = 0;
	}
	// Pulled in close, the defender to the holder
	d->x = h->x + forward_of(holder) * LOCK_CLOSE * FIGHT_SUB;
	separate(f);
	f->phase = FIGHT_LOCK_RACE;
	f->phase_timer = 0;
	f->events |= FIGHT_EVENT_LOCK;
}

static void prompt_done(fight *f, int side)
{
	fight_racer *r = &f->lock.racer[side];
	fight_side *s = &f->side[side];

	for (int k = 0; k < FIGHT_PROMPTS_SHOWN - 1; ++k)
		r->shown[k] = r->shown[k + 1];
	r->shown[FIGHT_PROMPTS_SHOWN - 1] = deal(&f->lock, r);
	++r->done;
	r->mash = 0;
	r->rolling = 0;
	r->right = 8;
	spend_wind(s, PROMPT_WIND);
	// Gassed in the race: what's still owed counts twice (once)
	if (s->gassed && !r->doubled && r->done < r->owed)
	{
		r->owed = (unsigned char)(r->done + (r->owed - r->done) * 2);
		r->doubled = 1;
	}
	f->events |= FIGHT_EVENT_PROMPT;
}

// A wrong press: a prompt put back in front of you, and the pad frozen for 0.2 s
static void prompt_wrong(fight *f, int side)
{
	fight_racer *r = &f->lock.racer[side];

	for (int k = FIGHT_PROMPTS_SHOWN - 1; k > 0; --k)
		r->shown[k] = r->shown[k - 1];
	r->shown[0] = deal(&f->lock, r);
	if (r->done > 0)
		--r->done;
	r->mash = 0;
	r->rolling = 0;
	r->freeze = FIGHT_FREEZE_STEPS;
	r->wrong = FIGHT_FREEZE_STEPS;
	spend_wind(&f->side[side], WRONG_WIND);
	f->events |= FIGHT_EVENT_WRONG;
}

static void racer_press(fight *f, int side, unsigned int pressed)
{
	fight_racer *r = &f->lock.racer[side];
	const fight_prompt *p = &r->shown[0];
	const unsigned int face = pressed & FIGHT_PAD_FACE;

	if (r->freeze > 0 || pressed == 0)
		return;
	switch (p->kind)
	{
	case FIGHT_PROMPT_TAP:
		if (face == p->button)
			prompt_done(f, side);
		else if (face != 0)
			prompt_wrong(f, side);
		break;
	case FIGHT_PROMPT_MASH:
		if (face == p->button)
		{
			if (++r->mash >= FIGHT_MASH_TAPS)
				prompt_done(f, side);
		}
		else if (face != 0)
			prompt_wrong(f, side);
		break;
	default: // a roll: down, then its way
		if (face != 0)
			prompt_wrong(f, side);
		else if (pressed & FIGHT_PAD_DOWN)
			r->rolling = ROLL_STEPS;
		else if (r->rolling > 0 && (pressed & p->button))
			prompt_done(f, side);
		break;
	}
}

// The CPU's racing: a press every CPU_PRESS_STEPS (a mash's taps quicker), now and then the wrong one
static void cpu_race(fight *f, int side)
{
	fight_racer *r = &f->lock.racer[side];
	const fight_prompt p = r->shown[0];
	const bool mistake =
		random_below(&f->seed, 100) < (p.kind == FIGHT_PROMPT_MASH ? CPU_MASH_WRONG_PERCENT : CPU_WRONG_PERCENT);

	if (r->freeze > 0 || f->cpu_idle)
		return;
	if (r->cpu_wait > 0)
	{
		--r->cpu_wait;
		return;
	}
	r->cpu_wait = (unsigned char)(p.kind == FIGHT_PROMPT_MASH ? CPU_MASH_STEPS : CPU_PRESS_STEPS);
	if (mistake)
	{
		racer_press(f, side, p.button == FIGHT_PAD_A ? FIGHT_PAD_B : FIGHT_PAD_A);
		return;
	}
	if (p.kind == FIGHT_PROMPT_ROLL)
		racer_press(f, side, FIGHT_PAD_DOWN);
	racer_press(f, side, p.button);
}

static void lock_end(fight *f)
{
	f->lock.on = false;
	stand(&f->side[0]);
	stand(&f->side[1]);
	f->phase = FIGHT_ON;
	f->phase_timer = 0;
}

static void lock_won(fight *f, int winner)
{
	const int holder = f->lock.holder;

	f->events |= FIGHT_EVENT_LOCK_WON;
	if (winner == holder)
	{
		// The payoff plays; its damage once it's over (lock_step)
		f->side[0].state = f->side[1].state = FIGHT_PAYOFF;
		f->side[0].timer = f->side[1].timer = 0;
		f->phase = FIGHT_LOCK_PAYOFF;
		f->phase_timer = 0;
		return;
	}
	// The defender broke free: the holder staggers, open to a free jab or grab
	spend_wind(&f->side[holder], LOCK_LOST_WIND);
	lock_end(f);
	f->side[holder].state = FIGHT_STAGGER;
	push_back(&f->side[holder], holder, 10);
	separate(f);
	if (f->sudden_death)
		round_over(f, winner);
}

static void payoff_over(fight *f)
{
	const int holder = f->lock.holder, defender = 1 - holder;
	fight_side *h = &f->side[holder], *d = &f->side[defender];

	lose_grit(d, fight_moves[f->lock.move].grit * FIGHT_UNIT);
	spend_wind(d, LOCK_LOST_WIND);
	if (h->who->signature == FIGHT_SIG_HAIR_PULL && f->lock.move == FIGHT_SCRUFF)
		h->behind_next = true; // spun round: her next grab's from behind
	lock_end(f);
	place_apart(f, 56);
	if (check_down(f, defender))
		return;
	if (f->sudden_death)
		round_over(f, holder);
}

static void lock_step(fight *f, unsigned int pressed)
{
	fight_lock *lock = &f->lock;

	// The lead-in: named and shown, nothing counted (a press now neither right nor wrong)
	if (lock->lead > 0)
	{
		--lock->lead;
		return;
	}
	for (int i = 0; i < 2; ++i)
	{
		fight_racer *r = &lock->racer[i];

		if (r->freeze > 0)
			--r->freeze;
		if (r->wrong > 0)
			--r->wrong;
		if (r->right > 0)
			--r->right;
		if (r->rolling > 0)
			--r->rolling;
	}
	racer_press(f, 0, pressed);
	cpu_race(f, 1);
	// Both done in the same step: the holder's
	if (lock->racer[lock->holder].done >= lock->racer[lock->holder].owed)
		lock_won(f, lock->holder);
	else if (lock->racer[1 - lock->holder].done >= lock->racer[1 - lock->holder].owed)
		lock_won(f, 1 - lock->holder);
	else if (--lock->left <= 0)
	{
		// Nobody finished: the lock breaks, both shoved apart and both winded
		spend_wind(&f->side[0], LOCK_BROKE_WIND);
		spend_wind(&f->side[1], LOCK_BROKE_WIND);
		lock_end(f);
		place_apart(f, FIGHT_START_APART);
		f->events |= FIGHT_EVENT_LOCK_BROKE;
	}
}

// --- Standing

static int move_for(const fight *f, int side, unsigned int press)
{
	const bool forward = (press & FIGHT_PAD_FORWARD) != 0;
	const bool dirty = side == 0 && f->dirty;

	if (press & FIGHT_PAD_A)
		return forward && dirty ? FIGHT_THUMB : FIGHT_JAB;
	if (press & FIGHT_PAD_B)
		return forward && dirty ? FIGHT_HEADBUTT : FIGHT_HOOK;
	if (press & FIGHT_PAD_C)
		return FIGHT_LOW_KICK;
	if (press & FIGHT_PAD_X)
		return FIGHT_ARM_HOOK;
	if (press & FIGHT_PAD_Y)
		return FIGHT_SCRUFF;
	if (press & FIGHT_PAD_Z)
		return FIGHT_HEADLOCK;
	return FIGHT_MOVE_NONE;
}

static bool start_move(fight *f, int side, int move)
{
	fight_side *s = &f->side[side];
	const fight_move *m = &fight_moves[move];
	int startup = m->startup;

	if (FIGHT_IS_GRAB(move) && s->gassed)
		return false; // a gassed fighter can't start a grab
	if (s->gassed)
		startup += (startup * 3 + 9) / 10; // 30% slower
	if (s->who->signature == FIGHT_SIG_CLEAN && !FIGHT_IS_GRAB(move))
		startup -= 2; // Zhou's, from his forms
	s->state = FIGHT_STRIKE;
	s->move = (unsigned char)move;
	s->timer = 0;
	s->startup = (short)startup;
	s->hit_checked = false;
	s->blocking = false;
	s->walking = false;
	s->breathing = false;
	s->down_held = 0;
	spend_wind(s, m->wind);
	f->events |= FIGHT_EVENT_SWING;
	return true;
}

// The move's active frame: does it land?
static void resolve(fight *f, int side)
{
	fight_side *s = &f->side[side];
	const int other = 1 - side;
	fight_side *o = &f->side[other];
	const fight_move *m = &fight_moves[s->move];

	if (apart(f) > m->reach || o->state == FIGHT_DOWN)
		return; // a whiff
	if (FIGHT_IS_GRAB(s->move))
	{
		lock_start(f, side); // grabs beat blocks
		return;
	}
	if (o->state == FIGHT_STAND && o->blocking && !o->breathing)
	{
		// Blocks beat strikes: it costs Wind, and a little Grit
		spend_wind(o, 2 * m->grit);
		lose_grit(o, m->grit * FIGHT_UNIT / 5);
		push_back(o, other, PUSH_BLOCK);
		f->events |= FIGHT_EVENT_BLOCK;
	}
	else
	{
		// A hit. Strikes beat grabs: whatever they were starting is gone
		lose_grit(o, m->grit * FIGHT_UNIT);
		spend_wind(o, m->grit + (int)((unsigned int)m->grit >> 1));
		o->state = FIGHT_HURT;
		o->move = FIGHT_MOVE_NONE;
		o->timer = 0;
		o->stun_for = m->stun;
		o->blocking = false;
		push_back(o, other, PUSH_HIT);
		if (s->move == FIGHT_HOOK)
			o->side_open = SIDE_OPEN_STEPS;
		else if (s->move == FIGHT_LOW_KICK)
			o->dead_leg = DEAD_LEG_STEPS;
		else if (s->move == FIGHT_THUMB)
			o->blind = BLIND_STEPS;
		else if (s->move == FIGHT_HEADBUTT)
			lose_grit(s, HEADBUTT_SELF * FIGHT_UNIT);
		f->events |= FIGHT_EVENT_HIT;
	}
	separate(f);
	if (!check_down(f, other))
		check_down(f, side); // (a headbutt can drop you too)
}

static void stand_move(fight *f, int side, unsigned int held)
{
	fight_side *s = &f->side[side];
	int speed = 0;

	s->walking = false;
	s->blocking = (held & FIGHT_PAD_BACK) != 0;
	if (held & FIGHT_PAD_FORWARD)
	{
		speed = WALK_FORWARD;
		s->walking = true;
	}
	else if (held & FIGHT_PAD_BACK)
		speed = -WALK_BACK;
	if (speed != 0 && s->gassed)
		speed = speed * 3 / 5; // 60%
	if (speed != 0 && s->dead_leg > 0)
		speed = speed * 7 / 10;
	s->x += forward_of(side) * speed;
	// DOWN held still for a second: catching your breath (no block)
	if (!(held & (FIGHT_PAD_FORWARD | FIGHT_PAD_BACK)) && (held & FIGHT_PAD_DOWN))
	{
		if (s->down_held < BREATH_STEPS)
			++s->down_held;
	}
	else
		s->down_held = 0;
	s->breathing = s->down_held >= BREATH_STEPS;
	if (s->breathing)
		s->blocking = false;
}

static void side_update(fight *f, int side, unsigned int held, unsigned int pressed)
{
	fight_side *s = &f->side[side];

	if (pressed & FIGHT_PAD_FACE)
	{
		s->buffered = (unsigned short)((pressed & FIGHT_PAD_FACE) | (held & FIGHT_PAD_FORWARD));
		s->buffer_left = BUFFER_STEPS;
	}
	switch (s->state)
	{
	case FIGHT_STAND:
		if (s->buffer_left > 0)
		{
			const int move = move_for(f, side, s->buffered);

			s->buffer_left = 0;
			if (move != FIGHT_MOVE_NONE && start_move(f, side, move))
				break;
		}
		stand_move(f, side, held);
		break;
	case FIGHT_STRIKE:
		++s->timer;
		if (!s->hit_checked && s->timer >= s->startup)
		{
			s->hit_checked = true;
			resolve(f, side);
			if (s->state != FIGHT_STRIKE)
				break;
		}
		if (s->timer >= s->startup + fight_moves[s->move].active + fight_moves[s->move].recovery)
			stand(s);
		break;
	case FIGHT_HURT:
		if (++s->timer >= s->stun_for)
			stand(s);
		break;
	case FIGHT_STAGGER:
		if (++s->timer >= STAGGER_STEPS)
			stand(s);
		break;
	default:
		break;
	}
}

static void refill(fight_side *s)
{
	if (s->state == FIGHT_STAND)
		s->wind += s->walking ? WIND_WALKING : s->breathing ? 2 * s->who->refill : s->who->refill;
	if (s->wind > s->grit)
		s->wind = s->grit;
	// Out of being gassed: at 20 (Jamie's first time a round: his second wind, at 10)
	if (s->gassed)
	{
		const int until = s->who->signature == FIGHT_SIG_SECOND_WIND && s->gassings == 1 ? SECOND_WIND_AT : GASSED_UNTIL;

		if (s->wind >= until * FIGHT_UNIT || s->wind >= s->grit)
			s->gassed = false;
	}
}

// The CPU, standing: a plan every so often (close in, strike, grab, block, back off)
static void cpu_stand(fight *f, unsigned int *held, unsigned int *pressed)
{
	const fight_side *me = &f->side[1], *you = &f->side[0];
	int roll;

	*held = 0;
	*pressed = 0;
	if (f->cpu_idle)
	{
		*held = f->cpu_hold;
		return;
	}
	// Seeing a strike start, sometimes it holds back to block it
	if (you->state == FIGHT_STRIKE && you->timer == 1 && !FIGHT_IS_GRAB(you->move) && me->state == FIGHT_STAND &&
		random_below(&f->seed, 100) < CPU_BLOCK_PERCENT)
	{
		f->cpu_hold = FIGHT_PAD_BACK;
		f->cpu_hold_left = 24;
	}
	if (f->cpu_hold_left > 0)
	{
		--f->cpu_hold_left;
		*held = f->cpu_hold;
		return;
	}
	if (--f->cpu_think > 0 || me->state != FIGHT_STAND)
		return;
	f->cpu_think = (short)(10 + random_below(&f->seed, 16));
	if (me->gassed)
	{
		// Hands on knees out of reach, or backing off
		f->cpu_hold = apart(f) > 90 ? FIGHT_PAD_DOWN : FIGHT_PAD_BACK;
		f->cpu_hold_left = 30;
		return;
	}
	if (apart(f) > 64)
	{
		f->cpu_hold = FIGHT_PAD_FORWARD;
		f->cpu_hold_left = (short)(8 + random_below(&f->seed, 12));
		return;
	}
	roll = random_below(&f->seed, 100);
	if (roll < 26)
		*pressed = FIGHT_PAD_A;
	else if (roll < 38)
		*pressed = FIGHT_PAD_B;
	else if (roll < 50)
		*pressed = FIGHT_PAD_C;
	else if (roll < 70)
	{
		const int grab = random_below(&f->seed, 10);
		// Shaz likes the scruff (her hair pull)
		if (me->who->signature == FIGHT_SIG_HAIR_PULL)
			*pressed = grab < 5 ? FIGHT_PAD_Y : grab < 8 ? FIGHT_PAD_X : FIGHT_PAD_Z;
		else
			*pressed = grab < 4 ? FIGHT_PAD_X : grab < 7 ? FIGHT_PAD_Y : FIGHT_PAD_Z;
	}
	else if (roll < 85)
	{
		f->cpu_hold = FIGHT_PAD_BACK;
		f->cpu_hold_left = (short)(20 + random_below(&f->seed, 20));
	}
	else
	{
		f->cpu_hold = FIGHT_PAD_BACK;
		f->cpu_hold_left = 10;
	}
	*held = *pressed;
}

static void clock_tick(fight *f)
{
	if (f->clock > 0)
		--f->clock;
}

// Time's up, standing: more Grit takes the round; level, the next lock won does
static void time_up(fight *f)
{
	if (f->clock > 0 || f->sudden_death)
		return;
	if (f->side[0].grit != f->side[1].grit)
		round_over(f, f->side[0].grit > f->side[1].grit ? 0 : 1);
	else
		f->sudden_death = true;
}

static void ko_step(fight *f, unsigned int pressed)
{
	const int down = f->down_side;

	++f->phase_timer;
	// Jamie's last get-up: once a fight, A tapped 15 times in 3 s
	if (down == 0 && !f->getup_used && f->side[0].who->signature == FIGHT_SIG_SECOND_WIND)
	{
		if (pressed & FIGHT_PAD_A)
		{
			++f->getup_taps;
			f->events |= FIGHT_EVENT_GETUP_TAP;
		}
		if (f->getup_taps >= FIGHT_GETUP_TAPS)
		{
			fight_side *s = &f->side[0];

			f->getup_used = true;
			s->grit = FIGHT_GETUP_GRIT * FIGHT_UNIT;
			s->wind = s->grit;
			s->gassed = false;
			stand(s);
			stand(&f->side[1]); // and they're free to grab him again straight away
			f->phase = FIGHT_ON;
			f->phase_timer = 0;
			f->events |= FIGHT_EVENT_GETUP;
			return;
		}
		if (f->phase_timer >= FIGHT_GETUP_STEPS)
			round_over(f, 1);
		return;
	}
	if (f->phase_timer >= FIGHT_KO_STEPS)
		round_over(f, 1 - down);
}

void fight_step(fight *f, unsigned int held, unsigned int pressed)
{
	f->events = 0;
	for (int i = 0; i < 2; ++i)
	{
		fight_side *s = &f->side[i];

		if (s->dead_leg > 0)
			--s->dead_leg;
		if (s->blind > 0)
			--s->blind;
		if (s->side_open > 0)
			--s->side_open;
		if (s->buffer_left > 0)
			--s->buffer_left;
	}
	switch (f->phase)
	{
	case FIGHT_READY:
		if (++f->phase_timer >= FIGHT_READY_STEPS)
		{
			f->phase = FIGHT_ON;
			f->phase_timer = 0;
		}
		break;
	case FIGHT_ON:
	{
		unsigned int cpu_held, cpu_pressed;

		clock_tick(f);
		cpu_stand(f, &cpu_held, &cpu_pressed);
		side_update(f, 0, held, pressed);
		if (f->phase == FIGHT_ON)
			side_update(f, 1, cpu_held, cpu_pressed);
		if (f->phase == FIGHT_ON)
		{
			separate(f);
			refill(&f->side[0]);
			refill(&f->side[1]);
			time_up(f);
		}
		break;
	}
	case FIGHT_LOCK_RACE:
		clock_tick(f);
		lock_step(f, pressed);
		break;
	case FIGHT_LOCK_PAYOFF:
		++f->side[0].timer;
		++f->side[1].timer;
		if (++f->phase_timer >= FIGHT_PAYOFF_STEPS)
			payoff_over(f);
		break;
	case FIGHT_KO:
		ko_step(f, pressed);
		break;
	case FIGHT_ROUND_OVER:
		if (++f->phase_timer >= FIGHT_ROUND_OVER_STEPS)
		{
			const int w = f->round_winner;

			if (f->side[w].rounds >= FIGHT_ROUNDS_TO_WIN)
			{
				f->winner = (signed char)w;
				f->phase = FIGHT_OVER;
				f->phase_timer = 0;
				f->events |= FIGHT_EVENT_OVER;
			}
			else
				next_round(f);
		}
		break;
	default: // FIGHT_OVER: it stays
		++f->phase_timer;
		break;
	}
}

int fight_seconds_left(const fight *f)
{
	return (f->clock + FIGHT_STEPS - 1) / FIGHT_STEPS;
}

int fight_lock_tenths(const fight *f)
{
	return f->lock.on ? (f->lock.left * 10 + FIGHT_STEPS - 1) / FIGHT_STEPS : 0;
}

int fight_x(const fight *f, int side)
{
	return f->side[side].x / FIGHT_SUB;
}

int fight_grit(const fight *f, int side)
{
	return f->side[side].grit / FIGHT_UNIT;
}

int fight_wind(const fight *f, int side)
{
	return f->side[side].wind / FIGHT_UNIT;
}

int fight_prompts_visible(const fight *f, int side)
{
	return f->side[side].blind > 0 ? 1 : FIGHT_PROMPTS_SHOWN;
}
