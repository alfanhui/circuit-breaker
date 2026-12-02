# Zhou's moves animated in Blender, out to the game: each action on his rig (zhou_rig, in zhou.blend)
# written as a JSON in tools/zhou_mh/actions/, which tools/character.py turns into one of jo's
# animations of the same name (make_zhou.py, then jo_model.py: in ZHOU.JOM beside "form").
#
#   blender -b tools/zhou_mh/zhou.blend --python tools/zhou_mh/actions.py -- tools/zhou_mh/actions
#   blender -b tools/zhou_mh/zhou.blend --python tools/zhou_mh/actions.py -- --rest
#       (makes the action "_rest": his rest pose keyed on every bone, a start for a new move)
#
# How a move is made (docs/CHARACTERS.md, "Animating in Blender"):
#   - in Blender, select zhou_rig, Pose Mode; Action Editor: duplicate "_rest" (his rest pose: arms
#     down, palms in), give it the move's name ("raise", "punch"...), key the bones at each pose;
#   - actions whose names start with "_" aren't exported;
#   - to loop in the game, give the action a custom property "jo_loop" of 1 (Action Editor, the
#     sidebar's Action tab: Custom Properties);
#   - the bones jo plays (his 25): pelvis (and where it is: the whole body moves with it), spine_01,
#     spine_03, neck_01, head, clavicle, upperarm, lowerarm, hand, middle_01 (all the fingers: one
#     bone in the game), thigh, calf, foot. The others (spine_02, the other fingers, the thumb's,
#     ball) are posed in Blender but not seen in the game.
#
# Each frame is sampled at KEY_RATE a second (the game's keys), from the action's first frame to its
# last. A bone's turn is how far it's turned from his rest pose (export.py's: the same rest the body
# is exported in), in his axes; the root is how far the pelvis has moved from where it rests.
import json
import os
import sys

import bpy
from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export   # noqa: E402 (his rest pose, his axes, his scale: the body's own)

KEY_RATE = 20   # keys a second (character.py's)

# His bones (character.py's) -> MakeHuman's
BONES = {'hips': 'pelvis', 'waist': 'spine_01', 'chest': 'spine_03', 'neck': 'neck_01', 'head': 'head'}
for s in 'rl':
    BONES.update({'sh_' + s: 'clavicle_' + s, 'arm_' + s: 'upperarm_' + s, 'fore_' + s: 'lowerarm_' + s,
                  'hand_' + s: 'hand_' + s, 'fing_' + s: 'middle_01_' + s, 'thigh_' + s: 'thigh_' + s,
                  'shin_' + s: 'calf_' + s, 'foot_' + s: 'foot_' + s})

# Blender's axes to his: (x, y, z) = (-X, Z, Y) (export.py's ours()): a turn R in Blender's axes is
# C R C^T in his
C = Matrix(((-1, 0, 0), (0, 0, 1), (0, 1, 0)))


def key_all(rig, action, frame):
    for pb in rig.pose.bones:
        for path in ('location', 'rotation_quaternion' if pb.rotation_mode == 'QUATERNION' else
                     'rotation_axis_angle' if pb.rotation_mode == 'AXIS_ANGLE' else 'rotation_euler', 'scale'):
            pb.keyframe_insert(path, frame=frame, group=pb.name)


def unpose(rig):
    """Back to MakeHuman's rest (the A-pose), as zhou.blend is kept: a pose left on the rig when the
    file is saved is what you'd see on opening it"""
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()


def main():
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    rig = bpy.data.objects['zhou_rig']
    body = bpy.data.objects['zhou_body']
    if rig.animation_data is None:
        rig.animation_data_create()
    rig.animation_data.action = None
    export.rest(rig, body)   # (his rest pose, posed on the rig: the turns are measured from it)
    rest = {b: rig.pose.bones[mh].matrix.to_3x3() for b, mh in BONES.items()}
    pelvis = rig.matrix_world @ rig.pose.bones['pelvis'].head
    pelvis0 = export.ours(pelvis)

    if '--rest' in args:
        # "_rest": the rest pose keyed on every bone, at frame 1 (a new move starts as a copy of it)
        act = bpy.data.actions.get('_rest') or bpy.data.actions.new('_rest')
        act.use_fake_user = True
        rig.animation_data.action = act
        key_all(rig, act, 1)
        rig.animation_data.action = None
        unpose(rig)
        bpy.ops.wm.save_mainfile()
        print('MADE _rest')
        return

    out = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'actions')
    os.makedirs(out, exist_ok=True)
    scene = bpy.context.scene
    fps = scene.render.fps / scene.render.fps_base
    done = []
    for act in bpy.data.actions:
        if act.name.startswith('_'):
            continue
        rig.animation_data.action = act
        start, end = act.frame_range
        count = int(round((end - start) / fps * KEY_RATE)) + 1
        frames = []
        for k in range(count):
            t = start + k * fps / KEY_RATE
            scene.frame_set(int(t), subframe=t - int(t))
            R = {}
            for b, mh in BONES.items():
                turn = rig.pose.bones[mh].matrix.to_3x3() @ rest[b].inverted()
                R[b] = [round(x, 5) for row in (C @ turn @ C.transposed()) for x in row]
            p = export.ours(rig.matrix_world @ rig.pose.bones['pelvis'].head)
            frames.append({'root': [round(p[i] - pelvis0[i], 4) for i in range(3)], 'R': R})
        spec = {'name': act.name, 'loop': bool(act.get('jo_loop', 0)), 'frames': frames}
        json.dump(spec, open(os.path.join(out, act.name + '.json'), 'w', newline='\n'))
        done.append('%s (%d keys, %.2f s%s)' % (act.name, count, (count - 1) / KEY_RATE, ', loops' if spec['loop'] else ''))
    rig.animation_data.action = None
    print('ACTIONS: ' + (', '.join(done) if done else 'none (make one: docs/CHARACTERS.md)'))


if __name__ == '__main__':
    main()
