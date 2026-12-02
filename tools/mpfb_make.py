# A trial (2026-12-02), run inside Blender: MakeHuman's body generator (MPFB 2, a Blender extension, its
# models CC0) on its low-poly topology proxy741 (730 quads, 741 points, the same for every body),
# with its "game_engine" skeleton. Makes a few bodies by its sliders (sex, age, muscle, weight,
# height, race) and writes each as an OBJ (Y up) and its joints as JSON, for our pipeline to read.
#
#   blender -b --python tools/mpfb_make.py -- OUT_FOLDER
#
# Needs MPFB installed (Blender: Get Extensions, "MPFB") and MakeHuman's system asset pack
# (makehuman_system_assets_cc0.zip, CC0) unpacked into MPFB's user data folder (SKILLS.md).
out = sys.argv[sys.argv.index('--') + 1]
from bl_ext.blender_org.mpfb.services.humanservice import HumanService
from bl_ext.blender_org.mpfb.services.targetservice import TargetService
from bl_ext.blender_org.mpfb.services.assetservice import AssetService
VARIANTS = {
    'male':      dict(gender=1.0, muscle=0.5, weight=0.5, race={'asian': 1.0, 'caucasian': 0.0, 'african': 0.0}),
    'female':    dict(gender=0.0, muscle=0.5, weight=0.5, race={'asian': 1.0, 'caucasian': 0.0, 'african': 0.0}),
    'male_big':  dict(gender=1.0, muscle=1.0, weight=0.8, height=0.8, race={'asian': 0.0, 'caucasian': 0.5, 'african': 0.5}),
    'female_old': dict(gender=0.0, age=0.9, weight=0.7, height=0.3, race={'asian': 0.0, 'caucasian': 1.0, 'african': 0.0}),
}
proxy = AssetService.find_asset_absolute_path('proxy741/proxy741.proxy', asset_subdir='proxymeshes') or \
        AssetService.find_asset_absolute_path('proxy741', asset_subdir='proxymeshes')
print('PROXY', proxy)
report = {}
for name, macros in VARIANTS.items():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    md = TargetService.get_default_macro_info_dict()
    md.update(macros)
    base = HumanService.create_human(macro_detail_dict=md)
    rig = HumanService.add_builtin_rig(base, 'game_engine', import_weights=True)
    px = HumanService.add_mhclo_asset(proxy, base, asset_type='Proxymeshes', material_type='NONE')
    dg = bpy.context.evaluated_depsgraph_get()
    ev = px.evaluated_get(dg)
    me = ev.to_mesh()
    mw = px.matrix_world
    verts = [tuple(mw @ v.co) for v in me.vertices]
    faces = [list(p.vertices) for p in me.polygons]
    ev.to_mesh_clear()
    with open(os.path.join(out, name + '.obj'), 'w') as f:
        for v in verts:
            f.write('v %.5f %.5f %.5f\n' % (v[0], v[2], -v[1]))   # Blender Z up -> OBJ Y up
        for p in faces:
            f.write('f ' + ' '.join(str(i + 1) for i in p) + '\n')
    joints = {}
    for b in rig.data.bones:
        h = rig.matrix_world @ b.head_local
        t = rig.matrix_world @ b.tail_local
        joints[b.name] = {'head': [h[0], h[2], -h[1]], 'tail': [t[0], t[2], -t[1]], 'parent': b.parent.name if b.parent else None}
    json.dump(joints, open(os.path.join(out, name + '_joints.json'), 'w'), indent=1)
    sizes = {}
    for p in faces:
        sizes[len(p)] = sizes.get(len(p), 0) + 1
    report[name] = {'verts': len(verts), 'faces': len(faces), 'by_sides': sizes, 'bones': len(joints),
                    'height': max(v[2] for v in verts) - min(v[2] for v in verts)}
    print('MADE', name, report[name])
json.dump(report, open(os.path.join(out, 'report.json'), 'w'), indent=1)
