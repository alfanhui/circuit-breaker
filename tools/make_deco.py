"""
Generates the city towers' side textures (src/level.c, grey_side_add; the pause menu's "City walls"):
dark art deco piers in blue. (The orange along each roof's edge isn't in here: it's a strip of its
own, in level.c's grey_side_add (CITY_CORNICE), as a line at the top would slide down the wall with the trims)

Why only patterns that run up the wall: the game trims a tower's side every frame (the screen's
top and bottom, the roof you stand on, the towers in front), and VDP1 stretches the whole texture
over whatever's left of the quad. A pattern that changed going up the wall (a crown, a chevron)
would slide and squash as you moved. One that changes only along the wall, the same at every
height, looks the same however much is cut off the top or the foot.

Each pattern comes in two copies, because of how level.c lists a side's corners:
  upright (most sides): LB, LT, RT, RB. VDP1 puts the texture's top-left on the first corner and
      its top-right on the second, so the texture's x runs up the wall from the foot, and its y
      along the wall. A pattern across the wall is a pattern down the texture's rows: *_U
  lying (a wide side square on to you: level_side_lies): LT, RT, RB, LB. The texture lies the
      usual way, x along the wall, y down it: *_L
So both copies show the same thing on the wall, and a side switching between the two doesn't
flip its stripes round.

  cd/PIERS_U.TGA  16 x 64   piers, for upright sides
  cd/PIERS_L.TGA  64 x 16   the same, for lying sides

VDP1 limits: width a multiple of 8, height at most 255. jo's near subdivision (tiles for the
quads that cross the near plane) wants both multiples of 16.
24-bit: jo gives every 8-bit VDP1 sprite the first palette loaded (make_wall.py has the story).
Usage (from the project folder):  python tools/make_deco.py
"""
import struct

ACROSS = 64  # texels along one side: a tower is 500 wide, so ~8 units a texel
DEEP = 16    # texels up it: the pattern's the same all the way up, so as few as jo allows
# Art deco, after night-lit 1930s towers: a near-black navy body, and thin piers of blue light in
# three steps, mostly the dark showing between them. Gouraud fog only ever darkens these
# (object_fog_vdp1.h), so they can be bright. (A first try, 2026-11-24, had cores 6 texels wide
# in a near-white blue: the towers read as a barcode, not as buildings)
BODY = (8, 10, 30)
DIM = (16, 26, 70)
MID = (30, 66, 170)
BRIGHT = (80, 150, 255)

# The pattern across a side, texel -> colour (BODY where nothing's listed). Mirrored about the
# middle. A tower's side touches its neighbour's in a 2 x 2 block, so each edge carries half a
# pier: two sides side by side make one whole one, as the arena's wall pieces do with their lines
HALF = ACROSS // 2
PIERS = {}
for x, colour in (
    (0, MID), (1, DIM),                  # half a pier at the edge
    (12, DIM),                           # a thin rib a fifth in
    (26, DIM), (29, MID),                # steps in to the middle pier: dim, mid ...
    (31, BRIGHT),                        # ... and its bright core (31 and 32: mirrored)
):
    PIERS[x] = colour
    PIERS[ACROSS - 1 - x] = colour


def pier(along):
    return PIERS.get(along, BODY)


def write_tga(filename, width, height, colour_at):
    """colour_at(x, y), y = 0 the image's top row. 24-bit, bottom-left origin (rows stored bottom first, BGR)."""
    assert width % 16 == 0 and height % 16 == 0 and height <= 255
    pixels = bytearray()
    for y in reversed(range(height)):
        for x in range(width):
            pixels += bytes(reversed(colour_at(x, y)))
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 24, 0)
    with open(filename, 'wb') as f:
        f.write(header + pixels)
    print(f'{filename}: {width}x{height}, {width * height * 2 // 1024} KB in VDP1')


# Upright: texture x up the wall, y along it. Lying: x along, y down
write_tga('cd/PIERS_U.TGA', DEEP, ACROSS, lambda x, y: pier(y))
write_tga('cd/PIERS_L.TGA', ACROSS, DEEP, lambda x, y: pier(x))

