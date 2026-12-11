#ifndef __FIGHT_H__
#define __FIGHT_H__

#include <stdbool.h>

/*
 * The lost game's fights (York, the SCRUFF design doc; docs/STORY.md): one on one, Jamie
 * against the CPU. The prototype's rules (the user, 2026-12-08: "lets do prototype of the first
 * fight"), from the doc's tables:
 *
 *   Standing. Walk forward and back along the line between the two (holding back blocks). A jab
 *   (A), a hook (B), a low kick (C); Jamie's dirty shots at the bridge, a thumb to the eye
 *   (forward + A) and a headbutt (forward + B). Grabs: an arm hook (X), a scruff (Y), a headlock
 *   (Z). Strikes beat grabs (a hit cancels a grab starting), grabs beat blocks, blocks beat strikes.
 *
 *   Wind and Grit, not health. Grit's how much fight is left (0: down); Wind's breath, spent on
 *   every move, refilling at the fighter's rate standing or backing off, and never past Grit.
 *   Taking a hit costs its Grit and 1.5 times it in Wind; blocking, twice it in Wind and a fifth
 *   in Grit. At 0 Wind you're gassed until it's back at 20 (Jamie's second wind: 10, the first
 *   time each round): slower, and no grabs.
 *
 *   Locks: a grab that lands starts a race. Each fighter works through their own random prompts
 *   (a tap, a mash of 5, or a roll: a quarter circle), the holder owing fewer. A wrong press puts
 *   a prompt back in front of you and freezes your pad for 0.2 s. Every prompt costs 2 Wind (a
 *   wrong one 6), and a gassed fighter owes what's left twice. The list never runs out: there's
 *   always a next one to show, so nothing tells you how many are left. 5 seconds, or it breaks.
 *   The holder wins: the payoff's Grit off the other. The defender wins: the holder staggers.
 *   Before the race, a second's lead-in (the user, 2026-12-09: "The QTE is too fast, player finds
 *   themselve pressing buttons before they know they are in a QTE"): the grab's named and the
 *   prompts shown, but no press counts, right or wrong, the CPU waits and the counter holds; then
 *   GO. A press still held from the grab, or mashed through the lead-in, does nothing.
 *
 *   Rounds: 99 seconds, best of 3. Grit refills halfway back between rounds, Wind fully. Time up,
 *   more Grit wins; level, the next lock won takes it. Jamie, once a fight, can tap A 15 times in
 *   3 s to get back up with 10 Grit.
 *
 * Not in the prototype yet: sidesteps (L / R), the floor game (scrambles, mounts, chokes), lock
 * chains, the low kick's and hook's openings beyond what's here, the arenas' hazards, versus.
 *
 * Pure C, unit-tested on the PC (tests/test_fight.c); input.c feeds it the pad, york_draw.c
 * draws it. Counted in steps, 60 a second. Stamina's in sixtieths (FIGHT_UNIT), so a rate a
 * second is the same number added each step
 */

#define FIGHT_UNIT 60
#define FIGHT_STEPS 60				 // a second
#define FIGHT_ROUND_STEPS (99 * 60)	 // the round's clock
#define FIGHT_LOCK_STEPS (5 * 60)	 // the lock's
#define FIGHT_LOCK_LEAD_STEPS 60	 // its lead-in: named, shown, nothing counted yet
#define FIGHT_LOCK_GO_STEPS 16		 // the lead-in's last: GO
#define FIGHT_ROUNDS_TO_WIN 2
#define FIGHT_SUB 16				 // positions along the line, x16
#define FIGHT_START_APART 80		 // whole units (~1.8 m: "a step apart")
#define FIGHT_CLOSEST 34			 // two bodies can't be nearer
#define FIGHT_GRAB_REACH 50
#define FIGHT_GETUP_TAPS 15
#define FIGHT_GETUP_STEPS (3 * 60)
#define FIGHT_GETUP_GRIT 10
#define FIGHT_PROMPTS_SHOWN 3 // the current one, and the next two
#define FIGHT_MASH_TAPS 5
#define FIGHT_FREEZE_STEPS 12 // a wrong press: 0.2 s
#define FIGHT_PAYOFF_STEPS 50
#define FIGHT_READY_STEPS 90
#define FIGHT_ROUND_OVER_STEPS 150
#define FIGHT_KO_STEPS 90

// The pad as the fight reads it: forward and back are toward and away from the other fighter
enum
{
	FIGHT_PAD_UP = 1 << 0,
	FIGHT_PAD_DOWN = 1 << 1,
	FIGHT_PAD_FORWARD = 1 << 2,
	FIGHT_PAD_BACK = 1 << 3,
	FIGHT_PAD_A = 1 << 4,
	FIGHT_PAD_B = 1 << 5,
	FIGHT_PAD_C = 1 << 6,
	FIGHT_PAD_X = 1 << 7,
	FIGHT_PAD_Y = 1 << 8,
	FIGHT_PAD_Z = 1 << 9,
	FIGHT_PAD_L = 1 << 10,
	FIGHT_PAD_R = 1 << 11
};
#define FIGHT_PAD_FACE (FIGHT_PAD_A | FIGHT_PAD_B | FIGHT_PAD_C | FIGHT_PAD_X | FIGHT_PAD_Y | FIGHT_PAD_Z)

// A fighter's sheet (the doc's "Fighters and arenas")
enum
{
	FIGHT_SIG_NONE,
	FIGHT_SIG_SECOND_WIND, // Jamie: back from gassed at 10 Wind, the first time each round
	FIGHT_SIG_HAIR_PULL,   // Shaz: a scruff she wins spins them: her next grab's from behind
	FIGHT_SIG_CLEAN		   // Zhou: no dirty shots; his strikes start 2 frames sooner
};
/*
 * How each looks (the user, 2026-12-10: "They must have distinct faces"): their build, face, hair
 * and clothes (game/figure.h's figure_builds, tools/make_folk.py's pictures) and the way they
 * stand about and square up (game/boxman.c)
 */
enum
{
	FIGHT_LOOK_JAMIE,  // a young punk: bleached spikes, an army surplus jacket over a band T-shirt
	FIGHT_LOOK_SHAZ,   // dark hair tied back, gold hoops, a satin bomber
	FIGHT_LOOK_KIERAN, // the boxing club's: a buzz cut, a broken nose, a tracksuit
	FIGHT_LOOK_TERRY,  // the pub's: older, thinning sandy hair, a moustache, a donkey jacket
	FIGHT_LOOK_DUNC,   // big: a shaved head, a beard, a black bomber
	FIGHT_LOOK_ZHOU,   // the martial artist: short black hair swept back, a pale jacket buttoned high
	FIGHT_LOOKS
};
typedef struct
{
	const char *name;
	short grit;		   // full
	short refill;	   // Wind a second, standing or backing off
	signed char grip;  // prompts owed in a lock: -1, one fewer; +1, one more
	unsigned char signature;
	unsigned int colours[4]; // the box man's (york_draw.c): jacket, legs, skin, hair (0xRRGGBB)
	unsigned char look;		 // FIGHT_LOOK_...
} fight_fighter;

extern const fight_fighter fight_jamie, fight_shaz, fight_kieran, fight_terry, fight_dunc, fight_zhou;

// The moves (the doc's move list)
enum
{
	FIGHT_MOVE_NONE,
	FIGHT_JAB,
	FIGHT_HOOK,
	FIGHT_LOW_KICK,
	FIGHT_THUMB,	// forward + A: Jamie at the bridge
	FIGHT_HEADBUTT, // forward + B: Jamie at the bridge
	FIGHT_ARM_HOOK, // the grabs: X, Y, Z
	FIGHT_SCRUFF,
	FIGHT_HEADLOCK,
	FIGHT_MOVES
};
#define FIGHT_IS_GRAB(m) ((m) >= FIGHT_ARM_HOOK)
typedef struct
{
	unsigned char startup, active, recovery; // frames
	unsigned char wind;						 // its cost
	unsigned char grit;						 // a strike's damage; a grab's lock's payoff
	unsigned char reach;					 // whole units, between the two fighters' middles
	unsigned char stun;						 // frames the one hit can't act
	unsigned char owed[2];					 // a grab's lock: prompts owed, holder and defender
} fight_move;
extern const fight_move fight_moves[FIGHT_MOVES];

// What a fighter's doing
enum
{
	FIGHT_STAND,   // still, walking, blocking, catching their breath
	FIGHT_STRIKE,  // a strike, or a grab: its startup, its active frames, its recovery
	FIGHT_HURT,	   // hit: can't act for the move's stun
	FIGHT_STAGGER, // lost a lock as its holder
	FIGHT_LOCKED,  // in a lock's race
	FIGHT_PAYOFF,  // the lock's won: the holder hurting them, or the defender taking it
	FIGHT_DOWN	   // out of Grit
};

// A lock's prompts
enum
{
	FIGHT_PROMPT_TAP,  // press the button shown
	FIGHT_PROMPT_MASH, // tap it FIGHT_MASH_TAPS times
	FIGHT_PROMPT_ROLL  // a quarter circle: down, then the way shown (forward or back)
};
typedef struct
{
	unsigned char kind;
	unsigned short button; // FIGHT_PAD_ (a roll's: where it ends, FIGHT_PAD_FORWARD or _BACK)
} fight_prompt;

typedef struct
{
	fight_prompt shown[FIGHT_PROMPTS_SHOWN]; // the current one first
	unsigned char owed, done;				 // (never shown: the HUD has no count)
	unsigned char doubled;					 // gassed in the lock: what's left was doubled once
	unsigned char mash;						 // taps toward the current mash
	unsigned char rolling;					 // a roll's down is in (frames left to finish it)
	unsigned char freeze;					 // frames the pad's frozen after a wrong press
	unsigned char wrong;					 // frames to flash a wrong press (HUD)
	unsigned char right;					 // frames to flash a prompt done (HUD)
	unsigned char cpu_wait;					 // the CPU: frames to its next press
	unsigned int seed;						 // its own buttons
	unsigned short next;					 // the index of the next prompt to deal: its kind's the same for both
} fight_racer;

typedef struct
{
	bool on;
	unsigned char move;	  // the grab: FIGHT_ARM_HOOK ...
	unsigned char holder; // 0 or 1
	short left;			  // steps left of FIGHT_LOCK_STEPS
	short lead;			  // steps left of its lead-in (FIGHT_LOCK_LEAD_STEPS): presses count from 0
	unsigned int kinds;	  // the seed both lists' kinds come from (the same mix for both)
	fight_racer racer[2];
} fight_lock;

typedef struct
{
	const fight_fighter *who;
	int x;			// along the line, x FIGHT_SUB (side 0 is always on the low side, facing +x)
	int grit, wind; // x FIGHT_UNIT
	unsigned char state, move;
	short timer;	  // steps in the state
	short startup;	  // this move's (slower, gassed)
	bool hit_checked; // the move's active frame's been tried
	bool gassed, blocking, walking, breathing;
	unsigned char gassings; // times gassed this round (Jamie's second wind is the first's)
	short down_held;							// steps DOWN held, still (catching their breath after 1 s)
	short dead_leg, blind, side_open, stun_for; // steps left
	bool behind_next;							// Shaz's hair pull: her next grab's from behind
	unsigned char rounds;
	unsigned short buffered; // a press kept a few steps, made as soon as the fighter can
	unsigned char buffer_left;
} fight_side;

// Where the fight is
enum
{
	FIGHT_READY,	  // "ROUND n": nobody moves yet
	FIGHT_ON,		  // standing, striking, grabbing
	FIGHT_LOCK_RACE,  // a lock's race
	FIGHT_LOCK_PAYOFF,
	FIGHT_KO,		  // a fighter's down (Jamie: tapping up, maybe)
	FIGHT_ROUND_OVER, // the round's winner shown
	FIGHT_OVER		  // the match: winner says who
};

// This step's happenings, for the sounds and the HUD: bits
enum
{
	FIGHT_EVENT_SWING = 1 << 0,
	FIGHT_EVENT_HIT = 1 << 1,
	FIGHT_EVENT_BLOCK = 1 << 2,
	FIGHT_EVENT_LOCK = 1 << 3,
	FIGHT_EVENT_PROMPT = 1 << 4, // a prompt done (either side)
	FIGHT_EVENT_WRONG = 1 << 5,
	FIGHT_EVENT_LOCK_WON = 1 << 6,
	FIGHT_EVENT_LOCK_BROKE = 1 << 7,
	FIGHT_EVENT_DOWN = 1 << 8,
	FIGHT_EVENT_GETUP = 1 << 9,
	FIGHT_EVENT_ROUND = 1 << 10,
	FIGHT_EVENT_OVER = 1 << 11,
	FIGHT_EVENT_GETUP_TAP = 1 << 12
};

typedef struct
{
	fight_side side[2]; // 0: you (Jamie), 1: the CPU
	fight_lock lock;
	unsigned char phase;
	short phase_timer;
	int clock; // steps left in the round
	unsigned char round;
	signed char round_winner; // FIGHT_ROUND_OVER: 0 or 1
	signed char winner;		  // FIGHT_OVER: 0 or 1
	signed char down_side;	  // FIGHT_KO: who's down
	bool sudden_death;		  // time ran out level: the next lock won takes the round
	bool getup_used;		  // Jamie's, this fight
	unsigned char getup_taps;
	bool dirty; // Jamie's dirty shots (thumb, headbutt): the bridge's Jamie
	int line_min, line_max; // the arena's ends along the line, x FIGHT_SUB
	unsigned int seed;
	unsigned int events;
	// The CPU's plan
	short cpu_think;
	unsigned short cpu_hold; // the pad it holds for its plan
	short cpu_hold_left;
	bool cpu_idle; // the tests: the CPU only holds cpu_hold, strikes nothing and races nothing
} fight;

/*
 * A fight between you and them, across an arena from line_min to line_max (whole units along its
 * line). Round 1 ready to start. seed: the prompts and the CPU's choices (the same fight each time
 * for the same seed: the tests and the films)
 */
void fight_init(fight *f, const fight_fighter *you, const fight_fighter *them, int line_min, int line_max,
				unsigned int seed);

// One step (a sixtieth). held: your pad now; pressed: what's newly down this step (FIGHT_PAD_)
void fight_step(fight *f, unsigned int held, unsigned int pressed);

// The round's counter: whole seconds left, rounded up
int fight_seconds_left(const fight *f);
// The lock's counter: tenths of a second left, rounded up (50 as it starts, held through the lead-in)
int fight_lock_tenths(const fight *f);
// Where a fighter stands along the line, whole units
int fight_x(const fight *f, int side);
// A bar's two layers, 0..full: Grit (the frame) and Wind (the fill), whole units
int fight_grit(const fight *f, int side);
int fight_wind(const fight *f, int side);
// How many of a racer's shown prompts the HUD may show (a thumb to the eye hides the preview: 1)
int fight_prompts_visible(const fight *f, int side);

#endif
