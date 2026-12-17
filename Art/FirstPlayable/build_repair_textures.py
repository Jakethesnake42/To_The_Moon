"""Builds the inside-repairs UI texture for To the Moon (milestone 4F, stage F5).

Brief: Docs/Art/InsideRepairs_Brief.md ("Foam, steam and the fire's size": T_UI_FoamSplat). Plain system Python with
Pillow, no Blender:
  python Art/FirstPlayable/build_repair_textures.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_UI_FoamSplat.png   RGBA 512, straight alpha, transparent background

The screen splat a crew member sees for 2 s after a foam hit: three lumpy Starlight blobs with EarthSky inner shading and a
6 px Ink outline, hugging the lower-left and upper-right corners; the middle 50 % of the frame (0.25-0.75 both ways) stays
empty for the crosshair. Drawn at 2048 and resized to 512 with LANCZOS. Colours from Textures/Palette.csv by swatch name.
Import: UserInterface2D, sRGB, no mips (import_to_unreal.py --set InsideRepairs, with the icons).
"""
import csv
import math
import os
import random
import sys

from PIL import Image, ImageDraw

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
os.makedirs(ICON_DIR, exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


S, FINAL = 2048, 512
K = S / FINAL
OUTLINE = 6 * K                 # 6 px Ink outline at 512
RNG = random.Random(17)         # the same splat on every rebuild


def lumpy(cx, cy, r, lobes, phase, n=96, grow=0.0):
    """A rounded lumpy blob outline (fractions of S for the centre, r in px), grown by `grow` px."""
    pts = []
    for k in range(n):
        a = 2 * math.pi * k / n
        rr = r * (1 + 0.13 * math.cos(lobes * a + phase) + 0.05 * math.sin(3 * a + 2 * phase)) + grow
        pts.append((cx * S + rr * math.cos(a), cy * S + rr * math.sin(a)))
    return pts


# (centre x, centre y, radius as a fraction of S, lobes); y down. Each stays clear of the middle square 0.25-0.75.
BLOBS = [(0.07, 0.93, 0.175, 7), (0.30, 0.97, 0.085, 5), (0.93, 0.07, 0.16, 6)]
img = Image.new('RGBA', (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
shapes = [(cx, cy, r * S, lobes, RNG.uniform(0, 2 * math.pi)) for cx, cy, r, lobes in BLOBS]
for cx, cy, r, lobes, ph in shapes:                     # the Ink outlines first, so touching blobs merge
    d.polygon(lumpy(cx, cy, r, lobes, ph, grow=OUTLINE), fill=C('Ink'))
for cx, cy, r, lobes, ph in shapes:
    d.polygon(lumpy(cx, cy, r, lobes, ph), fill=C('Starlight'))
for cx, cy, r, lobes, ph in shapes:                     # EarthSky inner shading toward the frame edge (away from the light)
    for k, (dx, dy, s) in enumerate(((0.16, 0.14, 0.42), (-0.22, 0.30, 0.22), (0.34, -0.12, 0.18))):
        d.polygon(lumpy(cx + dx * r / S, cy + dy * r / S, s * r, 5, ph + k), fill=C('EarthSky'))
mid = img.crop((S // 4, S // 4, 3 * S // 4, 3 * S // 4))
assert mid.getextrema()[3][1] == 0, 'the middle 50 % must stay empty (crosshair)'
img.resize((FINAL, FINAL), Image.LANCZOS).save(os.path.join(ICON_DIR, 'T_UI_FoamSplat.png'))
print('wrote', os.path.join(ICON_DIR, 'T_UI_FoamSplat.png'))
