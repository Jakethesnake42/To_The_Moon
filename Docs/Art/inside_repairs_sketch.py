"""Layout sketch for the F5 repair kit (art-director, not a game asset).

Draws the repair locker's front elevation as seen from the cabin (1 cm = 3 px; the drawing's left is wall-frame +X, the
nose end, so its x values are mirrored against the brief's), the five tools side by side in colour, the same
tools as solid silhouettes, and the hull board's new steady lens. Writes InsideRepairs_Sketch.png and _Gray.png next to
the given path and prints the grey value of every swatch used.

    python Docs/Art/inside_repairs_sketch.py Docs/Art/InsideRepairs_Sketch.png
"""
import math, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else "InsideRepairs_Sketch.png"
SW = {
    'HullCream': (244, 234, 213), 'PanelSlate': (74, 82, 102), 'ShuttleOrange': (255, 122, 47),
    'CabinTeal': (31, 122, 140), 'Ink': (27, 27, 31), 'ChromeTrim': (201, 209, 217), 'WalnutVeneer': (139, 90, 60),
    'HazardRed': (230, 57, 70), 'HiVisYellow': (255, 201, 60), 'GoGreen': (46, 196, 182), 'Starlight': (255, 246, 216),
    'StationPanel': (217, 212, 199), 'Regolith': (191, 192, 201), 'EarthSky': (142, 202, 230),
    'DeepSpaceGlass': (20, 23, 46),
}
C = SW

def grey(rgb):
    return round(0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2])

def font(sz):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, sz)
        except OSError:
            pass
    return ImageFont.load_default()

W, H = 1580, 1020
img = Image.new("RGB", (W, H), C['StationPanel'])
d = ImageDraw.Draw(img)
F = font(18); FS = font(13); FB = font(26)

# ------------------------------------------------------------------ locker elevation (wall frame, x along ship, z up)
K = 3.0                       # px per cm
OX, OZ = 60 + 95 * K, 40 + 175 * K   # screen position of wall-frame (x 0, z 0): floor at the bay centre

def P(x, z):
    return (OX + x * K, OZ - z * K)

def rect(x0, z0, x1, z1, fill, outline=None, r=0, width=1):
    a, b = P(x0, z1), P(x1, z0)
    d.rounded_rectangle([a, b], radius=r * K, fill=fill, outline=outline, width=width)

def circ(x, z, r, fill, outline=None, width=1):
    cx, cy = P(x, z)
    d.ellipse([cx - r * K, cy - r * K, cx + r * K, cy + r * K], fill=fill, outline=outline, width=width)

def text(x, z, s, fill, f=FS, anchor="mm"):
    d.text(P(x, z), s, fill=fill, font=f, anchor=anchor)

d.text((20, 10), "F5 repair locker, seen from the cabin (starboard wall, bay y -900, cm)", fill=C['Ink'], font=F)
rect(-100, 0, 100, 172, C['HullCream'])                       # the cream hold wall
d.line([P(-100, 0), P(100, 0)], fill=C['Ink'], width=2)       # floor
for x in (-95, 95):                                           # ribs
    rect(x - 3, 0, x + 3, 172, C['PanelSlate'])
d.line([P(-100, 140), P(100, 140)], fill=C['Regolith'], width=1)
text(-99, 143, "wall turns into the arc at z 140", C['Ink'], FS, "lm")
# header sign on the first arc facet
rect(-55, 145, 55, 167, C['HullCream'], C['PanelSlate'], 4, 3)
circ(-45, 156, 7, C['ShuttleOrange']); circ(-45, 156, 5.2, C['HullCream'])
text(-45, 156, "G", C['Ink'], F)
text(4, 159, "REPAIR KIT", C['Ink'], FB)
text(4, 149.5, "TOOLS ARE COUNTED. (BY GIBBY.)", C['Ink'], FS)
# board
rect(-90, 10, 90, 140, C['PanelSlate'], C['ChromeTrim'], 6, 3)
circ(0, 110, 31, C['HullCream'])                              # cut-out shows the wall
circ(0, 110, 27.5, C['ChromeTrim']); circ(0, 110, 22, C['DeepSpaceGlass'])   # the hold's own porthole
text(0, 110, "porthole", C['Starlight'])
text(-63, 19, "PROPERTY OF", C['HullCream'], font(10)); text(-63, 14.5, "GOPHER SPACELINES", C['HullCream'], font(10))
# plate rack under the porthole: cream back so slate plates read
rect(-35, 14, 35, 74, C['HullCream'], None, 3)
for i, off in enumerate((2, 1, 0)):                            # three plates seen from the front, back one peeks over
    rect(-30 + off, 16 + off * 1.5, 30 + off, 76 + off * 1.5, C['PanelSlate'], C['Ink'], 4)
rect(-30, 16, 30, 76, C['PanelSlate'], C['Ink'], 4)
text(0, 52, "TEMPORARY PATCH", C['HullCream'], FS)
text(0, 47, "WARRANTY VOID IF HIT", C['HullCream'], font(10))
for y in (-25, 25):
    rect(y - 1.5, 39, y + 1.5, 53, C['HiVisYellow'])          # 1.5x carry handles
rect(-37, 10, 37, 16, C['PanelSlate'], C['ChromeTrim'], 1, 2)
text(0, 13, "PATCH PLATES", C['HullCream'], FS)
# left: outlet, reel, welder on two J-hooks with its cream halo
rect(-86, 62, -72, 80, C['HullCream'], C['Ink'], 2)
circ(-79, 74, 3.5, C['ChromeTrim']); circ(-79, 74, 2.6, C['Ink'])
text(-79, 66, "SHIP", C['Ink'], font(10)); text(-79, 63.5, "POWER", C['Ink'], font(10))
circ(-60, 38, 16, C['ChromeTrim']); circ(-60, 38, 13, C['ShuttleOrange']); circ(-60, 38, 4, C['Ink'])
d.arc([P(-73, 51), P(-47, 25)], 200, 320, fill=C['Ink'], width=2)
d.line([P(-79, 70), P(-79, 60), P(-70, 50)], fill=C['ShuttleOrange'], width=4)   # short cable outlet -> reel
def welder(x, z, col=True, halo=False, s=1.0):
    """Side view, tip toward +x. (x, z) = grip pivot."""
    def R(x0, z0, x1, z1, c, r=0):
        rect(x + x0 * s, z + z0 * s, x + x1 * s, z + z1 * s, c, None, r * s)
    h = 1.2 if halo else 0
    body = C['HullCream'] if halo else (C['CabinTeal'] if col else C['Ink'])
    grip = C['HullCream'] if halo else (C['HiVisYellow'] if col else C['Ink'])
    chrome = C['HullCream'] if halo else (C['ChromeTrim'] if col else C['Ink'])
    ink = C['HullCream'] if halo else C['Ink']
    R(-4 - h, -9 - h, 4 + h, 6, grip, 3)                       # grip (tilted in 3D; upright here)
    R(-12 - h, 4 - h, 11 + h, 17 + h, body, 4)                 # appliance body
    if col and not halo:
        R(-12, 9, 11, 11, C['ShuttleOrange'])                  # stripe
        R(-11, 12, -1, 16, C['HullCream'], 1)                  # stencil band
    circ(x + 5 * s, z + 18 * s, (4.5 + h) * s, chrome)         # dial bezel on top
    if col and not halo:
        circ(x + 5 * s, z + 18 * s, 3.6 * s, C['HullCream'])
        d.line([P(x + 5 * s, z + 18 * s), P(x + 7 * s, z + 20 * s)], fill=C['Ink'], width=2)
    pts = [(11, 12), (24, 9), (31, 3)]                         # gooseneck, then the cone
    d.line([P(x + a * s, z + b * s) for a, b in pts], fill=chrome, width=int((4 + 2 * h) * s * K * 0.7))
    tip = [P(x + 31 * s, z + 4.5 * s), P(x + 37 * s, z + 1 * s), P(x + 31 * s, z + 0.5 * s)]
    d.polygon(tip, fill=ink if not col or halo else C['Ink'])
    R(-14 - h, 9 - h, -12, 13 + h, ink)                        # strain relief
welder(-70, 103, halo=True); welder(-70, 103)
for hx in (-80, -58):                                          # J-hooks
    rect(hx - 1, 114, hx + 1, 122, C['ChromeTrim'])
d.line([P(-84, 111), P(-88, 85), P(-79, 80)], fill=C['ShuttleOrange'], width=4)   # cable from the welder to the outlet
# right: wrench, tape with its card, spare welder outline + ON ORDER
def wrench(x, z, col=True, halo=False, ang=90):
    """(x, z) = grip centre; drawn along angle ang (deg), head at +."""
    ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    def at(u, v):
        return P(x + u * ca - v * sa, z + u * sa + v * ca)
    h = 1.2 if halo else 0
    ch = C['HullCream'] if halo else (C['ChromeTrim'] if col else C['Ink'])
    hv = C['HullCream'] if halo else (C['HiVisYellow'] if col else C['Ink'])
    d.polygon([at(-17.5 - h, -1.8 - h), at(17.5 + h, -1.8 - h), at(17.5 + h, 1.8 + h), at(-17.5 - h, 1.8 + h)], fill=ch)
    d.polygon([at(-12, -2.2 - h), at(6, -2.2 - h), at(6, 2.2 + h), at(-12, 2.2 + h)], fill=hv)
    jaw = [at(10, -3.5 - h), at(17.5 + h, -4 - h), at(18 + h, -1.6), at(14, -1.6), at(14, 1.6), at(18 + h, 1.6),
           at(17.5 + h, 4 + h), at(10, 3.5 + h)]
    d.polygon(jaw, fill=ch)
    cx, cy = at(-15, 0)
    rr = (3.4 + h) * K
    d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=ch)
    if col and not halo:
        rr = 1.8 * K
        d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=C['PanelSlate'])
wrench(48, 116, halo=True); wrench(48, 116)
for pz in (104, 128):
    circ(52, pz, 0.9, C['ChromeTrim'])
def tape(x, z, col=True, halo=False, r=7.0):
    h = 1.2 if halo else 0
    circ(x, z, r + h, C['HullCream'] if halo else (C['Regolith'] if col else C['Ink']))
    if not halo:
        circ(x, z, 3.8, C['HiVisYellow'] if col else C['Ink'])
        circ(x, z, 3.3, C['PanelSlate'] if col else C['StationPanel'])
        if col:
            text(x, z - 5.4, "GIBBY-GRIP", C['Ink'], font(8))
tape(74, 122, halo=True); tape(74, 122)
rect(66, 98, 84, 110, C['HullCream'], C['Ink'], 1)
text(75, 106.5, "GIBBY-GRIP", C['Ink'], font(10)); text(75, 102.5, "HOLDS FOR UP TO A MINUTE", C['Ink'], font(7))
text(75, 100, "OR YOUR TAPE BACK", C['Ink'], font(7))
welder(55, 42, halo=True, s=1.0)
rect(51, 30, 79, 40, C['HullCream'], C['Ink'], 1)
rect(49, 38, 54, 41, C['Regolith']); rect(76, 38, 81, 41, C['Regolith'])
text(65, 36.5, "SPARE WELDER", C['Ink'], font(10)); text(65, 32.5, "ON ORDER", C['Ink'], font(12))
# dimension marks
d.text(P(-90, 7), "x +90 (nose end)", fill=C['Ink'], font=FS); d.text(P(62, 7), "x -90 (aft end)", fill=C['Ink'], font=FS)
d.text(P(-99, 10), "z 10", fill=C['Ink'], font=FS, anchor="rm")

# ------------------------------------------------------------------ tools in colour and as silhouettes
X0, Y0 = 700, 80
d.text((X0, 10), "The five tools (side, 1 cm = 3 px; Hi-Vis = where the hand goes)", fill=C['Ink'], font=F)
d.text((X0, 40), "Colour", fill=C['Ink'], font=F)
d.text((X0, 330), "Silhouette test (solid Ink)", fill=C['Ink'], font=F)

def place(fn, sx, sz, **kw):
    global OX, OZ
    ox, oz = OX, OZ
    OX, OZ = sx, sz
    fn(**kw)
    OX, OZ = ox, oz

def plate(col=True):
    rect(-1.35, -30, 1.35, 30, C['PanelSlate'] if col else C['Ink'])       # edge-on: 2.7 with pucks
    for z in (-25, 25):
        rect(-1.35, z - 3, 0.15, z + 3, C['ChromeTrim'] if col else C['Ink'])
    for z in (-7, 7):
        rect(1.35, z - 1, 4.35, z + 1, C['HiVisYellow'] if col else C['Ink'])
    rect(3.35, -7, 4.85, 7, C['HiVisYellow'] if col else C['Ink'])

def plate_front(col=True):
    rect(-30, -30, 30, 30, C['PanelSlate'] if col else C['Ink'], None, 4)
    if col:
        text(0, 6, "TEMPORARY PATCH", C['HullCream'], font(11)); text(0, 1, "WARRANTY VOID IF HIT", C['HullCream'], font(8))
    for y in (-25, 25):
        rect(y - 1.5, -7, y + 1.5, 7, C['HiVisYellow'] if col else C['Ink'])

def extinguisher(col=True):
    o = C['ShuttleOrange'] if col else C['Ink']; ch = C['ChromeTrim'] if col else C['Ink']
    hv = C['HiVisYellow'] if col else C['Ink']; ink = C['Ink']
    rect(-9, -45, 9, -8, o, None, 3)
    d.pieslice([P(-9, -2), P(9, -14)], 180, 360, fill=ch)
    rect(-4, -8, 4, -1, ch, None, 1)
    if col:
        rect(-9, -30, 9, -14, C['HullCream'])
        text(0, -20, "FIRE", C['Ink'], font(16)); text(0, -27, "NOT FOR FUN.", C['Ink'], font(7))
        circ(-5, -4, 3.5, C['ChromeTrim']); circ(-5, -4, 2.8, C['HullCream'])
    rect(-6, 0, 6, 3.2, hv, None, 1.5)                         # carry handle (pivot)
    d.polygon([P(-5, 4), P(7, 6.5), P(7, 4.5), P(-5, 2.5)], fill=hv)   # squeeze lever
    d.line([P(4, -4), P(14, -4), P(18, -10)], fill=ch, width=int(2.4 * K))
    d.polygon([P(17, -8), P(31, -9), P(31, -19), P(17, -12)], fill=ink)  # horn, mouth at +31
    rect(-9.5, -45, 9.5, -43, ch)

place(lambda: plate(True), X0 + 40, 230)
place(lambda: plate_front(True), X0 + 160, 200)
place(lambda: welder(0, 0, col=True), X0 + 330, 230)
place(lambda: wrench(0, 0, col=True, ang=0), X0 + 520, 200)
place(lambda: tape(0, 0, col=True), X0 + 640, 200)
place(lambda: extinguisher(True), X0 + 720, 160)
for name, x in (("plate (edge, front)", X0 + 70), ("welder 45 cm", X0 + 360), ("wrench 35", X0 + 520),
                ("tape r 7", X0 + 640), ("can 50", X0 + 735)):
    d.text((x, 300), name, fill=C['Ink'], font=FS, anchor="mm")
place(lambda: plate(False), X0 + 40, 510)
place(lambda: plate_front(False), X0 + 160, 480)
place(lambda: welder(0, 0, col=False), X0 + 330, 510)
place(lambda: wrench(0, 0, col=False, ang=0), X0 + 520, 480)
place(lambda: tape(0, 0, col=False), X0 + 640, 480)
place(lambda: extinguisher(False), X0 + 720, 440)

# ------------------------------------------------------------------ lenses, foam, zap
Y1 = 600
d.text((X0, Y1), "Board lenses (F3 _Hole blinks; new _HoleHeld is steady) and FX colours", fill=C['Ink'], font=F)
def lens(x, y, mark):
    d.rounded_rectangle([x - 40, y - 40, x + 40, y + 40], 8, fill=C['Ink'])
    d.ellipse([x - 22, y - 22, x + 22, y + 22], outline=C['ChromeTrim'], width=5)
    s = 52
    tri = [(x, y - s * 0.55), (x + s / 2, y + s * 0.33), (x - s / 2, y + s * 0.33)]
    d.polygon(tri, fill=C['HazardRed'])
    if mark == '!':
        d.text((x, y + 4), "!", fill=C['Ink'], font=font(26), anchor="mm")
    else:
        d.rectangle([x - 15, y + 1, x + 15, y + 8], fill=C['Ink'])
lens(X0 + 60, Y1 + 90, '!'); lens(X0 + 180, Y1 + 90, 'tape')
d.text((X0 + 60, Y1 + 145), "_Hole", fill=C['Ink'], font=FS, anchor="mm"); d.text((X0 + 60, Y1 + 162), "leaking, 1 Hz", fill=C['Ink'], font=font(11), anchor="mm")
d.text((X0 + 180, Y1 + 145), "_HoleHeld", fill=C['Ink'], font=FS, anchor="mm"); d.text((X0 + 180, Y1 + 162), "taped / plugged, steady", fill=C['Ink'], font=font(11), anchor="mm")
# foam on cream and on slate
for bx, bg in ((X0 + 300, C['HullCream']), (X0 + 440, C['PanelSlate'])):
    d.rectangle([bx, Y1 + 40, bx + 120, Y1 + 140], fill=bg)
    for i, (px, py, r, c) in enumerate(((30, 50, 18, 'Starlight'), (60, 40, 22, 'EarthSky'), (85, 60, 16, 'Starlight'),
                                         (50, 75, 14, 'EarthSky'), (95, 35, 12, 'Starlight'))):
        x, y = bx + px, Y1 + 30 + py
        pts = [(x + r * math.cos(math.radians(a)), y + r * math.sin(math.radians(a))) for a in range(0, 360, 60)]
        d.polygon(pts, fill=C[c])
        shade = tuple(int(v * 0.72) for v in C[c])
        d.polygon([pts[0], pts[1], pts[2], (x, y)], fill=shade)
d.text((X0 + 430, Y1 + 155), "foam: Starlight + Earth Sky puffs (lit, faceted)", fill=C['Ink'], font=FS, anchor="mm")
# zap bolt with ink backing
def bolt(x, y, s, fill):
    pts = [(0, -12), (5, -3), (1, -2), (6, 12), (-4, 0), (0, -1), (-3, -12)]
    d.polygon([(x + a * s, y + b * s) for a, b in pts], fill=fill)
for bx, bg in ((X0 + 590, C['HullCream']), (X0 + 690, C['PanelSlate'])):
    d.rectangle([bx, Y1 + 40, bx + 90, Y1 + 140], fill=bg)
    bolt(bx + 45, Y1 + 90, 3.4, C['Ink']); bolt(bx + 45, Y1 + 90, 2.4, C['Starlight'])
d.text((X0 + 640, Y1 + 175), "zap: Starlight bolt, Ink backing", fill=C['Ink'], font=FS, anchor="mm")

# ------------------------------------------------------------------ grey values of the swatches used
Y2 = 800
d.text((60, Y2), "Swatches used (grey value 0-255, Rec. 709 luma of the swatch)", fill=C['Ink'], font=F)
names = ['HullCream', 'Starlight', 'ChromeTrim', 'StationPanel', 'HiVisYellow', 'Regolith', 'EarthSky', 'GoGreen',
         'ShuttleOrange', 'CabinTeal', 'WalnutVeneer', 'HazardRed', 'PanelSlate', 'Ink']
for i, n in enumerate(names):
    x = 60 + i * 100
    d.rectangle([x, Y2 + 40, x + 80, Y2 + 120], fill=C[n], outline=C['Ink'])
    d.text((x + 40, Y2 + 135), n, fill=C['Ink'], font=font(11), anchor="mm")
    d.text((x + 40, Y2 + 155), str(grey(C[n])), fill=C['Ink'], font=FS, anchor="mm")
    print(f"{n:14s} {grey(C[n])}")

img.save(OUT)
g = img.convert("L")
g.save(OUT.replace(".png", "_Gray.png"))
print("wrote", OUT)
