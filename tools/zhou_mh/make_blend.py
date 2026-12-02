# Zhou's body, made once by MakeHuman (MPFB 2, in Blender): his sliders on its low-poly topology
# (proxy741: 730 quads), its "game_engine" skeleton, the holes for its eyes and mouth closed, and
# his colours (materials) given to each polygon. Saved as tools/zhou_mh/zhou.blend: from then on
# that file is his body, to edit by hand in Blender (docs/CHARACTERS.md); export.py reads it.
#
#   blender -b --python tools/zhou_mh/make_blend.py -- tools/zhou_mh/zhou.blend
#
# Running it again makes a new body and overwrites the file: edits made in Blender are lost.
#
# Blender's axes: Z up, he faces -Y, his right is -X, metres. MPFB's rest pose is an A-pose.
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

from bl_ext.blender_org.mpfb.services.assetservice import AssetService
from bl_ext.blender_org.mpfb.services.humanservice import HumanService
from bl_ext.blender_org.mpfb.services.targetservice import TargetService

OUT = sys.argv[sys.argv.index('--') + 1]

# His sliders (0..1, MakeHuman's macros): a man in his late twenties, lean and strong, of East Asian
# descent. Changing these and running this again makes another body on the same topology
SLIDERS = {'gender': 1.0, 'age': 0.5, 'muscle': 0.75, 'weight': 0.35, 'height': 0.55, 'proportions': 0.6,
           'race': {'asian': 1.0, 'caucasian': 0.0, 'african': 0.0}}

# His colours: the names make_zhou.py's COLOURS know (it gives each its colour and light)
MATERIALS = {
    'jacket': (0.07, 0.07, 0.09), 'collar': (0.07, 0.07, 0.09), 'cuff': (0.62, 0.60, 0.55),
    'pants': (0.06, 0.06, 0.07), 'shoes': (0.03, 0.03, 0.035), 'skin': (0.52, 0.38, 0.28),
    'hair': (0.04, 0.035, 0.03), 'brow': (0.10, 0.08, 0.07), 'eye': (0.06, 0.05, 0.045),
    'lip': (0.36, 0.20, 0.16),
}

# MakeHuman's bones -> his (make_zhou.py's), for the colours' rules
OURS = {'Root': 'hips', 'pelvis': 'hips', 'spine_01': 'waist', 'spine_02': 'lapel', 'spine_03': 'chest',
        'neck_01': 'neck', 'head': 'head'}
for s in 'lr':
    OURS.update({'clavicle_' + s: 'sh_' + s, 'upperarm_' + s: 'arm_' + s, 'lowerarm_' + s: 'fore_' + s,
                 'hand_' + s: 'hand_' + s, 'thigh_' + s: 'thigh_' + s, 'calf_' + s: 'shin_' + s,
                 'foot_' + s: 'foot_' + s, 'ball_' + s: 'foot_' + s})
    for f in ('thumb', 'index', 'middle', 'ring', 'pinky'):
        for k in (1, 2, 3):
            OURS['%s_%02d_%s' % (f, k, s)] = 'hand_' + s if f == 'thumb' else 'fing_' + s


def make():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    macros = TargetService.get_default_macro_info_dict()
    macros.update(SLIDERS)
    base = HumanService.create_human(macro_detail_dict=macros)
    rig = HumanService.add_builtin_rig(base, 'game_engine', import_weights=True)
    proxy = AssetService.find_asset_absolute_path('proxy741/proxy741.proxy', asset_subdir='proxymeshes')
    body = HumanService.add_mhclo_asset(proxy, base, asset_type='Proxymeshes', material_type='NONE')
    for m in list(body.modifiers):
        if m.type == 'SUBSURF':
            body.modifiers.remove(m)   # (its quads as they are: VDP1 draws each one)
    body.name = 'zhou_body'
    rig.name = 'zhou_rig'
    base.hide_set(True)
    base.hide_render = True
    return rig, body


def owner_of(body):
    """Each point's bone (his names): the heaviest of its weights, summed by his bones"""
    names = {g.index: OURS.get(g.name) for g in body.vertex_groups}
    out = []
    for v in body.data.vertices:
        w = {}
        for g in v.groups:
            if names.get(g.group):
                w[names[g.group]] = w.get(names[g.group], 0.0) + g.weight
        out.append(max(w, key=w.get) if w else None)
    return out


def close_holes(body):
    """The eyes' holes and the mouth's slit (MakeHuman puts eyes and teeth there, other meshes): closed
    with quads of their own, the eyes and the mouth"""
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bm.edges.ensure_lookup_table()
    border = [e for e in bm.edges if len(e.link_faces) == 1]
    loops, seen = [], set()
    for e in border:
        if e in seen:
            continue
        loop, v, edge = [e.verts[0]], e.verts[1], e
        seen.add(e)
        while v is not loop[0]:
            loop.append(v)
            edge = next(x for x in v.link_edges if x in border and x not in seen)
            seen.add(edge)
            v = edge.other_vert(v)
        loops.append(loop)
    made = []
    for loop in loops:
        n = len(loop)
        # (a fan of quads from the loop's first point: n = 6, an eye, two quads; 12, the mouth, five)
        for k in range(1, n - 2, 2):
            f = bm.faces.new((loop[0], loop[k], loop[k + 1], loop[k + 2]))
            made.append((f, sum((v.co for v in loop), Vector()) / n))
    for f, c in made:
        # (its front the way its neighbours': each edge it shares with one is walked the other way
        # round. Facing -Y alone got the mouth's slit wrong: too thin to have a direction)
        for loop in f.loops:
            other = [x for x in loop.edge.link_loops if x.face is not f and x.face not in [g for g, _ in made]]
            if other:
                if other[0].vert is loop.vert:
                    f.normal_flip()
                break
    bm.normal_update()
    bm.to_mesh(body.data)
    ids = [f.index for f, _ in made]
    centres = [c for _, c in made]
    bm.free()
    return ids, centres


def colour(body, rig, hole_faces, hole_centres):
    for name, rgb in MATERIALS.items():
        mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        mat.diffuse_color = (*rgb, 1.0)
        body.data.materials.append(mat)
    slot = {m.name: k for k, m in enumerate(body.data.materials)}
    bones = rig.data.bones
    owner = owner_of(body)
    pelvis_z = bones['pelvis'].head_local.z
    neck_z = bones['neck_01'].head_local.z
    head_z = bones['head'].head_local.z
    mouth_z = min(c.z for c in hole_centres)
    eye_z = max(c.z for c in hole_centres)
    top_z = max(v.co.z for v in body.data.vertices)
    for poly in body.data.polygons:
        vs = [body.data.vertices[i] for i in poly.vertices]
        c = sum((v.co for v in vs), Vector()) / len(vs)
        bs = [owner[v.index] for v in vs]
        main = max(set(bs), key=bs.count)
        if poly.index in hole_faces:
            mat = 'lip' if abs(c.z - mouth_z) < abs(c.z - eye_z) else 'eye'
        elif any(b and b.startswith('foot_') for b in bs):
            mat = 'shoes'
        elif main and main.startswith(('hand_', 'fing_')):
            mat = 'skin'
        elif main and main.startswith('fore_'):
            s = main[-1]
            b = bones['lowerarm_' + s]
            t = (c - b.head_local).dot((b.tail_local - b.head_local).normalized()) / b.length
            mat = 'cuff' if t > CUFF_AT else 'jacket'   # (the turned-back cuff: from the ring cut_cuffs made)
        elif main and main.startswith(('thigh_', 'shin_')):
            mat = 'pants'
        elif main in ('neck', 'head'):
            # The collar: the neck's lowest ring; the brows: just above the eyes, in front; the hair:
            # the crown and the back of the head down to the nape, short at the temples
            if c.z < neck_z + 0.03:
                mat = 'collar'
            elif c.y < -0.06 and eye_z + 0.008 < c.z < eye_z + 0.03 and 0.012 < abs(c.x) < 0.055:
                mat = 'brow'
            elif c.z > top_z - 0.075 + 0.02 * (1 if c.y < 0 else 0) or (c.y > 0.02 and c.z > head_z + 0.03):
                mat = 'hair'
            else:
                mat = 'skin'
        else:
            mat = 'pants' if c.z < pelvis_z - 0.05 else 'jacket'   # (the jacket to the hip)
        poly.material_index = slot[mat]


def cut_cuffs(body, rig):
    """A ring of edges round each forearm, CUFF_AT of the way from the elbow to the wrist: where the
    sleeve's pale cuff begins. proxy741's forearm is one long ring of quads from the elbow to the
    wrist: a colour's edge needs an edge loop to lie on (8 quads more an arm)"""
    bm = bmesh.new()
    bm.from_mesh(body.data)
    rings = {}
    for s in 'lr':
        b = rig.data.bones['lowerarm_' + s]
        axis = (b.tail_local - b.head_local).normalized()
        at = b.head_local + (b.tail_local - b.head_local) * CUFF_AT
        # (the quads crossed by the plane square to the forearm there, near its bone)
        faces = [f for f in bm.faces if any((v.co - at).dot(axis) < 0 for v in f.verts) and
                 any((v.co - at).dot(axis) > 0 for v in f.verts) and
                 ((f.calc_center_median() - at) - axis * (f.calc_center_median() - at).dot(axis)).length < 0.08]
        geom = list({v for f in faces for v in f.verts}) + list({e for f in faces for e in f.edges}) + faces
        cut = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=at, plane_no=axis)
        rings[s] = [v.index for v in cut['geom_cut'] if isinstance(v, bmesh.types.BMVert)]
    bm.to_mesh(body.data)
    bm.free()
    # (the ring's weights are blended from the elbow's and the wrist's: it'd go with the hand. It's
    # the sleeve's: all the forearm's)
    for s, ids in rings.items():
        for g in body.vertex_groups:
            if g.name.startswith(('hand_', 'thumb_', 'index_', 'middle_', 'ring_', 'pinky_')):
                g.remove(ids)
        body.vertex_groups['lowerarm_' + s].add(ids, 1.0, 'REPLACE')


CUFF_AT = 0.68
rig, body = make()
cut_cuffs(body, rig)
holes, centres = close_holes(body)
colour(body, rig, holes, centres)
bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(OUT))
print('SAVED', OUT, len(body.data.polygons), 'polygons')
