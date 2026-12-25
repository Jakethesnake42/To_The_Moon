"""Stage 17 V5 vitals HUD textures (Docs/Art/Brief_Stage17V5_Vitals.md sections 1-3), Pillow only (no numpy).

  python Art/UI/HUD/build_vitals_hud.py

Writes (RGBA PNG, sRGB, straight alpha) into Art/UI/HUD/:
  T_HUD_Edge_Frost      1024 x 576  Warmth edge at t = 1: an EarthSky film (35 %) and Starlight six-point flakes from the
                                    corners; the cleared middle is round (a p 1.7 superellipse), the frost edge jagged
  T_HUD_Edge_Tunnel     1024 x 576  Air edge at t = 1: Panel Slate -> Ink vignette, opaque at the rim, a clear oval 45 % of
                                    the screen height (semi-axes 201 x 130 px)
  T_HUD_Edge_Pulse      1024 x 576  Health edge: a Hazard Red band 6 % of the height deep, feathered in, three warning
                                    triangles at the top and bottom centres (the shape cue; never colour alone)
  T_HUD_StandBy          512 x 288  PLEASE STAND BY test card (a circle of Panel Slate / Hull Cream bars round the G badge)
  T_HUD_GBadge           128 x 128  the round G badge alone (orange, cream, Ink G, teal swoosh) for the cards
  T_HUD_CondolenceCard    64 x 64   9-slice: Hull Cream, 2 px Ink border, corner r 10; margins 16 all round
  T_HUD_MemoCard         128 x 128  9-slice: Hull Cream body, Shuttle Orange top band, 2 px Ink border; margins top 48,
                                    left / right / bottom 16 (the band lives in the top slices)
  T_HUD_HeckleDiamond    128 x 128  Signal Blue diamond, Ink outline and "!" (drawn at 40 px)
  T_UI_StampGrunge       512 x 512  grayscale mask (L): white = ink kept, black = void; tiles
and the 32 x 32 white glyphs (drawn at 16 px, tinted by the code) into Art/UI/Icons/:
  T_Icon_Vital_Air (a bubble), T_Icon_Vital_Cold (a six-point flake), T_Icon_Vital_Hurt (a sticking plaster, never a
  cross), T_Icon_Halo (a halo ring), T_Icon_Warn (a warning triangle with a cut-out "!"), T_Icon_Check (a tick).
Review sheets: Art/FirstPlayable/Renders/58_Vitals_HUD.png and _Gray.png.
Deterministic (seeded). Import: Art/UI/HUD/import_vitals_hud.py (headless) into /Game/UI/HUD.
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
ICONS = os.path.normpath(os.path.join(HERE, '..', 'Icons'))
FONTS = os.path.normpath(os.path.join(HERE, '..', 'Fonts'))
RENDERS = os.path.join(ROOT, 'Art', 'FirstPlayable', 'Renders')
W, H = 1024, 576

C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in {
    'Starlight': 'FFF6D8', 'EarthSky': '8ECAE6', 'PanelSlate': '4A5266', 'Ink': '1B1B1F', 'HazardRed': 'E63946',
    'HullCream': 'F4EAD5', 'ShuttleOrange': 'FF7A2F', 'CabinTeal': '1F7A8C', 'SignalBlue': '3A86FF',
    'GoGreen': '2EC4B6', 'DeepSpace': '14172E'}.items()}


def font(name, px, weight=None):
    f = ImageFont.truetype(os.path.join(FONTS, name), px)
    if weight:
        f.set_variation_by_axes([weight])
    return f


def righteous(px):
    return font('Righteous-Regular.ttf', px)


def nunito(px, weight=800):
    return font('Nunito-Variable.ttf', px, weight)


def save(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)
    print(f'wrote {os.path.relpath(path, ROOT)} {img.size[0]} x {img.size[1]} {img.mode}')


def smooth(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def field(w, h, fn):
    """An L image from fn(x, y) -> 0..1 (per pixel)."""
    data = [int(255 * min(1.0, max(0.0, fn(x, y))) + 0.5) for y in range(h) for x in range(w)]
    im = Image.new('L', (w, h))
    im.putdata(data)
    return im


def solid(rgb, alpha_l):
    im = Image.new('RGBA', alpha_l.size, rgb + (0,))
    im.putalpha(alpha_l)
    return im


# ---------------------------------------------------------------- flakes and badge
def flake(d, cx, cy, r, col, width, rot=0.0):
    """A six-point flake: three bars through the centre, two branch pairs on each arm."""
    for k in range(6):
        a = rot + k * math.pi / 3
        ex, ey = cx + r * math.cos(a), cy + r * math.sin(a)
        d.line([(cx, cy), (ex, ey)], fill=col, width=width)
        for f_, bl in ((0.45, 0.32), (0.72, 0.22)):
            bx, by = cx + f_ * r * math.cos(a), cy + f_ * r * math.sin(a)
            for s in (-1, 1):
                b = a + s * math.pi / 3
                d.line([(bx, by), (bx + bl * r * math.cos(b), by + bl * r * math.sin(b))], fill=col, width=max(1, width - 1))


def badge(img, cx, cy, r):
    """The round G placeholder badge (as badge_lite on meshes): orange disc, cream disc, Ink G, teal swoosh."""
    s = 4
    big = Image.new('RGBA', (int(2 * r * s) + 8, int(2 * r * s) + 8), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    o = 4
    R = r * s
    d.ellipse([o, o, o + 2 * R, o + 2 * R], fill=C['ShuttleOrange'] + (255,))
    ri = R * 0.80
    c = o + R
    d.ellipse([c - ri, c - ri, c + ri, c + ri], fill=C['HullCream'] + (255,))
    d.arc([c - ri * 0.86, c - ri * 0.55, c + ri * 0.86, c + ri * 0.95], 20, 160, fill=C['CabinTeal'] + (255,),
          width=max(2, int(R * 0.09)))
    f = righteous(int(R * 1.05))
    d.text((c, c - R * 0.06), 'G', font=f, fill=C['Ink'] + (255,), anchor='mm')
    sm = big.resize((big.width // s, big.height // s), Image.LANCZOS)
    img.alpha_composite(sm, (int(cx - sm.width / 2), int(cy - sm.height / 2)))


# ---------------------------------------------------------------- 1. edges
def edge_frost():
    rng = random.Random(1706)
    p, r0 = 1.7, 0.76

    def sup(x, y):
        u = abs((x + 0.5) / W * 2 - 1)
        v = abs((y + 0.5) / H * 2 - 1)
        return (u ** p + v ** p) ** (1 / p)
    # the film: EarthSky, 35 % in the frost, a soft inner edge, a little heavier toward the rim
    film_a = field(W, H, lambda x, y: 0.35 * smooth(r0 - 0.01, r0 + 0.08, sup(x, y)) * (0.8 + 0.2 * smooth(0.9, 1.3, sup(x, y))))
    img = solid(C['EarthSky'], film_a)
    # the flakes at 2x: many near the corners and the rim, sparse at the frost edge (the edge goes jagged)
    S = 2
    fl = Image.new('RGBA', (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(fl)
    placed = 0
    tries = 0
    while placed < 520 and tries < 40000:
        tries += 1
        x, y = rng.uniform(0, W), rng.uniform(0, H)
        f = sup(x, y)
        if f < r0 - 0.02:
            continue
        depth = smooth(r0 - 0.02, 1.35, f)                  # 0 at the frost edge, 1 deep in a corner
        if rng.random() > 0.25 + 0.75 * depth:
            continue
        size = 8 + 32 * depth ** 1.3 * rng.uniform(0.55, 1.0)  # 8-40 px across
        a = int(255 * (0.55 + 0.4 * rng.random()))
        flake(d, x * S, y * S, size * S / 2, C['Starlight'] + (a,), max(2, int(size * S / 12)), rng.uniform(0, math.pi / 3))
        placed += 1
    fl = fl.resize((W, H), Image.LANCZOS)
    img.alpha_composite(fl)
    print(f'frost: {placed} flakes')
    return img


def edge_tunnel():
    b = 0.225 * H
    a = b * 1.55

    def dist(x, y):
        return math.hypot((x + 0.5 - W / 2) / a, (y + 0.5 - H / 2) / b)
    alpha = field(W, H, lambda x, y: smooth(1.0, 2.2, dist(x, y)) ** 0.8)
    mixk = field(W, H, lambda x, y: smooth(1.1, 1.9, dist(x, y)))
    slate = Image.new('RGB', (W, H), C['PanelSlate'])
    ink = Image.new('RGB', (W, H), C['Ink'])
    rgb = Image.composite(ink, slate, mixk)
    img = rgb.convert('RGBA')
    img.putalpha(alpha)
    return img


def warn_triangle(d, cx, cy, side, fill, ink, outline=2):
    hgt = side * math.sqrt(3) / 2
    pts = [(cx, cy - hgt * 0.62), (cx + side / 2, cy + hgt * 0.38), (cx - side / 2, cy + hgt * 0.38)]
    d.polygon(pts, fill=fill, outline=ink, width=outline)
    bw = side * 0.11
    d.rectangle([cx - bw / 2, cy - hgt * 0.30, cx + bw / 2, cy + hgt * 0.08], fill=ink)
    d.ellipse([cx - bw * 0.6, cy + hgt * 0.15, cx + bw * 0.6, cy + hgt * 0.15 + bw * 1.2], fill=ink)


def edge_pulse():
    D = 0.06 * H

    def a(x, y):
        m = min(x + 0.5, W - x - 0.5, y + 0.5, H - y - 0.5)
        return max(0.0, 1.0 - m / D) ** 1.6
    img = solid(C['HazardRed'], field(W, H, a))
    S = 4
    tri = Image.new('RGBA', (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(tri)
    side = 26
    for yc in (D + 20, H - D - 18):
        for k in (-1, 0, 1):
            warn_triangle(d, (W / 2 + 36 * k) * S, yc * S, side * S, C['HazardRed'] + (255,), C['Ink'] + (255,), 2 * S)
    img.alpha_composite(tri.resize((W, H), Image.LANCZOS))
    return img


# ---------------------------------------------------------------- 2-3. cards
def standby():
    w, h = 512, 288
    S = 2
    big = Image.new('RGBA', (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    cx, cy, R = 256 * S, 116 * S, 104 * S
    bars = Image.new('RGBA', big.size, (0, 0, 0, 0))
    bd = ImageDraw.Draw(bars)
    bw = 16 * S
    for i, x in enumerate(range(cx - R - bw, cx + R + bw, bw)):
        bd.rectangle([x, cy - R, x + bw - 1, cy + R], fill=(C['PanelSlate'] if i % 2 else C['HullCream']) + (255,))
    mask = Image.new('L', big.size, 0)
    ImageDraw.Draw(mask).ellipse([cx - R, cy - R, cx + R, cy + R], fill=255)
    big.paste(bars, (0, 0), mask)
    d.ellipse([cx - R, cy - R, cx + R, cy + R], outline=C['HullCream'] + (255,), width=6 * S)
    d.ellipse([cx - R + 7 * S, cy - R + 7 * S, cx + R - 7 * S, cy + R - 7 * S], outline=C['Ink'] + (255,), width=2 * S)
    for k in (-1, 1):                                    # the test card's crosshair and corner wedges
        d.line([(cx + k * 0.6 * R, cy), (cx + k * 1.18 * R, cy)], fill=C['HullCream'] + (255,), width=3 * S)
    d.line([(cx, cy - R - 4 * S), (cx, cy - R - 14 * S)], fill=C['HullCream'] + (255,), width=3 * S)
    small = big.resize((w, h), Image.LANCZOS)
    badge(small, 256, 116, 44)
    d2 = ImageDraw.Draw(small)
    d2.text((256, 254), 'PLEASE STAND BY', font=righteous(34), fill=C['HullCream'] + (255,), anchor='mm')
    return small


def gbadge():
    img = Image.new('RGBA', (128, 128), (0, 0, 0, 0))
    badge(img, 64, 64, 60)
    return img


def rounded_panel(w, h, r, fill, border, bw, band=None):
    S = 4
    big = Image.new('RGBA', (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([0, 0, w * S - 1, h * S - 1], r * S, fill=border + (255,))
    d.rounded_rectangle([bw * S, bw * S, w * S - 1 - bw * S, h * S - 1 - bw * S], (r - bw) * S, fill=fill + (255,))
    if band:
        bh, bcol = band
        inner = Image.new('L', big.size, 0)
        ImageDraw.Draw(inner).rounded_rectangle([bw * S, bw * S, w * S - 1 - bw * S, h * S - 1 - bw * S], (r - bw) * S, fill=255)
        strip = Image.new('L', big.size, 0)
        ImageDraw.Draw(strip).rectangle([0, 0, w * S, (bw + bh) * S], fill=255)
        from PIL import ImageChops
        m = ImageChops.multiply(inner, strip)
        big.paste(Image.new('RGBA', big.size, bcol + (255,)), (0, 0), m)
        d.rectangle([bw * S, (bw + bh) * S, w * S - 1 - bw * S, (bw + bh + 2) * S - 1], fill=border + (255,))
    return big.resize((w, h), Image.LANCZOS)


def condolence():
    return rounded_panel(64, 64, 10, C['HullCream'], C['Ink'], 2)


def memo():
    return rounded_panel(128, 128, 8, C['HullCream'], C['Ink'], 2, band=(38, C['ShuttleOrange']))


def heckle():
    S = 4
    n = 128 * S
    big = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    c, r = n / 2, n / 2 - 6 * S
    d.polygon([(c, c - r), (c + r, c), (c, c + r), (c - r, c)], fill=C['Ink'] + (255,))
    ri = r - 9 * S
    d.polygon([(c, c - ri), (c + ri, c), (c, c + ri), (c - ri, c)], fill=C['SignalBlue'] + (255,))
    bw = 13 * S
    d.rounded_rectangle([c - bw / 2, c - 0.52 * ri, c + bw / 2, c + 0.16 * ri], bw / 2, fill=C['Ink'] + (255,))
    d.ellipse([c - bw * 0.62, c + 0.27 * ri, c + bw * 0.62, c + 0.27 * ri + bw * 1.24], fill=C['Ink'] + (255,))
    return big.resize((128, 128), Image.LANCZOS)


def grunge():
    rng = random.Random(2209)
    n = 512
    S = 2
    m = Image.new('L', (n * S, n * S), 0)
    d = ImageDraw.Draw(m)
    for _ in range(1100):                                # voids: blobs of many sizes, wrapped so the mask tiles
        x, y = rng.uniform(0, n * S), rng.uniform(0, n * S)
        r = (rng.paretovariate(2.6) - 1.0) * 2.4 * S + 0.5 * S
        r = min(r, 11 * S)
        for ox in (-n * S, 0, n * S):
            for oy in (-n * S, 0, n * S):
                d.ellipse([x + ox - r, y + oy - r * rng.uniform(0.6, 1.0), x + ox + r, y + oy + r], fill=255)
    for _ in range(14):                                  # dry-ink scratches
        x, y = rng.uniform(0, n * S), rng.uniform(0, n * S)
        a = rng.uniform(0, math.pi)
        L = rng.uniform(20, 90) * S
        for ox in (-n * S, 0, n * S):
            for oy in (-n * S, 0, n * S):
                d.line([(x + ox, y + oy), (x + ox + L * math.cos(a), y + oy + L * math.sin(a))], fill=255,
                       width=int(rng.uniform(1, 3) * S))
    m = m.filter(ImageFilter.GaussianBlur(1.2 * S)).point(lambda v: 255 if v > 110 else 0)
    m = m.resize((n, n), Image.LANCZOS)
    keep = ImageOps.invert(m)
    voids = sum(1 for v in keep.tobytes() if v < 128) / (n * n)
    print(f'grunge: {voids * 100:.1f} % void')
    return keep


# ---------------------------------------------------------------- glyphs (white, 32 x 32)
def glyph(draw_fn):
    S = 8
    big = Image.new('RGBA', (32 * S, 32 * S), (255, 255, 255, 0))
    a = Image.new('L', big.size, 0)
    draw_fn(ImageDraw.Draw(a), S)
    big.putalpha(a)
    return big.resize((32, 32), Image.LANCZOS)


def g_air(d, S):
    d.ellipse([4 * S, 4 * S, 28 * S, 28 * S], fill=255)
    d.ellipse([7 * S, 7 * S, 25 * S, 25 * S], fill=0)
    d.arc([9 * S, 9 * S, 23 * S, 23 * S], 200, 260, fill=255, width=3 * S)
    d.ellipse([21 * S, 3 * S, 29 * S, 11 * S], fill=0)
    d.ellipse([22.5 * S, 4.5 * S, 27.5 * S, 9.5 * S], outline=255, width=2 * S)


def g_cold(d, S):
    flake(d, 16 * S, 16 * S, 14 * S, 255, int(3 * S), math.pi / 2)


def g_hurt(d, S):
    pl = Image.new('L', (32 * S, 32 * S), 0)
    pd = ImageDraw.Draw(pl)
    pd.rounded_rectangle([2 * S, 11 * S, 30 * S, 21 * S], 5 * S, fill=255)
    pd.rectangle([11 * S, 12.5 * S, 21 * S, 19.5 * S], fill=0)
    pd.rectangle([12.5 * S, 14 * S, 19.5 * S, 18 * S], fill=255)
    for x in (5.5, 8, 24, 26.5):
        for y in (14.5, 17.5):
            pd.ellipse([(x - 0.8) * S, (y - 0.8) * S, (x + 0.8) * S, (y + 0.8) * S], fill=0)
    pl = pl.rotate(35, resample=Image.BICUBIC)
    d.bitmap((0, 0), pl, fill=255)


def g_halo(d, S):
    d.ellipse([2 * S, 9 * S, 30 * S, 23 * S], fill=255)
    d.ellipse([6.5 * S, 12.5 * S, 25.5 * S, 19.5 * S], fill=0)


def g_warn(d, S):
    s = 30 * S
    hgt = s * math.sqrt(3) / 2
    cx, cy = 16 * S, 17.5 * S
    d.polygon([(cx, cy - hgt * 0.6), (cx + s / 2, cy + hgt * 0.4), (cx - s / 2, cy + hgt * 0.4)], fill=255)
    bw = 3.4 * S
    d.rectangle([cx - bw / 2, cy - hgt * 0.27, cx + bw / 2, cy + hgt * 0.1], fill=0)
    d.ellipse([cx - bw * 0.6, cy + hgt * 0.17, cx + bw * 0.6, cy + hgt * 0.17 + bw * 1.2], fill=0)


def g_check(d, S):
    d.line([(5 * S, 17 * S), (13 * S, 25 * S), (27 * S, 8 * S)], fill=255, width=int(4.5 * S), joint='curve')


# ---------------------------------------------------------------- review sheet
def backdrop(w, h, kind):
    """A rough game frame for the review sheet: a cream hold wall with a dark door, or Deep Space with stars."""
    if kind == 'space':
        im = Image.new('RGBA', (w, h), C['DeepSpace'] + (255,))
        d = ImageDraw.Draw(im)
        rng = random.Random(5)
        for _ in range(140):
            x, y = rng.uniform(0, w), rng.uniform(0, h)
            d.point((x, y), fill=C['Starlight'] + (255,))
        return im
    im = Image.new('RGBA', (w, h), C['HullCream'] + (255,))
    d = ImageDraw.Draw(im)
    d.rectangle([0, int(h * 0.78), w, h], fill=(110, 100, 90, 255))
    d.rounded_rectangle([int(w * 0.42), int(h * 0.25), int(w * 0.58), int(h * 0.78)], 18, fill=C['PanelSlate'] + (255,))
    d.rectangle([0, int(h * 0.70), w, int(h * 0.74)], fill=C['ShuttleOrange'] + (255,))
    return im


def apply_alpha(img, k):
    r, g, b, a = img.split()
    return Image.merge('RGBA', (r, g, b, a.point(lambda v: int(v * k))))


def sheet(out):
    tw, th = 512, 288
    tiles = []

    def tile(kind, layers, label):
        bg = backdrop(tw, th, kind)
        for L in layers:
            bg.alpha_composite(L.resize((tw, th), Image.LANCZOS) if L.size != (tw, th) else L)
        ImageDraw.Draw(bg).text((8, 6), label, font=nunito(16), fill=(255, 255, 255, 255), stroke_width=2,
                                stroke_fill=(0, 0, 0, 255))
        tiles.append(bg)
    fr, tu, pu = out['T_HUD_Edge_Frost'], out['T_HUD_Edge_Tunnel'], out['T_HUD_Edge_Pulse']
    tile('hold', [fr], 'Frost t = 1')
    tile('hold', [apply_alpha(fr, 0.2)], 'Frost t = 0.17 (Warmth 25)')
    tile('hold', [tu], 'Tunnel t = 1')
    tile('hold', [tu, fr], 'Tunnel + frost, t = 1')
    tile('space', [apply_alpha(pu, 0.6)], 'Pulse 60 % on space')
    tile('hold', [apply_alpha(pu, 0.8)], 'Pulse hit flash 80 %')
    sb = Image.new('RGBA', (tw, th), C['Ink'] + (int(255 * 0.9),))
    sbl = apply_alpha(out['T_HUD_StandBy'], 0.4)
    sb.alpha_composite(sbl.resize((256, 144), Image.LANCZOS), (128, 40))
    d = ImageDraw.Draw(sb)
    d.text((256, 205), 'BLACKED OUT 0:12', font=nunito(22, 800), fill=C['Starlight'] + (255,), anchor='mm')
    d.text((256, 232), 'A crewmate is on the way. Probably.', font=nunito(13, 600), fill=C['Starlight'] + (153,), anchor='mm')
    hold = backdrop(tw, th, 'hold')
    hold.alpha_composite(sb)
    tiles.append(hold)
    # the cards and marks
    t = Image.new('RGBA', (tw, th), (70, 76, 90, 255))
    d = ImageDraw.Draw(t)
    card = nine(out['T_HUD_CondolenceCard'], 380, 64, 16)
    t.alpha_composite(card, (66, 14))
    badge(t, 66 + 34, 14 + 32, 22)
    d.text((66 + 64, 14 + 20), 'With Our Sympathies', font=righteous(14), fill=C['Ink'] + (255,), anchor='lm')
    d.text((66 + 64, 14 + 42), 'You are deceased. Gibby is sorry for your loss.', font=nunito(13, 600), fill=C['Ink'] + (255,), anchor='lm')
    mc = nine(out['T_HUD_MemoCard'], 250, 150, 16, top=48)
    t.alpha_composite(mc, (20, 112))
    badge(t, 20 + 26, 112 + 21, 15)
    d.text((20 + 48, 112 + 21), 'INTEROFFICE MEMO', font=righteous(15), fill=C['HullCream'] + (255,), anchor='lm')
    warn_triangle(d, 20 + 34, 112 + 75, 24, C['HazardRed'] + (255,), C['Ink'] + (255,), 2)
    d.text((20 + 54, 112 + 77), 'CREW LOST', font=righteous(28), fill=C['Ink'] + (255,), anchor='lm')
    d.text((20 + 20, 112 + 108), 'Kit, outside, 40 m aft of the hold.', font=nunito(12, 600), fill=C['Ink'] + (255,), anchor='lm')
    d.text((20 + 20, 112 + 134), 'Please do not reply to this memo.', font=nunito(9, 600), fill=C['Ink'] + (255,), anchor='lm')
    hd = out['T_HUD_HeckleDiamond'].resize((40, 40), Image.LANCZOS)
    t.alpha_composite(hd, (300, 142))
    d.rounded_rectangle([280, 186, 362, 204], 9, fill=(0, 0, 0, 170))
    d.text((321, 195), 'Kit says: look!', font=nunito(11, 700), fill=(255, 255, 255, 255), anchor='mm')
    stamp = stamp_preview(out['T_UI_StampGrunge'])
    t.alpha_composite(stamp, (330, 200))
    x = 290
    for n in ('T_Icon_Vital_Air', 'T_Icon_Vital_Cold', 'T_Icon_Vital_Hurt', 'T_Icon_Halo', 'T_Icon_Warn', 'T_Icon_Check'):
        g = out[n].resize((16, 16), Image.LANCZOS)
        tint = {'T_Icon_Warn': C['HazardRed'], 'T_Icon_Check': C['GoGreen'], 'T_Icon_Halo': C['Starlight']}.get(n, (255, 255, 255))
        gt = Image.new('RGBA', g.size, tint + (0,))
        gt.putalpha(g.split()[3])
        t.alpha_composite(gt, (x + 8, 124))
        t.alpha_composite(gt.resize((32, 32), Image.LANCZOS), (x, 88))
        x += 36
    tiles.append(t)
    cols = 2
    rows = (len(tiles) + cols - 1) // cols
    sh = Image.new('RGBA', (tw * cols, th * rows), (0, 0, 0, 255))
    for i, im in enumerate(tiles):
        sh.alpha_composite(im, ((i % cols) * tw, (i // cols) * th))
    save(sh.convert('RGB'), os.path.join(RENDERS, '58_Vitals_HUD.png'))
    save(ImageOps.grayscale(sh.convert('RGB')), os.path.join(RENDERS, '58_Vitals_HUD_Gray.png'))


def nine(tex, w, h, m, top=None):
    """Draw a 9-slice texture at w x h (margins m, top margin top) - how the HUD code should stretch it."""
    top = top or m
    tw, th = tex.size
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    xs = [(0, m, 0, m), (m, tw - m, m, w - m), (tw - m, tw, w - m, w)]
    ys = [(0, top, 0, top), (top, th - m, top, h - m), (th - m, th, h - m, h)]
    for sx0, sx1, dx0, dx1 in xs:
        for sy0, sy1, dy0, dy1 in ys:
            piece = tex.crop((sx0, sy0, sx1, sy1)).resize((dx1 - dx0, dy1 - dy0), Image.BILINEAR)
            out.alpha_composite(piece, (dx0, dy0))
    return out


def stamp_preview(grunge_l):
    w, h = 170, 70
    S = 3
    st = Image.new('RGBA', (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(st)
    red = C['HazardRed'] + (255,)
    d.rectangle([3 * S, 3 * S, (w - 3) * S, (h - 3) * S], outline=red, width=3 * S)
    d.rectangle([8 * S, 8 * S, (w - 8) * S, (h - 8) * S], outline=red, width=1 * S)
    warn_triangle(d, 24 * S, 36 * S, 18 * S, red, C['Ink'] + (0,), 0)
    d.text((102 * S, 36 * S), 'TOTAL LOSS', font=righteous(18 * S), fill=red, anchor='mm')
    st = st.resize((w, h), Image.LANCZOS)
    g = grunge_l.crop((0, 0, w, h))
    a = st.split()[3]
    from PIL import ImageChops
    st.putalpha(ImageChops.multiply(a, g))
    return st.rotate(8, resample=Image.BICUBIC, expand=True)


def main():
    out = {
        'T_HUD_Edge_Frost': edge_frost(), 'T_HUD_Edge_Tunnel': edge_tunnel(), 'T_HUD_Edge_Pulse': edge_pulse(),
        'T_HUD_StandBy': standby(), 'T_HUD_GBadge': gbadge(), 'T_HUD_CondolenceCard': condolence(),
        'T_HUD_MemoCard': memo(), 'T_HUD_HeckleDiamond': heckle(), 'T_UI_StampGrunge': grunge(),
    }
    for k, im in out.items():
        save(im, os.path.join(HERE, k + '.png'))
    for n, fn in (('T_Icon_Vital_Air', g_air), ('T_Icon_Vital_Cold', g_cold), ('T_Icon_Vital_Hurt', g_hurt),
                  ('T_Icon_Halo', g_halo), ('T_Icon_Warn', g_warn), ('T_Icon_Check', g_check)):
        out[n] = glyph(fn)
        save(out[n], os.path.join(ICONS, n + '.png'))
    sheet(out)


if __name__ == '__main__':
    main()
