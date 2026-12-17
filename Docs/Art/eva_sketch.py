"""Layout sketch for F6, the airlock and outside repairs (art-director, not a game asset).

Draws: the airlock room and the hold-side bays in plan (airlock frame, AF), the exterior from above with the proposed
rail network and the rail-path length to each job, the outside tools in colour and as silhouettes, the lamp sets, and the
grey value of every swatch used. Writes EVA_Sketch.png and EVA_Sketch_Gray.png and prints the grey values.

    python Docs/Art/eva_sketch.py Docs/Art/EVA_Sketch.png
"""
import math, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else "EVA_Sketch.png"
C = {
    'HullCream': (244, 234, 213), 'PanelSlate': (74, 82, 102), 'ShuttleOrange': (255, 122, 47),
    'CabinTeal': (31, 122, 140), 'Ink': (27, 27, 31), 'ChromeTrim': (201, 209, 217), 'WalnutVeneer': (139, 90, 60),
    'HazardRed': (230, 57, 70), 'HiVisYellow': (255, 201, 60), 'GoGreen': (46, 196, 182), 'SignalBlue': (58, 134, 255),
    'Starlight': (255, 246, 216), 'StationPanel': (217, 212, 199), 'Regolith': (191, 192, 201),
    'EarthSky': (142, 202, 230), 'DeepSpace': (20, 23, 46),
}


def grey(rgb):
    return round(0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2])


def font(sz):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, sz)
        except OSError:
            pass
    return ImageFont.load_default()


W, H = 1800, 1250
img = Image.new("RGB", (W, H), C['StationPanel'])
d = ImageDraw.Draw(img)
F, FS, FT, FB = font(18), font(13), font(11), font(24)

# ------------------------------------------------------------------ 1. airlock plan (AF: x along ship to the nose, y into the hold)
K = 0.9
OX, OY = 390, 270          # screen of AF (0, 0); screen x = nose to the LEFT? keep: screen x = -AF X (nose left), screen y = -AF Y (hold up)


def P(x, y):
    return (OX - x * K, OY - y * K)


def box(x0, y0, x1, y1, fill, outline=None, w=1):
    a, b = P(max(x0, x1), max(y0, y1)), P(min(x0, x1), min(y0, y1))
    d.rectangle([a, b], fill=fill, outline=outline, width=w)


d.text((20, 10), "1. Airlock room in plan (AF cm; nose left, hold up)", fill=C['Ink'], font=F)
box(-100, 0, 320, 200, C['Regolith'])                                     # hold floor strip
d.text(P(310, 190), "HOLD (cargo level)", fill=C['Ink'], font=FS)
box(-100, 0, 320, -25, C['HullCream'], C['Ink'])                          # port wall
for rx in (-90, 110, 310):                                                # ribs (world -400, -600, -800)
    box(rx - 6, 0, rx + 6, 12, C['PanelSlate'])
box(-85, -25, 125, -275, C['HullCream'], C['Ink'], 2)                     # room interior
box(-100, -275, 140, -290, C['HullCream'], C['Ink'])                      # outboard wall (blister)
box(-85, -255, 125, -275, C['HiVisYellow'])                               # hazard sill band
for i in range(0, 210, 12):
    x = -85 + i
    d.line([P(x, -255), P(x + 8, -275)], fill=C['Ink'], width=3)
# inner door (stadium seen in plan as a gap with frame)
box(-65, 8, 65, -33, C['PanelSlate'])
box(-50, 8, 50, -33, C['Regolith'])
d.text(P(-55, 30), "INNER DOOR 100 x 200", fill=C['Ink'], font=FT)
# leaf open into the hold, hinged aft (AF -X side)
d.line([P(-55, 4), P(-55 + 98 * math.cos(math.radians(100)), 4 + 98 * math.sin(math.radians(100)))], fill=C['HullCream'], width=6)
# outer hatch on the outboard wall
box(-80, -270, 120, -295, C['Ink'])
d.text(P(110, -300), "OUTER HATCH 200 round (hinged fore, opens out)", fill=C['Ink'], font=FT)
# hold-side cycle twin, EVA station
box(73, 0, 97, 8, C['HiVisYellow'], C['Ink']); d.text(P(70, 20), "CYCLE twin", fill=C['Ink'], font=FT)
box(155, 0, 265, 45, C['WalnutVeneer'], C['Ink'], 2); d.text(P(250, 30), "SUIT LOCKER 1 | 2", fill=C['Starlight'], font=FT)
box(130, 10, 155, 40, C['ShuttleOrange'], C['Ink']); box(265, 10, 290, 40, C['ShuttleOrange'], C['Ink'])
d.text(P(150, 65), "REEL 1", fill=C['Ink'], font=FT); d.text(P(300, 65), "REEL 2", fill=C['Ink'], font=FT)
# room items
box(-85, -230, -75, -260, C['HiVisYellow'], C['Ink']); d.text(P(-90, -215), "CYCLE", fill=C['Ink'], font=FT)
box(-85, -60, -78, -200, C['StationPanel'], C['HazardRed']); d.text(P(-45, -130), "stage 9\nreserved", fill=C['HazardRed'], font=FT)
box(115, -40, 125, -150, C['PanelSlate']); d.text(P(110, -95), "plate rack +\ntool board", fill=C['Ink'], font=FT)
for z in (0, 1):
    cx, cy = P(120, -250 + z * 10)
    d.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=C['HiVisYellow'], outline=C['Ink'])
d.text(P(105, -238), "D-rings", fill=C['Ink'], font=FT)
d.line([P(125, -25), P(125, -250)], fill=C['PanelSlate'], width=3)       # conduit
d.text((20, 585), "AF (0,0) = world (-200, -490, 35); room y -405..-615, 2.5 deep, 2.5 tall", fill=C['Ink'], font=FS)

# ------------------------------------------------------------------ 2. exterior from above with the rail network (HF)
K2 = 0.42
EX, EY = 720, 340          # screen of HF (0,0): x to the right = toward the nose, y up = port


def Q(x, y):
    return (EX + x * K2, EY - (-y) * K2 * -1) if False else (EX + x * K2, EY + y * K2)   # port (-Y) drawn up


d.text((640, 40), "2. Exterior from above (HF cm; nose right, port up) with the proposed rails and path lengths", fill=C['Ink'], font=F)
# wings
for s in (-1, 1):
    d.polygon([Q(300, s * 200), Q(900, s * 200), Q(800, s * 430), Q(650, s * 430)], fill=C['HullCream'], outline=C['Ink'])
    d.rounded_rectangle([Q(670, s * 430 - 22), Q(780, s * 430 + 22)] if s > 0 else [Q(670, s * 430 - 22), Q(780, s * 430 + 22)],
                        radius=8, fill=C['HullCream'], outline=C['ShuttleOrange'], width=3)
# fuselage, nose, fin, blister
d.rectangle([Q(-10, -220), Q(1190, 220)], fill=C['HullCream'], outline=C['Ink'])
d.polygon([Q(1190, -220), Q(1500, -40), Q(1500, 40), Q(1190, 220)], fill=C['HullCream'], outline=C['Ink'])
d.rectangle([Q(-10, -490), Q(230, -220)], fill=C['HullCream'], outline=C['Ink'], width=2)
d.text(Q(10, -470), "AIRLOCK", fill=C['Ink'], font=FT)
d.ellipse([Q(60, -505), Q(160, -480)], fill=C['HiVisYellow'], outline=C['Ink'])
d.polygon([Q(0, -7), Q(400, -7), Q(380, 7), Q(0, 7)], fill=C['ShuttleOrange'])
d.ellipse([Q(1040, -12), Q(1060, 12)], fill=C['ChromeTrim'], outline=C['Ink'])
d.ellipse([Q(-80, -50), Q(-10, 50)], fill=C['ChromeTrim'], outline=C['Ink'])   # nozzle
for xp, yp in ((300, -220), (700, -220), (700, 220)):
    d.rectangle([Q(xp - 60, yp - 10), Q(xp + 60, yp + 10)], fill=C['ShuttleOrange'], outline=C['Ink'])
d.rectangle([Q(-10, 130), Q(0, 170)], fill=C['ShuttleOrange'], outline=C['Ink'])
# rails (Hi-Vis on a slate underline)


def rail(pts):
    d.line([Q(*p) for p in pts], fill=C['PanelSlate'], width=9)
    d.line([Q(*p) for p in pts], fill=C['HiVisYellow'], width=4)


rail([(110, -490), (230, -490), (240, -195)])                 # hatch rail
rail([(240, -195), (1190, -195)])                             # port flank
rail([(10, 195), (1190, 195)])                                # starboard flank
rail([(250, -195), (250, 195)])                               # cross-over hoop (seen from above)
rail([(10, 0), (1050, 0)])                                    # spine
rail([(1190, -230), (1190, 230)])                             # nose ring
rail([(1230, -80), (1230, 80)])                               # windshield sill
rail([(750, -195), (750, -390)]); rail([(750, 195), (750, 390)])   # pod spurs
rail([(10, 0), (-10, 0)]); rail([(10, 195), (-10, 150)])
for (x, y, t) in ((300, -260, "Hold 3.1 m"), (700, -260, "CabinPort 7.1 m"), (700, 260, "CabinStbd 12 m"),
                  (1050, 40, "mast 13 m"), (1250, -150, "nose 12-19.5 m"), (760, -470, "pod P 12 m"),
                  (760, 470, "pod S 17 m"), (-70, 90, "nozzle 8 m"), (-60, 200, "eng. bay 11 m")):
    d.text(Q(x, y), t, fill=C['Ink'], font=FT, anchor="mm")
d.text((660, 560), "Every job under 22 m of rail from the D-ring (editor-operator measures the real paths).", fill=C['Ink'], font=FS)

# ------------------------------------------------------------------ 3. tools, colour and silhouette
Y3 = 620
d.text((20, Y3), "3. Outside tools (colour, then silhouette) and the hull plate edge-on", fill=C['Ink'], font=F)


def mallet(x, y, col=True):
    c = (lambda n: C[n]) if col else (lambda n: C['Ink'])
    d.rectangle([x, y + 60, x + 12, y + 150], fill=c('WalnutVeneer'))
    d.rectangle([x, y + 115, x + 12, y + 150], fill=c('HiVisYellow'))
    d.rounded_rectangle([x - 30, y + 30, x + 42, y + 62], 8, fill=c('WalnutVeneer'))
    d.rectangle([x - 34, y + 30, x - 28, y + 62], fill=c('ChromeTrim')); d.rectangle([x + 40, y + 30, x + 46, y + 62], fill=c('ChromeTrim'))


def rivet_gun(x, y, col=True):
    c = (lambda n: C[n]) if col else (lambda n: C['Ink'])
    d.polygon([(x - 10, y + 72), (x + 6, y + 72), (x + 2, y + 120), (x - 14, y + 118)], fill=c('HiVisYellow'))
    d.ellipse([x - 30, y + 50, x + 50, y + 82], fill=c('ShuttleOrange'))
    for k in range(3):
        d.polygon([(x - 30, y + 66), (x - 50, y + 44 + k * 22), (x - 18, y + 62 + k * 4)], fill=c('ChromeTrim'))
    d.rectangle([x + 50, y + 60, x + 86, y + 72], fill=c('ChromeTrim'))
    d.rectangle([x - 15, y + 42, x + 35, y + 52], fill=c('Ink'))
    d.rounded_rectangle([x + 14, y + 82, x + 38, y + 104], 6, fill=c('Ink'))


def scraper(x, y, col=True):
    c = (lambda n: C[n]) if col else (lambda n: C['Ink'])
    d.rectangle([x, y + 90, x + 140, y + 97], fill=c('ChromeTrim'))
    d.rectangle([x - 20, y + 88, x + 4, y + 99], fill=c('HiVisYellow'))
    d.rectangle([x + 140, y + 60, x + 152, y + 128], fill=c('CabinTeal'))
    d.rectangle([x + 152, y + 60, x + 156, y + 128], fill=c('Ink'))


def prybar(x, y, col=True):
    c = (lambda n: C[n]) if col else (lambda n: C['Ink'])
    d.line([(x, y + 140), (x + 70, y + 40)], fill=c('Ink'), width=8)
    d.line([(x + 6, y + 131), (x + 26, y + 103)], fill=c('HiVisYellow'), width=11)
    d.arc([x + 56, y + 20, x + 90, y + 54], 180, 30, fill=c('Ink'), width=8)
    d.line([(x - 4, y + 146), (x + 2, y + 136)], fill=c('ChromeTrim'), width=8)


def plate_edge(x, y, col=True):
    c = (lambda n: C[n]) if col else (lambda n: C['Ink'])
    d.rectangle([x, y + 20, x + 6, y + 140], fill=c('PanelSlate'))
    d.rectangle([x + 6, y + 55, x + 14, y + 65], fill=c('HiVisYellow')); d.rectangle([x + 6, y + 95, x + 14, y + 105], fill=c('HiVisYellow'))


for col, x0 in ((True, 60), (False, 60 + 900)):
    mallet(x0 + 40, Y3 + 20, col); rivet_gun(x0 + 190, Y3 + 20, col); scraper(x0 + 330, Y3 + 20, col)
    prybar(x0 + 560, Y3 + 20, col); plate_edge(x0 + 700, Y3 + 20, col)
for x, t in ((100, "mallet: Walnut"), (250, "rivet gun: Orange"), (430, "scraper: Teal"), (620, "pry bar: Ink"),
             (770, "hull plate, edge-on")):
    d.text((x, Y3 + 180), t, fill=C['Ink'], font=FS, anchor="mm")
d.text((1350, Y3 + 180), "silhouettes: T, finned ray gun, long stick, hooked J, flat slab", fill=C['Ink'], font=FS, anchor="mm")

# ------------------------------------------------------------------ 4. lamps
Y4 = 840
d.text((20, Y4), "4. Lamps: CYCLE ladder and seal lamps (steady), crew bar (CREW OUT steady, ADRIFT 1 Hz), suit beacon (1 Hz)", fill=C['Ink'], font=F)


def face(x, y, w, h):
    d.rounded_rectangle([x, y, x + w, y + h], 8, fill=C['Ink'], outline=C['ChromeTrim'], width=4)


def tri(x, y, s, fill, mark=True):
    d.polygon([(x, y - s * 0.55), (x + s / 2, y + s * 0.35), (x - s / 2, y + s * 0.35)], fill=fill)
    if mark:
        d.text((x, y + 3), "!", fill=C['Ink'], font=font(int(s * 0.45)), anchor="mm")


face(40, Y4 + 40, 220, 150)
for i, (shape, lit, lab) in enumerate((('c', C['GoGreen'], 'SEALED'), ('b', C['ShuttleOrange'], 'CYCLING'), ('t', C['HazardRed'], 'OPEN'))):
    y = Y4 + 70 + i * 40
    if shape == 'c':
        d.ellipse([70, y - 14, 98, y + 14], fill=lit)
    elif shape == 'b':
        d.rounded_rectangle([66, y - 11, 102, y + 11], 4, fill=lit)
    else:
        tri(84, y, 32, lit)
    d.text((120, y), lab, fill=C['HullCream'], font=FS, anchor="lm")
face(300, Y4 + 40, 220, 150)
d.polygon([(370, Y4 + 85), (400, Y4 + 115), (370, Y4 + 145), (340, Y4 + 115)], fill=C['SignalBlue'])
d.ellipse([363, Y4 + 98, 377, Y4 + 112], fill=C['Ink']); d.ellipse([360, Y4 + 112, 380, Y4 + 132], fill=C['Ink'])
tri(460, Y4 + 112, 48, C['HazardRed'])
d.text((370, Y4 + 170), "CREW OUT", fill=C['HullCream'], font=FT, anchor="mm")
d.text((460, Y4 + 170), "ADRIFT", fill=C['HullCream'], font=FT, anchor="mm")
for x, on in ((600, True), (690, False)):
    d.rectangle([x - 30, Y4 + 140, x + 30, Y4 + 150], fill=C['PanelSlate'])
    tri(x, Y4 + 112, 48, C['HazardRed'] if on else C['Ink'], False)
d.text((645, Y4 + 175), "beacon on / off (Ink)", fill=C['Ink'], font=FS, anchor="mm")
# rail on hull vs on space
for bx, bg, t in ((780, C['HullCream'], "rail on the cream hull"), (1000, C['DeepSpace'], "rail on space")):
    d.rectangle([bx, Y4 + 50, bx + 200, Y4 + 170], fill=bg)
    if bg == C['HullCream']:
        d.rectangle([bx + 10, Y4 + 102, bx + 190, Y4 + 118], fill=C['PanelSlate'])
    d.rectangle([bx + 10, Y4 + 105, bx + 190, Y4 + 115], fill=C['HiVisYellow'])
    for k in (55, 135):
        d.rectangle([bx + k, Y4 + 105, bx + k + 10, Y4 + 115], fill=C['CabinTeal'])
    d.text((bx + 100, Y4 + 185), t, fill=C['Ink'], font=FS, anchor="mm")
# tether twist
for bx, bg in ((1230, C['HullCream']), (1450, C['DeepSpace'])):
    d.rectangle([bx, Y4 + 50, bx + 200, Y4 + 170], fill=bg)
    for k in range(10):
        d.line([(bx + 10 + k * 18, Y4 + 110), (bx + 19 + k * 18, Y4 + 110)], fill=C['ShuttleOrange'], width=7)
        d.line([(bx + 19 + k * 18, Y4 + 110), (bx + 28 + k * 18, Y4 + 110)], fill=C['HullCream'], width=7)
d.text((1440, Y4 + 185), "tether twist on cream and on space", fill=C['Ink'], font=FS, anchor="mm")

# ------------------------------------------------------------------ 5. grey values
Y5 = 1060
d.text((20, Y5), "5. Swatches used (grey value 0-255, Rec. 709 luma)", fill=C['Ink'], font=F)
names = ['HullCream', 'Starlight', 'ChromeTrim', 'StationPanel', 'HiVisYellow', 'Regolith', 'EarthSky', 'GoGreen',
         'ShuttleOrange', 'SignalBlue', 'CabinTeal', 'WalnutVeneer', 'HazardRed', 'PanelSlate', 'Ink', 'DeepSpace']
for i, n in enumerate(names):
    x = 20 + i * 110
    d.rectangle([x, Y5 + 35, x + 90, Y5 + 115], fill=C[n], outline=C['Ink'])
    d.text((x + 45, Y5 + 130), n, fill=C['Ink'], font=FT, anchor="mm")
    d.text((x + 45, Y5 + 150), str(grey(C[n])), fill=C['Ink'], font=FS, anchor="mm")
    print(f"{n:14s} {grey(C[n])}")

img.save(OUT)
img.convert("L").save(OUT.replace(".png", "_Gray.png"))
print("wrote", OUT)
