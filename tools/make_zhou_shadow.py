"""
Zhou's shadow model: cd/ZHOUSH.JOM, a stand-in for him made of one box per part of his body (his
upper arm, his shin, his head...), on the same skeleton as cd/ZHOU.JOM: the same bones, in the
same order, with the same pivots. kept_draw.c draws it in his pose (the pose jo works out for
ZHOU.JOM fits it bone for bone), squashed flat onto the floor along the light, in VDP2's shadow
colour: his silhouette on the floor, moving as he moves.

Why not his own model flattened? He's ~600 polygons, and each one costs the CPU its transform and
VDP1 a command, for a shape no one sees in detail: a shadow is only its outline. The boxes are
~80 polygons, half of them turned away and not drawn once flat (a box's sides cover its
outline twice over: the sides facing the light and the ones facing away; jo drops the ones whose corners turn
the wrong way on the screen), and nothing of them is lit (one colour, the shadow's).

Each box: the part's own points (the "v" lines under its group in tools/zhou/zhou.obj), its long
axis and two others from their spread (principal axes, below), as long and as wide as the points
reach along each. A box's corners stick out past a round limb, so its two thin sides are taken
in a little (ROUND): about the area of the round limb's outline.

Run after tools/make_zhou.py (which writes tools/zhou/zhou.obj and zhou.json): make_zhou.py runs it
at its end, so the two can't drift apart.

    python tools/make_zhou_shadow.py
"""
import json
import math
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
COMMON = os.path.join(PROJECT, '..', '..', 'Compiler', 'COMMON')
SOURCE = os.path.join(HERE, 'zhou')

# Parts with no box: the lapel lies on the chest (inside its box), the fingers are within a hand's
# reach of the hand's box and too thin to see on the floor
SKIP = {'lapel', 'fing_r', 'fing_l'}
ROUND = 0.88   # the thin sides taken in: a square round a circle is 4/pi of its area, a side sqrt of that


def read_groups(path):
    """{group: [points]} of an OBJ: the points ("v") declared under each "g" """
    groups, name = {}, None
    for line in open(path):
        w = line.split()
        if not w:
            continue
        if w[0] == 'g':
            name = w[1]
            groups.setdefault(name, [])
        elif w[0] == 'v' and name is not None:
            groups[name].append(tuple(float(x) for x in w[1:4]))
    return groups


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    n = math.sqrt(dot(v, v))
    return tuple(x / n for x in v)


def principal(points):
    """The middle of the points and their 3 axes, longest spread first: the covariance's eigenvectors,
    by power iteration (the first; then the second with the first taken out; the third across both)"""
    n = float(len(points))
    mid = tuple(sum(p[i] for p in points) / n for i in range(3))
    d = [sub(p, mid) for p in points]
    cov = [[sum(q[i] * q[j] for q in d) / n for j in range(3)] for i in range(3)]

    def power(skip):
        v = unit((0.31, 0.89, 0.33))   # (any start not along an axis)
        for _ in range(100):
            w = tuple(sum(cov[i][j] * v[j] for j in range(3)) for i in range(3))
            for s in skip:              # (the axes already found taken out)
                w = sub(w, tuple(dot(w, s) * x for x in s))
            v = unit(w)
        return v

    a = power([])
    b = power([a])
    return mid, (a, b, unit(cross(a, b)))


def box(points):
    """The 8 corners and 4 quads of a part's box (each quad's corners anticlockwise seen from outside: the
    OBJ's front face) and each quad's outward normal"""
    mid, axes = principal(points)
    lo, hi = [], []
    for k, ax in enumerate(axes):
        t = [dot(sub(p, mid), ax) for p in points]
        c, h = (min(t) + max(t)) / 2.0, (max(t) - min(t)) / 2.0
        if k > 0:
            h *= ROUND
        lo.append(c - h)
        hi.append(c + h)
    corners = []
    for i in range(8):
        e = [hi[k] if (i >> k) & 1 else lo[k] for k in range(3)]
        corners.append(tuple(mid[j] + sum(e[k] * axes[k][j] for k in range(3)) for j in range(3)))
    centre = tuple(sum(c[j] for c in corners) / 8.0 for j in range(3))
    faces = []
    # The 4 long sides: the corners with bit k clear or set, in a ring (k = 0, the ends, left open:
    # flat on the floor the long sides cover the box's whole outline, unless the light runs along
    # the part, which it never does steeply enough here. 2 of 6 faces fewer: VDP1's commands are
    # few, 955 a frame for everything, and he and the rain use most)
    for k in (1, 2):
        a, b = [j for j in range(3) if j != k]
        for side in (0, 1):
            ring = [(side << k) | (u << a) | (v << b) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))]
            p = [corners[i] for i in ring]
            normal = unit(cross(sub(p[1], p[0]), sub(p[3], p[0])))
            out = sub(tuple(sum(q[j] for q in p) / 4.0 for j in range(3)), centre)
            if dot(normal, out) < 0:     # (turned in: the other way round)
                ring.reverse()
                normal = tuple(-x for x in normal)
            faces.append((ring, normal))
    return corners, faces


def shadow_rig(rig, made):
    """The stand-in's skeleton: every bone of his, in order, with its parent and pivot. A bone with no
    box (made: the groups that have one) moves nothing ("group": null), but stays, so bone k here is
    bone k of ZHOU.JOM and his pose fits it. No animations (his pose comes from ZHOU.JOM), no skin"""
    bones = [dict(b, group=(b.get('group', b['name']) if b.get('group', b['name']) in made else None))
             for b in rig['bones']]
    return {'bones': bones, 'animations': [], 'skin': False}


def main():
    groups = read_groups(os.path.join(SOURCE, 'zhou.obj'))
    rig = json.load(open(os.path.join(SOURCE, 'zhou.json')))
    lines = ['# made by tools/make_zhou_shadow.py', 'mtllib zhou_shadow.mtl']
    count, quads, made = 0, 0, set()
    for b in rig['bones']:
        g = b.get('group', b['name'])
        if g is None or g in SKIP or not groups.get(g):
            continue
        corners, faces = box(groups[g])
        lines.append('g ' + g)
        for c in corners:
            lines.append('v %.4f %.4f %.4f' % c)
        for _, n in faces:
            lines.append('vn %.4f %.4f %.4f' % n)
        lines.append('usemtl shadow')
        for f, (ring, _) in enumerate(faces):
            lines.append('f ' + ' '.join('%d//%d' % (count + i + 1, quads + f + 1) for i in ring))
        count += 8
        quads += len(faces)
        made.add(g)
    shadow = shadow_rig(rig, made)
    obj = os.path.join(SOURCE, 'zhou_shadow.obj')
    open(obj, 'w', newline='\n').write('\n'.join(lines) + '\n')
    # One colour, unlit and flat: the shadow colour's put on it in the game (kept_draw.c), and a
    # light or gouraud over that colour would make it another (and VDP2 would show it)
    open(os.path.join(SOURCE, 'zhou_shadow.mtl'), 'w', newline='\n').write('newmtl shadow\nKd 0.5 0.5 0.5\njo_light 0\n')
    json.dump(shadow, open(os.path.join(SOURCE, 'zhou_shadow.json'), 'w', newline='\n'), indent=0)
    print('zhou_shadow: %d boxes, %d quads, %d bones' % (len(made), quads, len(shadow['bones'])))
    subprocess.check_call([sys.executable, os.path.join(COMMON, 'jo_model.py'), obj, '-o',
                           os.path.join(PROJECT, 'cd', 'ZHOUSH.JOM'), '--skeleton',
                           os.path.join(SOURCE, 'zhou_shadow.json')])


if __name__ == '__main__':
    main()
