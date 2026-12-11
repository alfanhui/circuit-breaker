#include "figure.h"
#include "walker.h"			   // walker_sin, walker_cos: x1024 (the head's turn and nod)
#include "../utils/fastmath.h" // ASR: shifts without libgcc's slow routines

#define U BOXMAN_SUB

typedef boxman_point vec;

/*
 * The rings round his bones, in order: the spine's (7: the crotch up to the neck), then each side's
 * arm (4: inside the shoulder, the elbow, the wrist, the knuckles), leg (3: inside the hip, the
 * knee, the ankle) and shoe (2: the heel, the toe). Each ring's half width (across: x when he
 * stands) and half depth (front to back), x BOXMAN_SUB, a man's: a jacket on him. Each build
 * scales them its own way (figure_builds)
 */
#define SPINE_RINGS 7
#define SIDE_RINGS 9
#define ARM 0
#define LEG 4
#define SHOE 7
#define TABLE_RINGS (SPINE_RINGS + SIDE_RINGS)
static const unsigned char ring_w[TABLE_RINGS] = {
	104, 124, 108, 126, 140, 46, 40, // crotch, hips, waist, chest, shoulders, collar, neck
	42, 32, 20, 12,					 // the arm's: the shoulder, the elbow, the wrist, the knuckles (the hand edge on)
	54, 36, 24,						 // the leg's: the hip, the knee, the ankle
	32, 30,							 // the shoe's: the heel, the toe
};
static const unsigned char ring_d[TABLE_RINGS] = {70, 78, 72, 84, 62, 46, 44, 44, 32, 24, 28, 56, 38, 26, 24, 14};

// The spine's rings: from the pelvis up the torso, or from the neck up the head (x BOXMAN_SUB), and
// forward
static const signed short spine_along[SPINE_RINGS] = {-40, 48, 160, 256, 344, 0, 28};
static const signed char spine_forward[SPINE_RINGS] = {0, 0, 3, 10, 0, 0, 0};

// Corners round a ring (x1024): from his right, counter-clockwise looking down its axis
static const signed short ring_cos[6] = {1024, 512, -512, -1024, -512, 512};
static const signed short ring_sin[6] = {0, 887, 887, 0, -887, -887};

/*
 * The head's rings (figure.h): how far up the head from the neck, his right side's corner (x, y:
 * across and forward), the front right's, the front's middle's y, the back right's, the back's
 * middle's y (x BOXMAN_SUB). A man's head in profile: the chin out under the mouth, the face
 * nearly flat down the front, the brow, the crown sloping back to the top, the back of the skull
 * deepest at the brow; ~11 from the chin to the top, 7 across. The front's two faces (each row a
 * half of his face's picture) broad, ~4/5 of the head across, the cheeks the turn to its sides: as
 * VF's and Shenmue's heads, a face to be read from across the screen (at 2/3 of it, the user,
 * 2026-12-11: "The faces textures are too small for the heads")
 */
typedef struct
{
	short along;
	signed char side_x, side_y, front_x, front_y, centre_y, back_x, back_y, back_centre;
} head_ring;
static const head_ring head_rings[FIGURE_HEAD_RINGS] = {
	{56, 40, 4, 30, 47, 56, 34, -34, -42},	 // the chin (the jaw's line under it)
	{92, 48, 8, 39, 56, 66, 38, -42, -52},	 // the mouth
	{122, 54, 6, 44, 58, 68, 42, -50, -60},	 // the nose's foot, the cheekbones
	{166, 56, 4, 46, 58, 66, 44, -54, -64},	 // the brow
	{204, 52, -4, 41, 38, 44, 40, -48, -58}, // the crown (narrower, a bald head came to a point)
};
#define TOP_ALONG 222
#define TOP_Y (-8)
// The nose (in the head's own coordinates, as the rings'): its tip, its nostrils (the right's)
#define NOSE_TIP_Y 84
#define NOSE_TIP_ALONG 126
#define NOSTRIL_X 14
#define NOSTRIL_Y 66
#define NOSTRIL_ALONG 120

/*
 * Jamie's spikes: each on three corners of his crown (its ring's, or its top), its tip (across,
 * forward, up the head: x BOXMAN_SUB). Two up and forward over his brow, one out each side, two
 * back
 */
#define SPIKES 6
static const unsigned char spike_base[SPIKES][3] = {{1, 2, 8}, {2, 3, 8}, {0, 1, 8}, {3, 4, 8}, {5, 6, 8}, {6, 7, 8}};
static const signed short spike_tip[SPIKES][3] = {
	{24, 96, 244}, {-24, 96, 244}, {82, 18, 254}, {-82, 18, 254}, {-40, -92, 248}, {40, -92, 248}};

// A man's: the box man's size and shape (the tests', and anyone without a look of their own)
const figure_build figure_plain = {1024, 1024, 1024, 1024, 1024, 1024, 1024, 0, 0, 0, 0, 0, FIGURE_STYLE_NONE,
								   {0x00, 0x60, 0x60, 0xF9, 0x0F}};

/*
 * Each look's (fight.h's FIGHT_LOOK_...): their own height, frame and head (our own people: none
 * of them anyone's from another game)
 */
const figure_build figure_builds[FIGHT_LOOKS] = {
	// Jamie: lean, a sharp chin; bleached spikes, hair down to his nape
	{1000, 980, 960, 920, 960, 950, 980, -2, 3, 0, 0, 4, FIGURE_STYLE_SPIKES, {0x00, 0x60, 0x60, 0xF9, 0x0F}},
	// Shaz: smaller, narrow in the waist; a fine jaw and nose; her hair pulled back, tied
	{950, 880, 960, 840, 1020, 880, 980, -6, -2, -6, -4, 6, FIGURE_STYLE_PONYTAIL, {0x00, 0x60, 0x60, 0xF9, 0x0F}},
	// Kieran: a boxer's shoulders and arms, a heavy brow, his nose flattened; cropped to the scalp
	{1010, 1080, 1060, 960, 980, 1080, 1020, 4, 2, -3, 5, 0, FIGURE_STYLE_NONE, {0x00, 0x60, 0x60, 0xF9, 0x0F}},
	// Terry: a drinker's belly, a soft chin, a big nose; his hair gone at the temples and the front
	{990, 1020, 1080, 1180, 1060, 1000, 960, 4, -3, 5, 0, 2, FIGURE_STYLE_NONE, {0x00, 0x60, 0x60, 0xF0, 0x0C}},
	// Dunc: big all over; his head shaved, a beard along his jaw
	{1080, 1150, 1140, 1100, 1060, 1140, 1060, 6, 4, 2, 6, 0, FIGURE_STYLE_NONE, {0x09, 0x09, 0x00, 0x00, 0x00}},
	// Zhou: straight, lean; his hair short, swept back
	{1000, 1000, 1000, 940, 960, 980, 1000, -2, 2, 0, 2, 2, FIGURE_STYLE_NONE, {0x00, 0x60, 0x60, 0xF9, 0x0F}},
};

static vec at(int x, int y, int z)
{
	vec p = {x, y, z};
	return p;
}

static vec plus(vec a, vec b)
{
	return at(a.x + b.x, a.y + b.y, a.z + b.z);
}

// a x k / 1024 (a a direction x1024, k a length: the length along it)
static vec times(vec a, int k)
{
	return at(ASR(a.x * k, 10), ASR(a.y * k, 10), ASR(a.z * k, 10));
}

static int dot(vec a, vec b)
{
	return ASR(a.x * b.x + a.y * b.y + a.z * b.z, 10);
}

static vec cross(vec a, vec b)
{
	return at(ASR(a.y * b.z - a.z * b.y, 10), ASR(a.z * b.x - a.x * b.z, 10), ASR(a.x * b.y - a.y * b.x, 10));
}

static unsigned int isqrt(unsigned int n)
{
	unsigned int root = 0, bit = 1u << 30;

	while (bit > n)
		bit >>= 2;
	while (bit != 0)
	{
		if (n >= root + bit)
		{
			n -= root + bit;
			root = (root >> 1) + bit;
		}
		else
			root >>= 1;
		bit >>= 2;
	}
	return root;
}

// a's direction (x1024), or 0 if a's too short to have one
static vec unit(vec a)
{
	int m;

	while (a.x > 16383 || a.x < -16383 || a.y > 16383 || a.y < -16383 || a.z > 16383 || a.z < -16383)
		a = at(ASR(a.x, 1), ASR(a.y, 1), ASR(a.z, 1));
	m = (int)isqrt((unsigned int)(a.x * a.x + a.y * a.y + a.z * a.z));
	return m < 8 ? at(0, 0, 0) : at(a.x * 1024 / m, a.y * 1024 / m, a.z * 1024 / m);
}

static vec towards(vec from, vec to)
{
	return unit(at(to.x - from.x, to.y - from.y, to.z - from.z));
}

// r square to axis a (both x1024): a ring's depth. Or, r nearly along a, alt's (or x's, or y's)
static vec square_to(vec r, vec alt, vec a)
{
	const vec tries[4] = {r, alt, {1024, 0, 0}, {0, 1024, 0}};

	for (int t = 0;; ++t)
	{
		const int k = dot(tries[t], a);
		const vec d = at(tries[t].x - ASR(a.x * k, 10), tries[t].y - ASR(a.y * k, 10), tries[t].z - ASR(a.z * k, 10));

		if (t == 3 || d.x * d.x + d.y * d.y + d.z * d.z >= 256 * 256)
			return unit(d);
	}
}

// Where two bones meet: the ring halfway round the bend between them
static vec bend(vec a, vec b)
{
	const vec h = unit(plus(a, b));

	return h.x == 0 && h.y == 0 && h.z == 0 ? b : h;
}

typedef struct
{
	vec *out, *centres;
	int ring;
	short half_w[TABLE_RINGS], half_d[TABLE_RINGS]; // the build's
} rings;

// A ring of 6 corners round c, square to axis a, its depth along d: its width along d x a
static void ring(rings *r, vec c, vec a, vec d)
{
	const vec w = cross(d, a);
	const int i = r->ring >= SPINE_RINGS ? SPINE_RINGS + (r->ring - SPINE_RINGS) % SIDE_RINGS : r->ring;

	for (int k = 0; k < 6; ++k)
	{
		const int across = ASR(r->half_w[i] * ring_cos[k], 10), deep = ASR(r->half_d[i] * ring_sin[k], 10);

		r->out[6 * r->ring + k] = at(c.x + ASR(across * w.x + deep * d.x, 10), c.y + ASR(across * w.y + deep * d.y, 10),
									 c.z + ASR(across * w.z + deep * d.z, 10));
	}
	if (r->centres != 0)
		r->centres[r->ring] = c;
	++r->ring;
}

// How the build widens (x1024) each ring of the table: across, and front to back
static void build_rings(rings *r, const figure_build *b)
{
	for (int i = 0; i < TABLE_RINGS; ++i)
	{
		int sw = 1024, sd = 1024;

		if (i <= 1)
			sw = sd = b->hips;
		else if (i == 2)
			sw = sd = b->waist;
		else if (i == 3)
			sw = sd = b->chest;
		else if (i == 4)
			sw = b->shoulders, sd = b->chest;
		else if (i < SPINE_RINGS)
			sw = sd = (b->shoulders + 1024) / 2; // (the neck: thicker on a big man)
		else if (i < SPINE_RINGS + LEG)
			sw = sd = i == SPINE_RINGS + ARM + 3 ? (b->arms + 1024) / 2 : b->arms;
		else if (i < SPINE_RINGS + SHOE)
			sw = sd = b->legs;
		r->half_w[i] = (short)(ring_w[i] * sw >> 10);
		r->half_d[i] = (short)(ring_d[i] * sd >> 10);
	}
}

// The head's own way: its middle at the neck, its right, forward and up (x1024)
typedef struct
{
	vec o, w, d, a;
} frame;

static vec in_frame(const frame *f, int x, int y, int along)
{
	return at(f->o.x + ASR(x * f->w.x + y * f->d.x + along * f->a.x, 10),
			  f->o.y + ASR(x * f->w.y + y * f->d.y + along * f->a.y, 10),
			  f->o.z + ASR(x * f->w.z + y * f->d.z + along * f->a.z, 10));
}

// Turned about its up (ANGLE, + to his left), then nodded about its right (+ his chin down)
static void turn_frame(frame *f, int turn, int nod)
{
	if (nod != 0)
	{
		const int s = walker_sin(nod), c = walker_cos(nod);
		const vec a = f->a, d = f->d;

		f->a = at(ASR(a.x * c + d.x * s, 10), ASR(a.y * c + d.y * s, 10), ASR(a.z * c + d.z * s, 10));
		f->d = at(ASR(d.x * c - a.x * s, 10), ASR(d.y * c - a.y * s, 10), ASR(d.z * c - a.z * s, 10));
	}
	if (turn != 0)
	{
		const int s = walker_sin(turn), c = walker_cos(turn);
		const vec w = f->w, d = f->d;

		f->d = at(ASR(d.x * c - w.x * s, 10), ASR(d.y * c - w.y * s, 10), ASR(d.z * c - w.z * s, 10));
		f->w = at(ASR(w.x * c + d.x * s, 10), ASR(w.y * c + d.y * s, 10), ASR(w.z * c + d.z * s, 10));
	}
}

// A head ring's corner k (x, y in the head's way) for a build: its jaw, chin and brow, its hair
static void head_corner(const figure_build *b, int h, int k, int *x, int *y)
{
	const head_ring *r = &head_rings[h];
	int sx = r->side_x, sy = r->side_y, fx = r->front_x, fy = r->front_y, cy = r->centre_y;
	int bx = r->back_x, by = r->back_y, bc = r->back_centre;

	if (h <= 1)
	{
		sx += b->jaw;
		fx += b->jaw / 2;
	}
	if (h == 0)
	{
		fy += b->chin / 2;
		cy += b->chin;
	}
	if (h == 3)
	{
		fy += b->brow / 2;
		cy += b->brow;
	}
	if (h >= 3)
	{
		// The hair over the back and sides of the brow, and all round the crown (a quiff, a fringe)
		const int depth = h == 3 ? b->hair_depth / 2 : b->hair_depth;

		sx += depth;
		bx += depth;
		by -= depth;
		bc -= depth;
		if (h == 4)
		{
			fy += depth / 2;
			cy += depth / 2;
		}
	}
	switch (k)
	{
	case 0:
		*x = sx, *y = sy;
		break;
	case 1:
		*x = fx, *y = fy;
		break;
	case 2:
		*x = 0, *y = cy;
		break;
	case 3:
		*x = -fx, *y = fy;
		break;
	case 4:
		*x = -sx, *y = sy;
		break;
	case 5:
		*x = -bx, *y = by;
		break;
	case 6:
		*x = 0, *y = bc;
		break;
	default:
		*x = bx, *y = by;
		break;
	}
}

// A ring of 3 corners round c, square to axis a, its depth along d (the ponytail's)
static void ring3(vec *out, vec c, vec a, vec d, int radius)
{
	const vec w = cross(d, a);

	for (int k = 0; k < 3; ++k)
	{
		const int across = ASR(radius * ring_cos[2 * k], 10), deep = ASR(radius * ring_sin[2 * k], 10);

		out[k] = at(c.x + ASR(across * w.x + deep * d.x, 10), c.y + ASR(across * w.y + deep * d.y, 10),
					c.z + ASR(across * w.z + deep * d.z, 10));
	}
}

void figure_points(const boxman *b, const figure_build *build, boxman_point *out, boxman_point *centres)
{
	boxman_point j[BOXMAN_JOINTS];
	rings r;

	r.out = out;
	r.centres = centres;
	r.ring = 0;
	build_rings(&r, build);
	boxman_joints(b, j);
	{
		// The torso's axis and the head's: both upright and square to his shoulders (x stays 0 as
		// he leans and lies), their depths forward of them
		const vec torso = towards(j[BOXMAN_PELVIS], j[BOXMAN_NECK]), head = towards(j[BOXMAN_NECK], j[BOXMAN_CROWN]);
		const vec neck = bend(torso, head);
		const vec back = at(0, -torso.z, torso.y); // (behind him: his limbs' depth, but for the shoes)
		frame f;

		for (int i = 0; i < SPINE_RINGS; ++i)
		{
			const vec a = i < 5 ? torso : i == 5 ? neck : head;
			vec d = at(0, a.z, -a.y);

			if (i == SPINE_RINGS - 1)
			{
				// The neck turned half the way the head is
				frame n = {{0, 0, 0}, cross(d, a), d, a};

				turn_frame(&n, b->now.head_turn / 2, 0);
				d = n.d;
			}
			ring(&r, plus(plus(j[i < 5 ? BOXMAN_PELVIS : BOXMAN_NECK], times(a, spine_along[i])), times(d, spine_forward[i])),
				 a, d);
		}
		for (int side = 0; side < 2; ++side)
		{
			const int k = side * BOXMAN_SIDE, inward = side ? -U : U, sign = side ? 1 : -1;
			const vec upper = towards(j[BOXMAN_SHOULDER + k], j[BOXMAN_ELBOW + k]);
			const vec fore = towards(j[BOXMAN_ELBOW + k], j[BOXMAN_HAND + k]);
			const vec thigh = towards(j[BOXMAN_HIP + k], j[BOXMAN_KNEE + k]);
			const vec shin = towards(j[BOXMAN_KNEE + k], j[BOXMAN_ANKLE + k]);
			const vec foot = towards(j[BOXMAN_ANKLE + k], j[BOXMAN_TOE + k]);
			// (broad shoulders and hips: the arm's top and the leg's out as far as they are)
			const int shoulder_out = sign * (build->shoulders - 1024) * (BOXMAN_SHOULDERS * U) / 1024;
			const int hip_out = sign * (build->hips - 1024) * (BOXMAN_HIPS * U) / 1024;
			vec a, d;

			// The arm: its top inside the shoulder, each ring's depth the last's turned square to
			// its own axis (no twist down the arm)
			d = square_to(back, torso, upper);
			ring(&r, plus(j[BOXMAN_SHOULDER + k], at(inward * 7 / 2 + shoulder_out, 0, 0)), upper, d);
			a = bend(upper, fore);
			d = square_to(d, back, a);
			ring(&r, j[BOXMAN_ELBOW + k], a, d);
			d = square_to(d, back, fore);
			ring(&r, plus(j[BOXMAN_HAND + k], times(fore, -U)), fore, d);
			ring(&r, plus(j[BOXMAN_HAND + k], times(fore, 9 * U / 2)), fore, d);
			// The leg: its top up inside the hips
			d = square_to(back, torso, thigh);
			ring(&r, plus(plus(j[BOXMAN_HIP + k], at(inward + hip_out, 0, 0)), times(torso, 2 * U)), thigh, d);
			a = bend(thigh, shin);
			d = square_to(d, back, a);
			ring(&r, j[BOXMAN_KNEE + k], a, d);
			d = square_to(d, back, shin);
			ring(&r, j[BOXMAN_ANKLE + k], shin, d);
			// The shoe, heel to toe: its depth down the shin (its sole flat on the ground, 3 under
			// the ankle)
			d = square_to(shin, back, foot);
			ring(&r, plus(plus(j[BOXMAN_ANKLE + k], times(foot, -2 * U)), times(d, 27)), foot, d);
			ring(&r, plus(plus(j[BOXMAN_TOE + k], times(foot, U)), times(d, 20)), foot, d);
		}
		// The head: its rings of 8 round its own way (turned and nodded on his neck), its top, its nose
		f.o = j[BOXMAN_NECK];
		f.a = head;
		f.d = at(0, head.z, -head.y);
		f.w = cross(f.d, f.a);
		turn_frame(&f, b->now.head_turn, b->now.head_nod);
		for (int h = 0; h < FIGURE_HEAD_RINGS; ++h)
		{
			int x, y, front = 0, rear = 0;

			for (int k = 0; k < 8; ++k)
			{
				head_corner(build, h, k, &x, &y);
				out[FIGURE_HEAD_FIRST + 8 * h + k] = in_frame(&f, x, y, head_rings[h].along);
				front = k == 2 ? y : front;
				rear = k == 6 ? y : rear;
			}
			if (centres != 0)
				centres[FIGURE_HEX_RINGS + h] = in_frame(&f, 0, (front + rear) / 2, head_rings[h].along);
		}
		out[FIGURE_TOP] = in_frame(&f, 0, TOP_Y - build->hair_depth / 2, TOP_ALONG + build->hair_depth);
		out[FIGURE_NOSE] = in_frame(&f, 0, NOSE_TIP_Y + build->nose, NOSE_TIP_ALONG - build->nose / 2);
		out[FIGURE_NOSE + 1] = in_frame(&f, NOSTRIL_X, NOSTRIL_Y, NOSTRIL_ALONG);
		out[FIGURE_NOSE + 2] = in_frame(&f, -NOSTRIL_X, NOSTRIL_Y, NOSTRIL_ALONG);
		// The hair's style
		if (build->style == FIGURE_STYLE_SPIKES)
			for (int s = 0; s < SPIKES; ++s)
				out[FIGURE_POINTS + s] =
					in_frame(&f, spike_tip[s][0], spike_tip[s][1], spike_tip[s][2] + build->hair_depth);
		else if (build->style == FIGURE_STYLE_PONYTAIL)
		{
			// Tied at the back of her head between the brow and the crown; hanging down and back,
			// swinging (the pose's sway: its end this far to her right)
			int x, y;
			vec c, hang, d;

			head_corner(build, 3, 6, &x, &y);
			c = in_frame(&f, 0, y - 4, 190);
			hang = unit(at(b->now.sway * 4, -380, -940));
			d = square_to(f.d, at(1024, 0, 0), hang);
			ring3(&out[FIGURE_POINTS], c, hang, d, 12);
			c = plus(c, times(hang, 46));
			hang = unit(at(b->now.sway * 10, -150, -1000));
			d = square_to(d, at(1024, 0, 0), hang);
			ring3(&out[FIGURE_POINTS + 3], c, hang, d, 9);
			c = plus(c, times(hang, 44));
			ring3(&out[FIGURE_POINTS + 6], c, hang, d, 5);
		}
	}
}

// --- The faces

// Worked out going in, never a frame's work: compiled for size (the program is near its limit)
#ifdef __GNUC__ // (GCC's: the PC tests' MSVC doesn't know it)
#pragma GCC push_options
#pragma GCC optimize("Os")
#endif

/*
 * The light he's lit by: from above, a little in front of him and to his right (x1024). A face's
 * light its own side's: 168, and up to 96 more or less as it faces the light or away
 */
static const vec light = {176, 296, 964};

static int lit(vec n)
{
	const int shade = 168 + ASR(96 * dot(n, light), 10);

	return shade < 90 ? 90 : shade > 255 ? 255 : shade;
}

// The way a face faces him standing, x1024 (across its diagonals: a face between two rings of
// different shapes is a little twisted, and a corner's own would lean one way)
static vec facing(const figure_face *f, const boxman_point *points)
{
	const vec p0 = points[f->corner[0]], p1 = points[f->corner[1]], p2 = points[f->corner[2]], p3 = points[f->corner[3]];
	const vec e1 = at(p3.x - p1.x, p3.y - p1.y, p3.z - p1.z), e2 = at(p2.x - p0.x, p2.y - p0.y, p2.z - p0.z);

	return unit(at(e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x));
}

static figure_face *face(figure_face *f, int a, int b, int c, int d, int part, int ring_a, int ring_b)
{
	f->corner[0] = (unsigned char)a;
	f->corner[1] = (unsigned char)b;
	f->corner[2] = (unsigned char)c;
	f->corner[3] = (unsigned char)d;
	f->part = (unsigned char)part;
	f->tex = FIGURE_TEX_NONE;
	f->ring_a = (unsigned char)ring_a;
	f->ring_b = (unsigned char)ring_b;
	f->head = FIGURE_NOT_HEAD;
	return f + 1;
}

/*
 * A tube's faces: round each pair of its rings (first .. first + count - 1, each pair's made of
 * parts[]), and the hexagon closing its first ring (caps & 1) and its last (caps & 2), each in two
 * halves
 */
static figure_face *tube(figure_face *f, int first, int count, const unsigned char *parts, int caps)
{
	const int last = first + count - 1, a0 = 6 * first, l0 = 6 * last;

	for (int s = 0; s < count - 1; ++s)
		for (int k = 0; k < 6; ++k)
		{
			const int a = 6 * (first + s), b = a + 6, k1 = (k + 1) % 6;

			f = face(f, b + k, b + k1, a + k1, a + k, parts[s], first + s, first + s + 1);
		}
	if (caps & 1)
	{
		f = face(f, a0, a0 + 1, a0 + 2, a0 + 3, parts[0], first, first + 1);
		f = face(f, a0 + 3, a0 + 4, a0 + 5, a0, parts[0], first, first + 1);
	}
	if (caps & 2)
	{
		f = face(f, l0 + 3, l0 + 2, l0 + 1, l0, parts[count - 2], last, last - 1);
		f = face(f, l0, l0 + 5, l0 + 4, l0 + 3, parts[count - 2], last, last - 1);
	}
	return f;
}

#define J BOXMAN_PART_JACKET
#define L BOXMAN_PART_LEGS
#define S BOXMAN_PART_SKIN
#define H BOXMAN_PART_HAIR
#define B BOXMAN_PART_BOOTS
static const unsigned char spine_parts[SPINE_RINGS - 1] = {L, J, J, J, J, S};
static const unsigned char arm_parts[3] = {J, J, S};
static const unsigned char leg_parts[2] = {L, L};
static const unsigned char shoe_parts[1] = {B};

#define NECK_RING (SPINE_RINGS - 1)
#define HEAD_RING(h) (FIGURE_HEX_RINGS + (h))
#define HEAD_POINT(h, k) (FIGURE_HEAD_FIRST + 8 * (h) + ((k) & 7))

/*
 * The head (near): from the neck's six corners out under the jaw to the chin's eight (a corner of
 * the neck's under each side of the chin's, the front's and the back's middles between two);
 * round each pair of its rings; its crown in four to its top; the nose's two sides. Each face where
 * it is on the head (head: its row, its side), the front's two each row a half of his face's
 * picture, the ears' on the sides of the row with the eyes
 */
static figure_face *head(figure_face *f)
{
	const int n = 6 * NECK_RING;
	static const unsigned char under[10][4] = {
		// (the chin's corners 0..7, the neck's 10 + 0..5)
		{0, 1, 11, 10},
		{1, 2, 11, 11},
		{2, 12, 11, 11},
		{2, 3, 12, 12},
		{3, 4, 13, 12},
		{4, 5, 14, 13},
		{5, 6, 14, 14},
		{6, 15, 14, 14},
		{6, 7, 15, 15},
		{7, 0, 10, 15},
	};

	for (int i = 0; i < 10; ++i)
	{
		int c[4];

		for (int k = 0; k < 4; ++k)
			c[k] = under[i][k] >= 10 ? n + under[i][k] - 10 : HEAD_POINT(0, under[i][k]);
		f = face(f, c[0], c[1], c[2], c[3], S, NECK_RING, HEAD_RING(0));
	}
	for (int h = 0; h < FIGURE_HEAD_RINGS - 1; ++h)
		for (int k = 0; k < 8; ++k)
		{
			f = face(f, HEAD_POINT(h + 1, k), HEAD_POINT(h + 1, k + 1), HEAD_POINT(h, k + 1), HEAD_POINT(h, k), S,
					 HEAD_RING(h), HEAD_RING(h + 1));
			f[-1].head = (unsigned char)(8 * h + k);
			if (k == 1 || k == 2)
				f[-1].tex = (unsigned char)FIGURE_TEX_FACE_AT(h, k - 1);
			else if (h == 2 && k == 7)
				f[-1].tex = FIGURE_TEX_EAR_R;
			else if (h == 2 && k == 4)
				f[-1].tex = FIGURE_TEX_EAR_L;
		}
	for (int q = 0; q < 4; ++q)
	{
		f = face(f, HEAD_POINT(4, 2 * q + 2), HEAD_POINT(4, 2 * q + 1), HEAD_POINT(4, 2 * q), FIGURE_TOP, S,
				 HEAD_RING(4), HEAD_RING(3));
		f[-1].head = (unsigned char)(8 * 4 + q);
	}
	// The nose: its right side and its left (from its bridge between his eyes)
	f = face(f, HEAD_POINT(3, 2), FIGURE_NOSE, FIGURE_NOSE + 1, FIGURE_NOSE + 1, S, HEAD_RING(2), HEAD_RING(3));
	f = face(f, HEAD_POINT(3, 2), FIGURE_NOSE + 2, FIGURE_NOSE, FIGURE_NOSE, S, HEAD_RING(2), HEAD_RING(3));
	return f;
}

// A face of a hair style's turned to face out of its own middle (its corners' in a group)
static void outward(figure_face *f, const boxman_point *points, vec inside)
{
	const vec n = facing(f, points);
	const vec p0 = points[f->corner[0]], p1 = points[f->corner[1]], p2 = points[f->corner[2]];
	const vec out = at((p0.x + p1.x + p2.x) / 3 - inside.x, (p0.y + p1.y + p2.y) / 3 - inside.y,
					   (p0.z + p1.z + p2.z) / 3 - inside.z);

	if (n.x * out.x + n.y * out.y + n.z * out.z >= 0)
		return;
	if (f->corner[2] == f->corner[3])
	{
		const unsigned char c = f->corner[0];

		f->corner[0] = f->corner[1];
		f->corner[1] = c;
	}
	else
		for (int k = 0; k < 2; ++k)
		{
			const unsigned char c = f->corner[k];

			f->corner[k] = f->corner[3 - k];
			f->corner[3 - k] = c;
		}
}

int figure_style_group(int style, int i)
{
	return style == FIGURE_STYLE_SPIKES ? (i - FIGURE_FACES) / 3 : 0;
}

// A hair style's faces (after the whole's: FIGURE_FACES on), facing out; their count
static int style_faces(int style, figure_face *out, const boxman_point *points)
{
	figure_face *f = out;

	if (style == FIGURE_STYLE_SPIKES)
		for (int s = 0; s < SPIKES; ++s)
		{
			int c[3];
			vec mid = points[FIGURE_POINTS + s];

			for (int k = 0; k < 3; ++k)
			{
				c[k] = spike_base[s][k] == 8 ? FIGURE_TOP : HEAD_POINT(4, spike_base[s][k]);
				mid = plus(mid, points[c[k]]);
			}
			mid = at(mid.x / 4, mid.y / 4, mid.z / 4);
			for (int k = 0; k < 3; ++k)
			{
				f = face(f, c[k], c[(k + 1) % 3], FIGURE_POINTS + s, FIGURE_POINTS + s, H, FIGURE_RINGS, FIGURE_RINGS);
				outward(f - 1, points, mid);
			}
		}
	else if (style == FIGURE_STYLE_PONYTAIL)
	{
		const int p = FIGURE_POINTS;
		vec mid = {0, 0, 0};

		for (int k = 0; k < 9; ++k)
			mid = plus(mid, points[p + k]);
		mid = at(mid.x / 9, mid.y / 9, mid.z / 9);
		for (int s = 0; s < 2; ++s)
			for (int k = 0; k < 3; ++k)
			{
				const int a = p + 3 * s, b = a + 3, k1 = (k + 1) % 3;

				f = face(f, b + k, b + k1, a + k1, a + k, H, FIGURE_RINGS, FIGURE_RINGS);
			}
		f = face(f, p, p + 1, p + 2, p + 2, H, FIGURE_RINGS, FIGURE_RINGS);
		f = face(f, p + 8, p + 7, p + 6, p + 6, H, FIGURE_RINGS, FIGURE_RINGS);
		for (figure_face *g = out; g < f; ++g)
			outward(g, points, mid);
	}
	for (figure_face *g = out; g < f; ++g)
		g->tex = FIGURE_TEX_HAIR;
	return (int)(f - out);
}

/*
 * Each face's light, from the way it faces him standing; and each corner's, the way the faces round
 * it face between them (so where two faces meet their light's the same: the gouraud shading blends
 * it across them, round, without a step at each edge)
 */
static void shade(figure_face *out, int faces, const boxman_point *points, int point_count)
{
	for (int i = 0; i < faces; ++i)
		out[i].shade = (unsigned char)lit(facing(&out[i], points));
	for (int v = 0; v < point_count; ++v)
	{
		vec sum = {0, 0, 0};
		int light_here;

		for (int i = 0; i < faces; ++i)
			if (out[i].corner[0] == v || out[i].corner[1] == v || out[i].corner[2] == v || out[i].corner[3] == v)
				sum = plus(sum, facing(&out[i], points));
		light_here = lit(unit(sum));
		for (int i = 0; i < faces; ++i)
			for (int k = 0; k < 4; ++k)
				if (out[i].corner[k] == v)
					out[i].corner_shade[k] = (unsigned char)light_here;
	}
}

// A far tube (figure_far_faces): three sides round each pair of rings, an end a face (its last
// corner twice: a triangle)
static figure_face *far_tube(figure_face *f, int first, int count, const unsigned char *parts, int caps)
{
	const int last = first + count - 1;

	for (int s = 0; s < count - 1; ++s)
		for (int k = 0; k < 3; ++k)
		{
			const int a = 3 * (first + s), b = a + 3, k1 = (k + 1) % 3;

			f = face(f, b + k, b + k1, a + k1, a + k, parts[s], first + s, first + s + 1);
		}
	if (caps & 1)
		f = face(f, 3 * first, 3 * first + 1, 3 * first + 2, 3 * first + 2, parts[0], first, first + 1);
	if (caps & 2)
		f = face(f, 3 * last + 2, 3 * last + 1, 3 * last, 3 * last, parts[count - 2], last, last - 1);
	return f;
}

/*
 * The jacket's front and back and the jeans' (what's painted on them: york_draw.c gives each
 * person's): the front's middle face of the torso low, in the middle and high, the back's in the
 * middle and high; the front of each thigh and shin (a limb's depth is behind him: its front's
 * face 4)
 */
static void clothes(figure_face *out)
{
	out[6 * 1 + 1].tex = FIGURE_TEX_FRONT_LO;
	out[6 * 2 + 1].tex = FIGURE_TEX_FRONT_MID;
	out[6 * 3 + 1].tex = FIGURE_TEX_FRONT_HI;
	out[6 * 2 + 4].tex = FIGURE_TEX_BACK_MID;
	out[6 * 3 + 4].tex = FIGURE_TEX_BACK_HI;
	for (int side = 0; side < 2; ++side)
	{
		// (the spine's 36 round it and 2 under, then each side's arm 20, leg 12, shoe 10)
		const int leg = 38 + side * 42 + 20;

		out[leg + 4].tex = FIGURE_TEX_JEANS;
		out[leg + 6 + 4].tex = FIGURE_TEX_JEANS;
	}
}

int figure_faces(int style, figure_face *out, boxman_point *points)
{
	figure_face *f = tube(out, 0, SPINE_RINGS, spine_parts, 1);
	figure_build build = figure_plain;
	boxman b;
	int count;

	for (int side = 0; side < 2; ++side)
	{
		const int first = SPINE_RINGS + side * SIDE_RINGS;

		f = tube(f, first + ARM, 4, arm_parts, 2);
		f = tube(f, first + LEG, 3, leg_parts, 0);
		f = tube(f, first + SHOE, 2, shoe_parts, 3);
	}
	f = head(f);
	clothes(out);
	build.style = (unsigned char)style;
	boxman_init(&b);
	figure_points(&b, &build, points, 0);
	count = FIGURE_FACES + style_faces(style, f, points);
	shade(out, count, points, FIGURE_POINTS_FOR(style));
	return count;
}

void figure_far_faces(figure_face *out, boxman_point *points)
{
	figure_face *f = far_tube(out, 0, SPINE_RINGS, spine_parts, 1);
	const int n = 3 * NECK_RING, h0 = 3 * FIGURE_HEX_RINGS;
	boxman b;

	for (int side = 0; side < 2; ++side)
	{
		const int first = SPINE_RINGS + side * SIDE_RINGS;

		f = far_tube(f, first + ARM, 4, arm_parts, 2);
		f = far_tube(f, first + LEG, 3, leg_parts, 0);
		f = far_tube(f, first + SHOE, 2, shoe_parts, 3);
	}
	// The head four sided: from the neck's three corners (his right, the front left, the back
	// left) to the chin's four (his right, the front, his left, the back), up its rings, two faces
	// on top. Each one's head the first of the two near faces it stands for
	f = face(f, h0, h0 + 1, n + 1, n, S, NECK_RING, HEAD_RING(0));
	f = face(f, h0 + 1, h0 + 2, n + 1, n + 1, S, NECK_RING, HEAD_RING(0));
	f = face(f, h0 + 2, h0 + 3, n + 2, n + 1, S, NECK_RING, HEAD_RING(0));
	f = face(f, h0 + 3, h0, n, n + 2, S, NECK_RING, HEAD_RING(0));
	for (int h = 0; h < FIGURE_HEAD_RINGS - 1; ++h)
		for (int k = 0; k < 4; ++k)
		{
			const int a = h0 + 4 * h, c = a + 4, k1 = (k + 1) & 3;

			f = face(f, c + k, c + k1, a + k1, a + k, S, HEAD_RING(h), HEAD_RING(h + 1));
			f[-1].head = (unsigned char)(8 * h + 2 * k);
		}
	{
		const int c = h0 + 16, top = FIGURE_TOP / 2;

		f = face(f, c + 2, c + 1, c, top, S, HEAD_RING(4), HEAD_RING(3));
		f[-1].head = 8 * 4;
		f = face(f, c, c + 3, c + 2, top, S, HEAD_RING(4), HEAD_RING(3));
		f[-1].head = 8 * 4 + 2;
	}
	// Lit from his standing pose's corners, every other one of the whole's
	boxman_init(&b);
	figure_points(&b, &figure_plain, points, 0);
	for (int p = 0; p < FIGURE_FAR_POINTS; ++p)
		points[p] = points[2 * p];
	shade(out, FIGURE_FAR_FACES, points, FIGURE_FAR_POINTS);
}
#ifdef __GNUC__
#pragma GCC pop_options
#endif
