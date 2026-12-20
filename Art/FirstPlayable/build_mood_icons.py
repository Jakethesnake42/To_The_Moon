"""Builds the passenger mood faces and want bubbles for To the Moon (milestone 4, stage 12).

Brief: Docs/Art/PassengerMoods_Brief.md ("1-2. Icons"). Plain system Python with Pillow, no Blender:
  python Art/FirstPlayable/build_mood_icons.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_Mood_{Happy,Fine,Uneasy,Upset,Furious}.png   RGBA 256, straight alpha, transparent background
  Textures/Icons/T_Want_{Drink,Calm,Stretch,CheckCrate}.png     (CheckCrate: mixed runs 14c, Brief_Stage14c_Freight.md)
  Renders/08_PassengerMoods_Icons.png (+ _Gray.png)             preview sheet: 256 px, 32 px shown 4x, 64 px and 32 px,
                                                                on a Hull Cream strip and a Deep Space strip

Every icon is drawn at 1024 x 1024 and resized to 256 with LANCZOS. Colours come from Textures/Palette.csv by swatch
name (never a typed hex). Sticker style: 32 px Starlight rim, 64 px Ink outline, flat fill, Ink features with a 64 px
stroke and round caps / joins (16 px at 256). The symbols that sit over the rim (sweat drop, cloud, bolt, diamond) get
the same rim and outline, so they read on the cream hull and on dark space.
"""
import csv
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
os.makedirs(ICON_DIR, exist_ok=True)
os.makedirs(os.path.join(OUT, 'Renders'), exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


S = 1024                    # working size
FINAL = 256
STROKE = 64                 # feature stroke and outline width (16 px at 256)
RIM = 32                    # Starlight rim outside the Ink outline
CX = CY = S // 2


# ---------------------------------------------------------------- drawing helpers (all in 1024 px space, y down)
def disc(d, cx, cy, r, fill):
    if r > 0:
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)


def stroke(d, pts, col, w=STROKE, closed=False):
    """Polyline with round caps and round joins (a disc on every vertex)."""
    pts = [tuple(p) for p in pts]
    if closed:
        pts = pts + [pts[0]]
    for a, b in zip(pts, pts[1:]):
        d.line([a, b], fill=col, width=int(w))
    for p in pts:
        disc(d, p[0], p[1], w / 2, col)


def arc_pts(cx, cy, rx, ry, a0, a1, n=24):
    """Points on an ellipse arc, angles in degrees (0 = +x, 90 = down because y points down)."""
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * k / n)),
             cy + ry * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]


class Sticker:
    """A die-cut sticker shape: a union of circles plus at most one polygon (each polygon drawn on its own).
    Drawn as three layers: Starlight rim (shape grown by outline/2 + rim), Ink (grown by outline/2), then the fill
    (shape shrunk by outline/2), so the 64 px Ink outline is centred on the shape's edge."""

    def __init__(self, fill, circles=(), poly=None):
        self.fill, self.circles, self.poly = fill, list(circles), poly

    def layer(self, d, grow, col):
        for cx, cy, r in self.circles:
            disc(d, cx, cy, r + grow, col)
        if self.poly:
            if grow > 0:
                d.polygon(self.poly, fill=col)
                stroke(d, self.poly, col, 2 * grow, closed=True)
            else:
                d.polygon(self.poly, fill=col)

    def draw(self, d):
        self.layer(d, STROKE / 2 + RIM, C('Starlight'))
        self.layer(d, STROKE / 2, C('Ink'))
        self.layer(d, -STROKE / 2, self.fill)
        if self.poly:           # a polygon can't be shrunk by drawing: paint the inner half of the outline over it
            stroke(d, self.poly, C('Ink'), STROKE, closed=True)


def face_base(d, fill):
    """920 px circle: 32 Starlight rim, 64 Ink outline, then the fill (52 px clear alpha all round)."""
    disc(d, CX, CY, 460, C('Starlight'))
    disc(d, CX, CY, 460 - RIM, C('Ink'))
    disc(d, CX, CY, 460 - RIM - STROKE, C(fill))


EYE_DX, EYE_Y = 120, 430


def eyes_open(d, dy=0):
    for sx in (-1, 1):
        d.ellipse((CX + sx * EYE_DX - 45, EYE_Y + dy - 65, CX + sx * EYE_DX + 45, EYE_Y + dy + 65), fill=C('Ink'))


# ---------------------------------------------------------------- the five faces
def mood_happy(d):
    face_base(d, 'GoGreen')
    eyes_open(d)
    stroke(d, arc_pts(CX, 585, 100, 110, 0, 180), C('Ink'))           # big U smile, 200 wide x 110 deep
    for sx in (-1, 1):                                                  # cheek dots: the grayscale read
        disc(d, CX + sx * 215, 600, 40, C('Starlight'))


def mood_fine(d):
    face_base(d, 'HullCream')
    eyes_open(d)
    stroke(d, [(CX - 110, 640), (CX + 110, 640)], C('Ink'))            # flat mouth, 220 wide


def mood_uneasy(d):
    face_base(d, 'HiVisYellow')
    for sx in (-1, 1):                                                  # eyes looking sideways: whites, shifted pupils
        ex = CX + sx * EYE_DX - 25
        d.ellipse((ex - 72, EYE_Y - 88, ex + 72, EYE_Y + 88), fill=C('Ink'))
        d.ellipse((ex - 46, EYE_Y - 62, ex + 46, EYE_Y + 62), fill=C('Starlight'))
        d.ellipse((ex - 72, EYE_Y - 45, ex - 10, EYE_Y + 45), fill=C('Ink'))   # pupils pushed to the left
    wave = [(CX - 120 + 240 * k / 32, 650 - 34 * math.sin(2 * math.pi * k / 32)) for k in range(33)]
    stroke(d, wave, C('Ink'))                                           # wavy mouth: two bumps, 240 wide
    # sweat drop (140 x 220 teardrop) at the upper right, over the rim
    tx, ty, r = 790, 132, 70
    cyc = ty + 220 - r
    phi = math.degrees(math.acos(r / (cyc - ty)))                       # tangent points, measured from straight up
    drop = [(tx, ty)] + arc_pts(tx, cyc, r, r, -90 + phi, 270 - phi, 24)   # tip, then round the bottom of the bulb
    drop = [(x + 0.18 * (cyc - y), y) for x, y in drop]                 # lean the tip a little outward
    Sticker(C('Starlight'), poly=drop).draw(d)


def mood_upset(d):
    face_base(d, 'ShuttleOrange')
    for sx in (-1, 1):                                                  # half-closed: flat top lids
        ex = CX + sx * EYE_DX
        d.ellipse((ex - 45, EYE_Y - 25, ex + 45, EYE_Y + 105), fill=C('Ink'))
        d.rectangle((ex - 60, EYE_Y - 30, ex + 60, EYE_Y + 32), fill=C('ShuttleOrange'))
        stroke(d, [(ex - 62, EYE_Y + 32), (ex + 62, EYE_Y + 32)], C('Ink'))
    stroke(d, arc_pts(CX, 705, 100, 85, 180, 360), C('Ink'))            # down-turned frown
    # storm cloud: three overlapping circles, ~380 wide, over the top left and the rim
    Sticker(C('PanelSlate'), circles=[(232, 280, 88), (335, 230, 112), (436, 280, 85)]).draw(d)


def mood_furious(d):
    face_base(d, 'HazardRed')
    for sx in (-1, 1):
        ex = CX + sx * EYE_DX
        d.ellipse((ex - 45, EYE_Y + 15 - 60, ex + 45, EYE_Y + 15 + 60), fill=C('Ink'))
        stroke(d, [(ex + sx * 80, EYE_Y - 120), (ex - sx * 50, EYE_Y - 55)], C('Ink'))   # angry V brows
    stroke(d, arc_pts(CX, 690, 75, 55, 180, 360), C('Ink'))             # tight frown
    # blunt lightning bolt, 5-point zigzag 200 x 360, at the top right over the rim
    ox, oy = 700, 116
    bolt = [(ox + x, oy + y) for x, y in ((70, 0), (200, 0), (130, 140), (190, 140), (40, 360), (75, 190), (15, 190))]
    Sticker(C('HiVisYellow'), poly=bolt).draw(d)


# ---------------------------------------------------------------- want bubbles
BX, BY, BR = 565, 405, 285          # bubble body: centre and radius of the outline's centre line
# angle (deg, y down), distance, radius. The two top bumps are uneven on purpose: even ones read as ears (review fix 3).
BUMPS = [(-140, 200, 140), (-78, 200, 92), (5, 215, 112), (165, 215, 112)]
DOTS = [(258, 778, 32), (156, 880, 8)]   # trailing dots: centre-line radii, so solid Ink dots of r 64 and r 40
SYM = 0.70                          # Drink symbol scale: drawn in a +/-260 box round the body centre
CLEAR = STROKE                      # Calm and Stretch keep one stroke width clear of the Ink outline (review fix 2)


def P(x, y, k=None):
    """Symbol coordinates (relative to the bubble body centre, scaled by k, default SYM) to pixels."""
    k = SYM if k is None else k
    return (BX + k * x, BY + k * y)


def A(x, y):
    """Symbol coordinates relative to the body centre, unscaled."""
    return (BX + x, BY + y)


def bubble(d):
    """Round 60s thought bubble: body circle with four soft bumps, two trailing dots to the lower left."""
    circ = [(BX, BY, BR)]
    for ang, dist, r in BUMPS:
        circ.append((BX + dist * math.cos(math.radians(ang)), BY + dist * math.sin(math.radians(ang)), r))
    Sticker(C('HullCream'), circles=circ + DOTS).draw(d)


def job_marker(d):
    """Signal Blue diamond, 160 across, at the bubble's top right (drawn last, over the symbol)."""
    dx, dy, h = 822, 200, 80
    Sticker(C('SignalBlue'), poly=[(dx, dy - h), (dx + h, dy), (dx, dy + h), (dx - h, dy)]).draw(d)


def sym_drink(d):
    top, bot, wt, wb = -110, 250, 150, 105                              # tapered paper cup
    d.polygon([P(-wt + 12, top + 50), P(wt - 12, top + 50), P(wt - 28, top + 120), P(-wt + 28, top + 120)],
              fill=C('ShuttleOrange'))                                  # the fizz showing at the top
    stroke(d, [P(-wt, top), P(-wb, bot), P(wb, bot), P(wt, top)], C('Ink'))
    stroke(d, [P(-wt - 25, top), P(wt + 25, top)], C('Ink'), STROKE + 12)   # rolled rim
    for x, y, r in ((-60, -205, 26), (30, -260, 32), (105, -200, 22)):
        disc(d, *P(x, y), r, C('Ink'))                                  # three small round bubbles


def sym_calm(d):
    k = 7.0                                                             # round heart, ~225 wide (stroke centre)
    heart = [A(k * 16 * math.sin(t) ** 3,
               -k * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) - 15)
             for t in [2 * math.pi * i / 48 for i in range(48)]]
    stroke(d, heart, C('Ink'), closed=True)
    for sx in (-1, 1):                  # two short tremble strokes each side, along the heart's lower flanks
        for y, x in ((10, 159), (70, 118)):
            stroke(d, [A(sx * x, y - 20), A(sx * (x + 8), y), A(sx * x, y + 20)], C('Ink'), 36)


def sym_stretch(d):
    """Arms-up stick figure, ~350 tall from head top to feet, centred in the body (review fix 2: no motion arcs,
    they would sit on the outline)."""
    disc(d, *A(0, -112), 70, C('Ink'))                                  # round head, r 70
    stroke(d, [A(0, -40), A(0, 52)], C('Ink'))                          # body
    stroke(d, [A(-58, 138), A(0, 52), A(58, 138)], C('Ink'))            # legs
    stroke(d, [A(-122, -84), A(0, 0), A(122, -84)], C('Ink'))           # arms up in a Y


def sym_checkcrate(d):
    """Mixed runs 14c (Brief_Stage14c_Freight.md, Review 1 fix A): the game's own cargo box, the Standard crate icon's
    isometric box in Ink outline, a Sunset Haze band ruled in Ink across both side faces. No arrow, no text."""
    for poly in ([(-130, -45), (0, 30), (0, 80), (-130, 5)], [(0, 30), (130, -45), (130, 5), (0, 80)]):
        d.polygon([A(x, y) for x, y in poly], fill=C('SunsetHaze'))     # the band, under every stroke
    for a_, b_ in (((-130, -45), (0, 30)), ((-130, 5), (0, 80)), ((0, 30), (130, -45)), ((0, 80), (130, 5))):
        stroke(d, [A(*a_), A(*b_)], C('Ink'), 12)                       # its long edges, so it reads in grey (12: faces stay open)
    stroke(d, [A(0, -150), A(130, -75), A(130, 75), A(0, 150), A(-130, 75), A(-130, -75)], C('Ink'), closed=True)
    for e in ((0, 150), (-130, -75), (130, -75)):
        stroke(d, [A(0, 0), A(*e)], C('Ink'), 32)                       # the inner Y (32: faces stay open)


def want(sym):
    def fn(d):
        bubble(d)
        sym(d)
    fn.__name__ = 'want_' + sym.__name__[4:]
    fn.sym = sym
    return fn


want_drink, want_calm, want_stretch = want(sym_drink), want(sym_calm), want(sym_stretch)
want_checkcrate = want(sym_checkcrate)

ICONS = [('T_Mood_Happy', mood_happy), ('T_Mood_Fine', mood_fine), ('T_Mood_Uneasy', mood_uneasy),
         ('T_Mood_Upset', mood_upset), ('T_Mood_Furious', mood_furious),
         ('T_Want_Drink', want_drink), ('T_Want_Calm', want_calm), ('T_Want_Stretch', want_stretch),
         ('T_Want_CheckCrate', want_checkcrate)]


def build_icon(fn):
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    fn(d)
    if fn.__name__.startswith('want_'):
        job_marker(d)
    # LANCZOS on RGBA in Pillow premultiplies internally, so the edge colour stays clean (straight alpha out)
    return im.resize((FINAL, FINAL), Image.LANCZOS)


def clearance(sym):
    """Smallest gap in px (at 1024) between the symbol's ink and the bubble's Ink outline: for each symbol pixel, the
    distance to the edge of the deepest fill disc it sits in (a lower bound where discs overlap, so never over-reported)."""
    sm = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    sym(ImageDraw.Draw(sm))
    a = sm.getchannel('A')
    discs = [(BX, BY, BR - STROKE / 2)] + [(BX + dist * math.cos(math.radians(ang)), BY + dist * math.sin(math.radians(ang)),
                                             r - STROKE / 2) for ang, dist, r in BUMPS]
    best = 1e9
    for y in range(0, S, 2):
        for x in range(0, S, 2):
            if a.getpixel((x, y)):
                best = min(best, max(r - math.hypot(x - cx, y - cy) for cx, cy, r in discs))
    return int(best)


icons = []
for name, fn in ICONS:
    im = build_icon(fn)
    a = im.getchannel('A')
    bbox = a.getbbox()
    im.save(os.path.join(ICON_DIR, name + '.png'))
    icons.append((name, im))
    extra = f', symbol clear of the outline by >= {clearance(fn.sym)} px at 1024' if hasattr(fn, 'sym') else ''
    print(f'wrote {name}.png 256x256, alpha bbox {bbox} (margins L{bbox[0]} T{bbox[1]} R{FINAL - bbox[2]} B{FINAL - bbox[3]}){extra}')


# ---------------------------------------------------------------- preview sheet (+ luminance-only copy)
PAD, GAP = 32, 24
LABEL_H = 28
COLW = FINAL + GAP
W = PAD * 2 + COLW * len(icons) - GAP
STRIP_H = PAD + LABEL_H + FINAL + GAP + 128 + GAP + 32 + PAD


def font(size):
    try:
        return ImageFont.load_default(size)
    except TypeError:
        return ImageFont.load_default()


def strip(bg, fg):
    st = Image.new('RGBA', (W, STRIP_H), C(bg))
    d = ImageDraw.Draw(st)
    f = font(18)
    for i, (name, im) in enumerate(icons):
        x = PAD + i * COLW
        d.text((x, PAD), name[2:], fill=C(fg), font=f)
        y = PAD + LABEL_H
        st.alpha_composite(im, (x, y))                                  # 256 px
        y += FINAL + GAP
        small = im.resize((32, 32), Image.LANCZOS)
        st.alpha_composite(small.resize((128, 128), Image.NEAREST), (x, y))   # 32 px shown 4x (nearest)
        st.alpha_composite(im.resize((64, 64), Image.LANCZOS), (x + 144, y + 32))   # 64 px at true size (14c)
        st.alpha_composite(small, (x + 224, y + 48))                    # 32 px at true size
        y += 128 + GAP
    d.text((PAD, STRIP_H - PAD - 4), '256 px  /  32 px shown 4x (nearest)  /  64 px actual  /  32 px actual', fill=C(fg), font=font(16))
    return st


sheet = Image.new('RGBA', (W, STRIP_H * 2))
sheet.alpha_composite(strip('HullCream', 'Ink'), (0, 0))
sheet.alpha_composite(strip('DeepSpaceGlass', 'Starlight'), (0, STRIP_H))
sheet = sheet.convert('RGB')
sheet.save(os.path.join(OUT, 'Renders', '08_PassengerMoods_Icons.png'))


def to_lin(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def to_srgb8(l):
    v = 12.92 * l if l <= 0.0031308 else 1.055 * l ** (1 / 2.4) - 0.055
    return max(0, min(255, round(v * 255)))


LIN = [to_lin(float(i)) for i in range(256)]
cache = {}


def gray(px):
    g = cache.get(px)
    if g is None:
        g = cache[px] = to_srgb8(0.2126 * LIN[px[0]] + 0.7152 * LIN[px[1]] + 0.0722 * LIN[px[2]])
    return g


g = Image.new('L', sheet.size)
g.putdata([gray(p) for p in (sheet.get_flattened_data() if hasattr(sheet, 'get_flattened_data') else sheet.getdata())])
g.convert('RGB').save(os.path.join(OUT, 'Renders', '08_PassengerMoods_Icons_Gray.png'))
print('wrote Renders/08_PassengerMoods_Icons.png and _Gray.png', sheet.size)
for n in ('GoGreen', 'HullCream', 'HiVisYellow', 'ShuttleOrange', 'HazardRed', 'Starlight', 'Ink', 'PanelSlate'):
    c = C(n)
    print(f'  {n:14s} luminance {gray(c[:3]) / 255:.2f}')
