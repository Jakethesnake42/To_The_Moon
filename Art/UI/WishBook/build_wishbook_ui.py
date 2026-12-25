"""Reward loop R2: Gibby's Wish Book panel textures (Docs/Art/RewardLoop_Brief.md section 5), Pillow only (no numpy).

  python Art/UI/WishBook/build_wishbook_ui.py

The look is a 1960s mail-order catalogue: cream pages, halftone dots, starburst price flashes, tiny-print asterisks.
Palette swatches only (Docs/ArtStyle.md), fonts from Art/UI/Fonts (Docs/UI_Plan.md: Righteous headlines, Nunito body,
Courier Prime and Kalam for paper). Writes (RGBA PNG, sRGB, straight alpha) into Art/UI/WishBook/:

  T_WB_Spread            1600 x 1000  the two-page spread: cream paper, a soft gutter shadow, halftone Ink dots fading in
                                      from the four page corners (8 %), a thin Ink rule over each footer and the footer
                                      line GIBBY'S WISH BOOK . FALL CATALOGUE on both pages. Page numbers are left to the
                                      code (Nunito 18 px Ink at x 70 and x 1530, y 958; the footer text sits at y 958)
  T_WB_Tab                 96 x 64    9-slice tab (margins 24): white, a rounded right end, a darker underside; the code
                                      tints it (Cabin Teal SHIP, Shuttle Orange LIVERY & CABIN, Panel Slate YOU) and
                                      writes the label in Righteous Starlight. Faded tabs: tint at 45 % opacity
  T_WB_Item_LavaLamp      600 x 600   the lava lamp ad: the lamp on its walnut shelf on a Starlight starburst, a happy
                                      Alien Green hand pointing at it (flat shapes, one Ink outline weight)
  T_WB_Item_Bobblehead    600 x 600   the bobblehead ad: Gibby on a dash with motion lines round the head
  T_WB_PriceFlash         160 x 160   a 12-point Shuttle Orange starburst turned 8 deg with an Ink outline; the code
                                      writes the price in Righteous Starlight (or FREE! for 0) at the centre, turned 8 deg
  T_WB_PriceFlash_Grey    160 x 160   the COMING SOON flash: Station Panel fill, Ink outline; the price in Righteous Ink
  T_WB_BankTag             64 x 48    9-slice (margins 16): the COMPANY ACCOUNT tag, Cabin Teal; Starlight text
  T_WB_BankTag_Debt        64 x 48    9-slice (margins 16): in debt, Hull Cream with a 2 px Hazard Red border; the label
                                      Ink, the number and the triangle (T_Icon_Warn tinted) Hazard Red
  T_WB_Coupon             480 x 220   the RETURN coupon: a cream card with a dashed Ink cut line and scissors, the lines
                                      Gibby's 100% Satisfaction Guarantee* / *Until the gate opens. at the bottom; the
                                      code puts the Hi-Vis RETURN key cap in the top 130 px (centre 240, 70)
  T_WB_Stamp_Sold         256 x 256   a round Ink rubber stamp (220 px) turned -12 deg: SOLD, THANK YOU! round the ring
  T_WB_Banner_Soon        820 x 220   a slanted Hull Cream banner with an Ink border: COMING SOON TO YOUR DEPOT
  T_WB_Stamp_CreditHold   960 x 400   a Hazard Red rectangular stamp (860 x 244) turned -10 deg: a warning triangle,
                                      CREDIT HOLD, and The team side is closed / until the bank is back above 0. on two
                                      lines inside the border (the code draws it at (380, 180), 840 x 350)
  T_WB_Slip               640 x 420   the requisition slip: Starlight paper, a perforated top edge, the printed form
                                      (GOPHER SPACELINES . REQUISITION, the field labels, the rules); the code types the
                                      fields (Courier Prime 22 px Ink) and pencils the names (Kalam 26 px Panel Slate) at:
                                        No.          x 470, y 64  (baseline left)
                                        ITEM         x 150, y 150
                                        AMOUNT       x 150, y 200
                                        Requested by x 250, y 286
                                        Countersigned by x 300, y 346
                                        countdown    x 560, y 200 (Nunito 28 px Ink, right aligned)

The three stamps carry the V5 grunge (Art/UI/HUD/T_UI_StampGrunge.png) baked in, so the code shows them as they are.
Review sheets: Art/FirstPlayable/Renders/59_WishBook_UI.png and _Gray.png (a mock of every panel state).
Deterministic (seeded). Import: Art/UI/WishBook/import_wishbook_ui.py (headless) into /Game/UI/WishBook.
"""
import importlib.util
import math
import os
import random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
HUD = os.path.normpath(os.path.join(HERE, '..', 'HUD'))
RENDERS = os.path.join(ROOT, 'Art', 'FirstPlayable', 'Renders')

_spec = importlib.util.spec_from_file_location('build_vitals_hud', os.path.join(HUD, 'build_vitals_hud.py'))
VH = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(VH)
font, righteous, nunito, save, badge = VH.font, VH.righteous, VH.nunito, VH.save, VH.badge

C = dict(VH.C)
C.update({k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in {
    'HiVisYellow': 'FFC93C', 'WalnutVeneer': '8B5A3C', 'ChromeTrim': 'C9D1D9', 'StationPanel': 'D9D4C7',
    'Regolith': 'BFC0C9', 'AlienGreen': '8CCB5E', 'GoGreen': '2EC4B6'}.items()})
S = 3                                    # supersampling for the drawn shapes
INK_W = 5                                # the ads' one outline weight (px at 600)


def rgba(name, a=255):
    return C[name] + (a,)


def courier(px):
    return font('CourierPrime-Regular.ttf', px)


def kalam(px):
    return font('Kalam-Regular.ttf', px)


def down(img, s=S):
    return img.resize((img.width // s, img.height // s), Image.LANCZOS)


def star_pts(cx, cy, r0, r1, n, rot=0.0):
    pts = []
    for k in range(2 * n):
        a = math.radians(rot) + math.pi * k / n - math.pi / 2
        r = r1 if k % 2 == 0 else r0
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def poly_ink(d, pts, fill, w=INK_W * S):
    d.polygon(pts, fill=fill)
    d.line(pts + [pts[0]], fill=rgba('Ink'), width=w, joint='curve')


def ell_ink(d, box, fill, w=INK_W * S):
    d.ellipse(box, fill=fill, outline=rgba('Ink'), width=w)


def grunge_mask(size, seed=0):
    """A crop of the V5 stamp grunge (white = ink kept), tiled to size."""
    g = Image.open(os.path.join(HUD, 'T_UI_StampGrunge.png')).convert('L')
    out = Image.new('L', size)
    ox, oy = (seed * 137) % g.width, (seed * 71) % g.height
    for y in range(-oy, size[1], g.height):
        for x in range(-ox, size[0], g.width):
            out.paste(g, (x, y))
    return out


def apply_grunge(img, seed):
    a = img.getchannel('A')
    img.putalpha(ImageChops.multiply(a, grunge_mask(img.size, seed)))
    return img


def _void_share(ink, kept, region):
    """The share of the ink pixels inside region that the grunge voided (alpha falls under half)."""
    n = v = 0
    for i_, k_, r_ in zip(ink.tobytes(), kept.tobytes(), region.tobytes()):
        if r_ > 127 and i_ > 127:
            n += 1
            v += k_ < 128
    return v / max(1, n)


def apply_grunge_limited(img, seed, spare, lim_spare=0.15, lim_rest=0.30, name=''):
    """Grunge with limits (RewardLoop_Brief Review 1 W6): at most lim_spare of the ink voided inside spare (the
    shapes that carry the meaning: the warning triangle, the subline), lim_rest elsewhere. The voids are shrunk (the
    kept area grown with a max filter) in each zone until it is under its limit."""
    ink = img.getchannel('A')
    g = grunge_mask(img.size, seed)
    rest = ImageOps.invert(spare)
    out = {}
    for zone, lim in (('spare', lim_spare), ('rest', lim_rest)):
        region = spare if zone == 'spare' else rest
        gz, k = g, 1
        while True:
            kept = ImageChops.multiply(ink, gz)
            share = _void_share(ink, kept, region)
            if share <= lim or k > 15:
                break
            k += 2
            gz = g.filter(ImageFilter.MaxFilter(k))
        out[zone] = (gz, share)
    gm = Image.composite(out['spare'][0], out['rest'][0], spare)
    img.putalpha(ImageChops.multiply(ink, gm))
    print(f'grunge {name}: voids {out["spare"][1] * 100:.1f} % on the spared shapes (limit {lim_spare * 100:.0f}), '
          f'{out["rest"][1] * 100:.1f} % elsewhere (limit {lim_rest * 100:.0f})')
    return img


# ---------------------------------------------------------------- the spread
SW, SH = 1600, 1000


def spread():
    img = Image.new('RGBA', (SW, SH), rgba('HullCream'))
    d = ImageDraw.Draw(img)
    # halftone Ink dots fading in from the corners (the printed look), 8 % at full
    dots = Image.new('L', (SW * 2, SH * 2), 0)
    dd = ImageDraw.Draw(dots)
    step = 22
    for j in range(0, SH * 2 + step, step):
        for i in range(0, SW * 2 + step, step):
            x, y = i + (step / 2 if (j // step) % 2 else 0), j
            px, py = x / 2, y / 2
            corners = [(cx_, cy_) for cx_ in (0, SW / 2, SW) for cy_ in (0, SH)]
            dc = min(math.hypot(px - cx_, py - cy_) for cx_, cy_ in corners)
            r = 9.0 * max(0.0, 1.0 - dc / 300.0)
            if r > 0.6:
                dd.ellipse([x - r, y - r, x + r, y + r], fill=255)
    dots = dots.resize((SW, SH), Image.LANCZOS).point(lambda v: int(v * 0.08))
    img.alpha_composite(VH.solid(C['Ink'], dots))
    # the gutter: a soft shadow either side of the middle, and a crease line
    g = Image.new('L', (SW, SH), 0)
    gd = ImageDraw.Draw(g)
    for k in range(60):
        a = int(70 * (1.0 - k / 60) ** 2)
        gd.line([(SW / 2 - k, 0), (SW / 2 - k, SH)], fill=a)
        gd.line([(SW / 2 + k, 0), (SW / 2 + k, SH)], fill=a)
    img.alpha_composite(VH.solid(C['PanelSlate'], g))
    d.line([(SW / 2, 0), (SW / 2, SH)], fill=rgba('Ink', 90), width=2)
    # the page edges: a thin darker rim
    d.rectangle([0, 0, SW - 1, SH - 1], outline=rgba('StationPanel'), width=6)
    # footers
    f = nunito(18, 800)
    for x0, x1 in ((60, SW / 2 - 60), (SW / 2 + 60, SW - 60)):
        d.line([(x0, 935), (x1, 935)], fill=rgba('Ink', 160), width=2)
        d.text(((x0 + x1) / 2, 958), "GIBBY'S WISH BOOK  \u00b7  FALL CATALOGUE", font=f, fill=rgba('Ink', 200), anchor='mm')
    return img


# ---------------------------------------------------------------- tab (9-slice, tinted by the code)
def tab():
    w, h = 96 * S, 64 * S
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    r = 22 * S
    d.rounded_rectangle([-r, 0, w - 1, h - 1], r, fill=(255, 255, 255, 255))
    d.rounded_rectangle([-r, h - 10 * S, w - 1, h - 1], r // 2, fill=(205, 205, 205, 255))   # the darker underside
    d.rounded_rectangle([-r, 0, w - 1, h - 9 * S], r, fill=(255, 255, 255, 255))
    return down(im)


# ---------------------------------------------------------------- ad illustrations
def starburst_bg(d, n, cx, cy, r0, r1, rot=0.0):
    poly_ink(d, star_pts(cx, cy, r0, r1, n, rot), rgba('Starlight'), w=4 * S)


def item_lavalamp():
    s = 600 * S
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    K = S
    starburst_bg(d, 16, 300 * K, 300 * K, 225 * K, 290 * K, 5)
    # the walnut shelf and its chrome brackets
    poly_ink(d, [(150 * K, 470 * K), (390 * K, 470 * K), (390 * K, 492 * K), (150 * K, 492 * K)], rgba('WalnutVeneer'))
    for bx in (185, 355):
        poly_ink(d, [(bx * K, 492 * K), ((bx + 12) * K, 492 * K), ((bx + 12) * K, 545 * K), (bx * K, 545 * K)],
                 rgba('ChromeTrim'))
    cx = 270 * K
    # the base (a chrome cone), the globe (teal), the cap
    poly_ink(d, [(cx - 70 * K, 470 * K), (cx + 70 * K, 470 * K), (cx + 36 * K, 380 * K), (cx - 36 * K, 380 * K)],
             rgba('ChromeTrim'))
    globe = [(cx - 44 * K, 380 * K), (cx + 44 * K, 380 * K), (cx + 62 * K, 300 * K), (cx + 40 * K, 130 * K),
             (cx - 40 * K, 130 * K), (cx - 62 * K, 300 * K)]
    poly_ink(d, globe, rgba('CabinTeal'))
    poly_ink(d, [(cx - 40 * K, 130 * K), (cx + 40 * K, 130 * K), (cx + 18 * K, 70 * K), (cx - 18 * K, 70 * K)],
             rgba('ChromeTrim'))
    # the blobs (orange), a highlight stripe on the chrome
    for bx, by, rx, ry in ((-18, 330, 26, 22), (14, 250, 20, 30), (-8, 175, 16, 14)):
        ell_ink(d, [cx + (bx - rx) * K, (by - ry) * K, cx + (bx + rx) * K, (by + ry) * K], rgba('ShuttleOrange'), w=4 * S)
    d.line([(cx - 52 * K, 462 * K), (cx - 28 * K, 390 * K)], fill=rgba('Starlight'), width=7 * S)
    # the happy alien hand pointing in from the right: an orange cuff, a green hand, the index finger at the lamp
    cuff = [(600 * K, 300 * K), (600 * K, 390 * K), (520 * K, 372 * K), (530 * K, 300 * K)]
    hand = [(530 * K, 300 * K), (520 * K, 372 * K), (440 * K, 360 * K), (420 * K, 338 * K), (430 * K, 318 * K),
            (360 * K, 316 * K), (348 * K, 304 * K), (360 * K, 292 * K), (450 * K, 290 * K), (470 * K, 276 * K),
            (505 * K, 282 * K)]
    poly_ink(d, hand, rgba('AlienGreen'))
    poly_ink(d, cuff, rgba('ShuttleOrange'))
    for yk in (338, 356):                                  # curled fingers
        d.line([(440 * K, yk * K), (482 * K, (yk + 2) * K)], fill=rgba('Ink'), width=4 * S)
    # motion ticks by the fingertip (it's pointing!)
    for a in (-30, 0, 30):
        x0, y0 = 340 * K, 304 * K
        ra = math.radians(180 + a)
        d.line([(x0 + 14 * K * math.cos(ra), y0 + 14 * K * math.sin(ra)),
                (x0 + 34 * K * math.cos(ra), y0 + 34 * K * math.sin(ra))], fill=rgba('Ink'), width=4 * S)
    return down(im)


def item_bobblehead():
    s = 600 * S
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    K = S
    starburst_bg(d, 16, 300 * K, 290 * K, 225 * K, 290 * K, -4)
    # the dash: a Panel Slate slab with a walnut trim strip
    poly_ink(d, [(40 * K, 470 * K), (560 * K, 470 * K), (580 * K, 560 * K), (20 * K, 560 * K)], rgba('PanelSlate'))
    poly_ink(d, [(40 * K, 456 * K), (560 * K, 456 * K), (560 * K, 474 * K), (40 * K, 474 * K)], rgba('WalnutVeneer'))
    cx = 300 * K
    # the base (walnut puck) with its cream plate
    poly_ink(d, [(cx - 80 * K, 456 * K), (cx + 80 * K, 456 * K), (cx + 72 * K, 425 * K), (cx - 72 * K, 425 * K)],
             rgba('WalnutVeneer'))
    poly_ink(d, [(cx - 34 * K, 450 * K), (cx + 34 * K, 450 * K), (cx + 34 * K, 432 * K), (cx - 34 * K, 432 * K)],
             rgba('HullCream'), w=3 * S)
    d.text((cx, 441 * K), 'GIBBY', font=righteous(15 * K), fill=rgba('Ink'), anchor='mm')
    # the body: orange jumpsuit, teal collar and cuffs, a thumb up
    poly_ink(d, [(cx - 44 * K, 425 * K), (cx + 44 * K, 425 * K), (cx + 50 * K, 330 * K), (cx - 50 * K, 330 * K)],
             rgba('ShuttleOrange'))
    poly_ink(d, [(cx - 34 * K, 334 * K), (cx + 34 * K, 334 * K), (cx + 26 * K, 316 * K), (cx - 26 * K, 316 * K)],
             rgba('CabinTeal'), w=4 * S)
    poly_ink(d, [(cx + 48 * K, 340 * K), (cx + 92 * K, 300 * K), (cx + 108 * K, 314 * K), (cx + 60 * K, 362 * K)],
             rgba('ShuttleOrange'), w=4 * S)                                         # the raised arm
    ell_ink(d, [cx + 86 * K, 270 * K, cx + 122 * K, 306 * K], rgba('HullCream'), w=4 * S)    # the fist
    poly_ink(d, [(cx + 98 * K, 274 * K), (cx + 110 * K, 274 * K), (cx + 110 * K, 240 * K), (cx + 98 * K, 240 * K)],
             rgba('HullCream'), w=4 * S)                                         # the thumb
    # the spring
    for k in range(4):
        y = (312 - 7 * k) * K
        d.line([(cx - 12 * K, y), (cx + 12 * K, y - 4 * K)], fill=rgba('Ink'), width=4 * S)
    # the head: an orange ball, the round G badge as the face, a teal pilot cap with an Ink peak
    hc, hr = (cx - 6 * K, 210 * K), 86 * K
    ell_ink(d, [hc[0] - hr, hc[1] - hr, hc[0] + hr, hc[1] + hr], rgba('ShuttleOrange'))
    poly_ink(d, [(hc[0] - 92 * K, hc[1] - 40 * K), (hc[0] + 92 * K, hc[1] - 40 * K), (hc[0] + 70 * K, hc[1] - 100 * K),
                 (hc[0] - 70 * K, hc[1] - 100 * K)], rgba('CabinTeal'))
    poly_ink(d, [(hc[0] - 20 * K, hc[1] - 40 * K), (hc[0] + 110 * K, hc[1] - 40 * K), (hc[0] + 110 * K, hc[1] - 28 * K),
                 (hc[0] - 20 * K, hc[1] - 28 * K)], rgba('Ink'), w=3 * S)
    ell_ink(d, [hc[0] - 9 * K, hc[1] - 85 * K, hc[0] + 9 * K, hc[1] - 67 * K], rgba('ChromeTrim'), w=3 * S)
    big = Image.new('RGBA', im.size, (0, 0, 0, 0))
    badge(big, hc[0], hc[1] + 14 * K, 60 * K)
    im.alpha_composite(big)
    # motion lines round the head (it wobbles!)
    for sgn in (-1, 1):
        for k in range(3):
            a0 = 200 if sgn < 0 else -20
            r = hr + (22 + 16 * k) * K
            box = [hc[0] - r, hc[1] - r, hc[0] + r, hc[1] + r]
            d.arc(box, a0 - 14 + 4 * k, a0 + 14 - 4 * k, fill=rgba('Ink'), width=5 * S)
    return down(im)


# ---------------------------------------------------------------- price flash
def price_flash():
    s = 160 * S
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    poly_ink(d, star_pts(s / 2, s / 2, 58 * S, 76 * S, 12, 8.0), rgba('ShuttleOrange'), w=4 * S)
    return down(im)


def price_flash_grey():
    """COMING SOON state (Review 1 W5): the flash greys with the page: Station Panel fill, Ink outline; the code writes
    the price in Righteous Ink."""
    s = 160 * S
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    poly_ink(d, star_pts(s / 2, s / 2, 58 * S, 76 * S, 12, 8.0), rgba('StationPanel'), w=4 * S)
    return down(im)


# ---------------------------------------------------------------- the bank tag (9-slice, margins 16)
def bank_tag(debt=False):
    """The COMPANY ACCOUNT tag (Review 1 W4). Live: Cabin Teal, the code writes Starlight text. In debt: Hull Cream with
    a 2 px Hazard Red border, the code writes the triangle (T_Icon_Warn tinted Hazard Red) and the number in Hazard Red,
    the label in Ink (red on cream separates by about 120 grey; red on teal by none)."""
    w, h = 64 * S, 48 * S
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if debt:
        d.rounded_rectangle([0, 0, w - 1, h - 1], 8 * S, fill=rgba('HazardRed'))
        d.rounded_rectangle([2 * S, 2 * S, w - 1 - 2 * S, h - 1 - 2 * S], 6 * S, fill=rgba('HullCream'))
    else:
        d.rounded_rectangle([0, 0, w - 1, h - 1], 8 * S, fill=rgba('CabinTeal'))
    return down(im)


# ---------------------------------------------------------------- RETURN coupon
def coupon():
    w, h = 480 * S, 220 * S
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    m = 8 * S
    d.rounded_rectangle([m, m, w - m, h - m], 10 * S, fill=rgba('HullCream'))
    # the dashed cut line
    dash, gap = 16 * S, 10 * S
    x0, y0, x1, y1 = m + 6 * S, m + 6 * S, w - m - 6 * S, h - m - 6 * S
    for (ax, ay), (bx, by) in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        L = math.hypot(bx - ax, by - ay)
        t = 0.0
        while t < L:
            t2 = min(L, t + dash)
            d.line([(ax + (bx - ax) * t / L, ay + (by - ay) * t / L), (ax + (bx - ax) * t2 / L, ay + (by - ay) * t2 / L)],
                   fill=rgba('Ink'), width=3 * S)
            t = t2 + gap
    # scissors on the top left of the cut line
    sx, sy = 46 * S, y0
    d.rectangle([sx - 22 * S, sy - 12 * S, sx + 26 * S, sy + 12 * S], fill=rgba('HullCream'))
    for k in (-1, 1):
        d.ellipse([sx - 20 * S, sy + k * 6 * S - 6 * S, sx - 8 * S, sy + k * 6 * S + 6 * S], outline=rgba('Ink'), width=3 * S)
        d.line([(sx - 9 * S, sy + k * 3 * S), (sx + 24 * S, sy - k * 7 * S)], fill=rgba('Ink'), width=4 * S)
    im = down(im)
    d = ImageDraw.Draw(im)
    d.text((240, 160), "Gibby's 100% Satisfaction Guarantee*", font=nunito(20, 800), fill=rgba('Ink'), anchor='mm')
    d.text((240, 186), '*Until the gate opens.', font=nunito(14, 600), fill=rgba('Ink', 220), anchor='mm')
    return im


# ---------------------------------------------------------------- stamps
def text_on_arc(img, s, fnt, cx, cy, r, a_mid, fill, spacing=1.0, inward=False):
    """Letters round a circle, centred on a_mid (deg, 0 = up, clockwise), upright to the reader at the top."""
    widths = [fnt.getlength(ch) for ch in s]
    total = sum(widths) * spacing
    sgn = -1.0 if inward else 1.0
    a = a_mid - sgn * math.degrees(total / r) / 2
    for ch, w_ in zip(s, widths):
        aw = sgn * math.degrees(w_ * spacing / r)
        ac = a + aw / 2
        tile = Image.new('RGBA', (int(fnt.size * 2), int(fnt.size * 2)), (0, 0, 0, 0))
        ImageDraw.Draw(tile).text((tile.width / 2, tile.height / 2), ch, font=fnt, fill=fill, anchor='mm')
        rot = -ac if not inward else 180 - ac
        tile = tile.rotate(rot, resample=Image.BICUBIC)
        rad = math.radians(ac)
        x, y = cx + r * math.sin(rad), cy - r * math.cos(rad)
        img.alpha_composite(tile, (int(x - tile.width / 2), int(y - tile.height / 2)))
        a += aw


def stamp_sold():
    s = 256 * S
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c, R = s / 2, 110 * S
    ink = rgba('Ink')
    d.ellipse([c - R, c - R, c + R, c + R], outline=ink, width=9 * S)
    d.ellipse([c - R + 16 * S, c - R + 16 * S, c + R - 16 * S, c + R - 16 * S], outline=ink, width=4 * S)
    d.ellipse([c - 68 * S, c - 68 * S, c + 68 * S, c + 68 * S], outline=ink, width=4 * S)
    for a in (90, 270):                                         # the two stars between the ring words
        rad = math.radians(a)
        x, y = c + 86 * S * math.sin(rad), c - 86 * S * math.cos(rad)
        d.polygon(star_pts(x, y, 4 * S, 10 * S, 5), fill=ink)
    d.rectangle([c - 100 * S, c - 30 * S, c + 100 * S, c + 30 * S], fill=ink)
    d.text((c, c + 2 * S), 'SOLD', font=righteous(56 * S), fill=(0, 0, 0, 0), anchor='mm')
    # punch the word out of the bar (the paper shows through)
    word = Image.new('L', im.size, 0)
    ImageDraw.Draw(word).text((c, c + 2 * S), 'SOLD', font=righteous(56 * S), fill=255, anchor='mm')
    im.putalpha(ImageChops.subtract(im.getchannel('A'), word))
    text_on_arc(im, 'THANK YOU!', righteous(26 * S), c, c, 87 * S, 0, ink, 1.15)
    text_on_arc(im, 'GOPHER SPACELINES', righteous(17 * S), c, c, 82 * S, 180, ink, 1.1, inward=True)
    im = im.rotate(12, resample=Image.BICUBIC)                  # -12 deg (clockwise on screen)
    return apply_grunge(down(im), 1)


def banner_soon():
    w, h = 820 * S, 220 * S
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    b = Image.new('RGBA', (760 * S, 110 * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(b)
    notch = 30 * S
    pts = [(0, 0), (b.width, 0), (b.width - notch, b.height / 2), (b.width, b.height), (0, b.height), (notch, b.height / 2)]
    d.polygon(pts, fill=rgba('HullCream'))
    d.line(pts + [pts[0]], fill=rgba('Ink'), width=6 * S, joint='curve')
    d.text((b.width / 2, b.height / 2 + 2 * S), 'COMING SOON TO YOUR DEPOT', font=righteous(40 * S), fill=rgba('Ink'),
           anchor='mm')
    b = b.rotate(6, resample=Image.BICUBIC, expand=True)
    im.alpha_composite(b, ((w - b.width) // 2, (h - b.height) // 2))
    return down(im)


def warn_tri(d, cx, cy, side, fill, cut):
    h = side * math.sqrt(3) / 2
    d.polygon([(cx, cy - h * 0.62), (cx + side / 2, cy + h * 0.38), (cx - side / 2, cy + h * 0.38)], fill=fill)
    d.rectangle([cx - side * 0.05, cy - h * 0.28, cx + side * 0.05, cy + h * 0.1], fill=cut)
    d.ellipse([cx - side * 0.06, cy + h * 0.16, cx + side * 0.06, cy + h * 0.28], fill=cut)


def stamp_credit_hold():
    # R2 editor round: the subline crossed the inner border; it is now two lines right of the triangle, under the
    # headline, inside the border, at 36 px (about 12 px on a 640 x 480 screen: the code draws the 960 x 400 texture at
    # 840 x 350 on the 1600 x 1000 book). The stamp is 860 x 244 so it fits 960 x 400 turned 10 deg with a margin.
    w, h = 860 * S, 244 * S
    st = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(st)
    red = rgba('HazardRed')
    d.rectangle([0, 0, w - 1, h - 1], outline=red, width=12 * S)
    d.rectangle([20 * S, 20 * S, w - 21 * S, h - 21 * S], outline=red, width=4 * S)
    warn_tri(d, 116 * S, 118 * S, 128 * S, red, (0, 0, 0, 0))
    tx = 526 * S                                          # the text column's centre (right of the triangle)
    d.text((tx, 78 * S), 'CREDIT HOLD', font=righteous(94 * S), fill=red, anchor='mm')
    sub = nunito(36 * S, 800)
    d.text((tx, 150 * S), 'The team side is closed', font=sub, fill=red, anchor='mm')
    d.text((tx, 191 * S), 'until the bank is back above 0.', font=sub, fill=red, anchor='mm')
    sp = Image.new('L', (w, h), 0)                       # the spared zone: the triangle and the subline
    sd = ImageDraw.Draw(sp)
    sd.rectangle([45 * S, 40 * S, 192 * S, 182 * S], fill=255)
    sd.rectangle([200 * S, 124 * S, w - 28 * S, 216 * S], fill=255)
    im = Image.new('RGBA', (960 * S, 400 * S), (0, 0, 0, 0))
    spi = Image.new('L', im.size, 0)
    st = st.rotate(10, resample=Image.BICUBIC, expand=True)
    sp = sp.rotate(10, resample=Image.BICUBIC, expand=True)
    im.alpha_composite(st, ((im.width - st.width) // 2, (im.height - st.height) // 2))
    spi.paste(sp, ((im.width - sp.width) // 2, (im.height - sp.height) // 2))
    # the brief caps the voids at 15 % on the triangle and the subline; a void across a thin subline stroke still
    # loses the letter (4 % still ate two in the editor round), so they are held to 0.2 %, the rest to the brief's 30 %
    return apply_grunge_limited(down(im), 2, down(spi.convert('RGBA')).getchannel('R'), lim_spare=0.002,
                                name='T_WB_Stamp_CreditHold')


# ---------------------------------------------------------------- requisition slip
SLIP_FIELDS = {'No': (470, 64), 'ITEM': (150, 150), 'AMOUNT': (150, 200), 'Requested': (250, 286),
               'Countersigned': (300, 346), 'Countdown': (560, 200)}


def slip():
    w, h = 640, 420
    im = Image.new('RGBA', (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # the paper with a perforated (torn-off) top edge
    top = 18 * S
    pts = [(0, top)]
    k = 0
    while k * 16 * S < w * S:
        pts += [(k * 16 * S + 8 * S, top - 7 * S), ((k + 1) * 16 * S, top)]
        k += 1
    pts += [(w * S, h * S), (0, h * S)]
    d.polygon(pts, fill=rgba('Starlight'))
    d.line([(0, h * S - 2 * S), (w * S, h * S - 2 * S)], fill=rgba('StationPanel'), width=4 * S)
    im = down(im)
    d = ImageDraw.Draw(im)
    ink = rgba('Ink')
    d.text((30, 64), 'GOPHER SPACELINES  \u00b7  REQUISITION', font=nunito(20, 900), fill=ink, anchor='ls')
    d.text((420, 64), 'No.', font=courier(22), fill=ink, anchor='ls')
    d.line([(30, 80), (610, 80)], fill=ink, width=2)
    d.text((30, 104), 'Form G-7  \u00b7  Cabin & Livery  \u00b7  Head Office copy', font=nunito(13, 600), fill=rgba('PanelSlate'),
           anchor='ls')
    for lab, (x, y) in (('ITEM:', SLIP_FIELDS['ITEM']), ('AMOUNT:', SLIP_FIELDS['AMOUNT'])):
        d.text((30, y), lab, font=courier(22), fill=ink, anchor='ls')
        d.line([(x - 6, y + 6), (500, y + 6)], fill=rgba('StationPanel'), width=2)
    for lab, key in (('Requested by:', 'Requested'), ('Countersigned by:', 'Countersigned')):
        x, y = SLIP_FIELDS[key]
        d.text((30, y), lab, font=courier(22), fill=ink, anchor='ls')
        d.line([(x - 6, y + 6), (610, y + 6)], fill=rgba('PanelSlate'), width=2)
    d.text((610, 396), '*Countersign within 20 seconds or the order lapses. Nothing is spent.', font=nunito(12, 600),
           fill=rgba('PanelSlate'), anchor='rs')
    return im


# ---------------------------------------------------------------- the review sheet (a mock of every state)
def hivis_key(d, cx, cy, w, h, label, grey=False):
    body = rgba('Regolith') if grey else rgba('HiVisYellow')
    d.rounded_rectangle([cx - w / 2, cy - h / 2 + 6, cx + w / 2, cy + h / 2 + 6], 12, fill=rgba('Ink'))
    d.rounded_rectangle([cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2], 12, fill=body, outline=rgba('Ink'), width=3)
    d.text((cx, cy), label, font=righteous(int(h * 0.5)), fill=rgba('Ink'), anchor='mm')


def to_grey(img):
    g = ImageOps.grayscale(img.convert('RGB')).convert('RGBA')
    g.putalpha(img.getchannel('A'))
    return g


def mock_page(tex, state):
    """One full spread for a state: live, pending, sold, soon, hold."""
    sp = tex['T_WB_Spread'].copy()
    d = ImageDraw.Draw(sp)
    # tabs on the right edge
    for k, (lab, col, live) in enumerate((('SHIP', 'CabinTeal', False), ('LIVERY & CABIN', 'ShuttleOrange', True),
                                          ('YOU', 'PanelSlate', False))):
        t = tex['T_WB_Tab'].resize((180, 64))
        tint = Image.new('RGBA', t.size, C[col] + (255,))
        tint.putalpha(ImageChops.multiply(t.getchannel('A'), Image.new('L', t.size, 255 if live else 115)))
        tint = ImageChops.multiply(tint, t)
        x, y = SW - 196, 160 + 86 * k
        sp.alpha_composite(tint, (x, y))
        d.text((x + 96, y + 30), lab, font=righteous(18 if len(lab) > 6 else 22), fill=rgba('Starlight'), anchor='mm')
        if not live:
            d.text((x + 96, y + 52), 'COMING SOON', font=nunito(10, 800), fill=rgba('Starlight'), anchor='mm')
    # the bank tag top left
    neg = state == 'hold'
    sp.alpha_composite(VH.nine(tex['T_WB_BankTag_Debt' if neg else 'T_WB_BankTag'], 400, 48, 16), (60, 40))
    d.text((80, 64), 'COMPANY ACCOUNT', font=nunito(20, 800), fill=rgba('Ink') if neg else rgba('Starlight'), anchor='lm')
    d.text((440, 64), '-2,140' if neg else '1,240', font=nunito(24, 900), fill=rgba('HazardRed') if neg else
           rgba('Starlight'), anchor='rm')
    if neg:
        warn_tri(d, 330, 64, 26, rgba('HazardRed'), rgba('HullCream'))
    # the left page: the ad and the headline
    item = 'T_WB_Item_Bobblehead' if state == 'soon' else 'T_WB_Item_LavaLamp'
    ad = tex[item].resize((480, 480), Image.LANCZOS)
    left = Image.new('RGBA', (SW // 2, SH), (0, 0, 0, 0))
    left.alpha_composite(ad, (160, 110))
    ld = ImageDraw.Draw(left)
    name = 'Dashboard Gibby bobblehead' if state == 'soon' else 'Lava lamp'
    px = 54                                              # shrink to fit the page (the code: min 70 %, then wrap)
    while righteous(px).getlength(name) > SW // 2 - 160 and px > 38:
        px -= 2
    ld.text((80, 640), name, font=righteous(px), fill=rgba('Ink'), anchor='ls')
    wn = righteous(px).getlength(name)
    ld.arc([80, 642, 80 + min(wn, 260), 672], 200, 340, fill=rgba('ShuttleOrange'), width=5)
    pitch = ('He nods along to every bump. The perfect co-pilot!' if state == 'soon' else
             'Groovy orange glow for the cockpit. Your pilot will love it!')
    ld.text((80, 712), pitch, font=nunito(24, 500), fill=rgba('Ink'), anchor='ls')
    ld.text((80, 760), 'What it does: sits on the pilot\'s dash and wobbles.' if state == 'soon' else
            'What it does: sits on the cockpit shelf and glows.', font=nunito(22, 700), fill=rgba('Ink'), anchor='ls')
    fine = ('*Nodding not guaranteed in zero g. Head may be replaced by the real Gibby without notice.' if state == 'soon'
            else '*Bulb not included. Blobs may stick. Gibby is not liable for grooviness.')
    ld.text((80, 800), fine, font=nunito(14, 600), fill=rgba('Ink', 200), anchor='ls')
    if state == 'soon':
        left = to_grey(left)
        lg = ImageDraw.Draw(left)
        ban = tex['T_WB_Banner_Soon']
        left.alpha_composite(ban, ((SW // 2 - ban.width) // 2, 280))
        lg.polygon([(80, 860), (94, 846), (108, 860), (94, 874)], fill=rgba('SignalBlue'), outline=rgba('Ink'))
        lg.text((120, 868), 'Complete your first run: 0/1', font=nunito(22, 800), fill=rgba('Ink'), anchor='ls')
    sp.alpha_composite(left)
    # the price flash on the ad
    pf = tex['T_WB_PriceFlash_Grey' if state == 'soon' else 'T_WB_PriceFlash'].resize((190, 190), Image.LANCZOS)
    sp.alpha_composite(pf, (560, 130))
    lab = 'FREE!' if state == 'soon' else '400'
    tile = Image.new('RGBA', (190, 190), (0, 0, 0, 0))
    ImageDraw.Draw(tile).text((95, 97), lab, font=righteous(44 if lab == '400' else 36),
                              fill=rgba('Ink') if state == 'soon' else rgba('Starlight'), anchor='mm')
    sp.alpha_composite(tile.rotate(-8, resample=Image.BICUBIC), (560, 130))
    # the right page: the order form, per state
    rx = SW // 2 + 90
    if state in ('live', 'hold'):
        d.text((rx, 200), 'ORDER FORM', font=righteous(40), fill=rgba('Ink'), anchor='ls')
        d.text((rx, 250), 'Lava lamp (cockpit shelf)  .  .  .  .  400', font=courier(26), fill=rgba('Ink'), anchor='ls')
        d.text((rx, 290), 'Fitted at the gate by Gibby\'s Fit-Out Crew*', font=nunito(20, 600), fill=rgba('Ink'), anchor='ls')
        d.text((rx, 318), '*Mostly.', font=nunito(14, 600), fill=rgba('Ink', 200), anchor='ls')
        hivis_key(d, rx + 300, 430, 260, 80, 'ORDER', grey=state == 'hold')
    elif state == 'pending':
        sl = tex['T_WB_Slip']
        sp.alpha_composite(sl, (rx - 10, 170))
        sd = ImageDraw.Draw(sp)
        ox, oy = rx - 10, 170
        sd.text((ox + 470, oy + 64), '0042', font=courier(22), fill=rgba('Ink'), anchor='ls')
        sd.text((ox + 150, oy + 150), 'Lava lamp', font=courier(22), fill=rgba('Ink'), anchor='ls')
        sd.text((ox + 150, oy + 200), '400', font=courier(22), fill=rgba('Ink'), anchor='ls')
        sd.text((ox + 250, oy + 286), 'Zib', font=kalam(26), fill=rgba('PanelSlate'), anchor='ls')
        sd.text((ox + 600, oy + 200), '0:17', font=nunito(28, 900), fill=rgba('Ink'), anchor='rs')
        sd.text((rx + 20, 640), 'CANCEL', font=nunito(20, 900), fill=rgba('Ink'), anchor='ls')
        sd.line([(rx + 20, 646), (rx + 102, 646)], fill=rgba('Ink'), width=2)
    elif state == 'sold':
        d.text((rx, 200), 'ORDER FORM', font=righteous(40), fill=rgba('Ink'), anchor='ls')
        d.text((rx, 250), 'Lava lamp (cockpit shelf)  .  .  .  .  400', font=courier(26), fill=rgba('Ink'), anchor='ls')
        cp = tex['T_WB_Coupon']
        sp.alpha_composite(cp, (rx + 40, 380))
        hivis_key(ImageDraw.Draw(sp), rx + 40 + 240, 380 + 70, 220, 70, 'RETURN')
    elif state == 'soon':
        d.text((rx, 200), 'ORDER FORM', font=righteous(40), fill=rgba('Regolith'), anchor='ls')
        hivis_key(d, rx + 300, 430, 260, 80, 'ORDER', grey=True)
    if state == 'sold':
        st = tex['T_WB_Stamp_Sold'].resize((300, 300), Image.LANCZOS)
        sp.alpha_composite(st, (420, 300))
    if state == 'hold':
        st = tex['T_WB_Stamp_CreditHold']
        sp.alpha_composite(st, ((SW - st.width) // 2, (SH - st.height) // 2))
    return sp


def sheet(tex):
    states = ['live', 'pending', 'sold', 'soon', 'hold']
    pages = [mock_page(tex, s) for s in states]
    tw, th = 800, 500
    cols = 2
    parts = [p.resize((tw, th), Image.LANCZOS) for p in pages]
    # the loose textures on a slate tile
    loose = Image.new('RGBA', (tw, th), rgba('PanelSlate'))
    x = 10
    for n, sz in (('T_WB_Item_LavaLamp', 180), ('T_WB_Item_Bobblehead', 180), ('T_WB_PriceFlash', 110)):
        loose.alpha_composite(tex[n].resize((sz, sz), Image.LANCZOS), (x, 10))
        x += sz + 10
    loose.alpha_composite(tex['T_WB_Stamp_Sold'].resize((150, 150), Image.LANCZOS), (x, 10))
    loose.alpha_composite(tex['T_WB_Coupon'].resize((288, 132), Image.LANCZOS), (10, 200))
    loose.alpha_composite(tex['T_WB_Slip'].resize((288, 189), Image.LANCZOS), (310, 200))
    loose.alpha_composite(tex['T_WB_Tab'].resize((96, 64)), (620, 200))
    loose.alpha_composite(tex['T_WB_PriceFlash_Grey'].resize((90, 90), Image.LANCZOS), (700, 10))
    loose.alpha_composite(VH.nine(tex['T_WB_BankTag'], 160, 40, 16), (620, 280))
    loose.alpha_composite(VH.nine(tex['T_WB_BankTag_Debt'], 160, 40, 16), (620, 330))
    loose.alpha_composite(tex['T_WB_Banner_Soon'].resize((410, 110), Image.LANCZOS), (5, 385))
    loose.alpha_composite(tex['T_WB_Stamp_CreditHold'].resize((360, 150), Image.LANCZOS), (420, 340))
    parts.append(loose)
    rows = (len(parts) + cols - 1) // cols
    out = Image.new('RGBA', (tw * cols, th * rows), rgba('Ink'))
    for i, p in enumerate(parts):
        out.alpha_composite(p, ((i % cols) * tw, (i // cols) * th))
    os.makedirs(RENDERS, exist_ok=True)
    out.convert('RGB').save(os.path.join(RENDERS, '59_WishBook_UI.png'))
    to_grey(out).convert('RGB').save(os.path.join(RENDERS, '59_WishBook_UI_Gray.png'))
    print('wrote Art/FirstPlayable/Renders/59_WishBook_UI.png and _Gray.png')


def grey_checks():
    """The brief's grey test: every stamp at least 60 grey off the page."""
    def lum(c):
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
    page = lum(C['HullCream'])
    for n in ('Ink', 'HazardRed', 'ShuttleOrange', 'SignalBlue'):
        print(f'grey check: {n} vs Hull Cream page: {abs(page - lum(C[n])):.0f} (need >= 60)')
    print(f'grey check: bank tag in debt, HazardRed on HullCream: {abs(page - lum(C["HazardRed"])):.0f}; '
          f'the old red on CabinTeal: {abs(lum(C["CabinTeal"]) - lum(C["HazardRed"])):.0f}')
    print(f'grey check: grey flash, Ink on StationPanel: {abs(lum(C["StationPanel"]) - lum(C["Ink"])):.0f}')


def main():
    tex = {
        'T_WB_Spread': spread(),
        'T_WB_Tab': tab(),
        'T_WB_Item_LavaLamp': item_lavalamp(),
        'T_WB_Item_Bobblehead': item_bobblehead(),
        'T_WB_PriceFlash': price_flash(),
        'T_WB_Coupon': coupon(),
        'T_WB_Stamp_Sold': stamp_sold(),
        'T_WB_Banner_Soon': banner_soon(),
        'T_WB_Stamp_CreditHold': stamp_credit_hold(),
        'T_WB_Slip': slip(),
        'T_WB_PriceFlash_Grey': price_flash_grey(),
        'T_WB_BankTag': bank_tag(False),
        'T_WB_BankTag_Debt': bank_tag(True),
    }
    for n, im in tex.items():
        save(im, os.path.join(HERE, n + '.png'))
    grey_checks()
    sheet(tex)


if __name__ == '__main__':
    main()
