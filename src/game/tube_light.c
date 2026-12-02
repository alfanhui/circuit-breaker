#include "tube_light.h"

/*
 * Each tube's script: steps of (frames, level), at 60 frames a second. Level 2 is the filaments'
 * glow (the ends warming), the flashes 10 to 16, the gaps between 1 (the glow still there). The last
 * step has 0 frames: it holds. The hatch's tube first: its strikes at frames 34, 46, 64 and 74
 * (held from 74, 1.2 s); then the panel's, with more tries, at 94, 108, 116, 132 and 142 (held from
 * 142, 2.4 s): the far end of the room comes up last. Never two strikes on one frame (the sound
 * plays one tink a frame: tests/test_tube_light.c checks it). They were 64 together, once
 */
typedef struct
{
	unsigned char frames;
	unsigned char level;
} tube_step;

static const tube_step panel_script[] = {
	{80, 0}, {14, 2}, {2, 12}, {12, 1}, {2, 15}, {6, 1}, {2, 10}, {14, 2}, {3, 16}, {7, 1}, {0, TUBE_LIGHT_FULL},
};
static const tube_step hatch_script[] = {
	{24, 0}, {10, 2}, {3, 13}, {9, 1}, {2, 16}, {16, 1}, {5, 12}, {4, 2}, {0, TUBE_LIGHT_FULL},
};
static const tube_step *const scripts[TUBE_LIGHT_TUBES] = {panel_script, hatch_script};
static const unsigned char script_steps[TUBE_LIGHT_TUBES] = {sizeof(panel_script) / sizeof(panel_script[0]),
															 sizeof(hatch_script) / sizeof(hatch_script[0])};

// The tired tube: a dip of FLUTTER_DIP frames to FLUTTER_LEVEL, every FLUTTER_EVERY frames once on
#define FLUTTER_EVERY 540
#define FLUTTER_DIP 4
#define FLUTTER_LEVEL 12

void tube_lights_off(tube_lights *t)
{
	t->on = false;
	for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
	{
		t->step[i] = 0;
		t->left[i] = scripts[i][0].frames;
		t->level[i] = 0;
	}
	t->flutter = FLUTTER_EVERY;
	t->struck = 0;
	t->lit = false;
}

void tube_lights_switch_on(tube_lights *t)
{
	if (t->on)
		return;
	tube_lights_off(t); // from the start of the scripts
	t->on = true;
}

void tube_lights_step(tube_lights *t)
{
	t->struck = 0;
	t->lit = false;
	if (!t->on)
		return;
	for (int i = 0; i < TUBE_LIGHT_TUBES; ++i)
	{
		const tube_step *script = scripts[i];
		const int last = script_steps[i] - 1;
		const int before = t->level[i];
		int level;

		// This frame's step: the one it's on, or the next once that one's frames are used up
		if (t->step[i] < last && t->left[i] == 0)
		{
			t->step[i]++;
			t->left[i] = script[t->step[i]].frames;
		}
		if (t->left[i] > 0)
			t->left[i]--;
		level = script[t->step[i]].level;
		if (t->step[i] == last)
		{
			t->lit = true; // caught: it holds now
			if (i == TUBE_LIGHT_HATCH)
			{
				// Tired: a short dip now and then (a countdown: no division)
				if (t->flutter <= FLUTTER_DIP)
					level = FLUTTER_LEVEL;
				if (--t->flutter == 0)
					t->flutter = FLUTTER_EVERY;
			}
		}
		if (before < TUBE_LIGHT_STRIKE && level >= TUBE_LIGHT_STRIKE)
			t->struck |= (unsigned char)(i == 0 ? 1 : 2); // (bit i: not 1 << i, a shift by a variable)
		t->level[i] = (unsigned char)level;
	}
}
