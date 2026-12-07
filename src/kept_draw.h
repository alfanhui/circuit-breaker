#ifndef __KEPT_DRAW_H__
#define __KEPT_DRAW_H__

#include <stdbool.h>
#include "game/kept.h"

/*
 * Backup RAM's kept state on the screen (game/kept.h): Zhou Xuefeng performing his forms (his model
 * and its animation, cd/ZHOU.JOM, made by tools/make_zhou.py) and the rain. The dark floor with his
 * light's pool on it is VDP2's (main.c, draw_kept). Everything here is taken when you go in and given
 * back when you leave: the model (~210 KB, read from the CD) and the rain's mesh, from jo_malloc,
 * where the city was (input.c frees the city first).
 *
 *     kept_draw_take();                 // going in: false if it couldn't (no room, no file)
 *     kept_draw(&k, &rain, fields, yaw); // each frame, in the world's matrix (view_push_world_matrix)
 *
 * light_yaw: KEPT_MOOD_LIGHT for his own light (high, behind him: his front in shadow), or the way
 * you face (ANGLE) for a light from behind you onto whatever you look at (to see what he's doing)
 *     kept_draw_release();              // leaving
 */
bool kept_draw_take(void);
#define KEPT_MOOD_LIGHT (-1)
void kept_draw(const kept *k, const kept_rain *rain, int fields, int light_yaw);
void kept_draw_release(void);

#endif
