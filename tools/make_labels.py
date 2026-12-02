"""
Generates the CD block room's panel labels (src/level.c, cd_panel_labels_add): the names printed
on the panel, as a real control desk has them. In the room, not over the screen (docs/CD_BLOCK.md,
"No prompts"): they're part of the panel, lit by its tube like the rest of it.

How big: at the panel a world unit is about 0.6 of a screen pixel (cd_puzzle.steps' shots: the
window's 320 units are ~185 pixels). A letter needs a pixel a texel to be read at all, so a texel
is 2 world units (LABEL_UNITS in the header): a letter's 10 x 14 units. That's too big for words on
the power buttons (28 x 20 units: "CHG1" would be 46 wide), so they carry signs instead: + charges,
- dumps, and the arrows pour down (C1, the upper meter, into C2) or up.

One picture, each label a row of it; jo cuts the rows into sprites of their own when it's loaded
(jo_sprite_add_tga_tileset: one file read from the CD, not sixteen). VDP1 has no UV coordinates:
it stretches a whole sprite over a quad, so each label is its own sprite.

The letters are a 5 x 7 pixel font, a column apart. A label's sprite is as wide as its text,
rounded up to VDP1's multiple of 8, the text centred in it; 8 rows high: the 7 of a letter, then
one clear. Magenta is see-through (the key it's loaded with).

  cd/LABELS.TGA                 its tiles about 6 KB in VDP1
  src/game/cd_panel_labels.h    the tiles for jo, and each label's size: written here, not by hand

Usage (from the project folder):  python tools/make_labels.py
"""
import struct

KEY = (255, 0, 255)          # see-through
INK = (200, 214, 236)        # printed: a pale cyan-white (dimmed with the room's light in game)
ROW = 8                      # each label's rows: 7 of a letter, 1 clear
STEP = 6                     # a letter's 5 columns and a gap
UNITS = 2                    # world units a texel
ZONE_PITCH = 16 // UNITS     # the sled's notches are 16 units apart (src/game/cd_panel.c): 8 texels
ZONE_MARGIN = 4              # texels either side of the zones' rows: the end numbers stick out

# The 5 x 7 letters, shared with the manual (tools/font5x7.py)
from font5x7 import FONT

# (its name in C, its text; or for the zones' rows, the zones whose first minute it shows)
LABELS = [
    ('LASER', 'LASER'),            # over the power column
    ('ONE', '1'),                  # beside C1's meter
    ('TWO', '2'),                  # beside C2's
    ('CHARGE', '+'),               # on the charge buttons
    ('DUMP', '-'),                 # on the dump buttons
    ('POUR_DOWN', 'v'),            # pour C1 (the upper meter) into C2
    ('POUR_UP', '^'),              # and C2 into C1
    ('FOCUS', 'FOCUS'),            # over the focus dial
    ('LOCK', 'LOCK'),              # on the focus lock (a padlock sign read as an 8: the word)
    ('PARITY', 'PARITY'),          # under the parity grid
    ('SLED', 'SLED'),              # left of the sled
    ('ZONES_EVEN', (0, 2, 4, 6)),  # over the sled: zones 0, 2, 4, 6's first minute (00, 18 ...)
    ('ZONES_ODD', (1, 3, 5, 7)),   # under it: 1, 3, 5, 7's (09, 27 ...). Side by side they'd touch
    ('TRACK', 'TRK'),              # under the jog
    ('SPIN', 'SPN'),               # under the spindle
    ('BIT', 'BIT'),                # under bit's switch
]

# The readout's characters over the window (game/cd_window.h): not sprites but their bits, written
# to the header. The program draws the readout's picture from them when its text changes (level.c,
# cd_readout_draw): one textured quad for the whole display. The power column's displays too
# (charge / size: level.c, cd_power_add). (A quad a character, 40, cost a
# fifth of a frame at the panel: cd_window_cpu.steps)
# All of them since the manual (game/cd_manual.c, docs/CD_BLOCK.md "The manual") prints whole pages: the
# letters, the digits, and the stops and signs its text uses
GLYPHS = "0123456789:->ABCDEFGHIJKLMNOPQRSTUVWXYZ/.,'()?!=+"


def text_width(text):
    return len(text) * STEP - 1  # no gap after the last letter


def draw(rows, x, y, text):
    for i, ch in enumerate(text):
        glyph = FONT[ch]
        for gy in range(7):
            for gx in range(5):
                if glyph[gy] & (0x10 >> gx):
                    rows[y + gy][x + i * STEP + gx] = INK


widths = []
for _, text in LABELS:
    if isinstance(text, tuple):
        widths.append(ZONE_MARGIN + 8 * ZONE_PITCH + ZONE_MARGIN)  # 72: the sled's 8 zones, and margins
    else:
        widths.append((text_width(text) + 7) & ~7)  # VDP1: a multiple of 8 wide
WIDTH = max(widths)
HEIGHT = ROW * len(LABELS)
# Each tile: x, y, width (a label a row of the picture)
tiles = [(0, k * ROW, widths[k]) for k in range(len(LABELS))]
rows = [[KEY] * WIDTH for _ in range(HEIGHT)]
for k, (_, text) in enumerate(LABELS):
    y = k * ROW
    if isinstance(text, tuple):
        # Each zone's first minute (9 a zone: docs/CD_BLOCK.md) centred on its notch: notch z's
        # middle is ZONE_MARGIN + ZONE_PITCH / 2 + z * ZONE_PITCH texels in, a number's 11 wide
        for zone in text:
            number = '%02d' % (9 * zone)
            middle = ZONE_MARGIN + ZONE_PITCH // 2 + zone * ZONE_PITCH
            draw(rows, middle - (text_width(number) + 1) // 2, y, number)
    else:
        draw(rows, (widths[k] - text_width(text)) // 2, y, text)

# 24-bit, bottom row first, BGR (as tools/make_skyline.py)
pixels = bytearray(c for row in reversed(rows) for colour in row for c in reversed(colour))
header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, WIDTH, HEIGHT, 24, 0)
with open('cd/LABELS.TGA', 'wb') as f:
    f.write(header + pixels)

with open('src/game/cd_panel_labels.h', 'w', newline='\n') as f:
    f.write('#ifndef __CD_PANEL_LABELS_H__\n#define __CD_PANEL_LABELS_H__\n\n')
    f.write('/*\n * Written by tools/make_labels.py (with cd/LABELS.TGA): change that, not this.\n')
    f.write(' * The CD block panel\'s labels: one sprite each, cut from cd/LABELS.TGA\n */\n\n')
    f.write(f'#define CD_PANEL_LABEL_UNITS {UNITS} // world units a texel\n')
    f.write(f'#define CD_PANEL_LABEL_ROWS {ROW} // a label\'s height in texels: 7 of a letter, 1 clear under it\n')
    f.write(f'#define CD_PANEL_LABEL_ZONE_MARGIN {ZONE_MARGIN} // texels either side of the sled\'s zones\n\n')
    f.write('enum\n{\n')
    for name, text in LABELS:
        f.write(f'\tCD_PANEL_LABEL_{name}, // {text if isinstance(text, str) else "zones " + str(text)}\n')
    f.write('\tCD_PANEL_LABELS\n};\n\n')
    f.write(f'#define CD_PANEL_GLYPH_CHARS "{GLYPHS}"\n\n')
    # The readout's glyphs as bits, for its picture drawn by the program (level.c,
    # cd_readout_draw): 7 rows of 5 bits each, the left column the high bit (0x10)
    f.write('// The glyphs\' rows as bits (7 a glyph, the left column 0x10): the readout\'s drawn from them\n')
    f.write('#define CD_PANEL_GLYPH_BITS \\\n\t{ \\\n')
    for ch in GLYPHS:
        f.write('\t\t{' + ', '.join('0x%02X' % b for b in FONT[ch]) + '}, \\\n')
    f.write('\t}\n\n')
    f.write('// Each label\'s tile of the picture (x, y, width, height in texels): jo_sprite_add_tga_tileset\'s\n')
    f.write('#define CD_PANEL_LABEL_TILES \\\n\t{ \\\n')
    for x, y, w in tiles:
        f.write(f'\t\t{{{x}, {y}, {w}, {ROW}}}, \\\n')
    f.write('\t}\n\n#endif\n')

print(f'cd/LABELS.TGA: {WIDTH}x{HEIGHT}, {sum(w for _, _, w in tiles) * ROW * 2} bytes in VDP1 (its tiles), {len(tiles)} sprites; src/game/cd_panel_labels.h')
for row in rows:
    print(''.join('.' if c == KEY else '#' for c in row))
