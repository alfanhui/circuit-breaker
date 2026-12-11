#include "test.h"
#include "../src/game/boxman.h"

/*
 * York's box men (game/boxman.h): stood on the ground, as tall as a man, bones that never
 * stretch whatever the pose, a walk as the studies of gait have it (feet planted, landing heel
 * first; the hips rising and falling; each arm swinging with the other leg, the elbow bent most in
 * front), a jab that reaches out, lying down flat
 */

static int isqrt_test(int n)
{
	int r = 0;

	while ((r + 1) * (r + 1) <= n)
		++r;
	return r;
}

static int length(boxman_point a, boxman_point b)
{
	const int dx = (b.x - a.x) / BOXMAN_SUB, dy = (b.y - a.y) / BOXMAN_SUB, dz = (b.z - a.z) / BOXMAN_SUB;
	int n = dx * dx + dy * dy + dz * dz, r = 0;

	while ((r + 1) * (r + 1) <= n)
		++r;
	return r;
}

static void check_bones(const boxman_point *j)
{
	for (int side = 0; side < 2; ++side)
	{
		const int k = side * BOXMAN_SIDE;

		CHECK(length(j[BOXMAN_SHOULDER + k], j[BOXMAN_ELBOW + k]) >= BOXMAN_UPPER_ARM - 2);
		CHECK(length(j[BOXMAN_SHOULDER + k], j[BOXMAN_ELBOW + k]) <= BOXMAN_UPPER_ARM + 1);
		CHECK(length(j[BOXMAN_ELBOW + k], j[BOXMAN_HAND + k]) >= BOXMAN_FOREARM - 2);
		CHECK(length(j[BOXMAN_ELBOW + k], j[BOXMAN_HAND + k]) <= BOXMAN_FOREARM + 1);
		CHECK(length(j[BOXMAN_HIP + k], j[BOXMAN_KNEE + k]) >= BOXMAN_THIGH - 2);
		CHECK(length(j[BOXMAN_HIP + k], j[BOXMAN_KNEE + k]) <= BOXMAN_THIGH + 1);
		CHECK(length(j[BOXMAN_KNEE + k], j[BOXMAN_ANKLE + k]) >= BOXMAN_SHIN - 2);
		CHECK(length(j[BOXMAN_KNEE + k], j[BOXMAN_ANKLE + k]) <= BOXMAN_SHIN + 1);
	}
}

// Standing: his feet on the ground, his crown ~77 up, his knees in front of the line hip to ankle
static void he_stands_on_the_ground(void)
{
	boxman b;
	boxman_point j[BOXMAN_JOINTS];

	boxman_init(&b);
	boxman_ease(&b, &b.now, 1);
	boxman_joints(&b, j);
	CHECK_EQ(BOXMAN_ANKLE_UP * BOXMAN_SUB, j[BOXMAN_ANKLE].z);
	CHECK(j[BOXMAN_CROWN].z / BOXMAN_SUB >= 72 && j[BOXMAN_CROWN].z / BOXMAN_SUB <= 78);
	CHECK(j[BOXMAN_SHOULDER].x < 0 && j[BOXMAN_SHOULDER_R].x > 0); // left is -x
	CHECK(j[BOXMAN_KNEE].y >= j[BOXMAN_ANKLE].y);
	CHECK(j[BOXMAN_ELBOW].z < j[BOXMAN_SHOULDER].z);
	check_bones(j);
}

// A hand out of reach is pulled in: the arm never stretches
static void bones_never_stretch(void)
{
	boxman b;
	boxman_pose p;
	boxman_point j[BOXMAN_JOINTS];

	boxman_init(&b);
	boxman_pose_stand(&p);
	p.hand[0].y = 200 * BOXMAN_SUB;
	p.foot[1].y = -200 * BOXMAN_SUB;
	boxman_ease(&b, &p, 0);
	boxman_joints(&b, j);
	check_bones(j);
	CHECK(j[BOXMAN_HAND].y / BOXMAN_SUB <= BOXMAN_UPPER_ARM + BOXMAN_FOREARM + 1);
}

// Walking: the feet swing either way of each other, one lifted
static void walking_swings_the_legs(void)
{
	boxman_pose p;

	boxman_pose_walk(&p, 0x4000, 288);
	CHECK(p.foot[0].y > 0 && p.foot[1].y < 0);
	CHECK_EQ(BOXMAN_WALK_SWING * BOXMAN_SUB, p.foot[0].y);
	boxman_pose_walk(&p, 0, 288);
	CHECK(p.foot[0].z > p.foot[1].z); // moving forward: lifted
	boxman_pose_walk(&p, 0x4000, 0);
	CHECK_EQ(0, p.foot[0].y); // still: stood
	boxman_pose_walk(&p, 0x4000, 576);
	CHECK_EQ(BOXMAN_RUN_SWING * BOXMAN_SUB, p.foot[0].y); // running: where it lands
	// Running, a longer stride: the stride's phase goes on less for each unit he goes
	CHECK(boxman_stride_step(576) * 288 < boxman_stride_step(288) * 576);
}

// His feet planted: a foot on the ground goes back under him exactly as fast as he goes on
static void his_feet_dont_slide(void)
{
	static const int speeds[4] = {100, 288, 346, 576};

	for (int i = 0; i < 4; ++i)
	{
		const int speed = speeds[i], rate = boxman_stride_step(speed), steps = 6;
		boxman_pose was, now;
		int back, gone;

		// The left foot just down (its heel landed at a quarter turn), and six steps on: still down
		boxman_pose_walk(&was, 0x4000 + 0x400, speed);
		boxman_pose_walk(&now, 0x4000 + 0x400 + steps * rate, speed);
		back = was.foot[0].y - now.foot[0].y;
		gone = steps * speed * BOXMAN_SUB / 256;
		CHECK(back >= gone - BOXMAN_SUB / 2 && back <= gone + BOXMAN_SUB / 2);
		CHECK_EQ(BOXMAN_ANKLE_UP * BOXMAN_SUB, was.foot[0].z);
		CHECK_EQ(BOXMAN_ANKLE_UP * BOXMAN_SUB, now.foot[0].z);
	}
	CHECK_EQ(0, boxman_stride_step(0));
	CHECK(boxman_stride_step(-288) < 0); // (backing off: back)
}

static boxman_point joint_at(boxman_pose *p, int joint)
{
	boxman b;
	boxman_point j[BOXMAN_JOINTS];

	boxman_init(&b);
	boxman_ease(&b, p, 0);
	boxman_joints(&b, j);
	check_bones(j);
	return j[joint];
}

// How far a hand is from its shoulder (whole units), and squared (x BOXMAN_SUB: finer)
static int reach(boxman_pose *p, int side)
{
	const int k = side * BOXMAN_SIDE;

	return length(joint_at(p, BOXMAN_SHOULDER + k), joint_at(p, BOXMAN_HAND + k));
}

static int reach_squared(boxman_pose *p, int side)
{
	const int k = side * BOXMAN_SIDE;
	const boxman_point s = joint_at(p, BOXMAN_SHOULDER + k), h = joint_at(p, BOXMAN_HAND + k);

	return (h.x - s.x) * (h.x - s.x) + (h.y - s.y) * (h.y - s.y) + (h.z - s.z) * (h.z - s.z);
}

/*
 * The arms walking, as the studies of gait have them: each forward with the other side's leg, a
 * little after it (a pendulum); further back than forward from the shoulder; the elbow never
 * straight, bent most at the front, the hand in toward his middle there. Running, near a right angle
 */
static void arms_swing_like_a_walkers(void)
{
	int front_at = 0, front = -(1 << 30), back_at = 0, back = 1 << 30;
	boxman_pose p;

	for (int stride = 0; stride < 0x10000; stride += 0x400)
	{
		int y;

		boxman_pose_walk(&p, stride, 346);
		y = p.hand[0].y;
		if (y > front)
			front = y, front_at = stride;
		if (y < back)
			back = y, back_at = stride;
	}
	// The left hand furthest forward a little after the right heel lands (three quarters), furthest
	// back a little after the left's (a quarter)
	CHECK(front_at > 0xC000 && front_at <= 0xC000 + 0x1800);
	CHECK(back_at > 0x4000 && back_at <= 0x4000 + 0x1800);
	// Opposite the legs: the left hand in front of the right as the right foot lands, behind it as the left does
	boxman_pose_walk(&p, 0xC000, 346);
	CHECK(p.hand[0].y > p.hand[1].y + 8 * BOXMAN_SUB);
	boxman_pose_walk(&p, 0x4000, 346);
	CHECK(p.hand[1].y > p.hand[0].y + 8 * BOXMAN_SUB);
	{
		// The upper arm further behind him than in front of him
		boxman_pose f, b;
		boxman_point fs, fe, bs, be;

		boxman_pose_walk(&f, front_at, 346);
		boxman_pose_walk(&b, back_at, 346);
		fs = joint_at(&f, BOXMAN_SHOULDER), fe = joint_at(&f, BOXMAN_ELBOW);
		bs = joint_at(&b, BOXMAN_SHOULDER), be = joint_at(&b, BOXMAN_ELBOW);
		CHECK(fe.y - fs.y > 0 && bs.y - be.y > fe.y - fs.y);
		// The elbow bent more in front (the hand nearer the shoulder), the hand in toward his middle
		printf("  the hand from the shoulder: %d in front, %d behind (x%d)\n", isqrt_test(reach_squared(&f, 0)),
			   isqrt_test(reach_squared(&b, 0)), BOXMAN_SUB);
		CHECK(reach_squared(&f, 0) < reach_squared(&b, 0) - 8 * BOXMAN_SUB * BOXMAN_SUB);
		CHECK(joint_at(&f, BOXMAN_HAND).x > joint_at(&b, BOXMAN_HAND).x + BOXMAN_SUB);
	}
	// Never straight walking; near a right angle running
	for (int stride = 0; stride < 0x10000; stride += 0x1000)
	{
		boxman_pose_walk(&p, stride, 346);
		CHECK(reach(&p, 0) <= BOXMAN_UPPER_ARM + BOXMAN_FOREARM - 1);
		boxman_pose_walk(&p, stride, 576);
		CHECK(reach(&p, 0) <= 22 && reach(&p, 1) <= 22);
	}
}

/*
 * His hips lowest as his weight goes onto the foot that's landed, highest over it; landing on its
 * heel, its toes up; its heel up before it goes, its toe still on the ground
 */
static void he_rises_and_falls_heel_to_toe(void)
{
	boxman_pose landing, over, going;
	boxman_point heel, toe;

	boxman_pose_walk(&landing, 0x4000, 346);
	boxman_pose_walk(&over, 0x4000 + 0x4CCC, 346); // (30% of a stride on)
	boxman_pose_walk(&going, 0x4000 + 0x9600, 346); // (just before 60%: its heel up)
	CHECK(over.pelvis_z > landing.pelvis_z + BOXMAN_SUB);
	heel = joint_at(&landing, BOXMAN_ANKLE), toe = joint_at(&landing, BOXMAN_TOE);
	CHECK(toe.z > heel.z - BOXMAN_SUB); // toes up
	heel = joint_at(&going, BOXMAN_ANKLE), toe = joint_at(&going, BOXMAN_TOE);
	CHECK(heel.z >= (BOXMAN_ANKLE_UP + 3) * BOXMAN_SUB); // heel up ...
	CHECK(toe.z <= (BOXMAN_ANKLE_UP - 1) * BOXMAN_SUB + BOXMAN_SUB / 2); // ... toe down
	CHECK(toe.y > heel.y && toe.y < heel.y + BOXMAN_FOOT * BOXMAN_SUB);
}

// On stairs: his feet where they're put, one up a tread, his bones as long as ever
static void on_stairs_each_foot_on_its_tread(void)
{
	boxman b;
	boxman_pose p;
	boxman_point j[BOXMAN_JOINTS];
	const int foot_y[2] = {10 * BOXMAN_SUB, -10 * BOXMAN_SUB}, foot_z[2] = {8 * BOXMAN_SUB, -8 * BOXMAN_SUB};

	boxman_init(&b);
	boxman_pose_steps(&p, foot_y, foot_z, true);
	boxman_ease(&b, &p, 0);
	boxman_joints(&b, j);
	check_bones(j);
	CHECK_EQ((BOXMAN_ANKLE_UP + 8) * BOXMAN_SUB, j[BOXMAN_ANKLE].z);
	CHECK_EQ((BOXMAN_ANKLE_UP - 8) * BOXMAN_SUB, j[BOXMAN_ANKLE_R].z);
	CHECK(j[BOXMAN_ANKLE].y > j[BOXMAN_ANKLE_R].y);
}

// The jab's hand goes out from the guard, and comes back
static void a_jab_reaches_out(void)
{
	fight f;
	boxman_pose guard, out;

	fight_init(&f, &fight_jamie, &fight_shaz, -220, 220, 1u);
	f.phase = FIGHT_ON;
	boxman_pose_fight(&guard, &f, 0, 0);
	f.side[0].state = FIGHT_STRIKE;
	f.side[0].move = FIGHT_JAB;
	f.side[0].startup = 6;
	f.side[0].timer = 7;
	boxman_pose_fight(&out, &f, 0, 0);
	CHECK(out.hand[0].y > guard.hand[0].y + 10 * BOXMAN_SUB);
	f.side[0].timer = 6 + 3 + 8;
	boxman_pose_fight(&out, &f, 0, 0);
	CHECK_EQ(guard.hand[0].y, out.hand[0].y);
}

// Down: flat on his back, his head behind his feet, all of him near the ground
static void down_he_lies_flat(void)
{
	boxman b;
	boxman_pose p;
	boxman_point j[BOXMAN_JOINTS];

	boxman_init(&b);
	boxman_pose_down(&p);
	boxman_ease(&b, &p, 0);
	boxman_joints(&b, j);
	CHECK(j[BOXMAN_CROWN].y < -60 * BOXMAN_SUB);
	for (int i = 0; i < BOXMAN_JOINTS; ++i)
		CHECK(j[i].z >= 0 && j[i].z < 30 * BOXMAN_SUB);
}

// Easing: a part of the way each step, all the way in the end
static void easing_gets_there(void)
{
	boxman b;
	boxman_pose to;

	boxman_init(&b);
	boxman_ease(&b, &b.now, 2);
	boxman_pose_walk(&to, 0x4000, 1536);
	boxman_ease(&b, &to, 2);
	CHECK(b.now.foot[0].y > 0 && b.now.foot[0].y < to.foot[0].y);
	for (int i = 0; i < 60; ++i)
		boxman_ease(&b, &to, 2);
	CHECK(b.now.foot[0].y >= to.foot[0].y - 3);
}

/*
 * Standing about, each their own way: their hands where their bones reach (none stretched), their
 * soles never under the ground, never off it but a heel; breathing (their hands rising and
 * falling), their weight going from foot to foot; each look's hands not another's. Terry's
 * cigarette at his mouth now and then, Zhou's hands behind his back, Dunc's arms folded
 */
static void each_stands_about_their_own_way(void)
{
	boxman_point hands[FIGHT_LOOKS][2];

	for (int look = 0; look < FIGHT_LOOKS; ++look)
	{
		int low = 1 << 30, high = -(1 << 30), left = 1 << 30, right = -(1 << 30);

		for (int frame = 0; frame < 600; frame += 5)
		{
			boxman b;
			boxman_pose p;
			boxman_point j[BOXMAN_JOINTS];

			boxman_pose_idle(&p, look, frame);
			boxman_init(&b);
			boxman_ease(&b, &p, 1);
			boxman_joints(&b, j);
			check_bones(j);
			CHECK(length(j[BOXMAN_SHOULDER], p.hand[0]) <= BOXMAN_UPPER_ARM + BOXMAN_FOREARM);
			CHECK(length(j[BOXMAN_SHOULDER_R], p.hand[1]) <= BOXMAN_UPPER_ARM + BOXMAN_FOREARM);
			for (int i = 0; i < 2; ++i)
			{
				CHECK(p.foot[i].z >= BOXMAN_ANKLE_UP * BOXMAN_SUB);
				CHECK(p.foot[i].z <= (BOXMAN_ANKLE_UP + 3) * BOXMAN_SUB);
			}
			low = p.hand[1].z < low ? p.hand[1].z : low;
			high = p.hand[1].z > high ? p.hand[1].z : high;
			left = p.foot[0].x < left ? p.foot[0].x : left;
			right = p.foot[0].x > right ? p.foot[0].x : right;
			if (frame == 100)
				hands[look][0] = p.hand[0], hands[look][1] = p.hand[1];
		}
		CHECK(high - low >= BOXMAN_SUB / 2); // breathing
		CHECK(right - left >= 2 * BOXMAN_SUB); // their weight from foot to foot
	}
	for (int a = 0; a < FIGHT_LOOKS; ++a)
		for (int c = a + 1; c < FIGHT_LOOKS; ++c)
			CHECK(hands[a][0].x != hands[c][0].x || hands[a][0].y != hands[c][0].y || hands[a][1].x != hands[c][1].x ||
				  hands[a][1].y != hands[c][1].y || hands[a][1].z != hands[c][1].z);
	{
		boxman_pose p;

		boxman_pose_idle(&p, FIGHT_LOOK_TERRY, 80);
		CHECK(p.hand[1].z >= 63 * BOXMAN_SUB && p.head_nod < 0); // drawing on it
		boxman_pose_idle(&p, FIGHT_LOOK_ZHOU, 0);
		CHECK(p.hand[0].y < 0 && p.hand[1].y < 0);
		boxman_pose_idle(&p, FIGHT_LOOK_DUNC, 0);
		CHECK(p.hand[0].x > 0 && p.hand[1].x < 0); // (each hand on the other side)
	}
}

// Each their own guard: no two looks' hands and hips the same; Kieran's on his toes, chin down
static void each_squares_up_their_own_way(void)
{
	static const fight_fighter *const who[FIGHT_LOOKS] = {&fight_jamie, &fight_shaz, &fight_kieran,
														  &fight_terry, &fight_dunc, &fight_zhou};
	boxman_pose guard[FIGHT_LOOKS];

	for (int look = 0; look < FIGHT_LOOKS; ++look)
	{
		fight f;
		boxman b;
		boxman_point j[BOXMAN_JOINTS];

		fight_init(&f, &fight_jamie, who[look], -220, 220, 1u);
		f.phase = FIGHT_ON;
		boxman_pose_fight(&guard[look], &f, 1, 0);
		boxman_init(&b);
		boxman_ease(&b, &guard[look], 1);
		boxman_joints(&b, j);
		check_bones(j);
	}
	for (int a = 0; a < FIGHT_LOOKS; ++a)
		for (int c = a + 1; c < FIGHT_LOOKS; ++c)
			CHECK(guard[a].hand[0].y != guard[c].hand[0].y || guard[a].hand[0].z != guard[c].hand[0].z ||
				  guard[a].pelvis_z != guard[c].pelvis_z);
	CHECK(guard[FIGHT_LOOK_KIERAN].toe_drop[0] > 0 && guard[FIGHT_LOOK_KIERAN].head_nod > guard[FIGHT_LOOK_TERRY].head_nod);
	CHECK(guard[FIGHT_LOOK_TERRY].hand[0].z < guard[FIGHT_LOOK_KIERAN].hand[0].z); // a brawler's low guard
}

/*
 * Turning to look: the way to something ahead, to the left, behind (within a degree); a head
 * turned no further than a head goes, not at all for something behind or far off; hit, the head
 * snaps back
 */
static void he_turns_his_head_to_look(void)
{
	static const int ways[][3] = {{100, 0, 0},		{100, 100, 0x2000}, {0, 100, 0x4000}, {-100, 100, 0x6000},
								  {-100, 0, 0x8000}, {100, -100, -0x2000}, {0, -100, -0x4000}, {300, 100, 3236}};
	boxman_pose p;
	fight f;

	for (unsigned int i = 0; i < sizeof(ways) / sizeof(ways[0]); ++i)
	{
		const int turn = boxman_turn_to(ways[i][0], ways[i][1]);

		CHECK(turn - ways[i][2] <= 182 && ways[i][2] - turn <= 182);
	}
	boxman_pose_stand(&p);
	boxman_look_at(&p, 100, 40);
	CHECK(p.head_turn > 0x0F00 && p.head_turn < 0x1100);
	boxman_look_at(&p, 10, 100);
	CHECK_EQ(BOXMAN_LOOK_MOST, p.head_turn);
	boxman_look_at(&p, 20, -100);
	CHECK_EQ(-BOXMAN_LOOK_MOST, p.head_turn);
	p.head_turn = 0;
	boxman_look_at(&p, -100, 10); // behind him
	CHECK_EQ(0, p.head_turn);
	boxman_look_at(&p, BOXMAN_LOOK_FAR + 10, 0); // too far
	CHECK_EQ(0, p.head_turn);
	fight_init(&f, &fight_jamie, &fight_shaz, -220, 220, 1u);
	f.phase = FIGHT_ON;
	f.side[0].state = FIGHT_HURT;
	f.side[1].move = FIGHT_HOOK;
	boxman_pose_fight(&p, &f, 0, 0);
	CHECK(p.head_nod < 0 && p.head_turn < 0);
}

void run_boxman_tests(void)
{
	RUN(each_stands_about_their_own_way);
	RUN(each_squares_up_their_own_way);
	RUN(he_turns_his_head_to_look);
	RUN(he_stands_on_the_ground);
	RUN(bones_never_stretch);
	RUN(walking_swings_the_legs);
	RUN(his_feet_dont_slide);
	RUN(arms_swing_like_a_walkers);
	RUN(he_rises_and_falls_heel_to_toe);
	RUN(on_stairs_each_foot_on_its_tread);
	RUN(a_jab_reaches_out);
	RUN(down_he_lies_flat);
	RUN(easing_gets_there);
}
