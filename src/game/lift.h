#ifndef __LIFT_H__
#define __LIFT_H__

#include <stdbool.h>

/*
 * A hub's lift (docs/WORK_RAM.md, "Hubs and lifts"): the way out of the city to the area the hub
 * belongs to. The first one: the CD block's, up to the disc in the sky over its hub (game/city.h).
 *
 * There's no button for it (the pad has none left: walker.h). You stand on its pad, and after a
 * moment it goes: long enough that walking across the pad doesn't take you. It carries you up,
 * easing away and easing in, and waits at the top: you step off it into the area up there (the CD
 * block's room, game/cd_room.h), and it stays until it's sent down (lift_send_down: the room's
 * "A: down"). Until 2026-11-25 it held 4 s and came back by itself, the area not built. Back down,
 * it won't go again until you've stepped off the pad: or you'd never get off it.
 *
 * Sent down, it doesn't go at once: the city below isn't in memory while you're up there (input.c
 * frees it, and loads it again when you send the lift down). It's called (LIFT_CALLED), you're held
 * on its pad at the top, and it sets off only once it's told the city's loaded (lift_loaded): you
 * never ride down into a city that isn't there (the user, 2026-11-25).
 *
 * Only the lift's own state and height: input.c holds the walker on the pad while it carries.
 * Pure C: unit-tested on the PC (tests/test_lift.c). No division: the ride's ease is a table-free
 * smoothstep on a power of two of frames
 */

#define LIFT_WAITING 0 // nobody on its pad
#define LIFT_ARMING 1  // someone's stood on the pad: about to go
#define LIFT_UP 2	   // carrying you up
#define LIFT_HELD 3	   // at the top, waiting: you're off it, up there
#define LIFT_DOWN 4	   // carrying you back
#define LIFT_ARRIVED 5 // down again: waits for you to step off
#define LIFT_CALLED 6  // sent down, at the top: you're held on it till what's below is loaded

#define LIFT_ARM_FRAMES 45	  // stood on the pad this long (0.75 s) and it goes
#define LIFT_RIDE_SHIFT 9	  // a ride is 512 frames (8.5 s): 5250 up, ~10 a frame, 15 at its fastest
#define LIFT_RIDE_FRAMES (1 << LIFT_RIDE_SHIFT)

typedef struct
{
	unsigned char state;
	unsigned short frames; // into the state
	short low, high;	   // the pad's height at the bottom and the top
} lift;

void lift_init(lift *l, int low, int high);

// One frame. on_pad: you're stood on the pad (only matters while it's not carrying you)
void lift_update(lift *l, bool on_pad);

// The pad's height now
int lift_height(const lift *l);

// At the top: called back down (it takes whoever's on its pad: input.c keeps you on it), to go once
// what's below is loaded (lift_loaded). Nothing, anywhere else (a second call included)
void lift_send_down(lift *l);

// What's below is loaded: a called lift sets off down. Nothing, anywhere else
void lift_loaded(lift *l);

// Whether it has you: going up, called, or coming down. You're kept on the pad. Held at the top
// you're free
bool lift_carries(const lift *l);

#endif
