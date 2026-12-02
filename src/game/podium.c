#include "podium.h"

/*
 * The hands on their springs (podium.h). Each part of each hand, each frame: the spring pulls the
 * offset back to 0 by an eighth of it, and a quarter of the speed is lost (a half, up and down).
 * Damped hard: a nudge gives, comes back past its rest a fifth as far, and settles
 * (tests/test_podium.c). Shifts, no division; the shift of a negative number is ASR's (a libgcc
 * call compiled for size otherwise)
 */
#include "../utils/fastmath.h"

void podium_init(podium *p)
{
	for (int h = 0; h < 2; ++h)
		for (int a = 0; a < 3; ++a)
			p->off[h][a] = p->vel[h][a] = 0;
	p->phase = 0;
}

void podium_step(podium *p, int left_x, int left_y, bool push)
{
	// The presses: the left hand the way the d-pad went (x right, y away), the right hand down
	p->vel[0][0] = (short)(p->vel[0][0] + left_x * PODIUM_NUDGE);
	p->vel[0][1] = (short)(p->vel[0][1] + left_y * PODIUM_NUDGE);
	if (push)
		p->vel[1][2] = (short)(p->vel[1][2] - PODIUM_PUSH);
	for (int h = 0; h < 2; ++h)
		for (int a = 0; a < 3; ++a)
		{
			// (up and down damped harder still: a press lands and settles, where a lighter spring threw
			// the hand back up further than it had gone down, and it read as lifting: tests/test_podium.c)
			p->vel[h][a] = (short)(p->vel[h][a] - ASR(p->off[h][a], 3) - (a == 2 ? ASR(p->vel[h][a], 1) : ASR(p->vel[h][a], 2)));
			p->off[h][a] = (short)(p->off[h][a] + p->vel[h][a]);
		}
	p->phase++;
}

void podium_hands(const podium *p, body_point hands[2])
{
	// Breathing: both hands rise and fall a quarter of a unit (0 to 3 sixteenths) and back, every
	// 256 frames (~4 s): a triangle from the phase
	const int t = p->phase & 255, breath = (t < 128 ? t : 255 - t) >> 5;

	for (int h = 0; h < 2; ++h)
	{
		const int side = h == 0 ? -1 : 1;

		// (the offsets from 256ths to the body's 16ths)
		hands[h].x = (short)(side * PODIUM_HAND_X * BODY_SUB + ASR(p->off[h][0], 4));
		hands[h].y = (short)(PODIUM_HAND_AHEAD * BODY_SUB + ASR(p->off[h][1], 4));
		hands[h].z = (short)(PODIUM_HAND_UP * BODY_SUB + ASR(p->off[h][2], 4) + breath);
	}
}
