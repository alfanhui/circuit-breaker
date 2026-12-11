"""
Generates York textures (src/game/york.h, src/york_draw.c): York at night, in the
rain, in a few small pictures. The doc's "simple textures: red brick, limestone fronts, grey cobbles"
(the user, 2026-12-08), and more for the street to read as a street (its third pass, the user: "Do
all 5 items, as well as shrinking the cobble slabs to stones"):

  COBL   64 x 64   small grey setts, wet: Micklegate, its squares, the bridge's foot, the bridge
  STAITH 32 x 32   Queen's Staith's York stone flags, wet
  BRICK, LIME, CREAM, BLUE, GEORG, TUDOR   32 x 40   one bay of a front each (red brick, limestone
         blocks, painted render: its tint each house's own, Georgian brick in Flemish bond under
         its gauged brick window head, timber-framed), a sash
         window in the same place in each (x 9..22, y 7..30: york.c's window_box); the same
         lit (..L), and holed (..H: the window cut out, 32 bits, see-through there: near you, its
         glass set back behind it)
  SHOP   32 x 28   a shop's window, shut: dark, its transom, the stall riser under it (its fascia's
         a face of its own over it, each shop's own paint: york.c)
  PAVE   32 x 64   a pavement's flags, wet, its granite kerbstones down one side (the road's)
  GRIME  64 x 12   weeds and grime along a stall riser's foot, see-through but for them (32 bits)
  GRATE   8 x 16   a drain's grate in the gutter
  ASHLR  32 x 32   limestone blocks: the bridge's sides, the quays', a raised pavement's wall, steps
  WIN, WINL  16 x 24   a window's glass, dark or lit, set back in its front
  DOOR, DOORL  16 x 32   a front door (light grey: its paint the face's tint), a lit doorway
  GABLE  32 x 32   a gable's limewash and barge boards (tinted its front's way)
  RAIL   64 x 16   iron railings, see-through between (32 bits)
  WALLS  32 x 64   magnesian limestone, floodlit, an arrow loop: Micklegate Bar, the city walls,
         Holy Trinity's tower
  HANG1, HANG2  32 x 24   hanging signs: a ship, a key
  KIOSK  16 x 40   a K6 phone box's side at night: its red, the TELEPHONE sign's opal glass lit, its
         glazing (3 across, 8 up) lit from inside, the telephone's shape through it, its plinth
  BIN     8 x 24   a cast iron litter bin's side (one of six round it): fluted black, its slot, a gold band
  BIKE   40 x 24   a bicycle side on (see-through but for it): its frame light grey (each one's paint
         its tint, as a door's)
  PUDDL  40 x 28   rain lying on the cobbles, water and nothing more (drawn half see-through: the
         stones show through it), its meniscus, the drops' rings spreading; PUDL1..5 its next
         frames, the rings further on (drawn in turn, after the fronts' holed ones)
  NEWS   16 x 16   the litter (see-through): a newspaper's sheet, its print, a corner torn
  PACK    8 x  8   a crisp packet, crumpled foil
  LEAF    8 x  8   a fallen leaf
  GLOW   32 x 32   a lamp's halo in the rain: its warm light thinning out (a 4 x 4 ordered dither) to
         its edge, drawn half see-through over the lantern (VDP1 blends at half only)
  SHADW  32 x 16   the ground's shadow under someone: near black, thinning out to its edge, drawn
         half see-through (the stones under it halved)
  ROAD, ROADJ  32 x 32   the far bank's road, wet: its centre line, double yellow lines along both
         edges (ROADJ, at a side street's mouth: none on the houses' side)
  ZIG    32 x 32   a crossing's approach: its zigzags, the warning line, the stop line
  CROSS  16 x 32   the crossing: its lines of studs
  BUSBX  64 x 32   a bus stop's box along the houses' kerb, BUS STOP in it
  GIVE   32 x 32   a side street's mouth: its give way lines and triangle
  SIGNL   8 x 24   a traffic signal's head, on green
  PUFFN  16 x 24   the crossing's box at the kerb: its red man lit, its push button
  BUSFL  24 x 26   a bus stop's flag
  ZONE   48 x 54   Micklegate's PEDESTRIAN ZONE sign: no motor vehicles 10.30 am - 5 pm, except loading
  PARK   32 x 32   a parking sign: P, PERMIT HOLDERS
  N_...  64 x  9   the streets' name plates, black on white (york.h's YORK_LOOK_NAME_...)

All in three files on the disc, each read once (jo_sprite_add_tga_tileset: a file read each, where 34
took seconds going into the town), where each texture is in src/york_atlas.h: those of 14 colours or
fewer (VDP1's 15 bits a colour; see-through counted as one) in cd/YK_TOWN4.BIN, 4 bits a texel with
their own colour lookup tables (four_bits: a quarter of VDP1's memory, the same look); the rest in
two pictures, cd/YK_TOWN.TGA (24 bits) and cd/YK_TOWNA.TGA (the see-through ones, 32 bits), each a
tile of one. In 24 bits the town left 600 bytes of VDP1's texture memory free (its readout,
2026-12-10): the people's faces needed room.

And the rain's clouds, a picture of their own for VDP2 (cd/YK_SKY.TGA, 512 x 96 on the screen, stored
turned as VDP2's layers take it, 8 bits: sky() at the end, the user, 2026-12-10: "If its raining, we need some form of clouds in sky").

A bay is 128 across and a storey ~140 up (york.c), so 32 x 40 keeps its shape. VDP1 maps the
whole picture over each face, so each face is one bay: the windows land where the bays are. These
stand in until the textures come from our own photographs of the street (the doc's "Built from
life"). 24-bit (jo's 8-bit sprites share one palette: make_wall.py has why); 2-2.5 KB each in VDP1.

Their colours as a heritage street's are, weathered and at dusk: brick a brown red, render off-white,
doors and signs in muted paint (the user, 2026-12-09: "the shop's doors are too colourful - reds,
greens, oranges, The whole colour pallet needs to be adjusted to be more realistic").

Usage (from the project folder):  python tools/make_york.py
"""
import math
import random
import struct


def write_tga(filename, rows):
    # 24 bits a pixel, or 32 (r, g, b, alpha) with its alpha
    height, width = len(rows), len(rows[0])
    alpha = len(rows[0][0]) == 4
    pixels = bytearray(c for row in reversed(rows) for colour in row
                       for c in (colour[2], colour[1], colour[0]) + tuple(colour[3:]))
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32 if alpha else 24, 8 if alpha else 0)
    with open(filename, 'wb') as f:
        f.write(header + pixels)
    print(f'{filename}: {width}x{height}, {width * height * 2} bytes in VDP1')


def clamp(c):
    return tuple(max(0, min(255, int(round(v)))) for v in c)


def shade(c, k):
    return clamp(tuple(v * k for v in c))


def jitter(rng, c, amount):
    d = rng.uniform(-amount, amount)
    return clamp(tuple(v + d for v in c))


def blank(width, height, colour):
    return [[colour for _ in range(width)] for _ in range(height)]


def cobbles():
    # Granite setts, wet: small stones (a tile's 120 x 128: a stone ~9 x 7, ~20 x 16 cm) in courses
    # across the street, each course its own run of lengths round the tile (it wraps: the tiles meet)
    rng = random.Random(11)
    rows = blank(64, 64, (30, 32, 36))
    for course in range(16):
        v0 = course * 4
        u = rng.randrange(0, 6)
        while u < 64 + 6:
            length = rng.choice((4, 5, 5, 6))
            tone = jitter(rng, rng.choice(((80, 82, 88), (74, 74, 78), (86, 82, 78), (66, 70, 78))), 12)
            if rng.random() < 0.12:
                tone = shade(tone, 0.7)  # a sunk one, a puddle on it
            for v in range(v0, v0 + 3):
                for k in range(length - 1):
                    x = (u + k) % 64
                    c = tone
                    if v == v0:
                        c = shade(tone, 1.22)  # the wet sheen along its top
                    elif v == v0 + 2 or k == length - 2:
                        c = shade(tone, 0.8)
                    rows[v][x] = jitter(rng, c, 3)
            u += length
    # The lamps' light caught in a few wet joints
    for _ in range(20):
        u, v = rng.randrange(64), rng.randrange(16) * 4 + 3
        rows[v][u] = (58, 60, 66)
    return rows


def staith():
    # Queen's Staith's flags: York stone (a grey-brown sandstone) in courses of long slabs, wet, their
    # joints dark, a sheen along each one's edge from the lamps
    rng = random.Random(23)
    rows = blank(32, 32, (34, 32, 30))
    for course in range(4):
        y0 = course * 8
        u = rng.randrange(0, 10)
        while u < 32 + 10:
            length = rng.choice((9, 11, 13))
            tone = jitter(rng, rng.choice(((92, 86, 76), (84, 80, 74), (100, 92, 80), (78, 76, 72))), 8)
            for v in range(y0, y0 + 7):
                for k in range(length - 1):
                    x = (u + k) % 32
                    c = tone
                    if v == y0:
                        c = shade(tone, 1.18)
                    elif v == y0 + 6 or k == length - 2:
                        c = shade(tone, 0.82)
                    rows[v][x] = jitter(rng, c, 4)
            u += length
    # Water lying in a few hollows, a glint in it
    for cx, cy, r in ((7, 11, 3), (23, 26, 2)):
        for y in range(32):
            for x in range(32):
                if (x - cx) ** 2 + ((y - cy) * 1.6) ** 2 <= r * r:
                    rows[y][x] = (40, 42, 46)
        rows[cy][cx - 1] = (96, 98, 104)
    return rows


# A front's window, in every front the same place (york.c's window boxes stand behind it there)
WINDOW_X0, WINDOW_X1, WINDOW_Y0, WINDOW_Y1 = 9, 22, 7, 30
LIT_GLASS = (204, 166, 104)


def sash(rows, x0, y0, x1, y1, frame, glass, lit):
    # A sash window: its frame, two panes up and down, glazing bars; lit, a curtain drawn each side
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            edge = x in (x0, x1) or y in (y0, y1) or y == (y0 + y1) // 2 or x == (x0 + x1) // 2
            c = glass
            if lit and (x - x0 <= 2 or x1 - x <= 2):
                c = (110, 82, 62)  # the curtains, the light through them
            elif lit:
                c = shade(glass, 1.0 - 0.25 * (y - y0) / (y1 - y0))
            rows[y][x] = frame if edge else c


def window(rows, frame, glass, sill, lit=False):
    # The front's sash window, a sill under it
    x0, x1, y0, y1 = WINDOW_X0, WINDOW_X1, WINDOW_Y0, WINDOW_Y1
    sash(rows, x0, y0, x1, y1, frame, LIT_GLASS if lit else glass, lit)
    for x in range(x0 - 1, x1 + 2):
        rows[y1 + 1][x] = sill
        rows[y1 + 2][x] = shade(sill, 0.6)


def brick(lit=False):
    rng = random.Random(5)
    mortar = (80, 74, 68)
    rows = blank(32, 40, mortar)
    for course in range(10):
        y0 = course * 4
        offset = 4 if course % 2 else 0
        for b in range(-1, 5):
            tone = jitter(rng, (112, 64, 50), 14)
            for y in range(y0, y0 + 3):
                for x in range(b * 8 + offset, b * 8 + offset + 7):
                    if 0 <= x < 32:
                        rows[y][x] = jitter(rng, tone, 5)
    window(rows, (190, 186, 172), (18, 22, 30), (150, 146, 136), lit)
    # A stone lintel over it
    for x in range(8, 24):
        rows[5][x] = (150, 146, 136)
        rows[6][x] = (130, 126, 118)
    return rows


def ashlar(width, height, rng):
    # Limestone blocks in courses, their joints
    rows = blank(width, height, (88, 84, 74))
    for course in range(height // 5 + 1):
        y0 = course * 5
        offset = 6 if course % 2 else 0
        for b in range(-1, width // 12 + 2):
            tone = jitter(rng, (140, 134, 116), 10)
            for y in range(y0, min(height, y0 + 4)):
                for x in range(b * 12 + offset, b * 12 + offset + 11):
                    if 0 <= x < width:
                        rows[y][x] = jitter(rng, tone, 4)
    return rows


def lime(lit=False):
    rng = random.Random(7)
    joint = (88, 84, 74)
    rows = blank(32, 40, joint)
    for course in range(8):
        y0 = course * 5
        offset = 6 if course % 2 else 0
        for b in range(-1, 3):
            tone = jitter(rng, (140, 134, 116), 10)
            for y in range(y0, y0 + 4):
                for x in range(b * 12 + offset, b * 12 + offset + 11):
                    if 0 <= x < 32:
                        rows[y][x] = jitter(rng, tone, 4)
    window(rows, (210, 206, 194), (16, 20, 28), (110, 106, 94), lit)
    return rows


def render(colour, lit=False):
    rng = random.Random(9)
    rows = [[jitter(rng, colour, 4) for _ in range(32)] for _ in range(40)]
    # Rain streaks down from the sills and the eaves
    for x in (3, 10, 21, 28):
        for y in range(0, 40):
            if rng.random() < 0.6:
                rows[y][x] = shade(rows[y][x], 0.88)
    window(rows, (232, 230, 222), (14, 18, 26), shade(colour, 0.8), lit)
    return rows


def georgian(lit=False):
    # Georgian brick (Micklegate's grander fronts): soft orange-red handmade bricks in Flemish bond
    # (each course a stretcher, a header, in turn: the headers over the stretchers' middles), a white
    # painted six-over-six sash under a gauged brick flat arch (rubbed brick, lighter, its joints
    # fanned), a stone sill
    rng = random.Random(31)
    mortar = (96, 88, 78)
    rows = blank(32, 40, mortar)
    for course in range(10):
        y0 = course * 4
        u = -5 if course % 2 else 0
        k = 0
        while u < 32:
            length = 7 if k % 2 == 0 else 3
            tone = jitter(rng, (128, 70, 48) if length == 7 else (104, 56, 42), 12)
            for y in range(y0, y0 + 3):
                for x in range(u, u + length - 1):
                    if 0 <= x < 32:
                        rows[y][x] = jitter(rng, tone, 4)
            u += length
            k += 1
    x0, x1, y0, y1 = WINDOW_X0, WINDOW_X1, WINDOW_Y0, WINDOW_Y1
    frame = (214, 210, 200)
    sash(rows, x0, y0, x1, y1, frame, LIT_GLASS if lit else (14, 18, 26), lit)
    # Its glazing bars: six panes a sash (three across, two up)
    middle = (y0 + y1) // 2
    for y in range(y0, y1 + 1):
        for x in (x0 + (x1 - x0) // 3, x0 + 2 * (x1 - x0) // 3):
            rows[y][x] = frame
    for y in ((y0 + middle) // 2, (middle + y1) // 2):
        for x in range(x0, x1 + 1):
            rows[y][x] = frame
    # The gauged brick head over it, its joints fanned out from the window's middle
    for y in range(y0 - 3, y0):
        for x in range(x0 - 2, x1 + 3):
            fan = (x - (x0 + x1) / 2) * (1 + 0.25 * (y0 - y))
            rows[y][x] = (150, 92, 64) if int(round(fan)) % 3 else (118, 76, 58)
    for x in range(x0 - 1, x1 + 2):
        rows[y1 + 1][x] = (150, 146, 136)
        rows[y1 + 2][x] = (90, 88, 82)
    return rows


def tudor(lit=False):
    # Timber-framed (the town's oldest fronts): limewashed panels, black oak posts, rails and braces,
    # leaded lights in the window
    rng = random.Random(37)
    rows = [[jitter(rng, (176, 170, 150), 5) for _ in range(32)] for _ in range(40)]
    oak = (26, 22, 20)
    for y in range(40):
        for x in (0, 1, 30, 31):
            rows[y][x] = jitter(rng, oak, 3)
    for y in (0, 1, 4, 5, 35, 36):
        for x in range(32):
            rows[y][x] = jitter(rng, oak, 3)
    for k in range(10):
        # the braces, down from the posts' tops toward the window
        for w in range(2):
            rows[6 + k][2 + k // 2 + w] = oak
            rows[6 + k][29 - k // 2 - w] = oak
    window(rows, (60, 52, 44), (14, 18, 26), oak, lit)
    if not lit:
        for y in range(WINDOW_Y0 + 1, WINDOW_Y1):
            for x in range(WINDOW_X0 + 1, WINDOW_X1):
                if (x + y) % 4 == 0 or (x - y) % 4 == 0:
                    rows[y][x] = (40, 40, 44)  # the leads
    return rows


def holed(rows):
    # The front with its window cut out (32 bits: see-through there), for the window box behind it
    out = [[c + (255,) for c in row] for row in rows]
    for y in range(WINDOW_Y0, WINDOW_Y1 + 1):
        for x in range(WINDOW_X0, WINDOW_X1 + 1):
            out[y][x] = (0, 0, 0, 0)
    return out


def glass(lit):
    # A window box's sash, set back in its front: 16 x 24 over the window's 14 x 24
    rows = blank(16, 24, (0, 0, 0))
    sash(rows, 0, 0, 15, 23, (200, 196, 186), LIT_GLASS if lit else (16, 20, 28), lit)
    if not lit:
        # the street's lamp in the glass
        for k in range(3):
            rows[4 + k][10 - k] = (70, 72, 80)
    return rows


def door(lit):
    # A front door in its stone surround, a fanlight over it (a bay's middle half, 16 x 32): shut,
    # its paint a mid grey (each door's own colour comes from its gouraud, york_draw.c: a little
    # taken off a mid grey's a muted paint, off a light one's a bright one), or open, lit
    rng = random.Random(41 if lit else 43)
    stone = (150, 144, 128)
    rows = [[jitter(rng, stone, 5) for _ in range(16)] for _ in range(32)]
    for y in range(3, 31):
        for x in range(2, 14):
            if y < 9:
                # the fanlight: its glazing bars fanning out from its foot's middle
                bar = x == 8 or abs(x - 8) * 2 == 9 - y or y == 8
                rows[y][x] = (60, 56, 50) if bar else ((226, 200, 146) if lit else (110, 100, 80))
            elif lit:
                rows[y][x] = shade((226, 190, 136), 1.0 - 0.4 * (y - 9) / 22)
                if 5 <= x <= 6 and y > 14:
                    rows[y][x] = (90, 60, 40)  # the hall's stair rail
            else:
                c = (100, 100, 100)
                if x in (2, 13) or y == 9 or (y in (17, 18) and 3 <= x <= 12):
                    c = (70, 70, 70)  # its frame and middle rail
                elif (x in (4, 11) and (10 < y < 16 or 19 < y < 30)) or (y in (11, 15, 21, 29) and 4 <= x <= 11):
                    c = (82, 82, 82)  # its panels' mouldings
                rows[y][x] = jitter(rng, c, 3)
    if not lit:
        rows[20][11] = rows[20][12] = (196, 176, 120)  # the knob
    for x in range(16):
        rows[31][x] = (110, 106, 96)  # the step's worn edge at its foot
    return rows


def gable():
    # A gable's triangle (its top edge drawn to a point: VDP1 maps the picture onto it): limewash,
    # its bargeboards along the sloping edges, an attic window low in the middle
    rng = random.Random(47)
    rows = [[jitter(rng, (168, 164, 150), 5) for _ in range(32)] for _ in range(32)]
    for y in range(32):
        for x in (0, 1, 2, 29, 30, 31):
            rows[y][x] = (40, 34, 30)
    sash(rows, 12, 16, 19, 27, (200, 196, 186), (16, 20, 28), False)
    for x in range(11, 21):
        rows[28][x] = (120, 116, 106)
    return rows


def rail():
    # Iron railings (a raised pavement's edge), see-through between: a bar every 2 (4 units), its top
    # rail, its finials, its bottom rail; 64 x 16 on 128 x 40
    rows = [[(0, 0, 0, 0) for _ in range(64)] for _ in range(16)]
    iron = (30, 34, 32, 255)
    for x in range(0, 64, 2):
        for y in range(1, 16):
            rows[y][x] = iron
        rows[0][x] = (44, 48, 44, 255)
    for x in range(64):
        rows[2][x] = rows[3][x] = iron
        rows[14][x] = rows[15][x] = iron
    return rows


def walls():
    # Magnesian limestone, floodlit from below (warm, paler low down): the Bar, the walls, Holy
    # Trinity's tower. Its ashlar in courses, a block here and there weathered grey, and an arrow
    # loop (a cross slit, its round ends) in the middle (32 x 64 on each face)
    rng = random.Random(53)
    rows = blank(32, 64, (138, 126, 104))
    for course in range(16):
        y0 = course * 4
        u = -rng.randrange(0, 8)
        while u < 32:
            length = rng.choice((6, 7, 8, 9, 10))
            tone = jitter(rng, (196, 182, 150), 10)
            if rng.random() < 0.15:
                tone = shade(jitter(rng, (150, 148, 140), 8), 1.0)  # weathered
            for y in range(y0, y0 + 3):
                for x in range(u, u + length - 1):
                    if 0 <= x < 32:
                        rows[y][x] = jitter(rng, tone, 4)
            u += length
    # The floodlights' fall-off up it
    for y in range(64):
        k = 0.78 + 0.3 * y / 63
        for x in range(32):
            rows[y][x] = shade(rows[y][x], k)
    loop = (26, 24, 26)
    for y in range(16, 46):
        for x in (15, 16):
            rows[y][x] = loop
    for x in range(11, 21):
        rows[29][x] = rows[30][x] = loop
    for x, y in ((14, 16), (17, 16), (14, 45), (17, 45), (10, 29), (10, 30), (21, 29), (21, 30)):
        rows[y][x] = (60, 54, 48)
    return rows


def hanging(field, picture):
    # A hanging sign: its board (32 x 24), framed, a picture on it
    rows = blank(32, 24, (112, 98, 72))
    for y in range(1, 23):
        for x in range(1, 31):
            rows[y][x] = field
    for y, x in picture:
        rows[y][x] = (186, 160, 110)
    return rows


def ship():
    # a ship under sail, gold: its hull, its mast, two sails
    pts = [(17, x) for x in range(8, 25)] + [(18, x) for x in range(10, 23)] + [(y, 16) for y in range(4, 17)]
    for y in range(6, 15):
        pts += [(y, x) for x in range(17, 17 + (y - 5))]
        pts += [(y, x) for x in range(15 - (y - 5) // 2, 16)]
    return pts


def key():
    # a key, gold: its bow, its shank, its bit
    pts = [(y, x) for y in range(6, 13) for x in range(5, 12) if 5 <= (x - 8) ** 2 + (y - 9) ** 2 <= 12]
    pts += [(9, x) for x in range(11, 27)] + [(10, x) for x in range(11, 27)]
    pts += [(y, 24) for y in range(11, 16)] + [(y, 21) for y in range(11, 16)]
    return pts


def shop():
    # A shop's window and its stall riser (a bay 128 across, 112 up to its fascia: 32 x 28)
    rng = random.Random(13)
    rows = blank(32, 28, (52, 48, 42))
    # The window, dark, its transom and its middle bar, the street's lamp in it
    for y in range(1, 20):
        for x in range(2, 30):
            rows[y][x] = (64, 60, 52) if x in (2, 29, 15) or y in (1, 6) else jitter(rng, (16, 18, 22), 3)
    for k in range(6):
        rows[8 + k][5 + k] = (74, 70, 58)
    # The stall riser under it
    for y in range(20, 28):
        for x in range(32):
            rows[y][x] = (30, 26, 24) if y > 20 else (84, 78, 66)
    return rows


def pavement():
    # Flags in courses across the pavement, each course's joints offset from the last's; the kerb's
    # granite down the right side (the road's), its joints, its worn edge
    rng = random.Random(17)
    rows = blank(32, 64, (38, 38, 36))
    for course in range(8):
        v0 = course * 8
        offset = 3 if course % 2 else 0
        for f in range(-1, 5):
            u0 = offset + f * 7
            tone = jitter(rng, (92, 90, 84), 10)
            if rng.random() < 0.2:
                tone = shade(tone, 0.78)  # a stained one, or still wet
            for v in range(v0 + 1, v0 + 8):
                for u in range(u0 + 1, u0 + 7):
                    if 0 <= u < 28:
                        c = tone
                        if rng.random() < 0.08:
                            c = shade(tone, 1.18)  # the wet's sheen
                        rows[v][u] = jitter(rng, c, 3)
        if rng.random() < 0.5:
            # a crack across one
            u = rng.randrange(2, 24)
            for k in range(5):
                if v0 + 2 + k < 64 and 0 <= u + k // 2 < 28:
                    rows[v0 + 2 + k][u + k // 2] = (44, 44, 42)
    for v in range(64):
        for u in range(28, 32):
            rows[v][u] = jitter(rng, (112, 110, 104), 5)
        rows[v][31] = jitter(rng, (130, 128, 122), 4)
        if v % 16 == 0:
            for u in range(28, 32):
                rows[v][u] = (54, 54, 52)
    return rows


def grime():
    # See-through but for: the grime along the foot (ragged, a little moss in it), the rain's splashes
    # up from it, and tufts of weeds, each a few blades leaning
    rng = random.Random(29)
    rows = [[(0, 0, 0, 0) for _ in range(64)] for _ in range(12)]
    for u in range(64):
        top = 12 - rng.choice((2, 2, 3, 3, 4))
        for v in range(top, 12):
            c = jitter(rng, (42, 36, 28), 6)
            if rng.random() < 0.25:
                c = jitter(rng, (40, 50, 30), 5)  # moss
            rows[v][u] = c + (255,)
        if rng.random() < 0.3:
            rows[rng.randrange(4, top)][u] = jitter(rng, (36, 32, 26), 4) + (255,)
    for _ in range(7):
        u0 = rng.randrange(2, 62)
        for _ in range(rng.randrange(3, 6)):
            height = rng.randrange(4, 10)
            lean = rng.choice((-1, 0, 0, 1))
            green = rng.choice(((52, 74, 38), (70, 92, 44), (40, 58, 30), (84, 96, 50)))
            for k in range(height):
                u = u0 + (lean * k) // 3 + rng.choice((-1, 0, 0, 1)) * (k == 0)
                v = 11 - k
                if 0 <= u < 64:
                    rows[v][u] = (shade(green, 1.3) if k == height - 1 else jitter(rng, green, 6)) + (255,)
    return rows


def grate():
    # Its frame, and its bars across, the dark between them
    rows = blank(8, 16, (70, 70, 68))
    for v in range(1, 15):
        for u in range(1, 7):
            rows[v][u] = (54, 54, 52) if v % 2 == 0 else (8, 8, 10)
    return rows


def kiosk():
    # A K6 (the user, 2026-12-09: "The red phone box is a red cube, this needs replacing with texture
    # of an actual phone box"), one side of it at night, lit from inside: its own light (york_draw.c
    # takes no dark off it). Its red in the glow seeping out; the crown's moulding along its top; the
    # TELEPHONE sign's opal glass, lit, its letters; the door's glazing, three panes across (the
    # middle wider) and eight up, between its glazing bars; through it the telephone on the back
    # wall, the directory shelf under it; its plinth
    rng = random.Random(67)
    red, light, dark = (112, 24, 20), (140, 36, 28), (76, 16, 14)
    rows = [[jitter(rng, red, 3) for _ in range(16)] for _ in range(40)]
    for x in range(16):
        rows[0][x] = dark
        rows[5][x] = dark
    for y in range(40):
        rows[y][0] = light  # the corner posts' edges, the glow on them
        rows[y][15] = dark
    # The crown, in relief over the sign
    for x in (7, 8):
        rows[1][x] = (150, 46, 34)
    # The sign: TELEPHONE in dark letters on lit opal glass
    for y in (2, 3, 4):
        for x in range(2, 14):
            rows[y][x] = (214, 206, 180)
    for x in range(3, 13):
        if x != 8:
            rows[3][x] = (52, 46, 42)
    # The glazing: bars every 4 up (rows 6, 10, ..., 38), across at 5 and 10
    panes = ((2, 4), (6, 9), (11, 13))
    for r in range(8):
        y0 = 7 + 4 * r
        for x0, x1 in panes:
            for y in range(y0, y0 + 3):
                for x in range(x0, x1 + 1):
                    # lit from the lamp in its roof: brighter up top
                    glow = 1.0 - 0.28 * (y - 7) / 30
                    rows[y][x] = jitter(rng, shade((206, 182, 122), glow), 4)
    # The telephone and its coin box, dark on the back wall, the directory shelf under it
    for y in range(17, 25):
        for x in range(7, 10):
            rows[y][x] = (58, 44, 34) if y < 24 else (40, 32, 26)
    for x in range(6, 11):
        rows[26][x] = (70, 54, 40)
    # The door's handle
    rows[22][13] = rows[23][13] = (180, 150, 80)
    # The plinth
    for y in (38, 39):
        for x in range(16):
            rows[y][x] = dark if y == 39 else (92, 20, 16)
    return rows


def litter_bin():
    # Cast iron, painted black (a heritage town's): fluted, its rim and the slot under it, a gold band,
    # the town's crest, its foot. One of the six sides round it
    rows = blank(8, 24, (26, 26, 28))
    for y in range(24):
        for x in range(8):
            if x % 3 == 1:
                rows[y][x] = (44, 44, 46)  # the flutes' edges, the light on them
    for x in range(8):
        rows[0][x] = (56, 56, 58)
        rows[4][x] = (56, 56, 58)
        for y in (1, 2, 3):
            rows[y][x] = (6, 6, 8)  # the slot
        rows[6][x] = (150, 122, 58)  # the gold band
        rows[7][x] = (112, 90, 42)
        rows[21][x] = (40, 40, 42)
        rows[22][x] = rows[23][x] = (18, 18, 20)  # its foot
    for y in (11, 12, 13):
        for x in (3, 4):
            rows[y][x] = (150, 122, 58)  # the crest
    rows[12][3] = (96, 30, 26)
    return rows


def line(rows, x0, y0, x1, y1, colour):
    # A line of pixels from (x0, y0) to (x1, y1) (see-through pictures: colour with its alpha)
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for k in range(n + 1):
        x, y = round(x0 + (x1 - x0) * k / n), round(y0 + (y1 - y0) * k / n)
        if 0 <= y < len(rows) and 0 <= x < len(rows[0]):
            rows[y][x] = colour


def bicycle():
    # A bicycle side on, its back wheel left: its tyres and rims, a few spokes, its hubs; its frame (a
    # diamond: light grey, each one's paint its tint), its fork; its saddle, its bars, its chainring
    # and a pedal. See-through between
    T = (0, 0, 0, 0)
    rows = [[T for _ in range(40)] for _ in range(24)]
    tyre, rim, spoke, hub = (22, 22, 24, 255), (120, 120, 124, 255), (84, 84, 88, 255), (140, 140, 144, 255)
    frame, dark = (150, 150, 150, 255), (30, 28, 26, 255)
    for cx in (8.5, 31.5):
        cy = 15.0
        for y in range(24):
            for x in range(40):
                d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5
                if 7.0 <= d <= 8.6:
                    rows[y][x] = tyre
                elif 6.2 <= d < 7.0:
                    rows[y][x] = rim
        for k in range(8):
            a = math.pi * k / 4 + 0.3
            line(rows, round(cx), round(cy), round(cx + 6 * math.cos(a)), round(cy + 6 * math.sin(a)), spoke)
        rows[15][round(cx)] = hub
    # The frame: back hub, bottom bracket, the seat's top, the head's top and foot, the front hub
    bh, bb, st, ht, hb, fh = (9, 15), (18, 16), (15, 6), (28, 6), (29, 9), (31, 15)
    for a, b in ((bh, bb), (bh, st), (bb, st), (st, ht), (bb, hb), (ht, hb), (hb, fh)):
        line(rows, a[0], a[1], b[0], b[1], frame)
    # The chainring and a pedal
    for x, y in ((17, 15), (19, 15), (17, 17), (19, 17), (18, 14), (18, 18), (16, 16), (20, 16)):
        rows[y][x] = (90, 90, 94, 255)
    line(rows, 18, 16, 16, 20, (70, 70, 72, 255))
    rows[20][15] = rows[20][16] = rows[20][17] = dark
    # The saddle on its post; the bars on their stem, their grips
    line(rows, 15, 6, 14, 4, (110, 110, 112, 255))
    for x in range(12, 17):
        rows[3][x] = dark
    rows[4][12] = dark
    line(rows, 28, 6, 27, 3, (110, 110, 112, 255))
    for x in range(26, 31):
        rows[2][x] = (96, 96, 98, 255)
    rows[2][25] = rows[3][25] = dark
    return rows


PUDDLE_FRAMES = 6  # york.h's YORK_PUDDLE_FRAMES


def puddle(frame):
    # Rain lying in a hollow of the cobbles (the user, 2026-12-09: "there should be water puddles around
    # the drains and in some low areas as its raining"), water and nothing more ("The puddles look
    # roads, they can just be water effects"): drawn half see-through (york_draw.c), so the wet
    # stones show through it, lightened by the overcast's glow on the water. An irregular pool, its
    # edge broken where the setts stand out of it, a bright meniscus round it; the drops' rings
    # spreading across it, frame by frame (PUDDLE_FRAMES of them, drawn in turn: each ring born in
    # one, wider and fainter in the next two, gone in the fourth). Every frame the same pool
    rng = random.Random(71)
    W, H = 40, 28
    T = (0, 0, 0, 0)
    rows = [[T for _ in range(W)] for _ in range(H)]
    blobs = ((19, 14, 14, 9), (9, 10, 8, 6.5), (29, 17, 9, 7.5), (15, 20, 10, 5.5), (26, 8, 7, 4.5), (34, 12, 5, 5))
    depth = [[0.0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            inside = max(1 - ((x - bx) / rx) ** 2 - ((y - by) / ry) ** 2 for bx, by, rx, ry in blobs)
            if inside > rng.uniform(0.0, 0.2):
                depth[y][x] = inside
                # still water: the glow of the clouds, a little uneven
                k = 0.5 + 0.5 * math.sin(x * 0.45 + y * 0.3) * math.cos(y * 0.5 - x * 0.2)
                rows[y][x] = clamp(tuple(a + (b - a) * k for a, b in zip((78, 88, 110), (96, 104, 126)))) + (255,)
    # The meniscus: its edge catching the light
    for y in range(H):
        for x in range(W):
            if rows[y][x][3] and any(not (0 <= x + dx < W and 0 <= y + dy < H) or not rows[y + dy][x + dx][3]
                                     for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                rows[y][x] = (124, 130, 148, 255)
    # The drops' rings: each site's own frame to land in, then spreading
    sites = random.Random(83)
    landed = []
    while len(landed) < 13:
        x, y = sites.uniform(4, W - 4), sites.uniform(4, H - 4)
        if depth[int(y)][int(x)] > 0.35:
            landed.append((x, y, len(landed) % PUDDLE_FRAMES))
    for cx, cy, born in landed:
        age = (frame - born) % PUDDLE_FRAMES
        if age > 2:
            continue
        r, colour = ((0.9, (210, 214, 226)), (2.2, (178, 184, 200)), (3.6, (146, 152, 170)))[age]
        for y in range(max(0, int(cy - 5)), min(H, int(cy + 6))):
            for x in range(max(0, int(cx - 5)), min(W, int(cx + 6))):
                if rows[y][x][3] and abs(math.hypot(x + 0.5 - cx, y + 0.5 - cy) - r) < 0.6:
                    rows[y][x] = colour + (255,)
    return rows


def newspaper():
    # A newspaper's sheet blown about (the user, 2026-12-09: "Add the half-life 2 / GTA 3 wind effect
    # on litter, being blown in the wind randomly. Use sprites"): its masthead, its columns of print, a
    # photograph, its fold, a corner torn off. Wet grey-white, at night
    rng = random.Random(73)
    paper = (150, 148, 138, 255)
    rows = [[jitter(rng, paper[:3], 4) + (255,) for _ in range(16)] for _ in range(16)]
    for x in range(1, 15):
        rows[1][x] = rows[2][x] = (40, 40, 44, 255)  # the masthead
    for y in range(4, 15):
        for x in list(range(1, 7)) + list(range(9, 15)):
            if y % 2 == 0 and rng.random() < 0.8:
                rows[y][x] = (92, 90, 86, 255)  # print
    for y in range(4, 9):
        for x in range(9, 15):
            rows[y][x] = jitter(rng, (66, 64, 62), 6) + (255,)  # a photograph
    for y in range(16):
        rows[y][8] = (118, 116, 108, 255)  # the fold
    for y, x in ((15, 0), (15, 1), (14, 0), (15, 2), (0, 15)):
        rows[y][x] = (0, 0, 0, 0)  # torn
    return rows


def packet():
    # A crisp packet: crumpled foil, muted blue, a red band, its crimped ends silver
    T = (0, 0, 0, 0)
    rows = [[(54, 64, 104, 255) for _ in range(8)] for _ in range(8)]
    for x in range(8):
        rows[0][x] = (150, 150, 156, 255) if x % 2 else T
        rows[7][x] = (150, 150, 156, 255) if x % 2 == 0 else T
        rows[4][x] = (118, 40, 36, 255)
    for y, x in ((2, 2), (3, 5), (5, 3), (6, 6)):
        rows[y][x] = (120, 130, 168, 255)  # the foil's creases catching the light
    return rows


def leaf():
    # A fallen leaf, brown: pointed, its midrib, its stalk
    T = (0, 0, 0, 0)
    rows = [[T for _ in range(8)] for _ in range(8)]
    for y in range(8):
        for x in range(8):
            if ((x - 3.5) / 3.6) ** 2 + ((y - 3.5) / 2.6) ** 2 <= 1:
                rows[y][x] = (92, 64, 34, 255) if (x + y) % 3 else (110, 76, 38, 255)
    for x in range(1, 8):
        rows[3][x] = (60, 42, 24, 255)
    rows[3][0] = (60, 42, 24, 255)
    return rows


# A 4 x 4 ordered dither (Bayer's): a pixel's threshold, 0..1
BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def dithered(w, h, colour, density):
    # A see-through picture of pixels in colour, as many as density(u, v) asks (0 none, 1 all; u, v
    # -1..1 across and down): VDP1 blends at half only, so a soft edge is pixels thinning out, read
    # as one in the rain at 320 x 224 (the Saturn's mesh)
    T = (0, 0, 0, 0)
    rows = [[T for _ in range(w)] for _ in range(h)]
    for y in range(h):
        for x in range(w):
            u, v = (x + 0.5) / w * 2 - 1, (y + 0.5) / h * 2 - 1
            if density(u, v) > (BAYER[y & 3][x & 3] + 0.5) / 16:
                rows[y][x] = colour(u, v)
    return rows


def glow():
    # A lamp's halo in the rain (york_draw.c, drawn half see-through round each lantern facing you):
    # its warm light full round its middle, thinning out to nothing at its edge
    def density(u, v):
        d = (u * u + v * v) ** 0.5
        return 1.0 if d < 0.2 else max(0.0, (1 - d) / 0.8) ** 1.7

    def colour(u, v):
        d = min(1.0, (u * u + v * v) ** 0.5)
        return (255, round(222 - 40 * d), round(150 - 50 * d), 255)

    return dithered(32, 32, colour, density)


def shadow():
    # The ground's shadow under someone (york_draw.c, drawn opaque: its pixels near black, the stones
    # showing between them): an ellipse, three in four of them in its middle, thinning out to its
    # edge. Near black, not black (0 is jo's see-through colour). It was full in its middle, drawn half
    # see-through: over the dark wet stones it was all but lost (film york_street, 2026-12-10)
    def density(u, v):
        d = (u * u + v * v) ** 0.5
        return 0.75 if d < 0.45 else 0.75 * max(0.0, (1 - d) / 0.55) ** 1.2

    return dithered(32, 16, lambda u, v: (6, 6, 8, 255), density)


# --- The road's markings, its signals and its signs (the user, 2026-12-10: "Add DVLA road markings
# (white line parkingnbays, bus stops, double yellow lines, traffic lights etc), and street signs
# (parking signs, pedestrian access etc) around the road and in the city", "Add Street names on side
# of buildings, street posts and lower level street name signs as found in britian")

# Capitals, the figures and the stops in 3 x 5, row by row (an apostrophe and a full stop 1 across):
# a street name plate's black on white, a sign's, BUS STOP on the road
FONT = {
    'A': '.#./#.#/###/#.#/#.#', 'B': '##./#.#/##./#.#/##.', 'C': '.##/#../#../#../.##', 'D': '##./#.#/#.#/#.#/##.',
    'E': '###/#../##./#../###', 'G': '.##/#../#.#/#.#/.##', 'H': '#.#/#.#/###/#.#/#.#', 'I': '###/.#./.#./.#./###',
    'K': '#.#/#.#/##./#.#/#.#', 'L': '#../#../#../#../###', 'M': '#.#/###/###/#.#/#.#', 'N': '##./#.#/#.#/#.#/#.#',
    'O': '.#./#.#/#.#/#.#/.#.', 'P': '##./#.#/##./#../#..', 'Q': '.#./#.#/#.#/##./.##', 'R': '##./#.#/##./#.#/#.#',
    'S': '.##/#../.#./..#/##.', 'T': '###/.#./.#./.#./.#.', 'U': '#.#/#.#/#.#/#.#/###', 'W': '#.#/#.#/###/###/#.#',
    'X': '#.#/#.#/.#./#.#/#.#', 'Y': '#.#/#.#/.#./.#./.#.', 'Z': '###/..#/.#./#../###', '0': '###/#.#/#.#/#.#/###', '1': '.#./##./.#./.#./###',
    '3': '###/..#/.##/..#/###', '5': '###/#../##./..#/##.', '-': '.../.../###/.../...',
    "'": '/'.join('##...'), '.': '/'.join('....#'),
}


def glyph(c):
    rows = FONT[c].split('/')
    assert len(rows) == 5 and len(set(map(len, rows))) == 1, c
    return len(rows[0]), ''.join(rows)


def text_wide(s):
    return sum(2 if c == ' ' else glyph(c)[0] + 1 for c in s) - 1


def text(rows, x, y, s, colour):
    # s in the font, its top left at (x, y)
    for c in s:
        if c == ' ':
            x += 2
            continue
        w, g = glyph(c)
        for v in range(5):
            for u in range(w):
                if g[v * w + u] == '#' and 0 <= y + v < len(rows) and 0 <= x + u < len(rows[0]):
                    rows[y + v][x + u] = colour
        x += w + 1


def centred(rows, y, s, colour):
    assert text_wide(s) <= len(rows[0]) - 2, s
    text(rows, (len(rows[0]) - text_wide(s) + 1) // 2, y, s, colour)


TARMAC = (40, 40, 44)
PAINT = (188, 188, 180)  # white lines, wet and worn
YELLOW = (172, 146, 50)


def tarmac(width, height, seed):
    # Wet asphalt at night: its stones lighter here and there
    rng = random.Random(seed)
    rows = [[jitter(rng, TARMAC, 4) for _ in range(width)] for _ in range(height)]
    for _ in range(width * height // 10):
        rows[rng.randrange(height)][rng.randrange(width)] = jitter(rng, (54, 54, 58), 5)
    return rows


def paint(rows, x, y, colour, rng):
    if 0 <= y < len(rows) and 0 <= x < len(rows[0]):
        rows[y][x] = shade(colour, 0.82) if rng.random() < 0.15 else colour  # worn


def run_along(rows, y, x0, x1, colour, rng, on=1, off=0):
    # A line along the road (u) at row y: dashed on / off
    for x in range(x0, x1):
        if off == 0 or (x - x0) % (on + off) < on:
            paint(rows, x, y, colour, rng)


def run_across(rows, x, y0, y1, colour, rng, on=1, off=0):
    for y in range(y0, y1):
        if off == 0 or (y - y0) % (on + off) < on:
            paint(rows, x, y, colour, rng)


# The road along the far bank (york.c's far_bank): its tiles each a picture across it, u along it
# (west to east), v across (the river's side, row 0, to the houses' kerb, row 31: ~8 units a row).
# Its lanes' cars at rows 7..15 and 20..28 (york.c's LANE_RIVER, LANE_HOUSES), its centre line
# between them, row 17; double yellow lines along both edges (no waiting at any time): rows 2 and 4,
# 29 and 31

def road(junction=False):
    # ROAD: its centre line's dashes (one a tile, ~3 m), the double yellows; at a side street's mouth
    # (junction) none on the houses' side: the side street's own go round the corner
    rng = random.Random(201 + junction)
    rows = tarmac(32, 32, 203 + junction)
    run_along(rows, 17, 0, 11, PAINT, rng)
    for y in (2, 4) + (() if junction else (29, 31)):
        run_along(rows, y, 0, 32, YELLOW, rng)
    return rows


def zigzag():
    # A crossing's approach, as west of it (east of it the same turned round): the zigzags along both
    # edges (no stopping, no overtaking), the centre a warning line, the stop line across the lane
    # coming toward it (the river's half: keeping left, the eastbound) ~1.7 m short of the crossing
    rng = random.Random(211)
    rows = tarmac(32, 32, 213)
    for x in range(0, 24):
        k = x % 8
        up = k if k <= 4 else 8 - k  # 0..4..0
        paint(rows, x, 2 + up * 3 // 4, PAINT, rng)
        paint(rows, x, 30 - up * 3 // 4, PAINT, rng)
    run_along(rows, 17, 0, 22, PAINT, rng, 6, 2)
    run_across(rows, 25, 1, 17, PAINT, rng)
    return rows


def crossing():
    # The crossing itself (16 across ~130 units): its two lines of studs either side, nothing between
    rng = random.Random(221)
    rows = tarmac(16, 32, 223)
    for x in (1, 14):
        run_across(rows, x, 1, 32, PAINT, rng, 2, 1)
    return rows


def bus_box():
    # A bus stop's box along the houses' kerb (its yellow broken line along the road, its tapered
    # ends), BUS STOP in it read from the pavement; the centre line, the river side's double yellows
    rng = random.Random(231)
    rows = tarmac(64, 32, 233)
    run_along(rows, 17, 0, 14, PAINT, rng)
    run_along(rows, 17, 40, 54, PAINT, rng)
    for y in (2, 4):
        run_along(rows, y, 0, 64, YELLOW, rng)
    for y in (29, 31):
        run_along(rows, y, 0, 3, YELLOW, rng)
        run_along(rows, y, 61, 64, YELLOW, rng)
    run_along(rows, 21, 9, 55, YELLOW, rng, 2, 1)
    for k in range(10):
        paint(rows, 9 - k * 6 // 9, 21 + k, YELLOW, rng)
        paint(rows, 54 + k * 6 // 9, 21 + k, YELLOW, rng)
    centred(rows, 24, 'BUS STOP', YELLOW)
    return rows


def give_way():
    # A side street's mouth (u across it from its west side, v up it from the road): its give way
    # line across the lane coming out (a double broken line), the triangle before it, its centre
    # line; the double yellows round the corner along its sides
    rng = random.Random(241)
    rows = tarmac(32, 32, 243)
    for y in (1, 3):
        run_along(rows, y, 0, 16, PAINT, rng, 2, 1)
    for k in range(10):
        paint(rows, 3 + k * 5 // 10, 9 + k, PAINT, rng)
        paint(rows, 12 - k * 5 // 10, 9 + k, PAINT, rng)
    run_along(rows, 9, 3, 13, PAINT, rng)
    run_across(rows, 16, 6, 32, PAINT, rng, 6, 4)
    for x in (1, 3, 28, 30):
        run_across(rows, x, 6, 32, YELLOW, rng)
    return rows


def signal():
    # A traffic signal's head, its backing board's white edge: red and amber dark, green lit (the
    # crossing's resting on it: nobody's pressed)
    rows = blank(8, 24, (16, 16, 18))
    for y in range(24):
        rows[y][0] = rows[y][7] = (120, 120, 116)
    for x in range(8):
        rows[0][x] = rows[23][x] = (120, 120, 116)
    for y0, lens, lit in ((2, (64, 16, 12), False), (9, (72, 50, 10), False), (16, (70, 220, 150), True)):
        for y in range(y0, y0 + 6):
            for x in range(1, 7):
                if (y - y0, x) not in ((0, 1), (0, 6), (5, 1), (5, 6)):
                    rows[y][x] = shade(lens, 1.15 if lit and 2 <= y - y0 <= 3 and 3 <= x <= 4 else 1.0)
    return rows


def puffin():
    # The crossing's box at the kerb (a puffin's: its signal on this side): the red man lit, the green
    # man dark under him, the yellow push button box under them, its WAIT dark
    rows = blank(16, 24, (14, 14, 16))
    red, green = (236, 52, 40), (24, 46, 28)
    for x, y in ((7, 1), (8, 1), (7, 2), (8, 2), (6, 8), (6, 9), (6, 10), (9, 8), (9, 9), (9, 10), (5, 4), (5, 5),
                 (10, 4), (10, 5)) + tuple((x, y) for y in range(3, 8) for x in range(6, 10)):
        rows[y][x] = red
    for x, y in ((8, 12), (8, 13), (6, 17), (9, 17), (5, 15), (10, 14)) + \
            tuple((x, y) for y in range(14, 17) for x in (7, 8)):
        rows[y][x] = green
    for y in range(18, 24):
        for x in range(1, 15):
            rows[y][x] = (168, 138, 42)
    for x in range(3, 13):
        rows[19][x] = (60, 54, 40)  # WAIT, dark
    for y in (21, 22):
        rows[y][7] = rows[y][8] = (20, 20, 22)  # the button
    return rows


def bus_flag():
    # A bus stop's flag on its pole: white, the bus in a red ring, BUS STOP under it
    ink = (24, 24, 28)
    rows = blank(24, 26, (206, 206, 198))
    for y in range(26):
        rows[y][0] = rows[y][23] = (60, 60, 64)
    for x in range(24):
        rows[0][x] = rows[25][x] = (60, 60, 64)
    for y in range(1, 12):
        for x in range(6, 18):
            d = ((x - 11.5) ** 2 + (y - 6) ** 2) ** 0.5
            if 3.6 <= d <= 5.4:
                rows[y][x] = (176, 32, 30)
    for y in range(5, 8):
        for x in range(9, 15):
            rows[y][x] = ink  # the bus
    rows[8][10] = rows[8][13] = ink
    centred(rows, 13, 'BUS', ink)
    centred(rows, 19, 'STOP', ink)
    return rows


def zone():
    # Micklegate's way in: PEDESTRIAN ZONE, no motor vehicles (a motorcycle over a car in a red ring)
    # in its hours, but for loading (the user: "Whilest its a pedestrian accesss during the day, at
    # times, small lorries would go down the street to supply shops (they dont in this game)")
    ink = (22, 22, 26)
    rows = blank(48, 54, (212, 212, 204))
    for y in range(54):
        rows[y][0] = rows[y][47] = ink
    for x in range(48):
        rows[0][x] = rows[53][x] = ink
        rows[38][x] = ink
    centred(rows, 2, 'PEDESTRIAN', ink)
    centred(rows, 8, 'ZONE', ink)
    for y in range(13, 32):
        for x in range(14, 34):
            d = ((x - 23.5) ** 2 + (y - 22) ** 2) ** 0.5
            if 6.4 <= d <= 8.6:
                rows[y][x] = (184, 30, 28)
    for x, y in ((21, 18), (22, 18), (23, 18), (24, 18), (25, 18), (21, 19), (25, 19)):
        rows[y][x] = ink  # the motorcycle
    for y in (22, 23, 24):
        for x in range(19, 29):
            if y != 22 or 21 <= x <= 26:
                rows[y][x] = ink  # the car
    rows[25][20] = rows[25][27] = ink
    centred(rows, 32, '10.30AM-5PM', ink)
    centred(rows, 41, 'EXCEPT', ink)
    centred(rows, 47, 'LOADING', ink)
    return rows


def parking():
    # Low Ousegate's bays: a parking sign, P in white on blue, its plate under it
    ink = (22, 22, 26)
    rows = blank(32, 32, (212, 212, 204))
    for y in range(18):
        for x in range(32):
            rows[y][x] = (34, 64, 140)
    for y in range(3, 15):
        for x in range(11, 21):
            u, v = x - 11, y - 3
            if u < 2 or (v < 2 and u < 8) or (5 <= v <= 6 and u < 8) or (u >= 8 and 1 <= v <= 5):
                rows[y][x] = (230, 230, 224)
    centred(rows, 20, 'PERMIT', ink)
    centred(rows, 26, 'HOLDERS', ink)
    return rows


def name_plate(name):
    # A street's name plate: black capitals on white, its black edge
    ink = (20, 20, 24)
    rows = blank(64, 9, (214, 214, 206))
    for x in range(64):
        rows[0][x] = rows[8][x] = ink
    for y in range(9):
        rows[y][0] = rows[y][63] = ink
    centred(rows, 2, name, ink)
    return rows


# york.h's YORK_LOOK_NAME_..., in its order
NAMES = (('N_BRI', 'BRIDGE STREET'), ('N_MIC', 'MICKLEGATE'), ('N_NOR', 'NORTH STREET'), ('N_SKE', 'SKELDERGATE'),
         ('N_STA', "QUEEN'S STAITH"), ('N_LOU', 'LOW OUSEGATE'), ('N_SPU', 'SPURRIERGATE'), ('N_NES', 'NESSGATE'),
         ('N_BAR', 'BARKER LANE'))


def wet(rows, seed):
    """A front in the rain (docs/BACKLOG.md, "Wet details in the pictures"): dark streaks run
    down from its sill's ends and here and there under it, broken, fading as they go; its foot
    darker, splashed (the rain off the pavement, or the ledge's under the floor above: the same
    picture for every storey). The same size: no more of VDP1's VRAM"""
    rng = random.Random(seed)
    height = len(rows)
    for x in (WINDOW_X0 - 1, WINDOW_X0 + 3, WINDOW_X1 - 2, WINDOW_X1 + 1):
        if x != WINDOW_X0 - 1 and x != WINDOW_X1 + 1 and rng.random() < 0.4:
            continue
        for y in range(WINDOW_Y1 + 3, height):
            k = 0.78 + 0.17 * (y - WINDOW_Y1 - 3) / (height - WINDOW_Y1 - 3)
            if rng.random() < 0.8:
                rows[y][x] = shade(rows[y][x], k)
                if rng.random() < 0.3:
                    rows[y][x + 1] = shade(rows[y][x + 1], (k + 1) / 2)
    for y in range(height - 4, height):
        for x in range(len(rows[y])):
            up = height - 1 - y  # (0: the foot)
            if rng.random() < 0.85 - up * 0.18:
                rows[y][x] = shade(rows[y][x], 0.8 + up * 0.04 + rng.uniform(-0.03, 0.03))
    return rows


def wetted(front, seed):
    return lambda lit=False: wet(front(lit), seed)


FRONTS = tuple((name, wetted(front, 71 + k)) for k, (name, front) in enumerate((
    ('BRICK', brick), ('LIME', lime), ('CREAM', lambda lit=False: render((156, 150, 132), lit)),
    ('BLUE', lambda lit=False: render((100, 110, 120), lit)), ('GEORG', georgian), ('TUDOR', tudor))))

# The textures in the order of the looks they're for (york.h: the textured looks first), then the
# fronts' holed ones (york_draw.c's near fronts), then the puddle's other frames
TEXTURES = ([('COBL', cobbles()), ('STAITH', staith())] +
            [(name, front()) for name, front in FRONTS] +
            [(name[:4] + 'L', front(True)) for name, front in FRONTS] +
            [('SHOP', shop()), ('PAVE', pavement()), ('GRIME', grime()), ('GRATE', grate()),
             ('ASHLR', ashlar(32, 32, random.Random(59))), ('WIN', glass(False)), ('WINL', glass(True)),
             ('DOOR', door(False)), ('DOORL', door(True)), ('GABLE', gable()), ('RAIL', rail()),
             ('WALLS', walls()), ('HANG1', hanging((40, 54, 46), ship())), ('HANG2', hanging((76, 44, 42), key())),
             ('KIOSK', kiosk()), ('BIN', litter_bin()), ('BIKE', bicycle()), ('PUDDL', puddle(0)),
             ('NEWS', newspaper()), ('PACK', packet()), ('LEAF', leaf()), ('GLOW', glow()), ('SHADW', shadow()),
             ('ROAD', road()), ('ROADJ', road(True)), ('ZIG', zigzag()), ('CROSS', crossing()), ('BUSBX', bus_box()),
             ('GIVE', give_way()), ('SIGNL', signal()), ('PUFFN', puffin()), ('BUSFL', bus_flag()), ('ZONE', zone()),
             ('PARK', parking())] +
            [(name, name_plate(words)) for name, words in NAMES] +
            [(name[:4] + 'H', holed(front())) for name, front in FRONTS] +
            [('PUDL%d' % frame, puddle(frame)) for frame in range(1, PUDDLE_FRAMES)])
ATLAS_WIDTH = 128


def pack(textures):
    # Shelves, tallest first, left to right: each texture's place (x, y, width, height) in the picture
    order = sorted(range(len(textures)), key=lambda i: (-len(textures[i][1]), -len(textures[i][1][0]), i))
    places = [None] * len(textures)
    x = y = shelf = 0
    for i in order:
        rows = textures[i][1]
        h, w = len(rows), len(rows[0])
        if x + w > ATLAS_WIDTH:
            x, y, shelf = 0, y + shelf, 0
        places[i] = (x, y, w, h)
        x += w
        shelf = max(shelf, h)
    alpha = len(textures[0][1][0][0]) == 4
    picture = blank(ATLAS_WIDTH, y + shelf, (0, 0, 0, 0) if alpha else (0, 0, 0))
    for (_, rows), (x, y, w, h) in zip(textures, places):
        for v in range(h):
            picture[y + v][x:x + w] = rows[v]
    return picture, places


def write_atlas_header(filename, groups, tiles, four):
    out = ['/*',
           ' * Generated by tools/make_york.py: not to be edited. Where each of the town\'s textures is in its three',
           ' * files on the disc, each read once (jo_sprite_add_tga_tileset: a file read each, not one a texture:',
           ' * 34 reads made going into the town take seconds). Two pictures, each texture a tile of one: one',
           ' * opaque (24 bits), one see-through (32 bits: its alpha). And those of 14 colours or fewer, 4 bits a',
           ' * texel with their own colour lookup tables (york_draw.c\'s add_four_bit_set: a quarter of VDP1\'s',
           ' * memory, the same look), in the order they\'re in there',
           ' */',
           '#ifndef __YORK_ATLAS_H__',
           '#define __YORK_ATLAS_H__',
           '',
           '#include <jo/jo.h>',
           '',
           '#define YORK_ATLAS_FILES 3',
           '#define YORK_ATLAS_FOUR_BITS 2 // (the third file\'s: tiles[t][0] for a texture in it)',
           '#define YORK_ATLAS_TEXTURES %d' % len(tiles)]
    for k, (file, items) in enumerate(groups):
        out.append('#define YORK_ATLAS_%s_TILES %d' % ('SOLID' if k == 0 else 'ALPHA', len(items)))
    out.append('#define YORK_ATLAS_FOUR_BIT_TEXTURES %d // %s' % (len(four), ' '.join(name for name, _ in four)))
    out.append('static const char *const york_atlas_files[YORK_ATLAS_FILES] = {%s, "YK_TOWN4.BIN"};' %
               ', '.join('"%s"' % file for file, _ in groups))
    for k, (file, items) in enumerate(groups):
        out.append('static const jo_tile york_atlas_%s[YORK_ATLAS_%s_TILES] = {' %
                   (('solid', 'SOLID') if k == 0 else ('alpha', 'ALPHA')))
        for name, (x, y, w, h) in items:
            out.append('	{%d, %d, %d, %d}, // %s' % (x, y, w, h, name))
        out.append('};')
    out.append('// Each texture (york.h\'s textured looks in order, then the fronts\' holed ones, then the puddle\'s')
    out.append('// other frames): its picture, its tile')
    out.append('static const unsigned char york_atlas_tile[YORK_ATLAS_TEXTURES][2] = {')
    out.append('	' + ', '.join('{%d, %d}' % t for t in tiles) + '};')
    out.append('')
    out.append('#endif')
    with open(filename, 'w', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print(f'{filename}: {len(tiles)} textures')


def colour15(pixel):
    # A pixel as VDP1 has it (jo's TGA loader: each of red, green and blue's top 5 bits; an alpha
    # under 8 see-through): jo_color, 0 see-through
    if len(pixel) == 4 and pixel[3] < 8:
        return 0
    return 0x8000 | (pixel[2] >> 3) << 10 | (pixel[1] >> 3) << 5 | pixel[0] >> 3


def four_bits(rows):
    # A texture as 4 bits a texel, if it has 14 colours or fewer (VDP1's, see-through one of them):
    # its colour lookup table (16 jo_colors: 0 see-through, its colours in the order they come; 15
    # never used, VDP1's end code) and its texels two a byte, the left one in the high bits (jo's
    # jo_sprite_add_4bits_lut). None if it has more
    lut = [0]
    texels = []
    for row in rows:
        for pixel in row:
            c = colour15(pixel)
            if c not in lut:
                if len(lut) >= 15:
                    return None
                lut.append(c)
            texels.append(lut.index(c))
    lut += [0] * (16 - len(lut))
    packed = bytes(texels[i] << 4 | texels[i + 1] for i in range(0, len(texels), 2))
    return lut, packed


def write_four_bits(filename, textures):
    # The 4-bit textures in one file (york_draw.c's add_four_bit_set), big-endian as the SH-2 reads
    # it: their count (and 2 bytes, so each one starts on 4), then each one's width, height, colour
    # lookup table and texels
    out = bytearray(struct.pack('>HH', len(textures), 0))
    for name, rows in textures:
        lut, packed = four_bits(rows)
        assert len(rows[0]) % 8 == 0, name
        out += struct.pack('>HH16H', len(rows[0]), len(rows), *lut) + packed
    with open(filename, 'wb') as f:
        f.write(out)
    print(f'{filename}: {len(textures)} textures, {len(out) - 4} bytes in VDP1')


four = [(name, rows) for name, rows in TEXTURES if four_bits(rows) is not None]
four_names = set(name for name, _ in four)
solid = [(name, rows) for name, rows in TEXTURES if len(rows[0][0]) == 3 and name not in four_names]
see_through = [(name, rows) for name, rows in TEXTURES if len(rows[0][0]) == 4 and name not in four_names]
groups, tiles = [], []
for file, textures in (('YK_TOWN.TGA', solid), ('YK_TOWNA.TGA', see_through)):
    picture, places = pack(textures)
    write_tga('cd/' + file, picture)
    groups.append((file, [(name, place) for (name, _), place in zip(textures, places)]))
write_four_bits('cd/YK_TOWN4.BIN', four)
for name, rows in TEXTURES:
    if name in four_names:
        tiles.append((2, [n for n, _ in four].index(name)))
        continue
    k = 0 if len(rows[0][0]) == 3 else 1
    tiles.append((k, [n for n, _ in groups[k][1]].index(name)))
write_atlas_header('src/york_atlas.h', groups, tiles, four)


# --- The rain's low cloud: cd/YK_SKY.TGA (src/york_draw.c: VDP2's NBG3 over the back screen's sky)
#
# 512 x 96, 8 bits (its own palette, 255 colours; index 255 the clear sky between: see-through,
# jo's 8-bit TGAs' always is). Its last row sits on the horizon, its first 95 lines above it; it
# wraps round (the picture's 512 is the layer's: it scrolls with the camera's turn, 208 pixels a
# radian, so it goes round two and a half times a whole turn). A deck of rain cloud overhead, seen
# from under it: its masses darker than the dusk behind (york_draw.c's sky, its colours here line
# for line), their undersides lit warm by the town under them, thin where they fray (the sky's
# colour there: no edge shows where they end); squeezed toward the horizon as a cloud deck is, and
# closing up there into one grey

SKY_WIDE, SKY_HIGH = 512, 96
SKY_ABOVE = [150, 80, 36, 12, 2, 0, -3]  # york_draw.c's sky_above, sky_rgb
SKY_RGB = [0x10141E, 0x1E2232, 0x363646, 0x58505A, 0x7A6A66, 0x8E8070, 0x2C2C3C]
SKY_FOCAL = 208  # the on-foot camera's pixels a radian (view.c's ON_FOOT_FOCAL)


def sky_colour(above):
    # The back screen's colour this many lines above the horizon (jo_color_gradient's: straight
    # between its stops)
    for (a0, c0), (a1, c1) in zip(zip(SKY_ABOVE, SKY_RGB), zip(SKY_ABOVE[1:], SKY_RGB[1:])):
        if above >= a1:
            t = max(0.0, min(1.0, (a0 - above) / (a0 - a1)))
            return tuple(((c0 >> s) & 255) + (((c1 >> s) & 255) - ((c0 >> s) & 255)) * t for s in (16, 8, 0))
    return tuple((SKY_RGB[-1] >> s) & 255 for s in (16, 8, 0))


def value_noise_3d(seed):
    rng = random.Random(seed)
    perm = list(range(256))
    rng.shuffle(perm)
    perm += perm
    values = [rng.random() for _ in range(512)]

    def noise(x, y, z):
        xi, yi, zi = math.floor(x), math.floor(y), math.floor(z)
        xf, yf, zf = x - xi, y - yi, z - zi
        u, v, w = xf * xf * (3 - 2 * xf), yf * yf * (3 - 2 * yf), zf * zf * (3 - 2 * zf)
        xi, yi, zi = xi & 255, yi & 255, zi & 255
        a, b = perm[xi] + yi, perm[xi + 1] + yi
        aa, ab, ba, bb = perm[a] + zi, perm[a + 1] + zi, perm[b] + zi, perm[b + 1] + zi
        x00 = values[perm[aa]] + (values[perm[ba]] - values[perm[aa]]) * u
        x10 = values[perm[ab]] + (values[perm[bb]] - values[perm[ab]]) * u
        x01 = values[perm[aa + 1]] + (values[perm[ba + 1]] - values[perm[aa + 1]]) * u
        x11 = values[perm[ab + 1]] + (values[perm[bb + 1]] - values[perm[ab + 1]]) * u
        y0 = x00 + (x10 - x00) * v
        y1 = x01 + (x11 - x01) * v
        return y0 + (y1 - y0) * w
    return noise


def cloud_density():
    # Each pixel's cloud (0 none .. 1), rows from 3 below the horizon (their undersides' light) to
    # the picture's top. Seen from under a flat deck: a pixel this far above the horizon looks at
    # the deck this far off (the focal length over it), this much of it across a pixel
    noise = value_noise_3d(1209)
    turn = SKY_WIDE / SKY_FOCAL  # the picture's width in radians
    rows = {}
    for above in range(-3, SKY_HIGH):
        row = []
        samples = 4 if above < 16 else 2
        for x in range(SKY_WIDE):
            total = 0.0
            for s in range(samples):
                h = above + (s + 0.5) / samples + 2.5  # (the horizon's not infinitely far)
                far = SKY_FOCAL / max(h, 0.5)
                around = 2 * math.pi * (x + 0.5) / SKY_WIDE
                radius = far * turn / (2 * math.pi)  # (a pixel's far / 208 across)
                px, py, pz = radius * math.cos(around), radius * math.sin(around), far * 0.9  # (flatter in depth)
                # (how much of the deck a pixel's row spans, far off: its finer detail there too
                # small to show, its average instead, or it shimmers)
                spans = 0.9 * far / max(h, 0.5)
                n, amp, f, norm = 0.0, 1.0, 0.9, 0.0
                for _ in range(5):
                    seen = max(0.0, min(1.0, 2 - 2 * f * spans))
                    n += amp * (0.5 + (noise(px * f, py * f, pz * f) - 0.5) * seen)
                    norm += amp
                    amp *= 0.5
                    f *= 2.07
                total += n / norm
            n = total / samples + 0.11 * (1 - min(above, 60) / 60)  # (closing up toward the horizon)
            c = max(0.0, min(1.0, (n - 0.44) / 0.17))
            # (and thinning out up to the picture's top: no edge there)
            top = max(0.0, min(1.0, (SKY_HIGH - 4 - above) / 24))
            row.append(c * c * (3 - 2 * c) * top * top * (3 - 2 * top))
        rows[above] = row
    return rows


def quantize(colours, counts, size):
    # Median cut: the colours (5 bits each) in boxes, the one spanning most (weighted by how many
    # pixels it holds) split at its widest channel's median, until there are size; each box its
    # weighted mean
    boxes = [list(colours)]
    while len(boxes) < size:
        best, best_span, best_channel = None, 0, 0
        for i, box in enumerate(boxes):
            if len(box) < 2:
                continue
            weight = math.log(1 + sum(counts[c] for c in box))
            for ch in range(3):
                values = [c[ch] for c in box]
                span = (max(values) - min(values)) * weight
                if span > best_span:
                    best, best_span, best_channel = i, span, ch
        if best is None:
            break
        box = sorted(boxes.pop(best), key=lambda c: c[best_channel])
        half, seen, cut = sum(counts[c] for c in box) / 2, 0, 1
        for k, c in enumerate(box):
            seen += counts[c]
            if seen >= half:
                cut = max(1, min(len(box) - 1, k + 1))
                break
        boxes += [box[:cut], box[cut:]]
    palette = []
    for box in boxes:
        w = sum(counts[c] for c in box)
        palette.append(tuple(round(sum(c[ch] * counts[c] for c in box) / w) for ch in range(3)))
    return palette


def sky():
    density = cloud_density()
    pixels = []  # (r, g, b) 5 bits each, or None: clear
    for r in range(SKY_HIGH):
        above = SKY_HIGH - 1 - r
        base = sky_colour(above)
        glow = max(0.0, 1 - above / 70)  # (the town's light under it, more low down)
        row = []
        for x in range(SKY_WIDE):
            c = density[above][x]
            if c < 0.05:
                row.append(None)
                continue
            # Darker into its mass (rain-heavy slate), its underside lit where it thins below it
            under = max(0.0, c - density[above - 3][x])
            dark = tuple(base[i] * 0.58 + (4, 6, 10)[i] for i in range(3))
            lit = (176, 144, 120)
            k = c ** 1.4
            colour = [base[i] + (dark[i] - base[i]) * k for i in range(3)]
            light = min(1.0, under * 1.6) * (0.25 + 0.55 * glow) * min(1.0, above / 10)  # (none on the horizon's grey)
            colour = [colour[i] + (lit[i] * (0.45 + 0.55 * glow) - colour[i]) * light for i in range(3)]
            row.append(tuple(max(0, min(31, int(v / 8 + 0.5))) for v in colour))
        pixels.append(row)
    counts = {}
    for row in pixels:
        for c in row:
            if c is not None:
                counts[c] = counts.get(c, 0) + 1
    palette = quantize(sorted(counts), counts, 255)
    nearest = {}
    for c in counts:
        nearest[c] = min(range(len(palette)), key=lambda i: sum((palette[i][ch] - c[ch]) ** 2 for ch in range(3)))
    # Stored turned a quarter clockwise, SKY_HIGH wide and SKY_WIDE high, as jo's NBG2 and NBG3
    # take an 8-bit picture (jo_img_to_vdp2_cells: the picture's columns are the screen's rows,
    # its right-hand column the top one; its rows are the screen's columns): stored as seen, the
    # clouds stood up on end, 96 pixels across and 512 down
    data = bytes(255 if c is None else nearest[c]
                 for c in (pixels[SKY_HIGH - 1 - k][x] for x in range(SKY_WIDE) for k in range(SKY_HIGH)))
    full = palette + [(0, 0, 0)] * (256 - len(palette))
    header = struct.pack('<BBBHHBHHHHBB', 0, 1, 1, 0, 256, 24, 0, 0, SKY_HIGH, SKY_WIDE, 8, 0x20)
    tga_palette = b''.join(bytes(((b << 3) | (b >> 2), (g << 3) | (g >> 2), (r << 3) | (r >> 2))) for (r, g, b) in full)
    with open('cd/YK_SKY.TGA', 'wb') as f:
        f.write(header + tga_palette + data)
    cover = sum(1 for row in pixels for c in row if c is not None) / (SKY_WIDE * SKY_HIGH)
    print(f'cd/YK_SKY.TGA: {SKY_WIDE}x{SKY_HIGH}, {len(palette)} colours ({len(counts)} before), '
          f'{cover:.0%} cloud, {SKY_WIDE * SKY_HIGH} bytes in VDP2')


sky()
