# jo-engine upstream: what we sent

Three drafts for `johannes-fetz/joengine`, from docs/BACKLOG.md "Stabilise graphics" (U-3, U-5,
U-6). **Posted 2026-11-15** with the user's go-ahead: U-6 as [johannes-fetz/joengine#110](https://github.com/johannes-fetz/joengine/issues/110), U-5 as [a comment on #107](https://github.com/johannes-fetz/joengine/issues/107#issuecomment-6892310486) (its "the issue we're opening" became "#110"), U-3 as [johannes-fetz/joengine#111](https://github.com/johannes-fetz/joengine/issues/111). Follow the replies there; the texts below are as sent.

**Replies (2026-11-15, the author):**
- **#110, closed: we were wrong.** Measured field by field (VDP1 drawing the frame number, NBG0
  scrolled by it, a Mednafen recording read back): in the 1.2 / 0.5 phase VDP1 shows every image
  for exactly one field, and `jo_core_get_late_frame_count()` matches the repeated fields. Our
  proposed fix would have reported 300 late frames where the screen showed 600 images. The
  judder was VDP2: 299 repeats and 299 skips. The counters stay, now documented.
- **#111, closed, fixed in `5b1dbac`** ("VDP2: the scroll and the rotation planes of a frame shown
  with its VDP1 image (issues #110, #111)"), option 1: scroll registers and rotation parameters
  set in `jo_core_run()` callbacks are kept with the frame's number and applied when VDP1 shows
  its image; before `jo_core_run()` or in a VBLANK callback, at the next VBLANK as before. Zoom
  stays at the next VBLANK. Not covered: tables a program writes to VRAM itself (our fog's
  per-line tables).
- **#107:** no reply to our comment yet.
- **Taken in (2026-11-15):** upstream `47720e7` merged into the fork; the game's planes now use
  this frame's camera and its late count is jo's again (BACKLOG SG-3, SG-4).

Checked before writing (2026-11-15): no open or closed issue on the late count, the frame tags or
the background planes' timing (`gh search issues` for "late frame", "jo_core_get_fps", "frame tag",
"background_3d_plane", "manual change"). #107 is closed: its fix (`d5e1abc`) is merged, and
the author asked for exactly the test U-5 reports.

Tested on: jo-engine `master` at `caf0656` (v2026.3), in Mednafen 1.29.0 (the version jo's own
tests use), on the PC. **Not on a Saturn.**

| # | Kind | Title | Order to send |
|---|---|---|---|
| U-6 | New issue | `jo_core_get_fps()` and the late count miss a frame of 1 to 2 fields | First: a bug, a small fix, a repro |
| U-5 | Comment on #107 | The test you asked for: `JO_FRAMERATE_DYNAMIC` on our busiest views | Any time: a reply |
| U-3 | New issue | The VDP2 planes and the VDP1 frame they belong to | Last: a design question |

---

## U-12: new issue (draft, not posted)

**Drafted 2026-11-29.** A gap, not a bug: a public way to know a frame's picture is on the screen.
Checked first: no public call in `jo/core.h` or `jo/vdp2.h` (only `__jo_vdp2_applied_frame_tag()`,
internal, "the test ROM"); search open issues for "tv_on", "first frame" before posting. Measured
in Mednafen (our film runner, every frame recorded), not on a Saturn. **Waiting on the user's
go-ahead to post.** Our workaround: main.c, `screen_on`.

> **A way to turn the display on with the first frame's picture**
>
> Thank you for #111: the VDP2 state now lands with the VDP1 picture of its frame, which fixed a
> whole family of one-frame glitches for us.
>
> One case it leaves for the program: turning the display on after loading. We load with the
> display off and called `jo_core_tv_on()` at the end of the loading, before `jo_core_run()`'s
> first frame. Since #111, a rotating plane's parameters (and `jo_printf` text) set by the first
> frame are applied only when VDP1 shows that frame, so for a field or so the plane showed with its
> default parameters, and no text. Turning the display on from a frame callback after N frames
> isn't reliable either: 2 frames hid it in one Mednafen build and not in another, as it depends on
> how late those first frames are.
>
> What works for us: in a frame callback, keep `__jo_vdp1_frame_tag()` of the first frame, and turn
> the display on once `__jo_vdp2_applied_frame_tag()` has reached it (compared by the sign of the
> difference, as jo does), with a cap of 30 frames. Recorded frame by frame, the first frame shown
> is then the program's first frame, text included.
>
> Both are internal, so we wondered whether a public form would be welcome, for example
> `jo_core_tv_on()` waiting for the next frame's picture when called from `jo_core_run()`, or a
> `jo_core_is_frame_displayed(tag)`. Or something else, if you'd see it otherwise. We'd be glad to
> write it as a pull request, tested in Mednafen and in the test ROM.
>
> Thanks again for the engine!

## U-11: comment on #116 (draft, not posted)

**Drafted 2026-11-28**, after merging jo's `jo_core_set_framerate()` (commit 93eb55f). A thank-you
with what we measured, in jo's terms. Measured in Mednafen (our film runner), not on a Saturn.
**Waiting on the user's go-ahead to post.**

> Thank you for `jo_core_set_framerate()`, and so quickly. We merged it and switch once a frame from
> where the player is: 60 in the scenes that hold it, 30 in the heaviest 3D area.
>
> On our benchmark (12 fixed views of that area, measured in Mednafen): at 60, three views had 18,
> 19 and 27 late frames; at 30, every view 0 late, the slowest frame at 61% of the 2-field budget.
> Our game logic already stepped once per field that went by, so at 30 it takes two steps a frame.
> We make the first change to 2 on a screen that's already black, for the field you describe.
>
> Thanks again!

## U-10: comment on #115 (draft, not posted)

**Drafted 2026-11-28** (the user: "Mention in a comment to the issue that we cannot go to 30fps for
this particular section in the game. The issue can be closed from our point of view and used for
reference in future"). In jo's terms: no places or lore of the game. Measured in Mednafen with our
own frame timer, on the PC, not on a Saturn. **Waiting on the user's go-ahead to post.**

> Thank you for trying the discs along the line, and for the suggestions.
>
> On the layer mode: we can't go to 30 fps in this part of our game. It holds 60 and has to stay
> there, so for this scene the VDP2 path is the one we can use. `jo_core_set_framerate()` from #116
> lets the rest of the game run at 30 while this part stays at 60: thank you for it.
>
> Since then we tried the bar in our program's own code (not a change to jo), with two long lamps
> in view, measured in Mednafen against one soft disc per lamp on the same shots (80% of a frame,
> peak 91%; and 47%, peak 87%):
>
> - cells computed from the dithered table in RAM, sent to the VRAM with one DMA per frame, on the
>   master CPU: 96%, peak 111% (54 cells), and 52%, peak 92% (43 cells), one run each. Our halo was
>   narrower than the disc's, so this is the cost of a thin one.
> - the same work as a job on the slave CPU: worse, 98-99%, peaks 107-111%. The master waited 3,000
>   to 5,600 ticks for the slave, and the frame stayed at 98-99% even with the lamp nearly off the
>   screen. We haven't found why. CPU writes to the VRAM or RAM plus one DMA made no difference
>   there.
> - then, in the spirit of your shared cell: cells made once at load, one for each of 32 directions
>   and 41 distances to the line (42 KB), and each frame only the map's names written: 85% of a
>   frame, peak 92%, against the disc's 80%, peak 91%, on the steady shot. The halo's width is
>   fixed in pixels that way, which suits our scene.
>
> So that's what we use now, in our program, at 60 fps. From our side the issue can be closed; the
> numbers are here in case they help later. If you'd like that bar in jo one day as an opt-in (its
> cells only allocated when a bar exists), I'd be glad to prepare a PR.
>
> Thanks again for looking into it so thoroughly.

## U-9: new issue (sent)

**Posted 2026-11-27** with the user's go-ahead ("Post it") as [johannes-fetz/joengine#116](https://github.com/johannes-fetz/joengine/issues/116), the text as below. Waiting on the author.

**Drafted 2026-11-27** (the user: "How about changing the framerate between 60, 30 during gameplay.
Check with advisor that this isnt already possible, then draft a issue if required"). A design
question: an issue, not a PR.

Checked first:
- **No call changes the rate** in `upstream/master` `aa6f291`: `JO_FRAMERATE` is a compile-time constant
  in each place it's read: the end-of-frame wait (`core.c`, `target = last + JO_FRAMERATE`), the late
  count (same), the frame buffer change mode and its pace (`vdp1_command_pipeline.c`,
  `JO_VDP1_MANUAL_CHANGE`, `JO_VDP1_PACED`), the transparency layer (`transparency.c`, `#if ... JO_FRAMERATE > 1`),
  the weapons' timers (`weapon.c`). `api_index.md` has nothing to set it. Under `JO_FRAMERATE_DYNAMIC` the
  change mode is already a run-time choice (`JO_VDP1_MANUAL_CHANGE` is `!JO_VDP1_INTERLACE`, the screen's flag).
- **Route A, `JO_FRAMERATE_DYNAMIC`:** runs as fast as frames allow (60 where they fit), the layer works, and
  a program could hold 30 by waiting a field itself (read in `core.c`, not filmed). Measured today (below):
  it still costs VDP1 time at 60, as for #107 (U-5).
- **Route B, `JO_FRAMERATE = 1` and the program waiting a second field itself:** jo's 1-cycle mode draws the
  last table again at each field (`jo_vdp1_redraw_last_frame()`: "1 cycle mode: at each field already"), so
  the picture repeats whole (read, not filmed). The CPUs get 2 fields; VDP1 doesn't (it draws each field),
  no layer, and `jo_core_get_late_frame_count()` counts each such frame late (it compares with the constant).
- **Measured on our fork** (`71f8314`, jo v2026.6; its `core.c` and `vdp1_command_pipeline.c` differ from
  `aa6f291` by the watchdog and one counter in `__jo_vdp1_end_frame()`, not the frame timing), Mednafen,
  `bench.steps` twice, `JO_FRAMERATE_DYNAMIC` 0 then 1, nothing else changed.
- **No issue on it** (`gh issue list --search` framerate, "frame rate", JO_FRAMERATE, "30 fps": #107, #110, #30
  only).

For the user, not the issue: the game steps once a frame, so a scene at 30 needs its movement scaled
by time (or stepped twice) and adds a field of input latency, and jo's late counter and our readout
would count every frame late unless jo learns the rate.

**Title:** A frame rate a program can change while it runs (60 in some scenes, 30 in others)?

Hello, a feature question, with what we measured, in case it's useful.

**What we'd like.** Most of our game holds 60 fps with `JO_FRAMERATE = 1`, where the VDP1 erases its own frame buffer and has the whole field to draw. A few scenes would be better at a steady 30: one with a heavy view, where the VDP1 and the CPUs would get two fields, or one that wants the transparency layer, which needs the manual change of the frame buffers. Today `JO_FRAMERATE` is chosen once, in the makefile.

**What we checked** (`master` `aa6f291`). `JO_FRAMERATE` is a constant in the end-of-frame wait and the late count (`core.c`), in the frame buffer change mode and its pace (`JO_VDP1_MANUAL_CHANGE`, `JO_VDP1_PACED`), in the transparency layer (`#if`), and in the weapons' timers. With `JO_FRAMERATE_DYNAMIC` the change mode is already chosen at run time (`!JO_VDP1_INTERLACE`), which made us think part of this may be close.

**What works today, as far as we can tell:**
1. **`JO_FRAMERATE = 1`, the program waiting a second field itself.** The 1-cycle mode draws the last table again at each field, so the picture repeats whole and the CPUs get two fields. But the VDP1 still has one field for each image, there's no transparency layer, and `jo_core_get_late_frame_count()` counts every frame late. (Read in the code, not tested.)
2. **`JO_FRAMERATE_DYNAMIC = 1`.** The layer works and a program can hold 30 itself, with two fields for the VDP1. But at 60 it costs VDP1 time, as in our comment on #107: the drawing starts after the VBLANK erase.

Our benchmark (12 fixed views, no input, 192 frames each; Mednafen, not a Saturn; jo v2026.6), changing only `JO_FRAMERATE_DYNAMIC`:

| View | `JO_FRAMERATE = 1`: late | slowest frame, master CPU | `JO_FRAMERATE_DYNAMIC = 1`: late | slowest frame, master CPU |
|---|---|---|---|---|
| 1 | 0 | 108% | 0 | 103% |
| 2 | 14 | 154% | 7 | 112% |
| 3 | 20 | 143% | 9 | 112% |
| 4 | 0 | 87% | 0 | 87% |
| 5 | 0 | 108% | 0 | 103% |
| 6 | 0 | 84% | 0 | 84% |
| 7 | 26 (and 5 frames the VDP1 didn't finish) | 211% | **192** | 119% |
| 8 | 0 | 81% | 0 | 82% |
| 9 | 0 | 91% | **192** | 96% |
| 10 | 0 | 94% | 7 | 100% |
| 11 | 0 | 68% | 0 | 68% |
| 12 | 0 | 97% | 0 | 97% |

"Late" is jo's count of repeated fields. In view 9 the CPU is under a field, but with the dynamic mode every frame is late: that one runs at 30 instead of 60, from the VDP1. (Views 2 and 3 are limited by the CPU, and do a little better in the dynamic mode.) So for us the dynamic mode would cost the 60 fps scenes their margin.

**The question.** Would a call to change the rate while the program runs fit jo, something like `jo_core_set_framerate(1 or 2)`: the 1-cycle mode at 1, the paced manual change at 2, switched at a VBLANK? The parts we can see: switching FBCR with the VDP1 idle (and the VBLANK erase's measure), the pace, the late count against the current rate, the transparency layer compiled in when it's used (and refusing at 1), and the weapons' timers. You know the timing far better than we do, so we only offer the numbers and the need. If you think it's worth it, we'd be glad to test a change in our game, or write it in the way you'd prefer.

Thanks again for jo, for the VBLANK erase (#107) and the planes' timing (#111).

🤖 Generated with [Claude Code](https://claude.com/claude-code)

---

## U-8: new issue (sent)

**Posted 2026-11-27** with the user's go-ahead ("Post it") as [johannes-fetz/joengine#115](https://github.com/johannes-fetz/joengine/issues/115), its lines joined into paragraphs. The picture (`docs/images/upstream_glow_turn.png`) and its caption weren't in the post: GitHub takes an image only dragged in by hand, so the user adds them by editing the issue. **Picture added by the user** (2026-11-27; its caption not). Waiting on the author.

**Drafted 2026-11-27** (the user: "double check that jo glow is being used correctly and to its fullest
to accommodate rotation we need. Then draft the issue for me to review"). A design question with a
measured prototype, so an issue offering the branch, not a PR unasked (CLAUDE.md).

Checked first, on `upstream/master` `aa6f291` (v2026.6-8):
- **No way to turn a glow in jo today.** `JO_3D_GLOW_RECT` and `FRAME` are VDP2 cells, placed on the
  8 pixel grid, square to the screen (`glow.h`: "facing the camera"). Their size is `width` and
  `height` times the projection at the glow's depth (`glow.c`, `half_w` / `half_h`), so a lamp seen
  end-on isn't shortened either. The layer mode (`JO_3D_GLOW_LAYER`) draws a rectangle as a sprite
  with corners `cx ± hx, cy ± hy`: square to the screen too. The transparency layer needs
  `JO_FRAMERATE > 1` or `JO_FRAMERATE_DYNAMIC` (`transparency.h`, `transparency.c`). The game is on
  `JO_FRAMERATE = 1`: dynamic was measured for #107 (U-5) at ~1.8 ms more VDP1 a frame, which took the
  busiest views from 60 to 30 fps. **Not tried:** the layer under dynamic with the prototype's turned
  quad (stock jo's rectangle is square there too, so only that quad would turn).
- **The game uses the API as documented** (`level.c`, `level_cd_room_glows`): `jo_3d_glows_enable()`
  once at a load (its cells built off-frame), `jo_3d_glow_add()` once per lamp, `set_shape(DISC)`,
  intensity per frame (flicker, a fade near the camera), sizes shrunk by the world matrix's scale (jo
  takes them in the matrix's units), `jo_3d_glows_draw()` after the camera, `enable(false)` when the
  rotation plane is needed again. Things considered and not useful for a turn: a RECT sized each frame
  to the lamp's box on the screen (still square: light where the lamp isn't), anchoring
  (`set_anchor`: places, doesn't turn), FRAME (a square outline), STAR (rays).
- **Several discs along the lamp**: tried (3 a tube, 4 smaller): where they meet, jo adds light only in
  each disc's middle half (`jo_glow_core_box`, by design: "there the brighter glow is drawn over the
  other one"), so an 8 pixel edge shows through the halo; small ones read as beads. Mentioned in the
  issue as why the workaround doesn't hold, not as a bug.
- **jo's own use** (`Samples/demo - first person shooter`, `doors.c`): round lamps (STAR) with
  `jo_3d_glows_set_occlusion()`, `set_clip()` and `set_rays()`; no long lamp, no shape that turns.
  `Documentation/api_index.md` lists nothing more than the header. Occlusion and clip don't bear on a
  turn (our room needs neither).
- **The measurements ran on our fork's jo, whose `glow.c` and `glow.h` are the same as `aa6f291`'s**
  (`git diff upstream/master` on them: empty; the fork is at `71f8314`), with the worktree's two files
  copied in for the bar.
- **No issue or PR on glows** (`gh issue list` / `gh pr list --search glow`, all states: only #111,
  on the planes' timing).

Before sending, the user to choose: **pictures** (the issue reads better with two: a RECT on a slant,
and the prototype's bar; crop them to the lamp, no game text: GitHub needs them dragged in by
hand). **Made 2026-11-27:** `docs/images/upstream_glow_turn.png`, one picture, three builds of the
same `cd_glow.steps` frames with the readout off (`SHOW_DEBUG_TEXT false`): RECT (a temporary
`set_shape(RECT, tube length, tube width)` and the bar's light width), the DISC as the game has it,
the bar; straight up and turned, cropped to the ceiling (no wall letters or panel), and **whether to offer the branch** (`glow-bar` in `../joengine-glow-bar`: it would be
committed and pushed to `alfanhui/joengine` first, without the ends' split that gained nothing).

**Title:** Glows: a long lamp seen on a slant (a rectangle glow that turns with it)?

Hello, and thank you for the glows: an added halo with no edge is exactly what our lamps needed, at
no VDP1 cost. This is a question about a gap, with a prototype and its measurements, in case it's
useful.

**What we saw.** A long lamp (a fluorescent tube on a ceiling) with `JO_3D_GLOW_RECT`: seen straight
on, the rectangle fits it. Looking up at it, or turned, the tube crosses the screen on a slant but the
rectangle stays square to the screen, so the tube runs diagonally across its glow, with light where
there's no lamp. The header says it ("facing the camera"; the cells are on an 8 pixel grid), so it's
the design, not a bug. The layer mode draws a rectangle square to the screen too, and needs
`JO_FRAMERATE > 1` or `JO_FRAMERATE_DYNAMIC`; our game is at `JO_FRAMERATE = 1`, as dynamic cost our
busiest views their 60 fps (the measurements in our comment on #107).

**What we do meanwhile.** One soft disc (`JO_3D_GLOW_DISC`) at each tube's middle: the same at any
angle, but round rather than along the tube. A row of discs along the tube left an 8 pixel edge where
they meet, and small ones read as beads. The header says that where 2 glows overlap "their light is
added"; in `glow.c` it's added only in each disc's middle half (`jo_glow_core_box()`: "there the
brighter glow is drawn over the other one"), so the edge is where one disc's faint ring meets the
other.

**A prototype.** We tried a shape `JO_3D_GLOW_BAR`, `jo_3d_glow_set_bar(id, half_axis, width)`: the
glow's position is the lamp's middle, `half_axis` the vector to one end (world). Each frame, its two
ends are projected (an end behind the camera is moved to the near plane) and the CPU writes the cells
near the line between them, row by row, from a pool of cells per frame in bank B0 (the glow turns,
so its cells can't be computed once like the discs). The light of each 4 pixels is the distance to the
line (and beyond the ends, to the end), read from a table already dithered (4 rows x 65 steps, 520
bytes, built at `jo_3d_glows_enable()`). It works: the halo follows the tube on the slant.

[picture: `docs/images/upstream_glow_turn.png`, to drag in here]

*Left to right: `JO_3D_GLOW_RECT`, one `JO_3D_GLOW_DISC` (the baseline: what we use), the prototype bar; top: looking straight up at the tube, bottom: looking up and turned. The same frame of the same test in three builds, cropped to the lamp, the light width the same for the rectangle and the bar.*

**What it costs**, in Mednafen (not on a Saturn), on jo `aa6f291`'s `glow.c` with the bar added, looking up at one tube (54 to 84 of its cells a frame, counted on the first version). The first two columns are the **whole program's** master CPU per field (FRC), not the glow's. The baseline is the same view with one disc: 84%, which is the rest of our frame there: about 85 polygons (336 vertices) through jo's 3D, the program's own work for the frame (its logic, culling, input, sound), and the disc. The glow's own cost is the difference from the baseline:

| | Whole program, average | Its slowest frame in a second | The glow's own cost (average, over the baseline) | Repeated fields (`jo_core_get_late_frame_count()`) |
|---|---|---|---|---|
| **Baseline:** one `JO_3D_GLOW_DISC` (what we use) | 84% | 95% | - | none |
| Bar, cells written with a flat level (no light computed) | 86% | 96% | ~2% | none |
| Bar, levels computed for each pixel (first version)* | 105-111% | 124-127% | ~21-27% | 17-19 more |
| Bar, light from the dithered table | 96-99% | 107-111% | ~12-15% | none |

\* that run also printed a debug line each frame, so it's a little high.

Between runs the figures move by about 3 points (4 on the slowest frame). So writing the cells is
cheap (~2% of a frame); computing their light is most of the rest: ~3,500-5,400 pixels each frame, about
45 instructions for each row of 8 pixels of a cell in the compiled loop (read from the assembly, not
profiled), every frame the bar moves on the screen, where a disc's cells are computed once. It holds 60 fps in our test, but with single frames over the field: too close for us to
use as it is.

**What it isn't yet:**
- **Memory.** The bars' cells are a pool in bank B0 for each frame in flight. To make room we added
  tiers to the fallback of `jo_3d_glows_enable()`, and on the lower ones a program with no bars loses
  some soft discs: it needs a better place, or an opt-in. In our program only the lowest tier fitted with
  the pool (96 cells a frame), and a wider halo that needed more was dropped.
- **The layer mode.** A turned quad is written for it (the rectangle's texture on the bar's 4 corners),
  compiled but never run: we haven't tried the layer (our game is at `JO_FRAMERATE = 1`).
- **Code:** about 4.6 KB (the first version).

**The question.** Would you want turned glows in jo, and in which form? This way (cells written by the
CPU each frame), something cheaper (one sample per 8 pixels, or runs filled with one level, at some
cost to the look; or cells for a few angles built once), or a turned quad in the layer mode only? You know the
VDP2 side far better than we do. If any of it is useful, we'd be glad to clean up the branch and send it
as a pull request in your style, or test a design of yours in our game.

Thanks again for jo, and for the fix to #111.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

---

## U-7: new issue (sent)

**Posted 2026-11-18** with the user's go-ahead ("Issue first": CLAUDE.md's rule for a design question,
over sending a PR unasked) as [johannes-fetz/joengine#114](https://github.com/johannes-fetz/joengine/issues/114).
Checked first: no splash or logo code in `upstream/master` `5437a7f`'s `jo_engine/`, and no issue or PR
(`gh search issues` for splash, logo, boot logo, startup logo). The 16-colour claim was looked at before
sending: the sphere bands, so the text says so. Waiting on the author's choice of 1, 2, 3 or neither. **Reply (2026-11-18, the author):** thanks; still thinking whether a splash belongs in the engine, and in which form. Meanwhile, three "made with Jo Engine" intro videos (A, B, C: 4 s, 320 x 224, mono) in `Logos/made with Jo Engine video intro/`, each a `.CPK` for the video module (`jo_video_open_file()`, `jo_video_play()`) and an `.mp4` preview; `Samples/demo - video` plays one. So a game can show one at startup today, with no engine change.

**Title:** An optional "made with Jo Engine" splash screen at startup?

Hello, a feature question this time. We'd like to know whether you want it, and how, before offering anything.

**The idea.** An optional "made with Jo Engine" splash screen at startup: jo's own logo, shown for a moment when a program boots, before its first frame. A game could credit the engine without each one drawing the logo itself, and players would see what it's built on.

**What we checked.** jo has no splash screen today (`upstream/master` at `5437a7f`: no splash or logo code in `jo_engine/`), and we found no issue or pull request asking for one. The repository has your logos in `Logos/`: `logo-mark.png` is 240 x 160, which fits the 320 x 224 screen as it is.

**What it would cost a program that turns it on:**
- **Its image.** `logo-mark.png` has ~2900 colours (a shaded sphere, antialiased edges). At 16 colours (4 bits, 19.2 KB plus a 32-byte palette) the sphere's shading shows visible steps; at 256 (8 bits) it's 38.4 KB; at 16 bits a pixel, 77 KB. Which is worth it is a question of how you want the logo to look.
- **VDP1 memory while it shows.** The same size as the image, freed before the program's own sprites are loaded.
- **Time.** About 2 seconds of boot, skippable with START.

**Where it would run.** It has to come before the program loads anything, so either inside `jo_core_init()` (a short loop of its own: fade in, hold, fade out, using `jo_set_screen_color_filter_a()`), or as a call the program makes itself right after `jo_core_init()`.

**Three ways we could see:**
1. **A makefile option, off by default** (`JO_COMPILE_WITH_SPLASH_SCREEN = 1`): `jo_core_init()` shows it. Nothing changes for existing programs, and a program that doesn't turn it on doesn't carry the image.
2. **A public call**, `jo_core_show_splash_screen()`, with the image compiled only when it's used. The program decides when, for example after its own publisher logo.
3. **On by default with an option to turn it off.** Every jo program would show it, which is a bigger decision and yours to make.

We'd be glad to write 1 or 2 as a pull request, tested in Mednafen and in the test ROM, with the image made from `Logos/logo-mark.png` by a script in `Compiler/COMMON` so it can be made again if the logo changes. Or neither, if you'd rather jo stayed out of what a program shows at boot. If you'd want a different look (the wide logo, a background colour, a sound), tell us and we'll follow it.

Thanks again for jo, for setting us straight on #110, and for the fix to #111.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

## U-6: new issue

**Title:** `jo_core_get_fps()` and `jo_core_get_late_frame_count()` don't see a frame of 1 to 2 fields

Hello, and thank you for the VBLANK erase, #107.

**What we saw.** In our 3D game, it judders as if at 30 fps, while
`jo_core_get_fps()` says 60 and `jo_core_get_late_frame_count()` doesn't move. Our own counter,
which compared the frame's time with a field rounded to the nearest, missed it too.

**Why, as we read `__jo_core_synch()`.** It waits until `__jo_core_last_synch_vblank + JO_FRAMERATE`.
A frame whose callbacks end at 1.2 fields finds that VBLANK already past, so it doesn't wait. The
next frame starts mid-field, ends at 1.7, and waits only to the VBLANK at 2.0. Two frames in two
fields: `fps` counts 60, and the late test (`vblank_count - last_synch_vblank > JO_FRAMERATE`) sees
a difference of 1 both times. But both frames end in the same field and none in the field before,
so a picture is shown twice: the motion is at 30.

**Reproduced** (jo `master` `caf0656`, Mednafen 1.29.0; 3D module off, otherwise the default makefile).
A VBLANK callback counts the fields in which no frame ended:

```c
#include <jo/jo.h>

#define FIELD_FRC 13982 /* FRC counts in a field (CKS 1/32, NTSC) */
#define PHASE_FRAMES 600

static volatile unsigned int frames_ended = 0, repeats = 0, fields = 0;
static unsigned int frames_seen_at_vblank = 0, frame = 0;
static unsigned int phase_fields_start, phase_repeats_start, phase_late_start;

/* A field in which no frame ended: the picture before is shown again */
static void count_fields(void)
{
    ++fields;
    if (frames_ended == frames_seen_at_vblank)
        ++repeats;
    frames_seen_at_vblank = frames_ended;
}

static void burn(const int counts)
{
    const unsigned short start = (unsigned short)jo_time_get_frc();

    while ((unsigned short)((unsigned short)jo_time_get_frc() - start) < counts)
        ;
}

static void my_draw(void)
{
    const int phase = frame < PHASE_FRAMES ? 1 : 2;

    if (frame == 0 || frame == PHASE_FRAMES)
    {
        phase_fields_start = fields;
        phase_repeats_start = repeats;
        phase_late_start = jo_core_get_late_frame_count();
    }
    /* Phase 1: 0.5 field a frame. Phase 2: 1.2 and 0.5 fields in turn */
    burn(phase == 2 && (frame & 1) ? FIELD_FRC * 12 / 10 : FIELD_FRC / 2);
    if (frame < 2 * PHASE_FRAMES)
    {
        jo_printf(1, 4 + phase * 3, "phase %d", phase);
        jo_printf(1, 5 + phase * 3, "frames %d fields %d late %d rep %d ", (int)(frame % PHASE_FRAMES) + 1,
                  (int)(fields - phase_fields_start), (int)(jo_core_get_late_frame_count() - phase_late_start),
                  (int)(repeats - phase_repeats_start));
        jo_printf(1, 6 + phase * 3, "jo_core_get_fps %d   ", jo_core_get_fps());
        ++frame;
    }
    ++frames_ended;
}

void jo_main(void)
{
    jo_core_init(JO_COLOR_Black);
    jo_core_add_vblank_callback(count_fields);
    jo_core_add_callback(my_draw);
    jo_core_run();
}
```

Result, after 600 frames of each phase:

| | frames | fields | `jo_core_get_late_frame_count()` | fields with no frame | `jo_core_get_fps()` |
|---|---|---|---|---|---|
| 0.5 field a frame | 600 | 598 | 0 | 0 | 60 |
| 1.2 and 0.5 fields in turn | 600 | 600 | 0 | **300** | 60 |

**A possible fix** (we haven't built it into jo; happy to send it as a pull request, tested with
the repro and the test ROM, if you'd like it in this form). A frame is late when its VBLANK has
already come by the time `__jo_core_synch()` starts waiting for it:

```c
    target = __jo_core_last_synch_vblank + (JO_FRAMERATE < 1 ? 1 : JO_FRAMERATE);
    late = (int)(__jo_core_vblank_count - target) >= 0;   /* its VBLANK is already past */
    while (...)
    ...
        if (late)
            ++__jo_core_late_frames;
```

`jo_core_get_fps()` could then count the pictures that really changed (a frame not late, or the
first frame after a late one), but that's a choice of meaning, so we'd rather ask than send it.

**What we did meanwhile:** our game times each frame with the FRC from one frame's start to the
next. It counts a frame late for every whole field it runs past its own, plus 1 ms of allowance.
In the view where the judder shows, it now finds 141 late frames of 192, where it found 0.

Tell us if anything here is wrong!

🤖 Generated with [Claude Code](https://claude.com/claude-code)

---

## U-5: comment on #107

Thank you for the VBLANK erase, and for the clear explanation. You asked us to try
`JO_FRAMERATE_DYNAMIC = 1` again on our busiest views, with `jo_profile_vdp1_last()`. Here it is
(jo `master` `caf0656`, Mednafen 1.29.0, `JO_COMPILE_WITH_PROFILER_MODULE = 1`).

Our game now has a benchmark build: it goes to 12 fixed views with no input, settles 90 frames
at each, then counts 192. The eight below are the ones with the most VDP1 work (first person, a
few dozen polygons, many of them large and near the camera). **V** is the longest `jo_profile_vdp1_last()` at the view, as a % of a
field (13982 FRC counts). **Late** counts frames that ran past their field. (We count those
ourselves: the issue we're opening on `jo_core_get_late_frame_count()` says why.)

| View | 1-cycle (`JO_FRAMERATE = 1`): V | late | dynamic: V | late |
|---|---|---|---|---|
| 1 | 70 | 0 | 81 | 0 |
| 2 | 83 | 0 | 94 | 0 |
| 3 (with a mirror, drawn twice) | 95 | 0 | 106 | 192 |
| 4 | 78 | 0 | 89 | 0 |
| 5 | 97 | 0 | 108 | 192 |
| 6 | 91 | 0 | 102 | 192 |
| 7 | 98 | 0 | 109 | 192 |
| 8 | 55 | 0 | 66 | 0 |

**So the erase works:** the picture's clean in the dynamic mode, with no trails in our films. But
every view's VDP1 time is about 11% of a field (~1.8 ms) longer in the dynamic mode.
That's what we'd expect if the drawing starts at the end of the VBLANK, after the VBE erase,
where in 1-cycle mode it starts at the change. Views that were at 91-98% of a field go over, and
then every frame waits a second field: 30 fps where 1-cycle mode held 60 (view 5 has ~25
polygons, most of them large faces near the camera).

So for a 60 fps game that's near VDP1's limit, 1-cycle mode stays faster for us, and we've kept
`JO_FRAMERATE = 1`. We're not asking for a change; this is the measurement you asked for. If
there's a mode that starts the drawing at VBLANK-IN when the previous frame finished in time,
we'd be glad to test it.

Two notes in fairness:
- Mednafen only. We haven't run either mode on a Saturn yet.
- Our own mistake, found while doing this: our game reset the FRC to 0 each frame for its own
  timing, which broke `jo_profile_vdp1_last()` and `jo_get_ticks()`. It now only reads the FRC;
  the figures above are after that fix.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

---

## U-3: new issue

**Title:** The VDP2 planes and the VDP1 frame they belong to: keep them together, as glows do?

Hello, a design question. We'd like to know how you'd want it before offering anything.

**What we saw.** Our floor and sky are jo's VDP2 planes (`jo_background_3d_plane_a_draw()` and
`_b_draw()`); the world is VDP1. A plane's rotation parameters take effect at the next VBLANK, but
the VDP1 picture of the same frame is shown later. With the two CPUs, the frame's table is sorted
and copied by the slave in the next frame, then drawn and shown. So when the camera pitches
quickly, the VDP2 sky plane moves a frame or two before the VDP1 polygons standing on the
horizon: for those frames a band of sky shows under polygons that should meet the floor. We
found the delay was 2 frames and now draw the planes with the camera of 2 frames ago. That's right only while every frame takes one field: after
a late frame, the delay changes for a frame or two.

**What jo already has.** The glows do exactly this (`glow.c`). Their state is kept with the
frame's number (`__jo_vdp1_frame_tag()`) and written by a VBLANK callback when that frame is shown
(`__jo_vdp1_displayed_frame_changed()`). Both are internal
(`jo_engine/internal/vdp1_command_pipeline.h`).

**Why we can't do it from outside:**
- the planes write their parameters when they're called, from the 3D matrix stack, which can't
  run in a VBLANK callback;
- the number we'd need is that of the frame VDP1 shows from the *next* field (the table taken at
  this VBLANK, `__jo_vdp1_taken_tag`), and it's a static.

**Two ways we could see:**
1. The planes keep their rotation parameters with the frame's number and write them when it's
   shown, as the glows do. Nothing would change for programs, and every game with a VDP2 floor
   would line up.
2. Public calls: the frame number being built, and the one VDP1 shows from the next field. A
   program could then pick the camera itself.

We'd be glad to write either as a pull request, with a check in the test ROM, if you tell us which
you'd prefer (or neither, if you see it differently).

**What we do meanwhile:** the planes are drawn with the camera of 2 frames ago (a ring of 2), right
while frames are on time.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
