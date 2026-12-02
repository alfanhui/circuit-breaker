# An example move, made the way one is made by hand in Blender (docs/CHARACTERS.md, "Animating in
# Blender"), but by script: the action "raise", from his rest pose, both arms raised round his
# head and down again, looping. It tests the path from Blender to the game, and the shoulders (an
# arm raised round the head lifts its shoulder: character.py's shrug is for the stances, here the
# clavicle is keyed in Blender).
#
#   blender -b tools/zhou_mh/zhou.blend --python tools/zhou_mh/example_action.py
#
# Then actions.py writes it out (it's saved in zhou.blend).
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import actions   # noqa: E402 (its key_all; importing it runs nothing that writes: see below)
import export    # noqa: E402

rig = bpy.data.objects['zhou_rig']
body = bpy.data.objects['zhou_body']
if rig.animation_data is None:
    rig.animation_data_create()
rig.animation_data.action = None
act = bpy.data.actions.get('raise')
if act:
    bpy.data.actions.remove(act)
act = bpy.data.actions.new('raise')
act.use_fake_user = True
act['jo_loop'] = 1
rig.animation_data.action = act

# Frame 1 and 41: his rest pose (arms down)
export.rest(rig, body)
actions.key_all(rig, act, 1)
actions.key_all(rig, act, 41)
# Frame 21: both arms up round his head, the elbows bent over it, the shoulders lifted with them
# (Blender's axes: Z up, he faces -Y, his right is -X)
for s, sx in (('r', -1.0), ('l', 1.0)):
    export.aim(rig, 'clavicle_' + s, rig.pose.bones['clavicle_' + s].tail - rig.pose.bones['clavicle_' + s].head
               + Vector((0, 0, 0.06)))
    export.aim(rig, 'upperarm_' + s, Vector((sx * 0.55, -0.15, 0.8)))
    export.aim(rig, 'lowerarm_' + s, Vector((-sx * 0.8, -0.1, 0.45)))
    export.aim(rig, 'hand_' + s, Vector((-sx * 0.9, 0.0, 0.1)))
actions.key_all(rig, act, 21)
rig.animation_data.action = None
actions.unpose(rig)
bpy.ops.wm.save_mainfile()
print('MADE raise: frames 1-41, loops')
