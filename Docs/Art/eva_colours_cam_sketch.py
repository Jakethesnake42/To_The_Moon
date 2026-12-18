"""Sketch for EVA_Brief section 22 (player suit colours) and 23 (the hull-camera monitor). art-director, not a game asset.

Top: the eight player suits as front-view figures on deep space, the sunlit cream hull and the hold wall, each row in
colour, in grey, and with a deuteranope simulation (Machado 2009), at about the size a suit is at 20 m in game
(1080p, 90 deg FOV: 110 px tall). Bottom left: the cockpit in plan with the monitor's cheek block and the pilot's view
angles. Bottom right: the ship from the side and from above with the four hull cameras and their view cones, and a mock
of the amber feed. Writes EVA_ColoursCam_Sketch.png and EVA_ColoursCam_Sketch_Gray.png.

    python Docs/Art/eva_colours_cam_sketch.py Docs/Art/EVA_ColoursCam_Sketch.png
"""
import math, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else "EVA_ColoursCam_Sketch.png"
H2 = lambda h: tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
C = {k: H2(v) for k, v in {
    'HullCream': 'F4EAD5', 'PanelSlate': '4A5266', 'ShuttleOrange': 'FF7A2F', 'CabinTeal': '1F7A8C', 'Ink': '1B1B1F',
    'ChromeTrim': 'C9D1D9', 'WalnutVeneer': '8B5A3C', 'HiVisYellow': 'FFC93C', 'Starlight': 'FFF6D8',
    'StationPanel': 'D9D4C7', 'DeepSpace': '14172E', 'EarthSky': '8ECAE6', 'AlienGreen': '8CCB5E',
    'ScopeAmber': 'FFA530', 'Regolith': 'BFC0C9', 'SignalBlue': '3A86FF'}.items()}
# name, body hex, trim swatch (gloves, boots, knee pads, crest edges)
SUITS = [('Jet Black', '26262E', 'Starlight'), ('Cherry Red', '9C2335', 'Starlight'), ('Cobalt Blue', '2E5AAE', 'Starlight'),
         ('Grape', 'A24D9C', 'Starlight'), ('Avocado', '6E8B2F', 'Ink'), ('Shuttle Orange', 'FF7A2F', 'CabinTeal'),
         ('Harvest Gold', 'B89A3E', 'Ink'), ('Moon White', 'EEF1F5', 'Ink')]


def grey(c):
    return round(0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2])


def lin(v):
    v /= 255
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4


def unlin(v):
    v = max(0.0, min(1.0, v))
    return round(255 * (12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055))


DEUT = [[0.367, 0.861, -0.228], [0.280, 0.673, 0.047], [-0.012, 0.043, 0.969]]


def deutan(c):
    l = [lin(x) for x in c]
    return tuple(unlin(sum(DEUT[i][j] * l[j] for j in range(3))) for i in range(3))


def font(sz):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, sz)
        except OSError:
            pass
    return ImageFont.load_default()


F, FS, FT, FB = font(18), font(13), font(11), font(24)
W, H = 1960, 1500
img = Image.new("RGB", (W, H), C['StationPanel'])
d = ImageDraw.Draw(img)
d.text((20, 8), "EVA 22-23: player suit colours and the hull-camera monitor (art-director, 17 Dec 2026)", fill=C['Ink'], font=FB)


def figure(x, y, s, body, trim, mode):
    """Front view of a suited crew member, feet at (x, y), about 110 * s px tall."""
    f = (lambda c: c) if mode == 'colour' else ((lambda c: (grey(c),) * 3) if mode == 'grey' else deutan)
    B, T = f(body), f(trim)
    cream, chrome, teal, slate = f(C['HullCream']), f(C['ChromeTrim']), f(C['CabinTeal']), f(C['PanelSlate'])
    u = s * 1.0
    def R(x0, y0, x1, y1, col, r=0):
        d.rounded_rectangle([x + x0 * u, y - y1 * u, x + x1 * u, y - y0 * u], radius=r * u, fill=col)
    # backpack tanks peeking out behind the shoulders
    R(-21, 52, -13, 92, cream, 4); R(13, 52, 21, 92, cream, 4)
    # legs, boots, knee pads
    R(-14, 8, -3, 50, B, 3); R(3, 8, 14, 50, B, 3)
    R(-16, 0, -2, 12, T, 3); R(2, 0, 16, 12, T, 3)
    R(-14, 26, -3, 33, T, 2); R(3, 26, 14, 33, T, 2)
    # torso, belt, chest box
    R(-16, 46, 16, 86, B, 7)
    R(-16, 48, 16, 53, teal, 1)
    R(-8, 63, 8, 74, cream, 2)
    # arms and gloves
    R(-24, 52, -16, 84, B, 3); R(16, 52, 24, 84, B, 3)
    R(-26, 45, -15, 55, T, 4); R(15, 45, 26, 55, T, 4)
    # helmet: neck ring, glass egg (outline and glint), head, crest
    R(-12, 84, 12, 90, cream, 2)
    d.ellipse([x - 13 * u, y - 112 * u, x + 13 * u, y - 87 * u], outline=chrome, width=max(1, int(1.2 * u)))
    d.ellipse([x - 7 * u, y - 106 * u, x + 7 * u, y - 91 * u], fill=f(C['AlienGreen']))
    d.rounded_rectangle([x - 2.6 * u, y - 114 * u, x + 2.6 * u, y - 104 * u], radius=1.5 * u, fill=T)
    d.rounded_rectangle([x - 1.6 * u, y - 114 * u, x + 1.6 * u, y - 104 * u], radius=1 * u, fill=B)


BGS = [('Deep space', 'space'), ('Cream hull, sunlit and shade', 'hull'), ('Hold wall (cream, slate dado)', 'hold')]
MODES = [('colour', 'colour'), ('grey', 'grey (Rec.709)'), ('deutan', 'deuteranope simulation')]
CW, CH, X0, Y0 = 640, 140, 20, 70
for ci, (bname, kind) in enumerate(BGS):
    d.text((X0 + ci * (CW + 10), 44), bname, fill=C['Ink'], font=F)
for ri, (mode, mname) in enumerate(MODES):
    for ci, (bname, kind) in enumerate(BGS):
        x0, y0 = X0 + ci * (CW + 10), Y0 + ri * (CH + 26)
        f = (lambda c: c) if mode == 'colour' else ((lambda c: (grey(c),) * 3) if mode == 'grey' else deutan)
        if kind == 'space':
            d.rectangle([x0, y0, x0 + CW, y0 + CH], fill=f(C['DeepSpace']))
        elif kind == 'hull':
            d.rectangle([x0, y0, x0 + CW, y0 + CH], fill=f((226, 219, 200)))
            d.rectangle([x0 + CW // 2, y0, x0 + CW, y0 + CH], fill=f((150, 146, 136)))
            d.rectangle([x0, y0 + 18, x0 + CW // 2, y0 + 30], fill=f(C['ShuttleOrange']))
        else:
            d.rectangle([x0, y0, x0 + CW, y0 + CH], fill=f((222, 216, 202)))
            d.rectangle([x0, y0 + CH - 46, x0 + CW, y0 + CH], fill=f(C['PanelSlate']))
            d.rectangle([x0, y0 + CH - 58, x0 + CW, y0 + CH - 46], fill=f(C['ShuttleOrange']))
        for si, (nm, hx, tr) in enumerate(SUITS):
            figure(x0 + 40 + si * 80, y0 + CH - 8, 1.1, H2(hx), C[tr], mode)
    d.text((X0, Y0 + ri * (CH + 26) + CH + 4), mname + ":  " + "   ".join(
        "%s %d" % (nm, grey(H2(hx))) for nm, hx, tr in SUITS), fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------- swatch strip
y = 580
d.text((20, y), "T_Palette_Player (8 x 1 cells, satin 0.5) and each suit's trim / tether pair", fill=C['Ink'], font=F)
for si, (nm, hx, tr) in enumerate(SUITS):
    x = 20 + si * 240
    d.rectangle([x, y + 28, x + 60, y + 78], fill=H2(hx), outline=C['Ink'])
    d.rectangle([x + 62, y + 28, x + 84, y + 78], fill=C[tr], outline=C['Ink'])
    tp = C['Ink'] if nm == 'Moon White' else C['HullCream']
    for k in range(6):
        d.rectangle([x + 90 + k * 8, y + 46, x + 98 + k * 8, y + 60], fill=H2(hx) if k % 2 == 0 else tp)
    d.text((x, y + 82), "%d  %s  #%s" % (si, nm, hx), fill=C['Ink'], font=FT)
    d.text((x, y + 96), "grey %d, trim %s" % (grey(H2(hx)), tr), fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------- cockpit plan with the monitor
K, OX, OY = 1.6, 40, 1080
d.text((20, 720), "Cockpit plan (deck frame, nose up, port left): the monitor on a cheek block",
       fill=C['Ink'], font=F)


def P(dx, dy):
    """deck (x fwd, y port) -> px: forward = up, port = left."""
    return (OX + 260 * K - dy * K, OY - (dx + 140) * K)


shell = [P(-200, 200), P(-60, 200), P(-10, 190), P(30, 178), P(58, 168), P(58, -168), P(30, -178), P(-10, -190),
         P(-60, -200), P(-200, -200)]
d.polygon(shell, fill=(236, 226, 205), outline=C['Ink'])
d.polygon([P(-40, 130), P(0, 130), P(40, 95), P(40, -95), P(0, -130), P(-40, -130)], fill=C['PanelSlate'], outline=C['Ink'])
d.rectangle([P(-45, 12)[0], P(-45, 12)[1], P(-100, -12)[0], P(-100, -12)[1]], fill=C['PanelSlate'])
d.polygon([P(-40, 170), P(-5, 170), P(-5, 132), P(-40, 132)], fill=C['WalnutVeneer'], outline=C['Ink'])
# the monitor, turned to face PilotEye
cx, cy, ang = -22, 151, math.atan2(58 - 151, -90 - (-22))
ux, uy = math.cos(ang + math.pi / 2), math.sin(ang + math.pi / 2)
fx, fy = math.cos(ang), math.sin(ang)
corners = [(cx + a * 17 * ux + b * 13 * fx, cy + a * 17 * uy + b * 13 * fy) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
d.polygon([P(*q) for q in corners], fill=C['HullCream'], outline=C['Ink'])
sc = [(cx + a * 12 * ux + 13 * fx, cy + a * 12 * uy + 13 * fy) for a in (-1, 1)]
d.line([P(*sc[0]), P(*sc[1])], fill=C['ScopeAmber'], width=5)
for s, col, t in ((58, 'ShuttleOrange', "PILOT"), (-58, 'CabinTeal', "CO-PILOT")):
    d.rectangle([P(-72, s + 36)[0], P(-72, s + 36)[1], P(-144, s - 36)[0], P(-144, s - 36)[1]], fill=C[col], outline=C['Ink'])
    d.text(P(-100, s + 24), t, fill=C['Ink'], font=FT)
ex, ey = -90, 58
d.ellipse([P(ex, ey)[0] - 4, P(ex, ey)[1] - 4, P(ex, ey)[0] + 4, P(ex, ey)[1] + 4], fill=C['Ink'])
d.line([P(ex, ey), P(cx, cy)], fill=C['ScopeAmber'], width=2)
d.line([P(ex, ey), P(ex + 160, ey)], fill=C['Ink'], width=1)
for a0 in (19, 49):
    d.line([P(ex, ey), P(ex + 150 * math.cos(math.radians(a0)), ey + 150 * math.sin(math.radians(a0)))], fill=C['EarthSky'], width=1)
d.text(P(60, 120), "side pane 19-49 deg", fill=C['Ink'], font=FT)
d.text(P(-10, 238), "MONITOR 54 deg left, 20 deg down, 1.2 m", fill=C['Ink'], font=FS)
d.text(P(-170, 238), "selector knob on the cheek block's aft face", fill=C['Ink'], font=FT)
d.text(P(-185, 60), "pilot exit point (local +80) clear", fill=C['Ink'], font=FT)
d.text(P(70, 60), "windshield", fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------- ship with the four cameras
d.text((800, 720), "Hull cameras (HF cm): side view from port, plan below; 70 deg views", fill=C['Ink'], font=F)
main_d = d
sub = Image.new("RGB", (1150, 740), C['StationPanel'])
d = ImageDraw.Draw(sub)
KS, SX, SY = 0.28, 20, 250


def S(x, z):
    return (SX + (x + 200) * KS, SY - z * KS)


body = [(-10, -20), (-10, 370), (1850, 370), (2050, 300), (2191, 172), (2275, 100), (2400, 74), (2545, 30), (2400, 0),
        (2191, -16), (1850, -20)]
d.polygon([S(*p) for p in body], fill=C['HullCream'], outline=C['Ink'])
d.polygon([S(*p) for p in [(0, 370), (400, 370), (120, 590), (0, 590)]], fill=C['HullCream'], outline=C['Ink'])
d.rectangle([S(40, 64)[0], S(40, 64)[1], S(790, 42)[0], S(790, 42)[1]], fill=C['HullCream'], outline=C['Ink'])
d.line([S(0, 590), S(-150, 560)], fill=C['ChromeTrim'], width=4)


def cone(x, z, aim_deg, col, label, half=35, L=900, fn=S):
    a0, a1 = math.radians(aim_deg - half), math.radians(aim_deg + half)
    pts = [fn(x, z), fn(x + L * math.cos(a0), z + L * math.sin(a0)), fn(x + L * math.cos(a1), z + L * math.sin(a1))]
    d.line([pts[1], pts[0], pts[2]], fill=C[col], width=2)
    d.ellipse([fn(x, z)[0] - 5, fn(x, z)[1] - 5, fn(x, z)[0] + 5, fn(x, z)[1] + 5], fill=C[col], outline=C['Ink'])
    d.text((fn(x, z)[0] + 6, fn(x, z)[1] - 16), label, fill=C['Ink'], font=FT)


cone(-150, 560, -65, 'ShuttleOrange', "1 DOOR (boom)", L=500)
cone(120, 590, -15, 'CabinTeal', "2 TAIL", L=1000)
cone(200, 75, 8, 'PanelSlate', "3 PORT / 4 STBD (wingtips)", L=1000)
# plan view
KP, PX, PY = 0.28, 20, 560


def Pl(x, y):
    return (PX + (x + 200) * KP, PY + y * KP)


d.polygon([Pl(-10, -220), Pl(1850, -220), Pl(2191, -206), Pl(2400, -125), Pl(2545, 0), Pl(2400, 125), Pl(2191, 206),
           Pl(1850, 220), Pl(-10, 220)], fill=C['HullCream'], outline=C['Ink'])
for s in (-1, 1):
    d.polygon([Pl(40, 220 * s), Pl(790, 220 * s), Pl(200, 450 * s), Pl(40, 450 * s)], fill=C['HullCream'], outline=C['Ink'])
    cone(200, 450 * s, -10 * s, 'PanelSlate', "", L=1000, fn=Pl)
d.text(Pl(-150, 420), "3 PORT and 4 STBD: forward along each flank, 10 deg inboard", fill=C['Ink'], font=FT)
d.text(Pl(-200, -560), "port (up)", fill=C['Ink'], font=FT)
img.paste(sub.crop((0, 0, 1150, 740)), (790, 745))
d = main_d

# ------------------------------------------------------------------------- the feed mock (160 x 120 shown at 2x)
FX, FY = 1590, 1200
d.text((FX, FY - 26), "The feed: 160 x 120, 10 fps, amber", fill=C['Ink'], font=FS)
feed = Image.new("L", (160, 120), 0)
fd = ImageDraw.Draw(feed)
fd.polygon([(0, 120), (40, 70), (160, 58), (160, 120)], fill=150)       # the crown
fd.polygon([(40, 70), (160, 58), (160, 50), (50, 62)], fill=210)         # sunlit flank top
fd.line([(30, 100), (160, 82)], fill=60, width=2)                         # the spine rail
fd.rectangle([92, 40, 95, 64], fill=110); fd.ellipse([84, 30, 104, 44], fill=190)   # the mast and dish
fd.ellipse([118, 52, 126, 60], fill=235); fd.rectangle([117, 60, 127, 76], fill=170)  # a walker: helmet, body
fd.ellipse([120, 63, 123, 66], fill=255)                                  # the chest lamp
for yy in range(120):
    for xx in range(160):
        v = feed.getpixel((xx, yy))
        v = round(v / 64) * 64 if v else 18                                # 5 steps, never pure black
        if yy % 2:
            v = int(v * 0.6)
        feed.putpixel((xx, yy), max(0, min(255, v)))
amber = Image.new("RGB", (160, 120))
lo, mid, hi = C['Ink'], C['ScopeAmber'], C['Starlight']
for yy in range(120):
    for xx in range(160):
        t = feed.getpixel((xx, yy)) / 255
        a, b, k = (lo, mid, t / 0.7) if t < 0.7 else (mid, hi, (t - 0.7) / 0.3)
        amber.putpixel((xx, yy), tuple(round(a[i] + (b[i] - a[i]) * k) for i in range(3)))
amber = amber.resize((320, 240), Image.NEAREST)
mask = Image.new("L", (320, 240), 0)
ImageDraw.Draw(mask).rounded_rectangle([0, 0, 319, 239], radius=28, fill=255)
d.rounded_rectangle([FX - 14, FY - 12, FX + 334, FY + 252], radius=34, fill=C['ChromeTrim'], outline=C['Ink'])
img.paste(amber, (FX, FY), mask)
d.text((FX + 10, FY + 8), "2 TAIL", fill=C['Starlight'], font=FS)
d.text((FX - 10, FY + 262), "HULL-O-VISION", fill=C['Ink'], font=FS)

img.save(OUT)
img.convert("L").save(OUT.replace(".png", "_Gray.png"))
print("ok")
