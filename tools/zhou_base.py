#!/usr/bin/env python3
"""
Zhou's body from a base mesh (tools/zhou_base/SOURCE.md: "Low-poly human male", OpenGameArt, CC0):
a modeller's human body, in place of the rings make_zhou.py built it from (the user, 2026-12-01:
"The body is still a barrel and not human. Look only for open source models you can use to base the
structure on").

The base stands in a T-pose, 17.3 units tall, facing +Z. Zhou's skeleton (make_zhou.py's J) stands
with his arms down, ~79 units tall, facing -Z. So the base is:

  1. scaled (SCALE) and turned half round (to face -Z);
  2. posed onto his skeleton: each limb's part moved by its bone, from the base's joint (BASE_J) to
     his (J): turned the shortest way from the base's bone to his, and stretched along it to his
     bone's length. Near a joint a point is moved part by each bone (a smooth step between them:
     linear blend skinning, done once here on the PC), so a shoulder rounds as the arm comes down
     from the T, instead of folding;
  3. whole: its head and its hands are his too (the user, 2026-12-01: "I didn't mean only the body
     to change, I meant the whole model"). Before, his head and hands were make_zhou.py's own rings
     on the base's body: two styles of modelling meeting at the neck and the wrists;
  4. given one bone a point (jo moves a point by one bone, and by up to half its parent near the
     pivot: model_format.md, "SKIN"), cut at the joints: the loop at a joint goes to the bone below
     (the hand's fingers, from the knuckles, on a bone of their own: a fist or an open palm);
  5. dressed, by the body's own polygons (no clothes laid over a body under them: what's under
     cloth is never there to show through, and VDP1 has no z-buffer to sort two skins one in front
     of the other). A thin jacket, the Tang suit's (tangzhuang): the body a little out along its
     normals, smoothed so the muscles go, to the hip; the sleeves close to the arm, turned back pale
     at the wrist; loose trousers; cloth shoes. Each colour's edge on one of the base's own edge
     loops (a ring of polygons: a waist, a wrist), never across polygons.

Nothing here runs on the Saturn: make_zhou.py calls body() and builds the model from what it gives.
numpy only (the OBJ beside this file is the base already out of Blender: blend_to_obj.py).
"""
import math
import os

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
BASE_OBJ = os.path.join(HERE, 'zhou_base', 'human_male_tpose.obj')

SCALE = 4.58    # the base's height (17.34) to his (79.4 at the crown)

# The base's joints (its own units, as it stands: T-pose, facing +Z), his right side (+X): measured
# from its cross-sections (the arm's middle along it, where the hand widens out, the legs' middles).
# The left is the same mirrored (the base is symmetric: a Mirror modifier)
BASE_J = {
    'arm': (1.95, 14.02, -0.40), 'fore': (4.76, 13.98, -0.35), 'hand': (7.25, 13.95, -0.25),
    'tip': (8.78, 14.03, -0.35),     # the middle finger's end (the hand: a mitten, the thumb its own)
    'thigh': (0.82, 8.50, 0.20), 'shin': (0.80, 4.65, 0.25), 'foot': (0.72, 0.95, 0.15), 'toe': (0.75, 0.20, 1.90),
}

HIPS_TOP = 45.5       # (his units) the torso's bones by height: hips under this,
WAIST_TOP = 49.5      #   the waist to here,
LAPEL_TOP = 56.0      #   the jacket's front (a lagging bone: cloth) to here, the chest above
NECK_FROM = 65.0      # the neck from here (and within NECK_HALF of the middle: the shoulders aren't)
NECK_HALF = 4.3
HEAD_FROM = 68.6      # the head (its bone) from here: the jaw's underside up
COLLAR_TOP = 67.3     # the stand collar: the neck's polygons with their middle under this
HEM = 39.5            # the jacket's hem: a polygon's middle under it is the trousers'
CUFF_FROM = 0.70      # the sleeve's turned-back cuff: the base's ring of polygons from 0.73 down the forearm
                      # to the wrist's loop (0.83)
KNUCKLE_X = 7.95      # (the base's units) the fingers from here out, above the thumb (y over 13.88)


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def unit(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


def shortest(a, b):
    a, b = unit(a), unit(b)
    v = np.cross(a, b)
    c = float(np.dot(a, b))
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)


def twist(q):
    """jo_model.py's quad_twist(): the corner farthest from the plane of the 3 others, over the
    longest diagonal (0 flat). Over 0.15 the converter cuts the quad in two"""
    q = np.asarray(q, float)
    v = q[1:] - q[0]
    det = abs(float(np.dot(v[0], np.cross(v[1], v[2]))))
    if det < 1e-12:
        return 0.0
    areas = [np.linalg.norm(np.cross(q[(k + 2) % 4] - q[(k + 1) % 4], q[(k + 3) % 4] - q[(k + 1) % 4])) for k in range(4)]
    largest = max(areas)
    diagonal = max(np.linalg.norm(q[2] - q[0]), np.linalg.norm(q[3] - q[1]))
    if largest < 1e-12 or diagonal < 1e-12:
        return 0.0
    return det / min(a for a in areas if a >= largest / 20.0) / diagonal   # (TWIST_FLAT_TRIANGLE)


def load():
    pts, faces = [], []
    for line in open(BASE_OBJ):
        w = line.split()
        if not w:
            continue
        if w[0] == 'v':
            pts.append([float(x) for x in w[1:4]])
        elif w[0] == 'f':
            faces.append([int(x.split('/')[0]) - 1 for x in w[1:]])
    return np.array(pts), faces


def turned(p):
    """The base's units and facing to his: scaled, and half round about the upright (x, z negated)"""
    p = np.asarray(p, float) * SCALE
    return np.array((-p[0], p[1], -p[2])) if p.ndim == 1 else p * np.array((-1.0, 1.0, -1.0))


class Bone:
    """A limb's bone, from the base's joint a to b, onto his a2 to b2: turned the shortest way and
    stretched along it"""
    def __init__(self, a, b, a2, b2):
        self.a, self.a2 = np.asarray(a, float), np.asarray(a2, float)
        d, d2 = np.asarray(b, float) - self.a, np.asarray(b2, float) - self.a2
        self.len, self.len2 = np.linalg.norm(d), np.linalg.norm(d2)
        self.d = unit(d)
        self.turn = shortest(d, d2)

    def along(self, p):
        """How far along the base's bone a point is (0 at a, 1 at b)"""
        return float(np.dot(p - self.a, self.d)) / self.len

    def move(self, p):
        q = p - self.a
        t = np.dot(q, self.d)
        q = q + self.d * t * (self.len2 / self.len - 1)   # (stretched along the bone, not across)
        return self.a2 + self.turn @ q


def body(J):
    """The base posed onto his joints J (make_zhou.py's, his units). Returns points (n x 3), each
    point's bone (a name: make_zhou's groups), faces [(material, [4 point indices])] turned as the
    base's are, and each point's normal. A closed skin: no open loops left to join"""
    P0, F0 = load()
    P = turned(P0)
    bj = {}
    for side, sx in (('r', 1.0), ('l', -1.0)):
        for k, v in BASE_J.items():
            # (his right is +X; the base turned half round has its right at -X: its +X side is his left)
            bj[k + '_' + side] = turned(np.array((-sx * v[0], v[1], v[2])))
    J = {k: np.asarray(v, float) for k, v in J.items()}
    bones = {}
    for s in 'rl':
        bones['arm_' + s] = Bone(bj['arm_' + s], bj['fore_' + s], J['arm_' + s], J['fore_' + s])
        bones['fore_' + s] = Bone(bj['fore_' + s], bj['hand_' + s], J['fore_' + s], J['hand_' + s])
        bones['hand_' + s] = Bone(bj['hand_' + s], bj['tip_' + s], J['hand_' + s], J['tip_' + s])
        bones['thigh_' + s] = Bone(bj['thigh_' + s], bj['shin_' + s], J['thigh_' + s], J['shin_' + s])
        bones['shin_' + s] = Bone(bj['shin_' + s], bj['foot_' + s], J['shin_' + s], J['foot_' + s])
        bones['foot_' + s] = Bone(bj['foot_' + s], bj['toe_' + s], J['foot_' + s], J['toe_' + s])

    out = np.zeros_like(P)
    owner = []
    fore_t = np.zeros(len(P))     # how far down the forearm (0 at the elbow, 1 at the wrist): the cuff
    for i, p in enumerate(P):
        s = 'r' if p[0] > 0 else 'l'
        moved, bone = p.copy(), None
        arm, fore, hand = bones['arm_' + s], bones['fore_' + s], bones['hand_' + s]
        thigh, shin, foot = bones['thigh_' + s], bones['shin_' + s], bones['foot_' + s]
        if p[1] > 12.0 * SCALE and abs(p[0]) > 1.2 * SCALE:
            # The arm's chain: by how far along the base's arm (the T: straight out). The shoulder
            # blends from the body (unmoved) to the arm across ~4 units; the elbow across ~2.5, the
            # wrist across ~1.5
            t = arm.along(p)
            w_arm = smooth((t + 0.12) / 0.32)
            w_fore = smooth((fore.along(p) + 0.10) / 0.20)
            w_hand = smooth((hand.along(p) + 0.10) / 0.20)
            on_arm = (arm.move(p) * (1 - w_fore) + fore.move(p) * w_fore) * (1 - w_hand) + hand.move(p) * w_hand
            moved = p * (1 - w_arm) + on_arm * w_arm
            fore_t[i] = fore.along(p)
            if fore.along(p) < -0.02:
                bone = 'chest' if t < 0.08 else 'arm_' + s
            elif hand.along(p) < 0.0:
                bone = 'fore_' + s
            else:
                # The hand: the palm and the thumb its bone; the fingers, from the knuckles' ring out
                # (above the thumb, which lies under them in the T), the fingers' bone
                q = P0[i]
                bone = 'fing_' + s if abs(q[0]) >= KNUCKLE_X and q[1] > 13.88 else 'hand_' + s
        elif p[1] < 9.4 * SCALE and abs(p[0]) > 0.03 * SCALE:
            # The leg's chain: by height. The hip blends from the body to the thigh, the knee and the
            # ankle from bone to bone
            w_th = smooth((thigh.a[1] + 3.0 - p[1]) / 6.0)
            w_sh = smooth((shin.a[1] + 1.5 - p[1]) / 3.0)
            w_ft = smooth((foot.a[1] + 1.2 - p[1]) / 2.4)
            on_leg = (thigh.move(p) * (1 - w_sh) + shin.move(p) * w_sh) * (1 - w_ft) + foot.move(p) * w_ft
            moved = p * (1 - w_th) + on_leg * w_th
            bone = 'hips' if p[1] > thigh.a[1] - 1.0 else ('thigh_' + s if p[1] > shin.a[1] - 0.6 else
                                                           ('shin_' + s if p[1] > foot.a[1] + 0.3 else 'foot_' + s))
        out[i] = moved
        if bone is None:
            y = moved[1]
            bone = ('head' if y > HEAD_FROM else 'neck' if y > NECK_FROM and abs(moved[0]) < NECK_HALF else
                    'chest' if y > LAPEL_TOP else 'lapel' if y > WAIST_TOP else 'waist' if y > HIPS_TOP else 'hips')
        owner.append(bone)
    kept = [list(f) for f in F0]

    near = {}
    for f in kept:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            near.setdefault(a, set()).add(b)
            near.setdefault(b, set()).add(a)
    # Cotton over the torso: the muscles' detail (pecs, abs) smoothed away, the shape kept (Taubin's
    # smoothing: each pass a step in toward the neighbours' middle, then a slightly bigger step back
    # out: the detail goes, the volume stays. Three plain steps of 0.45 left the pecs and the abs,
    # the user: "currently a naked torso with cloth flaps", 2026-12-01). The neck's points stay
    torso = {'hips', 'waist', 'chest', 'lapel'}
    # (30 passes: at 12, lit from the front, the pecs' shelf still showed through the black jacket)
    for _ in range(30):
        for step in (0.5, -0.53):
            moved = out.copy()
            for i, n in near.items():
                if owner[i] in torso:
                    moved[i] = out[i] + (np.mean([out[j] for j in n], axis=0) - out[i]) * step
            out = moved

    # The jacket falls straight from the chest to the hem (it hangs from the shoulders: a body's
    # waist doesn't show through it). Each torso point under the chest out a little from the body's
    # middle (x, z): 5 % (12 %, with the tunic's flaps over it, read as a barrel)
    axis_z = float(np.mean([out[i][2] for i in range(len(out)) if owner[i] in torso]))
    for i in range(len(out)):
        if owner[i] in torso:
            k = 1.0 + 0.05 * smooth((58.0 - out[i][1]) / 6.0)
            out[i] = np.array((out[i][0] * k, out[i][1], axis_z + (out[i][2] - axis_z) * k))

    # Dressed, thin (the jacket is light cotton or silk: the body's shape shows through it, the user
    # asked for "thin", 2026-12-01). Before, the tunic hung out from the chest (a drape) and the
    # sleeves widened to the cuff: with the flaps, it read as a barrel
    normals = np.zeros_like(out)
    for f in kept:
        q = out[f]
        n = np.cross(q[2] - q[0], q[3] - q[1] if len(f) == 4 else q[1] - q[0])
        for i in f:
            normals[i] += n
    normals = np.array([unit(n) for n in normals])
    for i, p in enumerate(out):
        b = owner[i]
        if b in torso:
            out[i] = p + normals[i] * 0.45
        elif b == 'neck' and p[1] < COLLAR_TOP + 0.5:
            out[i] = p + normals[i] * 0.4   # (the collar stands off the neck: its top edge a lip)
        elif b.startswith(('arm_', 'fore_')):
            # (a little looser toward the wrist, and back to the arm where the hand begins)
            t = min(1.0, max(0.0, fore_t[i]))
            out[i] = p + normals[i] * (0.35 + 0.35 * t) * (1.0 - smooth((fore_t[i] - 1.0) / 0.08))
        elif b.startswith('thigh_'):
            out[i] = p + normals[i] * 1.5
        elif b.startswith('shin_'):
            # (loose trousers, full to below the knee, gathered in over the ankle: the shoe's top)
            out[i] = p + normals[i] * (0.3 + 1.1 * smooth((p[1] - 7.0) / 10.0))

    # Flat quads: VDP1 draws a quad by lines from one edge to the opposite one, so a twisted quad is
    # a bow tie from some angles, and jo_model.py cuts each one over its limit (0.15) in two (88 of
    # the base's posed quads were: 88 polygons more a frame). Each twisted quad's corners are moved
    # part way to its best plane, all of them together, many times (planarizing): neighbours settle
    # between them
    for _ in range(150):
        push = np.zeros_like(out)
        count = np.zeros(len(out))
        for f in kept:
            if len(f) != 4 or twist(out[f]) < 0.08:
                continue
            q = out[f]
            c = q.mean(axis=0)
            n = np.linalg.svd(q - c)[2][2]          # (the plane's normal: the least spread way)
            for i, p in zip(f, q):
                push[i] -= n * float(np.dot(p - c, n))
                count[i] += 1
        if not count.any():
            break
        for i in range(len(out)):
            if count[i]:
                out[i] = out[i] + push[i] / count[i] * 0.5

    faces = []
    for f in kept:
        bs = [owner[i] for i in f]
        c = out[f].mean(axis=0)
        if any(b.startswith('foot_') for b in bs):
            mat = 'shoes'
        elif any(b.startswith(('hand_', 'fing_')) for b in bs):
            mat = 'skin'
        elif any(b.startswith('fore_') for b in bs):
            mat = 'cuff' if np.mean([fore_t[i] for i in f]) > CUFF_FROM else 'jacket'
        elif any(b in ('neck', 'head') for b in bs):
            mat = head_material(c, bs)
        elif any(b.startswith(('shin_', 'thigh_')) for b in bs) or c[1] < HEM:
            mat = 'pants'
        else:
            mat = 'jacket'
        faces.append((mat, list(f)))
    return out, owner, faces, {}, normals


def head_material(c, bs):
    """A head's or neck's polygon's colour by where its middle c is (his units: the face looks -Z):
    the hair, the eyes, the brows, the mouth, or the skin. Each on the base's own polygons: its
    face has edge loops round the eyes and the mouth"""
    x, y, z = c
    ax = abs(x)
    if y < COLLAR_TOP or 'chest' in bs:
        # The stand collar: the neck's lowest rings, stood a little off it (body()), and the long
        # polygons from the shoulders' tops up the sides of the neck (the base's trapezius)
        return 'collar'
    if all(b == 'neck' for b in bs) or y < HEAD_FROM:
        return 'skin'
    # The hair: short, black, swept back (the cut of the 1970s' kung fu films): above the forehead,
    # down over the back of the head to the nape, the ears left clear
    if y > 76.4 or (z > 1.4 and y > 72.0) or (ax > 3.2 and z > -1.0 and y > 75.0):
        return 'hair'
    if z < -2.8:
        # (the eyes and the brows: make_zhou.py's own small quads over the face, DECALS)
        if 71.0 < y < 71.9 and ax < 1.3:
            return 'lip'
    return 'skin'



if __name__ == '__main__':
    # A look at what it gives: python tools/zhou_base.py (prints the counts)
    import sys
    sys.path.insert(0, HERE)
    import make_zhou
    pts, owner, faces, loops, normals = body(make_zhou.J)
    for mat in ('eye', 'brow', 'lip'):
        print(mat, [tuple(np.round(pts[f].mean(axis=0), 1)) for m2, f in faces if m2 == mat])
    from collections import Counter
    used = sorted({i for _, f in faces for i in f})
    print('points used', len(used), 'faces', len(faces))
    print('by bone', Counter(owner[i] for i in used))
    print('by material', Counter(m for m, _ in faces))
    print('loops', {k: (len(v) if isinstance(v, list) else np.round(v, 1)) for k, v in loops.items()})
