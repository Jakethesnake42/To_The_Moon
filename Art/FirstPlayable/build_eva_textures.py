"""Builds the EVA UI texture for To the Moon (milestone 4F, stage F6a).

Brief: Docs/Art/EVA_Brief.md section 8 ("T_UI_HelmetFrame"). Plain system Python with Pillow, no Blender:
  python Art/FirstPlayable/build_eva_textures.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_UI_HelmetFrame.png   RGBA 1920 x 1080, straight alpha, transparent middle

The helmet as the wearer sees it, flat (the clean-image rule: no gradients): an Ink rim band 1.5 % of the width round the
edge with rounded inner corners (r 120 px), the Hull Cream neck ring rising from 3 % of the height in the middle to 9 % at
the corners with a 6 px Ink inner edge and eight chrome rivets, a Hull Cream half-disc ear on each side at mid-height with a
chrome rim, two Starlight glint strips at 25 % alpha in the upper left. The middle 80 % of the width and 82 % of the height
stays empty (asserted). Drawn at 2x and resized with LANCZOS. Colours from Textures/Palette.csv by swatch name.
Import: UserInterface2D, sRGB, no mips (import_to_unreal.py --set EVA, with the icons).
"""
import csv
import math
import os
import sys

from PIL import Image, ImageDraw

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
os.makedirs(ICON_DIR, exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name, a=255):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)


W, H = 1920, 1080
K = 2                                        # drawn at 2x
SW, SH = W * K, H * K
img = Image.new('RGBA', (SW, SH), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# the neck ring: a band along the bottom whose top edge rises from 3 % (middle) to 9 % (corners) of the height
def ring_top(x):
    u = (x / SW - 0.5) * 2                   # -1 .. 1
    return SH * (1 - (0.03 + 0.06 * u * u))


top = [(x, ring_top(x)) for x in range(0, SW + 1, 16)]
d.polygon(top + [(SW, SH), (0, SH)], fill=C('HullCream'))
EDGE = 6 * K
d.line(top, fill=C('Ink'), width=EDGE)
for k in range(8):                           # eight rivets spaced along the ring, centred in the band
    x = SW * (0.08 + 0.84 * k / 7)
    y = (ring_top(x) + SH) / 2 + 0.008 * SH
    r = 9 * K
    d.ellipse((x - r - 3 * K, y - r - 3 * K, x + r + 3 * K, y + r + 3 * K), fill=C('Ink'))
    d.ellipse((x - r, y - r, x + r, y + r), fill=C('ChromeTrim'))

# the ear discs: half-discs on the side edges at mid-height, 4 % of the width deep, chrome rim
er = 0.04 * SW
for cx in (0, SW):
    box = (cx - er, SH / 2 - er, cx + er, SH / 2 + er)
    d.ellipse((box[0] - 8 * K, box[1] - 8 * K, box[2] + 8 * K, box[3] + 8 * K), fill=C('ChromeTrim'))
    d.ellipse((box[0] - 2 * K, box[1] - 2 * K, box[2] + 2 * K, box[3] + 2 * K), fill=C('Ink'))
    d.ellipse(box, fill=C('HullCream'))

# two glint strips (upper left), curved like the helmet's: Starlight at 25 % alpha, on their own layer
gl = Image.new('RGBA', (SW, SH), (0, 0, 0, 0))
gd = ImageDraw.Draw(gl)
for (cx, cy, r0, r1, a0, a1) in ((0.36, 0.62, 0.50, 0.535, 200, 232), (0.36, 0.62, 0.56, 0.575, 206, 226)):
    outer = [(cx * SW + r1 * SW * math.cos(math.radians(a)), cy * SH + r1 * SW * math.sin(math.radians(a)))
             for a in [a0 + (a1 - a0) * t / 24 for t in range(25)]]
    inner = [(cx * SW + r0 * SW * math.cos(math.radians(a)), cy * SH + r0 * SW * math.sin(math.radians(a)))
             for a in [a1 - (a1 - a0) * t / 24 for t in range(25)]]
    gd.polygon(outer + inner, fill=C('Starlight', 64))
img = Image.alpha_composite(img, gl)
d = ImageDraw.Draw(img)

# the Ink rim band round the outer edge, rounded inner corners r 120 px
band = int(0.015 * SW)
mask = Image.new('L', (SW, SH), 255)
md = ImageDraw.Draw(mask)
md.rounded_rectangle((band, band, SW - band, SH - band), radius=120 * K, fill=0)
ink = Image.new('RGBA', (SW, SH), C('Ink'))
img.paste(ink, (0, 0), mask)

out = img.resize((W, H), Image.LANCZOS)
x0, x1, y0, y1 = int(W * 0.10), int(W * 0.90), int(H * 0.09), int(H * 0.91)
assert out.crop((x0, y0, x1, y1)).getextrema()[3][1] == 0, 'the middle 80 % x 82 % must stay empty'
path = os.path.join(ICON_DIR, 'T_UI_HelmetFrame.png')
out.save(path)
print('wrote', path)
