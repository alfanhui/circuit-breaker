# jo-engine: what SegaXtreme #saturn-dev asked for, and where it stands

A curated reading of the SegaXtreme Discord channel #saturn-dev (2019-02 to 2026-12-07). It covers three things:

- what people wanted from jo-engine;
- what they found broken in it;
- the Saturn facts that can improve jo-engine or circuit-breaker.

Every item was checked against jo-engine `master` at [`069b9a4`](https://github.com/johannes-fetz/joengine/commit/069b9a4440b93793bb6d858b77efdfa6591c43ca) (2026-12-06). That is the version after this year's rewrite: bare metal, no SGL or SBL ([2026-10-31](https://discord.com/channels/531844227655532554/540356852773552135/1566231578466717769), [2026-11-07](https://discord.com/channels/531844227655532554/540356852773552135/1568731379506610267)).

Each date links to the Discord message it comes from. Messages are paraphrased, not quoted. Source links are permalinks at `069b9a4`. **Nothing was posted to Discord.** On 2026-12-09 the open points were put to the author, without sources, as [discussion #117](https://github.com/johannes-fetz/joengine/discussions/117) (`docs/UPSTREAM_DRAFTS.md` U-16).

**Updated on 2026-12-09:** a second pass read every result of the `jo` and `joengine` searches. It added O-15 to O-20, two re-test rows and 24 rows to §2; most of what people found missing before 2025 is in jo now.

**Status:**

| Status | Meaning |
|---|---|
| **Open** | Still true at `069b9a4`. |
| **Partly** | Fixed in part. |
| **Fixed** | Fixed. |
| **Re-test** | The code changed, but only a test (best on a Saturn) can say whether the complaint still holds. |

**Priority, for upstreaming:**

| Priority | Meaning |
|---|---|
| **P1** | Small, clear fix that many people hit. |
| **P2** | A real gap that needs a design choice: open an issue first. |
| **P3** | Nice to have, or documentation. |

---

## 1. Still open: upstream candidates

### P1

**O-1. File names: an exact, case-sensitive match on 12 characters** (Open)

- **The complaint:** long file names fail ([2024-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1313156074374823977), and in 2020 a port's `SonicXtreme.cpk`, [2020-10-30](https://discord.com/channels/531844227655532554/540356852773552135/771649031964590080)), and so do names not in upper case ([2024-11-27](https://discord.com/channels/531844227655532554/540356852773552135/1311274766786891796), [2021-09-05](https://discord.com/channels/531844227655532554/540356852773552135/884125253012430869)).
- **At `069b9a4`:**
  - The directory table keeps 12 characters per name ([`fs.c:202`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/fs.c#L202)).
  - The lookup compares those 12 characters exactly ([`fs.c:829`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/fs.c#L829)).
  - The makefile runs mkisofs with `-full-iso9660-filenames` ([`jo_engine_makefile:529`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L529)). That lets a name reach 31 characters, which jo then cuts to 12, so it can never match.
  - mkisofs writes names in upper case. So `jo_fs_read_file("level.bin")` fails while `"LEVEL.BIN"` works, and the build gives no warning for either case.
- **Proposal:**
  1. Compare names ignoring case, on both sides, so a disc made by another tool with lower-case names keeps working.
  2. Make the makefile fail when a file under `cd/` has a name longer than 12 characters, naming the file. Alternatively, raise `JO_FS_FILENAME_LENGTH` to 31 (about 4.8 KB more RAM).
- **Tested (2026-12-09):** an ISO built with jo's mkisofs 2.01 and `-full-iso9660-filenames` stores `level.bin` as `LEVEL.BIN;1`, and `AVERYVERYVERYLONGNAME.BIN` whole.
- **Draft:** `docs/UPSTREAM_DRAFTS.md` U-13 (not posted).
- **Related, now fixed:** loading from subfolders was much slower ([2024-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1313155169982218360), [2024-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1313155266065469621)). `jo_fs_read_file_in_dir()` now finds the file in its folder's table and reads it, without loading the root table again ([`fs.c:1807`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/fs.c#L1807)). See §2.

**O-2. The first 256-color palette is always reserved** (Open; the rest of the complaint is settled)

- **The complaint:** only 7 usable 256-color palettes. A 256-color image can't use its last index. In 8 bpp the end code lands on the artist's index 254. Hi-res color mode 0 breaks.
  - Evidence: [2025-08-27](https://discord.com/channels/531844227655532554/540356852773552135/1410294312998141982), [2025-08-18](https://discord.com/channels/531844227655532554/540356852773552135/1407070044923625543), [2025-08-18](https://discord.com/channels/531844227655532554/540356852773552135/1407069109241385120), [2025-07-24](https://discord.com/channels/531844227655532554/540356852773552135/1397830242701279302), [2025-07-23](https://discord.com/channels/531844227655532554/540356852773552135/1397621717664399453), [2024-10-29](https://discord.com/channels/531844227655532554/540356852773552135/1300907257512329216), [2025-05-18](https://discord.com/channels/531844227655532554/540356852773552135/1373510274513899612)
- **At `069b9a4`:**
  - The CRAM allocator always skips the first 256 colors ([`vdp2_malloc.c:62`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L62)). It does so even when the printf module is compiled out.
  - `JO_PALETTE_MAX` is 8 ([`sega_saturn.h:161`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sega_saturn.h#L161)).
  - `data[k]` is the color of pixel `k + 1` ([`palette.h:51`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/palette.h#L51)). The images are documented as "255 colors max" ([`background.h:55`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/background.h#L55)).
  - [Issue #60](https://github.com/johannes-fetz/joengine/issues/60) ("transparent color should be offset by 1") was closed on 2026-11-10. The author kept the +1 by design and documented it: index 255 is always transparent, so an image has 255 colors.
  - The end-code part is fixed. 2D sprites turn end codes off unless `jo_sprite_add_end_codes()` asks for them ([`sprites.h:73`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/internal/sprites.h#L73)), so the artist's index 254 is an ordinary color.
  - Without printf, nothing else in jo uses the first block. The one exception is the default sprite palette in the 640/704 modes, which `jo_core_set_screen_palette()` changes. No code treats palette id 0 as "no palette".
- **Proposal:**
  1. **(P1)** Don't reserve block 0 when `JO_COMPILE_WITH_PRINTF_MODULE = 0`. Alternatively, move printf's 8 × 16 colors into the last sub-palettes of the last palette.
  2. *(Dropped)* An opt-in "raw" palette (pixel *k* uses CRAM color *k*). It would reopen what #60 settled, so raise it only if someone needs index 255.
- **Draft:** `docs/UPSTREAM_DRAFTS.md` U-14 (not posted).

**O-3. 2D sprites can't use high-speed shrink** (Open)

- **The complaint:** turning on HSS took one developer from 505 to 885 sprites shrunk at draw time, with nothing else changed. That was their own SGL code in a jo project, and the message doesn't say whether it was on hardware ([2025-05-22](https://discord.com/channels/531844227655532554/540356852773552135/1375237512078954566)). jo hides the VDP1 draw-mode bits ([2025-03-03](https://discord.com/channels/531844227655532554/540356852773552135/1346232209069051985)), while SRL exposes HSS, end codes, preclipping and the zoom point per sprite ([2025-07-05](https://discord.com/channels/531844227655532554/540356852773552135/1391012037752127638)).
- **At `069b9a4`:**
  - HSS exists for 3D only: on by default ([`3d.c:438`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/3d.c#L438)), through `jo_3d_set_high_speed_shrink()` ([`3d.h:803`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/3d.h#L803)), and per `.JOM` material.
  - The 2D path (`jo_sprite_draw*`) never sets `JO_VDP1_HIGH_SPEED_SHRINK`.
- **Proposal:** add `jo_sprite_enable_high_speed_shrink()` / `jo_sprite_disable_high_speed_shrink()`, off by default, as one flag on the sprite effect state, like the screen-door filter.
- **Draft:** `docs/UPSTREAM_DRAFTS.md` U-15 (not posted). Its source message was re-read and checked on 2026-12-09.

**O-17. Each run of `compile.bat` makes `PATH` longer** (Open)

- **The complaint:** jo's `.bat` files add to `PATH` on every call. Run them enough times in one console and `PATH` gets too long, and the build stops working ([2026-02-03](https://discord.com/channels/531844227655532554/540356852773552135/1468393535718953244), fafling).
- **At `069b9a4`:** every sample's `compile.bat` sets `PATH=...;%PATH%` ([`compile.bat:3`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Samples/demo%20-%20audio/compile.bat#L3)), and so does every `clean.bat`. None of the 62 `compile.bat` files has `SETLOCAL`, so the change outlives the script.
- **circuit-breaker:** `scripts/compile.bat` and `scripts/clean.bat` do the same.
- **Proposal:** `SETLOCAL` on the line after `@ECHO Off` in each script. The change is mechanical, and `PATH` goes back when the script ends.

### P2

**O-4. The master CPU polls a cache-through word with no pause while it waits for the slave** (Open; measure first)

- **The fact:** if the master polls a cache-through address without any delay, the slave slows down, because the two CPUs share the bus ([2025-06-20](https://discord.com/channels/531844227655532554/540356852773552135/1385527307695034378), fafling).
- **At `069b9a4`:**
  - `jo_core_wait_for_slave_jobs()` ([`slave.c:429`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/slave.c#L429)) reads `JO_SLAVE_USER_DONE`, a `JO_CACHE_THROUGH` address ([`slave.c:91`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/slave.c#L91)), in a tight loop.
  - circuit-breaker waits like this in `slave_draw_wait()` and `slave_draw_end()` (`src/slave_draw.c`).
- **Proposal:** back off between polls (for example, about 16 to 32 cycles of `nop`, or wait on the FRT). Then measure slave throughput on a Saturn with and without it. Emulators don't model bus contention.

**O-5. No way to print fixed-point numbers** (Partly)

- **The complaint:** `jo_printf` with `%f` crashed in 2019 ([2019-02-09](https://discord.com/channels/531844227655532554/540356852773552135/543818641292918791)) and again in 2026 ([2026-08-10](https://discord.com/channels/531844227655532554/540356852773552135/1536228090555142286)). People asked how to print floats ([2021-10-10](https://discord.com/channels/531844227655532554/540356852773552135/896691070145019964)), fixed-point values or angles for debugging ([2022-07-03](https://discord.com/channels/531844227655532554/540356852773552135/993028483359973416), [2019-10-20](https://discord.com/channels/531844227655532554/540356852773552135/635600023786225675)).
- **At `069b9a4`:**
  - The crash is gone: `%f`, `%e` and `%g` are now skipped and printed as they are ([`tools.c:305`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/tools.c#L305), [`tools.h:115`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tools.h#L115)).
  - Nothing prints a `jo_fixed` yet.
- **Proposal:** a conversion for `jo_fixed` that uses integers only, with a precision. It needs a letter or a flag; ask the author which.

**O-6. The color RAM mode can't be chosen** (Open)

- **The complaint:** RAMCTL always ends up in CRAM mode 1 ([2024-10-07](https://discord.com/channels/531844227655532554/540356852773552135/1292712522314551297)), and the reserved palette breaks hi-res mode 0 ([2025-07-24](https://discord.com/channels/531844227655532554/540356852773552135/1397826360147443785)). In hi-res, color calculation needs either an RGB second image or CRAM mode 0 ([2026-05-29](https://discord.com/channels/531844227655532554/540356852773552135/1510050797105319946)).
- **At `069b9a4`:** mode 1 is set at init ([`vdp2.c:2110`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L2110)). Mode 0 is used only while blur is on ([`vdp2.c:5030`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L5030)).
- **Proposal:** `jo_vdp2_set_color_ram_mode()`, with the palette allocator aware of the mode (in mode 0 there are 1024 colors, so `JO_PALETTE_MAX` would drop to 4).

**O-7. VDP2 layers come in 256 colors only** (Open)

- **The complaint:** no 4 bpp NBG layers ([2026-01-07](https://discord.com/channels/531844227655532554/540356852773552135/1458328884519895111), [2025-07-03](https://discord.com/channels/531844227655532554/540356852773552135/1390384960342331392), [2022-08-28](https://discord.com/channels/531844227655532554/540356852773552135/1013520962605559848)).
- **At `069b9a4`:**
  - NBG images are "8 bits, 255 colors" and 512 × 512 at most ([`vdp2.h:180`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L180)).
  - Tiled maps are 256 colors ([`tilemap.h:48`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tilemap.h#L48)).
  - Sprites do have 16 colors now (§2).
- **Proposal:** 16-color cells in `jo_tiled.py` / `.JTM`, with a palette bank per tile. This uses half the VRAM, and fewer VRAM reads per pixel, which is what the cycle patterns are short of.

**O-15. Palettes can't be freed or reused** (Open)

- **The complaint:** there's no clean way to free palettes. The palette counter never goes down, and nothing clears them all ([2023-10-21](https://discord.com/channels/531844227655532554/540356852773552135/1165299591105761380), hitomi2500). A game that loaded its VDP2 planes per level saw its palettes corrupted, because each load made new ones ([2024-07-03](https://discord.com/channels/531844227655532554/540356852773552135/1258149665615122502)).
- **At `069b9a4`:**
  - Color RAM is a bump allocator: each palette takes the next block, up to `JO_PALETTE_MAX` ([`vdp2_malloc.c:427`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L427)).
  - `jo_vdp2_free()` searches the VRAM segments only ([`vdp2_malloc.c:228`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L228)), so a palette's block never comes back. Nothing resets `__jo_current_palette_id` ([`vdp2_malloc.c:61`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L61)).
  - Once color RAM is full, `jo_create_palette()` gives id -1 ([`palette.c:64`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/palette.c#L64)).
  - The workaround today: create the palettes once, and rewrite their colors with `jo_palette_set_colors()` ([`palette.h:113`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/palette.h#L113)).
- **Proposal:** `jo_palette_free_from(id)` and `jo_palette_free_all()`, a stack like the sprites' `jo_sprite_free_from()` ([`sprites.h:226`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sprites.h#L226)). It touches the same allocator as O-2, so propose both together.

**O-16. VDP2 tile maps can't be changed while the game runs** (Open)

- **The complaint:** jo gives no access to VDP2 tiles. It cuts an image into tiles itself, so animating tiles means loading the image again ([2021-11-11](https://discord.com/channels/531844227655532554/540356852773552135/908432364663869501), [2021-11-11](https://discord.com/channels/531844227655532554/540356852773552135/908432646881804328), [2023-05-18](https://discord.com/channels/531844227655532554/540356852773552135/1108846837588299806)).
- **At `069b9a4`:**
  - Tiled maps (`.JTM`) load onto NBG layers ([`tilemap.h:48`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tilemap.h#L48)), and the file stays in RAM ([`tilemap.h:94`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tilemap.h#L94)).
  - A cell can be read with `jo_tilemap_get_tile()` ([`tilemap.h:155`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tilemap.h#L155)) and `jo_tilemap_get_attribute()` ([`tilemap.h:165`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/tilemap.h#L165)). Nothing writes one.
- **Proposal:** `jo_tilemap_set_tile(map, layer, x, y, tile)`, which writes the cell in VRAM and in the RAM copy. Animated water, or a door that opens, then costs one write per cell. Ask the author how it should treat cells outside the part of the map in VRAM.

### P3

**O-8. No public SCU DMA** (Open)

- **The advice:**
  - Decompress into HWRAM, then SCU-DMA the result to VRAM. VRAM stays busy for far less time than when the CPU writes it during decompression, and the transfer can wait for a better moment ([2025-10-12](https://discord.com/channels/531844227655532554/540356852773552135/1426846876564455475)).
  - Games stream VDP1 textures this way ([2025-10-06](https://discord.com/channels/531844227655532554/540356852773552135/1424745364971589653)).
- **The limits, as the channel tells them:**
  - SCU DMA can't write to the A-bus (cart) ([2026-12-07](https://discord.com/channels/531844227655532554/540356852773552135/1579487222942531595)).
  - It can't copy VDP1 → VDP2, B-bus to B-bus ([2026-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1577809527108276339)).
  - It can't write to LWRAM ([2026-03-21](https://discord.com/channels/531844227655532554/540356852773552135/1484986844117467277)).
  - Indirect mode moves up to 1 MB ([2025-12-15](https://discord.com/channels/531844227655532554/540356852773552135/1450021044654968842)), and is easy to crash ([2026-03-25](https://discord.com/channels/531844227655532554/540356852773552135/1486197567476858910), [2026-09-29](https://discord.com/channels/531844227655532554/540356852773552135/1554611466198319145)).
- **At `069b9a4`:**
  - `jo_dma_copy()` uses the SH-2's own DMA controller ([`tools.c:918`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/tools.c#L918)), which can reach LWRAM.
  - The SCU DMA is used only inside the engine: level 0 for the VDP1 tables, level 1 for transparency ([`transparency.c:42`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/transparency.c#L42)).
- **Proposal:** `jo_scu_dma_copy_async(level, src, dst, size)` plus a wait, which checks the bus rules above in `JO_DEBUG` builds.

**O-9. Placement helpers for data shared between the CPUs** (Partly)

- **The ideas:**
  - yaul's `.uncached` section for counters both CPUs share ([2022-07-09](https://discord.com/channels/531844227655532554/540356852773552135/995413111739777114)).
  - The SH-2's on-chip RAM for the slave's hot data ([2021-09-26](https://discord.com/channels/531844227655532554/540356852773552135/891778374098366465)).
  - Section attributes in general ([2020-05-31](https://discord.com/channels/531844227655532554/540356852773552135/716690458016874588)).
- **At `069b9a4`:** `JO_LOW_WORK_RAM_CODE` ([`sega_saturn.h:639`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sega_saturn.h#L639)) and `JO_CACHE_THROUGH()` ([`sega_saturn.h:764`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sega_saturn.h#L764)) exist. There is no cache-through section and no on-chip RAM placement.
- **Proposal:** a `JO_UNCACHED` section linked at the cache-through mirror.

**O-10. No VDP1 lines or polylines in the 2D API** (Partly: rectangles exist)

- **Evidence:** [2022-11-22](https://discord.com/channels/531844227655532554/540356852773552135/1044482804903313449), [2024-06-10](https://discord.com/channels/531844227655532554/540356852773552135/1249603239629033472) (a sample drew its lines in software on a VDP2 bitmap), [2021-09-14](https://discord.com/channels/531844227655532554/540356852773552135/887189713348354149), [2021-08-18](https://discord.com/channels/531844227655532554/540356852773552135/877426958009524257). In 2026, someone wanted rectangles to see collision boxes ([2026-08-09](https://discord.com/channels/531844227655532554/540356852773552135/1536093586356183110)).
- **At `069b9a4`:**
  - Filled rectangles and flat 4-point polygons exist: `jo_sprite_draw_rectangle()` ([`sprites.h:799`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sprites.h#L799)) and `jo_sprite_draw_color_4p_fixed()` ([`sprites.h:817`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sprites.h#L817)).
  - There is still no 2D line or polyline. The 3D side has wireframe polylines and outlines. 2D has only `jo_draw_background_line()`, a software line on VDP2.
  - [Issue #68](https://github.com/johannes-fetz/joengine/issues/68) asked for `sprPolyLine`, and the channel still pointed to it in 2024 ([2024-04-10](https://discord.com/channels/531844227655532554/540356852773552135/1227505133210832908)). It had been closed on 2023-05-13 with wireframe for 3D meshes only.
- **Proposal:** `jo_sprite_draw_line()` / `jo_sprite_draw_polyline()`. A 4-point polyline also draws the outline of a collision box.

**O-11. Run one frame at a time** (Open)

- **Evidence:** a PR idea to have an unlooped `jo_core_run` for games with their own loop ([2022-01-19](https://discord.com/channels/531844227655532554/540356852773552135/933205199407960094)). A stream system that takes over the loop stops jo's per-frame work, such as storyboards and async loads ([2022-01-18](https://discord.com/channels/531844227655532554/540356852773552135/933100707073114162)).
- **At `069b9a4`:** `jo_core_run()` is a `for (;;)` loop ([`core.c:1591`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L1591)).

**O-12. GDB** (Partly)

- **Evidence:**
  - GDB needs ELF, and jo was COFF ([2026-05-21](https://discord.com/channels/531844227655532554/540356852773552135/1506996780875645079), [2020-10-11](https://discord.com/channels/531844227655532554/540356852773552135/764644918034432010)).
  - A request to port yaul's GDB stub ([2020-09-20](https://discord.com/channels/531844227655532554/540356852773552135/757352765285597204)).
  - willll's ftx fork, for GDB and networking ([2025-11-28](https://discord.com/channels/531844227655532554/540356852773552135/1443788585336574034)).
- **At `069b9a4`:** the toolchain is now `sh-elf` GCC, so the ELF part is fixed. There is no stub.

**O-13. Documentation gaps that remain**

- **Which VDP2 banks and layers jo uses itself.** Asked in [2025-07-23](https://discord.com/channels/531844227655532554/540356852773552135/1397379243306127430); priorities in [2025-08-24](https://discord.com/channels/531844227655532554/540356852773552135/1409009797478482010). Today the answer lives only in comments: the bank defines in `sega_saturn.h` and the printf font and map in bank B1 ([`vdp2_malloc.c:88`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L88)). A table in `Documentation/memory.md` would answer it.
- **Master volume has 16 steps.** `jo_audio_set_volume(0..127)` keeps the top 4 bits ([`audio.c:618`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/audio.c#L618)). That is the SCSP's 4-bit master volume, but the 0–127 range suggests finer steps ([2025-08-08](https://discord.com/channels/531844227655532554/540356852773552135/1403415320097591488)). Per-sound volume is finer.
- **The axes and units of the 3D space,** and whether quads are required ([2021-09-06](https://discord.com/channels/531844227655532554/540356852773552135/884426297856622622), [2022-06-28](https://discord.com/channels/531844227655532554/540356852773552135/991483046756884560), [2025-10-02](https://discord.com/channels/531844227655532554/540356852773552135/1423396694153887968)).
- **The audio sample's formats are mislabeled.** Its `A.PCM` reads as 8-bit stereo, with each byte pair equal, but the sample loads it as `JoSoundMono16Bit` ([`main.c:87`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Samples/demo%20-%20audio/main.c#L87)). It sounds about right only because each pair becomes one 16-bit sample. The ffmpeg lines above it are crossed too: `-ac 1` (mono) is labeled `JoSoundStereo8Bit` ([`main.c:85`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Samples/demo%20-%20audio/main.c#L85)). Reported in [2026-08-01](https://discord.com/channels/531844227655532554/540356852773552135/1532961725903798516); we checked the bytes on 2026-12-09.
- **A stale `@bug` note:** "Possible issue with jo_sin() and jo_cos() with some angle" ([`math.h:32`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L32)). The table now has 4,096 steps and the ROM tests check both functions ([`t_logic.c:102`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/tests/rom/t_logic.c#L102)), so the note only puts people off ([2024-10-18](https://discord.com/channels/531844227655532554/540356852773552135/1296835543115497473)).
- **Callback order.** Callbacks run in the order they were added (one list, walked from the first: [`core.c:1657`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L1657)), but `core.h` doesn't promise it ([`core.h:120`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/core.h#L120)). Asked in [2021-08-01](https://discord.com/channels/531844227655532554/540356852773552135/871226727039381565).

**O-14. SEQ / TON (Sega's MIDI-style music)** (Open, low)

- **Evidence:** a SEQ sample for SRL that started from jo's ([2026-01-20](https://discord.com/channels/531844227655532554/540356852773552135/1463108847542468775)), and a minimal jo example loading `.ton` + `.seq` ([2025-09-07](https://discord.com/channels/531844227655532554/540356852773552135/1414104289969831946)).
- **At `069b9a4`:** jo plays its own tracker format (`.JOT`, from MOD/XM). Ask the author whether SEQ is wanted at all.

**O-18. The video buffer's size is fixed** (Open)

- **The complaint:** a bigger video buffer means editing jo's source ([2025-09-28](https://discord.com/channels/531844227655532554/540356852773552135/1421971964289093782), [2025-09-28](https://discord.com/channels/531844227655532554/540356852773552135/1421972340677546156)).
- **At `069b9a4`:** the movie streams through a 100 KB window, `JO_VIDEO_BUFFER_SIZE`, a plain `#define` in `video.c` ([`video.c:81`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/video.c#L81)). A `-D` from the makefile would clash with it.
- **Proposal:** a makefile option with a default, like `JO_GLOBAL_MEMORY_SIZE_FOR_MALLOC` ([`jo_engine_makefile:244`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L244)), or at least an `#ifndef` around the define.

**O-19. The program's start address is fixed** (Open, low)

- **The complaint:** there's no clean way to change where the program starts ([2021-07-29](https://discord.com/channels/531844227655532554/540356852773552135/870297375032352788)). The advice was to edit the linker script ([2025-11-25](https://discord.com/channels/531844227655532554/540356852773552135/1442760622596034726)).
- **At `069b9a4`:** `jo.linker` places the program at `0x06004000` ([`jo.linker:13`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo.linker#L13)). The makefile sets `LDFILE` with a plain `=` ([`jo_engine_makefile:524`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L524)), so a game's makefile can't name its own script; only `make LDFILE=...` on the command line can.
- **Proposal:** `LDFILE ?=`.

**O-20. RBG0 takes 8-bit images only** (Open, low)

- **The complaint:** NBG1 can be 8 or 16 bpp, but RBG0 has no such choice ([2023-07-26](https://discord.com/channels/531844227655532554/540356852773552135/1133651317785628682)).
- **At `069b9a4`:** the RBG0 plane functions all take `jo_img_8bits` ([`vdp2.h:541`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L541)), while NBG1 has `jo_vdp2_set_nbg1_16bits_bitmap()` ([`vdp2.h:238`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L238)).
- **Proposal:** none yet. A 16 bpp rotation plane needs twice the VRAM and more cycles, so ask first whether anyone needs it.

### Re-test: the code changed, but no test has confirmed the fix yet

| Complaint | Evidence | What changed at `069b9a4` |
|---|---|---|
| A scaled sprite gains a line in its middle unless the scale is 0.99 | [2026-08-22](https://discord.com/channels/531844227655532554/540356852773552135/1540784189484572692), [2019-10-20](https://discord.com/channels/531844227655532554/540356852773552135/635337816494309376) (same bug in 2019 and 2026) | Scaled sprites now get inclusive corners and a rounded size ([`vdp1_command_pipeline.c:2123`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp1_command_pipeline.c#L2123)). |
| Rotation is about 2° off at 180° | [2024-03-12](https://discord.com/channels/531844227655532554/540356852773552135/1216954831370194954), [2024-03-12](https://discord.com/channels/531844227655532554/540356852773552135/1217229211140493332) (wrong at 90°) | Angles are `jo_angle` (65,536 steps); the sine table has 4,096 steps ([`math.h:1072`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L1072)). |
| A VDP2 background narrower than 512 px comes out corrupt | [2024-09-06](https://discord.com/channels/531844227655532554/540356852773552135/1281755082639147069) | No specific change found. |
| A TGA smaller than 64 × 64 fails | [2020-09-23](https://discord.com/channels/531844227655532554/540356852773552135/758443238561808424) | No specific change found. |
| A 29-byte save fails | [2023-06-18](https://discord.com/channels/531844227655532554/540356852773552135/1119823830144270416) | No specific change found. |
| Action Replay / RAM cart: memory allocated in the wrong area | [2020-12-26](https://discord.com/channels/531844227655532554/540356852773552135/792520846458486784), [2020-01-24](https://discord.com/channels/531844227655532554/540356852773552135/670306037659598870) | The heap zones were rewritten ([`core.c:337`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L337)). |
| Ponesound alongside jo's audio | [2026-11-04](https://discord.com/channels/531844227655532554/540356852773552135/1567676008918949930) (Ponut64 porting it, Nov 2026), [2025-07-28](https://discord.com/channels/531844227655532554/540356852773552135/1399287657984688180) | `jo_audio_init()` restarts the sound after a program has used the 68000 itself. |
| printf is slow: debug text halves the sprite budget | [2025-06-06](https://discord.com/channels/531844227655532554/540356852773552135/1380642946717843477), [2025-07-26](https://discord.com/channels/531844227655532554/540356852773552135/1398455359873617920) | Text moved to NBG0 and is written with the frame's image ([`vdp2.c:2160`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L2160)). |
| Polygons near the camera clip on hardware but not in emulators | [2024-04-23](https://discord.com/channels/531844227655532554/540356852773552135/1232423828697780325), [2024-04-23](https://discord.com/channels/531844227655532554/540356852773552135/1232428093961142383), [2023-01-05](https://discord.com/channels/531844227655532554/540356852773552135/1060440557354221619) | Near-plane clipping is jo's own now (`3d.c`). |
| The BIN image loader is broken; a hand-made BIN came out wrong | [2026-09-23](https://discord.com/channels/531844227655532554/540356852773552135/1552436468587167856), [2026-03-05](https://discord.com/channels/531844227655532554/540356852773552135/1479017733592059976) | The loader now checks the file's length against its header ([`image.c:107`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/image.c#L107)) and swaps 2 pixels at a time, in place ([`image.c:59`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/image.c#L59)). The format is still little-endian, header and pixels, and `image.h` doesn't say so ([`image.h:56`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/image.h#L56)). |
| NBG1 and RBG0 can't be shown together | [2022-12-30](https://discord.com/channels/531844227655532554/540356852773552135/1058419152114692096) | The cycle patterns are now computed from the screens shown ([`vdp2.c:341`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L341)). No sample shows both. |

---

## 2. Fixed since the complaints (don't re-report these)

| Complaint | Evidence | Where it's fixed |
|---|---|---|
| jo depends on SGL, so selling a game is legally unclear | [2023-08-05](https://discord.com/channels/531844227655532554/540356852773552135/1137495136750817422), [2021-08-18](https://discord.com/channels/531844227655532554/540356852773552135/877480692177584138) | Bare metal since 2026-10/11 ([2026-10-31](https://discord.com/channels/531844227655532554/540356852773552135/1566231578466717769)). |
| Every game's IP.BIN reads "JO-ENGINE V1.000 20150923" | [2021-03-03](https://discord.com/channels/531844227655532554/540356852773552135/816530614861299732), [2026-03-16](https://discord.com/channels/531844227655532554/540356852773552135/1483174134765846811), [2026-03-14](https://discord.com/channels/531844227655532554/540356852773552135/1482416290256781343) | `JO_GAME_TITLE`, `_VERSION`, `_RELEASE_DATE`, `_MAKER_ID`, `_PRODUCT_NUMBER` and `_PERIPHERALS` ([`jo_engine_makefile:14`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L14)). |
| Not flagged for PAL | [2022-07-05](https://discord.com/channels/531844227655532554/540356852773552135/993744736542265394) | The IP.BIN template's area code is `JTUE`, so every region is set. |
| Builds are iso/wav/cue only: no BIN/CUE with EDC/ECC, and Saroo needs a converted image | [2026-10-01](https://discord.com/channels/531844227655532554/540356852773552135/1555329134324879371), [2025-01-03](https://discord.com/channels/531844227655532554/540356852773552135/1324804685596463114), [2025-03-17](https://discord.com/channels/531844227655532554/540356852773552135/1351102218417340477), [2025-09-21](https://discord.com/channels/531844227655532554/540356852773552135/1419268677752193074) | `game.bin` with raw 2352-byte sectors (EDC/ECC) is now the default ([`jo_engine_makefile:52`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L52)). |
| COFF toolchain, old GCC, macOS | [2020-10-11](https://discord.com/channels/531844227655532554/540356852773552135/764644918034432010), [2023-05-21](https://discord.com/channels/531844227655532554/540356852773552135/1109680415465295984), [2024-07-03](https://discord.com/channels/531844227655532554/540356852773552135/1258021910583840839), [2026-08-20](https://discord.com/channels/531844227655532554/540356852773552135/1540061620238160012) | `sh-elf` GCC; a macOS build script; [issue #12](https://github.com/johannes-fetz/joengine/issues/12) closed 2026-10-31. Not checked: the Windows coreutils binaries ([2026-04-14](https://discord.com/channels/531844227655532554/540356852773552135/1493607159030616176), [2026-04-13](https://discord.com/channels/531844227655532554/540356852773552135/1493359208366739587)). |
| Always built with debug flags; inline flags bloat the binary | [2025-05-10](https://discord.com/channels/531844227655532554/540356852773552135/1370785995611705466), [2025-05-30](https://discord.com/channels/531844227655532554/540356852773552135/1377819395522302015), [2019-05-17](https://discord.com/channels/531844227655532554/540356852773552135/579078541509918741) | `-O2 -flto` with `--gc-sections` ([`jo_engine_makefile:477`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L477)); `JO_DEBUG = 0` for a release ([`jo_engine_makefile:89`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L89)). |
| About 400 KB of heap, set by hand; no `realloc` | [2025-10-06](https://discord.com/channels/531844227655532554/540356852773552135/1424726357925167186), [2025-07-03](https://discord.com/channels/531844227655532554/540356852773552135/1390321865465270322), [2021-07-30](https://discord.com/channels/531844227655532554/540356852773552135/870624997994037248), [2025-01-31](https://discord.com/channels/531844227655532554/540356852773552135/1334781911217995837) | The free HWRAM after `.bss` and the work area is added to the heap automatically, plus LWRAM with `JO_LOW_WORK_RAM_FOR_MALLOC` ([`core.c:337`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L337)); `jo_realloc()` ([`malloc.h:116`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/malloc.h#L116)). |
| No 4 bpp sprites; a new palette for every 8 bpp sprite or animation frame | [2026-08-22](https://discord.com/channels/531844227655532554/540356852773552135/1540558238779580456), [2026-08-09](https://discord.com/channels/531844227655532554/540356852773552135/1536021386068238496), [2024-12-24](https://discord.com/channels/531844227655532554/540356852773552135/1320941418046291992), [2024-01-29](https://discord.com/channels/531844227655532554/540356852773552135/1201352332340899880), [2026-02-13](https://discord.com/channels/531844227655532554/540356852773552135/1471970910687727803) | `jo_sprite_add_4bits_image()` ([`sprites.h:189`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sprites.h#L189)) with color-bank sub-palettes; `.SPR` sprite packs with shared palettes (`Documentation/sprite_pack_format.md`). |
| Every sprite drawn as a distorted sprite; an angle turns a scaled sprite into a distorted one | [2021-02-22](https://discord.com/channels/531844227655532554/540356852773552135/813303492382163011), [2019-09-07](https://discord.com/channels/531844227655532554/540356852773552135/620018868437647381), [2020-05-02](https://discord.com/channels/531844227655532554/540356852773552135/706193592632344597) | A normal sprite when unscaled, a scaled sprite when not rotated, a distorted sprite only when rotated ([`vdp1_command_pipeline.c:2141`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp1_command_pipeline.c#L2141)). |
| Preclipping left on (or not defined) | [2025-05-29](https://discord.com/channels/531844227655532554/540356852773552135/1377516659115294752), [2024-10-15](https://discord.com/channels/531844227655532554/540356852773552135/1295649439154700339), [2023-08-01](https://discord.com/channels/531844227655532554/540356852773552135/1136073502324179044) | Turned off automatically for commands inside the clip area: 2D ([`vdp1_command_pipeline.c:1964`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp1_command_pipeline.c#L1964)) and 3D ([`3d.c:3713`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/3d.c#L3713)). |
| Sprite positions are integers only | [2019-08-11](https://discord.com/channels/531844227655532554/540356852773552135/610096134404309002), [2025-07-10](https://discord.com/channels/531844227655532554/540356852773552135/1392708574223925370) | `jo_sprite_draw_*_fixed()`. |
| End codes and horizontal flip go wrong | [2025-08-18](https://discord.com/channels/531844227655532554/540356852773552135/1407069109241385120), [2025-06-05](https://discord.com/channels/531844227655532554/540356852773552135/1380213745254535318) | End codes are disabled on flipped textures that have them ([`3d.c:3768`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/3d.c#L3768)); `jo_sprite_add_end_codes()`. 2D sprites turn end codes off unless that call asks for them ([`sprites.h:73`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/internal/sprites.h#L73)), so the index-254 problem is gone too. |
| HSS for 3D | [2024-05-07](https://discord.com/channels/531844227655532554/540356852773552135/1237421980836171866), [2026-11-15](https://discord.com/channels/531844227655532554/540356852773552135/1571476610702377043) | On by default ([`3d.c:438`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/3d.c#L438)). 2D: O-3. |
| VDP2 cycle patterns broken by auto-display in hi-res | [2025-07-03](https://discord.com/channels/531844227655532554/540356852773552135/1390124773010440202), [2026-11-19](https://discord.com/channels/531844227655532554/540356852773552135/1572808455276732447) | jo computes RAMCTL and the cycle patterns from the screens shown and their zoom ([`vdp2.c:341`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L341)). |
| No hi-res, 480i, or other resolutions | [2021-02-20](https://discord.com/channels/531844227655532554/540356852773552135/812612629666463764), [2025-09-29](https://discord.com/channels/531844227655532554/540356852773552135/1422298298865422366), [2020-11-07](https://discord.com/channels/531844227655532554/540356852773552135/774490538783014932) | Display modes (`core.h`, `demo - display modes`). |
| No line scroll | [2025-09-25](https://discord.com/channels/531844227655532554/540356852773552135/1420813983551852686) | `jo_vdp2_set_nbg1_line_scroll_bands()`, `demo - line scroll`. |
| No VDP2 tilemaps (cel/map/pal); bitmaps converted at load | [2025-08-29](https://discord.com/channels/531844227655532554/540356852773552135/1411133964957126756), [2025-07-02](https://discord.com/channels/531844227655532554/540356852773552135/1390047855753826345), [2024-04-16](https://discord.com/channels/531844227655532554/540356852773552135/1229673399312191518), [2020-10-21](https://discord.com/channels/531844227655532554/540356852773552135/768291615293833226) | Tiled maps: `jo_tiled.py` → `.JTM`, `tilemap.h`, `Documentation/tilemap.md`. |
| printf forced onto NBG2/NBG3; its font overwritten by map tiles; other NBG layers corrupted | [2024-09-19](https://discord.com/channels/531844227655532554/540356852773552135/1286200621975994378), [2025-07-05](https://discord.com/channels/531844227655532554/540356852773552135/1391073425723887616), [2024-10-03](https://discord.com/channels/531844227655532554/540356852773552135/1291524202427322429) | Text on NBG0 ([`vdp2.c:2160`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L2160)); the VDP2 allocator works around the font and map ([`vdp2_malloc.c:88`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2_malloc.c#L88)). |
| TGA: no RLE; images copied to RAM, then converted, then sent to VRAM | [2024-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1313152068298604554), [2024-01-10](https://discord.com/channels/531844227655532554/540356852773552135/1194764875533144185), [2026-03-05](https://discord.com/channels/531844227655532554/540356852773552135/1479159963749453925), [2025-10-12](https://discord.com/channels/531844227655532554/540356852773552135/1426979284337168415) | The RLE reader ([`tga.c:76`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/tga.c#L76)); pre-converted `.SPR` packs and `jo_lz.py` compression for fast loads. |
| The video module can't be freed | [2024-11-05](https://discord.com/channels/531844227655532554/540356852773552135/1303332425371353099), [2025-05-30](https://discord.com/channels/531844227655532554/540356852773552135/1377845119541313617) | [PR #94](https://github.com/johannes-fetz/joengine/pull/94), merged 2025-06-07. |
| PCM sound effects broken; music breaks once effects play | [2025-07-28](https://discord.com/channels/531844227655532554/540356852773552135/1399535423415517235), [2025-10-06](https://discord.com/channels/531844227655532554/540356852773552135/1424630731954589728), [2021-12-31](https://discord.com/channels/531844227655532554/540356852773552135/926528131978903592), [2026-08-01](https://discord.com/channels/531844227655532554/540356852773552135/1532942901498220694) | A 68000 driver with IMA ADPCM (`JO_COMPILE_WITH_AUDIO_DRIVER_MODULE`); `jo_audio_load_wav()`; the tracker. Worth one hardware test with mixed effects and music. |
| GCC doesn't use the SH-2 divider; trig has 360 steps; floats inside | [2025-02-04](https://discord.com/channels/531844227655532554/540356852773552135/1336222433140670544), [2019-02-09](https://discord.com/channels/531844227655532554/540356852773552135/543825766572490772), [2024-08-27](https://discord.com/channels/531844227655532554/540356852773552135/1278141395810386070), [2025-10-18](https://discord.com/channels/531844227655532554/540356852773552135/1429188572925395106) | `jo_int_div()` ([`math.h:754`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L754)); a 4,096-step sine table; floats only in the float API. [PR #67](https://github.com/johannes-fetz/joengine/pull/67) (`jo_fixed_cos` and the tan division, **our own**) merged 2023-01-07 ([2022-06-19](https://discord.com/channels/531844227655532554/540356852773552135/987922372453601351)). |
| The RNG gives the same numbers on every boot | [2019-11-10](https://discord.com/channels/531844227655532554/540356852773552135/642917250474442753), [2026-07-31](https://discord.com/channels/531844227655532554/540356852773552135/1532549778641256498) | Seeded from the clock at init ([`core.c:796`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L796)). |
| ABC+Start fires every frame while held | [2021-09-01](https://discord.com/channels/531844227655532554/540356852773552135/882488508974002197) | Fires once ([`core.c:1575`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L1575)). |
| Opening the CD lid doesn't return to the BIOS | [2020-12-30](https://discord.com/channels/531844227655532554/540356852773552135/793952660729888828) | `jo_core_set_cd_tray_open_callback()`, otherwise the CD player ([`core.c:1528`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L1528)). |
| The backup file list is capped at 32 | [2020-12-10](https://discord.com/channels/531844227655532554/540356852773552135/786518086978240592) | `JO_BACKUP_MAX_FILE` is 255 ([`backup.h:47`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/backup.h#L47)). |
| `jo_get_ticks()` stuck at 0 | [2019-02-11](https://discord.com/channels/531844227655532554/540356852773552135/544345415097516032) | Reworked ([`time.c:64`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/time.c#L64)). |
| Errors don't say what went wrong | [2022-11-06](https://discord.com/channels/531844227655532554/540356852773552135/1038922515860443177), [2019-12-08](https://discord.com/channels/531844227655532554/540356852773552135/653216658688573440) | `jo_core_error()` messages, an exception screen and a watchdog. |
| No light gun | [2019-08-26](https://discord.com/channels/531844227655532554/540356852773552135/615667773145874453), [2025-03-12](https://discord.com/channels/531844227655532554/540356852773552135/1349362358715285525) | `demo - light gun`. |
| No multitap port numbering | [2026-11-23](https://discord.com/channels/531844227655532554/540356852773552135/1574228238836830380) | `JO_INPUT_PORT2_FIRST_DEVICE` is 6 ([`input.h:46`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/input.h#L46)); `demo - multitap`. |
| The docs are thin, and the website went down | [2024-08-30](https://discord.com/channels/531844227655532554/540356852773552135/1279173211728380016), [2023-07-26](https://discord.com/channels/531844227655532554/540356852773552135/1133731830403702795), [2020-10-19](https://discord.com/channels/531844227655532554/540356852773552135/767875978772873238) | `Documentation/` (with `api_index.md`), `llms.txt`, and about 70 samples (save data, transparency, render to image, serial link, and more). |
| Loading from a subfolder re-reads the directory tables every time | [2022-09-28](https://discord.com/channels/531844227655532554/540356852773552135/1024710204614508634), [2022-01-14](https://discord.com/channels/531844227655532554/540356852773552135/931429046489874452), [2023-12-14](https://discord.com/channels/531844227655532554/540356852773552135/1184828325982642216), [2026-01-03](https://discord.com/channels/531844227655532554/540356852773552135/1456813825218187541), [2024-12-02](https://discord.com/channels/531844227655532554/540356852773552135/1313155169982218360) | `jo_fs_read_file_in_dir()` finds the file in its folder's table and reads it, without loading the root table again ([`fs.c:1807`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/fs.c#L1807)). |
| No PNG or BMP input | [2026-03-05](https://discord.com/channels/531844227655532554/540356852773552135/1479027862702002206), [2025-01-15](https://discord.com/channels/531844227655532554/540356852773552135/1328881518394867772), [2021-02-18](https://discord.com/channels/531844227655532554/540356852773552135/811925465626574858) | `jo_sprite_pack.py` reads any image Pillow opens ([`jo_sprite_pack.py:184`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_sprite_pack.py#L184)). |
| No models from files; one texture per mesh | [2021-07-22](https://discord.com/channels/531844227655532554/540356852773552135/867864299980455957), [2025-03-02](https://discord.com/channels/531844227655532554/540356852773552135/1345784930960932875), [2019-12-29](https://discord.com/channels/531844227655532554/540356852773552135/660857877627404298), [2024-05-06](https://discord.com/channels/531844227655532554/540356852773552135/1236993638702120960) | `jo_3d_load_model()` reads `.JOM` files with their materials and textures ([`model.h:420`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/model.h#L420)), made by `jo_model.py` or `jo_gltf.py`. |
| `jo_sin()` / `jo_cos()` wrong near 90° | [2024-10-18](https://discord.com/channels/531844227655532554/540356852773552135/1296835543115497473), [2023-07-26](https://discord.com/channels/531844227655532554/540356852773552135/1133872973552570388), [2022-06-16](https://discord.com/channels/531844227655532554/540356852773552135/987035070764298250), [2020-01-21](https://discord.com/channels/531844227655532554/540356852773552135/669247273489661977) | A 4,096-step table ([`math.h:1165`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L1165)), checked by the ROM tests ([`t_logic.c:102`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/tests/rom/t_logic.c#L102)). The old `@bug` note stayed (O-13). |
| `jo_sqrtf()` fails for some inputs | [2020-05-22](https://discord.com/channels/531844227655532554/540356852773552135/713541271649648660) | Partly: `jo_sqrtf()` is still a float bit trick, marked "Not precise" ([`math.h:979`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L979)), but `jo_fixed_sqrt()` and `jo_sqrt()` exist ([`math.h:955`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/math.h#L955)). |
| No layer priority (`slPriority`) | [2025-08-24](https://discord.com/channels/531844227655532554/540356852773552135/1409175970509754519), [2024-05-02](https://discord.com/channels/531844227655532554/540356852773552135/1235548987256209428) | `jo_core_set_screens_order()` ([`core.h:369`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/core.h#L369)). |
| No VDP2 translucency or additive color without SGL | [2026-02-14](https://discord.com/channels/531844227655532554/540356852773552135/1472067325074079850), [2025-05-29](https://discord.com/channels/531844227655532554/540356852773552135/1377566825432219719) | `jo_enable_screen_transparency()` ([`vdp2.h:775`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L775)). Additive color for palette sprites: `jo_enable_additive_sprites()` ([`vdp2.h:789`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L789)). One color-calculation mode serves all screens at a time. |
| The line color screen is tied to the back screen | [2024-05-01](https://discord.com/channels/531844227655532554/540356852773552135/1235292830784688208) | `jo_vdp2_enable_line_color()` ([`vdp2.h:962`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L962)). |
| No scrolling for NBG2 and NBG3 | [2024-05-02](https://discord.com/channels/531844227655532554/540356852773552135/1235549422021247006) | `jo_vdp2_move_nbg2()` / `jo_vdp2_move_nbg3()` ([`vdp2.h:364`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L364)). |
| VDP2 bitmap mode is never used | [2025-01-21](https://discord.com/channels/531844227655532554/540356852773552135/1331141074130964511) | `jo_vdp2_set_nbg1_8bits_bitmap()` / `jo_vdp2_set_nbg1_16bits_bitmap()` ([`vdp2.h:235`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/vdp2.h#L235)). |
| printf's font takes 256-color cells | [2024-01-29](https://discord.com/channels/531844227655532554/540356852773552135/1201384077232717856) | 16-color cells on NBG0 ([`vdp2.c:2160`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/vdp2.c#L2160)). |
| Pad 2 reads the wrong port | [2020-12-30](https://discord.com/channels/531844227655532554/540356852773552135/793936570007683114), [2022-01-01](https://discord.com/channels/531844227655532554/540356852773552135/926835978117726229) | `jo_is_pad2_available()` takes the second device found: on port 2, or on a multitap in port 1 ([`input.h:355`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/input.h#L355)). |
| No analog pad | [2024-02-28](https://discord.com/channels/531844227655532554/540356852773552135/1212290189888724993), [2024-03-15](https://discord.com/channels/531844227655532554/540356852773552135/1218286605849202870) | Merged in 2024: `jo_is_input_analog()` ([`input.h:132`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/input.h#L132)). |
| Sound: no sample rate, no way to ask if a sound plays, 4 PCM streams | [2020-05-14](https://discord.com/channels/531844227655532554/540356852773552135/710575116291014656), [2021-10-24](https://discord.com/channels/531844227655532554/540356852773552135/901954006375608400), [2024-07-04](https://discord.com/channels/531844227655532554/540356852773552135/1258553982398496859) | A rate per sound and per channel ([`audio.h:178`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/audio.h#L178)), `jo_audio_is_channel_playing()` ([`audio.h:157`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/audio.h#L157)), 14 channels ([`audio.h:46`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/audio.h#L46)). |
| Video plays from RAM only, with SGL's sound driver | [2022-06-15](https://discord.com/channels/531844227655532554/540356852773552135/986688651972988958), [2025-07-28](https://discord.com/channels/531844227655532554/540356852773552135/1399288175431647274) | The file streams through a window ([`video.c:248`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/video.c#L248)), and its sound goes through jo's own driver. The window's size is O-18. |
| CD audio takes every WAV in the project folder, in no set order | [2022-02-01](https://discord.com/channels/531844227655532554/540356852773552135/938112105754808361), [2024-03-25](https://discord.com/channels/531844227655532554/540356852773552135/1221663696527425628) | The WAVs of `JO_CD_AUDIO_DIR`, in alphabetical order ([`jo_engine_makefile:37`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L37)). The cue has the 2-second gaps ([`JoEngineCueMaker.c:261`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/JoEngineCueMaker.c#L261)) asked for in [2022-01-18](https://discord.com/channels/531844227655532554/540356852773552135/933024343808675910). |
| Projects must sit inside jo's tree; no sources in subfolders; no LTO | [2022-10-05](https://discord.com/channels/531844227655532554/540356852773552135/1027243720778719293), [2019-09-18](https://discord.com/channels/531844227655532554/540356852773552135/623822513494818838), [2019-12-08](https://discord.com/channels/531844227655532554/540356852773552135/653216378676838400) | `JO_ENGINE_SRC_DIR` ([`jo_engine_makefile:5`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L5)) and `-flto` ([`jo_engine_makefile:491`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L491)). circuit-breaker builds from `src/game/`. |
| `.bss` not cleared; low work RAM filled with `0xDEADBEEF` | [2025-07-28](https://discord.com/channels/531844227655532554/540356852773552135/1399292136192606328), [2021-07-29](https://discord.com/channels/531844227655532554/540356852773552135/870187227584548865) | `start.S` clears `.bss` ([`start.S:74`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/start.S#L74)). The `0xDEADBEEF` fill is now a stack guard, in test builds only ([`core.c:345`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L345)). |
| PAL by default | [2021-02-20](https://discord.com/channels/531844227655532554/540356852773552135/812621649944772608) | NTSC unless `JO_NTSC = 0` ([`jo_engine_makefile:351`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L351)). |
| `jo_malloc`: fragmentation only grows; `goto`s; clashes with libc `malloc` | [2019-08-09](https://discord.com/channels/531844227655532554/540356852773552135/609336615147667507), [2026-09-11](https://discord.com/channels/531844227655532554/540356852773552135/1547765054324215949), [2022-01-22](https://discord.com/channels/531844227655532554/540356852773552135/934357916906033152) | Free blocks merge with their neighbors ([`malloc.c:287`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/malloc.c#L287)), no `goto` is left, and no libc is linked (`-nostdlib`, [`jo_engine_makefile:487`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/Compiler/COMMON/jo_engine_makefile#L487)). |
| `jo_sprite_free_from()` does nothing; sprites can't be freed in any order | [2019-07-03](https://discord.com/channels/531844227655532554/540356852773552135/596020334965030913), [2023-12-26](https://discord.com/channels/531844227655532554/540356852773552135/1189300071595004054) | It frees the sprites from an id to the last one ([`sprites.c:628`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/sprites.c#L628)). Freeing in any order isn't possible: it's a stack, by design. |
| No 1 MB or 4 MB RAM cart | [2021-02-24](https://discord.com/channels/531844227655532554/540356852773552135/814035737606488096), [2023-05-09](https://discord.com/channels/531844227655532554/540356852773552135/1105321816580431872) | The cart's banks join the heap ([`core.c:366`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/core.c#L366)). [Issue #70](https://github.com/johannes-fetz/joengine/issues/70) closed on 2023-05-13. |
| An animation reserves the maximum frame count | [2024-01-27](https://discord.com/channels/531844227655532554/540356852773552135/1200728989019422740), [2024-08-30](https://discord.com/channels/531844227655532554/540356852773552135/1278926501131325512) | An animation is a run of sprite ids: a first id and a count ([`sprite_animator.h:54`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/sprite_animator.h#L54)). |
| What unit delta time is in; what `jo_core_exit_to_multiplayer()` does | [2022-07-10](https://discord.com/channels/531844227655532554/540356852773552135/995783213496676383), [2026-02-26](https://discord.com/channels/531844227655532554/540356852773552135/1476517138826133576) | Fixed-point seconds ([`time.h:133`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/time.h#L133)). The Boot ROM's routine, also run when the lid opens ([`core.h:345`](https://github.com/johannes-fetz/joengine/blob/069b9a4440b93793bb6d858b77efdfa6591c43ca/jo_engine/jo/core.h#L345)). |

**Strengths people cited (keep them working):**

- The `.cue` gets the pregap and postgap right, so CD audio timing is correct on hardware ([2025-07-31](https://discord.com/channels/531844227655532554/540356852773552135/1400353222480363560)). Sonic Z-Treme used jo's cue maker ([2022-02-01](https://discord.com/channels/531844227655532554/540356852773552135/938112811589075074)).
- The exception handler beats KOS's ([2024-01-27](https://discord.com/channels/531844227655532554/540356852773552135/1200698513173008444)).
- `time.c` is a good reference ([2024-12-07](https://discord.com/channels/531844227655532554/540356852773552135/1315055658860806174)).
- Backup and Cinepak support are what SRL still lacks ([2025-10-11](https://discord.com/channels/531844227655532554/540356852773552135/1426617334600302612)).
- Hi-res interlaced runs fine ([2025-07-29](https://discord.com/channels/531844227655532554/540356852773552135/1399620757075787807)).
- jo's real value is the workflow: setup, build and CD image ([2021-08-18](https://discord.com/channels/531844227655532554/540356852773552135/877496986864091177)).

---

## 3. Saturn facts from the channel

Each fact is followed by *what it means for circuit-breaker*.

### VDP1: fill rate and clipping

- **VDP1 reads every texel of a row,** however short the line it draws; HSS reads every other texel ([2026-11-26](https://discord.com/channels/531844227655532554/540356852773552135/1575646346122108989), StrikerX3, Ymir's author).
  - **The rule:** never draw spans narrower than the texture is wide, or half as wide with HSS ([2026-11-26](https://discord.com/channels/531844227655532554/540356852773552135/1575641979780472924), [2026-11-26](https://discord.com/channels/531844227655532554/540356852773552135/1575645166956453999)).
  - Vertical shrink is cheaper than horizontal, because whole texture lines can be skipped ([2026-11-26](https://discord.com/channels/531844227655532554/540356852773552135/1575659594351513771)).
  - HSS halves the cost but doesn't remove it ([2025-07-24](https://discord.com/channels/531844227655532554/540356852773552135/1397968454379896862)), and it reduces aliasing too ([2025-02-13](https://discord.com/channels/531844227655532554/540356852773552135/1339389177657032714), [2025-02-13](https://discord.com/channels/531844227655532554/540356852773552135/1339397582253854731)).
  - *circuit-breaker:* distant walls, trails and drones are exactly this case. Keep HSS on (jo's default) and use mipmaps (`jo_3d_set_texture_mipmaps`).
- **Emulators don't model the cost of shrinking at all,** and real VDP1 lines cost more ([2026-11-24](https://discord.com/channels/531844227655532554/540356852773552135/1574920572415119552)).
  - *circuit-breaker:* treat Mednafen frame times for far geometry as optimistic, and add a "far view" case to `docs/HARDWARE_TESTS.md` §3.
- **Line count dominates when shrinking; fill dominates for large or untextured polygons.** Choosing a texture's orientation at draw time, to cut the line count, helped AJBats' Tomb Raider port ([2026-11-24](https://discord.com/channels/531844227655532554/540356852773552135/1574912591443267606), [2026-11-24](https://discord.com/channels/531844227655532554/540356852773552135/1574917589954601012), [2026-11-25](https://discord.com/channels/531844227655532554/540356852773552135/1574973392065400995)).
- **Preclipping:**
  - Turn it off for polygons that stay inside the screen.
  - Keep the vertex 0 → vertex 3 edge (the "left porch") on screen, since lines that start off screen are expensive ([2024-10-15](https://discord.com/channels/531844227655532554/540356852773552135/1295647432650264710), [2024-10-15](https://discord.com/channels/531844227655532554/540356852773552135/1295649439154700339), [2023-08-02](https://discord.com/channels/531844227655532554/540356852773552135/1136217692039286784)).
  - Commands entirely off screen still cost VDP1 time, so cull on the CPU ([2025-05-21](https://discord.com/channels/531844227655532554/540356852773552135/1374640636501819412)).
  - Preclipping reverses the texture read direction, which matters for end codes and flips ([2025-06-05](https://discord.com/channels/531844227655532554/540356852773552135/1380212370030198794)).
  - *circuit-breaker:* jo now handles the first point. `src/game/view_cull.c` is the right place for the last two.
- **Z-sorting uses one Z per command** ([2021-09-12](https://discord.com/channels/531844227655532554/540356852773552135/886663881458589736)). Non-planar quads render curved ([2019-05-05](https://discord.com/channels/531844227655532554/540356852773552135/574407511101407272)).
- **A blur effect:** draw a half-transparent black rectangle instead of clearing the framebuffer ([2023-10-16](https://discord.com/channels/531844227655532554/540356852773552135/1163370108064907344)).
- **Budget:** a fighting game at 60 fps draws 800 to 1,000 quads; one jo user measured about 400 unscaled sprites before slowdown ([2025-05-21](https://discord.com/channels/531844227655532554/540356852773552135/1374611210053484586)).

### VDP2: VRAM, cycle patterns, color RAM

- **How the VRAM banks are shared:**
  - Each VDP2 render cycle fetches from the 4 VRAM banks, and the cycle pattern decides which layer reads which bank at each step ([2025-11-25](https://discord.com/channels/531844227655532554/540356852773552135/1442733318964510770)).
  - The CPU's access depends on the cycle patterns, RAMCTL and which layers are on.
  - An RBG layer locks the CPU out of its banks ([2025-09-20](https://discord.com/channels/531844227655532554/540356852773552135/1418943866433835129)).
- **CPU writes to VDP2 VRAM run about as fast as HWRAM,** if every free timing slot is given to the CPU (thanks to a write buffer). Group writes into 32-bit words. VDP1 VRAM is always slower ([2025-12-11](https://discord.com/channels/531844227655532554/540356852773552135/1448619504388145274)).
  - *circuit-breaker:* `floor_fade_vdp2.c` writes its own per-line tables. Pack them into 32-bit writes, and DMA them at VBLANK where possible.
- **Hi-res has half the timing slots** ([2026-05-29](https://discord.com/channels/531844227655532554/540356852773552135/1510050797105319946)).
- **8 bpp hi-res cells that span banks A and B** need the same timings on both banks, or they show an offset or corruption on hardware ([2025-09-02](https://discord.com/channels/531844227655532554/540356852773552135/1412319855792750592)).
- **Partitioned banks** need `0xF` (no access) on both halves before the CPU can use `0xE` ([2025-08-12](https://discord.com/channels/531844227655532554/540356852773552135/1404835317609136218)).
- **A tile repeated across the screen** means RAMCTL or the cycle pattern is wrong. Mednafen's debugger and Kronos' VDP2 window show these registers ([2025-08-09](https://discord.com/channels/531844227655532554/540356852773552135/1403627140984864829), [2025-08-09](https://discord.com/channels/531844227655532554/540356852773552135/1403631846755012698)). When VDP2 looks broken in Mednafen but fine in Kronos, check those registers and the color modes ([2026-07-27](https://discord.com/channels/531844227655532554/540356852773552135/1531096653057233117)).
- **References:** Sega's technical bulletins in [Sattechs.pdf](https://antime.kapsi.fi/sega/files/Sattechs.pdf): #13 VRAM bank splitting, #24 changing resolution, #SOA-6 the cycle pattern registers ([2026-05-30](https://discord.com/channels/531844227655532554/540356852773552135/1510178553457541231)).
- **Map cells never written show garbage on hardware** but black in emulators ([2021-12-22](https://discord.com/channels/531844227655532554/540356852773552135/923308726163767347)).
  - *circuit-breaker:* clear every VDP2 map we use, not only the visible part.
- **Mednafen mishandles 352/704-pixel widths** ([2026-11-02](https://discord.com/channels/531844227655532554/540356852773552135/1566724693082247280)).
  - *circuit-breaker:* we test in Mednafen, so check any wide mode on a Saturn.
- **Color RAM tricks:**
  - The 64-color bank mode addresses more palettes ([2024-11-02](https://discord.com/channels/531844227655532554/540356852773552135/1302331469263540366)).
  - Color-reduction tools that ignore RGB555 waste colors ([2025-05-18](https://discord.com/channels/531844227655532554/540356852773552135/1373507202131689583)).

### CPUs, cache, memory

- **The SH-2 cache is write-through:** a write updates both the cache and RAM. It's the *other* CPU's cache that goes stale ([2025-02-19](https://discord.com/channels/531844227655532554/540356852773552135/1341583378989977600), [2021-09-26](https://discord.com/channels/531844227655532554/540356852773552135/891785847203065896)).
  - Use cache-through only for the variables known to cause trouble; purging the cache now and then is usually better ([2024-02-04](https://discord.com/channels/531844227655532554/540356852773552135/1203841586593665044), [2023-01-18](https://discord.com/channels/531844227655532554/540356852773552135/1065090201652834376)).
  - Cache-through destroyed performance for dense vertex data ([2023-01-18](https://discord.com/channels/531844227655532554/540356852773552135/1065091295028195328)).
  - Read registers through cache-through ([2023-01-25](https://discord.com/channels/531844227655532554/540356852773552135/1067754611756249088)).
  - A slave vertex bug was fixed by a cache-through address ([2021-01-14](https://discord.com/channels/531844227655532554/540356852773552135/799176724691812362)).
  - *circuit-breaker:* `tube_glow.c:144` and `utils/perf.c:66` read cache-through on purpose. jo purges the cache after `jo_core_wait_for_slave()` (`slave.c`), so anything the slave writes for the master is fine once that call returns.
- **The master's polling slows the slave:** see O-4. *circuit-breaker:* do master-only work before `jo_core_wait_for_slave()`, not after.
- **Split arrays of independent items across both SH-2s for about 2×** ([2021-01-25](https://discord.com/channels/531844227655532554/540356852773552135/803215306084057149)). Put the slave's private hot variables in on-chip RAM ([2021-09-26](https://discord.com/channels/531844227655532554/540356852773552135/891778374098366465)).
- **GCC doesn't use the SH-2's hardware divider for `/`:** use `jo_int_div()` / `jo_fixed_div()` ([2025-02-04](https://discord.com/channels/531844227655532554/540356852773552135/1336222433140670544), [2025-01-09](https://discord.com/channels/531844227655532554/540356852773552135/1326725145401757706)).

### DMA and the CD

- **SCU DMA limits:** see O-8. `jo_dma_copy()` uses the SH-2 DMA controller instead.
- **The BIOS starts the boot file after a fixed delay,** so a small first file doesn't shorten the SEGA logo ([2021-02-24](https://discord.com/channels/531844227655532554/540356852773552135/814179989611741214)).
- **Reading sectors one at a time is slow.** One idea: store tile data on the disc in both row and column order, for scrolling ([2022-06-15](https://discord.com/channels/531844227655532554/540356852773552135/986520062057906216)).
- **The CD block's buffer RAM can hold streamed or decompressed data,** if you're desperate ([2026-07-24](https://discord.com/channels/531844227655532554/540356852773552135/1530073165940789390), [2026-07-24](https://discord.com/channels/531844227655532554/540356852773552135/1530134960394997871)).
- **The SCU DSP can read the CD block's FIFO directly** ([2026-12-07](https://discord.com/channels/531844227655532554/540356852773552135/1579491146554417274), [2026-12-07](https://discord.com/channels/531844227655532554/540356852773552135/1579506715169263727), [2026-12-07](https://discord.com/channels/531844227655532554/540356852773552135/1579507152698220655)).
- **CD block reverse engineering:** [LysergicWarp/Sega-Saturn-CDblock-Reverse-Engineering-Documentation](https://github.com/LysergicWarp/Sega-Saturn-CDblock-Reverse-Engineering-Documentation) ([2026-11-22](https://discord.com/channels/531844227655532554/540356852773552135/1574033218922090626)).
- **Ymir's CD block emulation is a weak spot,** both HLE and LLE ([2026-09-28](https://discord.com/channels/531844227655532554/540356852773552135/1554099553609977887)). Emulators are generally unreliable for the CD block and VDP write timing ([2026-09-30](https://discord.com/channels/531844227655532554/540356852773552135/1554964980825333853)).
  - *circuit-breaker:* `docs/CD_BLOCK.md`. Prove CD code on a Saturn, not only in Ymir.
- **A failed CD read once showed up as "Unsupported 84 bits TGA",** on setups without fast boot ([2021-01-13](https://discord.com/channels/531844227655532554/540356852773552135/798806297277497364), [2021-01-13](https://discord.com/channels/531844227655532554/540356852773552135/798806549728198696)). jo now retries reads (`JO_READ_RETRY_COUNT`, `fs.c`).

### Audio

- CD audio is expected at 44.1 kHz ([2019-11-17](https://discord.com/channels/531844227655532554/540356852773552135/645721104585064450)).
- Keep whole sounds in sound RAM rather than streaming them ([2019-02-07](https://discord.com/channels/531844227655532554/540356852773552135/542886046585716736)).
- Ponesound guide: [Getting started with ponesound](https://segaxtreme.net/threads/getting-started-with-ponesound.25486/) ([2025-07-28](https://discord.com/channels/531844227655532554/540356852773552135/1399272686185877626)). SRL's PCM code is worth cross-checking: [srl_sound.hpp](https://github.com/ReyeMe/SaturnRingLib/blob/main/saturnringlib/srl_sound.hpp#L304) ([2025-08-08](https://discord.com/channels/531844227655532554/540356852773552135/1403418749779841134)).

### Test on hardware: what emulators get wrong

- **What to test:**
  - Shrink cost ([2026-11-24](https://discord.com/channels/531844227655532554/540356852773552135/1574920572415119552)).
  - Near-plane clipping ([2024-04-23](https://discord.com/channels/531844227655532554/540356852773552135/1232423828697780325)).
  - Unwritten map cells ([2021-12-22](https://discord.com/channels/531844227655532554/540356852773552135/923308726163767347)).
  - The CD block and VDP write cycles ([2026-09-30](https://discord.com/channels/531844227655532554/540356852773552135/1554964980825333853)).
  - VDP1 software blending ([2026-09-24](https://discord.com/channels/531844227655532554/540356852773552135/1552595547704139796)).
  - 352/704 widths in Mednafen ([2026-11-02](https://discord.com/channels/531844227655532554/540356852773552135/1566724693082247280)).
- **Tools:**
  - mednafenSSDev, Ced's Mednafen fork for development ([2026-02-20](https://discord.com/channels/531844227655532554/540356852773552135/1474421689327812608)).
  - Kronos' memory dumps and VDP2 viewer ([2025-10-21](https://discord.com/channels/531844227655532554/540356852773552135/1430076840541950024), [2026-08-22](https://discord.com/channels/531844227655532554/540356852773552135/1540780509934919740)).
  - willll's [ftx](https://github.com/willll/ftx) ([2025-11-28](https://discord.com/channels/531844227655532554/540356852773552135/1443788585336574034)).
  - [saturn-docker](https://github.com/willll/saturn-docker) (jo + yaul + SRL) ([2025-03-30](https://discord.com/channels/531844227655532554/540356852773552135/1355895511856578704)).

---

## 4. Community code to learn from

- ReyeMe:
  - [jo-engine-demos](https://github.com/ReyeMe/jo-engine-demos), with [blur](https://github.com/ReyeMe/jo-engine-demos/tree/main/demo%20-%20blur) and [render to image](https://github.com/ReyeMe/jo-engine-demos/tree/main/demo%20-%20render%20to%20image) ([2025-12-22](https://discord.com/channels/531844227655532554/540356852773552135/1452756177979965618), [2025-01-31](https://discord.com/channels/531844227655532554/540356852773552135/1334991932174372994)).
  - [TankGame](https://github.com/ReyeMe/TankGame-Jo-Saturn): its [model loader](https://github.com/ReyeMe/TankGame-Jo-Saturn/blob/main/modelLoader.c#L36) and [moving AABB collisions](https://github.com/ReyeMe/TankGame-Saturn/blob/main/collisions.c#L18) ([2023-10-16](https://discord.com/channels/531844227655532554/540356852773552135/1163573744976003162), [2021-08-31](https://discord.com/channels/531844227655532554/540356852773552135/882142901675646987)).
  - [ClothDemo](https://github.com/ReyeMe/ClothDemo-Jo-Saturn) ([2026-02-13](https://discord.com/channels/531844227655532554/540356852773552135/1472019091278794792)).
  - [SkyBlaster's analog pad code](https://github.com/ReyeMe/SkyBlaster-Saturn/blob/main/analogPad.c) ([2023-02-26](https://discord.com/channels/531844227655532554/540356852773552135/1079481957928419338)).
  - [ModelConverter](https://github.com/ReyeMe/ModelConverter-linux), with textures ([2026-02-08](https://discord.com/channels/531844227655532554/540356852773552135/1470049326565949623)).
- robertoduarte:
  - A [more accurate trig implementation](https://github.com/robertoduarte/ss_dev/blob/master/Trigonometry/src/Trigonometry.c) ([2024-08-27](https://discord.com/channels/531844227655532554/540356852773552135/1278141395810386070)).
  - SatMalloc, in [ss_dev](https://github.com/robertoduarte/ss_dev) ([2021-09-24](https://discord.com/channels/531844227655532554/540356852773552135/890969710504579132)).
  - [yaul-win64](https://github.com/robertoduarte/yaul-win64/releases/tag/v0.2.0-2023.03.29) ([2023-03-30](https://discord.com/channels/531844227655532554/540356852773552135/1090943049707823115)).
- A [Saturn-to-Saturn serial link demo for jo](https://github.com/slinga-homebrew/joengine-serial/tree/master/Samples/demo%20-%20serial%20link) ([2025-08-25](https://discord.com/channels/531844227655532554/540356852773552135/1409365181167042642)).
- A [Tiled CSV → .map converter](https://github.com/b1tsh1ft3r/tile2map) ([2020-10-21](https://discord.com/channels/531844227655532554/540356852773552135/768291615293833226)).
- A [SEQ/TON sample for SRL](https://github.com/Frogbull/SaturnRingLib/tree/main/Samples/Sound%20-%20SEQ) ([2026-01-20](https://discord.com/channels/531844227655532554/540356852773552135/1463108847542468775)).
- An [explanation of the JO_480p option](https://segaxtreme.net/threads/jo-engine-jo_480p-makefile-option.24590/post-178040) ([2024-09-27](https://discord.com/channels/531844227655532554/540356852773552135/1289185307396276337)).
- Emerald Nova's [getting-started guide](https://emeraldnova.com/shrec/joengine000.php) ([2021-08-02](https://discord.com/channels/531844227655532554/540356852773552135/871771383439437824)).
- The [out-of-memory thread on sprite animation](https://segaxtreme.net/threads/joengine-out-of-mem-trying-to-import-a-tekken-2-texture-char.25650/post-186138) ([2024-08-30](https://discord.com/channels/531844227655532554/540356852773552135/1278921843192893461)).

---

## How this was made, and its limits

- **What was read:**
  - All 1,830 results of Discord's search `in:saturn-dev jo engine` (74 pages, 2019-02 to 2026-12). Two empty pages were refilled with a date-bounded search.
  - **Added on 2026-12-09:** all 3,890 results of `in:saturn-dev jo` (156 pages) and all 420 of `in:saturn-dev joengine`, skipping what the first search had covered. Discord's search stopped twice when paged fast; searches bounded by date (`before:`) filled the gaps. One thread was opened for context: the BIN loader ([2026-09-23](https://discord.com/channels/531844227655532554/540356852773552135/1552435706394050561)).
  - Targeted searches: fork, cache through, real hardware emulator, shrink, preclipping, sectors loading, cd block, cycle pattern, scu dma.
  - Read in Discord's search view, in the browser, without API calls.
- **What was not read:** the channel scrolled message by message (294,568 messages in all; about 6,100 matched the searches). Talk that names neither jo nor those topics can be missing.
- **The dates:** each date shown is computed from its message ID.
- **The checks:** each status was set by reading the source at `069b9a4`, not by running it. Items marked **Re-test** need a run, ideally on a Saturn.
- **GitHub:** at the time of writing the repo has two open issues, [#114](https://github.com/johannes-fetz/joengine/issues/114) and [#115](https://github.com/johannes-fetz/joengine/issues/115) (both ours). PR #67, PR #94, issue #60 and issue #12 are all closed or merged. The issues the channel cites are closed too: #23 (2020), #68 and #70 (2023), #28 and #72 (2026). PR #47 was merged in 2020, and PR #67 (ours) on 2023-01-07.
- **Before posting any of this upstream:**
  - Search the repo's issues again.
  - Follow the "issue first for a design question" rule from `docs/UPSTREAM_DRAFTS.md`.
  - Only discussion #117 has been posted: the list of open points, asking which the author wants as issues. No issue has been opened from this doc yet.
