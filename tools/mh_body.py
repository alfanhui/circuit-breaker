#!/usr/bin/env python3
"""
Zhou's body from MakeHuman (tools/zhou_mh/: zhou.blend, made by make_blend.py and edited in Blender;
export.py writes it posed into tools/zhou_mh/out). This reads what export.py wrote and gives
make_zhou.py the same as zhou_base.py did for the older base mesh:

  - each point's bone: from MakeHuman's own skin weights (its painted weights, not a guess by
    position), the bone below a joint taking the joint's ring (jo's skin then blends it with the
    bone above: make_zhou.py's "skin");
  - each polygon's colour: its material in Blender (jacket, skin, hair...);
  - the clothes' shape: they are the body's own polygons (no clothes laid over a body: VDP1 has no
    z-buffer to sort two skins), the jacket's smoothed (the muscles gone) and a little out, the
    sleeves and the trousers a little looser;
  - flat quads (VDP1 draws each quad flat: jo_model.py cuts a twisted one in two).

    python tools/mh_body.py     (prints the counts)
"""
import json
import os

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('ZHOU_MH_OUT', os.path.join(HERE, 'zhou_mh', 'out'))   # (another, to try an edit)

# A ring of points round a joint goes to the bone below if its mean weight on it is this or more
CHILD_WEIGHT = 0.25
DEPTH = {'hips': 0, 'waist': 1, 'lapel': 2, 'chest': 3, 'neck': 4, 'head': 5}
for _s in 'rl':
    DEPTH.update({'sh_' + _s: 4, 'arm_' + _s: 5, 'fore_' + _s: 6, 'hand_' + _s: 7, 'fing_' + _s: 8,
                  'thigh_' + _s: 1, 'shin_' + _s: 2, 'foot_' + _s: 3})
CLOTH = {'jacket', 'collar', 'cuff'}     # (the jacket's polygons: smoothed, out a little)


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def unit(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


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
    return det / min(a for a in areas if a >= largest / 20.0) / diagonal


def joints(out=None):
    """The skeleton at rest, as export.py measured it on the posed rig (character.py's J)"""
    return {k: tuple(v) for k, v in json.load(open(os.path.join(out or OUT, 'joints.json'))).items()}


def load(out=None):
    out = out or OUT
    pts, faces = [], []
    mat = None
    for line in open(os.path.join(out, 'body.obj')):
        w = line.split()
        if not w:
            continue
        if w[0] == 'v':
            pts.append([float(x) for x in w[1:4]])
        elif w[0] == 'usemtl':
            mat = w[1]
        elif w[0] == 'f':
            faces.append((mat, [int(x) - 1 for x in w[1:]]))
    return np.array(pts), faces, json.load(open(os.path.join(out, 'weights.json')))


PARENT = {'waist': 'hips', 'lapel': 'chest', 'chest': 'waist', 'neck': 'chest', 'head': 'neck'}
for _s in 'rl':
    PARENT.update({'sh_' + _s: 'chest', 'arm_' + _s: 'sh_' + _s, 'fore_' + _s: 'arm_' + _s, 'hand_' + _s: 'fore_' + _s,
                   'fing_' + _s: 'hand_' + _s, 'thigh_' + _s: 'hips', 'shin_' + _s: 'thigh_' + _s,
                   'foot_' + _s: 'shin_' + _s})


def ring_owners(pts, weights, J):
    """Each point's bone (jo moves a point by one). A point weighted to a bone and its parent (near
    a joint) is decided with the rest of its ring, not alone: the points of a ring round a joint
    have weights spread over a range (an elbow's ring: 0.17 to 0.35 on the forearm), and one
    threshold point by point split the ring between the two bones (and his left side from his
    right). So: the points weighted to the same bone and parent, in groups by how far along the
    bone they are (a gap of more than RING_GAP between two: another ring); a group goes to the
    bone if its points' mean weight on it is CHILD_WEIGHT or more, else to the parent"""
    owner = [max(w, key=w.get) for w in weights]
    # The shoulder (sh_): MakeHuman's clavicle weighs little anywhere (5 points a side at 0.4), so
    # by the heaviest it got 6 points and couldn't lift the top of the shoulder with the arm. A point
    # of the chest's or the neck's with SHOULDER_WEIGHT or more on it goes with the shoulder
    for i, w in enumerate(weights):
        for s in 'rl':
            if owner[i] in ('chest', 'neck') and w.get('sh_' + s, 0.0) >= SHOULDER_WEIGHT:
                owner[i] = 'sh_' + s
    pairs = {}
    for i, w in enumerate(weights):
        # (its two heaviest bones, each weighing something: a point on his middle has both arms at
        # 0.0, and a tie picked his left one)
        top = [b for b in sorted(w, key=w.get, reverse=True)[:2] if w[b] >= 0.05]
        if len(top) == 2:
            a, b = top
            child = a if PARENT.get(a) == b else b if PARENT.get(b) == a else None
            # (the hinges only: elbow, wrist, knuckles, knee, ankle. The shoulder, the hip and the
            # spine are spread over many bones' weights: their heaviest. The ring rule at the hip
            # took the whole pelvis onto the thighs, and jo's hips bone was left with no polygon)
            if child and child.startswith(('fore_', 'hand_', 'fing_', 'shin_', 'foot_')):
                pairs.setdefault(child, []).append(i)
    for child, ids in pairs.items():
        axis = unit(np.array(J.get('tip_' + child[-1], J[child])) - np.array(J[child])) \
            if child.startswith('fing_') else None
        pivot = np.array(J[child])
        if axis is None:
            below = [k for k, p in PARENT.items() if p == child and k in J]
            end = np.array(J[below[0]]) if below else pivot + np.array((0, 1.0, 0))
            axis = unit(end - pivot)
        along = sorted(ids, key=lambda i: float(np.dot(pts[i] - pivot, axis)))
        group = [along[0]]
        for i in along[1:] + [None]:
            if i is not None and float(np.dot(pts[i] - pts[group[-1]], axis)) <= RING_GAP:
                group.append(i)
                continue
            mean = float(np.mean([weights[g].get(child, 0.0) for g in group]))
            for g in group:
                owner[g] = child if mean >= CHILD_WEIGHT else PARENT[child]
            group = [i]
    return owner


RING_GAP = 0.8
SHOULDER_WEIGHT = 0.2    # (0.25: 9 points one side, 8 the other; 0.2: 13 each)


def body(J=None, out=None):
    """Returns points (n x 3), each point's bone, faces [(material, [4 point indices])], {} (no open
    loops) and each point's normal: what make_zhou.py builds his model from"""
    folder = out
    out, faces, weights = load(folder)
    owner = ring_owners(out, weights, J or joints(folder))
    # (his left and right: a symmetric body with a point on another bone one side bends differently
    # there. Said, not refused: an edit on one side only (a scar, an armband) is allowed)
    for b in sorted(set(owner)):
        if b.endswith('_r') and owner.count(b) != owner.count(b[:-1] + 'l'):
            print('  warning: %s has %d points, %s %d: his sides differ (an edit on one side, or its weights)' %
                  (b, owner.count(b), b[:-1] + 'l', owner.count(b[:-1] + 'l')))

    near = {}
    mats = {}
    for mat, f in faces:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            near.setdefault(a, set()).add(b)
            near.setdefault(b, set()).add(a)
            mats.setdefault(f[k], set()).add(mat)
    # The jacket's points (only the jacket's: its edges with the skin stay where they are)
    jacket = {i for i, m in mats.items() if m <= CLOTH and owner[i] in ('hips', 'waist', 'lapel', 'chest')}
    for _ in range(12):
        for step in (0.5, -0.53):   # (Taubin: the detail goes, the volume stays)
            moved = out.copy()
            for i in jacket:
                moved[i] = out[i] + (np.mean([out[j] for j in near[i]], axis=0) - out[i]) * step
            out = moved

    normals = np.zeros_like(out)
    for _, f in faces:
        q = out[f]
        n = np.cross(q[2] - q[0], q[3] - q[1])
        for i in f:
            normals[i] += n
    normals = np.array([unit(n) for n in normals])
    for i in range(len(out)):
        m = mats.get(i, set())
        if m <= CLOTH and owner[i] in ('hips', 'waist', 'lapel', 'chest'):
            out[i] = out[i] + normals[i] * 0.45
        elif m <= CLOTH and owner[i].startswith(('sh_', 'arm_', 'fore_')):
            out[i] = out[i] + normals[i] * 0.5            # (the sleeves, a little loose)
        elif m <= CLOTH and owner[i] == 'neck':
            out[i] = out[i] + normals[i] * 0.4            # (the stand collar, off the neck)
        elif m == {'pants'} and owner[i].startswith('thigh_'):
            out[i] = out[i] + normals[i] * 1.3            # (loose trousers)
        elif m == {'pants'} and owner[i].startswith('shin_'):
            out[i] = out[i] + normals[i] * (0.3 + 0.9 * smooth((out[i][1] - 7.0) / 10.0))

    # Flat quads (each twisted quad's corners toward its best plane, all together, many passes)
    for _ in range(150):
        push = np.zeros_like(out)
        count = np.zeros(len(out))
        for _, f in faces:
            if len(f) != 4 or twist(out[f]) < 0.08:
                continue
            q = out[f]
            c = q.mean(axis=0)
            n = np.linalg.svd(q - c)[2][2]
            for i, p in zip(f, q):
                push[i] -= n * float(np.dot(p - c, n))
                count[i] += 1
        if not count.any():
            break
        for i in range(len(out)):
            if count[i]:
                out[i] = out[i] + push[i] / count[i] * 0.5
    return out, owner, faces, {}, normals


if __name__ == '__main__':
    from collections import Counter
    pts, owner, faces, _, _ = body()
    print('points', len(pts), 'faces', len(faces))
    print('by bone', Counter(owner))
    print('by material', Counter(m for m, _ in faces))
    print('twisted over 0.15:', sum(1 for _, f in faces if twist(pts[f]) > 0.15))
