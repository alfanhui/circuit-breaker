#ifndef __LANDING_H__
#define __LANDING_H__

#include <stdbool.h>

/*
 * Off the data bus: the arrival (the user, 2026-11-29: "As the player arrives at destination after
 * bus, the character model should transcend in front of the players view, and they then suck back
 * into the back of its head. The model should have its limbs jerked back and the player fall to
 * the ground on a knee"). Pure C, unit-tested on the PC (tests/test_landing.c); input.c runs it,
 * view.c moves the camera by it, level.c draws the body for it.
 *
 * Nothing about the body moves: you're stood where you land from its first field. The camera's
 * what moves, from behind you into your head, so where it ends is exactly your eye, and the pad
 * hands back with nothing to snap. Its story, in fields (60 a second, whatever the frame rate):
 *   - LANDING_APPEAR: the camera LANDING_BACK behind you, at your eye's height, looking the way you
 *     face; your body appears in front of it, seen from behind, its glass and its rim of light
 *     brightening out of nothing (landing_glow)
 *   - LANDING_PULL: the camera's sucked forward into the back of your head, faster and faster (the
 *     distance left falls as the square of the time); your arms are flung back and a leg dragged
 *     (BODY_PULLED), as if the pull had you too. Once it's under LANDING_INSIDE behind your eye,
 *     you're in your head: first person again, the head not drawn (landing_inside)
 *   - LANDING_KNEEL: you drop onto one knee (BODY_KNEEL), the eye falling to LANDING_KNEEL_EYE as a
 *     fall does (the square of the time) and looking down at the knee and the hand. Then LANDING_DONE:
 *     the walker has you, its eye straightening up from there as after the crash (walker.h): you
 *     stand up, the pad yours already
 * A press of any button skips it: stood there now (landing_skip).
 */

#define LANDING_BACK 96		  // the camera's start behind your eye (world units: 2.2 m, your whole figure in view)
#define LANDING_INSIDE 10	  // under this behind your eye, the camera's in your head (the near plane's 8)
#define LANDING_KNEEL_EYE 40  // kneeling, your eye this high (stood: WALKER_EYE)
#define LANDING_APPEAR_FIELDS 40
#define LANDING_PULL_SHIFT 5  // the pull: 32 fields, so the share of it is a shift
#define LANDING_PULL_FIELDS (1 << LANDING_PULL_SHIFT)
#define LANDING_DROP_SHIFT 3  // the drop to the knee: 8 fields
#define LANDING_DROP_FIELDS (1 << LANDING_DROP_SHIFT)
#define LANDING_KNEEL_FIELDS 48 // down on the knee, the drop's included

typedef enum
{
	LANDING_APPEAR,
	LANDING_PULL,
	LANDING_KNEEL,
	LANDING_DONE
} landing_phase;

typedef struct
{
	landing_phase phase;
	int fields; // in this phase so far
} landing;

void landing_start(landing *l);

// One field on
void landing_step(landing *l);

// A press: over now
void landing_skip(landing *l);

static inline bool landing_on(const landing *l)
{
	return l->phase != LANDING_DONE;
}

// How far behind your eye the camera is now (world units), along the way you face: 0 once inside
int landing_back(const landing *l);

// The camera's in your head: your own eyes (no head drawn), not the view from behind
bool landing_inside(const landing *l);

/*
 * The camera's place from your eye's, in whole world units for the way you face (yaw: walker.h's,
 * 0 north): (dx, dy) to take from the eye. The body's drawn that same (dx, dy) ahead of the camera
 * (level_body_set), so the two are off by nothing, whatever the rounding
 */
void landing_behind(const landing *l, int yaw, int *dx, int *dy);

// How bright your body's drawn, 0 to 256: out of nothing as it appears, then full
int landing_glow(const landing *l);

// Your eye's height above your feet now (world units: the walker's eye, walker.h)
int landing_eye(const landing *l);

// What your body's doing (body.h's modes): stood (BODY_MOVING), pulled, then kneeling
int landing_body_mode(const landing *l);

// Looking down (at the knee you're on): the head's dip, as looking down on foot does
bool landing_looks_down(const landing *l);

#endif
