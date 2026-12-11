#include "test.h"
#include "../src/game/fight.h"

/*
 * York's fights (game/fight.h): Wind and Grit, the moves, the lock race with its random
 * prompts (never a count to see, never running out), the rounds, and Jamie's last get-up. The CPU
 * held still (cpu_idle) where a test needs to know what it does
 */

static void ready(fight *f, int apart)
{
	fight_init(f, &fight_jamie, &fight_shaz, -220, 220, 0x5A2u);
	f->cpu_idle = true;
	f->cpu_hold = 0;
	for (int i = 0; i < FIGHT_READY_STEPS; ++i)
		fight_step(f, 0, 0);
	f->side[0].x = -apart * FIGHT_SUB / 2;
	f->side[1].x = apart * FIGHT_SUB / 2;
}

static int steps_until(fight *f, unsigned int events, int most)
{
	for (int i = 1; i <= most; ++i)
	{
		fight_step(f, 0, 0);
		if (f->events & events)
			return i;
	}
	return -1;
}

// Round 1 starts with both full, a step apart, the clock at 99; nobody moves till "ROUND 1"'s gone
static void a_fight_starts_full_and_a_step_apart(void)
{
	fight f;

	fight_init(&f, &fight_jamie, &fight_shaz, -220, 220, 1u);
	CHECK_EQ(FIGHT_READY, f.phase);
	CHECK_EQ(1, f.round);
	CHECK_EQ(99, fight_seconds_left(&f));
	CHECK_EQ(100, fight_grit(&f, 0));
	CHECK_EQ(100, fight_wind(&f, 0));
	CHECK_EQ(90, fight_grit(&f, 1));
	CHECK_EQ(FIGHT_START_APART, fight_x(&f, 1) - fight_x(&f, 0));
	fight_step(&f, FIGHT_PAD_FORWARD, FIGHT_PAD_A);
	CHECK_EQ(FIGHT_STAND, f.side[0].state); // (ready: nothing yet)
	for (int i = 1; i < FIGHT_READY_STEPS; ++i)
		fight_step(&f, 0, 0);
	CHECK_EQ(FIGHT_ON, f.phase);
}

// A jab in reach lands on its sixth frame: 2 Grit off them, 3 Wind off them (1.5 times), 3 off you
static void a_jab_lands_and_costs_both(void)
{
	fight f;
	int at;

	ready(&f, 50);
	fight_step(&f, 0, FIGHT_PAD_A);
	CHECK_EQ(FIGHT_STRIKE, f.side[0].state);
	CHECK_EQ(FIGHT_JAB, f.side[0].move);
	at = steps_until(&f, FIGHT_EVENT_HIT, 20);
	CHECK_EQ(fight_moves[FIGHT_JAB].startup, at);
	CHECK_EQ(88, fight_grit(&f, 1));
	CHECK_EQ(FIGHT_HURT, f.side[1].state);
	CHECK(fight_wind(&f, 1) <= 88 - 3 + 1); // (and capped by Grit)
	CHECK(fight_wind(&f, 0) < 100);
	// Out of reach: a whiff
	ready(&f, 90);
	fight_step(&f, 0, FIGHT_PAD_A);
	CHECK_EQ(-1, steps_until(&f, FIGHT_EVENT_HIT | FIGHT_EVENT_BLOCK, 30));
	CHECK_EQ(90, fight_grit(&f, 1));
}

// Against the arena's end: holding back can't walk them away (the tests' blocks and grabs land)
static void at_the_end(fight *f, int apart)
{
	f->side[1].x = f->line_max;
	f->side[0].x = f->line_max - apart * FIGHT_SUB;
}

// Holding back blocks a strike: twice its Grit in Wind, a fifth of its Grit
static void holding_back_blocks(void)
{
	fight f;

	ready(&f, 50);
	at_the_end(&f, 50);
	f.cpu_hold = FIGHT_PAD_BACK;
	fight_step(&f, 0, 0); // (it's holding back now)
	fight_step(&f, 0, FIGHT_PAD_B);
	CHECK(steps_until(&f, FIGHT_EVENT_BLOCK, 30) > 0);
	CHECK_EQ(FIGHT_STAND, f.side[1].state);
	CHECK(f.side[1].grit > 88 * FIGHT_UNIT); // 7 / 5 off: ~1.4
	CHECK(fight_wind(&f, 1) <= 90 - 14 + 2);
}

// A grab beats a block, and starts the race: the holder owes fewer than the defender
static void a_grab_starts_a_race(void)
{
	fight f;

	ready(&f, 46);
	at_the_end(&f, 46);
	f.cpu_hold = FIGHT_PAD_BACK;
	fight_step(&f, 0, FIGHT_PAD_X);
	CHECK(steps_until(&f, FIGHT_EVENT_LOCK, 30) > 0);
	CHECK_EQ(FIGHT_LOCK_RACE, f.phase);
	CHECK(f.lock.on);
	CHECK_EQ(0, f.lock.holder);
	CHECK_EQ(FIGHT_ARM_HOOK, f.lock.move);
	CHECK_EQ(4, f.lock.racer[0].owed);
	CHECK_EQ(5, f.lock.racer[1].owed);
	CHECK_EQ(50, fight_lock_tenths(&f));
	CHECK_EQ(FIGHT_LOCKED, f.side[0].state);
	CHECK_EQ(FIGHT_LOCKED, f.side[1].state);
}

// Through a lock's lead-in, nothing pressed
static void past_the_lead_in(fight *f)
{
	while (f->lock.lead > 0)
		fight_step(f, 0, 0);
}

// The grab's lock, its lead-in over: the race on
static void grab(fight *f, unsigned int button)
{
	ready(f, 46);
	fight_step(f, 0, button);
	steps_until(f, FIGHT_EVENT_LOCK, 30);
	past_the_lead_in(f);
}

// A second's lead-in before the race: presses do nothing (not right, not wrong), the CPU waits,
// the counter holds at 5.0 (the user, 2026-12-09: "pressing buttons before they know they are in
// a QTE")
static void a_lock_waits_before_its_race(void)
{
	fight f;
	int wind;

	ready(&f, 46);
	f.cpu_idle = false;
	fight_step(&f, 0, FIGHT_PAD_X);
	steps_until(&f, FIGHT_EVENT_LOCK, 30);
	CHECK_EQ(FIGHT_LOCK_LEAD_STEPS, f.lock.lead);
	wind = fight_wind(&f, 0);
	for (int i = 0; i < FIGHT_LOCK_LEAD_STEPS - 1; ++i)
	{
		const fight_prompt p = f.lock.racer[0].shown[0];

		// The right button, then a wrong one, in turn: neither counts
		fight_step(&f, 0, (i & 1) ? (p.button == FIGHT_PAD_A ? FIGHT_PAD_B : FIGHT_PAD_A) : p.button);
		CHECK(!(f.events & (FIGHT_EVENT_PROMPT | FIGHT_EVENT_WRONG)));
	}
	CHECK_EQ(0, f.lock.racer[0].done);
	CHECK_EQ(0, f.lock.racer[1].done);
	CHECK_EQ(0, f.lock.racer[0].freeze);
	CHECK_EQ(wind, fight_wind(&f, 0));
	CHECK_EQ(50, fight_lock_tenths(&f));
	CHECK_EQ(1, f.lock.lead);
	fight_step(&f, 0, 0);
	CHECK_EQ(0, f.lock.lead);
	// Then it's on: the right press counts
	fight_step(&f, 0, f.lock.racer[0].shown[0].button);
	CHECK_EQ(1, f.lock.racer[0].done);
}

// Press what's shown and you win it: the payoff plays, then its Grit comes off them
static void racing_your_prompts_wins_the_lock(void)
{
	fight f;
	int presses = 0;

	grab(&f, FIGHT_PAD_X);
	while (f.phase == FIGHT_LOCK_RACE && presses < 20)
	{
		const fight_prompt p = f.lock.racer[0].shown[0];

		CHECK_EQ(FIGHT_PROMPT_TAP, p.kind); // an arm hook's are all taps
		fight_step(&f, 0, p.button);
		++presses;
	}
	CHECK_EQ(4, presses);
	CHECK_EQ(FIGHT_LOCK_PAYOFF, f.phase);
	for (int i = 0; i < FIGHT_PAYOFF_STEPS; ++i)
		fight_step(&f, 0, 0);
	CHECK_EQ(FIGHT_ON, f.phase);
	CHECK_EQ(85, fight_grit(&f, 1)); // the arm hook's elbows: 5
	CHECK(!f.lock.on);
}

// A wrong press: a prompt back in front of you, the pad frozen 0.2 s (presses then do nothing)
static void a_wrong_press_sets_you_back(void)
{
	fight f;
	fight_prompt p, wrong_one;

	grab(&f, FIGHT_PAD_X);
	p = f.lock.racer[0].shown[0];
	fight_step(&f, 0, p.button);
	CHECK_EQ(1, f.lock.racer[0].done);
	p = f.lock.racer[0].shown[0];
	wrong_one.button = (unsigned short)(p.button == FIGHT_PAD_A ? FIGHT_PAD_B : FIGHT_PAD_A);
	fight_step(&f, 0, wrong_one.button);
	CHECK(f.events & FIGHT_EVENT_WRONG);
	CHECK_EQ(0, f.lock.racer[0].done);
	CHECK_EQ(FIGHT_FREEZE_STEPS, f.lock.racer[0].freeze);
	// The old current prompt's now second: a new one was put in front of it
	CHECK_EQ(p.button, f.lock.racer[0].shown[1].button);
	p = f.lock.racer[0].shown[0];
	fight_step(&f, 0, p.button);
	CHECK_EQ(0, f.lock.racer[0].done); // frozen
}

// The preview never runs out, and never shows how many are left: always three, all real
static void the_prompts_never_run_out(void)
{
	fight f;

	grab(&f, FIGHT_PAD_Z); // a headlock: taps and rolls
	f.lock.racer[0].owed = 200;
	for (int n = 0; n < 60 && f.phase == FIGHT_LOCK_RACE; ++n)
	{
		const fight_prompt p = f.lock.racer[0].shown[0];

		for (int k = 0; k < FIGHT_PROMPTS_SHOWN; ++k)
		{
			const fight_prompt q = f.lock.racer[0].shown[k];

			CHECK(q.kind == FIGHT_PROMPT_TAP || q.kind == FIGHT_PROMPT_ROLL);
			CHECK(q.button != 0);
		}
		if (p.kind == FIGHT_PROMPT_ROLL)
			fight_step(&f, 0, FIGHT_PAD_DOWN);
		fight_step(&f, 0, p.button);
	}
	CHECK(f.lock.racer[0].done >= 20 || f.phase != FIGHT_LOCK_RACE);
}

// Both lists are dealt the same mix: the n-th prompt's kind is the same for both
static void both_get_the_same_mix(void)
{
	fight f;
	int rolls = 0;

	grab(&f, FIGHT_PAD_Z);
	for (int k = 0; k < FIGHT_PROMPTS_SHOWN; ++k)
	{
		CHECK_EQ(f.lock.racer[0].shown[k].kind, f.lock.racer[1].shown[k].kind);
		rolls += f.lock.racer[0].shown[k].kind == FIGHT_PROMPT_ROLL;
	}
	(void)rolls;
}

// Nobody finishes in 5 s: it breaks, both shoved apart, both 10 Wind down
static void five_seconds_and_it_breaks(void)
{
	fight f;
	int wind0, wind1;

	grab(&f, FIGHT_PAD_X);
	wind0 = fight_wind(&f, 0);
	wind1 = fight_wind(&f, 1);
	CHECK(steps_until(&f, FIGHT_EVENT_LOCK_BROKE, FIGHT_LOCK_STEPS + 1) > 0);
	CHECK_EQ(FIGHT_ON, f.phase);
	CHECK_EQ(wind0 - 10, fight_wind(&f, 0));
	CHECK_EQ(wind1 - 10, fight_wind(&f, 1));
	CHECK_EQ(FIGHT_START_APART, fight_x(&f, 1) - fight_x(&f, 0));
}

// The defender breaks free: the holder staggers
static void the_defender_can_break_free(void)
{
	fight f;

	ready(&f, 46);
	f.side[1].state = FIGHT_STRIKE; // Shaz grabs Jamie
	f.side[1].move = FIGHT_SCRUFF;
	f.side[1].timer = 0;
	f.side[1].startup = 2;
	f.side[1].hit_checked = false;
	steps_until(&f, FIGHT_EVENT_LOCK, 5);
	past_the_lead_in(&f);
	CHECK_EQ(1, f.lock.holder);
	CHECK_EQ(6, f.lock.racer[0].owed);
	for (int n = 0; n < 30 && f.phase == FIGHT_LOCK_RACE; ++n)
	{
		const fight_prompt p = f.lock.racer[0].shown[0];

		fight_step(&f, 0, p.button);
		fight_step(&f, 0, 0);
	}
	CHECK_EQ(FIGHT_ON, f.phase);
	CHECK_EQ(FIGHT_STAGGER, f.side[1].state);
	CHECK_EQ(90, fight_grit(&f, 1));
}

// Out of Wind: gassed, slower, no grabs, till it's back at 20 (Jamie's first time: 10)
static void gassed_until_your_breath_comes_back(void)
{
	fight f;

	ready(&f, 120);
	f.side[1].wind = 4 * FIGHT_UNIT;
	f.side[0].wind = 2 * FIGHT_UNIT;
	fight_step(&f, 0, FIGHT_PAD_A); // a jab: 3 Wind
	CHECK(f.side[0].gassed);
	CHECK_EQ(1, f.side[0].gassings);
	// The jab over (no breath back while it's thrown), still gassed: no grab
	while (f.side[0].state == FIGHT_STRIKE)
		fight_step(&f, 0, 0);
	CHECK(f.side[0].gassed);
	fight_step(&f, 0, FIGHT_PAD_X);
	CHECK_EQ(FIGHT_STAND, f.side[0].state);
	// His second wind: out of it at 10 (26 a second: under half a second)
	for (int i = 0; i < 30 && f.side[0].gassed; ++i)
		fight_step(&f, 0, 0);
	CHECK(!f.side[0].gassed);
	CHECK(fight_wind(&f, 0) >= 10 && fight_wind(&f, 0) < 20);
	// The second time, 20
	f.side[0].wind = 0;
	f.side[0].gassed = true;
	f.side[0].gassings = 2;
	for (int i = 0; i < 40; ++i)
		fight_step(&f, 0, 0);
	CHECK(f.side[0].gassed);
	for (int i = 0; i < 20; ++i)
		fight_step(&f, 0, 0);
	CHECK(!f.side[0].gassed);
}

// Dropped, Jamie taps A 15 times and stands with 10 Grit: once a fight. The second time he stays down
static void jamies_last_getup(void)
{
	fight f;

	ready(&f, 50);
	f.side[0].grit = FIGHT_UNIT;
	f.side[1].state = FIGHT_STRIKE;
	f.side[1].move = FIGHT_HOOK;
	f.side[1].timer = 0;
	f.side[1].startup = 2;
	f.side[1].hit_checked = false;
	CHECK(steps_until(&f, FIGHT_EVENT_DOWN, 5) > 0);
	CHECK_EQ(FIGHT_KO, f.phase);
	CHECK_EQ(0, f.down_side);
	for (int i = 0; i < FIGHT_GETUP_TAPS; ++i)
	{
		fight_step(&f, 0, FIGHT_PAD_A);
		fight_step(&f, 0, 0);
	}
	CHECK_EQ(FIGHT_ON, f.phase);
	CHECK(f.getup_used);
	CHECK_EQ(FIGHT_GETUP_GRIT, fight_grit(&f, 0));
	CHECK_EQ(FIGHT_STAND, f.side[0].state);
	// Down again: no more get-ups. The round's theirs
	f.side[0].grit = FIGHT_UNIT;
	f.side[1].state = FIGHT_STRIKE;
	f.side[1].move = FIGHT_HOOK;
	f.side[1].timer = 0;
	f.side[1].startup = 2;
	f.side[1].hit_checked = false;
	CHECK(steps_until(&f, FIGHT_EVENT_DOWN, 5) > 0);
	for (int i = 0; i < FIGHT_GETUP_TAPS; ++i)
		fight_step(&f, 0, FIGHT_PAD_A);
	CHECK(steps_until(&f, FIGHT_EVENT_ROUND, FIGHT_KO_STEPS + 1) > 0);
	CHECK_EQ(1, f.round_winner);
	CHECK_EQ(1, f.side[1].rounds);
}

// Best of three: Grit only halfway back between rounds; two rounds won is the fight
static void best_of_three(void)
{
	fight f;

	ready(&f, 50);
	for (int round = 1; round <= 2; ++round)
	{
		f.cpu_idle = true;
		f.side[0].x = -25 * FIGHT_SUB;
		f.side[1].x = 25 * FIGHT_SUB;
		f.side[1].grit = FIGHT_UNIT;
		fight_step(&f, 0, FIGHT_PAD_A);
		CHECK(steps_until(&f, FIGHT_EVENT_DOWN, 20) > 0);
		CHECK_EQ(1, f.down_side);
		CHECK(steps_until(&f, FIGHT_EVENT_ROUND, FIGHT_KO_STEPS + 1) > 0);
		CHECK_EQ(round, f.side[0].rounds);
		if (round == 1)
		{
			CHECK(steps_until(&f, FIGHT_EVENT_OVER, FIGHT_ROUND_OVER_STEPS + 1) < 0);
			CHECK_EQ(2, f.round);
			CHECK_EQ(45, fight_grit(&f, 1)); // from 0: halfway back to 90
			CHECK_EQ(fight_grit(&f, 1), fight_wind(&f, 1));
			for (int i = 0; i < FIGHT_READY_STEPS; ++i)
				fight_step(&f, 0, 0);
		}
	}
	CHECK(steps_until(&f, FIGHT_EVENT_OVER, FIGHT_ROUND_OVER_STEPS + 1) > 0);
	CHECK_EQ(FIGHT_OVER, f.phase);
	CHECK_EQ(0, f.winner);
}

// Time up: more Grit takes it; level, the next lock won does
static void time_up_goes_to_more_grit(void)
{
	fight f;

	ready(&f, 120);
	f.clock = 2;
	f.side[1].grit -= FIGHT_UNIT;
	CHECK(steps_until(&f, FIGHT_EVENT_ROUND, 5) > 0);
	CHECK_EQ(0, f.round_winner);
	ready(&f, 120);
	f.clock = 2;
	f.side[1].grit = f.side[0].grit;
	CHECK(steps_until(&f, FIGHT_EVENT_ROUND, 30) < 0);
	CHECK(f.sudden_death);
	CHECK_EQ(0, fight_seconds_left(&f));
}

// The CPU left to itself fights: within a minute it's thrown something and the fight's moved on
static void the_cpu_fights(void)
{
	fight f;
	unsigned int seen = 0;

	fight_init(&f, &fight_jamie, &fight_shaz, -220, 220, 7u);
	for (int i = 0; i < 60 * 60; ++i)
	{
		fight_step(&f, 0, 0);
		seen |= f.events;
		if (f.phase == FIGHT_LOCK_RACE)
			fight_step(&f, 0, 0);
	}
	CHECK(seen & FIGHT_EVENT_SWING);
	CHECK(seen & (FIGHT_EVENT_HIT | FIGHT_EVENT_LOCK));
	CHECK(fight_grit(&f, 0) < 100 || f.round > 1 || f.phase == FIGHT_OVER);
}

void run_fight_tests(void)
{
	RUN(a_fight_starts_full_and_a_step_apart);
	RUN(a_jab_lands_and_costs_both);
	RUN(holding_back_blocks);
	RUN(a_grab_starts_a_race);
	RUN(a_lock_waits_before_its_race);
	RUN(racing_your_prompts_wins_the_lock);
	RUN(a_wrong_press_sets_you_back);
	RUN(the_prompts_never_run_out);
	RUN(both_get_the_same_mix);
	RUN(five_seconds_and_it_breaks);
	RUN(the_defender_can_break_free);
	RUN(gassed_until_your_breath_comes_back);
	RUN(jamies_last_getup);
	RUN(best_of_three);
	RUN(time_up_goes_to_more_grit);
	RUN(the_cpu_fights);
}
