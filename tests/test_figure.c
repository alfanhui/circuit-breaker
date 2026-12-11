#include "test.h"
#include "../src/game/figure.h"

/*
 * York's people shaped (game/figure.h): every face faces out of him whatever he's doing and
 * whoever he is (so drawn one sided, his back's never a hole), every corner's used, he stands on
 * the ground as tall as the box man with a man's head on him (not a cartoon's), his face's picture
 * on the front of his head the right way up, his hair where his build has it, lit from above. Far
 * off, a lighter body the same: every other corner of his rings, fewer faces, all of them facing out
 */

static figure_face faces[FIGURE_MOST_FACES + 1], far[FIGURE_FAR_FACES + 1];
static boxman_point points[FIGURE_MOST_POINTS], centres[FIGURE_RINGS];
static int face_count;

static boxman_point minus(boxman_point a, boxman_point b)
{
	boxman_point p = {a.x - b.x, a.y - b.y, a.z - b.z};
	return p;
}

// A face's facing (jo's front: top left, top right, bottom right, bottom left, clockwise seen from
// in front; across its diagonals, as a long thin face's edges at a corner can't say) against a
// point inside: whether it faces in
static bool faces_inward(const boxman_point *all, const figure_face *f, boxman_point inside, int scale)
{
	const boxman_point p0 = all[scale * f->corner[0]], p1 = all[scale * f->corner[1]], p2 = all[scale * f->corner[2]],
					   p3 = all[scale * f->corner[3]];
	const boxman_point e1 = minus(p3, p1), e2 = minus(p2, p0);
	const long long nx = (long long)e1.y * e2.z - (long long)e1.z * e2.y;
	const long long ny = (long long)e1.z * e2.x - (long long)e1.x * e2.z;
	const long long nz = (long long)e1.x * e2.y - (long long)e1.y * e2.x;
	// From inside to the face's middle, x4
	const long long ox = (long long)(p0.x + p1.x + p2.x + p3.x) - 4 * inside.x;
	const long long oy = (long long)(p0.y + p1.y + p2.y + p3.y) - 4 * inside.y;
	const long long oz = (long long)(p0.z + p1.z + p2.z + p3.z) - 4 * inside.z;

	return nx * ox + ny * oy + nz * oz <= 0;
}

// The middle of a hair style's group of faces (its corners')
static boxman_point group_middle(int style, int group)
{
	boxman_point sum = {0, 0, 0};
	bool seen[FIGURE_MOST_POINTS] = {false};
	int n = 0;

	for (int i = FIGURE_FACES; i < face_count; ++i)
		if (figure_style_group(style, i) == group)
			for (int k = 0; k < 4; ++k)
				if (!seen[faces[i].corner[k]])
				{
					const boxman_point p = points[faces[i].corner[k]];

					seen[faces[i].corner[k]] = true;
					sum.x += p.x, sum.y += p.y, sum.z += p.z;
					++n;
				}
	sum.x /= n, sum.y /= n, sum.z /= n;
	return sum;
}

// How many of a style's faces (figure_faces just made them) face in, posed so, built so
static int faces_in(const boxman *b, const figure_build *build)
{
	int in = 0;

	figure_points(b, build, points, centres);
	for (int i = 0; i < face_count; ++i)
	{
		const figure_face *f = &faces[i];
		boxman_point inside;

		if (i >= FIGURE_FACES)
			inside = group_middle(build->style, figure_style_group(build->style, i));
		else
		{
			// (halfway between the rings' middles)
			const boxman_point a = centres[f->ring_a], c = centres[f->ring_b];

			inside.x = (a.x + c.x) / 2, inside.y = (a.y + c.y) / 2, inside.z = (a.z + c.z) / 2;
		}
		if (faces_inward(points, f, inside, 1))
			++in;
	}
	return in;
}

static int posed_faces_in(const boxman_pose *p, const figure_build *build)
{
	boxman b;

	boxman_init(&b);
	boxman_ease(&b, p, 1);
	return faces_in(&b, build);
}

/*
 * Every face out: each look's build and hair style, standing, walking, in their own guard, a jab
 * out, standing about their own way, their head turned and nodded as far as it goes, down on
 * their back
 */
static void he_is_all_faces_out(void)
{
	static const fight_fighter *const who[FIGHT_LOOKS] = {&fight_jamie, &fight_shaz, &fight_kieran,
														  &fight_terry, &fight_dunc, &fight_zhou};

	for (int look = 0; look < FIGHT_LOOKS; ++look)
	{
		const figure_build *build = &figure_builds[look];
		boxman b;
		boxman_pose p;
		fight f;

		face_count = figure_faces(build->style, faces, points);
		boxman_init(&b);
		CHECK_EQ(0, faces_in(&b, build));
		for (int stride = 0; stride < 0x10000; stride += 0x2000)
		{
			boxman_pose_walk(&p, stride, 1536);
			CHECK_EQ(0, posed_faces_in(&p, build));
		}
		fight_init(&f, &fight_jamie, who[look], -220, 220, 1u);
		f.phase = FIGHT_ON;
		boxman_pose_fight(&p, &f, 1, 0);
		CHECK_EQ(0, posed_faces_in(&p, build)); // their guard up
		f.side[1].state = FIGHT_STRIKE;
		f.side[1].move = FIGHT_JAB;
		f.side[1].startup = 6;
		f.side[1].timer = 7;
		boxman_pose_fight(&p, &f, 1, 0);
		CHECK_EQ(0, posed_faces_in(&p, build)); // a jab out
		for (int frame = 0; frame < 420; frame += 35)
		{
			boxman_pose_idle(&p, look, frame);
			CHECK_EQ(0, posed_faces_in(&p, build));
		}
		for (int turn = -BOXMAN_LOOK_MOST; turn <= BOXMAN_LOOK_MOST; turn += BOXMAN_LOOK_MOST)
			for (int nod = -0xC00; nod <= 0xC00; nod += 0xC00)
			{
				boxman_pose_stand(&p);
				p.head_turn = turn;
				p.head_nod = nod;
				CHECK_EQ(0, posed_faces_in(&p, build));
			}
		boxman_pose_down(&p);
		CHECK_EQ(0, posed_faces_in(&p, build)); // down on their back
	}
}

// Every face's corners his, every corner some face's; every face written, no more; a style's
// faces as many as it has
static void every_corner_is_used(void)
{
	static const int extra[FIGURE_STYLES] = {0, 18, 8};

	for (int style = 0; style < FIGURE_STYLES; ++style)
	{
		bool used[FIGURE_MOST_POINTS] = {false};
		const int corners = FIGURE_POINTS_FOR(style);

		for (int i = 0; i <= FIGURE_MOST_FACES; ++i)
			faces[i].part = 0xEE;
		face_count = figure_faces(style, faces, points);
		CHECK_EQ(FIGURE_FACES + extra[style], face_count);
		CHECK(face_count <= FIGURE_MOST_FACES);
		CHECK(corners <= FIGURE_MOST_POINTS + style - style);
		CHECK_EQ(0xEE, faces[face_count].part);
		for (int i = 0; i < face_count; ++i)
		{
			CHECK(faces[i].part < BOXMAN_PARTS);
			CHECK(faces[i].tex < FIGURE_TEX_SLOTS);
			CHECK(faces[i].ring_a <= FIGURE_RINGS && faces[i].ring_b <= FIGURE_RINGS);
			CHECK(faces[i].head == FIGURE_NOT_HEAD || faces[i].head < 8 * FIGURE_FACE_ROWS + 4);
			for (int k = 0; k < 4; ++k)
			{
				CHECK(faces[i].corner[k] < corners);
				if (faces[i].corner[k] < corners)
					used[faces[i].corner[k]] = true;
			}
		}
		for (int i = 0; i < corners; ++i)
			CHECK(used[i]);
	}
}

/*
 * What's painted where: each half of each row of his face's picture on one face, each ear on one,
 * his jacket's front and back each on one, his jeans on the front of each thigh and shin; a hair
 * style's faces all hair. His face's two halves side by side, his right (your left) first, the
 * right way up: a face's first corner its top left seen from in front of him
 */
static void his_pictures_where_they_go(void)
{
	int count[FIGURE_TEX_SLOTS] = {0};
	boxman b;

	face_count = figure_faces(FIGURE_STYLE_SPIKES, faces, points);
	for (int i = 0; i < face_count; ++i)
		++count[faces[i].tex];
	for (int r = 0; r < FIGURE_FACE_ROWS; ++r)
		for (int h = 0; h < 2; ++h)
			CHECK_EQ(1, count[FIGURE_TEX_FACE_AT(r, h)]);
	CHECK_EQ(1, count[FIGURE_TEX_EAR_R]);
	CHECK_EQ(1, count[FIGURE_TEX_EAR_L]);
	CHECK_EQ(1, count[FIGURE_TEX_FRONT_LO]);
	CHECK_EQ(1, count[FIGURE_TEX_FRONT_MID]);
	CHECK_EQ(1, count[FIGURE_TEX_FRONT_HI]);
	CHECK_EQ(1, count[FIGURE_TEX_BACK_MID]);
	CHECK_EQ(1, count[FIGURE_TEX_BACK_HI]);
	CHECK_EQ(4, count[FIGURE_TEX_JEANS]);
	CHECK_EQ(18, count[FIGURE_TEX_HAIR]); // (the spikes': the head's hair is the build's)
	boxman_init(&b);
	figure_points(&b, &figure_plain, points, centres);
	for (int i = 0; i < face_count; ++i)
	{
		const figure_face *f = &faces[i];
		const boxman_point tl = points[f->corner[0]], tr = points[f->corner[1]], br = points[f->corner[2]],
						   bl = points[f->corner[3]];

		if (f->tex >= FIGURE_TEX_FACE && f->tex < FIGURE_TEX_FACE + 8)
		{
			// Seen from in front (his right on your left): its top over its bottom, its left the
			// higher x; the first half his right of his nose
			const int half = (f->tex - FIGURE_TEX_FACE) & 1;

			CHECK(tl.z > bl.z && tr.z > br.z);
			CHECK(tl.x > tr.x && bl.x > br.x);
			CHECK(half == 0 ? tr.x == 0 && tl.x > 0 : tl.x == 0 && tr.x < 0);
			CHECK(tl.y > 0 && tr.y > 0);
		}
		if (f->tex == FIGURE_TEX_EAR_R)
			CHECK(tl.x > 0 && tr.x > 0 && tr.y > tl.y); // (seen from his right: the back on your left)
		if (f->tex == FIGURE_TEX_EAR_L)
			CHECK(tl.x < 0 && tr.x < 0 && tr.y < tl.y);
		if (f->tex == FIGURE_TEX_FRONT_MID)
			CHECK(tl.z > bl.z && tl.x > tr.x && tl.y > 0);
		if (f->tex == FIGURE_TEX_BACK_MID)
			CHECK(tl.z > bl.z && tl.x < tr.x && tl.y < 0);
		if (f->tex == FIGURE_TEX_JEANS) // (a leg's face upside down: its first corner low, on his left)
			CHECK(tl.z < bl.z && tl.x < tr.x && tl.y > 0);
	}
}

// Standing: his soles on the ground, the top of his head near the box man's crown, a head 6 to 8
// across and 9 to 12 from his chin to its top (a seventh or so of him), his nose out in front of
// his face, his shoulders wider than his hips
static void he_stands_like_a_man(void)
{
	boxman b;
	boxman_point j[BOXMAN_JOINTS];
	int low = 1 << 30, high = -(1 << 30), head_lo = 1 << 30, head_hi = -(1 << 30), chin = 1 << 30, front = -(1 << 30);

	boxman_init(&b);
	boxman_joints(&b, j);
	figure_points(&b, &figure_plain, points, centres);
	for (int i = 0; i < FIGURE_POINTS; ++i)
	{
		low = points[i].z < low ? points[i].z : low;
		high = points[i].z > high ? points[i].z : high;
	}
	CHECK(low >= -BOXMAN_SUB / 2 && low <= BOXMAN_SUB);
	CHECK(high >= j[BOXMAN_CROWN].z - 3 * BOXMAN_SUB && high <= j[BOXMAN_CROWN].z + BOXMAN_SUB);
	for (int i = FIGURE_HEAD_FIRST; i <= FIGURE_TOP; ++i)
	{
		head_lo = points[i].x < head_lo ? points[i].x : head_lo;
		head_hi = points[i].x > head_hi ? points[i].x : head_hi;
		chin = points[i].z < chin ? points[i].z : chin;
		front = points[i].y > front ? points[i].y : front;
	}
	CHECK(head_hi - head_lo >= 6 * BOXMAN_SUB && head_hi - head_lo <= 8 * BOXMAN_SUB);
	CHECK(high - chin >= 9 * BOXMAN_SUB && high - chin <= 12 * BOXMAN_SUB);
	CHECK(points[FIGURE_NOSE].y > front + BOXMAN_SUB / 2);
	CHECK(points[FIGURE_NOSE + 1].x > 0 && points[FIGURE_NOSE + 2].x < 0);
	CHECK(points[6 * 4].x > points[6 * 1].x); // the shoulders' ring wider than the hips'
}

// Each their own build: Dunc bigger than Shaz all over, Terry's belly out past his chest, Kieran's
// shoulders a boxer's; each look's shape not another's
static void each_their_own_build(void)
{
	boxman b;
	static boxman_point other[FIGURE_MOST_POINTS];

	boxman_init(&b);
	CHECK(figure_builds[FIGHT_LOOK_DUNC].height > figure_builds[FIGHT_LOOK_JAMIE].height);
	CHECK(figure_builds[FIGHT_LOOK_SHAZ].height < figure_builds[FIGHT_LOOK_JAMIE].height);
	figure_points(&b, &figure_builds[FIGHT_LOOK_DUNC], points, 0);
	figure_points(&b, &figure_builds[FIGHT_LOOK_SHAZ], other, 0);
	CHECK(points[6 * 4].x > other[6 * 4].x + BOXMAN_SUB); // the shoulders
	CHECK(points[6 * 2].x > other[6 * 2].x + BOXMAN_SUB); // the waist
	figure_points(&b, &figure_builds[FIGHT_LOOK_TERRY], points, 0);
	CHECK(points[6 * 2 + 1].y > other[6 * 2 + 1].y + BOXMAN_SUB / 2); // his belly, her waist
	for (int a = 0; a < FIGHT_LOOKS; ++a)
		for (int c = a + 1; c < FIGHT_LOOKS; ++c)
		{
			int differ = 0;

			figure_points(&b, &figure_builds[a], points, 0);
			figure_points(&b, &figure_builds[c], other, 0);
			for (int i = FIGURE_HEAD_FIRST; i < FIGURE_POINTS; ++i)
				differ += points[i].x != other[i].x || points[i].y != other[i].y || points[i].z != other[i].z;
			CHECK(differ > 10); // (their heads not the same shape)
		}
	// Their hair: Jamie's at the back of his head, not over his face; Dunc's head shaved, a beard
	// along his jaw; Terry's gone from his temples
	CHECK(FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_JAMIE], 2 * 8 + 6));
	CHECK(!FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_JAMIE], 2 * 8 + 1));
	CHECK(FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_JAMIE], 4 * 8 + 0));
	CHECK(!FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_DUNC], 4 * 8 + 0));
	CHECK(FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_DUNC], 0 * 8 + 0));
	CHECK(!FIGURE_IS_HAIR(&figure_builds[FIGHT_LOOK_TERRY], 3 * 8 + 0));
	for (int look = 0; look < FIGHT_LOOKS; ++look)
		for (int r = 0; r < FIGURE_FACE_ROWS; ++r)
			CHECK(!FIGURE_IS_HAIR(&figure_builds[look], 8 * r + 1) && !FIGURE_IS_HAIR(&figure_builds[look], 8 * r + 2));
}

// His head turns on his neck (to his left: his nose to -x) and nods (his chin down: his nose lower)
static void his_head_turns_and_nods(void)
{
	boxman b;
	boxman_pose p;
	boxman_point nose;

	boxman_init(&b);
	figure_points(&b, &figure_plain, points, 0);
	nose = points[FIGURE_NOSE];
	CHECK(nose.x == 0);
	boxman_pose_stand(&p);
	p.head_turn = BOXMAN_LOOK_MOST;
	boxman_ease(&b, &p, 1);
	figure_points(&b, &figure_plain, points, 0);
	CHECK(points[FIGURE_NOSE].x < -4 * BOXMAN_SUB);
	boxman_init(&b);
	boxman_pose_stand(&p);
	p.head_nod = 0xC00;
	boxman_ease(&b, &p, 1);
	figure_points(&b, &figure_plain, points, 0);
	CHECK(points[FIGURE_NOSE].z < nose.z - BOXMAN_SUB);
}

// Lit from above, a little from his right: the top of his head the brightest, his front brighter
// than his back, under his chin darker than both
static void his_light(void)
{
	const int crown = FIGURE_FACES - 6, under_chin = FIGURE_FACES - 48 + 1;

	face_count = figure_faces(FIGURE_STYLE_NONE, faces, points);
	CHECK_EQ(8 * 4 + 0, faces[crown].head);
	CHECK_EQ(FIGURE_NOT_HEAD, faces[under_chin].head);
	CHECK_EQ(BOXMAN_PART_JACKET, faces[6 * 3 + 1].part);
	CHECK(faces[crown].shade > faces[6 * 3 + 1].shade);		 // the top of his head, his chest
	CHECK(faces[6 * 3 + 1].shade > faces[6 * 3 + 4].shade);	 // his chest, his back
	CHECK(faces[under_chin].shade < faces[6 * 3 + 4].shade); // under his chin, his back
	CHECK(faces[6 * 3 + 0].shade > faces[6 * 3 + 2].shade);	 // his right (the light's), his left
	for (int i = 0; i < face_count; ++i)
		CHECK(faces[i].shade >= 90);
}

// Which ring a corner's on (the top and the nose: past the last)
static int ring_of(int corner)
{
	return corner < FIGURE_HEAD_FIRST ? corner / 6
		   : corner < FIGURE_TOP	  ? FIGURE_HEX_RINGS + (corner - FIGURE_HEAD_FIRST) / 8
									  : FIGURE_RINGS;
}

/*
 * Each corner's light the same for every face round it (no step at an edge once VDP1 blends them),
 * near its face's own (the mean of its corners' within 40 of it), the top of his head lighter than
 * under him
 */
static void his_light_blends_round_him(void)
{
	int caps = 0;

	face_count = figure_faces(FIGURE_STYLE_PONYTAIL, faces, points);
	for (int i = 0; i < face_count; ++i)
	{
		const figure_face *f = &faces[i];
		const int mean = (f->corner_shade[0] + f->corner_shade[1] + f->corner_shade[2] + f->corner_shade[3]) / 4;
		// (a cap closing a tube: its corners all its rim's, lit with the tube's sides as well)
		const bool cap = i < FIGURE_FACES && ring_of(f->corner[0]) == ring_of(f->corner[2]) &&
						 ring_of(f->corner[0]) == ring_of(f->corner[1]);

		if (!cap && i < FIGURE_FACES - 2)
			CHECK(mean - f->shade <= 40 && f->shade - mean <= 40);
		caps += cap;
		for (int k = 0; k < 4; ++k)
		{
			CHECK(f->corner_shade[k] >= 90);
			for (int j = 0; j < face_count; ++j)
				for (int m = 0; m < 4; ++m)
					if (faces[j].corner[m] == f->corner[k])
						CHECK_EQ(f->corner_shade[k], faces[j].corner_shade[m]);
		}
	}
	CHECK_EQ(18, caps); // the torso's foot, the hands', the shoes' 2 ends: 2 halves each; the crown's 4
	CHECK(faces[FIGURE_FACES - 6].corner_shade[3] > faces[6 * 6].corner_shade[3] + 20); // the top, under him
}

// The lighter body's faces facing in, in a pose (its corners every other one of the whole's; a
// face closing a tube's end a triangle, its last corner twice)
static int far_faces_in(const boxman *b)
{
	static boxman_point all[FIGURE_MOST_POINTS];
	int in = 0;

	figure_points(b, &figure_plain, all, centres);
	for (int i = 0; i < FIGURE_FAR_FACES; ++i)
	{
		const boxman_point a = centres[far[i].ring_a], c = centres[far[i].ring_b];
		const boxman_point inside = {(a.x + c.x) / 2, (a.y + c.y) / 2, (a.z + c.z) / 2};

		if (faces_inward(all, &far[i], inside, 2))
			++in;
	}
	return in;
}

/*
 * The lighter body: every face written (no more), half as many or fewer; its corners every other
 * one of the whole's (all of them used); each face facing out standing, walking and down; its head
 * four sided, each face's head the first of the two near ones it stands for; lit as the whole (the
 * top of his head brighter than under him)
 */
static void far_off_he_is_lighter(void)
{
	bool used[FIGURE_FAR_POINTS] = {false};
	boxman b;
	boxman_pose p;

	far[FIGURE_FAR_FACES].part = 0xEE;
	figure_far_faces(far, points);
	CHECK_EQ(0xEE, far[FIGURE_FAR_FACES].part);
	// (FIGURE_FAR_FACES at most half the whole's, its points every other one up to the top: checked
	// as the compiler builds it)
	{
		typedef char half_the_faces[2 * FIGURE_FAR_FACES <= FIGURE_FACES ? 1 : -1];
		typedef char up_to_the_top[FIGURE_TOP == 2 * (FIGURE_FAR_POINTS - 1) ? 1 : -1];
		half_the_faces h;
		up_to_the_top u;

		(void)h;
		(void)u;
	}
	for (int i = 0; i < FIGURE_FAR_FACES; ++i)
	{
		CHECK(far[i].part < BOXMAN_PARTS);
		CHECK(far[i].shade >= 90);
		CHECK(far[i].head == FIGURE_NOT_HEAD || (far[i].head & 1) == 0);
		for (int k = 0; k < 4; ++k)
		{
			CHECK(far[i].corner[k] < FIGURE_FAR_POINTS);
			CHECK(far[i].corner_shade[k] >= 90);
			if (far[i].corner[k] < FIGURE_FAR_POINTS)
				used[far[i].corner[k]] = true;
		}
	}
	for (int i = 0; i < FIGURE_FAR_POINTS; ++i)
		CHECK(used[i]);
	boxman_init(&b);
	CHECK_EQ(0, far_faces_in(&b));
	for (int stride = 0; stride < 0x10000; stride += 0x4000)
	{
		boxman_pose_walk(&p, stride, 1536);
		boxman_init(&b);
		boxman_ease(&b, &p, 1);
		CHECK_EQ(0, far_faces_in(&b));
	}
	boxman_pose_down(&p);
	boxman_init(&b);
	boxman_ease(&b, &p, 1);
	CHECK_EQ(0, far_faces_in(&b));
	CHECK_EQ(BOXMAN_PART_JACKET, far[3 * 3].part);
	CHECK(far[FIGURE_FAR_FACES - 1].shade > far[3 * 5].shade); // the top of his head, his collar's back
	CHECK(FIGURE_FAR_IS_HAIR(&figure_builds[FIGHT_LOOK_JAMIE], 2 * 8 + 6) == false);
	CHECK(FIGURE_FAR_IS_HAIR(&figure_builds[FIGHT_LOOK_JAMIE], 3 * 8 + 4));
}

void run_figure_tests(void)
{
	RUN(every_corner_is_used);
	RUN(he_is_all_faces_out);
	RUN(his_pictures_where_they_go);
	RUN(he_stands_like_a_man);
	RUN(each_their_own_build);
	RUN(his_head_turns_and_nods);
	RUN(his_light);
	RUN(his_light_blends_round_him);
	RUN(far_off_he_is_lighter);
}
