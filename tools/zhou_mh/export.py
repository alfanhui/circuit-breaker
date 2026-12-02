# Zhou's body out of Blender (tools/zhou_mh/zhou.blend, made by make_blend.py, then edited by hand):
# posed from MakeHuman's A-pose to his rest pose (the arms hanging, the palms in, the legs straight),
# and written for make_zhou.py, in his axes and units:
#
#   blender -b tools/zhou_mh/zhou.blend --python tools/zhou_mh/export.py -- tools/zhou_mh/out
#
#   body.obj      the posed mesh, its polygons with their materials (usemtl)
#   weights.json  each point's bones and weights (his bone names)
#   joints.json   his skeleton's joints at rest (make_zhou.py's J)
#
# It checks what the Saturn needs and stops if a rule is broken (docs/CHARACTERS.md, "Rules").
#
# His axes (jo_model.py's, OBJ): Y up, he faces -Z, his right +X; Blender's: Z up, he faces -Y, his
# right -X. So (x, y, z) = (-X, Z, Y). His units: his crown at CROWN (the game's scale for him)
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else None
CROWN = 79.4          # his height in game units (make_zhou.py's form is written for it)
MAX_POLYGONS = 900    # (CPU: each posed point is transformed every frame. 863 held 30 fps, CPU 69-77 %)
KNOWN = {'jacket', 'collar', 'cuff', 'pants', 'shoes', 'skin', 'hair', 'brow', 'eye', 'lip'}

OURS = {'Root': 'hips', 'pelvis': 'hips', 'spine_01': 'waist', 'spine_02': 'lapel', 'spine_03': 'chest',
        'neck_01': 'neck', 'head': 'head'}
for s in 'lr':
    OURS.update({'clavicle_' + s: 'sh_' + s, 'upperarm_' + s: 'arm_' + s, 'lowerarm_' + s: 'fore_' + s,
                 'hand_' + s: 'hand_' + s, 'thigh_' + s: 'thigh_' + s, 'calf_' + s: 'shin_' + s,
                 'foot_' + s: 'foot_' + s, 'ball_' + s: 'foot_' + s})
    for f in ('thumb', 'index', 'middle', 'ring', 'pinky'):
        for k in (1, 2, 3):
            OURS['%s_%02d_%s' % (f, k, s)] = 'hand_' + s if f == 'thumb' else 'fing_' + s
# How deep each of his bones is (a point near a joint goes to the bone below: jo's skin then
# blends it with the one above, make_zhou.py)
DEPTH = {'hips': 0, 'waist': 1, 'lapel': 2, 'chest': 2, 'neck': 3, 'head': 4}
for s in 'lr':
    DEPTH.update({'sh_' + s: 3, 'arm_' + s: 4, 'fore_' + s: 5, 'hand_' + s: 6, 'fing_' + s: 7,
                  'thigh_' + s: 1, 'shin_' + s: 2, 'foot_' + s: 3})

problems = []


def ours(v):
    """Blender's axes and metres to his"""
    return [-v.x * SCALE, v.z * SCALE, v.y * SCALE]


def aim(rig, name, target_dir):
    """Turn a bone (its pose) so it points along target_dir (Blender's axes), about its head"""
    pb = rig.pose.bones[name]
    head = pb.head.copy()
    now = (pb.tail - pb.head).normalized()
    turn = now.rotation_difference(target_dir.normalized()).to_matrix().to_4x4()
    pb.matrix = Matrix.Translation(head) @ turn @ Matrix.Translation(-head) @ pb.matrix
    bpy.context.view_layer.update()


def twist(rig, name, angle):
    pb = rig.pose.bones[name]
    head = pb.head.copy()
    axis = (pb.tail - pb.head).normalized()
    turn = Matrix.Rotation(angle, 4, axis)
    pb.matrix = Matrix.Translation(head) @ turn @ Matrix.Translation(-head) @ pb.matrix
    bpy.context.view_layer.update()


def pose(rig):
    """His rest pose (make_zhou.py's J at rest): the arms hanging a little out from the shoulders,
    the forearms straight down, the hands on along them, the palms toward the thighs, the thumbs
    forward; the legs straight down, the feet flat"""
    for s, sx in (('r', -1.0), ('l', 1.0)):          # (sx: his side, in Blender's x)
        aim(rig, 'upperarm_' + s, Vector((sx * 0.13, 0.03, -1.0)))
        aim(rig, 'lowerarm_' + s, Vector((sx * 0.06, -0.05, -1.0)))
        # The palm: the knuckles' line (the index's root to the little finger's) along -Y, forward
        # (then the thumb is forward and the palm faces the thigh). Turned about the forearm, by
        # what's left to turn
        pb = rig.pose.bones
        across = (pb['index_01_' + s].head - pb['pinky_01_' + s].head)
        axis = (pb['lowerarm_' + s].tail - pb['lowerarm_' + s].head).normalized()
        across = (across - axis * across.dot(axis)).normalized()
        want = Vector((0, -1.0, 0))
        want = (want - axis * want.dot(axis)).normalized()
        angle = math.atan2(axis.dot(across.cross(want)), across.dot(want))
        twist(rig, 'lowerarm_' + s, angle)
        hand_dir = pb['middle_01_' + s].head - pb['hand_' + s].head
        aim_from = (pb['hand_' + s].tail - pb['hand_' + s].head).normalized()
        # (the hand straight on along the forearm: its bone turned by the turn from where its
        # fingers point to where the forearm does)
        turn = hand_dir.normalized().rotation_difference(axis)
        aim(rig, 'hand_' + s, turn @ aim_from)
        # The fingers straight on along the hand (MakeHuman's rest curls them a little: his rest
        # is the open hand, make_zhou.py's keys curl them by one bone, fing_)
        for f in ('index', 'middle', 'ring', 'pinky'):
            for k in (1, 2, 3):
                aim(rig, '%s_%02d_%s' % (f, k, s), axis)
        aim(rig, 'thigh_' + s, Vector((sx * 0.01, 0.02, -1.0)))
        aim(rig, 'calf_' + s, Vector((sx * 0.01, -0.03, -1.0)))
        # The foot: its sole flat (from the ankle to the ball level with the floor, ahead)
        f = pb['foot_' + s]
        d = f.tail - f.head
        aim(rig, 'foot_' + s, Vector((d.x, d.y, -abs(d.length) * 0.45)))
        b = pb['ball_' + s]
        d = b.tail - b.head
        aim(rig, 'ball_' + s, Vector((d.x, d.y, 0.0)))


def rest(rig, body):
    """His rest pose on the rig (the pose left in the file undone first), and the scale from
    Blender's metres to his units (his crown at CROWN). Returns the floor (his lowest point, in his
    units, before it's moved to 0): actions.py measures from the same rest"""
    global SCALE
    # (his rest first: a pose left in the file by trying him out in Blender would be exported)
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    top = max((body.matrix_world @ v.co).z for v in body.data.vertices)
    SCALE = CROWN / top
    pose(rig)
    dg = bpy.context.evaluated_depsgraph_get()
    ev = body.evaluated_get(dg)
    mesh = ev.to_mesh()
    floor = min((body.matrix_world @ v.co).z for v in mesh.vertices) * SCALE
    ev.to_mesh_clear()
    return floor


def main():
    global SCALE
    rig = bpy.data.objects['zhou_rig']
    body = bpy.data.objects['zhou_body']
    for o in bpy.data.objects:
        if o.type == 'MESH' and o is not body:
            o.hide_viewport = True   # (only his body: the base mesh MakeHuman fits it to isn't drawn)

    rest(rig, body)

    # The posed mesh, as the armature leaves it
    dg = bpy.context.evaluated_depsgraph_get()
    ev = body.evaluated_get(dg)
    mesh = ev.to_mesh()
    mw = body.matrix_world
    pts = [ours(mw @ v.co) for v in mesh.vertices]
    floor = min(p[1] for p in pts)
    pts = [[p[0], p[1] - floor, p[2]] for p in pts]

    # The rules (docs/CHARACTERS.md)
    names = [m.name if m else '' for m in body.data.materials]
    faces = []
    for poly in mesh.polygons:
        if len(poly.vertices) != 4:
            problems.append('polygon %d has %d corners: quads only' % (poly.index, len(poly.vertices)))
        mat = names[poly.material_index] if names else ''
        if mat.split('.')[0] not in KNOWN:
            problems.append('polygon %d: material "%s" isn\'t one of %s' % (poly.index, mat, sorted(KNOWN)))
        faces.append((mat.split('.')[0], list(poly.vertices)))
    # A closed skin, every face the same way round: each edge used by two faces, walked once each way
    # (an open edge: a hole you see through; the same way twice: a face turned inside out)
    walks = {}
    for _, idx in faces:
        for k in range(len(idx)):
            e = (idx[k], idx[(k + 1) % len(idx)])
            walks[e] = walks.get(e, 0) + 1
    for (a, b), n in walks.items():
        if n > 1:
            problems.append('edge %d-%d: two faces either side of it are turned the same way (Recalculate Outside)' % (a, b))
        elif (b, a) not in walks:
            problems.append('edge %d-%d is open: a hole (fill it, or a face was deleted)' % (a, b))
    if len(faces) > MAX_POLYGONS:
        problems.append('%d polygons: %d at most' % (len(faces), MAX_POLYGONS))

    groups = {g.index: g.name for g in body.vertex_groups}
    weights = []
    for v in body.data.vertices:
        w = {}
        for g in v.groups:
            b = OURS.get(groups.get(g.group))
            if b and g.weight > 0.0:
                w[b] = w.get(b, 0.0) + g.weight
        if not w:
            problems.append('point %d has no weight on a bone of his' % v.index)
        weights.append({k: round(x, 4) for k, x in w.items()})
    ev.to_mesh_clear()

    # His orientation, checked: the right hand at +X, the nose and the toes toward -Z
    pb = rig.pose.bones
    def joint(name, tail=False):
        v = rig.matrix_world @ (pb[name].tail if tail else pb[name].head)
        p = ours(v)
        return [p[0], p[1] - floor, p[2]]
    J = {'hips': joint('pelvis'), 'waist': joint('spine_01'), 'chest': joint('spine_03'),
         'neck': joint('neck_01'), 'head': joint('head')}
    J['turn'] = J['hips']
    J['lapel'] = [J['chest'][0], J['chest'][1] + 5.0, J['chest'][2]]   # (the jacket's lagging front: make_zhou)
    for s in 'rl':
        J['sh_' + s] = joint('clavicle_' + s)     # (the shoulder: it rises with the arm, make_zhou.py)
        J['arm_' + s] = joint('upperarm_' + s)
        J['fore_' + s] = joint('lowerarm_' + s)
        J['hand_' + s] = joint('hand_' + s)
        J['fing_' + s] = joint('middle_01_' + s)
        J['tip_' + s] = joint('middle_03_' + s, tail=True)
        J['thigh_' + s] = joint('thigh_' + s)
        J['leg_' + s] = J['thigh_' + s]
        J['shin_' + s] = joint('calf_' + s)
        J['foot_' + s] = joint('foot_' + s)
        J['toe_' + s] = joint('ball_' + s, tail=True)
    if not J['hand_r'][0] > 0 > J['hand_l'][0]:
        problems.append('his right hand isn\'t at +X')
    nose = min(pts, key=lambda p: p[2] if p[1] > J['head'][1] else 1e9)
    if not (nose[2] < J['head'][2] and J['toe_r'][2] < J['foot_r'][2]):
        problems.append('he doesn\'t face -Z (the nose, the toes)')

    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, 'body.obj'), 'w', newline='\n') as f:
        f.write('# Zhou\'s body: tools/zhou_mh/export.py, from zhou.blend\n')
        for p in pts:
            f.write('v %.4f %.4f %.4f\n' % tuple(p))
        last = None
        for mat, idx in faces:
            if mat != last:
                f.write('usemtl %s\n' % mat)
                last = mat
            # (his axes are Blender's turned, not mirrored: (-X, Z, Y) has determinant +1, so each
            # face's corners keep their order and its front. Reversed, he came out inside out)
            f.write('f ' + ' '.join(str(i + 1) for i in idx) + '\n')
    json.dump(weights, open(os.path.join(OUT, 'weights.json'), 'w', newline='\n'))
    json.dump({k: [round(c, 4) for c in v] for k, v in J.items()}, open(os.path.join(OUT, 'joints.json'), 'w', newline='\n'),
              indent=1)
    print('EXPORTED %d points, %d polygons, crown %.1f, scale %.2f' % (len(pts), len(faces), max(p[1] for p in pts), SCALE))
    heaviest = {}
    for w in weights:
        if w:
            b = max(w, key=w.get)
            heaviest[b] = heaviest.get(b, 0) + 1
    print('points by their heaviest bone:', ', '.join('%s %d' % kv for kv in sorted(heaviest.items())))
    if problems:
        print('PROBLEMS (%d):' % len(problems))
        for p in problems[:20]:
            print('  ' + p)
        sys.exit(1)



if __name__ == '__main__':
    main()