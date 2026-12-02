#ifndef __DRONE_DRAW_H__
#define __DRONE_DRAW_H__

#include "game/drone.h"

// Builds the watchdog's model (a timer), once, at start-up
void drone_draw_init(void);

// Before the city's drawn, each frame on foot in the city: the roofs the nearest drone's scan line
// lights (of `count`), for level.c. Only the nearest's: each costs a walk over the boxes
void drone_draw_prepare(const drone *drones, int count, const drone_box *boxes, int box_count);

/*
 * A frame's drones, in the world's matrix, on foot in the city, between slave_draw_begin and
 * slave_draw_end (slave_draw.h):
 *     drone_draw_begin();
 *     drone_draw(&d, frame);   // each: its model picked out if in view, its beam drawn (level_beam_draw)
 *     drone_draw_models();     // the models picked out, handed to the slave SH-2 in one job
 * frame: counts up, for the hover, the dashes and the ring's tick
 */
void drone_draw_begin(void);
void drone_draw(const drone *d, unsigned int frame);
void drone_draw_models(void);

#endif
