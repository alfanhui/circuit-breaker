#ifndef __BOXMAN_H__
#define __BOXMAN_H__

#include <stdbool.h>
#include "fight.h"

/*
 * York's people for the prototype (the user, 2026-12-08: the first fight and the walk):
 * box men. Twelve boxes on a skeleton (a torso, a head, two arms and two legs of two boxes each,
 * two boots), posed the way body.h poses Shh: each frame says where the hands and feet want to
 * be, they ease there, and the elbows and knees are worked out from them (two bones of known
 * lengths between a shoulder and a hand bend one way once you say which side the elbow's on). So
 * a move is a few points, not an animation, and every change of pose blends for free. The real
 * fighters come later from MakeHuman, as Zhou did (docs/CHARACTERS.md).
 *
 * Pure C, unit-tested on the PC (tests/test_boxman.c). york_draw.c builds the boxes round the
 * joints and draws them. Coordinates: the man's own, x BOXMAN_SUB: x to his right, y the way he
 * faces, z up from the ground under him. A unit's ~2.3 cm (walker.h): he's 77 tall
 */

#define BOXMAN_SUB 16

typedef struct
{
	int x, y, z;
} boxman_point;

enum
{
	BOXMAN_PELVIS,
	BOXMAN_NECK,
	BOXMAN_CROWN,
	BOXMAN_SHOULDER, // left ...
	BOXMAN_ELBOW,
	BOXMAN_HAND,
	BOXMAN_HIP,
	BOXMAN_KNEE,
	BOXMAN_ANKLE,
	BOXMAN_TOE,
	BOXMAN_SHOULDER_R, // ... and right, in the same order
	BOXMAN_ELBOW_R,
	BOXMAN_HAND_R,
	BOXMAN_HIP_R,
	BOXMAN_KNEE_R,
	BOXMAN_ANKLE_R,
	BOXMAN_TOE_R,
	BOXMAN_JOINTS
};
#define BOXMAN_SIDE (BOXMAN_SHOULDER_R - BOXMAN_SHOULDER)

// The bones' lengths (whole units)
#define BOXMAN_UPPER_ARM 13
#define BOXMAN_FOREARM 14
#define BOXMAN_THIGH 18
#define BOXMAN_SHIN 18
#define BOXMAN_TORSO 24
#define BOXMAN_HEAD 14
#define BOXMAN_FOOT 9
#define BOXMAN_ANKLE_UP 3 // the ankle's this far above the sole
#define BOXMAN_SHOULDERS 9
#define BOXMAN_HIPS 5

// What each box is made of: a skin colours each its own way
enum
{
	BOXMAN_PART_JACKET,
	BOXMAN_PART_LEGS,
	BOXMAN_PART_SKIN,
	BOXMAN_PART_HAIR,
	BOXMAN_PART_BOOTS,
	BOXMAN_PARTS
};

// A box: from one joint to another, its half width (across the man) and half depth, x BOXMAN_SUB
typedef struct
{
	unsigned char from, to;
	unsigned char half_width, half_depth;
	unsigned char part;
} boxman_box;
#define BOXMAN_BOXES 12
extern const boxman_box boxman_boxes[BOXMAN_BOXES];
// Each box's length (whole units): the depth's worked out across it without a square root
extern const unsigned char boxman_box_length[BOXMAN_BOXES];

// Where he's putting his hands and feet (his ankles), his pelvis's height, his lean (ANGLE, +
// forward) and how far he's tipped back about his feet (ANGLE: 0x4000 is lying on his back)
typedef struct
{
	boxman_point hand[2], foot[2]; // left, right
	int pelvis_z;
	int lean;
	int lie;
	int elbows_back; // 0..1024: how far his elbows bend back (a walk's, a run's) instead of down and out
	int toe_drop[2]; // how far each foot's toe is under its heel's level (x BOXMAN_SUB: its heel up; -, its toes up)
	int head_turn;	 // ANGLE: his head turned on his neck (+, to his left: game/figure.c)
	int head_nod;	 // ANGLE: his head nodded (+, his chin down)
	int sway;		 // his hair's swing: a ponytail's end this far to his right (x BOXMAN_SUB / 16)
} boxman_pose;

typedef struct
{
	boxman_pose now;
	bool posed; // false until the first ease: that one's there at once
} boxman;

void boxman_init(boxman *b);
// Eases b towards to: 1 / 2^shift of the way each step (the first, all the way)
void boxman_ease(boxman *b, const boxman_pose *to, int shift);
// The joints for the pose now, in his own coordinates (x BOXMAN_SUB)
void boxman_joints(const boxman *b, boxman_point joints[BOXMAN_JOINTS]);

// The poses. Standing about
void boxman_pose_stand(boxman_pose *p);
/*
 * Walking or running (the user, 2026-12-09: "Improve the walking animation of the character, arms
 * are all weird. use online sources to get it believable"): stride his stride's phase (ANGLE: a
 * step each half turn; at a quarter turn his left heel lands, at three quarters his right), speed
 * forwards x256 a step (walker.h). Past BOXMAN_RUN_FROM it's a run. Each foot lands
 * BOXMAN_WALK_SWING in front of his middle and leaves the ground BOXMAN_WALK_PUSH behind it
 * walking (less starting off, under BOXMAN_WALK_FULL), BOXMAN_RUN_SWING and BOXMAN_RUN_PUSH
 * running. As the studies of gait have it (boxman.c): each foot planted while it's down (on the
 * ground 60% of a stride walking, 38% running), landing heel first, its heel up before it goes;
 * his hips lowest as his weight goes from foot to foot; each arm swinging with the other side's
 * leg from the shoulder, its elbow never straight, bent most at the front of its swing
 */
#define BOXMAN_WALK_SWING 15
#define BOXMAN_WALK_PUSH 20
#define BOXMAN_RUN_SWING 12
#define BOXMAN_RUN_PUSH 22
#define BOXMAN_RUN_FROM 448
#define BOXMAN_WALK_FULL 192
void boxman_pose_walk(boxman_pose *p, int stride, int speed);
// How far his stride's phase goes on in a step at that speed: a foot on the ground goes back under
// him as fast as he goes on (planted, not sliding). Backwards, back
int boxman_stride_step(int speed);
/*
 * On a flight of steps (game/york.h, york_climb): each foot where the climb puts it, forward
 * of his middle and up from his body's height (x BOXMAN_SUB, a foot's sole); up, going up it (he
 * leans into it). Down to the lower foot, his arms against his legs
 */
void boxman_pose_steps(boxman_pose *p, const int foot_y[2], const int foot_z[2], bool up);
// In a fight: side's pose for the fight now, squared up their own way (their look's guard and
// stance, on their toes or flat footed). frame counts on (a breath, a struggle)
void boxman_pose_fight(boxman_pose *p, const fight *f, int side, int frame);
// Lying where he went down (a fighter beaten, left in the street)
void boxman_pose_down(boxman_pose *p);
/*
 * Standing about, each their own way (fight.h's FIGHT_LOOK_...; the user, 2026-12-10: "The
 * people are still a bit blocky and not got much character"): breathing, their weight going from
 * foot to foot, and what they do with their hands. Jamie a hand in his pocket, looking about;
 * Shaz a hand on her hip; Kieran loose, on his toes, rolling his neck; Terry smoking; Dunc his
 * arms folded, his chin up; Zhou straight, his hands behind his back. frame counts on (60 a second)
 */
void boxman_pose_idle(boxman_pose *p, int look, int frame);
/*
 * The way to turn to look at something this far ahead and this far to his left (any units):
 * ANGLE, + to his left
 */
int boxman_turn_to(int ahead, int left);
/*
 * His head turned to look at something (ahead and to his left, whole units: boxman_turn_to's), as
 * Shenmue's people do as you pass: as far round as a head goes (BOXMAN_LOOK_MOST); not if it's
 * further than BOXMAN_LOOK_FAR or behind him
 */
#define BOXMAN_LOOK_MOST 0x3000 // (~68 degrees)
#define BOXMAN_LOOK_FAR 360		// (~8 m)
void boxman_look_at(boxman_pose *p, int ahead, int left);

#endif
