#ifndef __PODIUM_H__
#define __PODIUM_H__

#include <stdbool.h>
#include "body.h"

/*
 * The CD room's podium: where your hands are while you work the panel (docs/CD_BLOCK.md, "The
 * podium"). The user, 2026-11-28: "Could a podium be present at the control panel, with an interface
 * - as the players arms cannot extend to the actual control panel. The players arms need to be
 * present at the interface, and slightly move be at the interface and wobble as it as the player
 * moves the cursor."
 *
 * So at the panel you stand at a podium, its top at chest height, and your hands rest on its
 * interface: the left on a cross of four keys (the d-pad's: it moves the cursor on the panel), the
 * right on its two buttons (A, and B to step back). Each press nudges the hand that made it: the left
 * one the way you pressed, the right one down. A hand is on a spring: it gives a little and settles
 * back, past its rest once and barely (weight, without catching the eye). At rest the hands breathe a
 * little. The user, the same day, of the first version (~2 units out, three or four swings): "The
 * hands wiggle way too much when moving controls, its distracting. Make it very subtle". Now about
 * a third of a unit (~8 mm), settled within a quarter of a second.
 *
 * Pure C, tested (tests/test_podium.c). input.c steps it with the pad at the panel; the body (game/body.h,
 * BODY_CONSOLE) puts your hands where podium_hands says; level.c draws the podium.
 *
 * Sizes in world units (a unit's ~2.3 cm), measured from where you stand at the panel
 * (cd_room.stand), towards the panel
 */
#define PODIUM_TOP 58	   // its top over the floor (the eye's 68: 10 under it)
#define PODIUM_THICK 3	   // the top's thickness
#define PODIUM_NEAR 20	   // its top's near edge, ahead of you (at 14 its corners, nearer and wider, fell outside
						   // the guard band and the top, a textured quad drawn whole or not at all, wasn't)
#define PODIUM_FAR 48	   // and far edge
#define PODIUM_HALF 16	   // its top's half width
/*
 * Its post, under the top's far edge: the top reaches back over it towards you, a console's desk on
 * a pedestal. The walker keeps WALKER_RADIUS (40) off anything solid, so the post is that far ahead
 * of where you stand: walking up to the podium, you stop where you stand at it
 */
#define PODIUM_POST_NEAR 40
#define PODIUM_POST_FAR 48
#define PODIUM_POST_HALF 8

/*
 * Where each hand rests on it, in the body's measures (x16: body.h), its wrist: the left on the keys,
 * the right on the buttons. 22 ahead and 9 under the eye: 22 degrees under the view's middle, in its
 * lower half (the view's edge is 30 down)
 */
#define PODIUM_HAND_X 6	   // either side of the middle
#define PODIUM_HAND_AHEAD 22
#define PODIUM_HAND_UP (PODIUM_TOP + 1)

/*
 * The springs count in 256ths of a unit (the body's 16ths, x16 again): offsets this small in 16ths
 * stopped a few short of their rest, the spring's eighth of them rounding down to nothing
 * (podium.c). podium_hands gives them back in 16ths
 */
#define PODIUM_SUB 256
// A press (the pad's d-pad and buttons, cd_panel.h's bits: the caller passes them)
#define PODIUM_NUDGE 64 // a d-pad press: the left hand's speed the way it's pressed (x256 a frame): ~0.35 units out
#define PODIUM_PUSH 80	// a button: the right hand's down (damped hard: ~0.2 units, and it lands)

typedef struct
{
	short off[2][3]; // each hand's offset from its rest, x256 (x, y, z: the body's)
	short vel[2][3]; // and its speed, x256 a frame
	unsigned char phase; // the breathing's
} podium;

void podium_init(podium *p);

/*
 * One frame at the panel: `left_x` -1, 0, 1 (the d-pad left or right pressed this frame), `left_y`
 * the same for down and up (up is away from you), `push` a button pressed. Then each hand's spring
 */
void podium_step(podium *p, int left_x, int left_y, bool push);

// Where the hands want to be now (the body's measures, x16): their rests, their offsets, breathing
void podium_hands(const podium *p, body_point hands[2]);

#endif
