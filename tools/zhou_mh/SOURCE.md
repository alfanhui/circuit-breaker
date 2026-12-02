# Zhou's body: where it comes from

Made 2026-12-02 by `make_blend.py`, in Blender 4.4.3, with **MPFB 2.0.18** (MakeHuman Plugin For
Blender, from Blender's extension site: https://extensions.blender.org/add-ons/mpfb/).

- **The body:** MakeHuman's base mesh shaped by its sliders, on its low-poly topology **proxy741**
  (730 quads, 741 points), with its **game_engine** skeleton and skin weights.
- **The asset pack:** `proxy741` comes from MakeHuman's system asset pack,
  `makehuman_system_assets_cc0.zip` (268 MB), from
  https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html (mirror 2:
  files2.makehumancommunity.org). The pack's page lists each asset, proxy741 among them, as
  **CC0**.
- **The licence of what it makes:** MPFB's code is GPL 3; the human models it makes are CC0
  (MakeHuman's licence: https://static.makehumancommunity.org/about/license.html). Nothing of
  MPFB's code is in the game: only the mesh, its weights and its skeleton's joints.
- **His sliders** (`make_blend.py`, SLIDERS): gender 1.0, age 0.5, muscle 0.75, weight 0.35,
  height 0.55, proportions 0.6, race asian 1.0.
- **Changed on top**, by `make_blend.py`:
  - the holes MakeHuman leaves for the eyes and the mouth (its eyes and teeth are other meshes)
    closed with quads of their own: 9 quads;
  - a ring of edges round each forearm for the cuff's edge: 12 quads;
  - his colours (materials) given to each polygon.

So 751 polygons. `zhou.blend` is the source from then on: edits made in Blender are his body
(docs/CHARACTERS.md). Running `make_blend.py` again makes a new one and overwrites them.

The asset pack itself isn't kept here (268 MB): it's unpacked into MPFB's own data folder
(SKILLS.md, "MakeHuman in Blender").
