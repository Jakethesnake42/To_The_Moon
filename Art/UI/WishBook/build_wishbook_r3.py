"""Reward loop R3: the three SHIP-tab ad illustrations for Gibby's Wish Book (Docs/Art/RewardLoop_Brief.md R3.5).

  python Art/UI/WishBook/build_wishbook_r3.py

Same look and helpers as the R2 ads in build_wishbook_ui.py (600 x 600 on the Starlight starburst, palette flat
shapes, one Ink outline weight), in a separate script so the R2 PNGs are never rewritten. Writes into Art/UI/WishBook/:

  T_WB_Item_QuickRatchet  600 x 600   a crate strapped down with a Hi-Vis band, a big chrome ratchet with an orange Q-R
                                      tag cranked by a green alien hand, a stopwatch inset at half, ZIP! with speed lines
  T_WB_Item_LongHose      600 x 600   a small pump (left) and the ship's fuel port (right), the hose swooping across the
                                      page over an unrolled Hull Cream tape measure in a Shuttle Orange case (18 m!), a circle inset of the chrome collar with
                                      its orange band and the two spring clips
  T_WB_Item_PaddedSeats   600 x 600   one plump tufted teal seat in three-quarter view (orange piping, chrome trim and
                                      studs), a human traveller in a hat (Sunset Haze face and hands) sinking in, eyes shut, "Ahhh" in a cloud, three springs

Review sheet: Art/FirstPlayable/Renders/62_WishBook_R3.png and _Gray.png (the three ads, and each on a cream page with
the R2 price flash and grey COMING SOON flash, as the book shows them). Deterministic.
Import: Art/UI/WishBook/import_wishbook_r3.py (headless) into /Game/UI/WishBook, the R2 settings.
"""
import importlib.util
import math
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('build_wishbook_ui', os.path.join(HERE, 'build_wishbook_ui.py'))
WB = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(WB)
S, INK_W, rgba, poly_ink, ell_ink, down, star_pts = WB.S, WB.INK_W, WB.rgba, WB.poly_ink, WB.ell_ink, WB.down, WB.star_pts
righteous, nunito, badge, save, starburst_bg = WB.righteous, WB.nunito, WB.badge, WB.save, WB.starburst_bg
K = S
WB.C['SunsetHaze'] = (0xFF, 0xB4, 0xA2)            # ArtStyle Sunset Haze: the human passenger placeholder tone (Review R3-1 R2)
W5 = INK_W * S


def canvas():
    im = Image.new('RGBA', (600 * S, 600 * S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def P(*xy):
    """Points in 600-px units -> the supersampled canvas."""
    return [(x * K, y * K) for x, y in zip(xy[0::2], xy[1::2])]


def box(x0, y0, x1, y1):
    return [x0 * K, y0 * K, x1 * K, y1 * K]


def ink_text(d, xy, s, fnt, fill, anchor='mm', stroke=4):
    d.text((xy[0] * K, xy[1] * K), s, font=fnt, fill=fill, anchor=anchor, stroke_width=stroke * S,
           stroke_fill=rgba('Ink'))


def thick_curve(d, pts, w, fill, ink=True):
    """A fat stroke along a polyline (600-px units): an Ink stroke under a narrower fill, round joints and ends."""
    q = [(x * K, y * K) for x, y in pts]
    for ww, col in (((w + 2 * INK_W) * K, rgba('Ink')), (w * K, fill)) if ink else ((w * K, fill),):
        d.line(q, fill=col, width=int(ww), joint='curve')
        r = ww / 2
        for x, y in (q[0], q[-1]):
            d.ellipse([x - r, y - r, x + r, y + r], fill=col)


def bez(p0, p1, p2, p3, n=40):
    out = []
    for i in range(n + 1):
        t = i / n
        a, b, c, e = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        out.append((a * p0[0] + b * p1[0] + c * p2[0] + e * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + e * p3[1]))
    return out


def speed_lines(d, x0, y0, n, dx, gap, ln):
    for k in range(n):
        y = y0 + k * gap
        x = x0 + (k % 2) * 14
        d.line([(x * K, y * K), ((x + dx * ln) * K, y * K)], fill=rgba('Ink'), width=5 * S)


def spring(d, cx, cy, w, h, turns=4):
    """A little coil spring (Ink zigzag with chrome end caps), 600-px units."""
    pts = []
    for k in range(2 * turns + 1):
        pts.append((cx + (w / 2 if k % 2 else -w / 2), cy + h / 2 - h * k / (2 * turns)))
    d.line([(x * K, y * K) for x, y in pts], fill=rgba('Ink'), width=6 * S, joint='curve')
    for yy in (cy + h / 2, cy - h / 2):
        poly_ink(d, P(cx - w / 2 - 4, yy - 3, cx + w / 2 + 4, yy - 3, cx + w / 2 + 4, yy + 3, cx - w / 2 - 4, yy + 3),
                 rgba('ChromeTrim'), w=3 * S)


# ---------------------------------------------------------------- Quick-Ratchet Tie-Downs
def item_quickratchet():
    im, d = canvas()
    starburst_bg(d, 16, 300 * K, 300 * K, 225 * K, 290 * K, 6)
    # the floor and its chrome rail
    poly_ink(d, P(20, 500, 580, 500, 590, 560, 10, 560), rgba('PanelSlate'))
    poly_ink(d, P(30, 508, 570, 508, 572, 522, 28, 522), rgba('ChromeTrim'), w=3 * S)
    # the crate in three-quarter view: front (cream), side (station panel), top (starlight), the teal band
    poly_ink(d, P(110, 250, 330, 250, 330, 505, 110, 505), rgba('HullCream'))
    poly_ink(d, P(330, 250, 420, 205, 420, 455, 330, 505), rgba('StationPanel'))
    poly_ink(d, P(110, 250, 200, 205, 420, 205, 330, 250), rgba('Starlight'))
    poly_ink(d, P(110, 300, 330, 300, 330, 330, 110, 330), rgba('CabinTeal'), w=4 * S)
    poly_ink(d, P(330, 300, 420, 255, 420, 285, 330, 330), rgba('CabinTeal'), w=4 * S)
    # the Hi-Vis strap over the crate: down the front, across the top, down the side
    poly_ink(d, P(196, 250, 236, 250, 236, 512, 196, 512), rgba('HiVisYellow'))
    poly_ink(d, P(196, 250, 286, 205, 326, 205, 236, 250), rgba('HiVisYellow'))
    # the big chrome ratchet on the strap, the orange Q-R tag, the lever and the cranking hand
    poly_ink(d, P(170, 360, 262, 360, 262, 440, 170, 440), rgba('ChromeTrim'))
    gc = (216, 400)
    poly_ink(d, star_pts(gc[0] * K, gc[1] * K, 24 * K, 33 * K, 12, 0), rgba('ChromeTrim'), w=4 * S)
    ell_ink(d, box(gc[0] - 9, gc[1] - 9, gc[0] + 9, gc[1] + 9), rgba('Ink'), w=3 * S)
    poly_ink(d, P(176, 444, 256, 444, 256, 476, 176, 476), rgba('ShuttleOrange'), w=4 * S)
    big = Image.new('RGBA', im.size, (0, 0, 0, 0))
    badge(big, 194 * K, 460 * K, 13 * K)
    im.alpha_composite(big)
    d = ImageDraw.Draw(im)
    d.text((232 * K, 461 * K), 'Q-R', font=righteous(20 * K), fill=rgba('HullCream'), anchor='mm')
    # the lever from the gear up to the right, the Hi-Vis grip, the green hand on it
    poly_ink(d, P(210, 392, 340, 330, 348, 346, 222, 410), rgba('ChromeTrim'))
    poly_ink(d, P(330, 320, 392, 290, 404, 314, 342, 344), rgba('HiVisYellow'))
    hand = P(360, 278, 420, 262, 470, 280, 600, 270, 600, 360, 470, 360, 430, 350, 380, 340, 352, 322, 350, 300)
    poly_ink(d, hand, rgba('AlienGreen'))
    poly_ink(d, P(520, 268, 600, 262, 600, 368, 520, 364), rgba('ShuttleOrange'))      # the cuff
    for yk in (300, 318, 334):
        d.line([(372 * K, yk * K), (420 * K, (yk + 4) * K)], fill=rgba('Ink'), width=4 * S)
    # crank arcs round the gear (it's turning!)
    for k in range(3):
        r = (58 + 14 * k) * K
        d.arc([gc[0] * K - r, gc[1] * K - r, gc[0] * K + r, gc[1] * K + r], 200 + 6 * k, 250 - 6 * k,
              fill=rgba('Ink'), width=5 * S)
    # the stopwatch inset (top left), its hand at half
    sc, sr = (130, 130), 70
    poly_ink(d, P(sc[0] - 12, sc[1] - sr - 22, sc[0] + 12, sc[1] - sr - 22, sc[0] + 12, sc[1] - sr + 4, sc[0] - 12,
                  sc[1] - sr + 4), rgba('ChromeTrim'), w=4 * S)
    ell_ink(d, box(sc[0] - sr, sc[1] - sr, sc[0] + sr, sc[1] + sr), rgba('ChromeTrim'))
    ell_ink(d, box(sc[0] - sr + 12, sc[1] - sr + 12, sc[0] + sr - 12, sc[1] + sr - 12), rgba('Starlight'), w=3 * S)
    d.pieslice(box(sc[0] - sr + 16, sc[1] - sr + 16, sc[0] + sr - 16, sc[1] + sr - 16), -90, 90,
               fill=rgba('ShuttleOrange'))
    for k in range(12):
        a = math.radians(30 * k)
        r0, r1 = sr - 20, sr - (30 if k % 3 == 0 else 25)
        d.line([((sc[0] + r0 * math.sin(a)) * K, (sc[1] - r0 * math.cos(a)) * K),
                ((sc[0] + r1 * math.sin(a)) * K, (sc[1] - r1 * math.cos(a)) * K)], fill=rgba('Ink'), width=3 * S)
    d.line([(sc[0] * K, sc[1] * K), (sc[0] * K, (sc[1] + sr - 26) * K)], fill=rgba('Ink'), width=7 * S)
    ell_ink(d, box(sc[0] - 7, sc[1] - 7, sc[0] + 7, sc[1] + 7), rgba('Ink'), w=2 * S)
    # ZIP! with speed lines
    ink_text(d, (470, 150), 'ZIP!', righteous(110 * K), rgba('ShuttleOrange'), stroke=5)
    speed_lines(d, 300, 112, 4, -1, 22, 70)
    return down(im)


# ---------------------------------------------------------------- Long-Reach Fuel Hose
def collar_icon(d, cx, cy, r, im=None):
    """The port's face as the collar shows it: slate, the green ring lamp, chrome flange, orange band, Ink mouth,
    two chrome spring clips at 3 and 9 o'clock (600-px units)."""
    ell_ink(d, box(cx - r, cy - r, cx + r, cy + r), rgba('GoGreen'))
    for f, col, w in ((0.80, 'PanelSlate', 3), (0.72, 'ChromeTrim', 4), (0.62, 'ShuttleOrange', 3),
                      (0.52, 'ChromeTrim', 3), (0.42, 'Ink', 3)):
        rr = r * f
        ell_ink(d, box(cx - rr, cy - rr, cx + rr, cy + rr), rgba(col), w=w * S)
    for sgn in (-1, 1):
        x = cx + sgn * r * 0.47
        poly_ink(d, P(x - 9, cy - 16, x + 9, cy - 16, x + 9, cy + 16, x - 9, cy + 16), rgba('ChromeTrim'), w=3 * S)
        for k in range(3):
            d.line([((x - 9) * K, (cy - 9 + 9 * k) * K), ((x + 9) * K, (cy - 5 + 9 * k) * K)], fill=rgba('Ink'),
                   width=3 * S)
        poly_ink(d, P(x - sgn * 4, cy - 6, x - sgn * 22, cy - 3, x - sgn * 22, cy + 3, x - sgn * 4, cy + 6),
                 rgba('ChromeTrim'), w=3 * S)


def item_longhose():
    im, d = canvas()
    starburst_bg(d, 16, 300 * K, 300 * K, 225 * K, 290 * K, -6)
    poly_ink(d, P(10, 520, 590, 520, 595, 575, 5, 575), rgba('PanelSlate'))
    # the tape measure unrolled along the floor: Hull Cream with Ink ticks, its Shuttle Orange case at the right
    # (Review R3-1 N3: Hi-Vis keeps its meaning on paper too)
    poly_ink(d, P(40, 470, 470, 470, 470, 500, 40, 500), rgba('HullCream'))
    for k in range(22):
        x = 50 + 20 * k
        d.line([(x * K, 470 * K), (x * K, (484 if k % 5 else 492) * K)], fill=rgba('Ink'), width=3 * S)
    ell_ink(d, box(450, 440, 530, 520), rgba('ShuttleOrange'))
    ell_ink(d, box(478, 468, 502, 492), rgba('ChromeTrim'), w=3 * S)
    # the pump (left): slate cabinet, orange cap, chrome gauge, the hose leaving its side
    poly_ink(d, P(40, 250, 130, 250, 130, 470, 40, 470), rgba('PanelSlate'))
    poly_ink(d, P(34, 228, 136, 228, 136, 254, 34, 254), rgba('ShuttleOrange'))
    ell_ink(d, box(58, 280, 112, 334), rgba('ChromeTrim'))
    d.line([(85 * K, 307 * K), (100 * K, 292 * K)], fill=rgba('Ink'), width=4 * S)
    poly_ink(d, P(62, 360, 108, 360, 108, 372, 62, 372), rgba('GoGreen'), w=3 * S)
    # the ship's flank and fuel port (right)
    poly_ink(d, P(470, 120, 600, 100, 600, 440, 470, 430), rgba('HullCream'))
    poly_ink(d, P(470, 300, 600, 296, 600, 330, 470, 332), rgba('ShuttleOrange'), w=4 * S)
    collar_icon(d, 530, 220, 52)
    # the hose: one big swoop from the pump over the page to the port, the nozzle seated in the mouth
    hose = bez((130, 400), (260, 120), (360, 600), (500, 222))
    thick_curve(d, hose, 22, rgba('Ink'), ink=False)
    thick_curve(d, hose, 14, rgba('PanelSlate'), ink=False)
    poly_ink(d, P(470, 206, 512, 210, 512, 234, 470, 238), rgba('ShuttleOrange'), w=4 * S)
    # 18 m!
    ink_text(d, (250, 430), '18 m!', righteous(84 * K), rgba('ShuttleOrange'), stroke=5)
    # the collar inset, top left
    ell_ink(d, box(30, 30, 210, 210), rgba('Starlight'))
    collar_icon(d, 120, 120, 76)
    d.line([(195 * K, 175 * K), (500 * K, 225 * K)], fill=rgba('Ink'), width=3 * S)    # the call-out line
    ell_ink(d, box(30, 30, 210, 210), None)
    return down(im)


# ---------------------------------------------------------------- Deluxe Padded Seats
def item_paddedseats():
    im, d = canvas()
    starburst_bg(d, 16, 300 * K, 310 * K, 225 * K, 290 * K, 3)
    poly_ink(d, P(10, 520, 590, 520, 595, 575, 5, 575), rgba('CabinTeal'))
    # chrome legs
    for x0, x1 in ((180, 196), (390, 406), (250, 262), (440, 452)):
        poly_ink(d, P(x0, 440, x1, 440, x1, 528, x0, 528), rgba('ChromeTrim'), w=4 * S)
    # the back: tall, rounded, three-quarter (skewed), chrome trim round it, orange piping inside, diamond tufts
    back = P(170, 120, 330, 80, 350, 100, 352, 360, 196, 400, 172, 380)
    poly_ink(d, P(160, 112, 334, 68, 362, 94, 364, 368, 194, 412, 162, 388), rgba('ChromeTrim'))
    poly_ink(d, back, rgba('CabinTeal'))
    pip = P(186, 136, 328, 100, 334, 114, 336, 346, 200, 382, 188, 368)
    d.line(pip + [pip[0]], fill=rgba('ShuttleOrange'), width=6 * S, joint='curve')
    # the cushion: a plump wedge in front
    poly_ink(d, P(172, 380, 352, 336, 470, 380, 470, 440, 300, 486, 172, 440), rgba('CabinTeal'))
    d.line(P(178, 392, 352, 348, 462, 388), fill=rgba('ShuttleOrange'), width=6 * S, joint='curve')
    poly_ink(d, P(172, 440, 300, 486, 470, 440, 470, 456, 300, 502, 172, 456), rgba('ChromeTrim'), w=4 * S)

    def skew(u, v):                                           # back face coords (0..1) -> page
        x = 196 + 130 * u + 4 * v
        y = 128 - 34 * u + 240 * v
        return x, y
    studs = []
    for j in range(4):
        for i in range(3):
            u, v = (i + 0.5 + 0.5 * (j % 2)) / 3.5, (j + 0.5) / 4.0
            studs.append(skew(u, v))
    for (x, y) in studs:                                      # the tuft creases (diamonds) and the chrome studs
        for dx, dy in ((22, 30), (-22, 30)):
            d.line([(x * K, y * K), ((x + dx) * K, (y + dy) * K)], fill=rgba('Ink', 150), width=3 * S)
    for (x, y) in studs:
        ell_ink(d, box(x - 6, y - 6, x + 6, y + 6), rgba('ChromeTrim'), w=3 * S)
    # the traveller sinking in (a human passenger: Sunset Haze face and hands), a walnut suit, a fedora, eyes shut, a smile
    poly_ink(d, P(214, 300, 320, 290, 340, 404, 300, 430, 226, 432), rgba('WalnutVeneer'))       # the coat
    poly_ink(d, P(300, 404, 446, 384, 456, 414, 312, 440), rgba('WalnutVeneer'))                 # the legs
    poly_ink(d, P(440, 380, 476, 372, 486, 420, 452, 424), rgba('Ink'), w=3 * S)                  # the shoes
    poly_ink(d, P(254, 292, 286, 290, 270, 340), rgba('HullCream'), w=3 * S)                       # the collar
    # the cushion puffs up round his hips (he is sinking in): a plump teal roll over the coat's hem, piped orange
    poly_ink(d, P(196, 424, 250, 404, 330, 396, 352, 404, 340, 430, 250, 446, 200, 446), rgba('CabinTeal'))
    d.line(P(204, 428, 252, 410, 332, 402, 346, 408), fill=rgba('ShuttleOrange'), width=5 * S, joint='curve')
    ell_ink(d, box(318, 384, 350, 408), rgba('SunsetHaze'), w=4 * S)                             # a hand on the cushion
    ell_ink(d, box(232, 380, 262, 404), rgba('SunsetHaze'), w=4 * S)                             # a hand on the lap
    hc = (268, 246)
    ell_ink(d, box(hc[0] - 46, hc[1] - 46, hc[0] + 46, hc[1] + 46), rgba('SunsetHaze'))
    for ex in (-17, 17):                                       # shut eyes (happy arcs) and the smile
        d.arc(box(hc[0] + ex - 11, hc[1] - 12, hc[0] + ex + 11, hc[1] + 6), 200, 340, fill=rgba('Ink'), width=4 * S)
    d.arc(box(hc[0] - 20, hc[1] + 2, hc[0] + 20, hc[1] + 28), 20, 160, fill=rgba('Ink'), width=4 * S)
    poly_ink(d, P(hc[0] - 70, hc[1] - 36, hc[0] + 70, hc[1] - 44, hc[0] + 62, hc[1] - 28, hc[0] - 64, hc[1] - 20),
             rgba('PanelSlate'))                                                                # the brim
    poly_ink(d, P(hc[0] - 40, hc[1] - 34, hc[0] + 38, hc[1] - 40, hc[0] + 30, hc[1] - 92, hc[0] - 34, hc[1] - 86),
             rgba('PanelSlate'))                                                                # the crown
    poly_ink(d, P(hc[0] - 40, hc[1] - 50, hc[0] + 37, hc[1] - 56, hc[0] + 36, hc[1] - 44, hc[0] - 40, hc[1] - 36),
             rgba('ShuttleOrange'), w=3 * S)                                                    # the band
    # "Ahhh" in a cloud (top right)
    cloud = [(440, 120, 62), (500, 100, 50), (540, 140, 44), (480, 160, 52), (410, 150, 40)]
    for x, y, r in cloud:
        ell_ink(d, box(x - r, y - r, x + r, y + r), rgba('Ink'), w=1)
    for x, y, r in cloud:
        rr = r - INK_W
        d.ellipse(box(x - rr, y - rr, x + rr, y + rr), fill=rgba('Starlight'))
    for x, y, r in ((370, 208, 12), (346, 232, 8)):
        ell_ink(d, box(x - r, y - r, x + r, y + r), rgba('Starlight'), w=4 * S)
    d.text((474 * K, 130 * K), 'Ahhh', font=righteous(56 * K), fill=rgba('Ink'), anchor='mm')
    # three little cushion springs (bottom left), boing lines
    for k, (x, y) in enumerate(((62, 470), (110, 450), (60, 380))):
        spring(d, x, y, 30, 56)
        d.arc(box(x - 30, y - 50, x + 30, y - 30), 200, 340, fill=rgba('Ink'), width=3 * S)
    return down(im)


# ---------------------------------------------------------------- review sheet
def sheet(tex):
    w, h = 3 * 620 + 20, 2 * 620 + 20
    sh = Image.new('RGBA', (w, h), WB.C['Starlight'] + (255,))
    for i, (n, im) in enumerate(tex.items()):
        x = 20 + 620 * i
        sh.alpha_composite(im, (x, 20))
        page = Image.new('RGBA', (600, 600), WB.C['HullCream'] + (255,))
        page.alpha_composite(im.resize((440, 440), Image.LANCZOS), (20, 60))
        fl = WB.price_flash() if i == 0 else WB.price_flash_grey()
        page.alpha_composite(fl.resize((130, 130), Image.LANCZOS), (450, 20))
        dd = ImageDraw.Draw(page)
        dd.text((300, 540), n.replace('T_WB_Item_', ''), font=nunito(26, 800), fill=WB.rgba('Ink'), anchor='mm')
        sh.alpha_composite(page, (x, 640))
    out = os.path.join(WB.RENDERS, '62_WishBook_R3.png')
    sh.convert('RGB').save(out)
    WB.to_grey(sh).convert('RGB').save(os.path.join(WB.RENDERS, '62_WishBook_R3_Gray.png'))
    print('sheet:', out)


def main():
    tex = {'T_WB_Item_QuickRatchet': item_quickratchet(), 'T_WB_Item_LongHose': item_longhose(),
           'T_WB_Item_PaddedSeats': item_paddedseats()}
    for n, im in tex.items():
        save(im, os.path.join(HERE, n + '.png'))
        print('wrote', n, im.size)
    sheet(tex)


if __name__ == '__main__':
    main()
