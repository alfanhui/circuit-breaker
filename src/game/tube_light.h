#ifndef __TUBE_LIGHT_H__
#define __TUBE_LIGHT_H__

#include <stdbool.h>

/*
 * The CD block room's strip lights (docs/CD_BLOCK.md, "The light"): fluorescent tubes that
 * flicker on as you arrive. Pure C, unit-tested on the PC; level.c draws the room by them and
 * sound.c plays their strikes.
 *
 * A real tube doesn't just come on. Its starter heats the filaments at both ends (a dim glow),
 * then tries to strike the arc: a flash, out again, another try, until it catches and holds. So
 * each tube here plays a short script of (how long, how bright) steps, then stays on. The two
 * tubes' scripts are different and out of step, so the room comes up in uneven bursts, not as one
 * strobe. The script's fixed, not random: every arrival looks and sounds the same, and the tests
 * and films can count on it.
 *
 * Once on, the tube over the hatch is a little tired: every 9 seconds or so it dips for a few
 * frames. The one over the panel, where you stand to think, never does.
 *
 * They're heard only while they flicker on: a strike for each flash. Once they hold, nothing (the
 * user, 2026-11-25, of a steady hum: "Very annoying ... once the lights flicker, stop the sound all
 * together").
 *
 * The cost: a counter and a table read per tube per frame. The light is a level, 0 (dark) to
 * TUBE_LIGHT_FULL; level.c turns it into each surface's colour (flat colours: no Gouraud).
 */

#define TUBE_LIGHT_TUBES 2
#define TUBE_LIGHT_PANEL 0 // over the panel's zone
#define TUBE_LIGHT_HATCH 1 // over the pad, by the hatch: the first to come on, and the tired one
#define TUBE_LIGHT_FULL 16
// A tube "strikes" (a flash: the starter's tink) when its level rises from under this to it or over
#define TUBE_LIGHT_STRIKE 8

typedef struct
{
	bool on;										  // switched on (tube_lights_switch_on): the scripts run
	unsigned char step[TUBE_LIGHT_TUBES];			  // where each tube is in its script
	unsigned short left[TUBE_LIGHT_TUBES];			  // frames left of that step; 0 on the last: it holds
	unsigned short flutter;							  // frames to the tired tube's next dip, once it's on
	unsigned char level[TUBE_LIGHT_TUBES];			  // this frame's light, 0 to TUBE_LIGHT_FULL
	unsigned char struck;							  // this frame: bit i set, tube i flashed (a strike)
	bool lit;										  // this frame: one tube or more has caught
} tube_lights;

// All dark, the scripts back at their start (you're not up there)
void tube_lights_off(tube_lights *t);

// Switch them on: the scripts start from now (once: switching on lights already on does nothing)
void tube_lights_switch_on(tube_lights *t);

// One frame: each tube on in its script; level, struck and lit for this frame
void tube_lights_step(tube_lights *t);

#endif
