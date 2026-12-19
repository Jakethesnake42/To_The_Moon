"""Stage 9 sketch (art-director, 19 Dec 2026): Docs/Art/Brief_Stage9_Lever.md.

A: bulkhead A's starboard half from the cabin with the Express Disembarkation panel above the CYCLE twin and the
docking station. B: the panel front, guard shut. C: the side section (guard and lever travel, head clearance).
D: the INTERLOCK tile states and the air gauge. E: the ticket book on the purser's board, and alone. F: the thinking
bubbles and the cash wad. G: a silhouette line-up. Plain Pillow, drawn at 2x and scaled down.
  python Docs/Art/stage9_lever_sketch.py
Writes Docs/Art/Stage9_Lever_Sketch.png and Stage9_Lever_Sketch_Gray.png.
"""
import csv
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
FONTS = os.path.join(ROOT, 'Art', 'UI', 'Fonts')
with open(os.path.join(ROOT, 'Art', 'FirstPlayable', 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name, a=255):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)


def font(name, px):
    return ImageFont.truetype(os.path.join(FONTS, name), max(6, int(round(px))))


RIGHT, COUR, KALAM, NUNITO = 'Righteous-Regular.ttf', 'CourierPrime-Bold.ttf', 'Kalam-Bold.ttf', 'Nunito-Variable.ttf'
Q = 2                                   # supersample
W, H = 1800, 1320
sheet = Image.new('RGBA', (W * Q, H * Q), C('StationPanel'))
d = ImageDraw.Draw(sheet)
INK = C('Ink')


def cap(c_cm, s):
    """Font px for a cap height in cm at s px/cm (cap is about 0.7 of the em)."""
    return c_cm * s / 0.7


def title(x, y, text):
    d.text((x * Q, y * Q), text, font=font(RIGHT, 22 * Q), fill=INK)


def note(x, y, text, size=13, fill=None):
    d.text((x * Q, y * Q), text, font=font(NUNITO, size * Q), fill=fill or INK)


def dashed(dr, p0, p1, fill, width, dash=8):
    (x0, y0), (x1, y1) = p0, p1
    n = max(1, int(math.hypot(x1 - x0, y1 - y0) / dash))
    for i in range(0, n, 2):
        a, b = i / n, min(1.0, (i + 1) / n)
        dr.line((x0 + (x1 - x0) * a, y0 + (y1 - y0) * a, x0 + (x1 - x0) * b, y0 + (y1 - y0) * b), fill=fill, width=width)


def star(cx, cy, r0, r1, n=8, rot=0.0):
    pts = []
    for i in range(2 * n):
        r = r0 if i % 2 == 0 else r1
        a = rot + math.pi * i / n
        pts.append((cx + r * math.cos(a), cy - r * math.sin(a)))
    return pts


def stripes(img, box, mask_box_outer, mask_box_inner, pitch, width_px):
    """Hi-Vis / Ink 45-degree stripes in the frame between two boxes."""
    x0, y0, x1, y1 = [int(v) for v in mask_box_outer]
    tile = Image.new('RGBA', (x1 - x0, y1 - y0), C('HiVisYellow'))
    td = ImageDraw.Draw(tile)
    w = x1 - x0
    hgt = y1 - y0
    k = -hgt
    while k < w + hgt:
        td.polygon([(k, 0), (k + pitch / 2, 0), (k + pitch / 2 + hgt, hgt), (k + hgt, hgt)], fill=C('Ink'))
        k += pitch
    m = Image.new('L', tile.size, 0)
    md = ImageDraw.Draw(m)
    md.rectangle((0, 0, w, hgt), fill=255)
    ix0, iy0, ix1, iy1 = mask_box_inner
    md.rectangle((ix0 - x0, iy0 - y0, ix1 - x0, iy1 - y0), fill=0)
    img.paste(tile, (x0, y0), m)


# ------------------------------------------------------------------ the INTERLOCK tile and the gauge (reused by B, D)
def tile(dr, cx, cy, s, state):
    """19.5 x 8.25 annunciator tile at s px/cm; state 'Sealed', 'Open' or 'Off'."""
    w, h = 19.5 * s, 8.25 * s
    lens = {'Sealed': C('GoGreen_Lamp'), 'Open': C('HazardRed'), 'Off': C('Ink')}[state]
    legend = {'Sealed': 'SEALED', 'Open': 'OPEN', 'Off': 'OPEN'}[state]
    lc = C('PanelSlate') if state == 'Off' else INK
    dr.rounded_rectangle((cx - w / 2 - 0.6 * s, cy - h / 2 - 0.6 * s, cx + w / 2 + 0.6 * s, cy + h / 2 + 0.6 * s),
                         1.0 * s, fill=C('ChromeTrim'))
    dr.rounded_rectangle((cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2), 0.7 * s, fill=lens)
    mx, r = cx - w / 2 + 4.2 * s, 2.6 * s
    if state == 'Sealed':
        dr.ellipse((mx - r, cy - r, mx + r, cy + r), outline=INK, width=max(2, int(0.5 * s)))
    else:
        tri = [(mx, cy - r * 1.1), (mx + r * 1.1, cy + r * 0.85), (mx - r * 1.1, cy + r * 0.85)]
        dr.polygon(tri, outline=lc, width=max(2, int(0.45 * s)))
        dr.text((mx, cy + 0.25 * s), '!', font=font(RIGHT, cap(2.4, s)), fill=lc, anchor='mm')
    dr.text((cx + 3.6 * s, cy), legend, font=font(RIGHT, cap(2.4, s)), fill=lc, anchor='mm')


def gauge(dr, cx, cy, s, fill_v):
    dr.ellipse((cx - 10.5 * s, cy - 10.5 * s, cx + 10.5 * s, cy + 10.5 * s), fill=C('ChromeTrim'))
    dr.ellipse((cx - 9 * s, cy - 9 * s, cx + 9 * s, cy + 9 * s), fill=C('HullCream'))

    def at(v, r):
        a = math.radians(225 - 270 * v)
        return cx + r * s * math.cos(a), cy - r * s * math.sin(a)
    # the Go Green FULL band (92-100 %)
    a0, a1 = 225 - 270 * 1.0, 225 - 270 * 0.92
    dr.arc((cx - 7.9 * s, cy - 7.9 * s, cx + 7.9 * s, cy + 7.9 * s), -a1, -a0, fill=C('GoGreen'), width=int(1.5 * s))
    for i in range(11):
        v = i / 10
        r0 = 6.2 if i % 5 == 0 else 6.9
        dr.line((*at(v, r0), *at(v, 8.6)), fill=INK, width=max(2, int(0.35 * s)))
    x, y = at(1.0, 9.8)
    dr.ellipse((x - 0.6 * s, y - 0.6 * s, x + 0.6 * s, y + 0.6 * s), fill=INK)          # the Ink dot by FULL
    dr.text(at(0.0, 4.6), 'E', font=font(RIGHT, cap(1.4, s)), fill=INK, anchor='mm')
    dr.text(at(1.0, 4.4), 'FULL', font=font(RIGHT, cap(1.1, s)), fill=INK, anchor='mm')
    dr.text((cx, cy - 3.6 * s), 'AIR TANK', font=font(RIGHT, cap(1.2, s)), fill=INK, anchor='mm')
    dr.line((cx, cy, *at(fill_v, 7.5)), fill=INK, width=max(3, int(0.8 * s)))
    dr.ellipse((cx - 1.2 * s, cy - 1.2 * s, cx + 1.2 * s, cy + 1.2 * s), fill=C('ChromeTrim'), outline=INK)


# ------------------------------------------------------------------ the panel, front (panel frame: u right, v up, cm)
def panel(img, cx, cy, s, lamp='Sealed', fill_v=1.0, detail=True):
    dr = ImageDraw.Draw(img)

    def P(u, v):
        return cx + u * s, cy - v * s

    def box(u0, v0, u1, v1):
        (x0, y1), (x1, y0) = P(u0, v0), P(u1, v1)
        return x0, y0, x1, y1
    dr.rounded_rectangle(box(-40, -32, 40, 32), 4 * s, fill=C('PanelSlate'), outline=C('ChromeTrim'), width=max(2, int(s)))
    for su, sv in ((-36, -28), (-36, 28), (36, -28), (36, 28), (0, -28), (0, 28)):
        x, y = P(su, sv)
        dr.ellipse((x - 0.8 * s, y - 0.8 * s, x + 0.8 * s, y + 0.8 * s), fill=C('ChromeTrim'))
    # the sign
    dr.rounded_rectangle(box(-37, 3, 5, 29), 2 * s, fill=C('HullCream'))
    dr.rounded_rectangle(box(-36, 4, 4, 28), 1.6 * s, outline=C('PanelSlate'), width=max(1, int(0.4 * s)))
    if detail:
        x, y = P(-32, 24)
        dr.ellipse((x - 3.5 * s, y - 3.5 * s, x + 3.5 * s, y + 3.5 * s), fill=C('ShuttleOrange'))
        dr.ellipse((x - 2.6 * s, y - 2.6 * s, x + 2.6 * s, y + 2.6 * s), fill=C('HullCream'))
        dr.text((x, y), 'G', font=font(RIGHT, cap(3.2, s)), fill=INK, anchor='mm')
        dr.text(P(-14, 24), 'EXPRESS', font=font(RIGHT, cap(4.5, s)), fill=INK, anchor='mm')
        dr.text(P(-16, 18.5), 'DISEMBARKATION', font=font(RIGHT, cap(3.0, s)), fill=INK, anchor='mm')
        for ln, th, vv in ((34, 1.2, 15.3), (26, 0.9, 13.8), (18, 0.6, 12.6)):
            dr.rounded_rectangle(box(-33, vv - th / 2, -33 + ln, vv + th / 2), th * s / 2, fill=C('ShuttleOrange'))
        nf = font(NUNITO, cap(1.6, s))
        dr.text(P(-16, 10), 'Gopher Spacelines thanks you', font=nf, fill=INK, anchor='mm')
        dr.text(P(-16, 7.7), 'for flying with us.', font=nf, fill=INK, anchor='mm')
        dr.text(P(-16, 4.9), '1. LIFT  2. PULL  3. WAVE GOODBYE', font=font(COUR, cap(1.2, s)), fill=INK, anchor='mm')
        x, y = P(2, 28)
        dr.polygon(star(x, y, 4.5 * s, 2.8 * s, 8, math.pi / 8), fill=C('ShuttleOrange'))
        dr.text((x, y), 'NEW!', font=font(RIGHT, cap(1.4, s)), fill=C('HullCream'), anchor='mm')
    # the gauge, INTERLOCK, the card
    gauge(dr, *P(-26, -15), s, fill_v)
    dr.text(P(-26, -27.6), 'REFILL 60 SEC', font=font(RIGHT, cap(1.0, s)), fill=C('HullCream'), anchor='mm')
    dr.text(P(-4, -7.9), 'INTERLOCK', font=font(RIGHT, cap(1.6, s)), fill=C('HullCream'), anchor='mm')
    tile(dr, *P(-4, -14), s, lamp)
    dr.rectangle(box(-12, -26.75, 4, -22.25), fill=C('HullCream'))
    for tu in (-12.5, 3.5):
        dr.rectangle(box(tu - 0.8, -23.2, tu + 1.8, -21.6), fill=C('Regolith'))
    kf = font(KALAM, cap(1.1, s))
    dr.text(P(-4, -23.6), 'LAMP WORKS.', font=kf, fill=INK, anchor='mm')
    dr.text(P(-4, -25.5), 'INTERLOCK ON ORDER.', font=kf, fill=INK, anchor='mm')
    # the lever column: stripe frame, Ink gate, boss, arm, guard
    stripes(img, None, box(10, -30, 38, 23), box(12, -28, 36, 21), 2.5 * s, 0)
    dr = ImageDraw.Draw(img)
    dr.rectangle(box(12, -28, 36, 21), fill=INK)
    dr.rectangle(box(22.8, -24, 25.2, -3), fill=C('ChromeTrim'))
    x, y = P(24, -24)
    dr.ellipse((x - 3.5 * s, y - 3.5 * s, x + 3.5 * s, y + 3.5 * s), fill=C('ChromeTrim'), outline=INK)
    dr.rectangle(box(13, 21, 35, 22.5), fill=C('ChromeTrim'))
    dr.rounded_rectangle(box(13, -3, 35, 21), 1.0 * s, fill=C('HazardRed'))
    tx, ty = P(24, 9)
    r = 6.9 * s
    dr.rounded_rectangle((tx - 0.2, ty - 0.2, tx + 0.2, ty + 0.2), 1, fill=C('HullCream'))
    dr.polygon([(tx, ty - r * 0.95), (tx + r * 0.87, ty + r * 0.55), (tx - r * 0.87, ty + r * 0.55)], fill=C('HullCream'))
    dr.text((tx, ty + 0.8 * s), '!', font=font(RIGHT, cap(5.0, s)), fill=INK, anchor='mm')


# ------------------------------------------------------------------ A: bulkhead A, starboard half, from the cabin
def panel_A(ox, oy):
    s = 1.7 * Q

    def P(Y, Z):          # reader looks aft: starboard (+Y) on the left
        return ox * Q + (205 - Y) * s, oy * Q + (330 - Z) * s
    wall = [P(200, 0), P(200, 150)]
    for i in range(0, 41):
        Y = 200 - i * (275 / 40)
        wall.append(P(Y, 150 + math.sqrt(max(0.0, 200 ** 2 - Y ** 2))))
    wall += [P(-75, 0)]
    d.polygon(wall, fill=C('HullCream'), outline=INK)
    d.rectangle((*P(200, 60), *P(-75, 0)), fill=C('WalnutVeneer'))
    d.rectangle((*P(200, 75), *P(-75, 60)), fill=C('ShuttleOrange'))

    def stadium(half, z0, z1, fill, outline=None):
        r = half
        x0, _ = P(half, 0)
        x1, _ = P(-half, 0)
        _, yt = P(0, z1)
        _, yb = P(0, z0)
        d.rounded_rectangle((x0, yt, x1, yb), r * s, fill=fill, outline=outline)
    stadium(65, 0, 220, C('PanelSlate'))
    stadium(50, 5, 205, C('HullCream'), INK)
    x, y = P(0, 160)
    d.ellipse((x - 18 * s, y - 18 * s, x + 18 * s, y + 18 * s), fill=C('ChromeTrim'))
    d.ellipse((x - 13 * s, y - 13 * s, x + 13 * s, y + 13 * s), fill=C('DeepSpaceGlass'))
    x, y = P(0, 105)
    d.ellipse((x - 22 * s, y - 22 * s, x + 22 * s, y + 22 * s), outline=C('HiVisYellow'), width=int(2.2 * s))
    d.rectangle((*P(13, 230), *P(-13, 220)), fill=C('PanelSlate'))
    d.rectangle((*P(30, 247), *P(-30, 225)), fill=C('HullCream'), outline=C('PanelSlate'), width=Q)
    d.text(P(0, 238), 'AIRLOCK', font=font(RIGHT, cap(7.5, s)), fill=INK, anchor='mm')
    d.rectangle((*P(50, 278), *P(-50, 252)), fill=C('HullCream'), outline=C('PanelSlate'), width=Q * 2)
    d.text(P(0, 265), 'SOULS ABOARD  5', font=font(RIGHT, cap(8, s)), fill=INK, anchor='mm')
    # the grab handle, the CYCLE twin and its tile
    d.rectangle((*P(73, 156), *P(67, 124)), fill=C('PanelSlate'))
    d.rectangle((*P(71.5, 150), *P(68.5, 130)), fill=C('HiVisYellow'))
    d.rounded_rectangle((*P(100, 151), *P(76, 115)), 3 * s, fill=C('PanelSlate'))
    d.rectangle((*P(98, 149), *P(78, 135)), fill=INK)
    x, y = P(88, 125)
    d.ellipse((x - 6 * s, y - 6 * s, x + 6 * s, y + 6 * s), fill=C('HiVisYellow'))
    d.rectangle((*P(98, 175), *P(78, 167)), fill=INK)
    # the docking station
    d.rectangle((*P(187, 202), *P(117, 88)), fill=C('PanelSlate'))
    d.rectangle((*P(172, 175), *P(132, 141)), fill=C('HullCream'))
    d.rectangle((*P(167, 170), *P(137, 147)), fill=C('DeepSpaceGlass'))
    d.text(P(152, 195), 'DOCKING CONTROL', font=font(RIGHT, cap(3.2, s)), fill=C('HullCream'), anchor='mm')
    for dy in (-12, 12):
        x, y = P(152 + dy, 120)
        d.ellipse((x - 6 * s, y - 6 * s, x + 6 * s, y + 6 * s), fill=C('HullCream'), outline=C('ChromeTrim'))
    # the new panel (u = 110 - Y; panel centre Y 110, Z 238)
    pimg = Image.new('RGBA', (int(84 * s), int(70 * s)), (0, 0, 0, 0))
    panel(pimg, 42 * s, 35 * s, s, 'Sealed', 1.0, detail=True)
    x, y = P(110, 238)
    sheet.alpha_composite(pimg, (int(x - 42 * s), int(y - 35 * s)))
    # the eye line and a crew outline at the docking station
    dashed(d, P(200, 165), P(-75, 165), C('SignalBlue'), Q)
    note(ox + 395, oy + (330 - 165) * 1.7 - 18, 'eye 165', 11, C('SignalBlue'))
    x, _ = P(152, 0)
    _, yb = P(0, 0)
    hs = s
    d.rounded_rectangle((x - 22 * hs, yb - 150 * hs, x + 22 * hs, yb - 85 * hs), 8 * hs, outline=C('Ink', 160), width=Q)
    d.ellipse((x - 12 * hs, yb - 182 * hs, x + 12 * hs, yb - 154 * hs), outline=C('Ink', 160), width=Q)
    for lx in (-16, 4):
        d.rectangle((x + lx * hs, yb - 88 * hs, x + (lx + 12) * hs, yb), outline=C('Ink', 160), width=Q)
    title(ox, oy - 34, 'A  Bulkhead A, cabin face, starboard half')
    note(ox + 300, oy - 12, 'looking aft: starboard is on the left', 12)
    note(ox, oy + 330 * 1.7 + 6, 'New panel: HF Y +70..+150, Z 206..270 (world pivot (110, -1625, 273), yaw -90).'
         ' Lever column over the CYCLE twin; sign over the docking station.', 12)


# ------------------------------------------------------------------ C: the side section
def panel_C(ox, oy):
    s = 4.0 * Q
    Z0, Z1 = 150, 285

    def P(X, Z):
        return ox * Q + (X + 12) * s, oy * Q + (Z1 - Z) * s
    d.rectangle((*P(-12, Z1), *P(0, Z0)), fill=C('HullCream'))                 # bulkhead A (section)
    d.rectangle((*P(0, 270), *P(3, 206)), fill=C('PanelSlate'))                # back plate
    d.rectangle((*P(3, 259), *P(4, 210)), fill=INK)                            # gate plate
    d.rectangle((*P(0, 202), *P(4, 150)), fill=C('PanelSlate'))                # the CYCLE twin / docking panel below
    d.rectangle((*P(4, 262.5), *P(7, 259)), fill=C('ChromeTrim'))              # hinge block
    d.rectangle((*P(4, 217.5), *P(7, 210.5)), fill=C('ChromeTrim'))            # boss
    piv = (8.2, 214)

    def lever(theta, col, width, dash=False):
        a = math.radians(theta)
        end = (piv[0] + 28 * math.sin(a), piv[1] + 28 * math.cos(a))
        tip = (piv[0] + 36.5 * math.sin(a), piv[1] + 36.5 * math.cos(a))
        if dash:
            dashed(d, P(*piv), P(*end), col, width)
            dashed(d, P(*end), P(*tip), C('HiVisYellow'), width)
        else:
            d.line((*P(*piv), *P(*end)), fill=col, width=width)
            d.line((*P(*end), *P(*tip)), fill=C('HiVisYellow'), width=int(width * 1.3))
            x, y = P(*tip)
            d.ellipse((x - 1.6 * s, y - 1.6 * s, x + 1.6 * s, y + 1.6 * s), fill=C('HiVisYellow'), outline=INK)
    lever(90, C('ChromeTrim', 150), int(2.4 * s * 0.6))
    lever(60, INK, Q * 2, dash=True)
    lever(0, C('ChromeTrim'), int(2.4 * s * 0.6))

    def guard(phi, fill, outline):
        hx, hz = 7.0, 259.0
        c, sn = math.cos(math.radians(phi)), math.sin(math.radians(phi))
        pts = []
        for rx, rv in ((-2.5, 0), (14.5, 0), (14.5, -24), (-2.5, -24)):
            pts.append(P(hx + rx * c - rv * sn, hz + rx * sn + rv * c))
        d.polygon(pts, fill=fill, outline=outline)
    guard(0, None, C('HazardRed'))
    guard(95, C('HazardRed', 210), INK)
    # the head under the fired lever (a 180 cm crew member at the CYCLE twin, 40 cm out)
    x, y = P(40, 168)
    d.ellipse((x - 12 * s, y - 14 * s, x + 12 * s, y + 14 * s), outline=INK, width=Q)
    d.line((*P(40, 182), *P(40, 211)), fill=C('SignalBlue'), width=Q)
    note((P(42, 200)[0]) / Q, P(42, 200)[1] / Q, '29 cm clear', 12, C('SignalBlue'))
    for zz in (206, 214, 238, 259, 270):
        x, y = P(-12, zz)
        d.line((x, y, x + 3 * s, y), fill=INK, width=Q)
        note(x / Q - 34, y / Q - 8, 'Z %d' % zz, 11)
    note(P(15, 279)[0] / Q, P(15, 279)[1] / Q, 'guard open 95', 12)
    note(P(18, 250)[0] / Q, P(18, 250)[1] / Q, 'guard shut', 12)
    note(P(30, 228)[0] / Q, P(30, 228)[1] / Q, '60 at 2.0 s', 12)
    note(P(30, 218)[0] / Q, P(30, 218)[1] / Q, 'fired 90 (stays down while vented)', 12)
    note(P(-11, 156)[0] / Q, P(-11, 156)[1] / Q, 'wall', 12)
    title(ox, oy - 34, 'C  Side section (cm, world Z)')


# ------------------------------------------------------------------ E: the ticket book
def book(dr, cx, cy, s, outline_only=None):
    """Front view, centre (cx, cy), s px/cm; outline_only = a colour draws the filled silhouette."""
    def B(x, z):
        return cx + x * s, cy - z * s
    sil = outline_only
    dr.rounded_rectangle((*B(-6, 10), *B(6, -10)), 1 * s, fill=sil or C('CabinTeal'))
    if not sil:
        dr.rectangle((*B(-5.5, 7.5), *B(5.5, -9.2)), fill=C('HullCream'))
        dr.rectangle((*B(-5.5, 7.5), *B(5.5, 5.0)), fill=C('CabinTeal'))
        dr.text(B(-0.8, 6.25), 'WALK-UP FARE', font=font(RIGHT, cap(1.0, s)), fill=C('HullCream'), anchor='mm')
        for i, t in enumerate(('GOPHER SPACELINES', 'ONE (1) SEAT', 'CASH ONLY', 'NO REFUNDS IN FLIGHT')):
            dr.text(B(-4.9, 3.6 - i * 1.5), t, font=font(COUR, cap(0.6, s)), fill=INK, anchor='lm')
        for k in range(9):
            x, y = B(2.5, 4.6 - k * 1.5)
            dr.ellipse((x - 0.15 * s, y - 0.15 * s, x + 0.15 * s, y + 0.15 * s), fill=INK)
        for k in range(5):
            x, y = B(-4.4 + k * 2.2, 8.2)
            dr.ellipse((x - 0.8 * s, y - 0.75 * s, x + 0.8 * s, y + 0.75 * s), fill=C('HullCream'), outline=C('Regolith'))
    dr.rectangle((*B(-6, 10), *B(6, 8)), fill=sil or C('ChromeTrim'))
    x, y = B(0, 11.8)
    r = 1.8 * s
    dr.ellipse((x - r, y - r, x + r, y + r), outline=sil or C('ChromeTrim'), width=max(2, int(0.7 * s)))
    # the band (Hi-Vis) and the pencil under it
    dr.rectangle((*B(-6.05, -4.2), *B(6.05, -5.7)), fill=sil or C('HiVisYellow'))
    a = math.radians(25)
    p0 = (2.0 - 4.5 * math.sin(a), -5 - 4.5 * math.cos(a))
    p1 = (2.0 + 4.5 * math.sin(a), -5 + 4.5 * math.cos(a))
    p1 = (p1[0] + 5.5, p1[1] - 2.0)
    dr.line((*B(*p0), *B(p1[0] - 0.8, p1[1] + 0.3)), fill=sil or C('WalnutVeneer'), width=int(1.2 * s))
    dr.line((*B(p1[0] - 0.8, p1[1] + 0.3), *B(*p1)), fill=sil or INK, width=int(1.0 * s))


def panel_E(ox, oy):
    s = 6.0 * Q
    bx, by = ox * Q, oy * Q          # board bottom-left in px; board 40 W x 60 H; reader's left = board +Y? draw as sketch 8

    def P(y, z):                     # board local: +Y (port, the door side) is the reader's left, as stage 8
        return bx + (20 - y) * s, by - z * s
    d.rounded_rectangle((*P(20, 60), *P(-20, 0)), 3 * s, fill=C('PanelSlate'), outline=C('ChromeTrim'), width=Q * 2)
    d.text(P(0, 54), 'PURSER', font=font(RIGHT, cap(4, s)), fill=C('HullCream'), anchor='mm')
    # punch halo + punch (simple plier outline) on hook A (+10)
    hx, hz = P(10, 48)
    d.rounded_rectangle((hx - 3.2 * s, hz, hx + 3.2 * s, hz + 23 * s), 2 * s, fill=C('HullCream'))
    d.rounded_rectangle((hx - 2 * s, hz + 1.2 * s, hx + 2 * s, hz + 21.8 * s), 1.4 * s, fill=C('ChromeTrim'))
    d.rectangle((hx - 2.2 * s, hz + 15 * s, hx + 2.2 * s, hz + 21 * s), fill=C('HiVisYellow'))
    # the book's halo and the book on hook B (-10)
    halo = Image.new('RGBA', sheet.size, (0, 0, 0, 0))
    hd = ImageDraw.Draw(halo)
    cxb, czb = P(-10, 35)
    for g in (1.2,):
        sg = s * (1 + g / 10)
        book(hd, cxb, czb, sg, outline_only=C('HullCream'))
    sheet.alpha_composite(halo)
    book(d, cxb, czb, s)
    for hy, hz2 in ((10, 48), (-10, 48), (0, 22)):
        x, y = P(hy, hz2)
        d.ellipse((x - 1.5 * s, y - 1.5 * s, x + 1.5 * s, y + 1.5 * s), fill=C('ChromeTrim'), outline=INK)
    # the TICKET CHECK card and its cord
    d.line((*P(-10, 19), *P(0, 22), *P(10, 19)), fill=C('ChromeTrim'), width=Q * 2)
    d.rectangle((*P(10, 19), *P(-10, 4)), fill=C('Starlight'), outline=INK)
    d.text(P(0, 15.5), 'TICKET CHECK', font=font(RIGHT, cap(2.2, s)), fill=INK, anchor='mm')
    # the book alone, larger, and its side
    s2 = 12.0 * Q
    bcx, bcy = (ox + 335) * Q, (oy - 200) * Q
    book(d, bcx, bcy, s2)
    sx = bcx + 13 * s2
    d.rectangle((sx, bcy - 10 * s2, sx + 0.4 * s2, bcy + 10 * s2), fill=C('CabinTeal'))
    d.rectangle((sx + 0.4 * s2, bcy - 7.5 * s2, sx + 2.6 * s2, bcy + 9.2 * s2), fill=C('HullCream'), outline=C('Regolith'))
    d.rectangle((sx - 0.1 * s2, bcy - 10 * s2, sx + 3.4 * s2, bcy - 8 * s2), fill=C('ChromeTrim'))
    d.rectangle((sx - 0.1 * s2, bcy + 4.2 * s2, sx + 2.7 * s2, bcy + 5.7 * s2), fill=C('HiVisYellow'))
    title(ox, oy - 60 * 6 - 34, 'E  Ticket book on hook B (halo), and alone')
    note(ox + 262, oy - 66, 'SM_Tool_TicketBook 12 x 20 x 3.2, 0.4 kg', 12)


# ------------------------------------------------------------------ F: thinking bubbles and the wad; G: silhouettes
def thought(dr, cx, cy, r, dots):
    for a in range(0, 360, 60):
        x = cx + r * 0.78 * math.cos(math.radians(a + 15))
        y = cy + r * 0.78 * math.sin(math.radians(a + 15))
        dr.ellipse((x - r * 0.38, y - r * 0.38, x + r * 0.38, y + r * 0.38), fill=INK)
    dr.ellipse((cx - r * 0.93, cy - r * 0.93, cx + r * 0.93, cy + r * 0.93), fill=INK)
    for a in range(0, 360, 60):
        x = cx + r * 0.78 * math.cos(math.radians(a + 15))
        y = cy + r * 0.78 * math.sin(math.radians(a + 15))
        dr.ellipse((x - r * 0.32, y - r * 0.32, x + r * 0.32, y + r * 0.32), fill=C('HullCream'))
    dr.ellipse((cx - r * 0.87, cy - r * 0.87, cx + r * 0.87, cy + r * 0.87), fill=C('HullCream'))
    for k, rr in ((1.25, 0.16), (1.55, 0.1)):
        x, y = cx - r * k * 0.75, cy + r * k * 0.8
        dr.ellipse((x - r * rr, y - r * rr, x + r * rr, y + r * rr), fill=C('HullCream'), outline=INK, width=max(2, int(r * 0.05)))
    for i in range(dots):
        x = cx + (i - 1) * r * 0.42
        dr.ellipse((x - r * 0.12, cy - r * 0.12, x + r * 0.12, cy + r * 0.12), fill=INK)


def wad(dr, cx, cy, s, sil=None):
    dr.rounded_rectangle((cx - 6 * s, cy - 3 * s, cx + 6 * s, cy + 3 * s), 2.6 * s, fill=sil or C('StationPanel'),
                         outline=None if sil else INK, width=Q)
    if not sil:
        for k in range(3):
            dr.line((cx - 5 * s, cy - 1.8 * s + k * 1.4 * s, cx - 2.4 * s, cy - 1.8 * s + k * 1.4 * s), fill=INK, width=Q)
        dr.ellipse((cx + 2.2 * s, cy - 1.8 * s, cx + 5.0 * s, cy + 1.8 * s), outline=INK, width=Q)
    dr.rectangle((cx - 1.6 * s, cy - 3.1 * s, cx + 1.0 * s, cy + 3.1 * s), fill=sil or C('ShuttleOrange'))


# ------------------------------------------------------------------ compose
panel_A(30, 64)                                                   # A: about 476 x 561
title(560, 30, 'B  The lever panel, front (guard shut)')
bimg = Image.new('RGBA', (int(84 * 6 * Q), int(70 * 6 * Q)), (0, 0, 0, 0))
panel(bimg, 42 * 6 * Q, 35 * 6 * Q, 6 * Q, 'Sealed', 1.0)
sheet.alpha_composite(bimg, (560 * Q, 64 * Q))
note(560, 494, 'u right = toward the door. Ink gate in a hazard frame; red guard with a', 12)
note(560, 512, 'cream "!" triangle; the Hi-Vis D-handle is under the guard.', 12)
panel_C(1110, 64)
# D: tiles and gauges
title(1110, 640, 'D  INTERLOCK tile (1.5x) and the air gauge')
for i, st in enumerate(('Sealed', 'Open', 'Off')):
    tile(d, (1110 + 80) * Q, (712 + i * 72) * Q, 7 * Q, st)
    note(1110 + 160, 704 + i * 72, {'Sealed': 'steady: door sealed', 'Open': 'steady: door open',
                                    'Off': 'blink off (1 Hz, only while the lever is held)'}[st], 12)
for i, (v, lbl) in enumerate(((0.0, 'just fired'), (0.5, '30 s'), (1.0, 'FULL: ready'))):
    gauge(d, (1170 + i * 210) * Q, 990 * Q, 6 * Q, v)
    note(1140 + i * 210, 1062, lbl, 12)
panel_E(560, 1270)
# F
title(30, 680, 'F  T_Pax_Thinking_1..3 (one more dot a second) and SM_Stowaway_CashWad')
for i in range(3):
    thought(d, (90 + i * 130) * Q, 760 * Q, 46 * Q, i + 1)
wad(d, 470 * Q, 760 * Q, 10 * Q)
# G
title(30, 860, 'G  Silhouettes, solid Ink, 6 px/cm')
gy = 1000
book(d, 90 * Q, gy * Q, 6 * Q, outline_only=INK)
note(60, gy + 80, 'ticket book', 12)
# the punch: plier shape
px, py = 200, gy
d.ellipse(((px - 6) * Q, (py - 50) * Q, (px + 6) * Q, (py - 38) * Q), fill=INK)
d.polygon([((px - 8) * Q, (py - 44) * Q), ((px - 14) * Q, (py - 64) * Q), ((px + 2) * Q, (py - 66) * Q),
           ((px + 6) * Q, (py - 44) * Q)], fill=INK)
d.polygon([((px - 4) * Q, (py - 40) * Q), ((px - 18) * Q, (py + 44) * Q), ((px - 10) * Q, (py + 46) * Q),
           ((px + 2) * Q, (py - 40) * Q)], fill=INK)
d.polygon([((px + 2) * Q, (py - 40) * Q), ((px + 14) * Q, (py + 46) * Q), ((px + 22) * Q, (py + 44) * Q),
           ((px + 6) * Q, (py - 42) * Q)], fill=INK)
note(px - 20, gy + 80, 'punch', 12)
d.rectangle((290 * Q, (gy - 27) * Q, 410 * Q, (gy + 27) * Q), fill=INK)
note(320, gy + 80, 'pass', 12)
wad(d, 480 * Q, gy * Q, 6 * Q, sil=INK)
note(460, gy + 80, 'wad', 12)
note(30, 1120, 'Book: slab + ring + pencil notch. Punch: pliers.', 12)
note(30, 1138, 'Pass: thin card. Wad: a small fat lozenge. No two share an outline.', 12)
note(30, 1290, 'art-director, 19 Dec 2026. Palette cells only; grey copy: Stage9_Lever_Sketch_Gray.png', 12)

out = sheet.resize((W, H), Image.LANCZOS)
path = os.path.join(HERE, 'Stage9_Lever_Sketch.png')
out.convert('RGB').save(path)
out.convert('L').save(os.path.join(HERE, 'Stage9_Lever_Sketch_Gray.png'))
print('wrote', path)
