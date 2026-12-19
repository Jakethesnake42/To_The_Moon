"""Builds the EVA UI texture for To the Moon (milestone 4F, stage F6a; helmet view v3, 18 Dec 2026).

Brief: Docs/Art/EVA_Brief.md "Helmet view v3" (Jake: the cream band with rivets looked cartoonish; make it the real rim
of the helmet). Numbers from art-director's mock, Docs/Art/helmet_view_v3_mock.py. Plain system Python with Pillow:
  python Art/FirstPlayable/build_eva_textures.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_UI_HelmetFrame.png   RGBA 1920 x 1080, straight alpha, transparent middle

What an eye sees from inside a bubble helmet, all out of focus (it sits a few cm from the eye). Screen fractions u, v
run from -1 to 1 with the centre at 0, so the shape holds on 16:9, 16:10 and 21:9 (the texture is stretched):
- The neck ring: a soft dark hump along the bottom, highest in the middle (its front is in front of the chin): top edge
  h(u) = 0.070 - 0.035 u^2 of the height; Ink, its top 40 % shading toward Panel Slate by up to 60 % (the ring's inner
  face); filled opaque, then only its alpha Gaussian-blurred, sigma 14 px.
- The lip: a Chrome Trim seam 6 px thick 10 px under the ring's top edge, 45 % alpha at the centre, smoothstepped to
  nothing by |u| 0.65, Gaussian sigma 7 px: the ring's chrome catching light, a soft lift, never a line.
- The glass edge: an Ink vignette on the visor ellipse r = sqrt((u / 1.04)^2 + (v / 1.10)^2), clear inside r 0.80,
  smoothstep (eased, exponent 1.3) to 92 % alpha at r 1.22: never solid.
- Two Starlight glint arcs on the visor ellipse, upper left, tapered to zero at both ends (sine along the arc), blurred.
Draw order: ring, lip, vignette, glints; colour fields stay flat (only alpha is blurred), so no fringes come in from the
transparent middle. Palette: Ink, Panel Slate, Chrome Trim, Starlight only (no Hull Cream, no rivets, no ear discs, no
hard edge). Checks (asserted): the middle 60 % x 60 % empty; nothing inside the r 0.80 ellipse above 0.88 of the height;
nothing under the wrist strip (0.38-0.62 W, 0.80-0.875 H). Prints the "HELMET" measurements the brief quotes and the
frame's alpha under each HUD element (ToTheMoonHUD.cpp positions) at 16:9, 16:10 and 21:9: the "HUD READ" lines.
Import: UserInterface2D, sRGB, no mips (import_to_unreal.py --set HelmetView in the editor).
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


def C(name, a=255):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)


W, H = 1920, 1080

# ---- the v3 numbers (Docs/Art/EVA_Brief.md "Helmet view v3"; helmet_view_v3_mock.py)
EA, EB = 1.04, 1.10                          # the visor ellipse's semi-axes in screen fractions
R0, R1 = 0.80, 1.22                          # clear inside R0; full strength at R1 (the corners are r 1.32)
EASE = 1.3                                   # > 1: stays light longer, then closes in the corners
VIG_MAX = 0.92                               # never solid: the glass edge, not a mask
RING_MID, RING_END = 0.070, 0.035            # the neck ring's top edge, share of the height: centre, side edges
RING_BLUR = 14                               # Gaussian sigma, px
RING_TOP_TINT = 0.60                         # the ring's top 40 % shades from Ink toward Panel Slate by up to this
LIP_ALPHA, LIP_BLUR, LIP_SPAN = 0.45, 7, 0.65
LIP_OFF, LIP_THICK = 10, 6                   # px under the ring's top edge; px thick
GLINTS = (  # (ellipse r, width in r, from deg, to deg, peak alpha, blur sigma px); x = cos, y = sin, y down
    (0.875, 0.016, 204, 232, 0.22, 5),
    (0.905, 0.007, 210, 226, 0.14, 3),
)


def ell_r(u, v):
    return math.sqrt((u / EA) ** 2 + (v / EB) ** 2)


def vig_alpha(r):
    """0..VIG_MAX: the glass-edge vignette's alpha at ellipse radius r."""
    if r <= R0:
        return 0.0
    t = min(1.0, (r - R0) / (R1 - R0)) ** EASE
    return VIG_MAX * t * t * (3 - 2 * t)


def ring_h(u):
    return RING_MID - (RING_MID - RING_END) * u * u


def uv(px, py, w=W, h=H):
    return (px + 0.5) / w * 2 - 1, (py + 0.5) / h * 2 - 1


def rgb(name):
    return C(name)[:3]


# ---- 1. the neck ring: a flat colour field, alpha from a blurred mask
mask = Image.new('L', (W, H), 0)
top = [(x, H * (1 - ring_h((x + 0.5) / W * 2 - 1))) for x in range(0, W + 1, 8)]
ImageDraw.Draw(mask).polygon(top + [(W, H + 40), (0, H + 40)], fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(RING_BLUR))
ink, slate = rgb('Ink'), rgb('PanelSlate')
col = Image.new('RGB', (W, H))
cd = ImageDraw.Draw(col)
band = RING_MID * H
for y in range(H):
    dd = (H - y) / band                      # 0 at the bottom, 1 at the ring's top in the middle
    t = RING_TOP_TINT * max(0.0, min(1.0, (dd - 0.6) / 0.4))
    cd.line([(0, y), (W, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip(ink, slate)))
ring = col.convert('RGBA')
ring.putalpha(mask)

# ---- 2. the lip: a Chrome Trim seam just under the ring's top edge, out of focus
lip_m = Image.new('L', (W, H), 0)
ld = ImageDraw.Draw(lip_m)
for x in range(0, W, 4):
    u = (x + 2) / W * 2 - 1
    f = max(0.0, 1 - abs(u) / LIP_SPAN)
    f = f * f * (3 - 2 * f)
    y = H * (1 - ring_h(u)) + LIP_OFF
    ld.rectangle((x, y - LIP_THICK / 2, x + 4, y + LIP_THICK / 2), fill=round(255 * LIP_ALPHA * f))
lip_m = lip_m.filter(ImageFilter.GaussianBlur(LIP_BLUR))
lip = Image.new('RGBA', (W, H), C('ChromeTrim', 0))
lip.putalpha(lip_m)

# ---- 3. the glass edge: the Ink vignette, alpha from the ellipse radius
LUT_N = 4096                                 # alpha by r, r 0 .. 1.6
lut = [round(255 * vig_alpha(1.6 * i / (LUT_N - 1))) for i in range(LUT_N)]
vu2 = [(((x + 0.5) / W * 2 - 1) / EA) ** 2 for x in range(W)]
rows = []
for y in range(H):
    vv2 = (((y + 0.5) / H * 2 - 1) / EB) ** 2
    rows.append(bytes(lut[min(LUT_N - 1, int(math.sqrt(u2 + vv2) / 1.6 * (LUT_N - 1) + 0.5))] for u2 in vu2))
amask = Image.new('L', (W, H))
amask.frombytes(b''.join(rows))
vig = Image.new('RGBA', (W, H), C('Ink', 0))
vig.putalpha(amask)

# ---- 4. the glints: two Starlight arcs on the glass, upper left, tapered at both ends
gl_m = Image.new('L', (W, H), 0)
for (rr, wd, a0, a1, pk, bl) in GLINTS:
    layer = Image.new('L', (W, H), 0)
    gd = ImageDraw.Draw(layer)
    n = 48
    for i in range(n):
        s0, s1 = i / n, (i + 1) / n
        alpha = round(255 * pk * math.sin(math.pi * (s0 + s1) / 2))

        def pt(r, s_):
            a = math.radians(a0 + (a1 - a0) * s_)
            return (W / 2 * (1 + r * EA * math.cos(a)), H / 2 * (1 + r * EB * math.sin(a)))
        gd.polygon([pt(rr - wd / 2, s0), pt(rr + wd / 2, s0), pt(rr + wd / 2, s1), pt(rr - wd / 2, s1)], fill=alpha)
    gl_m = ImageChops.lighter(gl_m, layer.filter(ImageFilter.GaussianBlur(bl)))
glint = Image.new('RGBA', (W, H), C('Starlight', 0))
glint.putalpha(gl_m)

img = Image.new('RGBA', (W, H), C('Ink', 0))
for layer_ in (ring, lip, vig, glint):
    img = Image.alpha_composite(img, layer_)

# ---- checks (brief "Helmet view v3" item 7)
A = img.getchannel('A')
px = A.load()
x0, x1, y0, y1 = int(W * 0.20), int(W * 0.80), int(H * 0.20), int(H * 0.80)
assert A.crop((x0, y0, x1, y1)).getextrema()[1] == 0, 'the middle 60 % x 60 % must stay empty'
bad = [(x, y) for y in range(0, int(H * 0.88)) for x in range(0, W, 2) if px[x, y] and ell_r(*uv(x, y)) < R0]
assert not bad, f'the clear ellipse above 0.88 H must stay empty ({len(bad)} samples, e.g. {bad[:3]})'
ws = A.crop((int(W * 0.38), int(H * 0.80), int(W * 0.62), int(H * 0.875))).getextrema()[1]
assert ws == 0, f'the wrist strip area (0.38-0.62 W, 0.80-0.875 H) must stay empty (max alpha {ws})'


def a_at(fx, fy):
    return px[min(W - 1, int(fx * W)), min(H - 1, int(fy * H))] / 255


print(f'HELMET vignette: top middle {a_at(0.5, 0.0):.0%}, side middles {a_at(0.0, 0.5):.0%} / {a_at(0.9995, 0.5):.0%}, '
      f'corners {a_at(0, 0):.0%} / {a_at(0.9995, 0):.0%} / {a_at(0, 0.9995):.0%} / {a_at(0.9995, 0.9995):.0%}')
cx_ = W // 2
colv = [px[cx_, y] / 255 for y in range(H)]
first = lambda th: next(y for y in range(int(H * 0.6), H) if colv[y] >= th) / H          # the ring, below the vignette
print(f'HELMET neck ring at the centre: alpha {a_at(0.5, 0.905):.0%} at 0.905 H, {a_at(0.5, 0.925):.0%} at 0.925 H, '
      f'{a_at(0.5, 0.96):.0%} at 0.96 H; first 5 % at {first(0.05):.3f} H, 50 % at {first(0.5):.3f} H, '
      f'99 % at {first(0.99):.3f} H; 10-90 % rise {(first(0.9) - first(0.1)) * H:.0f} px')
print(f'HELMET neck ring at u -0.5 (a quarter in): 50 % at {next(y for y in range(int(H * 0.6), H) if px[W // 4, y] >= 128) / H:.3f} H')
print(f'HELMET after blur: lip peak alpha {max(lip_m.get_flattened_data()) / 255:.0%}; glint peak alpha {max(gl_m.get_flattened_data()) / 255:.0%}')
cols = set()
for y in range(0, H, 3):
    for x in range(0, W, 3):
        r_, g_, b_, a_ = img.getpixel((x, y))
        if a_:
            cols.add((r_, g_, b_))
print(f'HELMET colours in use (alpha > 0): {len(cols)} (Ink, the Ink-Panel Slate ramp, Chrome Trim, Starlight, '
      f'composited); Hull Cream present: {any(c == rgb("HullCream") for c in cols)}')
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
