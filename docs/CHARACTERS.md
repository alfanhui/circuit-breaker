# Characters: editing a body in Blender and bringing it back

How a character's body gets from Blender into the game, what the Saturn needs from it, and the
steps to edit Zhou (or start another character) yourself. Written 2026-12-02, for Zhou's body from
MakeHuman (`tools/zhou_mh/`).

## The pipeline at a glance

```
make_blend.py ──> zhou.blend ──(you edit in Blender)──> export.py ──> zhou_mh/out/
   (once: MakeHuman's sliders)                          (poses him,     body.obj
                                                         checks rules)  weights.json
                                                                        joints.json
                                                                            │
         make_zhou.py <──── mh_body.py (reads out/, smooths the jacket, flattens quads)
    (his colours, frog buttons, form)
              │  uses character.py (model, shading, skeleton, stances, cloth, keys, checks)
              │  <──── zhou_mh/actions/*.json <── actions.py <── zhou.blend's actions
              ▼                                   (his moves animated in Blender)
     tools/zhou/zhou.obj + .json ──> jo_model.py ──> cd/ZHOU.JOM ──> compile.bat ──> game.iso
              │
              └──> make_zhou_shadow.py ──> jo_model.py ──> cd/ZHOUSH.JOM (his shadow's stand-in)
```

- **`tools/make_zhou_shadow.py`**: his shadow's model, run by `make_zhou.py` at its end. One box
  per part of his body (19 boxes, 76 quads, 6.5 KB) on the same 25 bones, no animations: the game
  draws it in ZHOU.JOM's pose, squashed flat along the light, in VDP2's shadow colour
  (`kept_draw.c`). Change his skeleton and the two are made again together; the game checks the
  bone counts match and draws no shadow if they don't. Another character needs its own (the script
  reads `tools/zhou/` for now).

- **`tools/zhou_mh/zhou.blend`**: the source of truth. His body (`zhou_body`), his skeleton
  (`zhou_rig`) and MakeHuman's hidden base mesh (`Human`). Edit this one.
- **`make_blend.py`**: makes `zhou.blend` from MakeHuman's sliders. Run it only to start again:
  it **overwrites** the file and loses your edits and your moves (the actions are in it too).
- **`export.py`**: run inside Blender. It poses him from MakeHuman's A-pose to his rest pose (arms
  hanging, palms in), checks the rules below, and writes `out/`. Keep `out/` in git with the
  `.blend`: then building the game never needs Blender, only changing his body does.
- **`actions.py`**: run inside Blender. It writes each of his actions (moves animated in Blender)
  to `actions/` (see "Animating in Blender").
- **`tools/mh_body.py`**, **`tools/character.py`** and **`tools/make_zhou.py`**: plain Python, on the
  PC. They turn `out/` and `actions/` into jo's model. `character.py` is what any character needs;
  `make_zhou.py` is only what's Zhou's own (his colours, his frog buttons, his form).

## One-time setup (done on this PC, 2026-12-02)

1. **Blender 4.4**: it's installed at `C:\Program Files\Blender Foundation\Blender 4.4`.
2. **MPFB** (MakeHuman's Blender plugin): Blender > Edit > Preferences > Get Extensions, search
   "MPFB", Install. It's already installed in your user profile.
3. **MakeHuman's system asset pack**: CC0, 268 MB. It holds `proxy741`, the low-poly body. Get it from
   [MakeHuman's asset packs page](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html)
   (if mirror 1 doesn't resolve, mirror 2 works). Load it with MPFB's "Load pack from zip file" button
   (in its asset-library panel), or unzip it into
   `%APPDATA%\Blender Foundation\Blender\4.4\extensions\.user\blender_org\mpfb\data`. It's already
   unpacked there.

## The rules: what the Saturn needs from a body

The Saturn draws with VDP1. It draws quads, not triangles. It has no depth buffer: jo sorts
polygons by depth, farthest first, one depth for each polygon. It also has no FPU, and every point
of a posed body is transformed by the slave CPU on every frame. Each rule below comes from that.
`export.py` checks the rules marked **(checked)** and refuses to export if one is broken.

| Rule | Why | How in Blender |
|---|---|---|
| **Quads only** (checked) | A triangle squeezes jo's texture and a 5-sided polygon (n-gon) can't be drawn at all. | Edit Mode, Select > Select All by Trait > Faces by Sides (4, "Not Equal To") shows the offenders. Triangles to quads: Face > Tris to Quads. |
| **Flat quads** | VDP1 draws a twisted quad as a bow tie; `jo_model.py` cuts each one over 0.15 into two triangles (a warning each). `mh_body.py` flattens small twists. | Don't drag one corner of a quad far off its plane; add an edge loop instead. |
| **About 900 polygons at most** (checked) | CPU: Zhou at 757 polygons (777 points) takes 60–76 % of the frame at 30 fps in Mednafen (with his 25 bones). More points, more CPU. | The status bar shows Faces (Overlays > Statistics). |
| **Symmetric** | One side's mistakes don't show on the other, and the left and right hands curl the same way. | Edit Mode header: the butterfly icon, X mirror on. |
| **Edge loops at every joint** | jo bends the skin at a joint by the points near it. The rings at the shoulder, elbow, wrist, knuckles, hip, knee, ankle and neck are what bends. | Don't dissolve those rings. Add one beside a joint (Ctrl+R) for a smoother bend. |
| **A colour edge lies on an edge loop** | A colour is a polygon's: painted across polygons, an edge comes out as squares. | Ctrl+R (Loop Cut) where you want a hem or a cuff, then colour the faces on each side. |
| **Material names from the list** (checked) | `make_zhou.py` gives each name its colour, light and sort. | See "Colours". |
| **No textures** | jo lights a textured polygon from both sides and only brighter: it glows with the lamp behind it. | Colours only: one material for each colour. |
| **No polygon laid on another, nothing hidden inside** | With no depth buffer, two polygons at the same depth flicker, and one inside a volume can show through. Clothes are the body's own polygons, not a second mesh over it. | Delete what's under a garment; colour the body's faces instead. |
| **Faces point outward** (checked) | jo draws a polygon's front only. Inside out, you see through him. | Overlays > Face Orientation: blue is out, red is in. Mesh > Normals > Recalculate Outside. |
| **No holes** (checked) | A missing face is a hole you see through (no back to the body behind it). | Select > Select All by Trait > Non Manifold shows open edges; F fills a hole. |
| **Every point weighted to a bone** (checked) | jo moves a point by one bone. | Weight Paint mode, or Object Data > Vertex Groups. |
| **Don't rename bones or delete the rig** | `export.py` maps MakeHuman's bone names to his (`OURS`). | Edit the body, not `zhou_rig`. |

**The game's scale:** `export.py` scales him so his crown is at `CROWN` (79.4 game units). The form
is written for that height. Making him taller in Blender doesn't make him taller in the game;
`CROWN` does.

## Colours

His materials, and the names `export.py` accepts: `jacket`, `collar`, `cuff`, `pants`, `shoes`,
`skin`, `hair`, `brow`, `eye`, `lip`. The real colour comes from `COLOURS` in `make_zhou.py`, not
from Blender: the Blender colour is only so you can see what's what (Viewport Shading > Solid >
Color: Material).

- **To recolour a region:** Edit Mode, face select (3), select the faces, Material Properties, pick
  the slot, **Assign**.
- **A new colour:** add a material in Blender, add its name to `KNOWN` in `export.py`, and add it
  with its colour to `COLOURS` in `make_zhou.py`. Two extra sets in `make_zhou.py`:
  - `UNLIT`: not lit by jo, so it stays dark. For eyes and black hair: jo's light adds the same
    amount to each channel, so a dark colour goes grey.
  - `MARKS`: the face's marks, which get points of their own so the face's shading doesn't darken
    them.

Colours are about half bright on purpose: jo adds -16 to +15 to each 5-bit channel with its light,
so half bright can go both darker and lighter.

## Editing Zhou, step by step

1. **Open** `tools/zhou_mh/zhou.blend` in Blender (no plugin needed just to edit).
2. **Select `zhou_body`**, Tab into Edit Mode, X mirror on.
3. **Edit in the A-pose** he's stored in. Don't pose him: `export.py` poses him itself.
   - **Shape:** move points (G), scale rings (S), proportional editing (O) for soft changes.
   - **Detail:** Ctrl+R adds an edge loop, Alt+click selects a loop.
   - **Mirror your cuts:** X mirror moves points on both sides, but a loop cut (Ctrl+R) is made on
     one side only. Make the same cut on the other side, or the two sides bend differently
     (`make_zhou.py` warns: `his sides differ`).
   - **Check a new ring's weights.** A loop cut's points blend the weights of the rings either side
     of them. Near a joint that can put them on the wrong bone: the cuff's ring here went with the
     hand until it was given to the forearm. `export.py` prints how many points each bone has: a
     count that jumps after a cut shows where the new ring went. Fix it in Weight Paint mode
     (select the bone in the rig first), or with Object Data > Vertex Groups > Assign.
   - **Points made any other way** (extrude, a new face) have no weights at all: `export.py` refuses
     them until they're painted.
4. **Colour** faces with the materials (above).
5. **Save** (Ctrl+S).
6. **Export**, from the project folder (`Projects/circuit-breaker`):
   ```powershell
   & "C:\Program Files\Blender Foundation\Blender 4.4\blender.exe" -b tools\zhou_mh\zhou.blend --python tools\zhou_mh\export.py -- tools\zhou_mh\out
   ```
   It prints `EXPORTED ... points, ... polygons`, or `PROBLEMS` with what to fix.
7. **Build his model** (his form, cloth and shading, then jo's converter):
   ```powershell
   python tools\make_zhou.py
   ```
   It prints the feet check (`0 problems`), then jo's converter's line (`ZHOU.JOM: ... polygons (0
   triangles)`). Every `warning: polygon N ... twisted` is a quad to flatten.
   To try an edit without touching the real `out/`, export somewhere else and point the build at it
   with `$env:ZHOU_MH_OUT = "C:\temp\zhou_out"` (then `python tools\make_zhou.py --no-convert` only
   writes `tools/zhou/`, not the game's model).
8. **Look at him on the PC**, posed as jo poses him:
   ```powershell
   python tools\zhou_view.py zhou.png --times 0,1.5,3 --yaw 200 --light 0.3,-0.5,-0.8
   ```
   `--upper`, `--head` and `--hand r` zoom in.
9. **Check the sort** (no depth buffer: is anything drawn in the wrong order, or are there holes?):
   ```powershell
   python ..\..\Compiler\COMMON\jo_model.py --check-sort cd\ZHOU.JOM
   ```
10. **Build the game and see him on the Saturn** (Mednafen's timings are the closest to the console):
    ```powershell
    cmd /c "scripts\compile.bat"
    ```
    Then Pause > Jump to > Xuefeng, or film him: `tests\e2e\run_e2e.ps1 -Steps kept_close.steps`. The
    debug line shows `fps` (30 every second) and `cpu` (keep under ~80 %).

    **Watching him there:** you start 160 units in front of him (`KEPT_START`, `src/game/kept.h`)
    and can walk right up to him, round him and through him (nothing stops you: you don't touch him). He plays at half speed (`ZHOU_SLOW_SHIFT 1` in
    `src/kept_draw.c`; 0 is his real speed). The light comes from behind you, wherever you
    stand, so you see what he's doing; **X** switches to his own light (high and behind him,
    the mood) and back. Films: `kept_view.steps` (both lights), `kept_whole.steps` (his whole
    form, every 7.5 s).

## Changing his shape with MakeHuman's sliders

`SLIDERS` in `make_blend.py`: gender, age, muscle, weight, height, proportions, race (each 0 to 1).
Change them and run:

```powershell
& "C:\Program Files\Blender Foundation\Blender 4.4\blender.exe" -b --python tools\zhou_mh\make_blend.py -- tools\zhou_mh\zhou.blend
```

**It overwrites `zhou.blend`:** do the sliders first, then hand edits. To try sliders interactively,
open a new Blender scene and use MPFB's sidebar (N, the MPFB tab: "New human" > "From scratch", then "Model"). When you like it,
copy the numbers into `SLIDERS`.

## Another character

Every MakeHuman body made on `proxy741` has the same 741 points and 730 quads. Only their places
differ. So the joint mapping, the weights rule, the colour rules and the checks all work for any
of them. For a new character:

1. Copy `tools/zhou_mh/` to a folder of its own and change `SLIDERS` (and `CROWN` in `export.py`
   for its height).
2. Run its `make_blend.py`, edit in Blender, export.

3. Copy `tools/make_zhou.py` to `tools/make_NAME.py` and keep only what's the new character's:
   - its colours (`COLOURS`, `UNLIT`, `MARKS`, `SORT_MIN`);
   - its body's folder in `character.setup(...)`;
   - anything laid over its body (Zhou's `frog_buttons`: drop it, or write its own);
   - its moves: a `build_form()` written in stances, or none (`form=None`) and only moves made in
     Blender (its own `actions/`);
   - its name in `build('NAME', ...)`: its model is `cd/NAME.JOM`.

Everything else (the model, the shading, the skeleton, the stances' words, the cloth, the keys, the
checks) comes from `tools/character.py`, the same for every character. Tried 2026-12-02: a woman
from the same sliders (gender 0), no form, no frog buttons, Zhou's two Blender moves: built,
converted, 751 polygons, `--check-sort` 0 of 96 views failing, 70 KB (his is 209 KB: most of a
model is its animations' keys). Still Zhou's by name: the scripts in `tools/zhou_mh/` (his
object names `zhou_rig`, `zhou_body`) and `tools/zhou_view.py` (it reads `tools/zhou/`): copy and
rename them for another character. The game loads a model with
`jo_3d_load_model` (see `src/kept_draw.c` for Zhou's).

## York's people: not from Blender

The six people in York (Jamie, Shaz, Kieran, Terry, Dunc and Zhou there) are not MakeHuman bodies:
there can be several on screen at 30 fps, so each is a light figure built in code
(`src/game/figure.c`, 170 faces and 194 points near, 83 faces far, plus hair styles).
- **Shape:** each person's build (`figure_builds`): height, shoulders, chest, waist, hips, arms,
  legs, jaw, chin, nose, brow, hair depth, a hair style (spikes, a ponytail or none) and which of
  the head's rows are hair.
- **Faces and clothes:** painted by `tools/make_folk.py` into `cd/YK_FOLK.BIN`, 19 pictures each, 4 bits a
  texel, as the Saturn's fighters were (shading in the paint, few polygons). The order of the 19:
  - the face's eight (four rows from the chin up, two halves each);
  - the two ears and the hair;
  - the jacket's front (low, middle, high) and back (middle, high);
  - the jeans (painted upside down: a leg's front face shows its picture turned round);
  - the eyes' row again, shut (the blink).
  It also writes `tools/folk_preview.png` to look at.
- **Their ways:** `src/game/boxman.c`. Each person has their own:
  - stance (`stances`);
  - way of standing about (`boxman_pose_idle`: Jamie a hand in his pocket, Shaz a hand on her hip,
    Kieran on his toes, Terry's cigarette, Dunc's arms folded, Zhou's hands behind his back);
  - head turned to whoever is near (`boxman_look_at`).

Change a face: edit its part of `paint_face` in `tools/make_folk.py`, run it, rebuild. Each picture
must keep to 14 colours (the script reduces them itself) and a width that is a multiple of 8.

How big a face looks depends on two things:
- **The head's front faces** (`head_rings` in `figure.c`): the face's picture covers the two front
  faces of each ring, corner to corner. They are broad, about 4/5 of the head across (the brow's
  92 of 112), so the face fills the front of the head, as VF's and Shenmue's do. The cheeks are
  the narrow turn to the sides, plain skin.
- **The features' size in the picture** (`EYE_DX`, `EYE_RX`, `MOUTH_HW` and the others at the top
  of `make_folk.py`): they fill it. The eyes are 8 texels wide of the 32, about a fifth of the
  head; the mouth is about a third. Drawn at a real face's share of the picture, they looked small
  in the middle of a big head.

The two go together: widen the front faces and the features spread with them.

## Animation

Two ways to make a move, both ending as one of jo's named animations in his model:

- **Written as stances** in `make_zhou.py` (`build_form`: where the feet stand, where the hands
  strike), solved by inverse kinematics, so the same move fits any body's proportions; his kata
  ("form") is made this way, and checked (no planted foot slides).
- **Animated in Blender**, on his rig, as an action (below). What you pose is what plays.

**The skeleton jo plays:** 25 bones (jo allows 32), from MakeHuman's game skeleton (53 bones). The
pelvis, the spine, the neck, the head, the arms, the legs and the feet map one to one; each
shoulder (MakeHuman's clavicle) is a bone of its own, so a raised arm can lift its shoulder; the
fingers are one bone a hand, the thumb stays with the hand. In the written moves the shoulders
shrug by themselves (`character.py`, `shrug`: 30 % of the arm's rise, 30 degrees at most); in
Blender, pose the clavicle yourself.

**Hands against the body** (written moves): a hand that strikes is a place in the world
(`F.at(forward, right, up)`, up from the floor). A hand held to the body (a fist chambered at the
hip, arms out for balance) is `F.held(forward, right, up)`, up from the **hips**: it goes where
the hips go, as he sinks into a stance, shifts his weight or turns. The chamber's sideways
distance comes from the body (`chamber_side`: the torso's half width there and half a fist), so it
fits another character. Between keys a hand goes round the torso, not through it (`clear_path`).
An elbow left to choose its way follows the chest at each key; a knee always bends forward
(`knee_ahead`). The build measures how far each hand (and the forearm by the wrist) goes into the
torso (`hand_depths`; `python tools/hand_check.py` lists it by the form's lines): a key pose with a
hand in the body stops the build; a moment between keys is told.

**Joints' limits:** the build also tells each joint turned past a trained body's range
(`JOINT_LIMITS` in `character.py`: swing and twist against the parent, a hinge bent the wrong way),
for the written form and for each Blender move. It's told, not yet stopping the build. Found on
the first run (2026-12-02), and checked: a knee bent backward for a tenth of a second landing the
jumping kick (fixed: `knee_ahead`, which takes the knee's forward from his hips, not from the
foot's way; no knee in the form bends backward now). Fixed on 2026-12-03:
- **The forearms:** the palm's way was all put in the forearm's turn, wound up to -540 degrees.
  `palm_twist` now keeps it within a real forearm's range (`FOREARM_TWIST`, 95 each way): the
  palm a little wrong rather than a twisted wrist.
- **The kicks:** they lifted the knee only. `F.kick(side, hips, rise)` puts the foot a straight
  leg's length from the **hip joint** (`hip_joint`), `rise` degrees above level, and the foot
  points its shin's way (`kick_pitch` in `make_zhou.py`). A foot in the air goes round the hip
  between keys (`swing_foot`), not in a straight line that folds the knee. The snap kick is held
  out a moment (seen, not a blur); the jumping kick swings its leg down before landing. In
  Mednafen (`tests/e2e/kept_kicks.steps`, read from its film with `tests/e2e/film_frames.py`):
  knee up, the leg straight out at hip height, back.

- **The thigh's limit** is 150 degrees of swing (was 135): a trained kick goes past the hips.

Still open (reported, not yet confirmed by eye): in the jumping kick an upper arm rolled ~180
(20.25 s); pivoting out of the drop stance a foot ~110 degrees off its shin (18.8 s, form line
273); an elbow at 151 (limit 150). Between keys a
hand still goes up to 2.5 units into the body (form lines 256 and 274).

### Animating in Blender

1. **Once:** make the action `_rest`, his rest pose keyed on every bone (the arms down: the pose
   the body is exported in):
   ```powershell
   & "C:\Program Files\Blender Foundation\Blender 4.4\blender.exe" -b tools\zhou_mh\zhou.blend --python tools\zhou_mh\actions.py -- --rest
   ```
2. **Open `zhou.blend`,** select `zhou_rig`, Pose Mode (Ctrl+Tab). Open the Action Editor (Dope
   Sheet > Action Editor). Pick `_rest`, then press the duplicate button next to its name and
   rename the copy to the move's name (`punch`, `bow`...). That name is the animation's in the
   game. **Press the shield icon** (Fake User) beside the name: Blender drops an action that
   nothing uses when it saves, and a move you've switched away from would be lost (found when
   this route was tried by script, 2026-12-02).
3. **Pose and key:** move the frame, rotate bones (R; R twice turns freely), and key them (I >
   Rotation, or Location & Rotation for the pelvis: moving it moves the whole body). Key the
   first and the last frame too.
4. **To loop it** in the game: in the Action Editor's sidebar (N), Action tab, Custom Properties:
   add `jo_loop` = 1. Make the last frame the same pose as the first.
5. **Save,** then write the actions out and build:
   ```powershell
   & "C:\Program Files\Blender Foundation\Blender 4.4\blender.exe" -b tools\zhou_mh\zhou.blend --python tools\zhou_mh\actions.py -- tools\zhou_mh\actions
   python tools\make_zhou.py
   ```
   `actions.py` prints each action it wrote (`ACTIONS: punch (21 keys, 1.00 s)`), and
   `make_zhou.py` each it added (`from Blender: "punch", 21 keys`). Actions whose names start with
   `_` are left out.
6. **Look at it:** `python tools\zhou_view.py punch.png --anim punch --times 0,0.5,1 --yaw 200`.
7. **See it in the game:** set `ZHOU_ANIMATION = punch` in the makefile, build, and go to Backup
   RAM (Pause > Jump to > Xuefeng). Set it back to `form` after.

Steps 2 to 5 were tried by script (a copy of `_rest`, the head keyed, written out, built:
`nod`); the clicks themselves (menus, buttons) are from Blender 4.4's manual, not tried by hand.
`make_zhou.py` checks a Blender move as jo will play it: each bone half way between two keys, and
a looping move's last key into its first (`check_turns`).

What reaches the game: his 25 bones (the pelvis, spine_01, spine_03, neck_01, head, and each
side's clavicle, upperarm, lowerarm, hand, middle_01 for all the fingers, thigh, calf, foot), sampled
20 times a second (jo interpolates
between keys). Blender's own interpolation between your keys is kept (it's sampled). Not
reaching it: MakeHuman's other bones (spine_02, each finger's own joints, the thumb, the ball of
the foot), shape keys, and anything on another object. `tools/zhou_mh/example_action.py` makes the
example move `raise` (both arms round the head) by script, step by step as you'd do by hand.

**Still missing for fighting:** a move set (guard, steps, strikes, getting hit), playing one move
into another (`jo_3d_pose_blend` is jo's), and where a fist or a foot is in the world for a hit.

## When something goes wrong

| What you see | What it is |
|---|---|
| `export.py`: `polygon N has 3 corners` | A triangle: make it a quad (Tris to Quads, or a loop cut). |
| `export.py`: `material "Material.001"` | A face with a material that isn't one of his: assign one of the list. |
| `export.py`: `point N has no weight` | A new point with no bone: weight-paint it. |
| `export.py`: `edge a-b is open` | A hole: a face deleted, or a cut that didn't close. Fill it (F). |
| `export.py`: `edge a-b: two faces ... turned the same way` | One face inside out: Recalculate Outside. |
| `make_zhou.py`: `warning: arm_r has 27 points, arm_l 21` | One side edited and not the other (fine if meant), or a ring's weights on the wrong bone. |
| He's see-through, or you see the inside of his back | Faces pointing inward: Recalculate Outside. |
| Something flickers in front of or behind its neighbour | Two polygons at about the same depth: one laid on another. |
| `jo_model.py`: `twisted ... cut in 2 triangles` | A quad not flat: flatten it (Scale 0 along its normal) or split it with a loop. |
| A colour's edge is jagged | It isn't on an edge loop: add one where the edge should be. |
| A joint folds badly | No ring of points near the joint, or its points on the wrong bone: check its weights. |
| `fps` under 30 on the debug line | Too many polygons, or points: count them; Mednafen's `cpu` says how close it is. |
