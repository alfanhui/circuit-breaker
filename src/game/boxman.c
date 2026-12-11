#include "boxman.h"
#include "walker.h" // walker_sin, walker_cos: x1024, from a table

#define U BOXMAN_SUB
#define DEG(d) ((d) * 65536 / 360) // an ANGLE (worked out by the compiler)

/*
 * The boxes: the torso, the head, then each side's upper arm, forearm, thigh, shin and boot. Half
 * widths and depths x16
 */
const boxman_box boxman_boxes[BOXMAN_BOXES] = {
	{BOXMAN_PELVIS, BOXMAN_NECK, 160, 96, BOXMAN_PART_JACKET},
	{BOXMAN_NECK, BOXMAN_CROWN, 88, 96, BOXMAN_PART_SKIN},
	{BOXMAN_SHOULDER, BOXMAN_ELBOW, 56, 56, BOXMAN_PART_JACKET},
	{BOXMAN_ELBOW, BOXMAN_HAND, 48, 48, BOXMAN_PART_JACKET},
	{BOXMAN_HIP, BOXMAN_KNEE, 72, 72, BOXMAN_PART_LEGS},
	{BOXMAN_KNEE, BOXMAN_ANKLE, 56, 64, BOXMAN_PART_LEGS},
	{BOXMAN_ANKLE, BOXMAN_TOE, 56, 40, BOXMAN_PART_BOOTS},
	{BOXMAN_SHOULDER_R, BOXMAN_ELBOW_R, 56, 56, BOXMAN_PART_JACKET},
	{BOXMAN_ELBOW_R, BOXMAN_HAND_R, 48, 48, BOXMAN_PART_JACKET},
	{BOXMAN_HIP_R, BOXMAN_KNEE_R, 72, 72, BOXMAN_PART_LEGS},
	{BOXMAN_KNEE_R, BOXMAN_ANKLE_R, 56, 64, BOXMAN_PART_LEGS},
	{BOXMAN_ANKLE_R, BOXMAN_TOE_R, 56, 40, BOXMAN_PART_BOOTS},
};
const unsigned char boxman_box_length[BOXMAN_BOXES] = {
	BOXMAN_TORSO, BOXMAN_HEAD, BOXMAN_UPPER_ARM, BOXMAN_FOREARM, BOXMAN_THIGH, BOXMAN_SHIN, BOXMAN_FOOT,
	BOXMAN_UPPER_ARM, BOXMAN_FOREARM, BOXMAN_THIGH, BOXMAN_SHIN, BOXMAN_FOOT,
};

static boxman_point at(int x, int y, int z)
{
	boxman_point p = {x * U, y * U, z * U};
	return p;
}

// a x b / 1024, b a sine or cosine from the table (once a joint a frame: not in a loop per pixel)
static int scaled(int a, int b)
{
	return a * b / 1024;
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

static boxman_point lerp_point(boxman_point a, boxman_point b, int t) // t 0..1024
{
	boxman_point p = {a.x + scaled(b.x - a.x, t), a.y + scaled(b.y - a.y, t), a.z + scaled(b.z - a.z, t)};
	return p;
}

void boxman_init(boxman *b)
{
	boxman_pose_stand(&b->now);
	b->posed = false;
}

static int ease(int now, int to, int shift)
{
	return now + (to - now) / (1 << shift);
}

void boxman_ease(boxman *b, const boxman_pose *to, int shift)
{
	boxman_pose *p = &b->now;

	if (!b->posed)
	{
		*p = *to;
		b->posed = true;
		return;
	}
	for (int i = 0; i < 2; ++i)
	{
		p->hand[i].x = ease(p->hand[i].x, to->hand[i].x, shift);
		p->hand[i].y = ease(p->hand[i].y, to->hand[i].y, shift);
		p->hand[i].z = ease(p->hand[i].z, to->hand[i].z, shift);
		p->foot[i].x = ease(p->foot[i].x, to->foot[i].x, shift);
		p->foot[i].y = ease(p->foot[i].y, to->foot[i].y, shift);
		p->foot[i].z = ease(p->foot[i].z, to->foot[i].z, shift);
	}
	p->pelvis_z = ease(p->pelvis_z, to->pelvis_z, shift);
	p->lean = ease(p->lean, to->lean, shift);
	p->lie = ease(p->lie, to->lie, shift);
	p->elbows_back = ease(p->elbows_back, to->elbows_back, shift);
	p->toe_drop[0] = ease(p->toe_drop[0], to->toe_drop[0], shift);
	p->toe_drop[1] = ease(p->toe_drop[1], to->toe_drop[1], shift);
	p->head_turn = ease(p->head_turn, to->head_turn, shift);
	p->head_nod = ease(p->head_nod, to->head_nod, shift);
	p->sway = ease(p->sway, to->sway, shift);
}

/*
 * Two bones, a and b long, from root towards end: where the joint between them goes (the elbow,
 * the knee), bent the side hint points (any length up to ~100). end's pulled in if it's out of
 * reach, so the bones never stretch. A square root or two and a few divisions: once a limb a frame
 */
static boxman_point solve(boxman_point root, boxman_point *end, int a, int b, boxman_point hint)
{
	int dx = end->x - root.x, dy = end->y - root.y, dz = end->z - root.z;
	int d = (int)isqrt((unsigned int)(dx * dx + dy * dy + dz * dz));
	const int reach = a + b - U / 2;
	int along, h, ux, uy, uz, s, px, py, pz, pl;
	boxman_point mid;

	if (d > reach)
	{
		dx = dx * reach / d;
		dy = dy * reach / d;
		dz = dz * reach / d;
		d = reach;
		end->x = root.x + dx;
		end->y = root.y + dy;
		end->z = root.z + dz;
	}
	if (d < U)
	{
		mid.x = root.x + hint.x * a / 64;
		mid.y = root.y + hint.y * a / 64;
		mid.z = root.z + hint.z * a / 64;
		return mid;
	}
	// How far along the line from root the joint's foot is, and how far off the line the joint is
	along = (a * a - b * b + d * d) / (2 * d);
	h = a * a - along * along;
	h = h > 0 ? (int)isqrt((unsigned int)h) : 0;
	// The line's direction (x1024: x64 put the joint a unit out with the arm folded tight, a hand
	// up at the mouth), and the hint with its part along the line taken off
	ux = dx * 1024 / d;
	uy = dy * 1024 / d;
	uz = dz * 1024 / d;
	s = (hint.x * ux + hint.y * uy + hint.z * uz) / 1024;
	px = hint.x - ux * s / 1024;
	py = hint.y - uy * s / 1024;
	pz = hint.z - uz * s / 1024;
	pl = (int)isqrt((unsigned int)(px * px + py * py + pz * pz));
	if (pl < 4)
	{
		px = 0, py = 0, pz = -64, pl = 64; // (the hint along the line: bend down)
	}
	mid.x = root.x + ux * along / 1024 + px * h / pl;
	mid.y = root.y + uy * along / 1024 + py * h / pl;
	mid.z = root.z + uz * along / 1024 + pz * h / pl;
	return mid;
}

void boxman_joints(const boxman *b, boxman_point j[BOXMAN_JOINTS])
{
	const boxman_pose *p = &b->now;
	const int ls = walker_sin(p->lean), lc = walker_cos(p->lean);
	const boxman_point knee_hint[2] = {{-8, 64, 0}, {8, 64, 0}};

	j[BOXMAN_PELVIS] = (boxman_point){0, 0, p->pelvis_z};
	j[BOXMAN_NECK] = (boxman_point){0, scaled(BOXMAN_TORSO * U, ls), p->pelvis_z + scaled(BOXMAN_TORSO * U, lc)};
	j[BOXMAN_CROWN] = (boxman_point){0, j[BOXMAN_NECK].y + scaled(BOXMAN_HEAD * U, ls),
									 j[BOXMAN_NECK].z + scaled(BOXMAN_HEAD * U, lc)};
	for (int side = 0; side < 2; ++side)
	{
		const int k = side * BOXMAN_SIDE, sign = side ? 1 : -1;
		boxman_point hand = p->hand[side], ankle = p->foot[side];

		// The shoulders a little under the neck, along the torso
		j[BOXMAN_SHOULDER + k] = (boxman_point){sign * BOXMAN_SHOULDERS * U, j[BOXMAN_NECK].y - scaled(3 * U, ls),
												j[BOXMAN_NECK].z - scaled(3 * U, lc)};
		{
			// The elbow bends down, then out and back as much (a guard's tucked in, a hanging arm's
			// a little behind it, lying on his back they stay off the ground); running, back
			const int w = p->elbows_back;
			const boxman_point arm_hint = {sign * (28 - 18 * w / 1024), -28 - 28 * w / 1024, -48 + 48 * w / 1024};

			j[BOXMAN_ELBOW + k] = solve(j[BOXMAN_SHOULDER + k], &hand, BOXMAN_UPPER_ARM * U, BOXMAN_FOREARM * U, arm_hint);
		}
		j[BOXMAN_HAND + k] = hand;
		j[BOXMAN_HIP + k] = (boxman_point){sign * BOXMAN_HIPS * U, 0, p->pelvis_z};
		j[BOXMAN_KNEE + k] = solve(j[BOXMAN_HIP + k], &ankle, BOXMAN_THIGH * U, BOXMAN_SHIN * U, knee_hint[side]);
		j[BOXMAN_ANKLE + k] = ankle;
		{
			// The foot tipped about its heel (its heel up, or its toes up): its toe this far under
			// the heel's level, as far ahead of the ankle as its length leaves
			const int f = BOXMAN_FOOT * U, drop = p->toe_drop[side] > f - U ? f - U : p->toe_drop[side] < U - f ? U - f : p->toe_drop[side];

			j[BOXMAN_TOE + k] = (boxman_point){ankle.x, ankle.y + (int)isqrt((unsigned int)(f * f - drop * drop)),
											   ankle.z - U - drop};
		}
	}
	// Tipped back about his feet (lying: his head goes behind him), lifted onto the ground
	if (p->lie != 0)
	{
		const int s = walker_sin(p->lie), c = walker_cos(p->lie);
		const int lift = scaled(7 * U, s);

		for (int i = 0; i < BOXMAN_JOINTS; ++i)
		{
			const int y = j[i].y, z = j[i].z;

			j[i].y = scaled(y, c) - scaled(z, s);
			j[i].z = scaled(y, s) + scaled(z, c) + lift;
		}
	}
}

// --- Poses

void boxman_pose_stand(boxman_pose *p)
{
	p->hand[0] = at(-11, 1, 32); // (an arm's length under the shoulder: hanging straight)
	p->hand[1] = at(11, 1, 32);
	p->foot[0] = at(-6, 0, BOXMAN_ANKLE_UP);
	p->foot[1] = at(6, 0, BOXMAN_ANKLE_UP);
	p->pelvis_z = 38 * U;
	p->lean = DEG(3);
	p->lie = 0;
	p->elbows_back = 0;
	p->toe_drop[0] = p->toe_drop[1] = 0;
	p->head_turn = 0;
	p->head_nod = DEG(2);
	p->sway = 0;
}

/*
 * Walking and running, as the studies of gait have them (Murray, Sepic and Barnard's of the arms in
 * walking, 1967; the textbooks' normal gait; animators' walk cycles):
 *  - Each foot's on the ground 60% of a stride walking (both of them for a tenth of it after each
 *    heel lands), 38% running (neither, between). While it's down it's planted: it goes back under
 *    him as fast as he goes on, so it never slides. It lands heel first, its toes up, and they come
 *    down; before it goes its heel comes up. Off the ground it swings through quickly, lifted
 *  - His hips at their lowest as his weight goes from one foot to the other, highest as he goes
 *    over the one he's on (running, the other way round: lowest over it, highest in the air), and
 *    swaying a little over the one he's on. His feet nearer his middle than standing
 *  - Each arm swings with the other side's leg (forward as it is), a pendulum from the shoulder: a
 *    little behind the legs, the forearm a little behind the upper arm. Further back than forward
 *    (its middle behind him), ~30 degrees in all. The elbow's never straight: bent least at the
 *    back of the swing, most at the front, where the hand comes in toward his middle. Running, the
 *    elbows near a right angle and the arms pumping further, the hands up to his chest in front
 * Each its own numbers below, all of them less starting off (under BOXMAN_WALK_FULL)
 */
typedef struct
{
	int front, back;		  // where a foot lands in front of his middle, and leaves the ground behind it
	int duty;				  // how much of a stride (of a turn) a foot's on the ground
	int lift, heel, toe_up;	  // its ankle lifted swinging through, its heel up going, its toes up landing
	int pelvis, bob, highest; // his hips' height, up and down either way of it, highest at (a foot's phase)
	int lean, sway, width;	  // his lean, side to side over the foot he's on, each foot out from his middle
	int arm_middle, arm_swing; // the upper arm's swing from his trunk: its middle (ANGLE: -, behind), either way of it
	int bend_least, bend_most; // the elbow's bend, at the back of its swing and at the front
	int hand_in, arm_out;	   // the forearm turned in toward his middle in front; the upper arm out from his side
	int lag, elbow_lag;		   // the arms behind the legs, the forearms behind the upper arms (of a stride)
} gait;
#define STRIDE_PART(k) ((k) * 65536 / 100) // k% of a stride
static const gait walk_gait = {
	.front = BOXMAN_WALK_SWING * U, .back = BOXMAN_WALK_PUSH * U, .duty = STRIDE_PART(60),
	.lift = 3 * U, .heel = 5 * U, .toe_up = 2 * U,
	.pelvis = 36 * U, .bob = 19, .highest = STRIDE_PART(30), // (~5 cm up and down: a unit's ~2.3 cm)
	.lean = DEG(5), .sway = U, .width = 4 * U,
	.arm_middle = -DEG(8), .arm_swing = DEG(15), // (from 23 degrees behind his trunk to 7 in front)
	.bend_least = DEG(12), .bend_most = DEG(36),
	.hand_in = DEG(12), .arm_out = DEG(6),
	.lag = STRIDE_PART(6), .elbow_lag = STRIDE_PART(4),
};
static const gait run_gait = {
	.front = BOXMAN_RUN_SWING * U, .back = BOXMAN_RUN_PUSH * U, .duty = STRIDE_PART(38),
	.lift = 9 * U, .heel = 7 * U, .toe_up = 2 * U,
	.pelvis = 36 * U, .bob = U, .highest = STRIDE_PART(40), // (in the air)
	.lean = DEG(12), .sway = U / 2, .width = 3 * U,
	.arm_middle = -DEG(20), .arm_swing = DEG(35),
	.bend_least = DEG(74), .bend_most = DEG(102),
	.hand_in = DEG(20), .arm_out = DEG(8),
	.lag = STRIDE_PART(3), .elbow_lag = STRIDE_PART(2),
};
static const gait *gait_for(int speed)
{
	return (speed < 0 ? -speed : speed) > BOXMAN_RUN_FROM ? &run_gait : &walk_gait;
}

// How far into his walk he is (of 1024): less starting off
static int gait_full(int speed)
{
	const int a = speed < 0 ? -speed : speed;

	return a >= BOXMAN_WALK_FULL ? 1024 : a * 1024 / BOXMAN_WALK_FULL;
}

int boxman_stride_step(int speed)
{
	const gait *g = gait_for(speed);
	const int reach = scaled(g->front + g->back, gait_full(speed));

	// A turn while he goes a stride: a foot goes back front + back on the ground, in its share of
	// the stride (duty), as fast as he goes on (speed / 256 a step). Backing off, back
	return reach <= 0 ? 0 : speed * U * (g->duty >> 4) / (16 * reach);
}

// A foot at its phase (0: its heel landing): where it is, how far its toe's under its heel's level
static void place_foot(const gait *g, int full, int phase, boxman_point *foot, int *toe_drop)
{
	const int front = scaled(g->front, full), back = scaled(g->back, full);
	const int heel = scaled(g->heel, full), toe_up = scaled(g->toe_up, full);

	foot->z = BOXMAN_ANKLE_UP * U;
	if (phase < g->duty)
	{
		// Down: going back under him as he goes on. Its toes coming down after it lands; its heel
		// coming up in the last part
		const int t = phase * 1024 / g->duty;

		foot->y = front - (front + back) * t / 1024;
		*toe_drop = t < 160 ? -toe_up * (160 - t) / 160 : 0;
		if (t > 560)
		{
			const int s = (t - 560) * 1024 / 464, up = scaled(heel, s * s / 1024 * (3072 - 2 * s) / 1024);

			foot->z += up;
			*toe_drop = up;
		}
	}
	else
	{
		// Swinging through, quickest in the middle: lifted, its heel coming down, its toes up to land
		const int t = (phase - g->duty) * 1024 / (65536 - g->duty), u = 1024 - t;
		const int heel_now = scaled(heel, u * u / 1024);

		foot->y = -back + scaled(front + back, (1024 - walker_cos(t * 32)) / 2);
		foot->z += heel_now + scaled(scaled(g->lift, full), walker_sin(t * 32));
		*toe_drop = heel_now - scaled(toe_up, t * t / 1024);
	}
}

/*
 * A hand where its arm puts it: the upper arm swung forward from his trunk (ANGLE: -, back) and out
 * from his side, the elbow bent (the forearm swung further forward by as much), the forearm turned
 * in toward his middle. From the shoulder, where boxman_joints puts it for the pose's hips and lean
 */
static boxman_point arm_at(const boxman_pose *p, int side, int swing, int bend, int in, int out)
{
	const int sign = side ? 1 : -1, ls = walker_sin(p->lean), lc = walker_cos(p->lean);
	const int upper = p->lean + swing, fore = upper + bend, across = out - in;
	const int forearm = scaled(BOXMAN_FOREARM * U, walker_cos(across));
	boxman_point h;

	h.x = sign * (BOXMAN_SHOULDERS * U + scaled(BOXMAN_UPPER_ARM * U, walker_sin(out)) +
				  scaled(BOXMAN_FOREARM * U, walker_sin(across)));
	h.y = scaled((BOXMAN_TORSO - 3) * U, ls) + scaled(BOXMAN_UPPER_ARM * U, walker_sin(upper)) +
		  scaled(forearm, walker_sin(fore));
	h.z = p->pelvis_z + scaled((BOXMAN_TORSO - 3) * U, lc) - scaled(BOXMAN_UPPER_ARM * U, walker_cos(upper)) -
		  scaled(forearm, walker_cos(fore));
	return h;
}

void boxman_pose_walk(boxman_pose *p, int stride, int speed)
{
	const gait *g = gait_for(speed);
	const int full = gait_full(speed);
	// Each foot's phase: 0 as its heel lands (the left's at a quarter turn, the right's at three)
	const int phase[2] = {(stride - 0x4000) & 0xFFFF, (stride + 0x4000) & 0xFFFF};
	const int sway = scaled(scaled(g->sway, full), walker_sin(phase[0] - STRIDE_PART(5)));

	boxman_pose_stand(p);
	if (speed == 0)
		return;
	p->pelvis_z = 38 * U + scaled(g->pelvis - 38 * U, full) +
				  scaled(scaled(g->bob, full), walker_cos(2 * (phase[0] - g->highest)));
	p->lean = DEG(3) + scaled(g->lean - DEG(3), full);
	p->elbows_back = 1024; // (behind him: his forearms swing forward of his upper arms)
	// Looking along the street a little ahead of his feet; a ponytail swinging with his hips
	p->head_nod = DEG(4);
	p->sway = scaled(scaled(56, full), walker_sin(phase[0]));
	for (int side = 0; side < 2; ++side)
	{
		const int sign = side ? 1 : -1, arm = phase[side] - g->lag;
		const int forward = (1024 - walker_cos(arm)) / 2; // 0 at the back of its swing, 1024 at the front
		const int bend = g->bend_least + scaled(g->bend_most - g->bend_least, (1024 - walker_cos(arm - g->elbow_lag)) / 2);

		place_foot(g, full, phase[side], &p->foot[side], &p->toe_drop[side]);
		p->foot[side].x = sign * (6 * U + scaled(g->width - 6 * U, full)) + sway;
		p->hand[side] = arm_at(p, side, scaled(g->arm_middle - scaled(g->arm_swing, walker_cos(arm)), full),
							   scaled(bend, full), scaled(scaled(g->hand_in, forward), full), g->arm_out);
	}
}

void boxman_pose_steps(boxman_pose *p, const int foot_y[2], const int foot_z[2], bool up)
{
	const int low = foot_z[0] < foot_z[1] ? foot_z[0] : foot_z[1];

	boxman_pose_stand(p);
	for (int i = 0; i < 2; ++i)
	{
		p->foot[i].y = foot_y[i];
		p->foot[i].z = BOXMAN_ANKLE_UP * U + foot_z[i];
		p->hand[i].y = 2 * U - foot_y[i] / 2; // (the left hand with the right foot)
	}
	p->pelvis_z = 36 * U + (low < 0 ? low : 0);
	if (p->pelvis_z < 26 * U)
		p->pelvis_z = 26 * U;
	p->lean = up ? DEG(9) : DEG(2);
}

void boxman_pose_down(boxman_pose *p)
{
	boxman_pose_stand(p);
	p->hand[0] = at(-24, 2, 56);
	p->hand[1] = at(22, 6, 48);
	p->foot[0] = at(-10, 2, BOXMAN_ANKLE_UP);
	p->foot[1] = at(8, 6, 6);
	p->lean = 0;
	p->lie = DEG(90);
	p->head_turn = DEG(35); // (his head fallen to one side)
	p->head_nod = 0;
}

/*
 * The fighting stance: the lead (left) foot forward, knees bent, the guard up. Each look their own
 * (as Virtua Fighter's each square up their own way): where their hands and feet are (whole
 * units: across, forward, up), their hips' height, their lean and their chin (degrees), and how
 * they move standing there: bobbing on their toes (how far, x BOXMAN_SUB / 4; how quick, ANGLE a
 * step) or flat footed, breathing
 */
typedef struct
{
	signed char lead_hand[3], rear_hand[3], lead_foot[2], rear_foot[2];
	unsigned char pelvis;
	signed char lean, chin;
	unsigned char bob;
	short quick;
} fight_stance;
static const fight_stance stances[FIGHT_LOOKS] = {
	{{-6, 13, 63}, {5, 9, 60}, {-6, 9}, {7, -9}, 34, 10, 4, 4, 1100},	   // Jamie: scrappy, bouncing
	{{-5, 12, 67}, {4, 8, 66}, {-4, 10}, {6, -8}, 35, 8, 2, 3, 1300},	   // Shaz: side on, her hands high
	{{-4, 10, 66}, {3, 7, 65}, {-7, 8}, {8, -10}, 33, 12, 10, 6, 1700},   // Kieran: a boxer's guard, chin down, on his toes
	{{-7, 9, 55}, {6, 6, 53}, {-8, 7}, {8, -7}, 35, 3, -4, 2, 500},	   // Terry: a brawler's, low, chin up, swaying
	{{-11, 14, 56}, {10, 12, 55}, {-9, 7}, {9, -8}, 32, 14, 6, 2, 450}, // Dunc: open handed, wide, to grab
	{{-3, 18, 60}, {4, 6, 57}, {-7, 12}, {8, -10}, 31, 6, 0, 1, 600},	   // Zhou: long and low, his lead hand open
};

static void stance(boxman_pose *p, int frame, int look)
{
	const fight_stance *s = &stances[look >= 0 && look < FIGHT_LOOKS ? look : FIGHT_LOOK_JAMIE];

	p->foot[0] = at(s->lead_foot[0], s->lead_foot[1], BOXMAN_ANKLE_UP);
	p->foot[1] = at(s->rear_foot[0], s->rear_foot[1], BOXMAN_ANKLE_UP);
	p->hand[0] = at(s->lead_hand[0], s->lead_hand[1], s->lead_hand[2]);
	p->hand[1] = at(s->rear_hand[0], s->rear_hand[1], s->rear_hand[2]);
	p->pelvis_z = s->pelvis * U + scaled(s->bob * U / 4, walker_sin(frame * s->quick)); // bobbing, breathing
	p->lean = DEG(s->lean);
	p->lie = 0;
	p->elbows_back = 0;
	p->toe_drop[0] = p->toe_drop[1] = 0;
	p->head_turn = 0;
	p->head_nod = DEG(s->chin);
	p->sway = scaled(24, walker_sin(frame * s->quick));
	if (s->bob >= 4)
	{
		// On his toes: his heels up off the ground
		p->foot[0].z += U;
		p->foot[1].z += U;
		p->toe_drop[0] = p->toe_drop[1] = U;
	}
}

// 0..1024: how far a strike is out. Up through its startup, out in its active frames, back in its recovery
static int strike_out(const fight_side *s)
{
	const fight_move *m = &fight_moves[s->move];
	const int t = s->timer, startup = s->startup > 0 ? s->startup : 1;

	if (t < startup)
		return t * 1024 / startup;
	if (t < startup + m->active)
		return 1024;
	if (m->recovery == 0 || t >= startup + m->active + m->recovery)
		return 0;
	return 1024 - (t - startup - m->active) * 1024 / m->recovery;
}

static void jitter(boxman_point *q, int frame, int phase)
{
	q->x += scaled(2 * U, walker_sin(frame * 3000 + phase));
	q->z += scaled(2 * U, walker_cos(frame * 2600 + phase));
}

static void pose_locked(boxman_pose *p, const fight *f, int side, int frame)
{
	const bool holder = f->lock.holder == side;

	if (!holder)
	{
		// Bent into the hold, pushing at them
		p->lean = DEG(35);
		p->pelvis_z = 32 * U;
		p->hand[0] = at(-8, 18, 50);
		p->hand[1] = at(8, 18, 50);
		jitter(&p->hand[0], frame, 0);
		jitter(&p->hand[1], frame, 20000);
		return;
	}
	switch (f->lock.move)
	{
	case FIGHT_ARM_HOOK: // their arm hooked under his
		p->hand[0] = at(-4, 24, 56);
		p->hand[1] = at(6, 16, 54);
		p->lean = DEG(18);
		break;
	case FIGHT_SCRUFF: // a fist in their collar, the other cocked
		p->hand[0] = at(0, 27, 64);
		p->hand[1] = at(11, 4, 62);
		p->lean = DEG(12);
		break;
	default: // the headlock: an arm round their neck, bent over them
		p->hand[0] = at(-3, 22, 58);
		p->hand[1] = at(4, 20, 56);
		p->lean = DEG(30);
		break;
	}
	jitter(&p->hand[0], frame, 9000);
}

void boxman_pose_fight(boxman_pose *p, const fight *f, int side, int frame)
{
	const fight_side *s = &f->side[side];
	boxman_pose guard_pose;

	stance(p, frame, s->who != 0 ? s->who->look : FIGHT_LOOK_JAMIE);
	guard_pose = *p;

	switch (s->state)
	{
	case FIGHT_STAND:
		if (s->breathing || s->gassed)
		{
			// Hands on knees: the other's cue to grab
			p->hand[0] = at(-8, 14, 32);
			p->hand[1] = at(8, 14, 32);
			p->lean = DEG(45);
			p->pelvis_z = 33 * U;
			p->head_nod = -DEG(20); // (looking up at them)
		}
		else if (s->blocking)
		{
			p->hand[0] = at(-4, 11, 70);
			p->hand[1] = at(4, 11, 70);
			p->lean = DEG(16);
			p->head_nod = DEG(14); // (his chin tucked in behind them)
		}
		if (s->walking || s->blocking)
		{
			// A shuffle
			p->foot[0].y += scaled(3 * U, walker_sin(frame * 1800));
			p->foot[1].y -= scaled(3 * U, walker_sin(frame * 1800));
		}
		break;
	case FIGHT_STRIKE:
	{
		const int out = strike_out(s);

		switch (s->move)
		{
		case FIGHT_JAB:
			p->hand[0] = lerp_point(guard_pose.hand[0], at(-3, 31, 64), out);
			break;
		case FIGHT_HOOK:
			// Drawn back through the startup's first half, then round and across
			if (s->timer < s->startup / 2)
				p->hand[1] = lerp_point(guard_pose.hand[1], at(16, 0, 62), out * 2);
			else
				p->hand[1] = lerp_point(guard_pose.hand[1], at(-5, 24, 64), out);
			p->lean = DEG(14);
			break;
		case FIGHT_LOW_KICK:
			p->foot[1] = lerp_point(guard_pose.foot[1], at(3, 30, 14), out);
			p->lean = DEG(4);
			break;
		case FIGHT_THUMB:
			p->hand[1] = lerp_point(guard_pose.hand[1], at(-2, 29, 70), out);
			break;
		case FIGHT_HEADBUTT:
			p->lean = DEG(10) + scaled(DEG(30), out);
			p->hand[0] = at(-8, 20, 58);
			p->hand[1] = at(8, 20, 58);
			break;
		default: // a grab reaching out
			p->hand[0] = lerp_point(guard_pose.hand[0], at(-9, 27, 60), out);
			p->hand[1] = lerp_point(guard_pose.hand[1], at(9, 27, 60), out);
			p->lean = DEG(10) + scaled(DEG(10), out);
			break;
		}
		break;
	}
	case FIGHT_HURT:
		p->lean = -DEG(14);
		p->hand[0] = at(-12, 4, 46);
		p->hand[1] = at(12, 4, 46);
		p->pelvis_z = 35 * U;
		// His head snapped back by it; a hook (their right, on his left cheek) turns it away
		p->head_nod = -DEG(18);
		p->head_turn = f->side[1 - side].move == FIGHT_HOOK ? -DEG(28) : 0;
		break;
	case FIGHT_STAGGER:
		p->lean = -DEG(20);
		p->hand[0] = at(-20, -2, 52);
		p->hand[1] = at(20, -2, 52);
		p->head_nod = -DEG(10);
		break;
	case FIGHT_LOCKED:
		pose_locked(p, f, side, frame);
		break;
	case FIGHT_PAYOFF:
		pose_locked(p, f, side, frame);
		if (f->lock.holder == side)
		{
			// Punching: the free fist in and out
			const int punch = walker_sin(s->timer * 4096) > 0 ? 1024 : 0;
			p->hand[1] = lerp_point(at(10, 6, 60), at(1, 25, 64), punch);
		}
		else
		{
			p->lean = DEG(40) + scaled(DEG(8), walker_sin(s->timer * 4096));
			p->hand[0] = at(-10, 8, 46);
			p->hand[1] = at(10, 8, 46);
		}
		break;
	case FIGHT_DOWN:
		boxman_pose_down(p);
		// Jamie's last get-up: each tap lifts him a little further
		if (f->phase == FIGHT_KO && f->down_side == side && !f->getup_used)
			p->lie = DEG(90) - DEG(90) * f->getup_taps / FIGHT_GETUP_TAPS;
		break;
	default:
		break;
	}
}

// --- Standing about

void boxman_pose_idle(boxman_pose *p, int look, int frame)
{
	// A breath every 4 s; their weight from foot to foot every ~7 s (each their own time)
	const int breath = walker_sin(frame * 273), weight = walker_sin(frame * 156 + look * 9000);
	const int shift = scaled(3 * U / 2, weight), free_foot = weight > 0 ? 0 : 1;
	const int rest = scaled(2 * U, weight < 0 ? -weight : weight);

	boxman_pose_stand(p);
	// Their hips over one foot: the feet under them the other way, the other knee bent, its heel up
	p->foot[0].x -= shift;
	p->foot[1].x -= shift;
	p->foot[free_foot].y += rest / 2;
	p->foot[free_foot].z += rest;
	p->toe_drop[free_foot] = rest;
	p->sway = scaled(16, weight);
	p->head_nod = DEG(2) + scaled(DEG(1), breath);
	switch (look)
	{
	case FIGHT_LOOK_JAMIE:
		// A hand in his jeans pocket, looking about him
		p->hand[0] = at(-8, 2, 37);
		p->head_turn = scaled(DEG(24), walker_sin(frame * 91));
		break;
	case FIGHT_LOOK_SHAZ:
		// A hand on her hip, her elbow out
		p->hand[0] = at(-8, 0, 40);
		p->head_nod = -DEG(2);
		break;
	case FIGHT_LOOK_KIERAN:
	{
		// Loose, on his toes, his arms shaken out; rolling his neck now and then
		const int t = frame % 420;

		p->hand[0] = at(-12, 3, 34);
		p->hand[1] = at(12, 3, 34);
		p->hand[0].x += scaled(U, walker_sin(frame * 2600));
		p->hand[1].x -= scaled(U, walker_sin(frame * 2600 + 9000));
		p->pelvis_z += scaled(U / 2, walker_sin(frame * 1400));
		for (int i = 0; i < 2; ++i)
		{
			p->foot[i].z += U / 2;
			p->toe_drop[i] += U / 2;
		}
		if (t < 120)
		{
			const int a = t * 546; // (once round in 2 s)

			p->head_turn = scaled(DEG(20), walker_sin(a));
			p->head_nod = scaled(DEG(14), walker_cos(a)) - DEG(4);
		}
		break;
	}
	case FIGHT_LOOK_TERRY:
	{
		// A hand in his pocket, the other with a cigarette: up to his mouth every 6 s, his head back
		// a little as he draws on it
		const int t = frame % 360;
		const boxman_point low = at(7, 5, 43), mouth = at(2, 7, 64);

		p->hand[0] = at(-8, 1, 37);
		if (t < 40)
			p->hand[1] = lerp_point(low, mouth, t * 1024 / 40);
		else if (t < 130)
		{
			p->hand[1] = mouth;
			p->head_nod = -DEG(6);
		}
		else if (t < 170)
			p->hand[1] = lerp_point(mouth, low, (t - 130) * 1024 / 40);
		else
			p->hand[1] = low;
		break;
	}
	case FIGHT_LOOK_DUNC:
		// His arms folded across his chest, his chin up, his feet apart
		p->hand[0] = at(4, 7, 51);
		p->hand[1] = at(-4, 8, 53);
		p->foot[0].x -= 2 * U;
		p->foot[1].x += 2 * U;
		p->head_nod = -DEG(5);
		break;
	case FIGHT_LOOK_ZHOU:
		// Straight, his hands behind his back
		p->hand[0] = at(-2, -6, 40);
		p->hand[1] = at(2, -6, 41);
		p->elbows_back = 1024;
		p->lean = DEG(1);
		break;
	default:
		break;
	}
	// The shoulders rising with each breath
	p->hand[0].z += scaled(U / 2, breath);
	p->hand[1].z += scaled(U / 2, breath);
}

int boxman_turn_to(int ahead, int left)
{
	// (an octant's arctangent: t + 0.273 t (1 - t) radians, t the smaller over the larger: within
	// a third of a degree)
	const int ax = ahead < 0 ? -ahead : ahead, ay = left < 0 ? -left : left;
	int t, a;

	if (ax == 0 && ay == 0)
		return 0;
	if (ax > 0x1FFFFF || ay > 0x1FFFFF)
		return boxman_turn_to(ahead / 2, left / 2);
	t = ax > ay ? ay * 1024 / ax : ax * 1024 / ay;
	a = t * (8192 + 2847 * (1024 - t) / 1024) / 1024;
	if (ay > ax)
		a = 16384 - a;
	if (ahead < 0)
		a = 32768 - a;
	return left < 0 ? -a : a;
}

void boxman_look_at(boxman_pose *p, int ahead, int left)
{
	const int turn = boxman_turn_to(ahead, left);

	if (ahead * ahead + left * left > BOXMAN_LOOK_FAR * BOXMAN_LOOK_FAR || turn > DEG(110) || turn < -DEG(110))
		return;
	p->head_turn = turn > BOXMAN_LOOK_MOST ? BOXMAN_LOOK_MOST : turn < -BOXMAN_LOOK_MOST ? -BOXMAN_LOOK_MOST : turn;
}
