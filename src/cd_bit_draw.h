#ifndef __CD_BIT_DRAW_H__
#define __CD_BIT_DRAW_H__

#include "game/cd_bit.h"

// Builds bit's model, once, at start-up (its corners and faces; the corners move each frame)
void cd_bit_draw_init(void);

/*
 * Bit (game/cd_bit.h), in the CD block room, in the world's matrix: its body morphed to its shape,
 * turning, bobbing, by your view (after level_view_begin: it's placed by this frame's camera).
 * Nothing while it's off
 */
void cd_bit_draw(const cd_bit *b);

#endif
