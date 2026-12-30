"""Pillbox P3: the Rock-Buster Pillbox's Wish Book ad (Docs/RewardLoop_Plan.md section 12, "P3: in the shop":
T_WB_Item_Pillbox for the UPG_Pillbox row on the SHIP tab, 7,500, unlocked at 3 field runs).

  python Art/UI/WishBook/build_wishbook_p3.py

Same size, look and helpers as the R3 ads (build_wishbook_r3.py, which builds on build_wishbook_ui.py): 600 x 600 RGBA
on the Starlight starburst, palette flat shapes, one Ink outline weight, Righteous lettering. A separate script, so
the R2 and R3 PNGs are never rewritten. Writes into Art/UI/WishBook/:

  T_WB_Item_Pillbox  600 x 600  the glass bubble on the cream roof (two portholes below), the Shuttle Orange band with
                                ROCK-BUSTER, a grinning Alien Green gunner with an antenna in the orange uniform (teal
                                collar), the two orange ray-gun barrels on their ball mounts converging on a Regolith rock
                                at the top, two trails of Starlight zap rings, the rock cracking on an orange hit flash
                                with chips flying, BUST! in Shuttle Orange, and a gunsight inset (top right): the chrome
                                ring and the Starlight reticle on Deep Space with a small rock in the middle

One texture covers every state, as for the R3 upgrades: the code (UWishBookWidget) greys the same art for COMING SOON
(M_WB_Desaturate) with T_WB_PriceFlash_Grey and T_WB_Banner_Soon, and lays T_WB_Stamp_Sold over it once fitted.
There is no T_WB_Item_Pillbox_Grey: the R3 pages have none either (the desaturate material is the first choice).

Review sheet: Art/FirstPlayable/Renders/71_WishBook_P3.png and _Gray.png (the ad, then the page as the book shows it
in its three states: on sale with the price flash, COMING SOON greyed, and fitted with the SOLD stamp).
Deterministic. Import: Art/UI/WishBook/import_wishbook_p3.py into /Game/UI/WishBook, the R2 / R3 settings.
"""
import importlib.util
import math
import os

from PIL import Image, ImageDraw, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('build_wishbook_r3', os.path.join(HERE, 'build_wishbook_r3.py'))
R3 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(R3)
WB = R3.WB
S, INK_W, rgba, poly_ink, ell_ink, down, star_pts = WB.S, WB.INK_W, WB.rgba, WB.poly_ink, WB.ell_ink, WB.down, WB.star_pts
righteous, nunito, save, starburst_bg = WB.righteous, WB.nunito, WB.save, WB.starburst_bg
canvas, P, box, ink_text, speed_lines = R3.canvas, R3.P, R3.box, R3.ink_text, R3.speed_lines
K = S

ROCK = (300, 92)            # the target rock's centre (600-px units)
MOUNTS = ((158, 400), (442, 400))
BARREL_L = 138              # trunnion to muzzle (the bell's mouth at 136)


def _unit(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = math.hypot(dx, dy)
    return dx / n, dy / n


def barrel(d, m):
    """A ray-gun barrel from the ball mount toward the rock: orange body with an Ink band, chrome fins, a chrome tube
    and three stepped chrome emitter rings; the muzzle point is returned."""
    ux, uy = _unit(m, ROCK)
    nx, ny = -uy, ux

    def quad(t0, t1, r0, r1, col, w=INK_W * S):
        a0 = (m[0] + ux * t0, m[1] + uy * t0)
        a1 = (m[0] + ux * t1, m[1] + uy * t1)
        poly_ink(d, P(a0[0] + nx * r0, a0[1] + ny * r0, a1[0] + nx * r1, a1[1] + ny * r1,
                      a1[0] - nx * r1, a1[1] - ny * r1, a0[0] - nx * r0, a0[1] - ny * r0), rgba(col), w=w)

    # review WB-P3: no stack of fins (it read as a coil spring); one fin, a plain tube, three stepped rings at the tip
    quad(48, 134, 6, 6, 'ChromeTrim', w=4 * S)                         # the tube
    quad(60, 65, 18, 18, 'ChromeTrim', w=3 * S)                        # one cooling fin
    quad(-6, 52, 16, 16, 'ShuttleOrange')                              # the body
    quad(20, 28, 16.5, 16.5, 'Ink', w=2 * S)                           # its Ink band
    # the emitter: the review's three stepped rings (108, 18), (120, 14), (131, 10) still stacked into a spring at page
    # size, so they are one flared chrome bell (r 7 at t 108 to r 18 at t 136) with an Ink band at its mouth
    quad(108, 136, 7, 18, 'ChromeTrim')
    quad(129, 132, 16.6, 17.4, 'Ink', w=2 * S)
    tip = (m[0] + ux * BARREL_L, m[1] + uy * BARREL_L)
    return tip, (ux, uy), (nx, ny)


def travel_line(d, tip, u):
    """Review WB-P2: a dashed Ink line (3 wide, 10 on / 8 off) from the muzzle to the rock's flash."""
    dist = math.hypot(ROCK[0] - tip[0], ROCK[1] - tip[1]) - 56
    t = 14.0
    while t < dist:
        t1 = min(t + 10.0, dist)
        d.line([((tip[0] + u[0] * t) * K, (tip[1] + u[1] * t) * K), ((tip[0] + u[0] * t1) * K, (tip[1] + u[1] * t1) * K)],
               fill=rgba('Ink'), width=3 * S)
        t += 18.0


def zap_rings(d, tip, u, n, ks):
    """Starlight zap rings along the line from the muzzle to the rock: flat ellipses across the travel."""
    dist = math.hypot(ROCK[0] - tip[0], ROCK[1] - tip[1]) - 95     # the last ring stops short of the hit flash
    for k, (f, r) in enumerate(ks):
        c = (tip[0] + u[0] * dist * f, tip[1] + u[1] * dist * f)
        ang = math.degrees(math.atan2(n[1], n[0]))
        # review WB-P2 asked Ink 13 / Starlight 6 at flatness 0.5: at r 22 that closes the hole into an Ink blob, so
        # Ink 11 / Starlight 7 at flatness 0.6 (same radii) keeps each one an open Ink-edged ring
        lay = Image.new('RGBA', (int(4 * r * K), int(4 * r * K)), (0, 0, 0, 0))
        ld = ImageDraw.Draw(lay)
        cx = cy = 2 * r * K
        ld.ellipse([cx - r * K, cy - 0.6 * r * K, cx + r * K, cy + 0.6 * r * K], outline=rgba('Ink'), width=11 * S)
        ld.ellipse([cx - r * K, cy - 0.6 * r * K, cx + r * K, cy + 0.6 * r * K], outline=rgba('Starlight'), width=7 * S)
        lay = lay.rotate(-ang, resample=Image.BICUBIC)
        yield lay, (int(c[0] * K - 2 * r * K), int(c[1] * K - 2 * r * K))


def rock(d, cx, cy, r, cracks=True):
    """A low-poly Regolith rock: an eight-sided lump with a light facet and Ink cracks."""
    jag = (1.0, 0.86, 1.04, 0.9, 1.0, 0.82, 0.98, 0.9)
    pts = []
    for k, f in enumerate(jag):
        a = math.radians(22.5 + 45 * k)
        pts += [cx + r * f * math.cos(a), cy + r * f * math.sin(a)]
    poly_ink(d, P(*pts), rgba('Regolith'))
    poly_ink(d, P(cx - r * 0.55, cy - r * 0.62, cx + r * 0.35, cy - r * 0.78, cx + r * 0.15, cy - r * 0.1,
                  cx - r * 0.5, cy + r * 0.02), rgba('StationPanel'), w=3 * S)
    if cracks:
        for path in (((0.05, -0.05), (0.3, 0.2), (0.25, 0.55)), ((0.05, -0.05), (-0.25, 0.25), (-0.55, 0.3)),
                     ((0.05, -0.05), (0.45, -0.3))):
            d.line([((cx + r * x) * K, (cy + r * y) * K) for x, y in path], fill=rgba('Ink'), width=5 * S,
                   joint='curve')


def gunsight_inset(d, cx, cy, r):
    ell_ink(d, box(cx - r, cy - r, cx + r, cy + r), rgba('DeepSpace'))
    for sx, sy in ((-0.5, -0.45), (0.55, -0.2), (-0.3, 0.6), (0.4, 0.55), (0.32, -0.72)):     # a few stars
        x, y = cx + r * sx, cy + r * sy
        d.ellipse(box(x - 2.5, y - 2.5, x + 2.5, y + 2.5), fill=rgba('Starlight'))
    rock(d, cx, cy, r * 0.22, cracks=False)
    rr = r * 0.48                                              # the reticle: circle and four dashes
    d.ellipse(box(cx - rr, cy - rr, cx + rr, cy + rr), outline=rgba('Starlight'), width=5 * S)
    for k in range(4):
        a = math.radians(90 * k)
        d.line([((cx + r * 0.6 * math.cos(a)) * K, (cy + r * 0.6 * math.sin(a)) * K),
                ((cx + r * 0.84 * math.cos(a)) * K, (cy + r * 0.84 * math.sin(a)) * K)], fill=rgba('Starlight'),
               width=5 * S)
    ell_ink(d, box(cx - r, cy - r, cx + r, cy + r), None)
    ring = r + 8
    d.ellipse(box(cx - ring, cy - ring, cx + ring, cy + ring), outline=rgba('Ink'), width=(INK_W + 10) * S)
    d.ellipse(box(cx - ring, cy - ring, cx + ring, cy + ring), outline=rgba('ChromeTrim'), width=8 * S)


# ---------------------------------------------------------------- Rock-Buster Pillbox
def item_pillbox():
    im, d = canvas()
    starburst_bg(d, 16, 300 * K, 300 * K, 225 * K, 290 * K, 4)
    # the roof: the hull's cream crown, a slate seam and two portholes
    ell_ink(d, box(-160, 455, 760, 1000), rgba('HullCream'))
    d.arc(box(-140, 500, 740, 1000), 200, 340, fill=rgba('PanelSlate'), width=5 * S)
    for x in (110, 490):
        ell_ink(d, box(x - 26, 528, x + 26, 580), rgba('ChromeTrim'))
        ell_ink(d, box(x - 17, 537, x + 17, 571), rgba('DeepSpace'), w=3 * S)
    # the collar on the crown: slate skirt, chrome bearing race
    poly_ink(d, P(188, 478, 412, 478, 398, 446, 202, 446), rgba('PanelSlate'))
    poly_ink(d, P(196, 436, 404, 436, 404, 448, 196, 448), rgba('ChromeTrim'), w=4 * S)
    # the ball mounts on their slate struts, behind the band
    for mx, my in MOUNTS:
        sx = 205 if mx < 300 else 395
        poly_ink(d, P(sx, 404, mx, my - 6, mx, my + 8, sx, 420), rgba('PanelSlate'), w=4 * S)
    # the gunner (drawn before the glass): orange uniform, teal collar, Alien Green head, antenna, big eyes, a grin
    poly_ink(d, P(236, 392, 248, 344, 274, 332, 326, 332, 352, 344, 364, 392), rgba('ShuttleOrange'))
    poly_ink(d, P(272, 332, 328, 332, 314, 350, 286, 350), rgba('CabinTeal'), w=4 * S)
    hc = (300, 298)
    d.line([(hc[0] + 10) * K, (hc[1] - 38) * K, (hc[0] + 26) * K, (hc[1] - 70) * K], fill=rgba('Ink'), width=5 * S)
    ell_ink(d, box(hc[0] + 18, hc[1] - 80, hc[0] + 34, hc[1] - 64), rgba('ShuttleOrange'), w=3 * S)
    ell_ink(d, box(hc[0] - 40, hc[1] - 40, hc[0] + 40, hc[1] + 38), rgba('AlienGreen'))
    for ex in (-15, 15):                                       # eyes up at the rock
        ell_ink(d, box(hc[0] + ex - 12, hc[1] - 24, hc[0] + ex + 12, hc[1] + 4), rgba('Starlight'), w=3 * S)
        d.ellipse(box(hc[0] + ex - 5, hc[1] - 22, hc[0] + ex + 5, hc[1] - 10), fill=rgba('Ink'))
    d.chord(box(hc[0] - 20, hc[1] + 2, hc[0] + 20, hc[1] + 28), 0, 180, fill=rgba('Ink'))       # the grin
    d.chord(box(hc[0] - 14, hc[1] + 4, hc[0] + 14, hc[1] + 14), 0, 180, fill=rgba('Starlight'))
    # the glass dome over him: a faint Starlight wash, an Ink rim, two glint arcs
    glass = Image.new('RGBA', im.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glass)
    gd.pieslice(box(180, 250, 420, 512), 180, 360, fill=rgba('Starlight', 70))
    im.alpha_composite(glass)
    d = ImageDraw.Draw(im)
    d.arc(box(180, 250, 420, 512), 180, 360, fill=rgba('Ink'), width=INK_W * S)
    for (a0, a1, inset) in ((200, 238, 16), (248, 262, 16)):
        gb = box(180 + inset, 250 + inset, 420 - inset, 512 - inset)            # review WB-N1: two-tone glints
        d.arc(gb, a0, a1, fill=rgba('Ink'), width=11 * S)
        d.arc(gb, a0, a1, fill=rgba('Starlight'), width=7 * S)
    d.line([(300 * K, 246 * K), (300 * K, 252 * K)], fill=rgba('Ink'), width=4 * S)
    ell_ink(d, box(294, 238, 306, 250), rgba('ChromeTrim'), w=3 * S)                          # the finial
    # the band and its chrome rim, ROCK-BUSTER on it
    poly_ink(d, P(166, 376, 434, 376, 434, 390, 166, 390), rgba('ChromeTrim'), w=4 * S)
    poly_ink(d, P(172, 390, 428, 390, 422, 438, 178, 438), rgba('ShuttleOrange'))
    d.text((300 * K, 415 * K), 'ROCK-BUSTER', font=righteous(30 * K), fill=rgba('HullCream'), anchor='mm',
           stroke_width=2 * S, stroke_fill=rgba('Ink'))
    # the barrels and the ball mounts, the zap rings flying to the rock
    tips = []
    for m in MOUNTS:
        tips.append(barrel(d, m))
        ell_ink(d, box(m[0] - 19, m[1] - 19, m[0] + 19, m[1] + 19), rgba('ShuttleOrange'))
        ell_ink(d, box(m[0] - 7, m[1] - 7, m[0] + 7, m[1] + 7), rgba('ChromeTrim'), w=3 * S)
    for tip, u, n in tips:
        travel_line(d, tip, u)
    for tip, u, n in tips:
        for lay, at in zap_rings(d, tip, u, n, ((0.18, 22), (0.5, 28), (0.82, 34))):
            im.alpha_composite(lay, at)
    d = ImageDraw.Draw(im)
    # the hit: an orange flash behind the rock, the rock cracking, chips flying with motion lines
    poly_ink(d, star_pts(ROCK[0] * K, ROCK[1] * K, 52 * K, 84 * K, 12, 8), rgba('ShuttleOrange'), w=4 * S)
    rock(d, ROCK[0], ROCK[1], 50)
    for (x, y, r, a) in ((206, 62, 13, 0), (394, 50, 11, 20), (380, 150, 9, 40), (222, 140, 10, 60)):
        pts = []
        for k in range(5):
            g = math.radians(a + 72 * k)
            pts += [x + r * (1.0 if k % 2 else 0.7) * math.cos(g), y + r * (1.0 if k % 2 else 0.7) * math.sin(g)]
        poly_ink(d, P(*pts), rgba('Regolith'), w=4 * S)
        ux, uy = _unit(ROCK, (x, y))
        for s in (-6, 6):
            d.line([((x - ux * 20 - uy * s) * K, (y - uy * 20 + ux * s) * K),
                    ((x - ux * 40 - uy * s) * K, (y - uy * 40 + ux * s) * K)], fill=rgba('Ink'), width=4 * S)
    # BUST! (top left) and the gunsight inset (top right)
    ink_text(d, (124, 196), 'BUST!', righteous(76 * K), rgba('ShuttleOrange'), stroke=5)
    gunsight_inset(d, 512, 206, 54)
    return down(im)


# ---------------------------------------------------------------- review sheet
def page(ad, state):
    """The ad on a cream page as the book draws it: live (price flash), soon (greyed, grey flash, banner), sold."""
    pg = Image.new('RGBA', (600, 600), WB.C['HullCream'] + (255,))
    a = ad.resize((440, 440), Image.LANCZOS)
    if state == 'soon':
        g = ImageOps.grayscale(a.convert('RGB')).convert('RGBA')
        g.putalpha(a.getchannel('A').point(lambda v: int(v * 0.75)))       # M_WB_Desaturate at 0.75
        a = g
    pg.alpha_composite(a, (20, 60))
    fl = WB.price_flash_grey() if state == 'soon' else WB.price_flash()
    pg.alpha_composite(fl.resize((130, 130), Image.LANCZOS), (450, 20))
    if state == 'soon':
        pg.alpha_composite(WB.banner_soon().resize((410, 110), Image.LANCZOS), (40, 360))
    if state == 'sold':
        pg.alpha_composite(WB.stamp_sold().resize((230, 230), Image.LANCZOS), (300, 300))
    dd = ImageDraw.Draw(pg)
    dd.text((300, 560), {'live': 'ON SALE', 'soon': 'COMING SOON', 'sold': 'FITTED'}[state], font=nunito(26, 800),
            fill=WB.rgba('Ink'), anchor='mm')
    return pg


def sheet(ad):
    w, h = 4 * 620 + 20, 640
    sh = Image.new('RGBA', (w, h), WB.C['Starlight'] + (255,))
    sh.alpha_composite(ad, (20, 20))
    for i, st in enumerate(('live', 'soon', 'sold')):
        sh.alpha_composite(page(ad, st), (20 + 620 * (i + 1), 20))
    out = os.path.join(WB.RENDERS, '71_WishBook_P3.png')
    sh.convert('RGB').save(out)
    WB.to_grey(sh).convert('RGB').save(os.path.join(WB.RENDERS, '71_WishBook_P3_Gray.png'))
    print('sheet:', out)


def main():
    ad = item_pillbox()
    save(ad, os.path.join(HERE, 'T_WB_Item_Pillbox.png'))
    print('wrote T_WB_Item_Pillbox', ad.size)
    sheet(ad)


if __name__ == '__main__':
    main()
