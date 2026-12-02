# Zhou's body: where it comes from

`human_male.blend`: "Low-poly human male" by VideroBoy, from OpenGameArt:
https://opengameart.org/content/low-poly-human-male
Licence: **CC0** (public domain: no credit required). Downloaded 2026-12-01.
350 quads, mirrored (a Mirror modifier) to 700; 712 points; a T-pose, ~17.3 units tall.

`human_male_tpose.obj`: that mesh as it is (the mirror applied, Y up), exported by Blender 4.4
(`blender -b --disable-autoexec human_male.blend --python tools/zhou_base/blend_to_obj.py -- OUT.obj`).

Chosen (the user, 2026-12-01: "The body is still a barrel and not human. Look only for open source
models you can use to base the structure on") over the Sketchfab shortlist: CC0, all quads, edge
loops at the joints, and no account needed to download it.

Since 2026-12-01 (the user: "I didn't mean only the body to change, I meant the whole model") the
whole mesh is Zhou: its head (190 quads: ears, nose, sockets, jaw) and its mitten hands too, in
place of the rings make_zhou.py used to build them from. His face's marks and hair are its own
polygons coloured; his clothes are its polygons coloured and moved a little out (zhou_base.py).
