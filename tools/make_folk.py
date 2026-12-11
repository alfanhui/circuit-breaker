#!/usr/bin/env python3
"""York's people's pictures (the user, 2026-12-10: "The people are still a bit blocky and not got
much character. They look generic without a style. I think we may need to work on the face, hair
and their clothes - along with animations ... i want a mix of Shenmue and Virtual Fighter model
styles. They must have distinct faces").

As the Saturn's fighters were made (Virtua Fighter 2: faces and clothes painted into a few 16
colour textures over few polygons, the shading in the paint; Shenmue's people, each of them their
own face, their textures named by person and part), each of our six is a face of eight pictures
(src/game/figure.h: its rows from the chin up, each in two halves, your left his right), its eyes'
row again with them shut (their blink), their ears, their hair, their jacket's front (low, the
middle, high) and back (the middle, high) and their jeans' front: 19 pictures each, 4 bits a texel
(14 colours at most each, their own lookup table: jo_sprite_add_4bits_lut). Our own people, as
docs/STORY.md says: none of them anyone's from another game.

  Jamie   a young punk: lean, sharp cheekbones, bleached hair, dark brows, a ring in his left ear;
          an army surplus jacket open on a black T-shirt with our own print, a painted patch on
          his back; dark jeans
  Shaz    dark hair pulled back, arched brows, winged eyeliner, berry lipstick, a mole by her mouth,
          gold hoops; a maroon satin bomber zipped up, black leggings
  Kieran  the boxing club's: a heavy brow, his nose broken (crooked, flattened), a scar through his
          left brow, stubble, a thick ear; a grey tracksuit with a teal chevron, grey joggers
  Terry   the pub's: lined, ruddy, a sandy moustache, bags under his eyes, his hair gone from the
          front; a black donkey jacket (its PVC yoke across his shoulders) open on a pale blue
          shirt; faded jeans
  Dunc    big: his head shaved, heavy brows, a dark beard along his jaw and round his mouth, a
          flattened nose; a black bomber, a white T-shirt's neck, black trousers
  Zhou    calm, clean shaven, straight brows, his eyes narrow; a pale jacket with a standing
          collar, dark frog buttons down its front; black trousers

Each painted in their colours (game/fight.c's) at REFERENCE / 256 of their brightness: York's
gouraud (src/york_draw.c, man_looks) takes each face from there up into the light or down into the
dark, as a flat face's colour. Shading in the paint as VF2's was: soft (the eyes' sockets, under
the nose and the lip, the cheekbones), never the light's own (that's the gouraud's).

Writes cd/YK_FOLK.BIN (each look's 19 in turn, as make_york.py's 4-bit set: their count, then each
one's width, height, lookup table and texels) and tools/folk_preview.png (each look's pictures
large, as lit: to look at, not on the disc).

Usage (from the project folder):  python tools/make_folk.py
"""
import math
import random
import struct
import zlib

REFERENCE = 160 / 256

# game/fight.c's: jacket, legs, skin, hair (0xRRGGBB)
LOOKS = [
    ('JAMIE', 0x4E5634, 0x2C3650, 0xD8B090, 0xF0E8B8),
    ('SHAZ', 0x7A2038, 0x1C1C24, 0xE0B898, 0x3A2418),
    ('KIERAN', 0x6C7074, 0x4A4E54, 0xC89A78, 0x1A1410),
    ('TERRY', 0x1E1E22, 0x343E58, 0xD0A080, 0xB08868),
    ('DUNC', 0x18191C, 0x28282E, 0xC09070, 0x2A2018),
    ('ZHOU', 0xD8D8D0, 0x1E1E1E, 0xD8B088, 0x101010),
]

FACE_W = 32
ROWS = [14, 12, 16, 14]  # the rows' heights, from the chin up (figure.h's FIGURE_TEX_FACE_AT)
FACE_H = sum(ROWS)
TILE = 16


def rgb(v):
    return [(v >> 16) & 255, (v >> 8) & 255, v & 255]


def mix(a, b, t):
    return [a[i] + (b[i] - a[i]) * t for i in range(3)]


def times(c, k):
    return [v * k for v in c]


def canvas(w, h, c):
    return [[list(c) for _ in range(w)] for _ in range(h)]


def put(cv, x, y, c, a=1.0):
    if 0 <= y < len(cv) and 0 <= x < len(cv[0]) and a > 0:
        cv[y][x] = mix(cv[y][x], c, min(1.0, a))


def ellipse(cv, cx, cy, rx, ry, c, a=1.0, soft=0.0):
    # Every pixel whose middle is inside; soft: its edge fading out over that much of it
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            d = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2
            if d <= 1:
                put(cv, x, y, c, a if soft == 0 else a * min(1.0, (1 - d) / soft))


def darken(cv, cx, cy, rx, ry, k, soft=0.8):
    # A soft shadow: each pixel inside towards k of itself
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            d = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2
            if d <= 1 and 0 <= y < len(cv) and 0 <= x < len(cv[0]):
                t = min(1.0, (1 - d) / soft)
                cv[y][x] = mix(cv[y][x], times(cv[y][x], k), t)


def line(cv, x0, y0, x1, y1, c, a=1.0):
    n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
    seen = set()
    for i in range(n + 1):
        t = i / n
        p = (int(x0 + (x1 - x0) * t), int(y0 + (y1 - y0) * t))
        if p not in seen:
            seen.add(p)
            put(cv, p[0], p[1], c, a)


def rect(cv, x0, y0, x1, y1, c, a=1.0):
    for y in range(y0, y1):
        for x in range(x0, x1):
            put(cv, x, y, c, a)


def speckle(cv, x0, y0, x1, y1, c, density, rnd, a=1.0):
    for y in range(y0, y1):
        for x in range(x0, x1):
            if rnd.random() < density:
                put(cv, x, y, c, a)


# --- The faces: 32 x 56, seen from in front (your left his right), the rows from the top: the
# forehead and hairline (14), the eyes and the nose's bridge (16), the nose's foot and the upper lip
# (12), the lower lip and the chin (14). Where things are (the head's rings in figure.c: the brow's
# at y 14, the nose's foot's at 30, the mouth's at 42)
#
# Across: the picture's 32 are the head's two front faces, corner to corner (figure.c's head_rings:
# 92 of the brow's 112 across, the mouth's 78 of 96). So a feature's share of the head is ~4/5 of
# its share of the picture, and the features fill it: the eyes' middles 9 out from the middle
# (~46 % of the head apart), each eye 8 wide (~20 % of the head), the mouth 14 (a third), the
# nose's foot 11. Drawn as a real face's they were small in the middle of a big head
# (the user, 2026-12-11: "The faces textures are too small for the heads"): VF's and Shenmue's
# faces are a little bigger than life, if anything, to be read from across the screen

EYE_Y = 20.5
EYE_DX = 9.0  # an eye's middle from the face's
EYE_RX = 3.9  # its half width
EYE_RY = 1.55  # and height (open, not narrowed)
NOSE_DX = 4.2  # the nose's sides
NOSTRIL_DX = 3.8
BROW_IN = 3.6  # a brow's inner end from the middle
BROW_LEN = 9.2
MOUTH_Y = 40
MOUTH_HW = 7.0


def face_base(skin, cheekbones=0.0, ruddy=0.0, jaw_shadow=0.0):
    s = rgb(skin)
    cv = canvas(FACE_W, FACE_H, s)
    # The forehead a touch lighter, the brow ridge's shadow under it, the sockets
    for y in range(0, 14):
        for x in range(FACE_W):
            cv[y][x] = times(cv[y][x], 1.03)
    for cx in (16 - EYE_DX, 16 + EYE_DX):
        darken(cv, cx, EYE_Y, EYE_RX + 3.1, 4.0, 0.84)
    darken(cv, 16, 17.5, 15.5, 1.6, 0.93)
    # The nose: its sides, its bridge and tip lit, the shadow under it and its nostrils
    for side in (-1, 1):
        for y in range(19, 31):
            put(cv, int(16 + side * NOSE_DX), y, times(s, 0.88), 0.6)
    ellipse(cv, 16, 26.5, 2.2, 4.5, times(s, 1.07), 0.7, 0.5)
    darken(cv, 16, 32, 7.0, 1.6, 0.78)
    for nx in (16 - NOSTRIL_DX, 16 + NOSTRIL_DX):
        ellipse(cv, nx, 31.4, 1.7, 0.9, times(s, 0.5), 1.0)
    # The philtrum, the cheekbones (a hollow under each), under the lower lip, the chin
    darken(cv, 16, 35, 1.8, 2.6, 0.9)
    if cheekbones:
        for cx in (4, 28):
            darken(cv, cx, 33, 3.5, 6, 1 - 0.16 * cheekbones)
            ellipse(cv, cx + (2 if cx < 16 else -2), 24.5, 4, 1.6, times(s, 1.06), 0.6, 0.6)
    darken(cv, 16, 44.5, 7, 1.3, 0.86)
    ellipse(cv, 16, 49.5, 5.5, 2.5, times(s, 1.05), 0.6, 0.6)
    darken(cv, 16, 55, 12, 2, 0.9)
    if ruddy:
        red = mix(s, [220, 110, 90], 0.5)
        for cx in (6.5, 25.5):
            ellipse(cv, cx, 29, 4, 3.5, red, 0.35 * ruddy, 0.8)
        ellipse(cv, 16, 28, 2.5, 3, red, 0.3 * ruddy, 0.8)
    if jaw_shadow:
        for y in range(44, 56):
            for x in (0, 1, 30, 31):
                put(cv, x, y, times(s, 0.85), jaw_shadow)
    return cv


def eyes(cv, skin, iris, gap=0.0, narrow=0.0, size=1.0, lash=(40, 28, 24), white=(222, 214, 204), shut=False,
         liner=False):
    s = rgb(skin)
    for side in (-1, 1):
        cx = 16 + side * (EYE_DX + gap)
        w = EYE_RX * size
        if shut:
            # The lid down: the skin, its lashes a curve under where the eye was
            ellipse(cv, cx, EYE_Y, w + 0.1, EYE_RY + 0.2, times(s, 0.92), 1.0)
            line(cv, cx - w + 0.2, EYE_Y + 0.4, cx + w - 0.2, EYE_Y + 0.4, lash, 0.9)
            if liner:
                line(cv, cx + side * w, EYE_Y, cx + side * (w + 1.7), EYE_Y - 1.3, (24, 16, 20), 1.0)
            continue
        h = EYE_RY - 0.55 * narrow
        ellipse(cv, cx, EYE_Y, w, h, white, 1.0)
        ellipse(cv, cx, EYE_Y + 0.1, 1.7, min(1.7, h + 0.2), iris, 1.0)
        put(cv, int(cx), int(EYE_Y), times(iris, 0.35), 0.9)
        # The upper lid and its lashes, the crease over it, the lower lid's shadow
        line(cv, cx - w, EYE_Y - h + 0.2, cx + w, EYE_Y - h + 0.2, lash, 0.95)
        if narrow < 0.5:
            line(cv, cx - w + 0.8, EYE_Y - h - 1.0, cx + w - 0.8, EYE_Y - h - 1.0, times(s, 0.78), 0.5)
        line(cv, cx - w + 0.8, EYE_Y + h + 0.4, cx + w - 0.8, EYE_Y + h + 0.4, times(s, 0.84), 0.5)
        if liner:
            line(cv, cx - w - 0.1, EYE_Y - h, cx + w + 0.1, EYE_Y - h, (24, 16, 20), 1.0)
            line(cv, cx + side * w, EYE_Y - h, cx + side * (w + 1.8), EYE_Y - h - 1.5, (24, 16, 20), 1.0)


def brows(cv, colour, y=16.5, arch=0.0, thick=1.0, slant=0.0, gap=0.0, scar=None, length=1.0):
    for side in (-1, 1):
        inner, outer = 16 + side * (BROW_IN + gap), 16 + side * (BROW_IN + gap + BROW_LEN * length)
        n = 20
        for i in range(n + 1):
            t = i / n
            x = inner + (outer - inner) * t
            yy = y - arch * 4 * t * (1 - t) + slant * t
            w = thick * (1.3 - 0.6 * t)
            if scar is not None and side == scar[0] and abs(t - scar[1]) < 0.12:
                continue
            ellipse(cv, x, yy, 0.6, max(0.5, w * 0.65), colour, 0.9)


def mouth(cv, skin, lip, width=1.0, full=1.0, line_colour=None, smile=0.0, frown=0.0):
    s = rgb(skin)
    lip = list(lip)
    dark = line_colour if line_colour is not None else times(lip, 0.45)
    hw = MOUTH_HW * width
    # The upper lip (a bow), the line between, the lower lip (fuller, lit)
    for i in range(41):
        t = i / 40
        x = 16 - hw + 2 * hw * t
        edge = 1 - abs(2 * t - 1) ** 2.2
        curve = (smile - frown) * (abs(2 * t - 1) ** 2) * 1.2
        put(cv, int(x), int(MOUTH_Y - 1 - 0.8 * full * edge - curve), times(lip, 0.9), 0.85 * edge + 0.15)
        put(cv, int(x), int(MOUTH_Y - 0.2 - curve), dark, 0.9 * (0.4 + 0.6 * edge))
        put(cv, int(x), int(MOUTH_Y + 0.8 - curve * 0.6), lip, 0.8 * edge)
        if full > 0.9:
            put(cv, int(x), int(MOUTH_Y + 1.8 - curve * 0.4), mix(lip, s, 0.4), 0.6 * edge)
    put(cv, 15, MOUTH_Y + 1, mix(lip, [255, 255, 255], 0.25), 0.5)


def hairline(cv, hair, top, ragged, rnd, sides=0.0, widow=0.0):
    # Hair down to y top (more at the sides by sides), its edge ragged
    h = rgb(hair) if isinstance(hair, int) else hair
    for x in range(FACE_W):
        d = abs(x + 0.5 - 16) / 16
        edge = top + sides * d * d * 3 - widow * max(0, 1 - d * 4) * 2 + rnd.uniform(-ragged, ragged)
        for y in range(0, int(edge) + 1):
            put(cv, x, y, mix(h, times(h, 0.8), rnd.random() * 0.6), 1.0)
        if 0 <= edge < FACE_H:
            put(cv, x, int(edge) + 1, h, (edge % 1) * 0.6)


def wrinkle(cv, x0, y0, x1, y1, skin, k=0.82, a=0.6):
    line(cv, x0, y0, x1, y1, times(rgb(skin), k), a)


def paint_face(look, shut=False):
    name, jacket, legs, skin, hair = look
    rnd = random.Random(sum(map(ord, name)) * 7)  # (the same each time, its eyes open or shut)
    s = rgb(skin)
    if name == 'JAMIE':
        cv = face_base(skin, cheekbones=1.0, jaw_shadow=0.25)
        hairline(cv, hair, 2.5, 1.2, rnd, sides=0.6)
        # A few bleached strands down over his forehead
        for x0 in (10, 13, 21):
            line(cv, x0, 2, x0 - 1, 7 + rnd.randint(0, 2), times(rgb(hair), 0.95), 0.9)
        brows(cv, (70, 52, 36), y=16.3, arch=0.5, thick=0.85, slant=0.5)
        eyes(cv, skin, (92, 112, 124), shut=shut)
        mouth(cv, skin, mix(s, [170, 96, 92], 0.55), width=0.9, full=0.7, frown=0.25)
        # A sneer: one corner up
        put(cv, 22, MOUTH_Y - 1, times(mix(s, [170, 96, 92], 0.55), 0.6), 0.6)
        put(cv, 21, MOUTH_Y - 1, times(mix(s, [170, 96, 92], 0.55), 0.7), 0.4)
    elif name == 'SHAZ':
        cv = face_base(skin, cheekbones=0.6)
        hairline(cv, hair, 3.0, 0.5, rnd, sides=1.0, widow=0.3)
        # Pulled back hard from her forehead: the strands' lines going back
        for x in range(2, 30, 3):
            line(cv, x, 0, x + (1 if x < 16 else -1), 3, times(rgb(hair), 1.3), 0.5)
        brows(cv, (84, 56, 42), y=16.0, arch=1.8, thick=0.75, length=1.0)  # (browner than her liner: apart)
        eyes(cv, skin, (82, 58, 40), liner=True, shut=shut)
        ellipse(cv, 16 - EYE_DX, EYE_Y - 2.3, 4.4, 1.1, (120, 84, 100), 0.25, 0.7)  # (shadow on her lids)
        ellipse(cv, 16 + EYE_DX, EYE_Y - 2.3, 4.4, 1.1, (120, 84, 100), 0.25, 0.7)
        mouth(cv, skin, (148, 40, 66), width=0.95, full=1.1)
        put(cv, 24, 44, (70, 44, 36), 0.9)  # her mole
        for cx in (5.5, 26.5):
            ellipse(cv, cx, 28, 3.5, 2.5, [214, 132, 130], 0.18, 0.8)
    elif name == 'KIERAN':
        cv = face_base(skin, cheekbones=0.4, jaw_shadow=0.3)
        # Cropped to his scalp: its shadow, a little hair
        hairline(cv, mix(s, rgb(hair), 0.55), 3.0, 0.4, rnd, sides=0.5)
        speckle(cv, 0, 0, 32, 4, rgb(hair), 0.35, rnd, 0.8)
        darken(cv, 16, 16.8, 15.5, 2.2, 0.8)  # his heavy brow
        brows(cv, (40, 30, 24), y=16.4, arch=0.2, thick=1.25, slant=0.3, scar=(1, 0.45))
        line(cv, 23.2, 14.0, 24.4, 19.4, mix(s, [240, 220, 210], 0.6), 0.9)  # the scar through his left brow
        eyes(cv, skin, (70, 76, 62), narrow=0.4, size=0.9, shut=shut)
        # His nose broken: its bridge bent to his right, a bump, its foot wide
        line(cv, 16, 18, 14.4, 25, times(s, 0.8), 0.6)
        ellipse(cv, 15.0, 22, 2.0, 1.4, times(s, 1.1), 0.6, 0.6)
        ellipse(cv, 11.6, 31.4, 2.0, 1.0, times(s, 0.55), 0.8)
        ellipse(cv, 20.4, 31.4, 2.0, 1.0, times(s, 0.55), 0.8)
        mouth(cv, skin, mix(s, [150, 90, 84], 0.5), width=1.0, full=0.6)
        # Stubble along his jaw and lip
        speckle(cv, 0, 36, 32, 56, times(s, 0.72), 0.18, rnd, 0.55)
        rect(cv, 9, 37, 23, 39, times(s, 0.8), 0.2)
    elif name == 'TERRY':
        cv = face_base(skin, ruddy=1.0, jaw_shadow=0.35)
        # His hair gone from the front: only a thin tuft high up; the scalp's shine
        speckle(cv, 10, 0, 22, 2, rgb(hair), 0.35, rnd, 0.6)
        ellipse(cv, 16, 4, 6, 2.5, times(s, 1.1), 0.6, 0.8)
        for y in (6.5, 9, 11.5):
            wrinkle(cv, 6, y, 26, y + rnd.uniform(-0.4, 0.4), skin, 0.84, 0.55)
        brows(cv, mix(rgb(hair), [120, 110, 100], 0.3), y=16.8, arch=0.4, thick=1.1, slant=1.0)
        eyes(cv, skin, (96, 118, 130), narrow=0.25, size=0.92, shut=shut)
        # Bags under his eyes, crow's feet, the lines from his nose to his mouth
        for cx in (16 - EYE_DX, 16 + EYE_DX):
            line(cv, cx - 3, EYE_Y + 2.8, cx + 3, EYE_Y + 2.8, times(s, 0.8), 0.5)
        for side in (-1, 1):
            for k in (-1, 0, 1):
                line(cv, 16 + side * 14.2, EYE_Y + k, 16 + side * 15.9, EYE_Y + k * 1.6, times(s, 0.82), 0.5)
            line(cv, 16 + side * 6.5, 31, 16 + side * 9.5, 41, times(s, 0.78), 0.6)
        # A thick sandy moustache over his lip, his mouth under it
        mouth(cv, skin, mix(s, [160, 90, 80], 0.5), width=1.0, full=0.6, frown=0.4)
        mt = rgb(hair)
        for i in range(32):
            t = i / 31
            x = 8.5 + 15 * t
            top = 34.5 + 1.2 * abs(2 * t - 1)
            for y in range(int(top), int(MOUTH_Y - 1 + 1.6 * abs(2 * t - 1) ** 2)):
                put(cv, int(x), y, mix(mt, times(mt, 0.72), rnd.random() * 0.6), 0.95)
    elif name == 'DUNC':
        cv = face_base(skin, cheekbones=0.3)
        # Shaved: the stubble of his scalp, its shine
        speckle(cv, 0, 0, 32, 5, mix(s, rgb(hair), 0.5), 0.2, rnd, 0.45)
        ellipse(cv, 16, 3, 7, 2.5, times(s, 1.1), 0.5, 0.8)
        darken(cv, 16, 16.8, 15.5, 2.0, 0.78)
        brows(cv, (36, 26, 20), y=16.6, arch=0.0, thick=1.5, slant=-0.6, gap=-0.6)
        eyes(cv, skin, (62, 48, 36), narrow=0.55, size=0.85, shut=shut)
        # His nose flattened, wide
        ellipse(cv, 11.4, 31.2, 2.1, 1.1, times(s, 0.5), 0.9)
        ellipse(cv, 20.6, 31.2, 2.1, 1.1, times(s, 0.5), 0.9)
        # His beard: along his jaw, round his mouth, his chin
        b = rgb(hair)
        for y in range(33, FACE_H):
            for x in range(FACE_W):
                d = abs(x + 0.5 - 16)
                inside = (y >= 37 and (d > 11 or y > 43)) or (37 <= y <= 40 and d < 9.5) or (y >= 41 and d > 7)
                if y < 37 and d > 13:
                    inside = True
                if inside:
                    put(cv, x, y, mix(b, times(b, 1.6), rnd.random() * 0.5), 0.95)
        mouth(cv, skin, mix(s, [150, 86, 80], 0.45), width=0.8, full=0.7)
    else:  # ZHOU
        cv = face_base(skin, cheekbones=0.5)
        hairline(cv, hair, 3.5, 0.3, rnd, sides=0.8)
        for x in range(1, 31, 2):
            line(cv, x, 0, x + (2 if x < 16 else -2), 3.5, times(rgb(hair), 2.2), 0.35)  # swept back
        brows(cv, (24, 20, 18), y=16.5, arch=0.15, thick=0.95, slant=0.2, length=1.05)
        eyes(cv, skin, (52, 36, 26), narrow=0.6, size=1.0, lash=(22, 16, 14), shut=shut)
        mouth(cv, skin, mix(s, [168, 100, 92], 0.5), width=0.85, full=0.65)
    return cv


# --- The ears: 16 x 16 on the side of the row with the eyes (figure.h): the right one seen from his
# right, his back on your left (the ear near its right edge); the left mirrored

def paint_ear(look, left):
    name, jacket, legs, skin, hair = look
    s = rgb(skin)
    rnd = random.Random(sum(map(ord, name)) + (5 if left else 0))
    cv = canvas(TILE, TILE, s)
    # Hair above and behind it (as their head's hair round it), a sideburn
    if name in ('JAMIE', 'KIERAN', 'SHAZ', 'ZHOU', 'TERRY'):
        h = rgb(hair) if name != 'KIERAN' else mix(s, rgb(hair), 0.6)
        for x in range(TILE):
            top = 2.5 + (x / TILE) * 2 + rnd.uniform(-0.6, 0.6)
            for y in range(0, int(top)):
                put(cv, x, y, h, 0.95)
        if name != 'TERRY':
            rect(cv, 13, 0, 16, 9, h, 0.9)
    big = 1.15 if name == 'KIERAN' else 0.9 if name == 'SHAZ' else 1.0
    cx, cy = 9.5, 8.5
    ellipse(cv, cx, cy, 3.2 * big, 5.6 * big, mix(s, [200, 110, 100], 0.25), 1.0)
    ellipse(cv, cx + 0.6, cy + 0.3, 2.0 * big, 4.2 * big, times(s, 0.72), 1.0)
    ellipse(cv, cx + 1.2, cy + 0.8, 1.0, 2.0, times(s, 0.55), 1.0)
    line(cv, cx - 2.8 * big, cy - 3, cx - 2.8 * big, cy + 3, times(s, 1.08), 0.7)
    if name == 'KIERAN':  # (a thick ear: lumps)
        ellipse(cv, cx - 1, cy - 2.5, 1.4, 1.2, mix(s, [210, 130, 120], 0.3), 0.9)
        ellipse(cv, cx - 1.4, cy + 1.5, 1.2, 1.0, mix(s, [210, 130, 120], 0.3), 0.9)
    if name == 'SHAZ':  # a gold hoop under its lobe
        for i in range(24):
            a = i / 24 * 6.283
            put(cv, int(cx + 0.5 + 2.2 * math.cos(a)), int(cy + 7.2 + 2.0 * math.sin(a)), (232, 184, 72), 1.0)
    if name == 'JAMIE' and left:  # a ring in his left ear
        put(cv, int(cx + 1), int(cy + 4.5), (200, 204, 210), 1.0)
        put(cv, int(cx + 2), int(cy + 5.5), (150, 154, 160), 1.0)
    if left:
        cv = [list(reversed(row)) for row in cv]
    return cv


# --- Their hair: 16 x 16, its strands down the picture (a row of the head's faces: down the head)

def paint_hair(look):
    name, jacket, legs, skin, hair = look
    h = rgb(hair)
    rnd = random.Random(sum(map(ord, name)) * 3)
    cv = canvas(TILE, TILE, h)
    if name == 'DUNC':
        # (his only hair's his beard: short and curly)
        speckle(cv, 0, 0, TILE, TILE, times(h, 1.7), 0.35, rnd, 0.9)
        speckle(cv, 0, 0, TILE, TILE, times(h, 0.6), 0.3, rnd, 0.9)
        return cv
    if name == 'KIERAN':
        s = rgb(skin)
        base = mix(s, h, 0.6)
        cv = canvas(TILE, TILE, base)
        speckle(cv, 0, 0, TILE, TILE, h, 0.45, rnd, 0.9)
        return cv
    for strand in range(26):
        x = rnd.uniform(0, TILE)
        lean = rnd.uniform(-0.15, 0.15)
        light = rnd.choice([1.25, 0.75, 0.6, 1.1])
        if name == 'JAMIE':
            light = rnd.choice([1.05, 0.9, 0.8, 0.55])  # (bleached, the odd dark root showing)
        y0 = rnd.uniform(-4, 10)
        for y in range(int(y0), int(y0) + rnd.randint(5, 14)):
            put(cv, int(x + lean * (y - y0)) % TILE, y % TILE, times(h, light), 0.7)
    if name == 'ZHOU':
        for y in range(0, TILE, 4):
            line(cv, 0, y, TILE, y + 1, times(h, 2.6), 0.35)  # (its shine, combed back)
    return cv


# --- Their clothes: 16 x 16 each. The torso's front's middle face (low, the middle, high) seen from in
# front, its back's (the middle, high) from behind; the jeans' the front of a thigh or shin, upside
# down (figure.c's clothes: a limb's depth is behind him)

def paint_clothes(look):
    name, jacket, legs, skin, hair = look
    j, l, s = rgb(jacket), rgb(legs), rgb(skin)
    rnd = random.Random(sum(map(ord, name)) * 11)
    lo, mid, hi = canvas(TILE, TILE, j), canvas(TILE, TILE, j), canvas(TILE, TILE, j)
    back_mid, back_hi = canvas(TILE, TILE, j), canvas(TILE, TILE, j)
    jeans = canvas(TILE, TILE, l)
    if name == 'JAMIE':
        # Open on a black T-shirt with our own print: a broken circle and a bolt
        tee = [30, 30, 34]
        for cv in (lo, mid, hi):
            rect(cv, 3, 0, 13, 16, tee)
            for y in range(16):
                put(cv, 3, y, times(j, 0.6), 1.0)
                put(cv, 12, y, times(j, 0.6), 1.0)
                put(cv, 2, y, (160, 160, 150), 0.5 if y % 2 else 0.2)  # (the zip's teeth)
                put(cv, 13, y, (160, 160, 150), 0.5 if y % 2 == 0 else 0.2)
        for i in range(40):
            a = i / 40 * 6.283
            if not 0.6 < a < 1.2:
                put(mid, int(8 + 3.6 * math.cos(a)), int(5 + 3.6 * math.sin(a)), (200, 60, 48), 1.0)
        line(mid, 9, 1, 7, 5, (230, 220, 200), 1.0)
        line(mid, 7, 5, 9, 5, (230, 220, 200), 1.0)
        line(mid, 9, 5, 7, 9, (230, 220, 200), 1.0)
        rect(hi, 5, 0, 11, 2, times(s, 0.85))  # (his neck in the T-shirt's collar)
        line(hi, 5, 2, 11, 2, (60, 60, 64), 1.0)
        rect(lo, 3, 12, 13, 16, (44, 36, 30))  # his belt
        rect(lo, 7, 12, 9, 15, (180, 176, 160))
        # The jacket's back: its seams, a painted patch (our own: a red ring, a black bar across)
        for cv in (back_mid, back_hi):
            line(cv, 8, 0, 8, 16, times(j, 0.75), 0.5)
        ellipse(back_hi, 8, 9, 5.5, 5.5, (210, 200, 176), 1.0)
        ellipse(back_hi, 8, 9, 4.5, 4.5, (176, 44, 40), 1.0)
        ellipse(back_hi, 8, 9, 3.0, 3.0, (210, 200, 176), 1.0)
        rect(back_hi, 3, 8, 13, 10, (20, 20, 20))
        speckle(back_mid, 0, 0, 16, 16, times(j, 0.8), 0.15, rnd, 0.8)
    elif name == 'SHAZ':
        for cv in (lo, mid, hi, back_mid, back_hi):
            for y in range(TILE):
                for x in range(TILE):
                    sheen = 0.12 * (1 if (x + y // 2) % 7 < 2 else 0)
                    put(cv, x, y, times(j, 1.35), sheen)
        for cv in (lo, mid, hi):
            line(cv, 8, 0, 8, 16, (190, 170, 120), 0.9)  # the zip
            line(cv, 7, 0, 7, 16, times(j, 0.6), 0.8)
        for y in range(11, 16):  # the ribbed hem
            for x in range(TILE):
                put(lo, x, y, times(j, 0.75 if x % 2 else 0.9), 1.0)
        for y in range(0, 4):  # the ribbed collar
            for x in range(TILE):
                put(hi, x, y, times(j, 0.75 if x % 2 else 0.9), 1.0)
        line(back_mid, 8, 0, 8, 16, times(j, 0.7), 0.4)
        # A small embroidered swallow on her back, high up (our own)
        for (x, y) in ((5, 7), (6, 8), (7, 9), (8, 9), (9, 8), (10, 7), (8, 10), (7, 11), (9, 11)):
            put(back_hi, x, y, (40, 60, 110), 1.0)
        put(back_hi, 8, 9, (220, 200, 160), 1.0)
        # Black leggings: a sheen down them
        for y in range(TILE):
            put(jeans, 6, y, times(l, 1.8), 0.5)
            put(jeans, 7, y, times(l, 1.5), 0.4)
    elif name == 'KIERAN':
        # A tracksuit top zipped, a teal chevron across his chest and shoulders
        teal = [40, 128, 128]
        for cv in (lo, mid, hi):
            line(cv, 8, 0, 8, 16, (210, 210, 210), 0.9)
        for i in range(16):
            t = i
            for w in range(3):
                put(hi, t, int(6 + abs(t - 7.5) * 0.6) + w, teal, 1.0)
                put(back_hi, t, int(6 + abs(t - 7.5) * 0.6) + w, teal, 1.0)
        rect(hi, 4, 0, 12, 2, times(j, 0.8))
        rect(lo, 0, 13, 16, 16, times(j, 0.8))
        for x in range(0, 16, 2):
            line(lo, x, 13, x, 16, times(j, 0.7), 0.6)
        line(back_mid, 8, 0, 8, 16, times(j, 0.8), 0.4)
        for y in range(TILE):  # his joggers: a crease
            put(jeans, 8, y, times(l, 0.75), 0.6)
            put(jeans, 9, y, times(l, 1.2), 0.4)
    elif name == 'TERRY':
        # Open on a pale blue shirt, its buttons, its collar; the jacket's heavy wool
        shirt = [150, 170, 196]
        for cv in (lo, mid, hi):
            rect(cv, 4, 0, 12, 16, shirt)
            line(cv, 8, 0, 8, 16, times(shirt, 0.85), 0.7)
            for y in (3, 10):
                put(cv, 8, y, (230, 230, 230), 1.0)
            for y in range(16):
                put(cv, 4, y, times(j, 0.5), 1.0)
                put(cv, 11, y, times(j, 0.5), 1.0)
        rect(hi, 5, 0, 11, 2, times(s, 0.85))
        line(hi, 4, 0, 7, 4, times(shirt, 1.1), 1.0)
        line(hi, 11, 0, 8, 4, times(shirt, 1.1), 1.0)
        rect(lo, 4, 12, 12, 15, (40, 30, 24))  # his belt
        for cv in (back_mid, back_hi):
            speckle(cv, 0, 0, 16, 16, times(j, 1.4), 0.12, rnd, 0.8)
        for cv in (lo, mid, hi):
            speckle(cv, 0, 0, 4, 16, times(j, 1.4), 0.12, rnd, 0.8)
            speckle(cv, 12, 0, 16, 16, times(j, 1.4), 0.12, rnd, 0.8)
        # The donkey jacket's yoke across his shoulders: shiny black PVC
        rect(back_hi, 0, 0, 16, 9, (12, 12, 14))
        line(back_hi, 0, 9, 16, 9, (70, 70, 74), 1.0)
        for x in range(0, 16, 3):
            put(back_hi, x, 3, (90, 90, 96), 0.7)
        for y in range(TILE):  # faded jeans
            for x in range(TILE):
                put(jeans, x, y, times(l, 1.45), 0.35 * max(0, 1 - abs(x - 8) / 6))
        speckle(jeans, 0, 0, 16, 16, times(l, 1.3), 0.2, rnd, 0.6)
    elif name == 'DUNC':
        # A black bomber zipped up, a white T-shirt's neck at its collar, a ribbed hem
        for cv in (lo, mid, hi):
            line(cv, 8, 0, 8, 16, (120, 120, 124), 0.9)
        rect(hi, 5, 0, 11, 2, (220, 220, 214))
        for y in range(2, 5):
            for x in range(TILE):
                put(hi, x, y, times(j, 1.6 if x % 2 else 1.2), 1.0)
        for y in range(12, 16):
            for x in range(TILE):
                put(lo, x, y, times(j, 1.6 if x % 2 else 1.2), 1.0)
        for cv in (lo, mid, hi, back_mid, back_hi):
            speckle(cv, 0, 0, 16, 16, times(j, 2.2), 0.06, rnd, 0.6)
        line(back_mid, 8, 0, 8, 16, times(j, 1.8), 0.4)
        rect(back_hi, 0, 12, 16, 13, times(j, 1.8), 0.5)
        for y in range(TILE):
            put(jeans, 8, y, times(l, 0.7), 0.6)
    else:  # ZHOU
        # A pale jacket, a standing collar, dark frog buttons down its front
        for cv in (lo, mid, hi):
            line(cv, 8, 0, 8, 16, times(j, 0.82), 0.8)
            for y in (4, 11):
                line(cv, 5, y, 11, y, (40, 36, 34), 1.0)
                put(cv, 8, y, (24, 20, 20), 1.0)
                put(cv, 5, y - 1, (40, 36, 34), 0.8)
                put(cv, 11, y + 1, (40, 36, 34), 0.8)
        rect(hi, 4, 0, 12, 3, times(j, 0.92))
        line(hi, 4, 3, 12, 3, times(j, 0.7), 1.0)
        for cv in (lo, mid, hi, back_mid, back_hi):
            speckle(cv, 0, 0, 16, 16, times(j, 0.93), 0.1, rnd, 0.8)
        line(back_mid, 8, 0, 8, 16, times(j, 0.85), 0.5)
        rect(back_hi, 4, 0, 12, 3, times(j, 0.92))
        for y in range(TILE):  # loose trousers: their folds
            put(jeans, 4, y, times(l, 1.8), 0.4)
            put(jeans, 11, y, times(l, 1.8), 0.4)
    if name in ('JAMIE', 'TERRY'):
        # Denim: its twill, a seam down its side
        for y in range(TILE):
            for x in range(TILE):
                if (x + y) % 3 == 0:
                    put(jeans, x, y, times(l, 1.25), 0.5)
            put(jeans, 1, y, (150, 120, 70), 0.35)
        if name == 'JAMIE':
            for (x, y) in ((10, 4), (11, 5), (10, 6)):  # a rip
                put(jeans, x, y, (200, 196, 186), 0.9)
    # (the jeans' picture as the leg's face has it: upside down)
    jeans = [list(reversed(row)) for row in reversed(jeans)]
    return [lo, mid, hi, back_mid, back_hi, jeans]


# --- To the disc

def quantise(cv, most=14):
    # Its colours as VDP1's (5 bits each), down to most of them (k-means on those it has)
    pixels = [tuple(max(0, min(31, int(round(v * REFERENCE / 8.226)))) for v in p) for row in cv for p in row]
    colours = sorted(set(pixels))
    if len(colours) <= most:
        return pixels, colours
    counts = {}
    for p in pixels:
        counts[p] = counts.get(p, 0) + 1
    centres = [c for c, _ in sorted(counts.items(), key=lambda kv: -kv[1])]
    # (farthest first from the commonest, then k-means)
    chosen = [centres[0]]
    while len(chosen) < most:
        chosen.append(max(colours, key=lambda c: min(sum((c[i] - d[i]) ** 2 for i in range(3)) for d in chosen)))
    for _ in range(8):
        groups = [[] for _ in chosen]
        for c in colours:
            k = min(range(len(chosen)), key=lambda i: sum((c[j] - chosen[i][j]) ** 2 for j in range(3)))
            groups[k] += [c] * counts[c]
        chosen = [tuple(int(round(sum(g[j] for g in grp) / len(grp))) for j in range(3)) if grp else chosen[i]
                  for i, grp in enumerate(groups)]
    chosen = sorted(set(chosen))
    near = {c: min(chosen, key=lambda d: sum((c[j] - d[j]) ** 2 for j in range(3))) for c in colours}
    return [near[p] for p in pixels], chosen


def four_bit(cv):
    pixels, colours = quantise(cv)
    lut = [0] + [0x8000 | b << 10 | g << 5 | r for (r, g, b) in colours]
    index = {c: i + 1 for i, c in enumerate(colours)}
    texels = [index[p] for p in pixels]
    assert len(lut) <= 15 and len(cv[0]) % 8 == 0
    lut += [0] * (16 - len(lut))
    packed = bytes(texels[i] << 4 | texels[i + 1] for i in range(0, len(texels), 2))
    shown = [[(r * 8, g * 8, b * 8) for (r, g, b) in pixels[y * len(cv[0]):(y + 1) * len(cv[0])]] for y in range(len(cv))]
    return struct.pack('>HH16H', len(cv[0]), len(cv), *lut) + packed, shown


def cut(cv, x0, y0, w, h):
    return [row[x0:x0 + w] for row in cv[y0:y0 + h]]


def face_tiles(face):
    # The rows from the chin up (the picture's bottom first), each its two halves
    out = []
    bottom = FACE_H
    for h in ROWS:
        top = bottom - h
        out += [cut(face, 0, top, 16, h), cut(face, 16, top, 16, h)]
        bottom = top
    return out


def eye_tiles(face):
    top = FACE_H - ROWS[0] - ROWS[1] - ROWS[2]
    return [cut(face, 0, top, 16, ROWS[2]), cut(face, 16, top, 16, ROWS[2])]


def write_png(filename, image):
    h, w = len(image), len(image[0])
    raw = b''.join(b'\x00' + bytes(v for p in row for v in p) for row in image)
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xFFFFFFFF)
    with open(filename, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def main():
    out = bytearray(struct.pack('>HH', len(LOOKS) * 19, 0))
    preview = []
    for look in LOOKS:
        face = paint_face(look)
        shut = paint_face(look, shut=True)
        tiles = face_tiles(face) + [paint_ear(look, False), paint_ear(look, True), paint_hair(look)]
        tiles += paint_clothes(look) + eye_tiles(shut)
        assert len(tiles) == 19
        shown = []
        for t in tiles:
            data, seen = four_bit(t)
            out += data
            shown.append(seen)
        preview.append(shown)
    with open('cd/YK_FOLK.BIN', 'wb') as f:
        f.write(out)
    print(f'cd/YK_FOLK.BIN: {len(LOOKS) * 19} textures, {len(out) - 4} bytes in VDP1')
    # The preview: each look a row, its face put back together (as lit: x 1 / REFERENCE), then its
    # ears, hair, clothes and its eyes shut; 5 times as big
    scale, gap = 5, 4
    width = (32 + 16 * 9 + 32 + gap * 12) * scale
    height = (FACE_H + gap) * len(LOOKS) * scale
    image = [[(40, 40, 44)] * width for _ in range(height)]
    def blit(tile, x0, y0):
        for y, row in enumerate(tile):
            for x, (r, g, b) in enumerate(row):
                c = tuple(min(255, int(v / REFERENCE)) for v in (r, g, b))
                for yy in range(scale):
                    for xx in range(scale):
                        image[(y0 + y) * scale + yy][(x0 + x) * scale + xx] = c
    for n, shown in enumerate(preview):
        y0 = n * (FACE_H + gap)
        bottom = FACE_H
        for r, h in enumerate(ROWS):
            top = bottom - h
            blit(shown[2 * r], 0, y0 + top)
            blit(shown[2 * r + 1], 16, y0 + top)
            bottom = top
        x = 32 + gap
        for k in list(range(8, 17)) + [17]:
            tile = shown[k]
            if k == 17:
                tile = [shown[17][i] + shown[18][i] for i in range(len(shown[17]))]
            blit(tile, x, y0)
            x += len(tile[0]) + gap
    write_png('tools/folk_preview.png', image)
    print('tools/folk_preview.png')


if __name__ == '__main__':
    main()
