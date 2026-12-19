"""Helmet view v3 mock-up (art-director, 18 Dec 2026). Docs/Art/EVA_Brief.md "Helmet view v3".

Jake: the helmet frame looks too cartoonish; make it the real rim of the helmet, not an overlay. This builds the v3 frame
as a 1920 x 1080 RGBA reference (the numbers pipeline-artist ports into Art/FirstPlayable/build_eva_textures.py) and lays
it, and the current T_UI_HelmetFrame, over two real screenshots: a bright hold and the open-door starfield.
  python Docs/Art/helmet_view_v3_mock.py
Writes Docs/Art/HelmetView_v3_Frame.png, HelmetView_v3_Mock.png and HelmetView_v3_Mock_Gray.png.
Mock only: the backgrounds are small PIE grabs scaled up, so they are soft; judge the rim, not the scene.
"""
import csv
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
FP = os.path.join(ROOT, 'Art', 'FirstPlayable')
SHOTS = os.path.join(ROOT, 'Saved', 'Shots')

with open(os.path.join(FP, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def rgb(name):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


W, H = 1920, 1080

# ---------------------------------------------------------------- the v3 numbers (copy these into the brief)
# 1. glass edge: an Ink vignette on the visor ellipse, corners only, never solid
EA, EB = 1.04, 1.10          # the ellipse's semi-axes in screen fractions (unchanged from v2)
R0, R1 = 0.80, 1.22          # clear inside R0; full strength at R1 (the corners are r 1.32)
EASE = 1.3                   # > 1: stays light longer, then closes in the corners
VIG_MAX = 0.92               # never solid: the glass edge, not a mask
# 2. the neck ring: a soft dark hump along the bottom, highest in the middle (the ring's front is in front of the chin)
RING_MID, RING_END = 0.070, 0.035   # top edge height as a share of the screen height: middle, then at the side edges
RING_BLUR = 14               # Gaussian sigma in px at 1080 (about 36 px from 10 % to 90 %)
RING_TOP_TINT = 0.60         # the ring's top 40 % shades from Ink toward Panel Slate by this much (its inner face)
LIP_ALPHA, LIP_BLUR, LIP_SPAN = 0.45, 7, 0.65   # Chrome Trim lip: 45 %, sigma 7 px, fades out by |u| 0.65
# 3. the glints: two Starlight arcs on the glass, upper left (the same two the helmet mesh carries outside)
GLINTS = (  # (ellipse r, width in r, from deg, to deg, peak alpha, blur sigma px)
    (0.875, 0.016, 204, 232, 0.22, 5),
    (0.905, 0.007, 210, 226, 0.14, 3),
)


def ell_r(u, v):
    return math.sqrt((u / EA) ** 2 + (v / EB) ** 2)


def vig_alpha(r):
    if r <= R0:
        return 0.0
    t = min(1.0, (r - R0) / (R1 - R0)) ** EASE
    return VIG_MAX * t * t * (3 - 2 * t)


def ring_h(u):
    return RING_MID - (RING_MID - RING_END) * u * u


def build_v3():
    # the neck ring: colour field everywhere, alpha from a blurred mask
    mask = Image.new('L', (W, H), 0)
    top = [(x, H * (1 - ring_h((x + 0.5) / W * 2 - 1))) for x in range(0, W + 1, 8)]
    ImageDraw.Draw(mask).polygon(top + [(W, H + 40), (0, H + 40)], fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(RING_BLUR))
    ink, slate, chrome = rgb('Ink'), rgb('PanelSlate'), rgb('ChromeTrim')
    col = Image.new('RGB', (W, H))
    cd = ImageDraw.Draw(col)
    band = RING_MID * H
    for y in range(H):
        d = (H - y) / band                     # 0 at the bottom, 1 at the ring's middle top
        t = RING_TOP_TINT * max(0.0, min(1.0, (d - 0.6) / 0.4))
        cd.line([(0, y), (W, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip(ink, slate)))
    ring = col.convert('RGBA')
    ring.putalpha(mask)

    # the lip: a Chrome Trim seam just under the ring's top edge, out of focus
    lip_m = Image.new('L', (W, H), 0)
    ld = ImageDraw.Draw(lip_m)
    for x in range(0, W, 4):
        u = (x + 2) / W * 2 - 1
        f = max(0.0, 1 - abs(u) / LIP_SPAN)
        f = f * f * (3 - 2 * f)
        y = H * (1 - ring_h(u)) + 10
        ld.rectangle((x, y - 3, x + 4, y + 3), fill=round(255 * LIP_ALPHA * f))
    lip_m = lip_m.filter(ImageFilter.GaussianBlur(LIP_BLUR))
    lip = Image.new('RGBA', (W, H), chrome + (0,))
    lip.putalpha(lip_m)

    # the glass vignette
    lut_n = 4096
    lut = [round(255 * vig_alpha(1.6 * i / (lut_n - 1))) for i in range(lut_n)]
    vu2 = [(((x + 0.5) / W * 2 - 1) / EA) ** 2 for x in range(W)]
    rows = []
    for y in range(H):
        vv2 = (((y + 0.5) / H * 2 - 1) / EB) ** 2
        rows.append(bytes(lut[min(lut_n - 1, int(math.sqrt(u2 + vv2) / 1.6 * (lut_n - 1) + 0.5))] for u2 in vu2))
    am = Image.new('L', (W, H))
    am.frombytes(b''.join(rows))
    vig = Image.new('RGBA', (W, H), ink + (0,))
    vig.putalpha(am)

    # the glints, tapered at both ends
    gl_m = Image.new('L', (W, H), 0)
    for (rr, wd, a0, a1, pk, bl) in GLINTS:
        layer = Image.new('L', (W, H), 0)
        gd = ImageDraw.Draw(layer)
        n = 48
        for i in range(n):
            s0, s1 = i / n, (i + 1) / n
            alpha = round(255 * pk * math.sin(math.pi * (s0 + s1) / 2))
            def pt(r, s):
                a = math.radians(a0 + (a1 - a0) * s)
                return (W / 2 * (1 + r * EA * math.cos(a)), H / 2 * (1 + r * EB * math.sin(a)))
            gd.polygon([pt(rr - wd / 2, s0), pt(rr + wd / 2, s0), pt(rr + wd / 2, s1), pt(rr - wd / 2, s1)], fill=alpha)
        layer = layer.filter(ImageFilter.GaussianBlur(bl))
        gl_m = ImageChops.lighter(gl_m, layer)
    glint = Image.new('RGBA', (W, H), rgb('Starlight') + (0,))
    glint.putalpha(gl_m)

    img = Image.new('RGBA', (W, H), ink + (0,))
    for layer in (ring, lip, vig, glint):
        img = Image.alpha_composite(img, layer)
    return img


def viewport(path, box):
    """The game view out of a PIE window grab, cropped to 16:9 and scaled to 1920 x 1080."""
    im = Image.open(path).convert('RGB').crop(box)
    w, h = im.size
    th = round(w * 9 / 16)
    if th <= h:
        y0 = (h - th) // 2
        im = im.crop((0, y0, w, y0 + th))
    else:
        tw = round(h * 16 / 9)
        x0 = (w - tw) // 2
        im = im.crop((x0, 0, x0 + tw, h))
    return im.resize((W, H), Image.LANCZOS)


def over(bg, frame):
    return Image.alpha_composite(bg.convert('RGBA'), frame).convert('RGB')


v3 = build_v3()
v3.save(os.path.join(HERE, 'HelmetView_v3_Frame.png'))
now = Image.open(os.path.join(FP, 'Textures', 'Icons', 'T_UI_HelmetFrame.png')).convert('RGBA')

bgs = [
    viewport(os.path.join(SHOTS, 'CabinRefit', 'r2_tether_nose_server.png'), (5, 53, 964, 596)),
    viewport(os.path.join(SHOTS, 'Stage11', 's11_FS_icons_outside_client1.png'), (5, 53, 644, 536)),
]
TW, TH, PAD = 960, 540, 12
sheet = Image.new('RGB', (PAD * 3 + TW * 2, PAD * 3 + TH * 2 + 40), rgb('Ink'))
sd = ImageDraw.Draw(sheet)
sd.text((PAD, 8), 'HELMET VIEW   left: now (T_UI_HelmetFrame)   right: v3 (soft rim, no rivets)', fill=rgb('Starlight'))
for row, bg in enumerate(bgs):
    for colm, fr in enumerate((now, v3)):
        tile = over(bg, fr).resize((TW, TH), Image.LANCZOS)
        sheet.paste(tile, (PAD + colm * (TW + PAD), 40 + PAD + row * (TH + PAD)))
sheet.save(os.path.join(HERE, 'HelmetView_v3_Mock.png'))
sheet.convert('L').save(os.path.join(HERE, 'HelmetView_v3_Mock_Gray.png'))
# a full-size crop of the bottom left, where Jake's screenshot was taken
over(bgs[1], v3).crop((0, 700, 1100, 1080)).save(os.path.join(HERE, 'HelmetView_v3_Mock_Crop.png'))

# ---- numbers
A = v3.getchannel('A').load()
for name, (x, y) in {'centre': (960, 540), 'top middle': (960, 2), 'side middle': (2, 540),
                     'corner': (2, 2), 'bottom middle': (960, 1078), 'bottom corner': (2, 1078)}.items():
    print(f'alpha at {name:14s} {A[x, y] / 255:.2f}')
for x in (960, 480, 96):
    ys = [y for y in range(H) if A[x, y] >= 128]
    ys5 = [y for y in range(H) if A[x, y] >= 13]
    print(f'x {x:4d}: 50 % rim from y {min(ys) if ys else "-"} ({(H - min(ys)) / H * 100 if ys else 0:.1f} % of the height), '
          f'5 % from y {min(ys5) if ys5 else "-"}')
# the wrist strip (bottom centre, top 0.80, 0.075 tall) and the middle
strip = max(A[x, y] for x in range(int(W * 0.38), int(W * 0.62), 4) for y in range(int(H * 0.80), int(H * 0.875)))
mid = max(A[x, y] for x in range(int(W * 0.15), int(W * 0.85), 4) for y in range(int(H * 0.15), int(H * 0.85), 4))
print(f'max alpha under the wrist strip {strip / 255:.2f}; in the middle 70 % x 70 % {mid / 255:.2f}')
