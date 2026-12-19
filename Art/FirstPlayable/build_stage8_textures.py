"""Builds the passenger stage 8 UI textures for To the Moon (ticket check and one stowaway).

Brief: Docs/Art/Brief_Stage8_Stowaway.md sections 4a (the close-up pass card) and 4c (the verified tick); layout from
Docs/Art/stage8_stowaway_sketch.py (art-director's sketch, the card's look 1:1). Plain system Python with Pillow:
  python Art/FirstPlayable/build_stage8_textures.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_UI_BoardingPass.png          1008 x 448 RGBA: the card at 2x (960 x 400) with its soft drop shadow,
                                                the card's top left at (8, 8). See CARD MARGIN below.
  Textures/Icons/T_UI_BoardingPass_Punched.png  the same, the dashed ring replaced by a hole r 11 (1x) cut through the
                                                card and its shadow, with a 2 px Ink 45 % rim
  Textures/Icons/T_UI_PassChad.png              48 x 48: a cream disc r 9 at 1x (r 18 here), 1 px Ink 60 % edge (2 px)
  Textures/Icons/T_Pass_Doodle_{Pillbox,Fedora,SunHat,Bowler}.png   160 x 160: pencil doodle of a head in that hat
  Textures/Icons/T_Pax_Verified.png             256 x 256: the Go Green check sticker (mood-icon recipe, no circle)
  Renders/45_Stage8_HUD.png (+ _Gray.png)       preview: the cards, chad, doodles and tick on cream and dark strips

CARD MARGIN. The brief asks for 960 x 400 with the card's top left at 0,0 *and* the drop shadow (offset 4, 6, blur 6
at 1x). The shadow falls outside the card, so the texture carries a 24 px (1x) margin like the sketch's own card:
draw the texture at 504 x 224 px (1080p, x the prompt scale) with its top left at the card's top left minus (4, 4).
The card itself is then exactly 480 x 200 and every live-text position in the brief's layout table holds.
Every colour comes from Textures/Palette.csv by swatch name; fonts from Art/UI/Fonts.
"""
import csv
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
FONTS = os.path.join(ROOT, 'Art', 'UI', 'Fonts')
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
os.makedirs(ICON_DIR, exist_ok=True)
os.makedirs(os.path.join(OUT, 'Renders'), exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name, a=255):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (int(a),)


def font(name, px):
    return ImageFont.truetype(os.path.join(FONTS, name), int(round(px)))


RIGHT, COUR, KALAM = 'Righteous-Regular.ttf', 'CourierPrime-Bold.ttf', 'Kalam-Bold.ttf'

# ------------------------------------------------------------------ the pass card (px at 1080p, drawn at 2x)
K = 2
CW, CH = 480, 200
MARGIN = 4                 # card top left inside the texture (1x); the texture is (CW + 24) x (CH + 24)
TW, TH = CW + 24, CH + 24
PERF = 350
HOLE = (415, 146)
SHADOW_OFF, SHADOW_BLUR, SHADOW_A = (4, 6), 6, 0.35
HOLE_R, RING_R = 11, 13


def card_layer(punched):
    """The card alone (CW x CH at 2x), with its notches (and the hole) cut out of the alpha."""
    card = Image.new('RGBA', (CW * K, CH * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(card)
    d.rounded_rectangle((0, 0, CW * K - 1, CH * K - 1), 10 * K, fill=C('HullCream'), outline=C('Ink'), width=2 * K)
    d.rounded_rectangle((2 * K, 2 * K, CW * K - 3 * K, 40 * K), 8 * K, fill=C('CabinTeal'))
    d.rectangle((2 * K, 20 * K, CW * K - 3 * K, 40 * K), fill=C('CabinTeal'))
    d.ellipse((12 * K, 8 * K, 38 * K, 34 * K), fill=C('ShuttleOrange'), outline=C('Starlight'), width=2 * K)   # G badge r 13
    d.text((25 * K, 21 * K), 'G', font=font(RIGHT, 18 * K), fill=C('Starlight'), anchor='mm')
    d.text((46 * K, 21 * K), 'GOPHER SPACELINES', font=font(RIGHT, 20 * K), fill=C('Starlight'), anchor='lm')
    d.text((340 * K, 21 * K), 'BOARDING PASS', font=font(RIGHT, 11 * K), fill=C('Starlight'), anchor='rm')
    d.text((415 * K, 21 * K), 'ADMIT ONE', font=font(RIGHT, 14 * K), fill=C('Starlight'), anchor='mm')
    # the photo box, empty (the doodle is drawn live from T_Pass_Doodle_*)
    d.rectangle((16 * K, 52 * K, 96 * K, 132 * K), fill=C('Starlight'), outline=C('Ink'), width=2 * K)
    d.text((56 * K, 143 * K), '(likeness)', font=font(KALAM, 12 * K), fill=C('Ink', 153), anchor='mm')
    lab = font(COUR, 12 * K)
    d.text((110 * K, 52 * K), 'PASSENGER', font=lab, fill=C('CabinTeal'))
    d.text((110 * K, 98 * K), 'TO', font=lab, fill=C('CabinTeal'))
    d.text((16 * K, 168 * K), 'NON-REFUNDABLE . NON-TRANSFERABLE . NON-NEGOTIABLE', font=font(COUR, 10 * K),
           fill=C('Ink', 153))
    for y in range(48, 191, 8):                                     # perforation: Ink 40 % dots r 1.5 every 8 px
        d.ellipse(((PERF - 1.5) * K, (y - 1.5) * K, (PERF + 1.5) * K, (y + 1.5) * K), fill=C('Ink', 102))
    d.text((415 * K, 50 * K), 'SEAT', font=lab, fill=C('CabinTeal'), anchor='mt')
    d.text((415 * K, 166 * K), 'PUNCH HERE', font=font(COUR, 10 * K), fill=C('Ink', 153), anchor='mt')
    hx, hy = HOLE
    if not punched:                                                 # the target: a dashed ring r 13, Ink 50 %, 12 dashes
        for a in range(0, 360, 30):
            d.arc(((hx - RING_R) * K, (hy - RING_R) * K, (hx + RING_R) * K, (hy + RING_R) * K), a, a + 16,
                  fill=C('Ink', 128), width=2 * K)
    else:                                                           # the hole's 2 px Ink 45 % rim (outside r 11)
        d.ellipse(((hx - HOLE_R - 2) * K, (hy - HOLE_R - 2) * K, (hx + HOLE_R + 2) * K, (hy + HOLE_R + 2) * K),
                  fill=C('Ink', 115))
    m = card.getchannel('A')
    md = ImageDraw.Draw(m)
    for ny in (0, CH):                                              # two half-round notches r 9 on the perforation
        md.ellipse(((PERF - 9) * K, (ny - 9) * K, (PERF + 9) * K, (ny + 9) * K), fill=0)
    if punched:
        md.ellipse(((hx - HOLE_R) * K, (hy - HOLE_R) * K, (hx + HOLE_R) * K, (hy + HOLE_R) * K), fill=0)
    card.putalpha(m)
    return card


def pass_texture(punched):
    card = card_layer(punched)
    im = Image.new('RGBA', (TW * K, TH * K), C('Ink', 0))
    # the soft shadow: the card's own alpha (notches and hole included), shifted, blurred, Ink at 35 %
    sh = Image.new('L', im.size, 0)
    sh.paste(card.getchannel('A'), ((MARGIN + SHADOW_OFF[0]) * K, (MARGIN + SHADOW_OFF[1]) * K))
    sh = sh.filter(ImageFilter.GaussianBlur(SHADOW_BLUR * K / 2))
    sh = sh.point(lambda v: int(round(v * SHADOW_A)))
    shadow = Image.new('RGBA', im.size, C('Ink', 0))
    shadow.putalpha(sh)
    im = Image.alpha_composite(im, shadow)
    im.alpha_composite(card, (MARGIN * K, MARGIN * K))
    if punched:   # "cut clean through the card and its shadow": the scene shows through the hole
        a = im.getchannel('A')
        hx, hy = HOLE[0] + MARGIN, HOLE[1] + MARGIN
        ImageDraw.Draw(a).ellipse(((hx - HOLE_R) * K, (hy - HOLE_R) * K, (hx + HOLE_R) * K, (hy + HOLE_R) * K), fill=0)
        im.putalpha(a)
    return im


def chad():
    S = 8                                                           # drawn at 8x the 48 px texture
    im = Image.new('RGBA', (48 * S, 48 * S), C('HullCream', 0))
    d = ImageDraw.Draw(im)
    r, e = 18 * S, 2 * S                                            # r 9 at 1x = 18 at 2x; 1 px edge at 1x = 2 here
    c = 24 * S
    d.ellipse((c - r, c - r, c + r, c + r), fill=C('Ink', 153))
    d.ellipse((c - r + e, c - r + e, c + r - e, c + r - e), fill=C('HullCream'))
    return im.resize((48, 48), Image.LANCZOS)


# ------------------------------------------------------------------ doodles (160 x 160, drawn at 4x)
HATS = {'Pillbox': ('CabinTeal', 'Starlight'), 'Fedora': ('WalnutVeneer', 'Ink'), 'SunHat': ('Starlight', 'SunsetHaze'),
        'Bowler': ('Regolith', 'Ink')}


def doodle(hat):
    S = 4
    N = 160 * S
    im = Image.new('RGBA', (N, N), C('Ink', 0))
    d = ImageDraw.Draw(im)
    w = 5 * S                                                       # 5 px pencil line at 160

    def line(pts, closed=False):
        pts = [tuple(p) for p in pts] + ([tuple(pts[0])] if closed else [])
        d.line(pts, fill=C('Ink'), width=w, joint='curve')
        for p in (pts[0], pts[-1]):
            d.ellipse((p[0] - w / 2, p[1] - w / 2, p[0] + w / 2, p[1] + w / 2), fill=C('Ink'))

    def arc(cx, cy, rx, ry, a0, a1, n=24):
        return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * k / n)),
                 cy + ry * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]

    cx, cy, r = 80 * S, 100 * S, 40 * S                             # the round head, low in the box (room for the hat)
    line(arc(cx, cy, r, r * 0.97, 0, 360, 40), closed=True)
    for ex in (-14, 14):                                            # dot eyes
        d.ellipse((cx + ex * S - 4.5 * S, cy - 6 * S - 5 * S, cx + ex * S + 4.5 * S, cy - 6 * S + 5 * S), fill=C('Ink'))
    line(arc(cx, cy + 4 * S, 15 * S, 12 * S, 25, 155, 14))          # the small smile
    fill, trim = HATS[hat]
    top = cy - r * 0.62                                             # the hat's band line on the head

    def hat_poly(pts, col):
        d.polygon([tuple(p) for p in pts], fill=C(col))
        line(pts, closed=True)
    if hat == 'Pillbox':                                            # the sketch's pillbox: tipped back, a bow at the side
        box = [(cx - 30 * S, top + 4 * S), (cx + 28 * S, top - 4 * S), (cx + 25 * S, top - 30 * S), (cx - 33 * S, top - 22 * S)]
        hat_poly(box, fill)
        bx, by = cx - 38 * S, top - 8 * S
        d.ellipse((bx - 9 * S, by - 9 * S, bx + 9 * S, by + 9 * S), fill=C(trim))
        line(arc(bx, by, 9 * S, 9 * S, 0, 360, 16), closed=True)
    elif hat == 'Fedora':                                           # wide brim, pinched crown, Ink band
        brim = arc(cx, top + 2 * S, 62 * S, 9 * S, 0, 360, 32)
        hat_poly(brim, fill)
        crown = [(cx - 32 * S, top), (cx - 28 * S, top - 34 * S), (cx - 6 * S, top - 30 * S), (cx, top - 24 * S),
                 (cx + 6 * S, top - 30 * S), (cx + 28 * S, top - 34 * S), (cx + 32 * S, top)]
        hat_poly(crown, fill)
        hat_poly([(cx - 31 * S, top - 2 * S), (cx + 31 * S, top - 2 * S), (cx + 30 * S, top - 11 * S),
                  (cx - 30 * S, top - 11 * S)], trim)
    elif hat == 'SunHat':                                           # huge drooping brim, low dome, a ribbon
        brim = arc(cx, top + 6 * S, 74 * S, 14 * S, 0, 360, 36)
        hat_poly(brim, fill)
        dome = arc(cx, top + 2 * S, 34 * S, 30 * S, 180, 360, 18)
        hat_poly(dome, fill)
        hat_poly([(cx - 34 * S, top + 1 * S), (cx + 34 * S, top + 1 * S), (cx + 33 * S, top - 8 * S),
                  (cx - 33 * S, top - 8 * S)], trim)
    else:                                                           # Bowler: round dome, rolled brim, Ink band
        brim = arc(cx, top + 2 * S, 50 * S, 8 * S, 0, 360, 28)
        hat_poly(brim, fill)
        dome = arc(cx, top + 1 * S, 33 * S, 38 * S, 180, 360, 20)
        hat_poly(dome, fill)
        hat_poly([(cx - 33 * S, top), (cx + 33 * S, top), (cx + 32 * S, top - 8 * S), (cx - 32 * S, top - 8 * S)], trim)
    return im.resize((160, 160), Image.LANCZOS)


# ------------------------------------------------------------------ the verified tick (mood-icon recipe, 1024 -> 256)
def verified():
    S = 1024
    STROKE, OUTLINE, RIM = 150, 64, 32
    # the sketch's check (170, 560) (420, 800) (860, 250), its spread scaled 0.9 and centred: at full spread the 342 px
    # rim stroke ran 7 px past the 1024 box on the right and the left (a clipped edge at 256)
    raw = [(170, 560), (420, 800), (860, 250)]
    cx_, cy_ = (170 + 860) / 2, (250 + 800) / 2
    pts = [(512 + 0.9 * (x - cx_), 512 + 0.9 * (y - cy_)) for x, y in raw]
    im = Image.new('RGBA', (S, S), C('Ink', 0))
    d = ImageDraw.Draw(im)
    for w, col in ((STROKE + 2 * OUTLINE + 2 * RIM, 'Starlight'), (STROKE + 2 * OUTLINE, 'Ink'), (STROKE, 'GoGreen')):
        d.line(pts, fill=C(col), width=w, joint='curve')
        for p in pts:                                               # round caps and a round joint
            d.ellipse((p[0] - w / 2, p[1] - w / 2, p[0] + w / 2, p[1] + w / 2), fill=C(col))
    return im.resize((256, 256), Image.LANCZOS)


# ------------------------------------------------------------------ write
outs = {
    'T_UI_BoardingPass': pass_texture(False),
    'T_UI_BoardingPass_Punched': pass_texture(True),
    'T_UI_PassChad': chad(),
    'T_Pax_Verified': verified(),
}
for h in HATS:
    outs[f'T_Pass_Doodle_{h}'] = doodle(h)
for n, im in outs.items():
    im.save(os.path.join(ICON_DIR, n + '.png'))
    print(f'wrote Textures/Icons/{n}.png {im.size[0]} x {im.size[1]}')

# checks: the card rect, the hole, the margin
p = outs['T_UI_BoardingPass_Punched']
hx, hy = (HOLE[0] + MARGIN) * K, (HOLE[1] + MARGIN) * K
print('CHECK hole centre alpha', p.getpixel((hx, hy))[3], '(want 0); ring alpha just outside r 11:',
      p.getpixel((hx + (HOLE_R + 1) * K, hy))[3])
u = outs['T_UI_BoardingPass']
print('CHECK unpunched alpha at the hole centre', u.getpixel((hx, hy))[3], '(want 255)')
print('CHECK card corner pixels: top-left inside', u.getpixel(((MARGIN + 12) * K, (MARGIN + 12) * K))[:4],
      'texture corner alpha', u.getpixel((0, 0))[3], u.getpixel((TW * K - 1, TH * K - 1))[3])
a_ = outs['T_Pax_Verified'].getchannel('A')
print('CHECK tick edge alpha max (want 0): left', a_.crop((0, 0, 1, 256)).getextrema()[1], 'right',
      a_.crop((255, 0, 256, 256)).getextrema()[1], 'top', a_.crop((0, 0, 256, 1)).getextrema()[1], 'bottom',
      a_.crop((0, 255, 256, 256)).getextrema()[1])
print(f'CHECK draw rect at 1080p: {TW} x {TH} px, card top left at +({MARGIN}, {MARGIN})')

# ------------------------------------------------------------------ preview sheet on cream and dark strips
SW_, SH_ = 1560, 1000
sheet = Image.new('RGBA', (SW_, SH_), C('StationPanel'))
sd = ImageDraw.Draw(sheet)
T_ = font(COUR, 15)
sd.text((20, 12), 'STAGE 8 HUD TEXTURES (pipeline-artist build): pass card 1x and punched, chad, doodles, verified tick',
        font=font(RIGHT, 22), fill=C('Ink'))
for row, bg in enumerate(('HullCream', 'PanelSlate')):
    y0 = 50 + row * 470
    sd.rectangle((0, y0, SW_, y0 + 460), fill=C(bg))
    for k, nm in enumerate(('T_UI_BoardingPass', 'T_UI_BoardingPass_Punched')):
        im = outs[nm].resize((TW, TH), Image.LANCZOS)                # at its 1080p size
        sheet.alpha_composite(im, (20 + k * 530, y0 + 14))
    # the doodle drawn live in the photo box (72 x 72 at 1x) on the second card, the chad falling
    dd = outs['T_Pass_Doodle_Pillbox'].resize((72, 72), Image.LANCZOS)
    sheet.alpha_composite(dd, (20 + 530 + MARGIN + 20, y0 + 14 + MARGIN + 56))
    sheet.alpha_composite(outs['T_UI_PassChad'].resize((24, 24), Image.LANCZOS),
                          (20 + 530 + MARGIN + HOLE[0] + 18 - 12, y0 + 14 + MARGIN + HOLE[1] + 60 - 12))
    for k, h in enumerate(HATS):
        sheet.alpha_composite(outs[f'T_Pass_Doodle_{h}'], (20 + k * 180, y0 + 250))
    for k, sz in enumerate((256, 90, 41)):                           # the tick at full, at the cap and at 41 px
        tk = outs['T_Pax_Verified'].resize((sz, sz), Image.LANCZOS)
        sheet.alpha_composite(tk, (1080 + (0, 290, 410)[k], y0 + 14 + (256 - sz) // 2))
    col = C('Ink') if bg == 'HullCream' else C('Starlight')
    sd.text((20, y0 + 420), f'on {bg}: cards at 1080p size (504 x 224 incl. shadow), doodles 160, tick 256 / 90 / 41 px',
            font=T_, fill=col)
sheet.convert('RGB').save(os.path.join(OUT, 'Renders', '45_Stage8_HUD.png'))
sheet.convert('L').save(os.path.join(OUT, 'Renders', '45_Stage8_HUD_Gray.png'))
print('wrote Renders/45_Stage8_HUD.png (+ _Gray)')
