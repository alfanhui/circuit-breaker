#ifndef __KEPT_DRAW_H__
#define __KEPT_DRAW_H__

#include <stdbool.h>
#include "game/kept.h"

/*
 * Backup RAM's kept state on the screen (game/kept.h): Zhou Xuefeng performing his forms (his model
 * and its animation, cd/ZHOU.JOM, made by tools/make_zhou.py), the dark floor with his light's pool
 * on it, and the rain. Everything in it is taken when you go in and given back when you leave: the
 * model (~210 KB, read from the CD) and the floor's and the rain's meshes, from jo_malloc, where the
 * city was (input.c frees the city first).
 *
 *     kept_draw_take();                 // going in: false if it couldn't (no room, no file)
 *     kept_draw(&k, &rain, fields);     // each frame, in the world's matrix (view_push_world_matrix)
 *     kept_draw_release();              // leaving
 */
bool kept_draw_take(const kept *k);
void kept_draw(const kept *k, const kept_rain *rain, int fields);
void kept_draw_release(void);

#endif
