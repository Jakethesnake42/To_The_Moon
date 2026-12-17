"""Builds the EVA UI texture for To the Moon (milestone 4F, stage F6a; elliptical visor Dec 2026).

Brief: Docs/Art/EVA_Brief.md section 8 ("T_UI_HelmetFrame"), with Jake's change: an elliptical visor whose edge darkens
in a soft vignette into the helmet rim, instead of the square-cut frame. Plain system Python with Pillow, no Blender:
  python Art/FirstPlayable/build_eva_textures.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_UI_HelmetFrame.png   RGBA 1920 x 1080, straight alpha, transparent middle

The helmet as the wearer sees it. The texture is stretched over the whole view, so the shape is set in screen fractions
(u, v from -1 to 1, centre 0) and an ellipse here stays an ellipse on 16:9, 16:10 and 21:9 (just wider or narrower):
- The visor: the ellipse r = sqrt((u / 1.04)^2 + (v / 1.10)^2). Clear inside r 0.80; from there an Ink vignette
  (smoothstep, eased in) darkens to the solid Ink rim at r 1.12. The corners are solid rim; the middles of the top and
  side edges stay light (top centre about 15 %, side middles about 35 %), so the ellipse reads and nothing is square.
- The neck ring along the bottom: a Hull Cream arc rising from 3 % of the height in the middle to 9 % at the corners, a
  6 px Ink inner edge and eight Chrome Trim rivets (r 9 px, 3 px Ink rim) between 16 % and 84 % of the width.
- The ear discs: Hull Cream half-discs on the side edges at mid-height, 4 % of the width deep, Chrome Trim rim.
- The vignette is laid over the ring and the discs (they sink into the rim at the corners), then two Starlight glint
  arcs at 25 % alpha follow the visor edge in the upper left, on the glass.
The clear ellipse (r < 0.80, which holds the middle 60 % x 60 %) stays empty (asserted). Hard shapes are drawn at 2x
and resized with LANCZOS; the vignette is computed at 1x. Colours from Textures/Palette.csv by swatch name.
Prints the frame's alpha under each HUD element (ToTheMoonHUD.cpp positions) at 16:9, 16:10 and 21:9: the "HUD READ"
lines in the README.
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
K = 2                                        # hard shapes drawn at 2x
SW, SH = W * K, H * K

# the visor ellipse (screen fractions, centre 0, edges +-1)
EA, EB = 1.04, 1.10                          # semi-axes: a touch past the edges, so the edge middles stay light
R0, R1 = 0.80, 1.12                          # clear inside R0, solid rim from R1
EASE = 1.35                                  # > 1: the vignette stays light longer, then closes into the rim


def ell_r(u, v):
    return math.sqrt((u / EA) ** 2 + (v / EB) ** 2)


def vig_alpha(r):
    """0..1: the Ink vignette's alpha at ellipse radius r."""
    if r <= R0:
        return 0.0
    if r >= R1:
        return 1.0
    t = ((r - R0) / (R1 - R0)) ** EASE
    return t * t * (3 - 2 * t)


def uv(px, py, w=W, h=H):
    return (px + 0.5) / w * 2 - 1, (py + 0.5) / h * 2 - 1


# ---- the hard parts (2x): neck ring, rivets, ear discs
parts = Image.new('RGBA', (SW, SH), C('Ink', 0))
d = ImageDraw.Draw(parts)


def ring_top(x):                             # the ring's top edge: 3 % of the height in the middle, 9 % at the corners
    u = (x / SW - 0.5) * 2
    return SH * (1 - (0.03 + 0.06 * u * u))


top = [(x, ring_top(x)) for x in range(0, SW + 1, 16)]
d.polygon(top + [(SW, SH), (0, SH)], fill=C('HullCream'))
d.line(top, fill=C('Ink'), width=6 * K)
for k in range(8):                           # eight rivets along the part of the ring the visor shows
    x = SW * (0.16 + 0.68 * k / 7)
    y = (ring_top(x) + SH) / 2 + 0.008 * SH
    r = 9 * K
    d.ellipse((x - r - 3 * K, y - r - 3 * K, x + r + 3 * K, y + r + 3 * K), fill=C('Ink'))
    d.ellipse((x - r, y - r, x + r, y + r), fill=C('ChromeTrim'))
er = 0.04 * SW                               # the ear discs: half-discs on the side edges at mid-height
for cx in (0, SW):
    box = (cx - er, SH / 2 - er, cx + er, SH / 2 + er)
    d.ellipse((box[0] - 8 * K, box[1] - 8 * K, box[2] + 8 * K, box[3] + 8 * K), fill=C('ChromeTrim'))
    d.ellipse((box[0] - 2 * K, box[1] - 2 * K, box[2] + 2 * K, box[3] + 2 * K), fill=C('Ink'))
    d.ellipse(box, fill=C('HullCream'))
parts = parts.resize((W, H), Image.LANCZOS)

# ---- the vignette (1x): Ink, alpha from the ellipse radius, over the parts
LUT_N = 4096                                 # alpha by r, r 0 .. 1.6 (the corners are r 1.21)
lut = [round(255 * vig_alpha(1.6 * i / (LUT_N - 1))) for i in range(LUT_N)]
vu = [((x + 0.5) / W * 2 - 1) / EA for x in range(W)]
vu2 = [u * u for u in vu]
amask = Image.new('L', (W, H), 0)
rows = []
for y in range(H):
    vv = ((y + 0.5) / H * 2 - 1) / EB
    vv2 = vv * vv
    rows.append(bytes(lut[min(LUT_N - 1, int(math.sqrt(u2 + vv2) / 1.6 * (LUT_N - 1) + 0.5))] for u2 in vu2))
amask.frombytes(b''.join(rows))
vig = Image.new('RGBA', (W, H), C('Ink'))
vig.putalpha(amask)
img = Image.alpha_composite(parts, vig)

# ---- two glint arcs on the glass, upper left, following the visor edge (Starlight, 25 % alpha), drawn at 2x
gl = Image.new('RGBA', (SW, SH), C('Starlight', 0))
gd = ImageDraw.Draw(gl)
for (ra, rb, a0, a1) in ((0.885, 0.905, 203, 233), (0.925, 0.937, 209, 228)):
    def pt(rr, a):                           # a point on the ellipse of radius rr at parameter angle a (deg)
        return (SW / 2 * (1 + rr * EA * math.cos(math.radians(a))), SH / 2 * (1 + rr * EB * math.sin(math.radians(a))))
    outer = [pt(rb, a0 + (a1 - a0) * t / 32) for t in range(33)]
    inner = [pt(ra, a1 - (a1 - a0) * t / 32) for t in range(33)]
    gd.polygon(outer + inner, fill=C('Starlight', 64))
img = Image.alpha_composite(img, gl.resize((W, H), Image.LANCZOS))

# ---- checks
A = img.getchannel('A')
px = A.load()
bad = [(x, y) for y in range(0, H, 2) for x in range(0, W, 2) if px[x, y] and ell_r(*uv(x, y)) < R0]
assert not bad, f'the clear ellipse must stay empty ({len(bad)} samples, e.g. {bad[:3]})'
x0, x1, y0, y1 = int(W * 0.20), int(W * 0.80), int(H * 0.20), int(H * 0.80)
assert A.crop((x0, y0, x1, y1)).getextrema()[1] == 0, 'the middle 60 % x 60 % must stay empty'
path = os.path.join(ICON_DIR, 'T_UI_HelmetFrame.png')
img.save(path)
print('wrote', path)


# ---- HUD READ: the frame's alpha under each HUD element, at three aspects (the texture is stretched full screen).
# Positions from Source/ToTheMoon/ToTheMoonHUD.cpp; text heights scale with the view height (GetTextScale), so a
# fixed-size box covers a smaller fraction of the width on 21:9. Panel widths are the widest the HUD wraps to.
def frame_alpha(fx, fy):                     # the texture's alpha at a screen fraction (bilinear is close enough)
    return px[min(W - 1, int(fx * W)), min(H - 1, int(fy * H))] / 255


def box_alpha(bx0, by0, bx1, by1, n=24):
    vals = [frame_alpha(bx0 + (bx1 - bx0) * i / (n - 1), by0 + (by1 - by0) * j / (n - 1)) for i in range(n) for j in range(n)]
    return sum(vals) / len(vals), max(vals)


LINE = 0.040                                 # one HUD text line (prompt scale, panel padding) as a fraction of the height
for name, aw in (('16:9', 16 / 9), ('16:10', 16 / 10), ('21:9', 21 / 9)):
    w_px = 1080 * aw
    els = {
        'crosshair (centre 2 %)': (0.49, 0.49, 0.51, 0.51),
        'use prompt (centre, 0.55 H, 0.5 W wide)': (0.25, 0.55, 0.75, 0.55 + LINE * 1.5),
        'notice under the prompt (0.7 W wrap, 2 lines)': (0.15, 0.62, 0.85, 0.62 + LINE * 2.5),
        'wrist strip, as drawn (centre, 0.80 H, 0.5 W)': (0.25, 0.80, 0.75, 0.80 + LINE * 1.5),
        'held-tool strip (centre, 0.86 H, 0.4 W)': (0.30, 0.86, 0.70, 0.86 + LINE * 1.5),
        'wrist strip, brief section 8 (bottom left)': (0.015, 0.97 - 0.075, 0.015 + 0.24, 0.97),
        'Next step (top centre, 0.02 H, up to 0.8 W)': (0.10, 0.02, 0.90, 0.02 + LINE * 2.5),
        'Next step (top centre, typical 0.45 W)': (0.275, 0.02, 0.725, 0.02 + LINE * 1.5),
        'PA subtitle under it (0.6 W wrap)': (0.20, 0.13, 0.80, 0.13 + LINE * 2.5),
        'dev mission lines (top left, x 24 px, 8 lines)': (24 / w_px, 24 / 1080, 24 / w_px + 900 / w_px, (24 + 8 * 18) / 1080),
    }
    for k_, b_ in els.items():
        mean, mx = box_alpha(*b_)
        print(f'HUD READ {name} {k_}: frame alpha mean {mean:.2f}, max {mx:.2f}')
