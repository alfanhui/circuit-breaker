#include "cd_panel.h"
#include "cd_room.h"		   // CD_ROOM_DESK_HEIGHT: where the desk's controls are for the cursor

/*
 * The table: name, kind, surface, out, at (up, or deep), half sizes, min, max. Sizes in the room's
 * units (a unit's ~2.3 cm: a button 28 x 20 is ~6 x 5 cm). From where you stand (260 from the
 * wall), 160 pixels to a distance of 1: a button's ~17 pixels across, a parity lamp ~9
 */
#define PARITY_LAMP(row, col)                                                                                             \
	{"PARITY", CD_PANEL_LAMP, CD_PANEL_WALL, (short)(178 + 18 * (col)), (short)(127 - 18 * (row)), 7, 7, 0, 1}

static const cd_panel_control controls[CD_PANEL_CONTROLS] = {
	// Power: the two capacitors' needles, and their buttons, two by three, left of the window
	// The capacitors' meters: numbers, not needles (level.c, cd_power_add: "11/11" is 64 units wide)
	{"C1", CD_PANEL_METER, CD_PANEL_WALL, -200, 205, 32, 12, -16, 16},
	{"C2", CD_PANEL_METER, CD_PANEL_WALL, -200, 174, 32, 12, -16, 16},
	{"C1 CHARGE", CD_PANEL_BUTTON, CD_PANEL_WALL, -226, 142, 14, 10, 0, 0},
	{"C1 DUMP", CD_PANEL_BUTTON, CD_PANEL_WALL, -184, 142, 14, 10, 0, 0},
	{"C2 CHARGE", CD_PANEL_BUTTON, CD_PANEL_WALL, -226, 114, 14, 10, 0, 0},
	{"C2 DUMP", CD_PANEL_BUTTON, CD_PANEL_WALL, -184, 114, 14, 10, 0, 0},
	{"POUR C1 TO C2", CD_PANEL_BUTTON, CD_PANEL_WALL, -226, 86, 14, 10, 0, 0},
	{"POUR C2 TO C1", CD_PANEL_BUTTON, CD_PANEL_WALL, -184, 86, 14, 10, 0, 0},
	// Focus, right of the window, at the top: the dial, its S-curve meter, the lock
	{"FOCUS", CD_PANEL_DIAL, CD_PANEL_WALL, 205, 204, 16, 16, -8, 8},
	{"S CURVE", CD_PANEL_METER, CD_PANEL_WALL, 205, 172, 22, 10, -16, 16},
	{"FOCUS LOCK", CD_PANEL_HOLD, CD_PANEL_WALL, 205, 146, 26, 10, 0, 0}, // (52 wide: its word, LOCK, 48)
	// The parity grid below it, 4 x 4
	PARITY_LAMP(0, 0), PARITY_LAMP(0, 1), PARITY_LAMP(0, 2), PARITY_LAMP(0, 3),
	PARITY_LAMP(1, 0), PARITY_LAMP(1, 1), PARITY_LAMP(1, 2), PARITY_LAMP(1, 3),
	PARITY_LAMP(2, 0), PARITY_LAMP(2, 1), PARITY_LAMP(2, 2), PARITY_LAMP(2, 3),
	PARITY_LAMP(3, 0), PARITY_LAMP(3, 1), PARITY_LAMP(3, 2), PARITY_LAMP(3, 3),
	/*
	 * Seek, under the window: the sled (8 zones, the disc's middle to its edge), the tracking jog,
	 * the spindle's speed; and bit's switch (docs/CD_BLOCK.md, "Bit") at the row's end. They were
	 * on the desk's top, but from where you stand your eye's only 23 over it: they were slivers
	 * (cd_panel.steps, 2026-11-25). The window's bottom is raised to make room (level.c).
	 * The sled and the dials sit 4 higher than bit's switch: their labels go under them (TRK, SPN:
	 * lower, the desk's edge cut the letters' foot), bit's over it, as it's shorter (level.c,
	 * cd_panel_wall_labels; side by side under, SPN and BIT ran together)
	 */
	{"SLED ZONE", CD_PANEL_SLIDER, CD_PANEL_WALL, -40, 78, 72, 6, 0, 7}, // (thin: its zones' numbers over and under it)
	{"TRACK JOG", CD_PANEL_DIAL, CD_PANEL_WALL, 64, 78, 14, 14, -99, 99},
	{"SPINDLE", CD_PANEL_DIAL, CD_PANEL_WALL, 108, 78, 14, 14, 0, 15},
	{"BIT", CD_PANEL_SWITCH, CD_PANEL_WALL, 144, 74, 10, 12, 0, 1},
};

const cd_panel_control *cd_panel_controls(void)
{
	return controls;
}

unsigned cd_panel_bit(int control)
{
	// Each control's bit in a live mask, one a word (no shift by a variable on the SH-2: AGENTS.md)
	static const unsigned bits[32] = {
		0x1u,		0x2u,		0x4u,		0x8u,		0x10u,		 0x20u,		  0x40u,	   0x80u,
		0x100u,		0x200u,		0x400u,		0x800u,		0x1000u,	 0x2000u,	  0x4000u,	   0x8000u,
		0x10000u,	0x20000u,	0x40000u,	0x80000u,	0x100000u,	 0x200000u,	  0x400000u,   0x800000u,
		0x1000000u, 0x2000000u, 0x4000000u, 0x8000000u, 0x10000000u, 0x20000000u, 0x40000000u, 0x80000000u};

	return bits[control & 31];
}

// Where a control is for the cursor: across, and up (the desk's below the wall: its front lowest)
static int nav_x(int c)
{
	return controls[c].x;
}

static int nav_y(int c)
{
	return controls[c].surface == CD_PANEL_WALL ? controls[c].at : CD_ROOM_DESK_HEIGHT - controls[c].at;
}

int cd_panel_neighbour(int from, int dx, int dy)
{
	int best = from, best_score = 0x7FFFFFFF;

	for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
	{
		const int gx = nav_x(c) - nav_x(from), gy = nav_y(c) - nav_y(from);
		/*
		 * How far that way, and how far aside. Only within a cone that way (aside up to as far as
		 * along: 45 degrees), or up from the top left went across the window to the right-hand
		 * side; and of those the nearest, aside counted four times, so a straight line wins over a
		 * diagonal (left from the focus dial goes across to the power side, not down to the seek
		 * row). Tried in Python against the layout first: every control reaches every other
		 */
		const int along = dx * gx + dy * gy;
		int aside = dx * gy - dy * gx;

		if (aside < 0)
			aside = -aside;
		if (c == from || controls[c].kind == CD_PANEL_METER || along <= 0 || aside > along)
			continue;
		if (along + 4 * aside < best_score)
		{
			best_score = along + 4 * aside;
			best = c;
		}
	}
	return best;
}

void cd_panel_init(cd_panel *p)
{
	for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
	{
		// 0, or the nearest to it in its range (the jog's -99 to 99 started at -99, its first L denied)
		const int start = controls[c].min > 0 ? controls[c].min : controls[c].max < 0 ? controls[c].max : 0;

		p->value[c] = (signed char)start;
		p->needle[c] = (short)(start * 16);
		p->swing[c] = 0;
		p->flash[c] = 0;
	}
	p->cursor = CD_PANEL_C1_CHARGE;
	p->hold = 0;
	p->repeat = 0;
	p->event = CD_PANEL_NONE;
	p->event_control = CD_PANEL_C1_CHARGE;
	p->live = CD_PANEL_ALL_LIVE;
}

void cd_panel_set_meter(cd_panel *p, int control, int value)
{
	const cd_panel_control *c = &controls[control];

	p->value[control] = (signed char)(value < c->min ? c->min : value > c->max ? c->max : value);
}

static void happened(cd_panel *p, int event, int control)
{
	p->event = (unsigned char)event;
	p->event_control = (unsigned char)control;
}

// A shift down rounded towards 0 both ways (ASR rounds down: -1 >> 2 is -1, 1 >> 2 is 0). The
// needles' sums with ASR settled from one side and twitched for ever from the other
static int shrink(int x, int n)
{
	return x >= 0 ? x >> n : -((-x) >> n); // (n's a constant where it's called: SHLR2, SHLR)
}

/*
 * Each needle (and the sled's knob) swings to its value as a sprung pointer does: pulled a quarter
 * of the gap, three eighths of its speed lost a step. So it overshoots by about a sixth and
 * settles in a third of a second (tuned by trying the sums: tests/test_cd_panel.c), the needles'
 * "weight" the design asks for. x16, shifts only; once it's within 3 (a fifth of a notch) and
 * nearly still, it's put on its value
 */
static void swing_needles(cd_panel *p)
{
	for (int c = 0; c < CD_PANEL_CONTROLS; ++c)
	{
		const int target = p->value[c] * 16;
		int pos = p->needle[c], speed = p->swing[c];
		const int gap = target - pos;

		if (gap <= 3 && gap >= -3 && speed <= 3 && speed >= -3)
		{
			pos = target;
			speed = 0;
		}
		else
		{
			speed += shrink(gap, 2);
			speed -= shrink(speed, 2) + shrink(speed, 3);
			pos += speed;
		}
		p->needle[c] = (short)pos;
		p->swing[c] = (short)speed;
		if (p->flash[c] > 0)
			p->flash[c]--;
	}
}

// A slider or dial a notch: denied at its end
static void notch(cd_panel *p, int c, int way)
{
	const int next = p->value[c] + way;

	if (next < controls[c].min || next > controls[c].max)
	{
		happened(p, CD_PANEL_DENIED, c);
		return;
	}
	p->value[c] = (signed char)next;
	happened(p, CD_PANEL_NOTCHED, c);
}

void cd_panel_step(cd_panel *p, unsigned struck, unsigned held)
{
	const int c = p->cursor;
	const cd_panel_control *on = &controls[c];
	const int dx = ((struck & CD_PANEL_PAD_RIGHT) != 0) - ((struck & CD_PANEL_PAD_LEFT) != 0);
	const int dy = ((struck & CD_PANEL_PAD_UP) != 0) - ((struck & CD_PANEL_PAD_DOWN) != 0);

	p->event = CD_PANEL_NONE;
	swing_needles(p);
	// L and R both up: no repeat armed (held, it carries on only from a press on this control)
	if (!(held & (CD_PANEL_PAD_L | CD_PANEL_PAD_R)))
		p->repeat = 0;
	// The hold button: let go (or moved off it), it drains at once
	if (p->hold > 0 && (on->kind != CD_PANEL_HOLD || !(held & CD_PANEL_PAD_A) || dx != 0 || dy != 0 ||
						(struck & CD_PANEL_PAD_B)))
	{
		if (p->hold < CD_PANEL_HOLD_FRAMES)
			happened(p, CD_PANEL_HOLD_DROP, c);
		p->hold = 0;
	}
	// One thing a step, the first of these: B, the d-pad, A, then L / R
	if (struck & CD_PANEL_PAD_B)
	{
		p->repeat = 0;
		happened(p, CD_PANEL_LEFT, c);
		return;
	}
	if (dx != 0 || dy != 0)
	{
		// A diagonal (two pressed on one step) goes along the first that has somewhere to go
		int to = dx != 0 ? cd_panel_neighbour(c, dx, 0) : c;

		if (to == c && dy != 0)
			to = cd_panel_neighbour(c, 0, dy);
		p->cursor = (unsigned char)to;
		p->repeat = 0; // L / R held on from the last control: not a repeat on this one
		happened(p, to != c ? CD_PANEL_MOVED : CD_PANEL_STUCK, to);
		return;
	}
	/*
	 * A dead control (p->live): whatever's pressed on it is denied, and nothing moves. The cursor
	 * still goes onto it (above): you can see it's dark, and the buzz says it's not working yet.
	 * Held on, the hold button doesn't fill either. (The bit from a table: `1u << c`, a shift by a
	 * variable, is a call of a libgcc routine on the SH-2)
	 */
	if (!(p->live & cd_panel_bit(c)))
	{
		if (struck & (CD_PANEL_PAD_A | CD_PANEL_PAD_L | CD_PANEL_PAD_R))
			happened(p, CD_PANEL_DENIED, c);
		return;
	}
	if (on->kind == CD_PANEL_HOLD)
	{
		if ((held & CD_PANEL_PAD_A) && p->hold < CD_PANEL_HOLD_FRAMES)
		{
			p->hold++;
			if (p->hold == 1)
				happened(p, CD_PANEL_HOLD_START, c);
			else if (p->hold == CD_PANEL_HOLD_FRAMES)
			{
				p->flash[c] = CD_PANEL_FLASH_FRAMES;
				happened(p, CD_PANEL_HOLD_DONE, c);
			}
		}
		return; // (L / R do nothing on it)
	}
	if (struck & CD_PANEL_PAD_A)
	{
		switch (on->kind)
		{
		case CD_PANEL_BUTTON:
			p->flash[c] = CD_PANEL_FLASH_FRAMES;
			happened(p, CD_PANEL_PRESSED, c);
			return;
		case CD_PANEL_LAMP:
			p->value[c] = (signed char)!p->value[c];
			p->flash[c] = CD_PANEL_FLASH_FRAMES;
			happened(p, CD_PANEL_PRESSED, c);
			return;
		case CD_PANEL_SWITCH:
			p->value[c] = (signed char)!p->value[c];
			happened(p, CD_PANEL_FLIPPED, c);
			return;
		default:
			break; // a slider or dial: A does nothing, L / R below still can
		}
	}
	if (on->kind != CD_PANEL_SLIDER && on->kind != CD_PANEL_DIAL)
		return;
	if (struck & (CD_PANEL_PAD_L | CD_PANEL_PAD_R))
	{
		p->repeat = 1; // a fresh press: its notch now, and the repeat armed, its wait started
		notch(p, c, (struck & CD_PANEL_PAD_R) ? 1 : -1); // both at once: up (R)
		return;
	}
	/*
	 * Still held since a press on this control (armed: repeat isn't 0): count, and once the wait's
	 * over, a notch every CD_PANEL_REPEAT_EVERY steps. Set back by that much after each, so it never
	 * overflows. Never armed (R held as you stepped up to the panel, or as the cursor came onto this
	 * dial), it does nothing: a dial only turns from a press. At an end stop a repeat does nothing
	 * at all: the press that met the end already buzzed, and a buzz 12 times a second while you hold
	 * on would only nag
	 */
	if (p->repeat == 0 || !(held & (CD_PANEL_PAD_L | CD_PANEL_PAD_R)))
		return;
	if (++p->repeat <= CD_PANEL_REPEAT_WAIT) // (from 1 at the press: the WAIT-th step held repeats)
		return;
	p->repeat = CD_PANEL_REPEAT_WAIT - CD_PANEL_REPEAT_EVERY + 1;
	{
		const int way = (held & CD_PANEL_PAD_R) ? 1 : -1, next = p->value[c] + way;

		if (next >= on->min && next <= on->max)
			notch(p, c, way);
	}
}
