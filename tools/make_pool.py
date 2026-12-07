"""
Generates cd/POOL.TGA: the floor of Backup RAM's kept state, the pool of light Zhou Xuefeng stands
in, for VDP2's rotating background (RBG0) as an "island": the picture once, its top left cell (8 x
8 texels, black here) repeated round it for ever (jo_vdp2_set_rbg0_plane_a_8bits_island). So the
black goes on to the horizon.

It was VDP1's before (kept_draw.c, 2026-11-30 to 2026-12-03): 48 gouraud quads, 16 spokes and 3
rings. VDP1's time is the pixels it fills, and the floor filled most of the screen; VDP2 draws it
for nothing, so that time goes to him, the rain and his shadow. The light is the same: the stone's
colour, its gouraud level (16: as it is) + 12 at the middle, + 7 at 100 out, - 4 at 160, - 16
(black) at 224, straight between (as VDP1 blended it across each quad), blue 2 more where it's lit
(the wet stone's cold shine). Worked out per texel, and smoother than VDP1's: round, not 16 sided.

VDP2 has no filtering and 5 bits a channel: a gradient is steps of 1 in 32, rings on the floor. So
each texel's colour is dithered between the two steps either side of it (a 4 x 4 ordered pattern):
the rings break up into a fine grain, as wet stone has.

SIZE texels across cover POOL_UNITS of world (main.c's KEPT_FLOOR_TEXELS and KEPT_FLOOR_UNITS: keep
them the same): 448 / 256 = 1.75 units a texel, the pool's 224 out to the edges.

    python tools/make_pool.py          # the pool
    python tools/make_pool.py --test   # a test pattern, to check where the picture lands (below)

The test pattern: the pool's grey, a grid line every 32 texels (56 units), a white ring at 100 (his
light's radius), a red bar from the middle to the picture's right (+x, the texels' columns), a
green one to its top (the first rows of the file as seen, top-down): which way they point on the
floor says how the picture's turned. Run make again after either.
"""
import math
import struct
import sys

SIZE = 256          # texels a side (a multiple of 8): main.c's KEPT_FLOOR_TEXELS
POOL_UNITS = 448    # world units it covers: main.c's KEPT_FLOOR_UNITS

STONE = (12, 12, 14)                                   # 5 bits a channel: RGB(96, 100, 116), as on VDP1
RINGS = ((0, 28), (100, 23), (160, 12), (224, 0))      # (radius, gouraud level): kept_draw.c's pool, as it was (100: kept.h's KEPT_LIGHT_RADIUS)
BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def level(r):
    """The gouraud level (16: the stone as it is) r units from the middle: straight between the rings"""
    for (r0, g0), (r1, g1) in zip(RINGS, RINGS[1:]):
        if r <= r1:
            return g0 + (g1 - g0) * (r - r0) / (r1 - r0)
    return 0.0


def colour(r):
    """The colour r out, 5 bits a channel, before the dither (fractions kept)"""
    g = level(r)
    add = g - 16
    blue = 2 * min(1.0, max(0.0, g - 16))   # (the shine: 2 more where it's lit, eased in at 16)
    return tuple(max(0.0, min(31.0, c + add + (blue if i == 2 else 0))) for i, c in enumerate(STONE))


def dither(c, x, y):
    """A 5 bit channel: the step below or above, by the 4 x 4 pattern (black stays black)"""
    t = (BAYER[y & 3][x & 3] + 0.5) / 16.0
    lo = math.floor(c)
    return int(lo + (1 if c - lo > t else 0)) if c > 0.0 else 0


def texel(x, y, test):
    # The texel's middle, in world units from the picture's middle
    u = (x + 0.5) * POOL_UNITS / SIZE - POOL_UNITS / 2
    v = (y + 0.5) * POOL_UNITS / SIZE - POOL_UNITS / 2
    r = math.hypot(u, v)
    c = colour(r)
    if test:
        if (x % 32 == 0 or y % 32 == 0) and r < 224:
            return (20, 20, 24)
        if abs(r - 100) < 2.5:
            return (31, 31, 31)
        if abs(v) < 4 and u > 20:
            return (31, 0, 0)        # red: to the picture's right
        if abs(u) < 4 and v < -20:
            return (0, 31, 0)        # green: to its top
    return tuple(dither(ch, x, y) for ch in c)


def main():
    test = '--test' in sys.argv[1:]
    rows = [[texel(x, y, test) for x in range(SIZE)] for y in range(SIZE)]   # top row first
    # The palette: black first (the border cell's), then each colour used
    palette = [(0, 0, 0)]
    index = {(0, 0, 0): 0}
    for row in rows:
        for c in row:
            if c not in index:
                index[c] = len(palette)
                palette.append(c)
    assert len(palette) <= 255, 'jo palettes hold 255 colours'
    assert rows[0][0] == (0, 0, 0), 'the top left cell is the border: black'
    header = struct.pack('<BBBHHBHHHHBB',
                         0,                       # no image ID
                         1,                       # a colour map (palette)
                         1,                       # uncompressed, colour-mapped
                         0, len(palette), 24,     # palette: first entry, count, bits an entry
                         0, 0, SIZE, SIZE,
                         8,                       # bits a pixel
                         0x20)                    # top-left origin: the rows as listed above
    tga_palette = b''.join(bytes((b << 3, g << 3, r << 3)) for (r, g, b) in palette)   # BGR, 8 bits
    pixels = bytes(index[c] for row in rows for c in row)
    with open('cd/POOL.TGA', 'wb') as f:
        f.write(header + tga_palette + pixels)
    print('cd/POOL.TGA: %dx%d, %d colours%s' % (SIZE, SIZE, len(palette), ' (test pattern)' if test else ''))


if __name__ == '__main__':
    main()
