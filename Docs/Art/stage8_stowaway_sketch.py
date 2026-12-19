"""Stage 8 sketch (art-director, 18 Dec 2026): Docs/Art/Brief_Stage8_Stowaway.md.

The boarding pass close-up card (before and after the punch, at its 1080p size), the verified tick on two mood faces,
the purser's hook board front view, and a silhouette line-up (passenger vs stowaway, the suitcase with legs vs a
real suitcase, the ticket punch). Plain Pillow.
  python Docs/Art/stage8_stowaway_sketch.py
Writes Docs/Art/Stage8_Stowaway_Sketch.png and Stage8_Stowaway_Sketch_Gray.png.
"""
import csv
import math
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
FONTS = os.path.join(ROOT, 'Art', 'UI', 'Fonts')
with open(os.path.join(ROOT, 'Art', 'FirstPlayable', 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name, a=255):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)


def font(name, px):
    return ImageFont.truetype(os.path.join(FONTS, name), px)


RIGHT, COUR, KALAM = 'Righteous-Regular.ttf', 'CourierPrime-Bold.ttf', 'Kalam-Bold.ttf'


# ------------------------------------------------------------------ the pass card (sizes in px at 1080p; drawn at 2x)
K = 2
CW, CH = 480, 200          # card
PERF = 350                 # perforation x: body left, stub right
HOLE = (415, 146)          # punch target centre
FIELDS = {'name': 'MRS. DOROTHY PLOOM', 'to': "GIBBY'S ORBITAL DEPOT", 'seat': '2A'}


def doodle(d, ox, oy, s, hat='Pillbox'):
    """A pencil doodle of a round head with the passenger's hat, in an s x s box (2x px)."""
    w = max(2, round(s * 0.05))
    cx, cy, r = ox + s * 0.5, oy + s * 0.62, s * 0.26
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=C('Ink'), width=w)
    for ex in (-0.09, 0.09):                                       # two dot eyes, a little smile
        d.ellipse((cx + ex * s - w, cy - w * 2, cx + ex * s + w, cy), fill=C('Ink'))
    d.arc((cx - s * 0.09, cy - s * 0.02, cx + s * 0.09, cy + s * 0.12), 20, 160, fill=C('Ink'), width=w)
    if hat == 'Pillbox':                                           # the teal pillbox, tipped back, with its bow
        box = [(cx - s * 0.17, cy - r * 0.78), (cx + s * 0.15, cy - r * 0.95), (cx + s * 0.13, cy - r * 1.55),
               (cx - s * 0.19, cy - r * 1.38)]
        d.polygon(box, fill=C('CabinTeal'), outline=C('Ink'))
        d.line(box + [box[0]], fill=C('Ink'), width=w)
        d.ellipse((cx - s * 0.24, cy - r * 1.25, cx - s * 0.15, cy - r * 0.95), fill=C('Starlight'), outline=C('Ink'),
                  width=w)


def pass_card(punched):
    im = Image.new('RGBA', ((CW + 24) * K, (CH + 24) * K), (0, 0, 0, 0))
    # the drop shadow (UI rule: Ink 35 %, soft)
    sh = Image.new('L', im.size, 0)
    ImageDraw.Draw(sh).rounded_rectangle((8 * K, 12 * K, (CW + 8) * K, (CH + 12) * K), 10 * K, fill=90)
    sh = sh.filter(ImageFilter.GaussianBlur(6 * K))
    if punched:   # the hole goes through the shadow too, so the scene shows through it
        hx, hy = HOLE
        ImageDraw.Draw(sh).ellipse(((hx + 4 - 11) * K, (hy + 4 - 11) * K, (hx + 4 + 11) * K, (hy + 4 + 11) * K), fill=0)
    shadow = Image.new('RGBA', im.size, C('Ink', 0))
    shadow.putalpha(sh)
    im = Image.alpha_composite(im, shadow)
    card = Image.new('RGBA', (CW * K, CH * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(card)
    d.rounded_rectangle((0, 0, CW * K - 1, CH * K - 1), 10 * K, fill=C('HullCream'), outline=C('Ink'), width=2 * K)
    # header band across body and stub
    d.rounded_rectangle((2 * K, 2 * K, CW * K - 3 * K, 40 * K), 8 * K, fill=C('CabinTeal'))
    d.rectangle((2 * K, 20 * K, CW * K - 3 * K, 40 * K), fill=C('CabinTeal'))
    d.ellipse((12 * K, 8 * K, 38 * K, 34 * K), fill=C('ShuttleOrange'), outline=C('Starlight'), width=2 * K)  # G badge
    d.text((25 * K, 21 * K), 'G', font=font(RIGHT, 18 * K), fill=C('Starlight'), anchor='mm')
    d.text((46 * K, 21 * K), 'GOPHER SPACELINES', font=font(RIGHT, 20 * K), fill=C('Starlight'), anchor='lm')
    d.text((340 * K, 21 * K), 'BOARDING PASS', font=font(RIGHT, 11 * K), fill=C('Starlight'), anchor='rm')
    d.text((415 * K, 21 * K), 'ADMIT ONE', font=font(RIGHT, 14 * K), fill=C('Starlight'), anchor='mm')
    # the photo box and the doodle
    d.rectangle((16 * K, 52 * K, 96 * K, 132 * K), fill=C('Starlight'), outline=C('Ink'), width=2 * K)
    doodle(d, 20 * K, 56 * K, 72 * K)
    d.text((56 * K, 143 * K), '(likeness)', font=font(KALAM, 12 * K), fill=C('Ink', 150), anchor='mm')
    # fields
    lab, val, sml = font(COUR, 12 * K), font(COUR, 19 * K), font(COUR, 16 * K)
    d.text((110 * K, 52 * K), 'PASSENGER', font=lab, fill=C('CabinTeal'))
    d.text((110 * K, 66 * K), FIELDS['name'], font=val, fill=C('Ink'))
    d.text((110 * K, 98 * K), 'TO', font=lab, fill=C('CabinTeal'))
    d.text((110 * K, 112 * K), FIELDS['to'], font=sml, fill=C('Ink'))
    d.text((16 * K, 168 * K), 'NON-REFUNDABLE . NON-TRANSFERABLE . NON-NEGOTIABLE', font=font(COUR, 10 * K),
           fill=C('Ink', 150))
    # perforation and notches
    for y in range(48, CH - 10, 8):
        d.ellipse(((PERF - 1.5) * K, (y - 1.5) * K, (PERF + 1.5) * K, (y + 1.5) * K), fill=C('Ink', 100))
    # the stub
    d.text((415 * K, 50 * K), 'SEAT', font=lab, fill=C('CabinTeal'), anchor='mt')
    d.text((415 * K, 88 * K), FIELDS['seat'], font=font(RIGHT, 46 * K), fill=C('Ink'), anchor='mm')
    hx, hy = HOLE
    if not punched:
        for a in range(0, 360, 30):                                # a dashed target ring r 13
            d.arc(((hx - 13) * K, (hy - 13) * K, (hx + 13) * K, (hy + 13) * K), a, a + 16, fill=C('Ink', 130), width=2 * K)
    d.text((415 * K, 166 * K), 'PUNCH HERE', font=font(COUR, 10 * K), fill=C('Ink', 150), anchor='mt')
    # cut the notches (and the hole) out of the card's alpha
    m = card.getchannel('A')
    md = ImageDraw.Draw(m)
    for ny in (0, CH):
        md.ellipse(((PERF - 9) * K, (ny - 9) * K, (PERF + 9) * K, (ny + 9) * K), fill=0)
    if punched:
        d.ellipse(((hx - 13) * K, (hy - 13) * K, (hx + 13) * K, (hy + 13) * K), fill=C('Ink', 115))
        m = card.getchannel('A')
        md = ImageDraw.Draw(m)
        for ny in (0, CH):
            md.ellipse(((PERF - 9) * K, (ny - 9) * K, (PERF + 9) * K, (ny + 9) * K), fill=0)
        md.ellipse(((hx - 11) * K, (hy - 11) * K, (hx + 11) * K, (hy + 11) * K), fill=0)
    card.putalpha(m)
    im.alpha_composite(card, (4 * K, 4 * K))
    return im.resize((im.width // K, im.height // K), Image.LANCZOS)


# ------------------------------------------------------------------ stickers (the mood-icon recipe, at 1024 then 256)
def sticker_face(fill):
    im = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse((52, 52, 972, 972), fill=C('Starlight'))
    d.ellipse((84, 84, 940, 940), fill=C('Ink'))
    d.ellipse((148, 148, 876, 876), fill=C(fill))
    for ex in (380, 644):
        d.ellipse((ex - 45, 380, ex + 45, 510), fill=C('Ink'))
    d.line((402, 660, 622, 660), fill=C('Ink'), width=64)
    return im.resize((256, 256), Image.LANCZOS)


def sticker_tick():
    """T_Pax_Verified: a fat check-shaped sticker, Go Green, Ink outline, Starlight rim (no circle: circles are faces)."""
    pts = [(170, 560), (420, 800), (860, 250)]
    im = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for w, col in ((150 + 2 * 64 + 2 * 32, 'Starlight'), (150 + 2 * 64, 'Ink'), (150, 'GoGreen')):
        d.line(pts, fill=C(col), width=w, joint='curve')
        for p in (pts[0], pts[-1]):
            d.ellipse((p[0] - w / 2, p[1] - w / 2, p[0] + w / 2, p[1] + w / 2), fill=C(col))
    return im.resize((256, 256), Image.LANCZOS)


# ------------------------------------------------------------------ sheet
SW, SH = 1700, 1180
sheet = Image.new('RGBA', (SW, SH), C('StationPanel'))
sd = ImageDraw.Draw(sheet)
H1 = font(RIGHT, 26)
T = font(COUR, 15)
sd.text((24, 14), 'STAGE 8: TICKET CHECK AND ONE STOWAWAY  (art-director sketch, 18 Dec 2026)', font=H1, fill=C('Ink'))

# A. the pass card at its 1080p size, on the cabin and on dark
sd.text((24, 64), 'A. Pass close-up, 480 x 200 px at 1080p: before the punch / 0.35 s later (hole + chad)', font=T, fill=C('Ink'))
for i, (bg, punched) in enumerate((('HullCream', False), ('HullCream', True), ('PanelSlate', False), ('PanelSlate', True))):
    x, y = 24 + (i % 2) * 540, 90 + (i // 2) * 250
    sd.rectangle((x, y, x + 520, y + 236), fill=C(bg))
    sheet.alpha_composite(pass_card(punched), (x + 8, y + 6))
    if punched:   # the chad, falling
        cx, cy = x + 8 + 4 + HOLE[0] + 30, y + 6 + 4 + HOLE[1] + 58
        sd.ellipse((cx - 9, cy - 9, cx + 9, cy + 9), fill=C('HullCream'), outline=C('Ink', 160), width=1)

# B. the verified tick beside two mood faces
bx, by = 1110, 64
sd.text((bx, by), 'B. Verified tick: own billboard, lower left', font=T, fill=C('Ink'))
for j, (fill, bg) in enumerate((('HullCream', 'PanelSlate'), ('GoGreen', 'HullCream'), ('HullCream', 'DeepSpaceGlass'))):
    x, y = bx + j * 190, by + 30
    sd.rectangle((x, y, x + 176, y + 200), fill=C(bg))
    face = sticker_face(fill).resize((110, 110), Image.LANCZOS)
    tick = sticker_tick().resize((50, 50), Image.LANCZOS)
    fx, fy = x + 55, y + 30
    sheet.alpha_composite(face, (fx, fy))
    # face centre (fx+55, fy+55); tick centre at -0.22 m right, -0.10 m up of a 0.35 m face -> scale 110/0.35
    s = 110 / 0.35
    tx, ty = fx + 55 - 0.22 * s, fy + 55 + 0.10 * s
    sheet.alpha_composite(tick, (round(tx - 25), round(ty - 25)))
sd.text((bx, by + 240), 'face 0.35 m, tick 0.16 m; tick centre 0.22 m to the', font=T, fill=C('Ink'))
sd.text((bx, by + 258), "reader's left, 0.10 m below the face centre", font=T, fill=C('Ink'))

# C. the hook board, front view, 6 px per cm (40 W x 60 H)
P = 6
cx0, cy0 = 1110, 380
sd.text((cx0, cy0 - 26), "C. SM_Cabin_PurserHooks, from the aisle (door left, WC right)", font=T, fill=C('Ink'))
sd.rectangle((cx0 - 60, cy0, cx0 - 4, cy0 + 60 * P), fill=C('HullCream'))           # bulkhead
sd.text((cx0 - 56, cy0 + 4), 'DOOR', font=font(COUR, 12), fill=C('Ink'))
bx0 = cx0
sd.rounded_rectangle((bx0, cy0, bx0 + 40 * P, cy0 + 60 * P), 2 * P, fill=C('PanelSlate'), outline=C('ChromeTrim'), width=P)
sd.text((bx0 + 20 * P, cy0 + 5 * P), 'PURSER', font=font(RIGHT, 4 * P), fill=C('HullCream'), anchor='mm')


def punch_shape(d, x, y, s, fill, halo=None):
    """The ticket punch hanging from the loop on its left handle at (x, y), s px per cm, jaws down: two handles in an
    open V (a 2 cm gap at the ends), the pivot, a C-jaw with the ticket throat opening to the right, the round chad cup
    under the lower jaw."""
    def shape(col, g):
        g *= s
        lw = 1.6 * s + 2 * g
        d.ellipse((x - 4.6 * s - g, y - 1.4 * s - g, x - 2.0 * s + g, y + 1.2 * s + g), outline=col, width=max(2, round(0.5 * s + g)))
        d.line([(x - 3.3 * s, y + 1.0 * s), (x - 0.6 * s, y + 13 * s)], fill=col, width=round(lw))
        d.line([(x + 1.9 * s, y + 1.5 * s), (x + 0.6 * s, y + 13 * s)], fill=col, width=round(lw))
        d.ellipse((x - 1.6 * s - g, y + 12 * s - g, x + 1.6 * s + g, y + 15.2 * s + g), fill=col)           # pivot boss
        d.rectangle((x - 1.4 * s - g, y + 14 * s - g, x + 0.2 * s + g, y + 22 * s + g), fill=col)            # jaw spine
        d.rectangle((x - 1.4 * s - g, y + 14 * s - g, x + 4.2 * s + g, y + 15.8 * s + g), fill=col)           # upper jaw + die
        d.rectangle((x - 1.4 * s - g, y + 17.0 * s - g, x + 4.2 * s + g, y + 18.8 * s + g), fill=col)         # lower jaw
        d.ellipse((x + 1.0 * s - g, y + 17.8 * s - g, x + 5.4 * s + g, y + 22.2 * s + g), fill=col)           # chad cup
    if halo:
        shape(C(halo), 1.2)
    shape(C('ChromeTrim'), 0)
    if fill == 'ChromeTrim':
        d.line([(x - 2.9 * s, y + 3.0 * s), (x - 1.1 * s, y + 10.5 * s)], fill=C('HiVisYellow'), width=round(1.5 * s))
        d.line([(x + 1.7 * s, y + 3.0 * s), (x + 0.9 * s, y + 10.5 * s)], fill=C('HiVisYellow'), width=round(1.5 * s))
        d.ellipse((x + 1.6 * s, y + 18.4 * s, x + 4.8 * s, y + 21.6 * s), fill=C('ShuttleOrange'))


hd = ImageDraw.Draw(sheet)
for hx in (-10, 10):                                     # hooks A and B at 12 cm from the top
    X = bx0 + (20 + hx) * P
    hd.rounded_rectangle((X - P, cy0 + 11 * P, X + P, cy0 + 14 * P), P // 2, fill=C('ChromeTrim'))
punch_shape(hd, bx0 + 13 * P, cy0 + 13 * P, P, 'ChromeTrim', halo='HullCream')
# hook B: the ON ORDER card (stage 9 brings the book and its halo)
X = bx0 + 30 * P
hd.line((X, cy0 + 13 * P, X - 4 * P, cy0 + 17 * P), fill=C('ChromeTrim'), width=2)
hd.line((X, cy0 + 13 * P, X + 4 * P, cy0 + 17 * P), fill=C('ChromeTrim'), width=2)
hd.rectangle((X - 6 * P, cy0 + 17 * P, X + 6 * P, cy0 + 25 * P), fill=C('Starlight'), outline=C('Ink'))
hd.text((X, cy0 + 19.5 * P), 'TICKET BOOK', font=font(COUR, 2 * P - 2), fill=C('Ink'), anchor='mm')
hd.text((X, cy0 + 22.5 * P), 'ON ORDER', font=font(RIGHT, 2 * P), fill=C('Ink'), anchor='mm')
# hook C: the TICKET CHECK card
X = bx0 + 20 * P
hd.rounded_rectangle((X - P, cy0 + 37 * P, X + P, cy0 + 40 * P), P // 2, fill=C('ChromeTrim'))
hd.rectangle((X - 9 * P, cy0 + 41 * P, X + 9 * P, cy0 + 56 * P), fill=C('Starlight'), outline=C('Ink'))
for k, (t, fz, ft) in enumerate((('TICKET CHECK', 2.2, RIGHT), ('1. PUNCH EVERY TICKET', 1.5, COUR), ('2. SMILE', 1.5, COUR),
                                 ('3. COUNT THE HEADS', 1.5, COUR), ('(HEADS MAY VARY)', 1.3, KALAM))):
    hd.text((X, cy0 + (43.2 + k * 2.8) * P), t, font=font(ft, round(fz * P)), fill=C('Ink'), anchor='mm')
sd.rectangle((bx0 + 40 * P + 4, cy0, bx0 + 40 * P + 60, cy0 + 60 * P), fill=C('HullCream'))
sd.text((bx0 + 40 * P + 8, cy0 + 4), 'WC', font=font(COUR, 12), fill=C('Ink'))

# D. silhouettes (solid Ink): passenger vs stowaway, suitcase on legs vs a suitcase, the punch
dy0 = 610
sd.text((24, dy0), 'D. Silhouette test (solid Ink, same scale 2 px/cm except the punch)', font=T, fill=C('Ink'))
sil = Image.new('RGBA', (1060, 540), C('HullCream'))
s = ImageDraw.Draw(sil)
INK = C('Ink')
GROUND = 500


def person(x, stowaway=False):
    p = 2.0
    # legs, body, arms, head
    s.rectangle((x - 16 * p, GROUND - 90 * p, x - 4 * p, GROUND), fill=INK)
    s.rectangle((x + 4 * p, GROUND - 90 * p, x + 16 * p, GROUND), fill=INK)
    s.rounded_rectangle((x - 22 * p, GROUND - 150 * p, x + 22 * p, GROUND - 85 * p), 8 * p, fill=INK)
    s.rounded_rectangle((x - 30 * p, GROUND - 148 * p, x - 20 * p, GROUND - 92 * p), 4 * p, fill=INK)
    s.rounded_rectangle((x + 20 * p, GROUND - 148 * p, x + 30 * p, GROUND - 92 * p), 4 * p, fill=INK)
    s.rectangle((x - 5 * p, GROUND - 158 * p, x + 5 * p, GROUND - 148 * p), fill=INK)
    s.ellipse((x - 12 * p, GROUND - 184 * p, x + 12 * p, GROUND - 156 * p), fill=INK)
    if not stowaway:   # P-02's fedora: brim r 19 x 0.9, crown 13 tall
        s.ellipse((x - 19 * p, GROUND - 182 * p, x + 19 * p, GROUND - 176 * p), fill=INK)
        s.polygon([(x - 10 * p, GROUND - 180 * p), (x - 9 * p, GROUND - 193 * p), (x + 9 * p, GROUND - 191 * p),
                   (x + 10 * p, GROUND - 180 * p)], fill=INK)
    else:
        # trench: broad shoulders with epaulettes, a near-straight skirt to below the knee (r 22 -> 25) with a front
        # vent, the collar turned up past the ears, the snap-brim pulled down to the shades
        s.rectangle((x - 27 * p, GROUND - 150 * p, x + 27 * p, GROUND - 142 * p), fill=INK)
        s.polygon([(x - 22 * p, GROUND - 95 * p), (x + 22 * p, GROUND - 95 * p), (x + 25 * p, GROUND - 40 * p),
                   (x + 2 * p, GROUND - 40 * p), (x, GROUND - 52 * p), (x - 2 * p, GROUND - 40 * p),
                   (x - 25 * p, GROUND - 40 * p)], fill=INK)
        s.polygon([(x - 11 * p, GROUND - 150 * p), (x - 15 * p, GROUND - 172 * p), (x - 6 * p, GROUND - 164 * p),
                   (x + 6 * p, GROUND - 164 * p), (x + 15 * p, GROUND - 172 * p), (x + 11 * p, GROUND - 150 * p)], fill=INK)
        s.polygon([(x - 21 * p, GROUND - 174 * p), (x - 12 * p, GROUND - 180 * p), (x + 12 * p, GROUND - 180 * p),
                   (x + 21 * p, GROUND - 172 * p), (x + 21 * p, GROUND - 169 * p), (x - 21 * p, GROUND - 171 * p)], fill=INK)
        s.polygon([(x - 10 * p, GROUND - 178 * p), (x - 9 * p, GROUND - 192 * p), (x + 9 * p, GROUND - 190 * p),
                   (x + 10 * p, GROUND - 178 * p)], fill=INK)


person(110)
person(300, stowaway=True)
# a real suitcase (0.70 x 0.45 x 0.25) standing on end, and the suitcase with legs (0.55 W x 0.32 D x 0.80 H on 0.22 legs)
p = 2.0
s.rounded_rectangle((470 - 22.5 * p, GROUND - 70 * p, 470 + 22.5 * p, GROUND), 3 * p, fill=INK)
s.rounded_rectangle((470 - 6 * p, GROUND - 76 * p, 470 + 6 * p, GROUND - 70 * p), p, fill=INK)
x = 640
s.rounded_rectangle((x - 27.5 * p, GROUND - 102 * p, x + 27.5 * p, GROUND - 22 * p), 3 * p, fill=INK)
s.rounded_rectangle((x - 9 * p, GROUND - 110 * p, x + 9 * p, GROUND - 102 * p), p, fill=INK)
for lx in (-11, 7):
    s.rectangle((x + lx * p, GROUND - 23 * p, x + (lx + 6) * p, GROUND - 4 * p), fill=INK)
    s.rounded_rectangle((x + lx * p, GROUND - 6 * p, x + (lx + 13) * p, GROUND), 2 * p, fill=INK)
s.line((x + 9 * p, GROUND - 106 * p, x + 20 * p, GROUND - 96 * p), fill=INK, width=3)   # the MINE tag on its cord
s.rectangle((x + 15 * p, GROUND - 96 * p, x + 32 * p, GROUND - 88 * p), fill=INK)
punch_shape(s, 905, 262, 9, 'Ink')
s2 = Image.new('RGBA', sil.size, (0, 0, 0, 0))
ImageDraw.Draw(s2).rectangle((870, 230, 960, 470), fill=(0, 0, 0, 0))
for lbl, lx in (('P-02 (fedora)', 110), ('stowaway', 300), ('suitcase', 470), ('suitcase w/ legs', 640),
                ('punch (9 px/cm)', 900)):
    ImageDraw.Draw(sil).text((lx, GROUND + 14), lbl, font=T, fill=C('Ink'), anchor='mt')
# recolour the punch to solid Ink for the test
spx = sil.load()
for yy in range(230, 480):
    for xx in range(850, 980):
        if spx[xx, yy][:3] != C('HullCream')[:3]:
            spx[xx, yy] = INK
sheet.alpha_composite(sil, (24, dy0 + 26))

out = os.path.join(HERE, 'Stage8_Stowaway_Sketch.png')
sheet.convert('RGB').save(out)
sheet.convert('L').save(os.path.join(HERE, 'Stage8_Stowaway_Sketch_Gray.png'))
pass_card(False).save(os.path.join(HERE, 'Stage8_PassCard_Ref.png'))
print('wrote', out)
