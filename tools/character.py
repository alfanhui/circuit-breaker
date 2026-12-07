#!/usr/bin/env python3
"""
A character for jo, from its body to its model: what any character needs, whoever it is. A
character's own program (tools/make_zhou.py: Zhou Xuefeng) says who: its body (a MakeHuman body
exported from Blender: docs/CHARACTERS.md), its colours, anything laid over the body (Zhou's frog
buttons), and its moves (written as stances, or animated in Blender); this does the rest:

  - the model: the body's points and faces in jo's groups (one a bone), each corner's shade baked
    (gouraud), the OBJ and MTL (build_mesh, shade_points, write_obj);
  - the skeleton: the body's own joints (setup), the bones' turns for a pose solved by inverse
    kinematics, from where the feet stand and the hands strike (solve, two_bone; the shoulders
    shrug with the arms: shrug);
  - the moves written as stances (Form: feet that only move by a step or a pivot), sampled at 60 Hz,
    the cloth simulated on top (Chain), turned into jo's keys (keys_from), checked as jo will play
    them (check: no planted foot slides, no cloth bone jerks);
  - the moves animated in Blender (actions exported by its zhou_mh/actions.py), turned into keys
    the same way (blender_animation);
  - the rig's JSON and jo's own converter (build).

Conventions (jo_model.py's): OBJ axes, Y up, the model faces -Z; its right is +X. A bone turns about
its pivot by angles X, then Y, then Z of its parent (degrees: R = Rz Ry Rx). Units are the game's
(a unit's ~2.3 cm). Nothing here runs on the Saturn.
"""
import glob
import json
import math
import os
import subprocess
import sys

import numpy as np

import mh_body

HERE = os.path.dirname(os.path.abspath(__file__))


PROJECT = os.path.dirname(HERE)


COMMON = os.path.join(PROJECT, '..', '..', 'Compiler', 'COMMON')


# (the eyes and the mouth close MakeHuman's holes for them: tools/zhou_mh/make_blend.py)
MARK_FACES = {}                  # a base face's index -> its own points (build_mesh)


# ---------------------------------------------------------------------------------------------
# The skeleton at rest (OBJ axes). Shoulders ~17 units across (a man's ~39 cm), arms hanging a
# little out. The cloth's bones hang from the body's
# ---------------------------------------------------------------------------------------------
# The body's joints are its own: MakeHuman's skeleton, posed and measured by its export.py (the
# knuckles: the middle finger's root; the fingers' end: its tip), set by setup(). One bone for the
# four fingers together: at the distance you see a character from, a hand is ~8 pixels; what reads
# is a fist or an open palm, not one finger from the next
J = JA = PIVOT = FORE_AXIS = None
THIGH = SHIN = UPPER = FORE = ANKLE_Y = LOW = None
BODY = None          # the folder its export.py wrote (body.obj, weights.json, joints.json)
STYLE = {'colours': {}, 'unlit': set(), 'marks': set(), 'sort_min': set(), 'dual': set()}


def setup(body_dir, style):
    """Before anything else: the character's body (the folder its export.py wrote) and its style
    (colours: material -> (r, g, b) about half bright; unlit: not lit by jo (dark ones: lit, jo's
    light greys them); marks: the face's marks, points of their own; sort_min: laid over the body,
    sorted on their nearest point; dual: drawn from both sides)"""
    global J, JA, PIVOT, FORE_AXIS, THIGH, SHIN, UPPER, FORE, ANKLE_Y, LOW, BODY, BASE
    BODY = body_dir
    BASE = None
    BASE_INDEX.clear()
    MARK_POINTS.clear()
    MARK_FACES.clear()
    STYLE.update(style)
    J = mh_body.joints(body_dir)
    PIVOT = {k: np.array(v, float) for k, v in J.items()}
    JA = dict(PIVOT)
    FORE_AXIS = {s: unit(JA['hand_' + s] - JA['fore_' + s]) for s in 'rl'}
    THIGH = float(np.linalg.norm(JA['shin_r'] - JA['thigh_r']))
    SHIN = float(np.linalg.norm(JA['foot_r'] - JA['shin_r']))
    UPPER = float(np.linalg.norm(JA['fore_r'] - JA['arm_r']))
    FORE = float(np.linalg.norm(JA['hand_r'] - JA['fore_r']))
    ANKLE_Y = float(JA['foot_r'][1])
    LOW = float(JA['shin_r'][1]) + 1.0


BONES = [  # (name, parent): a parent before its children
    ('turn', None), ('hips', 'turn'), ('waist', 'hips'), ('chest', 'waist'), ('lapel', 'chest'), ('neck', 'chest'), ('head', 'neck'),
    ('sh_r', 'chest'), ('arm_r', 'sh_r'), ('fore_r', 'arm_r'), ('hand_r', 'fore_r'), ('fing_r', 'hand_r'),
    ('sh_l', 'chest'), ('arm_l', 'sh_l'), ('fore_l', 'arm_l'), ('hand_l', 'fore_l'), ('fing_l', 'hand_l'),
    ('leg_r', 'hips'), ('thigh_r', 'leg_r'), ('shin_r', 'thigh_r'), ('foot_r', 'shin_r'),
    ('leg_l', 'hips'), ('thigh_l', 'leg_l'), ('shin_l', 'thigh_l'), ('foot_l', 'shin_l'),
]


assert len(BONES) <= 32, 'jo: 32 bones at most'


PARENT = dict(BONES)








def unit(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


# ---------------------------------------------------------------------------------------------
# The mesh. Points are declared group by group (jo_model.py: a point belongs to the group it's
# declared in, and moves with that group's bone); a face may use points of groups declared before
# ---------------------------------------------------------------------------------------------
class Mesh:
    def __init__(self):
        self.groups = []      # (name, [point], [normal], [(material, [global point index])])
        self.count = 0
        self.all = []
        self.normals = []

    def group(self, name):
        self.groups.append((name, [], [], []))
        return self

    def point(self, p, n):
        g = self.groups[-1]
        g[1].append(np.array(p, float))
        g[2].append(unit(n))
        self.all.append(np.array(p, float))
        self.normals.append(unit(n))
        self.count += 1
        return self.count - 1

    def face(self, material, idx, uv=None, facing=None, group=None):
        """A face, turned so its front is the side its points' normals point to (OBJ: counterclockwise
        seen from the front): no part can come out inside out. uv: each corner's texture coordinates
        (jo maps a whole texture on each polygon: they only say which corner is its top left, u small
        and v big, so which way up it lies). facing: the way its front looks, where its points'
        normals don't say (a cap on the end of a finger: its points' normals look out sideways)"""
        if uv is None:
            uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)][:len(idx)] if len(idx) == 4 else \
                 [(0.0, 1.0), (1.0, 1.0), (0.5, 0.0)]
        pts = [self.all[i] for i in idx]
        geo = np.zeros(3)
        for k in range(len(pts)):   # Newell's normal: right for any polygon, even a bent quad
            a, b = pts[k], pts[(k + 1) % len(pts)]
            geo += np.array(((a[1] - b[1]) * (a[2] + b[2]), (a[2] - b[2]) * (a[0] + b[0]), (a[0] - b[0]) * (a[1] + b[1])))
        want = sum(self.normals[i] for i in idx) if facing is None else np.asarray(facing, float)
        if np.dot(geo, want) < 0:
            idx = list(idx)[::-1]
            uv = list(uv)[::-1]
        self.groups[-1 if group is None else group][3].append((material, list(idx), list(uv)))

    def centre(self, idx):
        return sum(self.all[i] for i in idx) / len(idx)


MARK_POINTS = {}   # the face's marks' own points (index -> material): shade_points leaves them be


def hand_axes(side):
    """A hand at rest, hanging: d down along it (wrist to fingertips), pn the way its palm looks (in,
    toward the thigh), ac across it (square to both: the axis the fingers curl about and the wrist
    bends about; on the right hand it points to the thumb's side, on the left away from it)"""
    sx = 1.0 if side == 'r' else -1.0
    d = unit(JA['tip_' + side] - JA['hand_' + side])
    pn = unit(np.array((-sx, 0.0, 0.0)) - d * np.dot((-sx, 0.0, 0.0), d))
    return d, pn, unit(np.cross(d, pn))


def gauss(x, w):
    return math.exp(-(x / w) ** 2)


BASE = None          # the body, from MakeHuman (mh_body.body): made once


BASE_INDEX = {}      # a base point's index -> its index in the Mesh


def base_body():
    global BASE
    if BASE is None:
        BASE = mh_body.body(J, BODY)
    return BASE


def declare_base(m, bone):
    """The base's points of a bone (the ones its kept faces use), into the current group"""
    pts, owner, faces, _, normals = base_body()
    # (a face's mark (an eye...) has its own copies: the base's points only it used aren't declared)
    used = sorted({i for mat, f in faces if mat not in STYLE['marks'] for i in f if owner[i] == bone})
    for i in used:
        BASE_INDEX[i] = m.point(pts[i], normals[i])


def newell(q):
    """A polygon's normal from its corners' order (right for a bent quad too)"""
    n = np.zeros(3)
    for k in range(len(q)):
        a, b = q[k], q[(k + 1) % len(q)]
        n += np.array(((a[1] - b[1]) * (a[2] + b[2]), (a[2] - b[2]) * (a[0] + b[0]), (a[0] - b[0]) * (a[1] + b[1])))
    return n


def nearest_owner(x, y):
    """The bone of the jacket's front point nearest (x, y): a frog button goes with the part of the
    body it's sewn on"""
    pts, owner, faces, _, _ = base_body()
    torso = [i for i in range(len(pts)) if owner[i] in ('hips', 'waist', 'chest', 'lapel') and pts[i][2] < 0]
    return owner[min(torso, key=lambda i: (pts[i][0] - x) ** 2 + (pts[i][1] - y) ** 2)]


def front_of(x, y, bones=('hips', 'waist', 'chest', 'lapel')):
    """How far forward (-z) the body's front is at (x, y): its faces of these bones (the jacket's,
    or the head's), a line along z through the point"""
    pts, owner, faces, _, _ = base_body()
    best = None
    for _, f in faces:
        if not all(owner[i] in bones for i in f):
            continue
        q = pts[f]
        for tri in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
            (ax, ay, az), (bx, by, bz), (cx, cy, cz) = tri
            d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if abs(d) < 1e-9:
                continue
            u = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d
            v = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d
            if u < 0 or v < 0 or u + v > 1:
                continue
            z = u * az + v * bz + (1 - u - v) * cz
            best = z if best is None else min(best, z)
    return best


def build_mesh(extras=None):
    """The model: the body's points declared bone by bone, in the bones' order (a face may only use
    points of the groups declared before its own: jo_model.py), its faces all at the end, each in
    the group of its last declared corner. extras(m, bone): a character's own polygons laid over
    the body (Zhou's frog buttons), called as each bone's points are declared; it returns
    [(material, [4 points], facing)], added to that bone's group"""
    m = Mesh()
    pts, owner, faces, _, normals = base_body()
    added = []
    for name, _ in BONES:
        if name in ('turn', 'leg_r', 'leg_l'):
            continue
        m.group(name)
        declare_base(m, name)
        if extras:
            added += [(mat, q, facing, len(m.groups) - 1) for mat, q, facing in extras(m, name)]
        if name == 'head':
            # The face's marks (eyes, brows, mouth): their own points, at the same places as the
            # face's. The face's shade, baked into the points round them, mustn't darken a mark (jo
            # merges points at the same place, but a polygon's corners keep their own gouraud)
            for k, (mat, f) in enumerate(faces):
                if mat in STYLE['marks']:
                    q = [m.point(pts[i], normals[i]) for i in f]
                    MARK_POINTS.update((i, mat) for i in q)
                    MARK_FACES[k] = q
    for mat, q, facing, group in added:
        m.face(mat, q, facing=facing, group=group)
    order = {g[0]: k for k, g in enumerate(m.groups)}

    # The body's faces, each in the group of its last declared corner, turned as the body has them
    for k, (mat, f) in enumerate(faces):
        q = MARK_FACES.get(k) or [BASE_INDEX[i] for i in f]
        group = max((owner[i] for i in f), key=lambda b: order[b])
        m.face(mat, q, facing=newell(pts[f]), group=order[group])
    return m


# ---------------------------------------------------------------------------------------------
# No textures. jo lights a textured polygon from both sides and only ever brighter (3d.c,
# jo_3d_apply_light: "Textured polygons are lit on both sides", and its gouraud table is replaced by
# the light's): textured cloth came out bright on the side away from the lamp, and a painted face
# (2026-11-30, 48 tiles) would have glowed whenever he turned his back to it. So every colour is a
# polygon's own, lit by jo, and shaded at its corners (shade_points): the face's marks are polygons
# of their own colour (build_mesh, MARKS)
# ---------------------------------------------------------------------------------------------
CLOTH_GROUPS = ('hips', 'waist', 'chest', 'lapel', 'sh_', 'arm_', 'fore_', 'thigh_', 'shin_')


SHADE_NEUTRAL = 16 / 31.0   # a corner's gouraud: 16 of 31 leaves the colour as it is


def shade_points(m):
    """Each point's shade (its gouraud: VDP1 blends it across the polygon, so neighbouring polygons
    meet smoothly, not as squares): only darker than the colour, never lighter (VDP1 doesn't clamp a
    gouraud: a channel over 31 wraps round to dark). Soft folds in the cloth (by the point's angle
    round its limb and its height: they wander), and the shade of the hollows: under the chin, the
    armpits, between the legs, inside the elbows. Baked once: they move with the body, the lamp's
    light (jo's) on top of them"""
    out = []
    index = -1
    for (name, pts, nrms, faces) in m.groups:
        for p, n in zip(pts, nrms):
            index += 1
            x, y, z = p
            if index in MARK_POINTS:
                # A mark of the face: its colour as it is, but the mouth's ends, lighter toward the
                # skin's (a gouraud above 16 brightens: safe on a dark colour, far from 31)
                lift = 0.0
                if MARK_POINTS[index] == 'lip':
                    lift = 7.0 * min(1.0, max(0.0, (abs(x) - 0.9) / 1.0))
                out.append(tuple((16.0 + lift * w) / 31.0 for w in (1.0, 0.9, 0.75)))
                continue
            dark = 0.0
            tint = (1.0, 1.0, 1.0)
            if name in ('head', 'neck'):
                # The face's own hollows are in the base's shape now (the sockets, under the nose,
                # the jaw): jo's light finds them. Only under the jaw darkened here (the lamp's above)
                ang = math.degrees(math.atan2(x, -(z - 0.3)))   # 0 ahead, 90 his right, 180 behind
                dark += 0.35 * gauss(y - (JA['neck'][1] + 2.6), 0.6) * gauss(abs(ang), 55.0)
            if name.startswith(CLOTH_GROUPS):
                a = math.atan2(n[2], n[0])
                fold = 0.5 + 0.5 * math.sin(3.0 * a + 0.55 * y + (1.3 if x > 0 else 0.0))
                dark += 0.20 * fold ** 2
            dark += 0.30 * math.exp(-((y - (JA['neck'][1] + 0.7)) / 1.4) ** 2) * (1.0 if z < 0.5 else 0.4)                 if name in ('neck', 'chest') else 0.0                                  # under the chin
            for sx in (1.0, -1.0):
                dark += 0.35 * math.exp(-(((x - (JA['arm_r'][0] - 1.0) * sx) ** 2 + (y - (JA['arm_r'][1] - 3.0)) ** 2 + z * z) / 6.0))   # armpits
            dark += 0.35 * math.exp(-((x * x + (y - (JA['hips'][1] - 5.0)) ** 2 + z * z) / 10.0))                 # between the legs
            if name.startswith('fore_') and n[2] < -0.3 and np.linalg.norm(p - JA['fore_' + name[-1]]) < 3.5:
                dark += 0.2                                                                   # inside the elbow
            if y < 6.0:
                dark += 0.15                                                                  # by the floor
            if name.startswith(('hand_', 'fing_')):
                # The palm's side a little darker than the back of the hand (it's cupped, in its own
                # shade), and the crease where the fingers fold
                _, pn, _ = hand_axes(name[-1])
                dark += 0.18 * max(0.0, float(np.dot(n, pn)))
                dark += 0.15 * gauss(float(np.linalg.norm(p - JA['fing_' + name[-1]])), 0.8)
            k = max(0.35, 1.0 - dark)
            out.append(tuple(SHADE_NEUTRAL * k * t for t in tint))
    return out


def write_obj(m, path):
    lines = ['# made by tools/character.py', 'mtllib %s' % os.path.basename(os.path.splitext(path)[0] + '.mtl')]
    vts, vt_count = [], [0]
    shades = iter(shade_points(m))
    for name, pts, nrms, faces in m.groups:
        lines.append('g ' + name)
        for p, n in zip(pts, nrms):
            c = next(shades)
            lines.append('v %.4f %.4f %.4f %.3f %.3f %.3f' % (p[0], p[1], p[2], c[0], c[1], c[2]))
            lines.append('vn %.4f %.4f %.4f' % tuple(n))
        last_mat = None
        for mat, idx, uv in faces:
            if mat != last_mat:
                lines.append('usemtl ' + mat)
                last_mat = mat
            for u, v in uv:
                lines.append('vt %.3f %.3f' % (u, v))
            vts.append(len(uv))
            n = len(uv)
            lines.append('f ' + ' '.join('%d/%d/%d' % (i + 1, vt_count[0] + j + 1, i + 1) for j, i in enumerate(idx)))
            vt_count[0] += n
    open(path, 'w', newline='\n').write('\n'.join(lines) + '\n')
    mtl = []
    used = {mat for g in m.groups for mat, _, _ in g[3]}
    for name in sorted(used):
        mtl += ['newmtl ' + name, 'Kd %.3f %.3f %.3f' % STYLE['colours'][name], 'jo_light %d' % (name not in STYLE['unlit'])]
        if name in STYLE['sort_min']:
            mtl.append('jo_sort min')   # (sorted on its nearest point: over the body it lies on)
        if name in STYLE['dual']:
            mtl.append('jo_dual 1')
    open(os.path.splitext(path)[0] + '.mtl', 'w', newline='\n').write('\n'.join(mtl) + '\n')


# ---------------------------------------------------------------------------------------------
# Rotations. R = Rz Ry Rx (jo's order), and back again
# ---------------------------------------------------------------------------------------------
def rot(axis, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    if axis == 0:
        return np.array(((1, 0, 0), (0, c, -s), (0, s, c)))
    if axis == 1:
        return np.array(((c, 0, s), (0, 1, 0), (-s, 0, c)))
    return np.array(((c, -s, 0), (s, c, 0), (0, 0, 1)))


def euler(r):
    """Angles (x, y, z) in degrees with r = Rz(z) Ry(y) Rx(x)"""
    sy = max(-1.0, min(1.0, -r[2, 0]))
    y = math.asin(sy)
    if abs(sy) < 0.9999:
        x = math.atan2(r[2, 1], r[2, 2])
        z = math.atan2(r[1, 0], r[0, 0])
    else:
        x = math.atan2(-r[1, 2], r[1, 1])
        z = 0.0
    return [math.degrees(x), math.degrees(y), math.degrees(z)]


def basis_to(d0, s0, d, s):
    """The rotation taking the frame (d0, s0) onto (d, s): each pair made square first"""
    def frame(a, b):
        a = unit(a)
        b = unit(b - a * np.dot(a, b))
        return np.column_stack((a, b, np.cross(a, b)))
    return frame(d, s) @ frame(d0, s0).T


def shortest(a, b):
    """The smallest turn taking direction a onto b (Rodrigues): no axis chosen, so nothing to flip"""
    a, b = unit(a), unit(b)
    v = np.cross(a, b)
    c = float(np.dot(a, b))
    if c < -0.9999:   # (straight back: a half turn about any square axis)
        ax = unit(np.cross(a, (1.0, 0, 0)) if abs(a[0]) < 0.9 else np.cross(a, (0, 1.0, 0)))
        return 2 * np.outer(ax, ax) - np.eye(3)
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)


def orthonormal(r):
    u, _, vt = np.linalg.svd(r)
    return u @ vt


def facing(yaw):
    """The way he faces at yaw (0: -Z, + turns left), and his right"""
    a = math.radians(yaw)
    return np.array((-math.sin(a), 0.0, -math.cos(a))), np.array((math.cos(a), 0.0, -math.sin(a)))


def axis_rot(axis, deg):
    """A turn of deg degrees about an axis (Rodrigues)"""
    k = unit(axis)
    a = math.radians(deg)
    K = np.array(((0, -k[2], k[1]), (k[2], 0, -k[0]), (-k[1], k[0], 0)))
    return np.eye(3) + math.sin(a) * K + (1 - math.cos(a)) * (K @ K)




CURL_OPEN = -5.0     # grip 0: the fingers straight, a little back (a palm strike's tense hand)


CURL_FIST = 160.0    # grip 1: folded back against the palm (one bone for all three of a finger's


FOREARM_TWIST = 95.0   # degrees the forearm turns each way from its rest (the palm looking in, at
                       # his thigh): palm down (pronation) one way, palm up (supination) the other


def palm_twist(R, s, palm, prev, medial):
    """The twist (degrees about the forearm) that turns the palm to look the way palm says (world),
    as near as the forearm lets it: measured from its rest (the palm looking in), within
    FOREARM_TWIST either way. A punch's corkscrew, palm up at the hip to palm down at the end, is
    the forearm's whole range, through the palm looking in (medial). Once, the twist was kept
    nearest the last key's, whole turns added: punch after punch it wound on, to -540 (the hand a
    turn and a half round on its forearm, 180 from its rest: joint_report, 2026-12-02). A palm the
    forearm can't turn to gets as near as it can (the end of its range nearest the last key's)"""
    fd = R['fore_' + s] @ FORE_AXIS[s]
    pn0 = R['fore_' + s] @ hand_axes(s)[1]
    pn0 = unit(pn0 - fd * np.dot(pn0, fd))
    want = np.asarray(palm, float)
    want = want - fd * np.dot(want, fd)
    if np.linalg.norm(want) < 0.2:     # (the palm's way along the forearm: no turn says it)
        return prev
    want = unit(want)
    t = math.degrees(math.atan2(float(np.dot(fd, np.cross(pn0, want))), float(np.dot(pn0, want))))
    if abs(t) > FOREARM_TWIST:
        # (past the range: its nearer end. Near a half turn both ends are as near: the side the
        # last key was on, so the hand doesn't swing across the range for nothing)
        if 180.0 - abs(t) < 20.0 and prev:
            t = math.copysign(FOREARM_TWIST, prev)
        else:
            t = math.copysign(FOREARM_TWIST, t)
    return t










KNEE_AHEAD = 0.3   # (how far ahead of the leg's line a knee's way must at least lean: its cosine)


def knee_ahead(pole, hip, ankle, right):
    """A knee's way, kept to the front of the leg: a knee bends forward, never back. The front of a
    leg is its line turned a quarter turn forward about the hip's own across (right: the way its
    foot points' right): ahead for a leg standing under the hip, up for one kicked out ahead, back
    for one raised overhead. Square to the leg's line (only that part counts in two_bone), the way
    given made to lean at least KNEE_AHEAD to that front, more only as far as it falls short (so it
    never jumps). A knee told "up" for a kick pointed backward as the foot came down under the hip,
    and for a tenth of a second on landing it bent the wrong way (joint_report, 2026-12-02). The
    first rule took "ahead" as the way the foot points, which for a leg kicked out ahead is down
    across it: the slap kick's knee bent backward (2026-12-03). A leg out to the side has no front
    to speak of (right along it): the rule fades out there"""
    dn = unit(ankle - hip)
    q = pole - dn * np.dot(pole, dn)
    front = np.cross(right, dn)
    weight = min(1.0, max(0.0, (float(np.linalg.norm(front)) - 0.2) / 0.3))
    if np.linalg.norm(q) < 1e-6 or weight == 0.0:
        return pole
    q, front = unit(q), unit(front)
    short = KNEE_AHEAD - float(np.dot(q, front))
    return q + front * short * 1.5 * weight if short > 0 else pole


def two_bone(root, target, a, b, pole):
    """Where the middle joint goes (a knee, an elbow), root to target with bones a and b, bent toward
    pole; and how far the target was out of reach (0: reached)"""
    d = target - root
    dist0 = float(np.linalg.norm(d))
    dist = min(max(dist0, abs(a - b) + 0.01), a + b - 0.001)
    dn = unit(d)
    along = (a * a - b * b + dist * dist) / (2 * dist)
    h = math.sqrt(max(a * a - along * along, 0.0))
    q = pole - dn * np.dot(pole, dn)
    q = unit(q) if np.linalg.norm(q) > 1e-6 else unit(np.cross(dn, (1.0, 0, 0)))
    # (the hinge's axis too: square to the line and to the way the joint bends, the same whether
    # the limb's bent or straight. Worked out from the bones, it turned over as a leg straightened,
    # and the thigh with it: the foot swept 8 units between two keys)
    return root + dn * along + q * h, root + dn * dist, max(0.0, dist0 - dist), unit(np.cross(q, dn))


def limb_rotations(root, mid, end, rest_root, rest_mid, rest_end, hinge, hinge0):
    return (basis_to(rest_mid - rest_root, hinge0, mid - root, hinge),
            basis_to(rest_end - rest_mid, hinge0, end - mid, hinge))


# ---------------------------------------------------------------------------------------------
# A pose: every number of one instant. Feet: their ankles' targets (world), which way each points
# (yaw) and its toes' pitch. Hands: the wrists' targets
# ---------------------------------------------------------------------------------------------
POSE_KEYS = ('hips', 'yaw', 'pitch', 'roll', 'waist', 'chest', 'head', 'hand_r', 'hand_l', 'foot_r', 'foot_l',
             'fyaw_r', 'fyaw_l', 'fpitch_r', 'fpitch_l', 'knee_r', 'knee_l', 'elbow_r', 'elbow_l', 'wrist_r', 'wrist_l',
             'twist_r', 'twist_l', 'grip_r', 'grip_l')


# A hand: wrist_ how far it's bent back (degrees: + the back of the hand toward the forearm, as for
# a palm strike; - bent toward the palm, as for the hook); grip_ how far its fingers are curled (0
# open and straight, 1 a fist); twist_ its turn about the forearm (degrees), worked out by
# Form.key from palm_, the way the palm should look (in his frame: forward, right, up)
ANGLES = {'yaw', 'fyaw_r', 'fyaw_l'}


def lerp_pose(a, b, t, tf):
    """Between two poses: t for the body, tf for the feet (their own timing: a step lifts and lands)"""
    p = {}
    for k in POSE_KEYS:
        x, y = a[k], b[k]
        tt = tf if k.startswith('foot_') or k.startswith('fyaw') or k.startswith('fpitch') else t
        if k in ANGLES:
            p[k] = x + ((y - x + 180) % 360 - 180) * tt
        elif x is None or y is None:
            p[k] = y if tt > 0.5 else x
        else:
            p[k] = np.asarray(x, float) + (np.asarray(y, float) - np.asarray(x, float)) * tt
    # A hand held against the body at both ends (Form.held) goes with the body in between: its place
    # blended in the body's frame, not the world's. Blended in the world, a fist at the hip cut a
    # chord through his belly as he turned 90 degrees into a stance (hand_depths: 4.8 units deep)
    for s in 'rl':
        ha, hb = a.get('hold_' + s), b.get('hold_' + s)
        if ha is not None and hb is not None:
            f, r, u = (ha.f + (hb.f - ha.f) * t, ha.r + (hb.r - ha.r) * t, ha.u + (hb.u - ha.u) * t)
            fwd, right = facing(p['yaw'])
            p['hand_' + s] = p['hips'] + fwd * f + right * r + np.array((0, u, 0))
    return p


SHOULDER_FOLLOWS = 0.3   # how much of the arm's rise from its rest the shoulder takes


SHOULDER_MAX = 30.0      # degrees, at most (a shoulder shrugs ~30 up, ~25 forward)


def shrug(s, arm):
    """The shoulder's turn (in the chest's own axes) for an upper arm pointing along arm (the chest's
    axes too): up only, about the chest's forward axis. How much: SHOULDER_FOLLOWS of how far the arm
    has risen from its rest (its angle from straight down, whichever way it points), less when it
    points forward than out to the side (a punch hardly lifts the shoulder, a raised arm does), at
    most SHOULDER_MAX. Each part changes smoothly with the arm: an angle measured in the front's
    plane (atan2) flipped when the arm passed overhead or pointed ahead, and the shoulder snapped 30
    degrees between two keys (2026-12-02). Following the arm forward too (a turn about another
    axis) creased the upper chest"""
    rest = unit(JA['fore_' + s] - JA['arm_' + s])
    d = unit(arm)

    def from_down(v):
        return math.degrees(math.acos(max(-1.0, min(1.0, -float(v[1])))))
    up = max(0.0, from_down(d) - from_down(rest))
    side = abs(float(d[0])) / (abs(float(d[0])) + abs(float(d[2])) + 0.3)   # (0 ahead or up, toward 1 out)
    sx = 1.0 if s == 'r' else -1.0
    return axis_rot((0, 0, 1.0), sx * min(up * SHOULDER_FOLLOWS * (0.4 + 0.6 * side), SHOULDER_MAX))


def solve(pose):
    """Every bone's world rotation for a pose, the root's offset (jo's "root"), how far each foot
    was out of reach, and place(bone, rest point): where a rest point of a bone is now"""
    R = {}
    # Which way he faces is a bone of its own (turn: the root, no polygons), a turn about the upright
    # alone; the hips under it only lean and tilt. As one bone, facing along his line (90 degrees
    # round) put the hips at the gimbal of jo's X, Y, Z angles in 421 keys of 863, where jo's
    # interpolation of them goes wrong. A turn about Y alone passes 90 cleanly (keys_from keeps its
    # X and Z at 0)
    R['turn'] = rot(1, pose['yaw'])
    R['hips'] = R['turn'] @ rot(0, -pose['pitch']) @ rot(2, pose['roll'])
    R['waist'] = R['hips'] @ rot(1, pose['waist'][0]) @ rot(0, -pose['waist'][1])
    R['chest'] = R['waist'] @ rot(1, pose['chest'][0]) @ rot(0, -pose['chest'][1])
    R['lapel'] = R['chest']   # (replaced by its cloth)
    R['neck'] = R['chest'] @ rot(1, pose['head'][0] * 0.4) @ rot(0, -pose['head'][1] * 0.4)
    R['head'] = R['neck'] @ rot(1, pose['head'][0] * 0.6) @ rot(0, -pose['head'][1] * 0.6)
    root = np.asarray(pose['hips'], float) - PIVOT['turn']

    def place(name, rest_point):
        chain = []
        b = name
        while b is not None:
            chain.append(b)
            b = PARENT[b]
        m_r, m_t = np.eye(3), root
        for b in reversed(chain):
            joint = m_r @ PIVOT[b] + m_t
            m_r, m_t = R[b], joint - R[b] @ PIVOT[b]
        return m_r @ np.asarray(rest_point, float) + m_t

    miss = {}
    for s in 'rl':
        # Each leg turned about the upright to the way its foot points (leg_: no polygons), the thigh
        # under it: so a thigh's own turn has no big twist in it. Twisted 90 degrees (the body
        # turned before a foot pivots), a thigh sat at the gimbal of jo's angles, and between keys
        # jo swung it round, foot and all (the first check found 7 units, once a loop)
        R['leg_' + s] = R['hips'] @ rot(1, (pose['fyaw_' + s] - pose['yaw'] + 180.0) % 360.0 - 180.0)
        hip = place('hips', JA['thigh_' + s])
        fwd, right = facing(pose['fyaw_' + s])
        pole = np.asarray(pose['knee_' + s], float) if pose['knee_' + s] is not None else fwd + np.array((0, 0.3, 0))
        pole = knee_ahead(pole, hip, np.asarray(pose['foot_' + s], float), right)
        knee, ankle, miss[s], hinge = two_bone(hip, np.asarray(pose['foot_' + s], float), THIGH, SHIN, pole)
        R['thigh_' + s], R['shin_' + s] = limb_rotations(hip, knee, ankle, JA['thigh_' + s], JA['shin_' + s],
                                                         JA['foot_' + s], hinge, np.array((-1.0, 0, 0)))
        toe_dir = rot(1, pose['fyaw_' + s]) @ rot(0, -pose['fpitch_' + s]) @ unit(JA['toe_' + s] - JA['foot_' + s])
        R['foot_' + s] = basis_to(JA['toe_' + s] - JA['foot_' + s], (1.0, 0, 0), toe_dir, right)
        pole = np.asarray(pose['elbow_' + s], float) if pose['elbow_' + s] is not None else \
            R['chest'] @ np.array((0.4 if s == 'r' else -0.4, -0.6, 1.0))
        # The shoulder (sh_: the collarbone, MakeHuman's clavicle) follows the arm part of the way:
        # raised, an arm lifts its shoulder with it (and forward, takes it forward). With the
        # shoulder fixed to the chest, an arm raised round the head swung up through the top of its
        # shoulder and creased it (the user, 2026-12-02). So: the arm solved from the shoulder at
        # rest, the shoulder turned SHOULDER_FOLLOWS of the way from the arm's rest direction to that
        # (at most SHOULDER_MAX degrees), and the arm solved again from where that puts it
        R['sh_' + s] = R['chest']
        sh = place('sh_' + s, JA['arm_' + s])
        elbow, _, _, _ = two_bone(sh, np.asarray(pose['hand_' + s], float), UPPER, FORE, pole)
        R['sh_' + s] = R['chest'] @ shrug(s, R['chest'].T @ (elbow - sh))
        sh = place('sh_' + s, JA['arm_' + s])
        elbow, wrist, _, hinge = two_bone(sh, np.asarray(pose['hand_' + s], float), UPPER, FORE, pole)
        R['arm_' + s], R['fore_' + s] = limb_rotations(sh, elbow, wrist, JA['arm_' + s], JA['fore_' + s],
                                                       JA['hand_' + s], hinge, np.array((1.0, 0, 0)))
        # The hand: turned about the forearm (the forearm's own turn, pronation: the bones of the
        # forearm cross), then bent at the wrist about the axis across the hand
        d, pn, ac = hand_axes(s)
        R['hand_' + s] = R['fore_' + s] @ axis_rot(FORE_AXIS[s], pose['twist_' + s]) @ axis_rot(ac, -pose['wrist_' + s])
        # The fingers: curled about the same axis, toward the palm (a turn about ac takes d to pn)
        R['fing_' + s] = R['hand_' + s] @ axis_rot(ac, CURL_OPEN + (CURL_FIST - CURL_OPEN) * pose['grip_' + s])
    return R, root, place, miss


# ---------------------------------------------------------------------------------------------
# Writing the form. A Form holds where everything is now; each move changes some of it and makes
# a pose. Feet move only by step() (one foot, an arc, the hips over the other first) and pivot()
# (turned on its heel or its ball, which stays where it is)
# ---------------------------------------------------------------------------------------------
SHOE = 11.0           # a shoe's length (wushu's stances are measured in them)


# ANKLE_Y: an ankle's height, the foot flat (the body's: setup())


HEEL_BACK = 2.0       # the heel behind the ankle, the ball in front, along the foot


BALL_FRONT = 6.5


# LOW: the hips' height with the thighs level (the knee's, and a bit: setup())


def hip_joint(hips, yaw, side):
    """Where a hip's joint is, for hips at a place and facing yaw (their lean left out)"""
    fwd, right = facing(yaw)
    off = JA['thigh_' + side] - PIVOT['hips']     # (from the hips', at rest: x right, -z ahead)
    return np.asarray(hips, float) + right * off[0] + np.array((0, off[1], 0)) - fwd * off[2]


def swing_foot(p0, p1, p, s, tf):
    """A foot off the ground between two keys (a kick, not a step): round its hip, as a leg moves,
    not in a straight line: its way from the hip turned from one key's to the other's (the shortest
    turn, tf of it), its distance blended. In a straight line from tucked behind him to the slap
    kick's height in front, the ankle passed by the hip and the leg folded, the thigh pointing
    nearly straight up (joint_report, 2026-12-03)"""
    a = np.asarray(p0['foot_' + s], float) - hip_joint(p0['hips'], p0['yaw'], s)
    b = np.asarray(p1['foot_' + s], float) - hip_joint(p1['hips'], p1['yaw'], s)
    la, lb = float(np.linalg.norm(a)), float(np.linalg.norm(b))
    if la < 1e-6 or lb < 1e-6:
        return
    ang = math.degrees(math.acos(max(-1.0, min(1.0, float(np.dot(a, b)) / (la * lb)))))
    if ang < 1.0:
        return
    axis = unit(np.cross(a, b)) if np.linalg.norm(np.cross(a, b)) > 1e-9 else None
    if axis is None:
        return
    d = axis_rot(axis, ang * tf) @ (a / la)
    p['foot_' + s] = hip_joint(p['hips'], p['yaw'], s) + d * (la + (lb - la) * tf)


class Held:
    """A hand held against the body (Form.held): f forward, r to his right, u up, from his hips"""
    def __init__(self, f, r, u):
        self.f, self.r, self.u = float(f), float(r), float(u)


def torso_reach(u, f, r):
    """How far out the torso reaches from its middle, u up from the hips, the way (f forward, r to
    his right) points: from his rest shape (torso_profile), the farthest of its points within 35
    degrees of that way. And the middle (forward, right) it's measured from"""
    torso, _, _ = torso_profile()
    y = PIVOT['hips'][1] + u
    sl = torso[np.abs(torso[:, 1] - y) < 1.5]
    if len(sl) < 6:
        return 0.0, (0.0, 0.0)
    c = np.array((-sl[:, 2].mean(), sl[:, 0].mean()))    # (forward is -z at rest, his right +x)
    v = np.array((f, r)) - c
    d = float(np.linalg.norm(v))
    if d < 1e-6:
        v, d = np.array((1.0, 0.0)), 1.0
    w = np.column_stack((-sl[:, 2], sl[:, 0])) - c
    wl = np.linalg.norm(w, axis=1)
    near = (w @ (v / d)) > wl * math.cos(math.radians(35.0))
    return (float((w[near] @ (v / d)).max()) if near.any() else 0.0), (float(c[0]), float(c[1]))


PATH_CLEAR = 2.4   # (units past half a fist: the hand turns on the way too, and its knuckles reach further)


def body_place(p, s):
    """Where a hand is in his body's frame (forward, right, up from the hips)"""
    fwd, right = facing(p['yaw'])
    rel = np.asarray(p['hand_' + s], float) - np.asarray(p['hips'], float)
    return np.array((rel @ fwd, rel @ right, rel[1]))


def clear_path(p, t=0.5, moving=('r', 'l')):
    """Between two keys (t of the way): a wrist whose straight way from one to the other passes
    through the torso goes round it instead, pushed out from the torso's middle to clear it by half
    a fist and a little (a fist from the hip to the salute before the chest went 2 units into his
    chest on the way, 2026-12-02). Only hands that move against the body between the two keys
    (moving): pushed out to the full margin all the way, a fist held at the hip jumped 1.8 units
    out on the frame after each key and back in on the key. And the margin past the chamber's own
    eases in and out with t (none at the keys), so nothing jumps there either. The keys themselves
    aren't moved: where a key puts a hand is the form's"""
    torso, _, hands = torso_profile()
    hp = hands['r'][0][1]
    fist = float(hp[:, 2].max() - hp[:, 2].min()) / 2.0
    fwd, right = facing(p['yaw'])
    hips = np.asarray(p['hips'], float)
    for s in moving:
        rel = np.asarray(p['hand_' + s], float) - hips
        f, r, u = float(rel @ fwd), float(rel @ right), float(rel[1])
        reach, c = torso_reach(u, f, r)
        if reach <= 0.0:
            continue
        v = np.array((f - c[0], r - c[1]))
        d = float(np.linalg.norm(v))
        need = reach + fist + 0.6 + (PATH_CLEAR - 0.6) * 4.0 * t * (1.0 - t)
        if d >= need or d < 1e-6:
            continue
        f2, r2 = np.array(c) + v / d * need
        p['hand_' + s] = hips + fwd * f2 + right * r2 + np.array((0, u, 0))


def chamber_side(u, clear=0.6):
    """How far to his side a wrist goes for its fist to rest against the body (a fist chambered at
    the hip, palm up), u up from the hips: the torso's half width at that height, half a fist's
    width (the hand across the knuckles: its fist lies flat, palm up), and clear. From his own mesh:
    another character's body gives its own (Zhou's 7.5, by eye for the old body, left half of each
    fist inside the MakeHuman one's waist: hand_depths)"""
    torso, _, hands = torso_profile()
    y = PIVOT['hips'][1] + u
    sl = torso[np.abs(torso[:, 1] - y) < 1.5]
    half = float(np.abs(sl[:, 0]).max())
    hp = hands['r'][0][1]                                 # (the hand's own points, at rest)
    fist = float(hp[:, 2].max() - hp[:, 2].min()) / 2.0   # (its width, knuckle to knuckle: z at rest)
    return half + fist + clear


class Form:
    def __init__(self):
        self.p = {k: None for k in POSE_KEYS + ('palm_r', 'palm_l', 'hold_r', 'hold_l')}
        self.auto_elbow = {'r': True, 'l': True}   # (poles(): an elbow left to choose its way)
        self.poses = []    # (seconds to get there, ease, pose, feet's ease)
        self.where = []    # the line of build_form each pose came from

    def set(self, **kw):
        for k, v in kw.items():
            if k in ('elbow_r', 'elbow_l'):
                self.auto_elbow[k[-1]] = v is None
            if k in ('hand_r', 'hand_l'):
                # A hand: a place in the world (a strike's target: it stays there), or held against
                # the body (it goes where the hips go: hold())
                self.p['hold_' + k[-1]] = v if isinstance(v, Held) else None
                if isinstance(v, Held):
                    continue
            self.p[k] = v if not isinstance(v, (tuple, list)) else np.array(v, float)
        self.hold()

    def held(self, f, r, u):
        """A hand held against the body, f forward, r to his right, u up from his hips (not from the
        floor): a fist chambered at the hip stays at the hip as he sinks into a stance or shifts his
        weight. Given as F.at's floor heights, the chamber was at his waist standing and at his chest
        in the horse stance, and a hand left where it was as the hips moved over a foot ended up in
        his belly (the user, 2026-12-02: "some moves make the hands merge into the body")"""
        return Held(f, r, u)

    def hold(self):
        """Each held hand to where the hips are now (the yaw his too)"""
        for s in 'rl':
            h = self.p['hold_' + s]
            if h is None or self.p['hips'] is None:
                continue
            fwd, right = facing(self.p['yaw'])
            self.p['hand_' + s] = np.asarray(self.p['hips'], float) + fwd * h.f + right * h.r + np.array((0, h.u, 0))

    def ground(self):
        h = self.p['hips']
        return np.array((h[0], 0.0, h[2]))

    def at(self, f, r, u, yaw=None, base=None):
        """A point in his frame: f forward, r to his right, u up, from under his hips"""
        fwd, right = facing(self.p['yaw'] if yaw is None else yaw)
        base = self.ground() if base is None else np.asarray(base, float)
        return base + fwd * f + right * r + np.array((0, u, 0))

    def kick(self, side, hips, rise, stretch=0.97):
        """Where an ankle goes for a kick: the leg stretched (stretch of its whole length) from its
        hip, straight ahead the way he faces, rise degrees above level. hips: where the hips are in
        that key (given with it). A kick's foot placed from the standing foot (F.at) left the knee
        bent 77 degrees at its furthest (the user, 2026-12-03: "only lifts his knee")"""
        fwd, _ = facing(self.p['yaw'])
        hip = hip_joint(hips, self.p['yaw'], side)
        a = math.radians(rise)
        return hip + (fwd * math.cos(a) + np.array((0, math.sin(a), 0))) * stretch * (THIGH + SHIN)

    def mid(self, t=0.5):
        """Between his feet on the ground: 0 the right, 1 the left"""
        a, b = self.p['foot_r'], self.p['foot_l']
        m = a + (b - a) * t
        return np.array((m[0], 0.0, m[2]))

    def hips_over(self, t, height, forward=0.0):
        """The hips over a point between the feet (0: over the right, 1 the left), at a height"""
        m = self.mid(t)
        fwd, _ = facing(self.p['yaw'])
        return m + fwd * forward + np.array((0, height, 0))

    def reach(self):
        """Both feet on the ground within the legs' reach: if one isn't, the hips sink (a wide step
        sinks you), then move toward between the feet. Every pose goes through it: a planted foot
        out of reach is a foot dragged (the first check found 8 units of it, 2026-11-30)"""
        # (to 94 % of the leg's length, not all of it: a leg held straight swings its knee a long way
        # for a small move of the hips, and jo's keys, interpolated in a straight line, can't follow:
        # the foot drifted 7 units between two keys)
        most = 0.94 * (THIGH + SHIN)
        for _ in range(160):
            R, root, place, miss = solve(self.p)
            worst = 0.0
            for s in 'rl':
                if self.p['foot_' + s][1] < ANKLE_Y + 1.0:
                    hip = place('hips', JA['thigh_' + s])
                    worst = max(worst, float(np.linalg.norm(np.asarray(self.p['foot_' + s]) - hip)) - most)
            if worst < 0.05:
                return
            h = np.array(self.p['hips'], float)
            if h[1] > LOW - 4.0:
                h[1] -= 0.4
            else:
                m = self.mid()
                h[0] += (m[0] - h[0]) * 0.1
                h[2] += (m[2] - h[2]) * 0.1
            self.p['hips'] = h

    def poles(self):
        """Every knee and elbow given a direction (the default where it was left to choose), so a
        change of it is blended from pose to pose, not switched: a knee switched from out to the
        side (the horse stance) to forward swung the leg round its line, and between two keys the
        foot with it"""
        R = solve(self.p)[0]
        for s in 'rl':
            if self.p['knee_' + s] is None:
                self.p['knee_' + s] = facing(self.p['fyaw_' + s])[0] + np.array((0, 0.3, 0))
            # An elbow left to choose: its way from the chest as it is at each key (back, down and
            # out). Worked out once and kept, it stayed in the world's axes: after he turned 90
            # degrees into a stance it pointed out to his side, and the chambered fist turned in
            # with the forearm, 2.2 units into his waist (hand_depths, 2026-12-02)
            if self.p['elbow_' + s] is None or self.auto_elbow[s]:
                self.p['elbow_' + s] = R['chest'] @ np.array((0.4 if s == 'r' else -0.4, -0.6, 1.0))

    def palms(self):
        """Each hand's twist from the way its palm should look (palm_: forward, right, up in his
        frame); the twist then blends from key to key as a number"""
        R = solve(self.p)[0]
        fwd, right = facing(self.p['yaw'])
        for s in 'rl':
            f, r, u = self.p['palm_' + s]
            want = fwd * f + right * r + np.array((0, u, 0))
            medial = -right if s == 'r' else right
            self.p['twist_' + s] = palm_twist(R, s, want, self.p['twist_' + s] or 0.0, medial)

    def key(self, secs, ease='smooth', feet_ease=None, **kw):
        self.set(**kw)
        self.poles()
        self.reach()
        self.hold()    # (after reach: it can move the hips)
        self.palms()
        self.poses.append((secs, ease, {k: v for k, v in self.p.items() if not k.startswith('fixed_')},
                           feet_ease or ease))
        # (for the checks' reports: which line of the form made this pose)
        import inspect
        fr = inspect.stack()[1]
        if fr.function in ('step', 'pivot'):
            fr = inspect.stack()[2]
        self.where.append(fr.lineno)

    def step(self, side, to, secs, ease='smooth', fyaw=None, **kw):
        """A foot to a new place (world), off the ground in between"""
        kw['foot_' + side] = np.array((to[0], ANKLE_Y, to[2]), float)
        if fyaw is not None:
            kw['fyaw_' + side] = fyaw
        self.key(secs, ease, feet_ease='step', **kw)

    def pivot(self, side, fyaw, on, secs, ease='smooth', **kw):
        """A planted foot turned on its heel or its ball: that point stays, the ankle goes round it"""
        old = self.p['fyaw_' + side]
        a = self.p['foot_' + side]
        f0, _ = facing(old)
        f1, _ = facing(fyaw)
        if on == 'heel':
            fixed = a - f0 * HEEL_BACK
            new = fixed + f1 * HEEL_BACK
        else:
            fixed = a + f0 * BALL_FRONT
            new = fixed - f1 * BALL_FRONT
        kw['foot_' + side] = np.array((new[0], ANKLE_Y, new[2]))
        kw['fyaw_' + side] = fyaw
        self.key(secs, ease, feet_ease='pivot', **kw)
        # (sample_form turns the foot round this point, not along a straight line between the
        # ankle's two places: a straight line moved the heel it was meant to keep)
        self.poses[-1][2]['fixed_' + side] = (fixed, HEEL_BACK if on == 'heel' else -BALL_FRONT)


def out_yaw(side, yaw, by=45.0):
    """A rear foot turned out from the way he faces, toward its own side (the bow stance's 45): the
    left foot turns left (+ yaw), the right foot right"""
    return yaw + (by if side == 'l' else -by)


def eased(t, ease):
    if ease == 'snap':   # fast out, settling: a strike
        return 1 - (1 - t) ** 3
    if ease == 'step':   # a step: the foot lifts, travels, plants (smooth)
        return t * t * (3 - 2 * t)
    if ease == 'pivot':
        return t * t * (3 - 2 * t)
    return t * t * (3 - 2 * t)


def foot_path(p0, p1, t, lift):
    """A foot from p0 to p1: off the floor in between (a step's arc) when it moves along the floor"""
    p = p0 + (p1 - p0) * t
    dist = np.linalg.norm((p1 - p0)[[0, 2]])
    if lift and dist > 1.0 and p0[1] < 6 and p1[1] < 6:
        p = p.copy()
        p[1] += min(7.0, 1.5 + dist * 0.25) * math.sin(math.pi * t)
    return p


KEY_RATE = 20   # keys a second (jo interpolates between them: key_time 3 ticks)


# ---------------------------------------------------------------------------------------------
# The cloth, run through the form at 60 Hz (8 steps a frame). Chains of points (Verlet: a point's
# speed is where it is less where it was) for the flaps, the sash and the sleeves' ends; the
# tunic's front a turn that lags behind the chest's and settles (a damped spring)
# ---------------------------------------------------------------------------------------------
CONE_COS = math.cos(math.radians(100.0))


GRAVITY = 0.010


DAMP = 0.975         # heavy cotton: it loses its swing quickly (0.985 flung the flaps over in the jump)


STEPS = 8


class Chain:
    def __init__(self, name, parent, top_rest, seg, count, out_rest, rest_dir, stiff=0.0):
        self.name, self.parent = name, parent
        self.top_rest = np.asarray(top_rest, float)
        self.seg, self.count = seg, count
        self.out_rest = np.asarray(out_rest, float)
        self.rest_dir = unit(rest_dir)
        self.stiff = stiff     # pulled toward its bone's own direction (a sleeve keeps its shape)
        self.p = None
        self.old = None

    def step(self, top, out, along, legs, pull):
        if self.p is None:
            self.p = [top + along * self.seg * k for k in range(self.count + 1)]
            self.old = [q.copy() for q in self.p]
        self.p[0] = top
        self.old[0] = top
        for k in range(1, self.count + 1):
            v = (self.p[k] - self.old[k]) * DAMP
            self.old[k] = self.p[k].copy()
            self.p[k] = self.p[k] + v + np.array((0, -GRAVITY, 0)) + out * pull
            if self.stiff:
                want = self.p[k - 1] + along * self.seg
                self.p[k] = self.p[k] + (want - self.p[k]) * self.stiff
        for _ in range(3):
            for k in range(1, self.count + 1):
                d = unit(self.p[k] - self.p[k - 1])
                # Never more than CONE degrees from the way it hangs at rest: a kick's thigh lifts
                # a flap up to level and a little past, not up and over (in a twentieth of a second
                # that came out as a snap of 160 degrees between two keys)
                c = float(np.dot(d, along))
                if c < CONE_COS:
                    perp = d - along * c
                    perp = unit(perp) if np.linalg.norm(perp) > 1e-6 else unit(np.cross(along, (1.0, 0, 0)))
                    d = along * CONE_COS + perp * math.sqrt(1 - CONE_COS * CONE_COS)
                self.p[k] = self.p[k - 1] + d * self.seg
                # Out of the legs (capsules: thigh and shin), the segment's middle too
                for a, b, r in legs:
                    for w in (1.0, 0.5):
                        q = self.p[k - 1] + (self.p[k] - self.p[k - 1]) * w
                        ab = b - a
                        t = max(0.0, min(1.0, np.dot(q - a, ab) / max(np.dot(ab, ab), 1e-9)))
                        c = a + ab * t
                        off = q - c
                        dist = np.linalg.norm(off)
                        if dist < r:
                            # Out to the side it hangs on (its outward way), not through the leg:
                            # pushed straight out from the leg's middle, a point that had got
                            # past it went out the far side, and the flap flipped over
                            way = unit(off + out * r) if np.linalg.norm(out) > 0 else unit(off)
                            # (the end moved by what the point's in by, no more: a push at the
                            # segment's middle doubled at its end overshot, and the flap snapped)
                            self.p[k] = self.p[k] + way * (r - dist) * 0.5
                # Stiff enough not to fold on itself: a point at least 1.7 segments from the one two
                # above it (two segments meet at 60 degrees at most). Without, a flap's lower half
                # whipped round 160 degrees in a twentieth of a second
                if k >= 2:
                    span = self.p[k] - self.p[k - 2]
                    least = 1.7 * self.seg
                    if np.linalg.norm(span) < least:
                        self.p[k] = self.p[k - 2] + unit(span if np.linalg.norm(span) > 1e-6 else
                                                         self.p[k - 1] - self.p[k - 2]) * least
                        self.p[k] = self.p[k - 1] + unit(self.p[k] - self.p[k - 1]) * self.seg
                if self.p[k][1] < 0.5:
                    self.p[k][1] = 0.5


def sample_form(F):
    """The form at 60 Hz, then its keys (KEY_RATE a second) with the cloth, and for each frame which
    feet are planted (for the check)"""
    frames = [(F.poses[0][2], {'r': True, 'l': True}, 0)]
    for i in range(1, len(F.poses)):
        secs, ease, p1, fease = F.poses[i]
        p0 = F.poses[i - 1][2]
        n = max(1, int(round(secs * 60)))
        moved = {s: np.linalg.norm(np.asarray(p1['foot_' + s]) - np.asarray(p0['foot_' + s])) > 1e-6 or
                 abs(p1['fyaw_' + s] - p0['fyaw_' + s]) > 1e-6 for s in 'rl'}
        for k in range(n):
            t = eased((k + 1) / n, ease)
            tf = eased((k + 1) / n, fease)
            p = lerp_pose(p0, p1, t, tf)
            if k + 1 < n:   # (on the way: round the body, not through it)
                clear_path(p, (k + 1) / n, [s for s in 'rl' if
                                            np.linalg.norm(body_place(p1, s) - body_place(p0, s)) > 0.5])
            for s in 'rl':
                p['foot_' + s] = foot_path(np.asarray(p0['foot_' + s], float), np.asarray(p1['foot_' + s], float), tf,
                                           fease == 'step')
                if 'fixed_' + s in p1:
                    fixed, along = p1['fixed_' + s]
                    f, _ = facing(p['fyaw_' + s])
                    p['foot_' + s] = np.array((fixed[0], ANKLE_Y, fixed[2])) + f * along
            if fease != 'step' and k + 1 < n:
                for s in 'rl':   # (a kick's foot: round its hip)
                    if max(p0['foot_' + s][1], p1['foot_' + s][1]) > ANKLE_Y + 8.0 and 'fixed_' + s not in p1:
                        swing_foot(p0, p1, p, s, tf)
            planted = {s: ((not moved[s]) or 'fixed_' + s in p1) and p0['foot_' + s][1] < ANKLE_Y + 0.5 for s in 'rl'}
            # (a pivot keeps its heel or ball: checked as planted at that point, see check_feet)
            frames.append((p, planted, i))
    # (no hanging cloth now: the thin jacket has no flaps, no sash, no wide sleeves. Chain stays for
    # cloth to come: a long robe's skirt, a sash)
    chains = []
    lapel = None
    out = []
    worst_miss = (0.0, -1, '')
    for lap in range(2):   # (the first lap settles the cloth; the form loops, so its start follows its end)
        for fi, (p, planted, _) in enumerate(frames):
            R, root, place, miss = solve(p)
            for s in 'rl':
                if planted[s] and miss[s] > worst_miss[0]:
                    worst_miss = (miss[s], fi, s)
            legs = []
            for s in 'rl':
                hip = place('hips', JA['thigh_' + s])
                knee = place('thigh_' + s, JA['shin_' + s])
                ankle = place('shin_' + s, JA['foot_' + s])
                legs += [(hip, knee, 4.6), (knee, ankle, 3.6)]   # (the trousers' radii, a little in)
            for sub in range(STEPS):
                for ch in chains:
                    top = place(ch.parent, ch.top_rest)
                    outw = R[ch.parent] @ ch.out_rest
                    along = R[ch.parent] @ ch.rest_dir
                    ch.step(top, outw, along, legs if ch.name.startswith(('flap', 'sash')) else [], 0.0015)
            # The tunic's front: its turn eases toward the chest's, a fifth of the way a frame
            if lapel is None:
                lapel = R['chest'].copy()
            lapel = orthonormal(lapel + (R['chest'] - lapel) * 0.2)
            if lap == 1 and fi % (60 // KEY_RATE) == 0:
                cloth = {'lapel': lapel.copy()}
                for ch in chains:
                    for k in range(ch.count):
                        d = ch.p[k + 1] - ch.p[k]
                        nm = ch.name if ch.name.startswith('cuff') else '%s%d' % (ch.name, k)
                        # Its turn: its parent's, then the smallest turn from where the parent would
                        # hold it to where it hangs (no width axis to choose: it can't flip over)
                        held = R[ch.parent] @ ch.rest_dir if k == 0 else cloth['%s%d' % (ch.name, k - 1)] @ ch.rest_dir
                        base = R[ch.parent] if k == 0 else cloth['%s%d' % (ch.name, k - 1)]
                        cloth[nm] = shortest(held, d) @ base
                out.append((R, root, cloth))
    return out, frames, worst_miss


BACKWARD_PASS = False


def keys_from(samples, seed=None):
    """The keys: each bone's angles to its parent. One turn has two sets of X, Y, Z angles (x, y, z
    and x + 180, 180 - y, z + 180); jo interpolates the numbers, so from one key to the next the
    set nearest the last one is kept, or a bone near the gimbal swings round the long way (the
    cloth's flaps did: 170 degrees in a key)"""
    keys = []
    last = dict(seed) if seed else {}
    for R, root, cloth in samples:
        R = dict(R)
        R.update(cloth)
        key = {'root': [round(float(v), 3) for v in root]}
        for name, parent in BONES:
            pr = np.eye(3) if parent is None else R[parent]
            x, y, z = euler(pr.T @ R[name])
            options = [np.array((x, y, z)), np.array((x + 180.0, 180.0 - y, z + 180.0))]
            if name in last:
                p = last[name]
                # (each option's angles moved by whole turns to sit nearest the last key's)
                options = [o + np.round((p - o) / 360.0) * 360.0 for o in options]
                best = min(options, key=lambda o: float(np.abs(o - p).sum()))
            else:
                best = options[0]
            last[name] = best
            key[name] = [round(float(a), 2) for a in best]
        keys.append(key)
    if BACKWARD_PASS:
        # Round the loop: a bone's set can change on the way (near the gimbal both sets are close, and
        # the nearer one there is the other), so the last key needn't be in the first key's set, and jo
        # would swing it round the long way at the seam (both arms and a foot did, once every 43 s).
        # Backwards from the seam, each key takes the set nearest the key after it (the last: the
        # first key), until a key comes out as it was: from there on back nothing changes
        for name, _ in BONES:
            after = np.array(keys[0][name])
            for i in range(len(keys) - 1, 0, -1):
                cur = np.array(keys[i][name])
                x, y, z = cur
                options = [cur, np.array((x + 180.0, 180.0 - y, z + 180.0))]
                options = [o + np.round((after - o) / 360.0) * 360.0 for o in options]
                best = min(options, key=lambda o: float(np.abs(o - after).sum()))
                if np.abs(best - cur).max() < 1e-6:
                    break
                keys[i][name] = [round(float(a), 2) for a in best]
                after = best
    return keys


# ---------------------------------------------------------------------------------------------
# The checks, on the keys as jo will play them (interpolated as jo does, 60 times a second)
# ---------------------------------------------------------------------------------------------
def jo_matrices(keys, time):
    kt = 3 / 60.0
    n = len(keys)
    time = time % (n * kt)
    k = int(time / kt)
    f = time / kt - k
    k2 = (k + 1) % n

    def val(key, name):
        return np.array(key.get(name, [0, 0, 0]), float)
    root = val(keys[k], 'root') * (1 - f) + val(keys[k2], 'root') * f
    out = {}
    for name, parent in BONES:
        a0, a1 = val(keys[k], name), val(keys[k2], name)
        ang = a0 + ((a1 - a0 + 180) % 360 - 180) * f
        r = rot(2, ang[2]) @ rot(1, ang[1]) @ rot(0, ang[0])
        pv = PIVOT[name]
        pr, po = (np.eye(3), root) if parent is None else out[parent]
        out[name] = (pr @ r, pr @ (pv - r @ pv) + po)
    return out


SLIDE_MAX = 1.1         # a planted foot's heel or ball, units a frame (a unit's ~2.3 cm): between two keys jo


CLOTH_TURN_MAX = 125.0  # degrees a cloth bone may turn between two keys (a snap kick flings its flap that fast)


# ---------------------------------------------------------------------------------------------
# The hands against the body: how far a hand goes into the torso. The form gives each wrist a place
# to reach (a fist chambered at the hip, a salute before the chest), but the hand round the wrist
# has a size of its own: a wrist placed just outside the hip left half the fist inside it (the
# user, 2026-12-02: "some moves make the hands merge into the body")
# ---------------------------------------------------------------------------------------------
TORSO_BONES = ('hips', 'waist', 'chest')   # (the lapel's points are the waist's heights: see torso_profile)
HAND_DEEP_MAX = 0.5     # units a hand may go into the torso (~1 cm: the slices' own roughness)
_TORSO = None


def torso_profile():
    """The torso at rest, for hand_depths: its points (hips, waist, lapel, chest), each torso bone's
    heights (the lapel's go with the waist's: its bone turns as the chest's, near enough), and each
    hand's points (hand_ and fing_, and the forearm's by the wrist), each with its bone"""
    global _TORSO
    if _TORSO is None:
        m = build_mesh()
        pts = {g[0]: np.array(g[1]) for g in m.groups if g[1]}
        torso = np.vstack([pts[b] for b in ('hips', 'waist', 'lapel', 'chest')])
        top = {'hips': float(pts['hips'][:, 1].max()) - 0.1, 'waist': float(pts['lapel'][:, 1].max()),
               'chest': float(pts['chest'][:, 1].max())}
        spans = {'hips': (float(pts['hips'][:, 1].min()), top['hips']), 'waist': (top['hips'], top['waist']),
                 'chest': (top['waist'], top['chest'])}
        # (and the forearm's half by the wrist: a chambered forearm lies along his flank. Its half
        # by the elbow may touch the body, as a real one does)
        hands = {s: [(b, pts[b]) for b in ('hand_' + s, 'fing_' + s)] for s in 'rl'}
        for s in 'rl':
            fp = pts['fore_' + s]
            near = np.linalg.norm(fp - JA['hand_' + s], axis=1) < FORE / 2.0
            hands[s].append(('fore_' + s, fp[near]))
        _TORSO = (torso, spans, hands)
    return _TORSO


def depth_inside(torso, q, slab=1.5, cone=math.radians(35.0)):
    """How far rest points q (n x 3) are inside the torso (0: outside): the slice of the torso at
    each one's height (slab thick), its middle, and how far out the torso reaches that way round
    (its farthest point within cone of that direction)"""
    out = np.zeros(len(q))
    for i, x in enumerate(q):
        sl = torso[np.abs(torso[:, 1] - x[1]) < slab]
        if len(sl) < 6:
            continue
        c = sl[:, [0, 2]].mean(0)
        v = x[[0, 2]] - c
        d = float(np.linalg.norm(v))
        if d < 1e-6:
            out[i] = 99.0
            continue
        u = v / d
        w = sl[:, [0, 2]] - c
        wl = np.linalg.norm(w, axis=1)
        near = (w @ u) > wl * math.cos(cone)
        if not near.any():
            continue
        reach = float((w[near] @ u).max())
        out[i] = max(0.0, reach - d)
    return out


def hand_depths(frames, every=1):
    """Through frames (sample_form's: a pose each), how far each hand goes into the torso: for each
    hand its deepest (depth, frame), and 'all': every frame where one goes in more than
    HAND_DEEP_MAX, as (frame, side, depth)"""
    torso, spans, hands = torso_profile()
    worst = {'r': (0.0, 0), 'l': (0.0, 0), 'all': []}
    eye = np.eye(3)
    for fi in range(0, len(frames), every):
        R, root, place, _ = solve(frames[fi][0])
        inv = {}
        for b in TORSO_BONES:
            t = place(b, np.zeros(3))
            m = np.column_stack([place(b, eye[k]) - t for k in range(3)])
            inv[b] = (m, t)
        for s in 'rl':
            deep = 0.0
            for hb, hp in hands[s]:
                posed = np.array([place(hb, x) for x in hp])
                for b in TORSO_BONES:
                    m, t = inv[b]
                    q = (posed - t) @ m      # (m's columns are orthonormal: its transpose undoes it)
                    lo, hi = spans[b]
                    sel = (q[:, 1] >= lo) & (q[:, 1] < hi)
                    if sel.any():
                        deep = max(deep, float(depth_inside(torso, q[sel]).max()))
            if deep > worst[s][0]:
                worst[s] = (deep, fi)
            if deep > HAND_DEEP_MAX:
                worst['all'].append((fi, s, deep))
    return worst


def check(keys, frames):
    """A planted foot's heel and ball stay put (within half a unit; a pivot keeps one of them);
    no cloth bone turns more than 90 degrees between two keys (a twentieth of a second). Returns the problems found"""
    problems = []
    worst = 0.0
    n = len(frames)
    prev = None

    def settled(fi, s):
        # (planted for 3 frames either side: jo's keys are 3 frames apart, so a foot can lift or land
        # a frame or two early: that's timing, not a slide)
        return all(frames[j][1][s] for j in range(max(0, fi - 3), min(n, fi + 4)))
    for fi in range(n):
        mt = jo_matrices(keys, fi / 60.0)
        planted = {s: settled(fi, s) for s in 'rl'}
        cur = {}
        for s in 'rl':
            r, t = mt['foot_' + s]
            heel = r @ (JA['foot_' + s] + np.array((0, -ANKLE_Y + 0.5, HEEL_BACK))) + t
            ball = r @ (JA['foot_' + s] + (JA['toe_' + s] - JA['foot_' + s]) * 0.75) + t
            cur[s] = (heel, ball)
            if prev is not None and planted[s] and prev[2][s]:
                dh = np.linalg.norm(heel - prev[0][s][0])
                db = np.linalg.norm(ball - prev[0][s][1])
                worst = max(worst, min(dh, db))
                if min(dh, db) > SLIDE_MAX:
                    problems.append((frames[fi][2], 'frame %d (%.2f s): the %s foot slides %.2f' % (fi, fi / 60.0, s, min(dh, db))))
        prev = (cur, None, planted)
    near = {}
    for k in keys:
        for name, _ in BONES:
            y = (k[name][1] + 180.0) % 360.0 - 180.0
            if abs(abs(y) - 90.0) < 15.0:
                near[name] = near.get(name, 0) + 1
    if near:
        print('  near the gimbal (Y within 15 of 90: jo interpolates its angles badly there):', near)
    for i in range(1, len(keys)):
        for name, _ in BONES:
            cloth = name.startswith(('flap', 'sash', 'lapel'))
            a, b = np.array(keys[i - 1][name]), np.array(keys[i][name])
            ra = rot(2, a[2]) @ rot(1, a[1]) @ rot(0, a[0])
            rb = rot(2, b[2]) @ rot(1, b[1]) @ rot(0, b[0])
            turn = math.degrees(math.acos(max(-1.0, min(1.0, (np.trace(ra.T @ rb) - 1) / 2))))
            # Half way, as jo plays it (the numbers interpolated): against the true half turn
            mid = (a + b) / 2
            rm = rot(2, mid[2]) @ rot(1, mid[1]) @ rot(0, mid[0])
            wild = math.degrees(math.acos(max(-1.0, min(1.0, (np.trace(ra.T @ rm) - 1) / 2))))
            airborne = not any(frames[min(i * 3, n - 1)][1].values()) and not any(frames[min(i * 3 - 3, n - 1)][1].values())
            if (cloth and turn > CLOTH_TURN_MAX and not airborne) or wild > turn * 0.5 + 25:   # (in the air, it flies)
                problems.append((frames[min(i * 3, len(frames) - 1)][2],
                                 'key %d: %s turns %.0f degrees (half way, jo has it %.0f from the start)' % (i, name, turn, wild)))
    return problems, worst


def check_turns(keys, loop):
    """A Blender move's keys as jo will play them: each bone's angles interpolated half way between
    two keys against its true half turn (near the gimbal of X, Y, Z, jo swings it the long way round),
    and if it loops, its last key into its first the same way (the seam). Returns the problems"""
    problems = []
    pairs = [(i - 1, i) for i in range(1, len(keys))] + ([(len(keys) - 1, 0)] if loop else [])
    for i0, i1 in pairs:
        for name, _ in BONES:
            a, b = np.array(keys[i0][name]), np.array(keys[i1][name])
            ra = rot(2, a[2]) @ rot(1, a[1]) @ rot(0, a[0])
            rb = rot(2, b[2]) @ rot(1, b[1]) @ rot(0, b[0])
            turn = math.degrees(math.acos(max(-1.0, min(1.0, (np.trace(ra.T @ rb) - 1) / 2))))
            mid = a + ((b - a + 180.0) % 360.0 - 180.0) / 2   # (jo: each angle the short way round)
            rm = rot(2, mid[2]) @ rot(1, mid[1]) @ rot(0, mid[0])
            wild = math.degrees(math.acos(max(-1.0, min(1.0, (np.trace(ra.T @ rm) - 1) / 2))))
            if wild > turn * 0.5 + 25:
                problems.append('key %d to %d: %s turns %.0f degrees (half way, jo has it %.0f from the start)%s' %
                                (i0, i1, name, turn, wild, ' (the loop\'s seam)' if i1 == 0 else ''))
    return problems


# ---------------------------------------------------------------------------------------------
# Joints' limits: how far a real body's joints turn. A turn of a bone against its parent, from the
# rest pose, split in two: its swing (how far the bone's own line tips away from where the parent
# holds it at rest) and its twist (its roll about its own line). A hinge (elbow, knee) bends one way
# only: its swing is signed, + the way it bends. The ranges are a trained body's (a martial artist:
# a kick past the hips' height, the drop stance's knee folded flat), wider than the clinical tables
# (the American Academy of Orthopaedic Surgeons' normal ranges, a little loosened). It's a check of
# the moves as they are written (the form's keys, the Blender moves), on the PC: nothing is limited
# on the Saturn (the moves are written out before they get there)
# ---------------------------------------------------------------------------------------------
# bone: (the bone its line runs to at rest, or a direction; anatomical parent (None: its own);
#        hinge axis or None; swing (min, max) for a hinge, max otherwise; twist (min, max)), degrees
JOINT_LIMITS = {
    'hips':  ((0, 1.0, 0), 'turn', None, 40.0, (-10.0, 10.0)),    # (his facing's the turn bone's)
    'waist': ('chest', None, None, 35.0, (-45.0, 45.0)),
    'chest': ('neck', None, None, 35.0, (-45.0, 45.0)),
    'neck':  ('head', None, None, 40.0, (-50.0, 50.0)),
    'head':  ((0, 1.0, 0), None, None, 45.0, (-50.0, 50.0)),
    'sh':    ('arm', None, None, 35.0, (-25.0, 25.0)),
    'arm':   ('fore', None, None, 180.0, (-100.0, 100.0)),
    'fore':  ('hand', None, (1.0, 0, 0), (-8.0, 150.0), (-20.0, 20.0)),
    'hand':  ('fing', None, None, 85.0, (-100.0, 100.0)),   # (the forearm's turn, pronation, is the hand's twist here)
    'fing':  ('tip', None, None, 175.0, (-15.0, 15.0)),
    'thigh': ('shin', 'hips', None, 150.0, (-60.0, 60.0)),  # (against the hips: leg_ is only his feet's way. 150: a
                                                            # trained kicker's head-height kick, the slap kick's 145)
    'shin':  ('foot', None, (-1.0, 0, 0), (-8.0, 160.0), (-20.0, 20.0)),
    'foot':  ('toe', None, None, 60.0, (-35.0, 35.0)),
}


# Where twist is measured from (a bone's way, for the right side; the left's mirrored): ball joints
# that swing far, so the one way their twist can't be told (opposite this) is out of their reach
TWIST_FROM = {'arm': (1.0, 0, 0),      # (out to his side: never reached is across his chest)
              'thigh': (0, 0, -1.0)}   # (ahead, level: never reached is straight back)


def joint_parts(R, bone, spec, s=''):
    """A bone's swing and twist against its parent (degrees): see JOINT_LIMITS"""
    to, parent, hinge, _, _ = spec
    parent = (parent or PARENT[bone]) if parent != 'hips' else 'hips'
    joint = JA[bone] if bone in JA else PIVOT[bone]
    d = unit(np.asarray(to, float)) if not isinstance(to, str) else unit(JA[to + s] - joint)
    L = R[parent].T @ R[bone]
    ld = L @ d
    swing = math.degrees(math.acos(max(-1.0, min(1.0, float(np.dot(d, ld))))))
    if hinge is not None:
        if float(np.dot(np.cross(d, ld), hinge)) < 0:
            swing = -swing
    # The twist: what's left of the turn once the swing (the shortest turn onto the bone's line now)
    # is taken out, about that line. Measured from a reference way (TWIST_FROM: the rest turned the
    # shortest way to point there), not the rest itself: a swing from the rest has no twist to
    # speak of when it comes near a half turn (an arm straight up, from hanging down), and an arm
    # raised overhead read as twisted 180. From out to the side, that place is across his chest
    ref = TWIST_FROM.get(bone[:-2] if s else bone)
    ref = d if ref is None else unit(np.asarray(ref, float) * ((1.0, 1.0, 1.0) if s != '_l' else (-1.0, 1.0, 1.0)))
    b0 = shortest(d, ref)
    m = L @ b0.T                      # (from the reference pose to now: it takes ref onto ld)
    t = shortest(ref, ld).T @ m       # (its twist about ref)
    q = unit(np.cross(ref, (1.0, 0, 0)) if abs(ref[0]) < 0.9 else np.cross(ref, (0, 0, 1.0)))
    tq = t @ q
    twist = math.degrees(math.atan2(float(np.dot(ref, np.cross(q, tq))), float(np.dot(q, tq))))
    return swing, twist


def joint_report(samples, rate=KEY_RATE):
    """Each joint past its limits in samples (each a (R, root, cloth): keys_from's): for each bone,
    the most it's past (degrees), when (seconds), and what"""
    worst = {}
    for i, (R, _, _) in enumerate(samples):
        for base, spec in JOINT_LIMITS.items():
            for s in (('_r', '_l') if base in ('sh', 'arm', 'fore', 'hand', 'fing', 'thigh', 'shin', 'foot') else ('',)):
                bone = base + s
                swing, twist = joint_parts(R, bone, spec, s)
                lim = spec[3]
                over = []
                if isinstance(lim, tuple):
                    if swing < lim[0]:
                        over.append((lim[0] - swing, 'bent %.0f the wrong way (at most %.0f)' % (-swing, -lim[0])))
                    if swing > lim[1]:
                        over.append((swing - lim[1], 'bent %.0f (at most %.0f)' % (swing, lim[1])))
                elif swing > lim:
                    over.append((swing - lim, 'swung %.0f (at most %.0f)' % (swing, lim)))
                lo, hi = spec[4]
                if twist < lo or twist > hi:
                    over.append((max(lo - twist, twist - hi), 'twisted %.0f (%.0f to %.0f)' % (twist, lo, hi)))
                for by, text in over:
                    if by > worst.get(bone, (0.0,))[0]:
                        worst[bone] = (by, i / float(rate), text)
    return worst


def blender_animation(path):
    """An animation made in Blender (its zhou_mh/actions.py wrote it): each frame's bones' turns
    (from the body's rest pose, in the model's axes) and the root's offset, at KEY_RATE frames a
    second, as samples for keys_from. The bones jo has but Blender doesn't: turn (its facing) and the
    legs' twists (leg_) stay at rest; the jacket's front (lapel) follows the chest"""
    spec = json.load(open(path))
    samples = []
    for frame in spec['frames']:
        R = {name: np.array(r, float).reshape(3, 3) for name, r in frame['R'].items()}
        R['turn'] = np.eye(3)
        for s in 'rl':
            R['leg_' + s] = R['hips']
        R.setdefault('lapel', R['chest'])
        for name, _ in BONES:
            R.setdefault(name, R[PARENT[name]] if PARENT[name] else np.eye(3))
        samples.append((R, np.array(frame['root'], float), {}))
    return spec['name'], bool(spec.get('loop', False)), samples


def report_joints(what, worst):
    """joint_report's findings, told (not yet a problem that stops the build: the ranges are new,
    2026-12-02, and the moves written before them break some)"""
    if not worst:
        print('  joints: the %s keeps within their limits' % what)
        return
    print('  joints past their limits in the %s (told, not stopping the build):' % what)
    for bone, (by, t, text) in sorted(worst.items(), key=lambda x: -x[1][0]):
        print('    %-8s %5.1f degrees past, at %.2f s: %s' % (bone, by, t, text))


def build(name, form=None, extras=None, actions_dir=None, jom=None, argv=()):
    """The character's model, written to tools/NAME/NAME.obj, .mtl, .json, then converted to
    cd/JOM by jo's converter. form(): its Form (moves written as stances: animation "form");
    actions_dir: the animations made in Blender (each a JSON of its actions.py: an animation of its
    name). argv: --no-convert (the OBJ and JSON only), --force (convert even if a check fails)"""
    out = os.path.join(HERE, name)
    os.makedirs(out, exist_ok=True)
    m = build_mesh(extras)
    obj = os.path.join(out, name + '.obj')
    write_obj(m, obj)
    quads = sum(len(g[3]) for g in m.groups)
    animations = []
    problems = []
    if form:
        F = form()
        samples, frames, miss = sample_form(F)
        keys = keys_from(samples)
        print('%s: %d points, %d faces, %d bones, form: %d keys (%.1f s)' % (name, m.count, quads, len(BONES), len(keys),
                                                                            len(keys) / KEY_RATE))
        if miss[0] > 0.3:
            print('  a planted foot out of reach: %.2f at frame %d (%.2f s), the %s, form line %d' %
                  (miss[0], miss[1], miss[1] / 60.0, miss[2], F.where[frames[miss[1]][2]]))
        problems, worst = check(keys, frames[:len(keys) * 3 - 3])   # (to the last key: no seam, see 'loop' below)
        print('  feet: the worst slide of a planted foot %.2f units a frame; %d problems' % (worst, len(problems)))
        by_line = {}
        for pose, text in problems:
            if pose is None:
                continue
            by_line.setdefault(F.where[pose], []).append(text)
        for line, texts in sorted(by_line.items()):
            print('    form line %d: %d, e.g. %s' % (line, len(texts), texts[0]))
        # The hands against the body (hand_depths), every third frame (all of them: 47 s) and every
        # key's own pose. A key with a hand in the body is a problem: the form put it there. On the
        # way between keys, it's told (a forearm sweeping past the hips for a fraction of a second)
        keyed = [fi for fi in range(len(frames)) if fi + 1 == len(frames) or frames[fi + 1][2] != frames[fi][2]]
        on_keys = hand_depths([frames[fi] for fi in keyed])
        between = hand_depths(frames, every=3)
        print('  hands: the deepest into the body %.2f units at a key, %.2f on the way (at most %.1f)' %
              (max(on_keys['r'][0], on_keys['l'][0]), max(between['r'][0], between['l'][0]), HAND_DEEP_MAX))
        for k, s, d in on_keys['all']:
            fi = keyed[k]
            problems.append((frames[fi][2], 'hand_%s %.2f units into the body at %.2f s' % (s, d, fi / 60.0)))
        deepest = {}   # (each form line's deepest moment, each hand)
        for fi, s, d in between['all']:
            line = F.where[frames[fi][2]]
            if d > deepest.get((line, s), (0.0,))[0]:
                deepest[(line, s)] = (d, fi)
        for (line, s), (d, fi) in sorted(deepest.items()):
            print('    on the way, form line %d: hand_%s %.2f into the body at %.2f s' % (line, s, d, fi / 60.0))
        report_joints('form', joint_report(samples))
        # (not looping: kept_draw.c starts it again itself, from its first key, with no interpolation
        # from the last into the first. The two are the same pose, but some bones' angles can't
        # come round to the same set of X, Y, Z (they pass a gimbal an odd number of times), and jo
        # interpolating from one set to the other swings them round)
        animations.append({'name': 'form', 'key_time': 1.0 / KEY_RATE, 'loop': False, 'keys': keys})
    else:
        print('%s: %d points, %d faces, %d bones' % (name, m.count, quads, len(BONES)))
    for path in sorted(glob.glob(os.path.join(actions_dir, '*.json'))) if actions_dir else []:
        anim, loop, samples = blender_animation(path)
        keys = keys_from(samples)
        animations.append({'name': anim, 'key_time': 1.0 / KEY_RATE, 'loop': loop, 'keys': keys})
        bad = check_turns(keys, loop)
        print('  from Blender: "%s", %d keys (%.1f s)%s; %d problems' % (anim, len(keys), len(keys) / KEY_RATE,
                                                                        ', looping' if loop else '', len(bad)))
        for text in bad[:5]:
            print('    ' + text)
        problems += [(None, text) for text in bad]
        report_joints('"%s"' % anim, joint_report(samples))
    rig = {
        'bones': [dict({'name': n, 'parent': p, 'pivot': [round(float(v), 4) for v in PIVOT[n]]},
                       **({'group': None} if n in ('turn', 'leg_r', 'leg_l') else {})) for n, p in BONES],
        'animations': animations,
        # (the bend round each joint: points this close to its pivot follow the parent bone too, up to
        # half at the pivot, by a smooth step: jo_model.py, skin_points. 6.0 was tried (2026-12-01):
        # 325 points skinned against 142, CPU 82-85 % against 72-75 %, and the bends barely differed)
        'skin': {'radius': 3.5},
    }
    json.dump(rig, open(os.path.join(out, name + '.json'), 'w', newline='\n'), indent=0)
    if problems and '--force' not in argv:
        print('not converted: fix the problems (or --force)')
        sys.exit(1)
    if '--no-convert' in argv:
        return
    subprocess.check_call([sys.executable, os.path.join(COMMON, 'jo_model.py'), obj, '-o',
                           os.path.join(PROJECT, 'cd', jom or name.upper() + '.JOM'), '--skeleton',
                           os.path.join(out, name + '.json')])
