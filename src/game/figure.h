#ifndef __FIGURE_H__
#define __FIGURE_H__

#include "boxman.h"

/*
 * York's people, shaped (the user, 2026-12-08: "Characters look very blocky, we need to make
 * them more human and less cartoon"): the box man's skeleton and poses (boxman.h), with a body
 * round them instead of his boxes. Each limb a tapered tube of six sides through rings at its
 * joints (a shoulder's, an elbow's, a wrist's), so it bends at the joint instead of two boxes
 * crossing there; the torso through the hips, the waist, the chest and the shoulders into the
 * neck; the hands and the shoes flatter boxes. Each face lit as the side of the tube it's on faces
 * (his front the brightest): round enough at a street's distance, a few faces a limb.
 *
 * The head (the user, 2026-12-10: "The people are still a bit blocky and not got much character
 * ... we may need to work on the face, hair and their clothes - along with animations", "a mix of
 * Shenmue and Virtua Fighter model styles. They must have distinct faces"): as the Saturn's
 * fighters were made, a few faces with the face painted on them (Virtua Fighter's 16 colours a
 * texture), its shape a man's in profile. Eight sides a ring, a corner at the front's middle,
 * through the chin, the mouth, the nose, the brow and the crown, a nose standing off it; each
 * row's two front faces a half of his face's picture (FIGURE_TEX_FACE_AT), the ears' on its sides.
 * It turns and nods on his neck (the pose's head_turn, head_nod). Each person's build their own
 * (figure_builds: their height, their shoulders and middle, their head's shape, their hair), and
 * their hair its own: spikes, a ponytail (FIGURE_STYLE_...), a few faces more.
 *
 * Pure C, unit-tested on the PC (tests/test_figure.c). york_draw.c makes its meshes from the
 * faces (figure_faces, once a style) and moves their corners each frame (figure_points).
 * Coordinates the box man's: his own, x BOXMAN_SUB (x to his right, y the way he faces, z up)
 */

// The rings: the spine's 7 (the crotch to the neck), each side's 9 (an arm's 4, a leg's 3, a
// shoe's 2), 6 corners each; then the head's 5 (the chin, the mouth, the nose, the brow, the
// crown), 8 corners each (from his right, counter-clockwise looking down: his right, the front
// right, the front's middle, the front left, his left, the back left, the back's middle, the back
// right); the top of his head; the nose's tip and its right and left nostrils
#define FIGURE_HEX_RINGS 25
#define FIGURE_HEAD_RINGS 5
#define FIGURE_RINGS (FIGURE_HEX_RINGS + FIGURE_HEAD_RINGS)
#define FIGURE_HEAD_FIRST (FIGURE_HEX_RINGS * 6)				 // head ring h's corner k: + 8h + k
#define FIGURE_TOP (FIGURE_HEAD_FIRST + FIGURE_HEAD_RINGS * 8) // the top of his head
#define FIGURE_NOSE (FIGURE_TOP + 1)							 // its tip, its right nostril, its left
#define FIGURE_POINTS (FIGURE_NOSE + 3)
#define FIGURE_FACES 170
// A hair style's corners and faces past those (figure_points, figure_faces), at most
#define FIGURE_STYLE_POINTS 9
#define FIGURE_STYLE_FACES 18
#define FIGURE_MOST_POINTS (FIGURE_POINTS + FIGURE_STYLE_POINTS)
#define FIGURE_MOST_FACES (FIGURE_FACES + FIGURE_STYLE_FACES)

enum
{
	FIGURE_STYLE_NONE,
	FIGURE_STYLE_SPIKES,   // six spikes standing up off his crown (Jamie's: bleached)
	FIGURE_STYLE_PONYTAIL, // tied back, hanging from the back of her head, swinging (Shaz's)
	FIGURE_STYLES
};

/*
 * What's painted on a face (york_draw.c gives each its picture, a person's own or one for all
 * tinted their colour): his face's halves, a row of it each (from the chin up: the chin and the
 * lower lip, the upper lip and the nostrils, the eyes and the nose's bridge, the forehead and the
 * hairline; the first half his right, on your left looking at him), his ears, his hair, his
 * jacket's front (low, the middle, high: a zip, pockets, a collar) and back (the middle, high), his
 * jeans' front
 */
enum
{
	FIGURE_TEX_NONE,
	FIGURE_TEX_FACE, // ... 8 of them: FIGURE_TEX_FACE_AT
	FIGURE_TEX_EAR_R = FIGURE_TEX_FACE + 8,
	FIGURE_TEX_EAR_L,
	FIGURE_TEX_HAIR,
	FIGURE_TEX_FRONT_LO,
	FIGURE_TEX_FRONT_MID,
	FIGURE_TEX_FRONT_HI,
	FIGURE_TEX_BACK_MID,
	FIGURE_TEX_BACK_HI,
	FIGURE_TEX_JEANS,
	FIGURE_TEX_SLOTS
};
#define FIGURE_TEX_FACE_AT(row, half) (FIGURE_TEX_FACE + 2 * (row) + (half))
#define FIGURE_FACE_ROWS 4

/*
 * A face: its corners (top left, top right, bottom right, bottom left as seen from outside: jo's
 * front face, so it's drawn one sided), what it's made of (BOXMAN_PART_...), what's painted on it
 * (FIGURE_TEX_...), its light (of 256) and its corners' (the same at a corner for every face round
 * it: VDP1's gouraud shading blends them across it), the two rings it's between (its inside's
 * between their middles; a hair style's: both FIGURE_RINGS, its inside its own), and on the head
 * where (its row, 4 the top, and its side: row x 8 + side; 0xFF not the head's: hair or skin as
 * the person's figure_build has it)
 */
typedef struct
{
	unsigned char corner[4];
	unsigned char part;
	unsigned char tex;
	unsigned char shade;
	unsigned char corner_shade[4];
	unsigned char ring_a, ring_b;
	unsigned char head;
} figure_face;
#define FIGURE_NOT_HEAD 0xFF

/*
 * A person's build: their size (x1024 of the box man's: all of them, york_draw.c scales their
 * corners), how wide their shoulders, chest, waist and hips, their arms and legs (x1024), their
 * head's shape (x BOXMAN_SUB more or less than a man's: the jaw's width, the chin forward, the
 * nose's length, the brow forward, the hair's depth over the brow and crown), their hair style
 * (FIGURE_STYLE_...) and where their hair is (bit k of row r, a face's head = r x 8 + k: its
 * sides from his right, counter-clockwise looking down; the crown's 4 faces bits 0..3 of
 * hair[4]). Hair on the jaw's a beard
 */
typedef struct
{
	short height;
	short shoulders, chest, waist, hips, arms, legs;
	signed char jaw, chin, nose, brow, hair_depth;
	unsigned char style;
	unsigned char hair[FIGURE_FACE_ROWS + 1];
} figure_build;
extern const figure_build figure_builds[FIGHT_LOOKS]; // (fight_fighter's look)
// A man's: his own build for the tests and anyone without a look of their own
extern const figure_build figure_plain;

// Whether a head face (its head) is hair or skin for a build; a far one (figure_far_faces: its head
// the first of the two it stands for), if both are
#define FIGURE_IS_HAIR(build, head) ((((build)->hair[(head) >> 3] >> ((head) & 7)) & 1) != 0)
#define FIGURE_FAR_IS_HAIR(build, head) ((((build)->hair[(head) >> 3] >> ((head) & 7)) & 3) == 3)

/*
 * The faces for a hair style: written into out (FIGURE_FACES, and the style's after them), their
 * count. points: room for FIGURE_MOST_POINTS, worked in (his standing pose's, which their light
 * comes from)
 */
int figure_faces(int style, figure_face *out, boxman_point *points);
// A style's own faces in groups (a spike's 3, the ponytail's 8): face i's (i from FIGURE_FACES on)
int figure_style_group(int style, int i);
/*
 * Far off, a lighter body (york_draw.c): each tube three sided, through every other corner of its
 * rings (a ring's corner k, even, is far corner 3 x ring + k / 2), the head's four (its corner k,
 * even: far 3 x FIGURE_HEX_RINGS + 4 x h + k / 2) and its top: every other corner of the whole's
 * (far i is near 2i). Its ends a face each, no nose, no hair style: half the faces, and half the
 * corners to turn. Lit the same way. points: room for FIGURE_MOST_POINTS
 */
#define FIGURE_FAR_POINTS (FIGURE_TOP / 2 + 1)
#define FIGURE_FAR_FACES 83
void figure_far_faces(figure_face *out, boxman_point *points);
// His corners for the pose now (FIGURE_POINTS, and his hair style's after them), and each ring's
// middle (FIGURE_RINGS) if centres isn't 0 (the tests)
void figure_points(const boxman *b, const figure_build *build, boxman_point *out, boxman_point *centres);
// How many corners a style has in all
#define FIGURE_POINTS_FOR(style)                                                                                       \
	((style) == FIGURE_STYLE_SPIKES ? FIGURE_POINTS + 6 : (style) == FIGURE_STYLE_PONYTAIL ? FIGURE_POINTS + 9 : FIGURE_POINTS)

#endif
