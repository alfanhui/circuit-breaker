#include "landing.h"
#include "body.h"	// the body's modes
#include "walker.h" // walker_sin, walker_cos, WALKER_EYE
#include "../utils/fastmath.h" // ASR: a signed shift (a plain one is a libgcc call on the SH-2)

void landing_start(landing *l)
{
	l->phase = LANDING_APPEAR;
	l->fields = 0;
}

void landing_step(landing *l)
{
	static const unsigned char lasts[LANDING_DONE] = {LANDING_APPEAR_FIELDS, LANDING_PULL_FIELDS, LANDING_KNEEL_FIELDS};

	if (l->phase == LANDING_DONE)
		return;
	if (++l->fields >= lasts[l->phase])
	{
		l->phase = (landing_phase)(l->phase + 1);
		l->fields = 0;
	}
}

void landing_skip(landing *l)
{
	l->phase = LANDING_DONE;
	l->fields = 0;
}

int landing_back(const landing *l)
{
	switch (l->phase)
	{
	case LANDING_APPEAR:
		return LANDING_BACK;
	case LANDING_PULL:
		// BACK x (1 - (f / F)^2): slow to start, then sucked in. The shift's 2 x the pull's
		return LANDING_BACK - ((LANDING_BACK * l->fields * l->fields) >> (2 * LANDING_PULL_SHIFT));
	default:
		return 0;
	}
}

bool landing_inside(const landing *l)
{
	return landing_back(l) < LANDING_INSIDE;
}

void landing_behind(const landing *l, int yaw, int *dx, int *dy)
{
	// The way you face, x1024 (walker.h: yaw 0 faces north, -y; turning right goes east, -x), times
	// the distance: rounded to whole units here, once, for both the camera and the body
	const int back = landing_back(l);

	*dx = ASR(-walker_sin(yaw) * back, 10);
	*dy = ASR(-walker_cos(yaw) * back, 10);
}

int landing_glow(const landing *l)
{
	// Up over the first half of appearing (20 fields): x 256 / 20 is x 13 (to 260, held at 256)
	if (l->phase == LANDING_APPEAR)
	{
		const int glow = l->fields * 13;

		return glow > 256 ? 256 : glow;
	}
	return 256;
}

int landing_eye(const landing *l)
{
	const int fall = WALKER_EYE - LANDING_KNEEL_EYE;

	if (l->phase != LANDING_KNEEL)
		return WALKER_EYE;
	if (l->fields >= LANDING_DROP_FIELDS)
		return LANDING_KNEEL_EYE;
	// Down as a fall: fall x (f / F)^2, so it lands hard
	return WALKER_EYE - ((fall * l->fields * l->fields) >> (2 * LANDING_DROP_SHIFT));
}

int landing_body_mode(const landing *l)
{
	switch (l->phase)
	{
	case LANDING_PULL:
		return BODY_PULLED;
	case LANDING_KNEEL:
		return BODY_KNEEL;
	default:
		return BODY_MOVING;
	}
}

bool landing_looks_down(const landing *l)
{
	return l->phase == LANDING_KNEEL;
}
