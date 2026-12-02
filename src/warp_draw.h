#ifndef __WARP_DRAW_H__
#define __WARP_DRAW_H__

#include <stdbool.h>
#include "game/warp.h"

/*
 * The data bus's ride on the screen (game/warp.h): its streaks as lines, one mesh, in the camera's
 * own space (no camera matrix: jo starts each frame with none, so +z is straight ahead and SGL's
 * perspective makes the rays). main.c draws it instead of the world while you're on the bus.
 *
 *     warp_draw_take();     // when a ride starts: the mesh's arrays (from jo_malloc)
 *     warp_draw(&w);        // each frame of it
 *     warp_draw_release();  // when it's over
 */
bool warp_draw_take(void);
void warp_draw(const warp *w);
void warp_draw_release(void);

#endif
