import bpy, sys
out = sys.argv[sys.argv.index('--') + 1]
for o in bpy.data.objects:
    mods = [m.type for m in getattr(o, 'modifiers', [])]
    if o.type == 'MESH':
        me = o.data
        sides = {}
        for p in me.polygons:
            sides[len(p.vertices)] = sides.get(len(p.vertices), 0) + 1
        print('OBJ', o.name, 'verts', len(me.vertices), 'faces', sides, 'mods', mods, 'dims', tuple(round(d, 3) for d in o.dimensions), 'loc', tuple(round(v, 3) for v in o.location))
    else:
        print('OBJ', o.name, o.type)
bpy.ops.wm.obj_export(filepath=out, export_selected_objects=False, apply_modifiers=True, export_uv=False,
                      export_normals=False, export_materials=False, forward_axis='NEGATIVE_Z', up_axis='Y')
print('WROTE', out)
