#!/usr/bin/env python3
"""
A look at Zhou Xuefeng (tools/make_zhou.py's model and form) on the PC, posed the way jo poses him:
each bone turned about its pivot by its key's angles (X, then Y, then Z of its parent), the keys
in between interpolated as jo does (in a straight line, the short way round). Drawn as VDP1 does
(the painter's sort: one depth a polygon, its centre; front faces only, but for the cloth), lit by
one light. Python's standard library and numpy only: the PNG is written by hand.

    python tools/zhou_view.py OUT.png [--times 0,1.5,3 ...] [--yaw DEG] [--size PX] [--light X,Y,Z]

Each time is one picture of a row; two rows, from in front and from his side (--yaw for the first).
"""
import json
import math
import os
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ZHOU = os.path.join(HERE, 'zhou')


def load():
    pts, groups, faces, mats, shades = [], [], [], {}, []
    group = mat = None
    for line in open(os.path.join(ZHOU, 'zhou.obj')):
        w = line.split()
        if not w:
            continue
        if w[0] == 'v':
            pts.append([float(x) for x in w[1:4]])
            shades.append([float(x) for x in w[4:7]] if len(w) >= 7 else [16 / 31.0] * 3)
            groups.append(group)
        elif w[0] == 'g':
            group = w[1]
        elif w[0] == 'usemtl':
            mat = w[1]
        elif w[0] == 'f':
            faces.append((mat, [int(x.split('/')[0]) - 1 for x in w[1:]]))
    cur = None
    for line in open(os.path.join(ZHOU, 'zhou.mtl')):
        w = line.split()
        if w and w[0] == 'newmtl':
            cur = w[1]
            mats[cur] = {'kd': (1, 1, 1), 'dual': False}
        elif w and w[0] == 'Kd':
            mats[cur]['kd'] = tuple(float(x) for x in w[1:4])
        elif w and w[0] == 'jo_light':
            mats[cur]['unlit'] = w[1] == '0'
        elif w and w[0] == 'jo_dual':
            mats[cur]['dual'] = True
    rig = json.load(open(os.path.join(ZHOU, 'zhou.json')))
    return np.array(pts), groups, faces, mats, rig, np.array(shades)


def rot(axis, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    if axis == 0:
        return np.array(((1, 0, 0), (0, c, -s), (0, s, c)))
    if axis == 1:
        return np.array(((c, 0, s), (0, 1, 0), (-s, 0, c)))
    return np.array(((c, -s, 0), (s, c, 0), (0, 0, 1)))


def pose_at(rig, time):
    """jo's interpolation: the two keys around the time, each angle the short way round"""
    a = next((x for x in rig['animations'] if x['name'] == ANIM), None) if ANIM else rig['animations'][0]
    if a is None:
        sys.exit('no animation "%s": %s' % (ANIM, ', '.join(x['name'] for x in rig['animations'])))
    keys = a['keys']
    kt = max(1, int(round(a['key_time'] * 60))) / 60.0
    n = len(keys)
    time = time % (n * kt)
    k = int(time / kt)
    f = time / kt - k
    k2 = (k + 1) % n

    def val(key, name):
        return np.array(key.get(name, [0, 0, 0]), float)
    root = val(keys[k], 'root') * (1 - f) + val(keys[k2], 'root') * f
    angles = {}
    for b in rig['bones']:
        a0, a1 = val(keys[k], b['name']), val(keys[k2], b['name'])
        angles[b['name']] = a0 + ((a1 - a0 + 180) % 360 - 180) * f
    return root, angles


def matrices(rig, root, angles):
    out = {}
    for b in rig['bones']:   # (a parent is always before its children)
        ang = angles[b['name']]
        r = rot(2, ang[2]) @ rot(1, ang[1]) @ rot(0, ang[0])
        pv = np.array(b['pivot'], float)
        pr, po = (np.eye(3), root) if b['parent'] is None else out[b['parent']]
        out[b['name']] = (pr @ r, pr @ (pv - r @ pv) + po)
    return out


def png(path, rgb):
    h, w, _ = rgb.shape
    raw = b''.join(b'\0' + rgb[y].tobytes() for y in range(h))

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


def fill(img, zbuf_unused, tri, colour, corners=None):
    """A triangle's pixels (screen x, y), filled: colour (5 bits a channel, lit), and corners' gouraud
    offsets (-16..15 a channel) blended across it, added as VDP1 does after jo's light (clamped)"""
    h, w, _ = img.shape
    xs, ys = [p[0] for p in tri], [p[1] for p in tri]
    x0, x1 = max(int(min(xs)), 0), min(int(max(xs)) + 1, w - 1)
    y0, y1 = max(int(min(ys)), 0), min(int(max(ys)) + 1, h - 1)
    if x0 > x1 or y0 > y1:
        return
    gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
    (ax, ay), (bx, by), (cx, cy) = tri
    d = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
    if abs(d) < 1e-9:
        return
    w0 = ((bx - gx) * (cy - gy) - (by - gy) * (cx - gx)) / d
    w1 = ((cx - gx) * (ay - gy) - (cy - gy) * (ax - gx)) / d
    w2 = 1 - w0 - w1
    inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
    if corners is None:
        img[y0:y1 + 1, x0:x1 + 1][inside] = colour
        return
    g = w0[..., None] * corners[0] + w1[..., None] * corners[1] + w2[..., None] * corners[2]
    c5 = np.clip(np.round(colour[None, None, :] + g), 0, 31)
    img[y0:y1 + 1, x0:x1 + 1][inside] = (c5 * 255 / 31).astype(np.uint8)[inside]


def render(model, time, yaw, size, light):
    pts, groups, faces, mats, rig, shades = model
    root, angles = pose_at(rig, time)
    mt = matrices(rig, root, angles)
    # jo's skin (model_format.md, "SKIN"): a point of a bone near its joint follows its parent bone
    # too, up to half at the joint, nothing at the radius (3.5: zhou.json's "skin")
    piv = {b['name']: np.array(b['pivot'], float) for b in rig['bones']}
    par = {b['name']: b['parent'] for b in rig['bones']}
    groups_set = set(groups)
    radius = rig.get('skin', {}).get('radius', 3.5)
    world = []
    for p, g in zip(pts, groups):
        q = mt[g][0] @ p + mt[g][1]
        pa = par.get(g)
        while pa is not None and pa not in groups_set:   # (a bone with no polygons: its parent's)
            pa = par.get(pa)
        if pa is not None:
            d = np.linalg.norm(p - piv[g])
            if d < radius:
                t = d / radius   # (jo_model.py's skin_points: a smooth step, not a straight line)
                w = 0.5 * (1 - t * t * (3 - 2 * t))
                q = q * (1 - w) + (mt[pa][0] @ p + mt[pa][1]) * w
        world.append(q)
    world = np.array(world)
    # The camera: looking at his middle from `yaw` round him, a little above
    cam = rot(0, 8) @ rot(1, yaw)
    # (following him along his line: his root's offset, at his middle's height; --head: his face)
    centre = np.array((root[0], 40.0, root[2])) if not HEAD else world[np.argmax(world[:, 1])] - np.array((0, HEAD_DROP, 0))
    if HAND:
        centre = world[[i for i, g in enumerate(groups) if g == 'hand_' + HAND]].mean(axis=0)
    if PART:
        centre = world[[i for i, g in enumerate(groups) if g == PART]].mean(axis=0)
    view = (world - centre) @ cam.T
    dist = 170.0
    scale = size * (2.4 if not HEAD else (16.0 if HEAD_DROP < 10 else 6.0)) * ZOOM
    img = np.zeros((size, size, 3), np.uint8)
    img[:] = (14, 16, 22)
    # The floor's line
    L = np.array(light, float)
    L = L / np.linalg.norm(L)
    polys = []
    for mat, idx in faces:
        v = view[idx]
        z = dist - v[:, 2]   # (the camera looks along -z of the view: depth grows away)
        if np.any(z < 1):
            continue
        sx = size / 2 + v[:, 0] * scale / z
        sy = size * 0.55 - v[:, 1] * scale / z
        # Its normal in the world (for the light) and on the screen (front or back)
        wp = world[idx]
        n = np.cross(wp[1] - wp[0], wp[2] - wp[0])
        if len(idx) > 3:
            n = n + np.cross(wp[2] - wp[0], wp[3] - wp[0])
        nn = np.linalg.norm(n)
        if nn < 1e-9:
            continue
        n /= nn
        area = 0.0
        for k in range(len(idx)):
            area += sx[k] * sy[(k + 1) % len(idx)] - sx[(k + 1) % len(idx)] * sy[k]
        dual = mats.get(mat, {}).get('dual', False)
        if area > 0 and not dual:   # (counterclockwise in the OBJ is the front; y's down on the screen)
            continue
        if area > 0:
            n = -n
        # jo's light (3d.c, jo_3d_apply_light): d the cosine of the normal and the way the light
        # goes; each 5 bit channel + (-16 d), clamped to 0..31. --light is where it comes from
        d = -float(np.dot(n, L))
        level = 0 if mats.get(mat, {}).get('unlit') else int(round(-16 * d))
        kd = np.array(mats.get(mat, {'kd': (1, 0, 1)})['kd'])
        c5 = np.clip(np.round(kd * 31) + level, 0, 31)
        offs = np.round(shades[idx] * 31) - 16      # each corner's gouraud: 16 leaves the colour
        polys.append((float(np.mean(z)), list(zip(sx, sy)), c5.astype(float), offs))
    polys.sort(key=lambda q: -q[0])   # far first, as VDP1
    for _, sp, colour, offs in polys:
        for k in range(1, len(sp) - 1):
            fill(img, None, [sp[0], sp[k], sp[k + 1]], colour, [offs[0], offs[k], offs[k + 1]])
    return img


HEAD = False
HEAD_DROP = 4.5
ZOOM = 1.0
HAND = None   # --hand r|l: follow that hand, close
ANIM = None   # --anim NAME: that animation (the first, "form", if not said)
PART = None   # --part GROUP: follow that bone's points (sh_r: the right shoulder), at the --upper zoom


def main():
    global HEAD
    args = sys.argv[1:]
    out = args.pop(0)
    times = [0.0, 3.5, 5.0, 6.2, 8.0, 9.5, 11.0, 12.6, 14.3, 16.0]
    yaw, size, light = 25.0, 220, (0.3, 1.0, 0.6)
    while args:
        a = args.pop(0)
        if a == '--times':
            times = [float(x) for x in args.pop(0).split(',')]
        elif a == '--yaw':
            yaw = float(args.pop(0))
        elif a == '--size':
            size = int(args.pop(0))
        elif a == '--head':
            HEAD = True
        elif a == '--upper':   # (the shoulders and arms: the head's zoom, lower)
            HEAD = True
            global HEAD_DROP
            HEAD_DROP = 18.0
        elif a == '--zoom':
            global ZOOM
            ZOOM = float(args.pop(0))
        elif a == '--anim':
            global ANIM
            ANIM = args.pop(0)
        elif a == '--part':
            global PART
            PART = args.pop(0)
            HEAD = True
            HEAD_DROP = 18.0
        elif a == '--hand':
            global HAND
            HAND = args.pop(0)
            HEAD = True
        elif a == '--light':
            light = tuple(float(x) for x in args.pop(0).split(','))
    model = load()
    rows = []
    for y in (yaw, yaw + 90):
        rows.append(np.concatenate([render(model, t, y, size, light) for t in times], axis=1))
    png(out, np.concatenate(rows, axis=0))
    print('wrote', out)


if __name__ == '__main__':
    main()
