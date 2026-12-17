"""Layout sketch for the F4 radar scope, threat bar and new swatches (art-director, not a game asset)."""
import math, random, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
INK = (27, 27, 31); SLATE = (74, 82, 102); CREAM = (244, 234, 213); STAR = (255, 246, 216)
CHROME = (201, 209, 217); AMBER = (255, 165, 48); ORANGE = (255, 122, 47); RED = (230, 57, 70)
DUST = (156, 142, 126); SHADOW = (84, 73, 63); STATION = (217, 212, 199); DEEP = (20, 23, 46)
REG = (191, 192, 201)

def font(sz):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, sz)
        except OSError:
            pass
    return ImageFont.load_default()

def ramp(i):
    """Phosphor intensity 0-1 -> colour: Ink -> Scope Amber -> Starlight-hot above 0.85."""
    i = max(0.0, min(1.0, i))
    if i < 0.85:
        t = i / 0.85
        return tuple(int(INK[k] + (AMBER[k] - INK[k]) * t) for k in range(3))
    t = (i - 0.85) / 0.15
    return tuple(int(AMBER[k] + (STAR[k] - AMBER[k]) * t * 0.6) for k in range(3))

S = 512                      # scope picture, drawn at 2x the 256 render target
GLY = (S // 2, int(S * (1 - 0.3077)))   # ship glyph 30.8 % up from the bottom
PX_PER_M = S / 1300.0        # Far range: 900 ahead, 400 behind, ~600 each side

def scope(broken=False, seed=3):
    rnd = random.Random(seed)
    inten = Image.new("F", (S, S), 0.0)
    hot = Image.new("L", (S, S), 0)
    di, dh = ImageDraw.Draw(inten), ImageDraw.Draw(hot)
    # graticule (material texture): two range rings round the glyph, edge ticks every 30 deg
    for r_m in (300, 600):
        r = r_m * PX_PER_M
        di.ellipse([GLY[0] - r, GLY[1] - r, GLY[0] + r, GLY[1] + r], outline=0.30, width=2)
    for a in range(0, 360, 30):
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        di.line([S / 2 + ca * (S / 2 - 14), S / 2 + sa * (S / 2 - 14), S / 2 + ca * (S / 2 - 4), S / 2 + sa * (S / 2 - 4)],
                fill=0.35, width=3)
    # sweep wedge (material): 35 deg afterglow behind a line at 40 deg clockwise from ahead
    sweep = 40.0
    for k in range(70):
        d = k * 0.5
        a = math.radians(sweep - d - 90)
        di.line([GLY, (GLY[0] + math.cos(a) * 700, GLY[1] + math.sin(a) * 700)], fill=0.25 * (1 - d / 35.0) + (0.65 if d < 1.0 else 0))
    if not broken:
        # lane walls (code, steady, dashed): ship 20 m right of centre, walls +-150 m (placeholder width)
        for wall in (-150 - 20, 150 - 20):
            x = GLY[0] + wall * PX_PER_M
            y = 0
            while y < S:
                di.line([x, y, x, min(S, y + 12)], fill=0.5, width=4)
                y += 20
        # blips (code): (x m right, y m ahead, size, age 0-1 of the turn, tick)
        blips = [(-210, 640, 'S', 0.1, None), (120, 420, 'S', 0.6, 'up'), (260, -150, 'S', 0.8, None),
                 (-90, 300, 'M', 0.3, None), (330, 760, 'M', 0.05, 'down'), (-320, 520, 'L', 0.45, None)]
        size = {'S': 12, 'M': 18, 'L': 28}
        for x_m, y_m, sz, age, tick in blips:
            cx, cy = GLY[0] + x_m * PX_PER_M, GLY[1] - y_m * PX_PER_M
            r = size[sz] / 2
            val = 1.0 - 0.85 * age
            di.ellipse([cx - r, cy - r, cx + r, cy + r], fill=val)
            if tick == 'up':
                di.line([cx, cy - r, cx, cy - r - 10], fill=val, width=4)
            if tick == 'down':
                di.line([cx, cy + r, cx, cy + r + 10], fill=val, width=4)
        # junk: hollow ring
        jx, jy = GLY[0] + 30 * PX_PER_M, GLY[1] - 560 * PX_PER_M
        di.ellipse([jx - 10, jy - 10, jx + 10, jy + 10], outline=0.9, width=4)
        # threat: the medium blip at (-90, 300) gets corner brackets in the hot channel
        tx, ty, b, L = GLY[0] - 90 * PX_PER_M, GLY[1] - 300 * PX_PER_M, 20, 10
        for sx in (-1, 1):
            for sy in (-1, 1):
                x0, y0 = tx + sx * b, ty + sy * b
                dh.line([x0, y0, x0 - sx * L, y0], fill=255, width=4)
                dh.line([x0, y0, x0, y0 - sy * L], fill=255, width=4)
    else:
        # broken antenna: chunky static plus ghost blips
        for gy in range(0, S, 8):
            for gx in range(0, S, 8):
                n = rnd.random()
                if n > 0.55:
                    di.rectangle([gx, gy, gx + 7, gy + 7], fill=(n - 0.55) * 1.6)
        for _ in range(8):
            cx, cy = rnd.uniform(60, S - 60), rnd.uniform(60, S - 60)
            r = rnd.choice((6, 9, 14))
            di.ellipse([cx - r, cy - r, cx + r, cy + r], fill=0.6)
        roll = int(S * 0.62)
        for y in range(roll, roll + 26):
            di.line([0, y, S, y], fill=0.18)
    # own-ship glyph (graticule, hot): the hull dial's dart, nose up
    gx, gy = GLY
    dh.polygon([(gx, gy - 14), (gx + 4, gy - 4), (gx + 12, gy + 8), (gx + 4, gy + 6), (gx, gy + 10), (gx - 4, gy + 6),
                (gx - 12, gy + 8), (gx - 4, gy - 4)], fill=255)
    img = Image.new("RGB", (S, S), INK)
    px, ip, hp = img.load(), inten.load(), hot.load()
    for y in range(S):
        for x in range(S):
            rr = math.hypot(x - S / 2, y - S / 2) / (S / 2)
            if rr > 1.0:
                px[x, y] = CHROME
                continue
            i = ip[x, y] * (1 - 0.35 * rr * rr)
            c = ramp(i)
            if hp[x, y]:
                c = STAR
            px[x, y] = c
    d = ImageDraw.Draw(img)
    d.ellipse([0, 0, S - 1, S - 1], outline=CHROME, width=10)
    d.arc([60, 50, S - 60, S - 60], 200, 245, fill=(110, 100, 80), width=6)   # dome glint (material)
    return img

sheet = Image.new("RGB", (1680, 1120), CREAM)
d = ImageDraw.Draw(sheet)
F, Fs, Fb = font(26), font(19), font(34)
d.text((40, 24), "F4 radar scope and threat bar: layout sketch (art-director, 16 Dec 2026). Not a game asset.", fill=INK, font=Fb)
sheet.paste(scope(False), (40, 90)); sheet.paste(scope(True), (600, 90))
d.text((40, 612), "Intact, FAR (900 m ahead, 400 behind): rings 300 / 600 m\nround the ship dart, blips S / M / L fading over the 1.5 s\nturn, up / down ticks, hollow junk ring, threat brackets\n(hot), dashed lane walls, sweep line + 35 deg afterglow.", fill=INK, font=Fs)
d.text((600, 612), "Broken antenna: Static 1.0, chunky snow,\nghost blips, a slow roll bar; the sweep\nstill turns; no brackets, lamps dark.", fill=INK, font=Fs)

# threat bar (face 34 x 7 cm, drawn at 14 px/cm)
k = 14
bx, by = 1160, 120
def bar(y0, lit):
    d.rounded_rectangle([bx - 12, y0 - 12, bx + 34 * k + 12, y0 + 7 * k + 12], radius=18, fill=CHROME)
    d.rounded_rectangle([bx, y0, bx + 34 * k, y0 + 7 * k], radius=12, fill=INK)
    cy = y0 + 3.5 * k
    def arrow(cx, cy, ang, on, sc=1.0):
        pts = [(0, -1.75 * sc), (1.5, 1.0 * sc), (0, 0.4 * sc), (-1.5, 1.0 * sc)]
        a = math.radians(ang)
        P = [(cx + k * (x * math.cos(a) - y * math.sin(a)), cy + k * (x * math.sin(a) + y * math.cos(a))) for x, y in pts]
        d.polygon(P, fill=ORANGE if on else SLATE)
    arrow(bx + 2.5 * k, cy, 90, lit)                                      # LEFT lamp, points inward
    rx0 = bx + 5.5 * k                                                    # ROCK annunciator 8 x 4.5
    d.rounded_rectangle([rx0, cy - 2.25 * k, rx0 + 8 * k, cy + 2.25 * k], radius=8, fill=ORANGE if lit else SLATE)
    d.text((rx0 + 4 * k, cy), "ROCK", fill=INK if lit else CREAM, font=F, anchor="mm")
    tcx = bx + 17 * k                                                     # COLLISION triangle side 6
    h = 6 * math.sqrt(3) / 2
    d.polygon([(tcx, cy - h / 2 * k - 0.2 * k), (tcx + 3 * k, cy + h / 2 * k - 0.2 * k), (tcx - 3 * k, cy + h / 2 * k - 0.2 * k)],
              fill=RED if lit else INK)
    d.text((tcx, cy + 0.5 * k), "!", fill=INK if lit else SLATE, font=Fb, anchor="mm")
    arrow(bx + 24 * k, cy - 1.95 * k, 180, False, 0.75)                          # HIGH lamp, points down (inward)
    arrow(bx + 24 * k, cy + 1.95 * k, 0, lit, 0.75)                              # LOW lamp, points up (inward)
    arrow(bx + 31.5 * k, cy, -90, False)                                  # RIGHT lamp, points inward
bar(130, False); bar(300, True)
d.text((1160, 230), "Threat bar, all off", fill=INK, font=Fs)
d.text((1160, 418), "Lit: ROCK, COLLISION (1 Hz, with the klaxon),\nthreat from the left and below", fill=INK, font=Fs)
d.text((1160, 480), "Left to right: LEFT, ROCK, COLLISION, HIGH over\nLOW, RIGHT. Direction lamps point inward (the way\nthe rock comes), never the way to steer. On the\nglare shield, right of centre, leaning back 40 deg.", fill=INK, font=Fs)

# swatches
sw = [("RockDust #9C8E7E (24)", DUST), ("RockShadow #54493F (25)", SHADOW),
      ("ScopeAmber_Glow #FFA530 (26)", AMBER), ("StationPanel (fracture)", STATION)]
for n, (name, c) in enumerate(sw):
    x = 1160 + (n % 2) * 260
    y = 600 + (n // 2) * 120
    d.rectangle([x, y, x + 90, y + 70], fill=c, outline=INK, width=2)
    d.text((x, y + 76), name, fill=INK, font=font(14))
# phosphor ramp
for i in range(460):
    d.line([1160 + i, 860, 1160 + i, 900], fill=ramp(i / 459))
d.text((1160, 906), "Scope ramp: Ink -> Scope Amber -> hot core", fill=INK, font=Fs)
# rock read on three backgrounds
for n, bg in enumerate((DEEP, REG, (193, 80, 46))):
    x = 40 + n * 360
    d.rectangle([x, 720, x + 320, 1080], fill=bg)
    cx, cy = x + 160, 900
    pts = [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))) for a, r in
           ((0, 120), (40, 96), (75, 132), (115, 100), (160, 118), (205, 104), (250, 135), (300, 98), (330, 112))]
    d.polygon(pts, fill=DUST)
    d.polygon([pts[0], pts[1], (cx + 20, cy + 10), pts[8]], fill=SHADOW)
    d.polygon([pts[4], pts[5], (cx - 40, cy + 5)], fill=SHADOW)
    d.polygon([pts[6], pts[7], (cx + 5, cy - 50)], fill=STATION)
    d.line(pts + [pts[0]], fill=STAR, width=6)
d.text((40, 1086), "Hazard rock on Deep Space, a pale planet (Regolith) and Mars dust: body + crater facets + Starlight rim.",
       fill=INK, font=Fs)
sheet.save(OUT)
sheet.convert("L").convert("RGB").save(OUT.replace(".png", "_Gray.png"))
print("wrote", OUT)
