"""Builds the asleep sticker for To the Moon (passenger stage 13, shore leave): T_Pax_Asleep_Zzz.

Brief: Docs/Art/Brief_Stage13_Lounge.md, section 13. Plain system Python with Pillow, no Blender:
  python Art/FirstPlayable/build_zzz_icon.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_Pax_Asleep_Zzz.png     RGBA 128, straight alpha, transparent background

Three Ink letters Z z z rising left to right on a small Hull Cream round thought bubble (a body with two soft bumps and
two trailing dots to the lower left, toward the mood face it sits on). Same sticker style as the mood faces and want
bubbles (build_mood_icons.py): drawn at 1024, Starlight rim, Ink outline centred on the shape edge, flat fill, Ink
strokes with round caps and joins, resized with LANCZOS. Colours come from Textures/Palette.csv by swatch name. No
colour beyond cream and Ink: asleep is a state, not a mood.

The checks print: the alpha bounds (the sticker must not touch the canvas edge), the smallest gap between the letters'
ink and the Ink outline, and the smallest gap between two letters (both in px at 1024, then at 128).
"""
import csv
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
os.makedirs(ICON_DIR, exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


S = 1024                    # working size
FINAL = 128
STROKE = 72                 # Ink outline (9 px at 128); a touch heavier than the faces, it is shown at half their size
RIM = 36                    # Starlight rim outside the outline

# the bubble (centre-line radii, so the Ink outline is centred on these circles): a round body with one soft bump at the
# upper right where the small z sits, and two trailing dots to the lower left, toward the mood face. Fitted so every
# letter clears the outline by >= 32 px (4 px at 128) and the sticker stays >= 30 px off the canvas edge.
BODY = (482, 429, 299)
BUMPS = [(734, 276, 171)]
DOTS = [(219, 786, 35), (128, 910, 9)]          # solid Ink dots, as the want bubble's

# letters: (centre x, centre y, size, stroke) in px at 1024; Z big at the lower left, rising to a small z upper right
LETTERS = [(386, 457, 141, 55), (582, 358, 106, 46), (740, 259, 79, 38)]


def disc(d, cx, cy, r, fill):
    if r > 0:
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)


def stroke(d, pts, col, w):
    for a, b in zip(pts, pts[1:]):
        d.line([a, b], fill=col, width=int(w))
    for p in pts:
        disc(d, p[0], p[1], w / 2, col)


def circles():
    return [BODY] + BUMPS + DOTS


def bubble(d):
    for grow, col in ((STROKE / 2 + RIM, C('Starlight')), (STROKE / 2, C('Ink')), (-STROKE / 2, C('HullCream'))):
        for cx, cy, r in circles():
            disc(d, cx, cy, r + grow, col)


def z_pts(cx, cy, size):
    h = size / 2
    w = size * 0.46        # a touch narrower than tall: reads as a letter, not a box
    return [(cx - w, cy - h), (cx + w, cy - h), (cx - w, cy + h), (cx + w, cy + h)]


def letters(d, col):
    for cx, cy, size, sw in LETTERS:
        stroke(d, z_pts(cx, cy, size), col, sw)


def draw():
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    bubble(d)
    letters(d, C('Ink'))
    return im


def mask(fn):
    m = Image.new('L', (S, S), 0)
    fn(ImageDraw.Draw(m))
    return m


def edge_pts(m, step=1):
    """Boundary pixels of a mask as (x, y) tuples (every step-th one)."""
    e = ImageChops.subtract(m, m.filter(ImageFilter.MinFilter(3)))
    w = e.width
    pts = [(i % w, i // w) for i, v in enumerate(e.getdata()) if v]
    return pts[::step]


def gap_to_outline(m):
    """Smallest distance in px from the mask's ink to the bubble's Ink outline: for each boundary pixel, the distance
    to the edge of the deepest fill disc it sits in (a lower bound where discs overlap, so never over-reported)."""
    best = 1e9
    for x, y in edge_pts(m):
        best = min(best, max(r - STROKE / 2 - math.hypot(x - cx, y - cy) for cx, cy, r in circles()))
    return round(best)


def gap_between(a, b):
    if ImageChops.multiply(a, b).getbbox():
        return 0
    pa, pb = edge_pts(a, 3), edge_pts(b, 3)
    return round(min(math.hypot(x0 - x1, y0 - y1) for x0, y0 in pa for x1, y1 in pb))


def checks(im):
    box = im.getchannel('A').getbbox()
    print('ZZZ alpha bounds (1024 px):', box, 'margin', min(box[0], box[1], S - box[2], S - box[3]))
    each = [mask(lambda d, L=L: stroke(d, z_pts(*L[:3]), 255, L[3])) for L in LETTERS]
    gaps_out = [gap_to_outline(m) for m in each]
    gaps_ll = [gap_between(each[i], each[i + 1]) for i in range(len(each) - 1)]
    k = S / FINAL
    print('ZZZ letter-to-outline gaps (1024 px):', gaps_out, '(128 px: %s)' % [round(g / k, 1) for g in gaps_out])
    print('ZZZ letter-to-letter gaps (1024 px):', gaps_ll, '(128 px: %s)' % [round(g / k, 1) for g in gaps_ll])


if __name__ == '__main__':
    big = draw()
    checks(big)
    out = big.resize((FINAL, FINAL), Image.LANCZOS)
    path = os.path.join(ICON_DIR, 'T_Pax_Asleep_Zzz.png')
    out.save(path)
    print('ZZZ wrote', path)
