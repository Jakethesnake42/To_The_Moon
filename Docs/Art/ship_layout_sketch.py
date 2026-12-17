"""Layout sketch for the ship layout redesign, stages L1 and L3 (art-director, not a game asset).

Draws: the ship in plan (rooms, doors, what sits on each wall, the damage zones), the side elevation from port with the
drooped nose, the rails and their path lengths, the cockpit in section (eye point, glass, console, board, sightlines) and in
plan (seats, console, hood row, bars, middle zones), the rear view (the door ring, the arch, the pods), the redrawn Hull
Status Board, and the grey value of every swatch used. All positions in HF cm (+X nose, +Y starboard, +Z up).
Writes ShipLayout_Sketch.png and ShipLayout_Sketch_Gray.png.

    python Docs/Art/ship_layout_sketch.py Docs/Art/ShipLayout_Sketch.png
"""
import math, sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else "ShipLayout_Sketch.png"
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


W, H = 1900, 1960
img = Image.new("RGB", (W, H), C['StationPanel'])
d = ImageDraw.Draw(img)
F, FS, FT, FB = font(18), font(13), font(11), font(24)
d.text((20, 6), "Ship layout L1 + L3 (art-director, 17 Dec 2026): HF cm, +X nose, +Y starboard", fill=C['Ink'], font=FB)

# shared shape data -------------------------------------------------------------------------------------------------
TOP = [(1850, 370), (1950, 362), (2050, 300), (2120, 241), (2191, 172), (2275, 100), (2350, 82), (2400, 74), (2450, 66),
       (2500, 57), (2520, 55)]
BOT = [(1850, -20), (2191, -16), (2275, -10), (2350, -4), (2400, 0), (2450, 5), (2500, 10), (2520, 5)]
HW = [(1850, 220), (1950, 220), (2050, 218), (2120, 214), (2191, 206), (2275, 190), (2350, 160), (2400, 125), (2450, 85),
      (2500, 45), (2520, 25)]
ROOF_IN = [(1815, 350), (1950, 350), (2000, 330), (2050, 290), (2120, 222), (2191, 158)]
HW_IN = [(1815, 200), (1950, 200), (2050, 198), (2120, 194), (2191, 186), (2250, 172), (2268, 168)]
TIP = (2520, 30, 25)
GLASS = [(2268, 94), (2191.4, 158.3)]
EYE = (2120, 122)


def tipcap(cx, cz, r, a0, a1, n=10):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cz + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


# ------------------------------------------------------------------------------------------- 1. plan (rooms and walls)
K1, O1 = 0.56, (70, 330)


def p1(x, y):
    return (O1[0] + x * K1, O1[1] + y * K1)


def poly1(pts, fill, outline=None, w=1):
    d.polygon([p1(*p) for p in pts], fill=fill, outline=outline)
    if outline and w > 1:
        d.line([p1(*p) for p in pts] + [p1(*pts[0])], fill=outline, width=w)


def box1(x0, y0, x1, y1, fill, outline=None, w=1):
    a, b = p1(min(x0, x1), min(y0, y1)), p1(max(x0, x1), max(y0, y1))
    d.rectangle([a, b], fill=fill, outline=outline, width=w)


def lab1(x, y, t, col='Ink', f=None):
    d.text(p1(x, y), t, fill=C[col], font=f or FT)


d.text((20, 40), "1. Plan from above (nose right, port up). Rooms, walls, zones (red), L2 items (blue text)", fill=C['Ink'], font=F)
# wings and pods (outside)
for s in (-1, 1):
    poly1([(40, 220 * s), (790, 220 * s), (200, 450 * s), (40, 450 * s)], C['HullCream'], C['Ink'])
    d.line([p1(790, 220 * s), p1(200, 450 * s)], fill=C['ShuttleOrange'], width=4)
    box1(-80, 310 * s - 34, 160, 310 * s + 34, C['HullCream'], C['Ink'], 2)
    box1(-80, 310 * s - 32, -40, 310 * s + 32, C['ChromeTrim'], C['Ink'])
    box1(120, 310 * s - 28, 160, 310 * s + 28, C['ShuttleOrange'], C['Ink'])
    lab1(-60, 310 * s - 8, "POD " + ("P" if s < 0 else "S"))
# hull outline: tube and cone
cone = [(x, -w) for x, w in HW] + [(TIP[0] + 25, 0)] + [(x, w) for x, w in reversed(HW)]
poly1([(-10, -220), (1850, -220)] + cone[1:-1] + [(1850, 220), (-10, 220)], C['HullCream'], C['Ink'], 2)
# interior floor zones
box1(15, -200, 1200, 200, (226, 220, 206))
box1(1225, -200, 1800, 200, (236, 226, 205))
box1(1225, -50, 1800, 50, C['ShuttleOrange'])
poly1([(1815, -200), (1950, -200)] + [(x, -w) for x, w in HW_IN[2:]] + [(x, w) for x, w in reversed(HW_IN[2:])] +
      [(1950, 200), (1815, 200)], (236, 226, 205))
# ribs
for rx in (0, 200, 400, 600, 800, 1000):
    for s in (-1, 1):
        box1(rx - 4, 200 * s, rx + 4, 188 * s, C['PanelSlate'])
for rx in (1400, 1600, 1900):
    for s in (-1, 1):
        box1(rx - 4, 200 * s, rx + 4, 188 * s, C['ChromeTrim'], C['Ink'])
# portholes
for bx in list(range(100, 1200, 200)) + [1300, 1500, 1700]:
    for s in (-1, 1):
        box1(bx - 38, 205 * s, bx + 38, 215 * s, C['ChromeTrim'], C['Ink'])
# bulkheads
box1(0, -220, 15, 220, C['PanelSlate'])
box1(1200, -200, 1225, 200, C['HullCream'], C['Ink'])
box1(1800, -200, 1815, 200, C['HullCream'], C['Ink'])
box1(-2, -90, 17, 90, C['HiVisYellow'], C['Ink'])
lab1(-70, -150, "REAR DOOR 180 (the outer hatch)")
box1(1198, -50, 1227, 50, C['PanelSlate'], C['Ink'])
lab1(1000, 60, "BULKHEAD A,", ); lab1(1000, 85, "inner door 100")
box1(1798, -50, 1817, 50, C['Regolith'], C['Ink'])
d.line([p1(1800, 50), p1(1800, 160)], fill=C['ShuttleOrange'], width=3)
lab1(1820, 120, "BULKHEAD B door"); lab1(1820, 145, "(slides stbd)")
# hold items
for ty in (250, 550, 850):
    for s in (-1, 1):
        d.ellipse([p1(ty - 6, 80 * s - 6), p1(ty + 6, 80 * s + 6)], fill=C['HiVisYellow'], outline=C['Ink'])
lab1(260, 20, "6 tie-downs (as built)")
box1(20, -200, 60, -185, C['ShuttleOrange']); lab1(25, -100, "door ctrls", 'Ink')
box1(20, 150, 60, 200, C['PanelSlate']); lab1(25, 120, "eng bay")
box1(40, 196, 60, 186, C['HiVisYellow']); lab1(70, 160, "READY, AFT ext")
d.text(p1(150, -175), "L2: CYCLE, plate rack, tool board; D-rings on the jambs", fill=C['SignalBlue'], font=FT)
box1(1010, -200, 1190, -188, C['HazardRed']); lab1(930, -182, "HOLD zone (port 1,100)", 'HazardRed')
d.ellipse([p1(844, -86), p1(856, -74)], outline=C['HazardRed'], width=2)
# EVA corner
box1(1270, -200, 1380, -155, C['WalnutVeneer'], C['Ink'], 2); lab1(1275, -140, "SUIT LOCKER", 'Ink')
lab1(1230, -300, "EVA CORNER: locker on the wall, reels on bulkhead A", 'Ink')
for ry in (-150, -94):
    box1(1225, ry - 22, 1250, ry + 22, C['ShuttleOrange'], C['Ink'])
box1(1225, -162, 1231, -80, C['EarthSky'])
lab1(1255, -100, "REEL 1/2, window")
box1(1225, 76, 1232, 100, C['HiVisYellow'], C['Ink']); d.text(p1(1240, 70), "L2 CYCLE twin", fill=C['SignalBlue'], font=FT)
box1(1225, 110, 1235, 195, C['Regolith']); lab1(1240, 150, "stage 9 spot")
# cabin
box1(1410, -200, 1590, -188, C['HazardRed']); lab1(1420, -182, "CABIN PORT", 'HazardRed')
box1(1610, 200, 1790, 188, C['HazardRed']); lab1(1620, 225, "CABIN STBD", 'HazardRed')
box1(1410, 160, 1590, 200, C['CabinTeal'], C['Ink']); lab1(1420, 140, "REPAIR LOCKER", 'Ink')
box1(1610, -200, 1790, -120, None, C['Regolith']); lab1(1620, -118, "toilet (stage 8)")
d.ellipse([p1(1455, -45), p1(1545, 45)], outline=C['PanelSlate'], width=2); lab1(1460, -10, "pillbox hatch")
box1(1785, -150, 1798, -90, C['ShuttleOrange']); lab1(1700, -88, "FORE ext")
# cockpit (plan, simplified)


def deck(x, y):
    return (2210 + x, -y)


cons = [deck(-40, 130), deck(0, 130), deck(40, 95), deck(40, -95), deck(0, -130), deck(-40, -130)]
poly1(cons, C['PanelSlate'], C['Ink'])
box1(2210 - 100, -12, 2210 - 45, 12, C['PanelSlate'], C['Ink'])
for s, col in ((-1, 'ShuttleOrange'), (1, 'CabinTeal')):
    box1(2065, 58 * s - 36, 2139, 58 * s + 36, C[col], C['Ink'])
lab1(2010, -110, "PILOT"); lab1(2010, 100, "CO-PILOT")
box1(2191, -95, 2268, -5, C['EarthSky'], C['Ink']); box1(2191, 5, 2268, 95, C['EarthSky'], C['Ink'])
for s in (-1, 1):
    poly1([(2160, 101 * s), (2230, 101 * s), (2215, 160 * s), (2160, 150 * s)], C['EarthSky'], C['Ink'])
lab1(2290, -30, "glass")
d.text((20, 600), "Cabin = the promise (walnut dado, cream ribs with chrome caps, orange aisle runner); hold = the reality "
       "(slate ribs, tie-downs). Zone plates outside sit at the same X as the panels inside.", fill=C['Ink'], font=FS)

# ------------------------------------------------------------------------------------------- 2. side elevation (port side)
K2, O2 = 0.5, (110, 985)


def p2(x, z):
    return (O2[0] + x * K2, O2[1] - z * K2)


d.text((20, 625), "2. From port: the drooped shuttle nose, wings low, pods under them, rails (yellow) with path lengths from the D-ring",
       fill=C['Ink'], font=F)
prof = [(-10, -20), (-10, 370), (1850, 370)] + TOP[1:] + tipcap(*TIP, 90, -90)[1:] + list(reversed(BOT[1:])) + [(1850, -20)]
d.polygon([p2(*p) for p in prof], fill=C['HullCream'], outline=C['Ink'])
d.polygon([p2(*p) for p in [(400, 370), (120, 590), (0, 590), (-10, 370)]], fill=C['HullCream'], outline=C['Ink'])
d.polygon([p2(*p) for p in [(0, 185), (1850, 185), (2100, 140), (2500, 35), (2480, 50), (2100, 170), (1850, 215), (0, 215),
                            (-10, 215)]], fill=C['ShuttleOrange'])
d.polygon([p2(*p) for p in [(0, 215), (330, 370), (290, 370), (0, 245)]], fill=C['ShuttleOrange'])
d.polygon([p2(*p) for p in [(40, 42), (790, 42), (790, 64), (40, 64)]], fill=C['HullCream'], outline=C['Ink'])
d.line([p2(790, 42), p2(790, 64)], fill=C['ShuttleOrange'], width=4)
d.rectangle([p2(-80, 38), p2(160, -30)], fill=C['HullCream'], outline=C['Ink'], width=2)
d.rectangle([p2(-80, 34), p2(-40, -26)], fill=C['ChromeTrim'], outline=C['Ink'])
d.rectangle([p2(120, 30), p2(160, -22)], fill=C['ShuttleOrange'], outline=C['Ink'])
d.rectangle([p2(60, 52), p2(140, 38)], fill=C['PanelSlate'])
for bx in list(range(100, 1200, 200)) + [1300, 1500, 1700]:
    d.ellipse([p2(bx - 38, 146), p2(bx + 38, 70)], fill=C['ChromeTrim'], outline=C['Ink'])
    d.ellipse([p2(bx - 32, 140), p2(bx + 32, 76)], fill=C['DeepSpace'])
for zx in (1100, 1500):
    d.rectangle([p2(zx - 60, 248), p2(zx + 60, 152)], outline=C['HazardRed'], width=2)
d.polygon([p2(*p) for p in [GLASS[0], GLASS[1], (2191, 172), (2275, 100)]], fill=C['EarthSky'], outline=C['Ink'])
d.rectangle([p2(445, 470), p2(455, 370)], fill=C['ChromeTrim'], outline=C['Ink'])
d.ellipse([p2(425, 510), p2(475, 470)], fill=C['ChromeTrim'], outline=C['Ink'])
d.rectangle([p2(1420, 378), p2(1580, 370)], fill=C['ChromeTrim'], outline=C['Ink'])
d.text(p2(1400, 420), "PILLBOX CAP: FUTURE OPTION", fill=C['Ink'], font=FT)
d.text(p2(300, 262), "GOPHER SPACELINES", fill=C['Ink'], font=FS)
d.text(p2(2060, 60), "GS-112", fill=C['Ink'], font=FS)


def rail2(pts, w=4):
    d.line([p2(*p) for p in pts], fill=C['PanelSlate'], width=w + 5)
    d.line([p2(*p) for p in pts], fill=C['HiVisYellow'], width=w)


rail2([(10, 260), (1840, 260)])                                 # port flank
rail2([(430, 367), (1390, 367)], 3)                             # spine (seen over the top)
rail2([(1840, 260), (1840, 367)])                               # cone ring
rail2([(1840, 260), (2185, 178)])                               # windshield spur
rail2([(-12, 255), (-12, 30)], 3)                               # edge drop (on the aft face, edge-on)
rail2([(430, 260), (430, 367)], 3)                              # cross-over hoop
for x, z, t in ((-60, 300, "door 0"), (60, 80, "pods 5 m"), (300, 285, "mast 9.6"), (1000, 285, "Hold 13.4"),
                (1420, 285, "Cabin P 17.4"), (1300, 395, "pillbox 19"), (1650, 285, "Cabin S 19.4"),
                (2000, 300, "glass 25.1 (26.1 far ring)")):
    d.text(p2(x, z), t, fill=C['Ink'], font=FT)
d.text(p2(2350, 160), "tip Z 30, r 25", fill=C['Ink'], font=FT)
d.line([p2(-120, 0), p2(2600, 0)], fill=C['Regolith'], width=1)
d.text(p2(2560, 10), "floor", fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------------------------- 3. cockpit section
K3, O3 = 1.05, (40, 1430)


def p3(x, z):
    return (O3[0] + (x - 1780) * K3, O3[1] - z * K3)


d.text((20, 1000), "3. Cockpit section on the pilot's line (Y -58): eye, glass, console, board, sightlines", fill=C['Ink'], font=F)
outer = [(1780, 370)] + TOP[1:] + tipcap(*TIP, 90, -90)[1:] + list(reversed(BOT[1:])) + [(1780, -20)]
d.polygon([p3(*p) for p in outer], fill=C['HullCream'], outline=C['Ink'])
inner = [(1815, 0), (1815, 350)] + ROOF_IN[1:] + [GLASS[1], GLASS[0], (2268, 0)]
d.polygon([p3(*p) for p in inner], fill=(236, 226, 205), outline=C['Ink'])
d.line([p3(*GLASS[0]), p3(*GLASS[1])], fill=C['EarthSky'], width=6)
d.rectangle([p3(1800, 350), p3(1815, 0)], fill=C['HullCream'], outline=C['Ink'])
d.rectangle([p3(1801, 200), p3(1814, 0)], fill=C['Regolith'])
d.rectangle([p3(1780, 60), p3(1800, 0)], fill=C['WalnutVeneer'])
dx = lambda x: 2210 + x
console = [(dx(-40), 0), (dx(-40), 60), (dx(-8), 74), (dx(-2), 104), (dx(-11), 106), (dx(40), 96), (dx(40), 0)]
d.polygon([p3(*p) for p in console], fill=C['PanelSlate'], outline=C['Ink'])
d.line([p3(dx(-11), 106), p3(dx(40), 96)], fill=C['HullCream'], width=3)
d.rectangle([p3(2262, 94), p3(2268, 0)], fill=C['PanelSlate'])
seat = [(2065, 0), (2139, 0), (2139, 47), (2085, 47), (2075, 128), (2060, 128), (2065, 47)]
d.polygon([p3(*p) for p in seat], fill=C['ShuttleOrange'], outline=C['Ink'])
d.line([p3(dx(-55), 0), p3(dx(-50), 95)], fill=C['ChromeTrim'], width=4)
d.ellipse([p3(EYE[0] - 4, EYE[1] + 4), p3(EYE[0] + 4, EYE[1] - 4)], fill=C['Ink'])
for ang, col, t in ((0, 'Ink', "level"), (-10.7, 'HazardRed', "-10.7 glare lip"), (27, 'CabinTeal', "+27 glass top"),
                    (36, 'SignalBlue', "board ~36 up")):
    L = 520 if ang != 36 else 75
    x1 = EYE[0] + L * math.cos(math.radians(ang)); z1 = EYE[1] + L * math.sin(math.radians(ang))
    d.line([p3(*EYE), p3(x1, z1)], fill=C[col], width=1)
    d.text(p3(x1 + 4, z1 + 6), t, fill=C[col], font=FT)
bc, bt = (2158, 173), math.radians(30)
b0 = (bc[0] + 17.5 * math.sin(bt), bc[1] - 17.5 * math.cos(bt)); b1 = (bc[0] - 17.5 * math.sin(bt), bc[1] + 17.5 * math.cos(bt))
d.line([p3(*b0), p3(*b1)], fill=C['Ink'], width=7)
d.line([p3(*b1), p3(2150, 194)], fill=C['PanelSlate'], width=4)
d.text(p3(2060, 215), "HULL BOARD (roof wedge)", fill=C['Ink'], font=FT)
d.ellipse([p3(dx(25.7) - 3, 125), p3(dx(25.7) + 3, 119)], outline=C['ShuttleOrange'], width=2)
d.text(p3(2275, 140), "reticle on the pilot's pane", fill=C['ShuttleOrange'], font=FT)
d.text(p3(2330, 40), "nose under the -10 deg line", fill=C['Ink'], font=FT)
d.text(p3(1825, 330), "BULKHEAD B", fill=C['Ink'], font=FT)
d.text(p3(2070, -12), "seat (-108)   console 2,170-2,250", fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------------------------- 4. cockpit plan
K4, O4 = 0.95, (1000, 1240)


def p4(x, y):
    return (O4[0] + (x - 1790) * K4, O4[1] + y * K4)


d.text((960, 1000), "4. Cockpit plan: seats +-58, hood row, bars, middle zones", fill=C['Ink'], font=F)
oc = [(1790, -220)] + [(x, -w) for x, w in HW[1:]] + [(2545, 0)] + [(x, w) for x, w in reversed(HW[1:])] + [(1790, 220)]
d.polygon([p4(*p) for p in oc], fill=C['HullCream'], outline=C['Ink'])
ic = [(1815, -200)] + [(x, -w) for x, w in HW_IN[1:]] + [(x, w) for x, w in reversed(HW_IN[1:])] + [(1815, 200)]
d.polygon([p4(*p) for p in ic], fill=(236, 226, 205), outline=C['Ink'])
d.rectangle([p4(1800, -200), p4(1815, 200)], fill=C['HullCream'], outline=C['Ink'])
d.rectangle([p4(1800, -50), p4(1815, 50)], fill=C['Regolith'])
d.polygon([p4(*deck(*q)) for q in [(-40, 130), (0, 130), (40, 95), (40, -95), (0, -130), (-40, -130)]],
          fill=C['PanelSlate'], outline=C['Ink'])
d.rectangle([p4(2110, -12), p4(2165, 12)], fill=C['PanelSlate'], outline=C['Ink'])
for s, col, t in ((-1, 'ShuttleOrange', "PILOT"), (1, 'CabinTeal', "CO-PILOT")):
    d.rectangle([p4(2065, 58 * s - 36), p4(2139, 58 * s + 36)], fill=C[col], outline=C['Ink'])
    d.text(p4(2068, 58 * s - 8), t, fill=C['Ink'], font=FT)
    d.ellipse([p4(2117, 58 * s - 3), p4(2123, 58 * s + 3)], fill=C['Ink'])
d.rectangle([p4(2191, -95), p4(2268, -5)], fill=C['EarthSky'], outline=C['Ink'])
d.rectangle([p4(2191, 5), p4(2268, 95)], fill=C['EarthSky'], outline=C['Ink'])
d.rectangle([p4(2191, -88), p4(2268, -28)], outline=C['HazardRed'], width=2)
d.text(p4(2272, -70), "pilot middle zone", fill=C['HazardRed'], font=FT)
for hy, r, col, t in ((-117, 11.5, 'HullCream', "FUEL"), (-89, 11.5, 'HullCream', "SPEED"), (-58, 15, 'EarthSky', "BALL"),
                      (0, 15, 'ShuttleOrange', "RADAR"), (36, 11.5, 'HullCream', "HULL"), (72, 13, 'PanelSlate', "blank")):
    d.ellipse([p4(2205 - r, hy - r), p4(2205 + r, hy + r)], fill=C[col], outline=C['Ink'])
d.rectangle([p4(2199, -30), p4(2206, 6)], fill=C['Ink'])
d.rectangle([p4(2199, 11), p4(2206, 29)], fill=C['SignalBlue'])
d.rectangle([p4(2140, -60), p4(2180, 60)], outline=C['Ink'], width=2)
d.line([p4(1830, 0), p4(1830, 120)], fill=C['ShuttleOrange'], width=1)
d.text(p4(1820, -140), "standing room", fill=C['Ink'], font=FT)
d.text((1010, 1458), "Hood row, port to stbd: FUEL, SPEED, BALL (pilot axis) | RADAR | HULL, blank (co-pilot).", fill=C['Ink'], font=FS)
d.text((1010, 1474), "Glare shield: threat bar (Ink) and crew bar (blue) side by side. Open box: the board overhead.", fill=C['Ink'], font=FS)
d.text((1010, 1490), "Pedestal between the seats: THROTTLE and AUTO. Seats 116 apart.", fill=C['Ink'], font=FS)

# ------------------------------------------------------------------------------------------- 5. rear view
K5, O5 = 0.62, (320, 1880)


def p5(y, z):
    return (O5[0] + y * K5, O5[1] - z * K5)


d.text((20, 1500), "5. From behind (port left): the door is home", fill=C['Ink'], font=F)
sec = [(-220, -20 + 30)] + [(-220 * math.cos(math.radians(a)), 150 + 220 * math.sin(math.radians(a))) for a in range(0, 181, 15)] + \
      [(220, 10), (190, -20), (-190, -20)]
sec = [(-220, 150)] + [(-220 * math.cos(math.radians(a)), 150 + 220 * math.sin(math.radians(a))) for a in range(0, 181, 15)] + \
      [(220, 150), (220, 10), (190, -20), (-190, -20), (-220, 10)]
for s in (-1, 1):
    d.polygon([p5(*p) for p in [(220 * s, 42), (450 * s, 66), (450 * s, 74), (220 * s, 64)]], fill=C['HullCream'], outline=C['Ink'])
d.polygon([p5(*p) for p in sec], fill=C['HullCream'], outline=C['Ink'])
d.polygon([p5(*p) for p in [(-7, 370), (7, 370), (5, 590), (-5, 590)]], fill=C['HullCream'], outline=C['Ink'])
for s in (-1, 1):
    d.ellipse([p5(310 * s - 34, 38), p5(310 * s + 34, -30)], fill=C['HullCream'], outline=C['Ink'])
    d.ellipse([p5(310 * s - 26, 30), p5(310 * s + 26, -22)], fill=C['Ink'])
    d.rectangle([p5(310 * s - 4, 52), p5(310 * s + 4, 38)], fill=C['PanelSlate'])
d.rectangle([p5(-102, 242), p5(102, 0)], fill=C['HiVisYellow'])
for i in range(-110, 110, 12):
    d.line([p5(i, 242), p5(i + 12, 230)], fill=C['Ink'], width=3)
    d.line([p5(-102, i + 120), p5(-90, i + 132)], fill=C['Ink'], width=3)
    d.line([p5(90, i + 120), p5(102, i + 132)], fill=C['Ink'], width=3)
d.rectangle([p5(-90, 230), p5(90, 0)], fill=C['PanelSlate'], outline=C['Ink'])
for i in range(22):
    a = i / 21
    yy, zz = (-106 + 212 * a, 246 + (2 if i % 7 == 3 else 0)) if True else (0, 0)
    d.ellipse([p5(yy - 1.5, zz + 1.5), p5(yy + 1.5, zz - 1.5)], fill=C['ChromeTrim'])
d.text(p5(-70, 300), "AIRLOCK / CARGO", fill=C['Ink'], font=FS)
d.polygon([p5(0, 328), p5(8, 318), p5(0, 308), p5(-8, 318)], fill=C['SignalBlue'], outline=C['Ink'])
d.ellipse([p5(-189, 174), p5(-141, 126)], fill=C['ShuttleOrange'], outline=C['Ink'])
d.text(p5(-180, 156), "NEW!", fill=C['Ink'], font=FT)
d.rectangle([p5(108, 180), p5(208, 60)], fill=C['HullCream'], outline=C['HazardRed'], width=2)
d.text(p5(112, 128), "ENG BAY", fill=C['HazardRed'], font=FT)
for pts in ([(-118, 195), (-118, 255), (118, 255), (118, 195)], [(-213, 255), (213, 255)], [(-213, 255), (-213, 30)],
            [(213, 255), (213, 30)]):
    d.line([p5(*p) for p in pts], fill=C['PanelSlate'], width=7)
    d.line([p5(*p) for p in pts], fill=C['HiVisYellow'], width=3)
for y, z in ((-190, 260), (190, 260), (38, 367)):
    d.ellipse([p5(y - 4, z + 4), p5(y + 4, z - 4)], fill=C['HiVisYellow'], outline=C['Ink'])
d.text(p5(-300, 470), "arch, edge drops, flanks (dots)", fill=C['Ink'], font=FT)

# ------------------------------------------------------------------------------------------- 6. board drawing
S6, O6 = 5.2, (1000 + 57 * 5.2 + 20, 1640)


def p6(u, v):
    return (O6[0] + u * S6, O6[1] - v * S6)


d.text((960, 1520), "6. Hull Status Board, redrawn (face 115 x 30, nose up)", fill=C['Ink'], font=F)
d.rounded_rectangle([p6(-60, 17.5), p6(60, -17.5)], radius=6 * S6, fill=C['PanelSlate'])
d.rounded_rectangle([p6(-58.5, 16), p6(58.5, -16)], radius=5 * S6, fill=C['ChromeTrim'])
d.rectangle([p6(-57, 15), p6(57, -15)], fill=C['Ink'])
RG, LW = C['Regolith'], 3
body = [(-7.5, -13.8), (-7.5, 5)] + [(-7.5 * math.cos(math.radians(a)) * (1 - a / 120), 5 + 9.4 * math.sin(math.radians(a)))
                                     for a in range(0, 91, 10)]
body = [(-7.5, -13.8), (-7.5, 5), (-6.6, 8), (-5.0, 10.6), (-3.0, 12.6), (-1.2, 14.0), (0, 14.4), (1.2, 14.0), (3.0, 12.6),
        (5.0, 10.6), (6.6, 8), (7.5, 5), (7.5, -13.8), (-7.5, -13.8)]
d.line([p6(*p) for p in body], fill=RG, width=LW)
for s in (-1, 1):
    d.line([p6(7.5 * s, -2), p6(30 * s, -11), p6(30 * s, -13.5), p6(7.5 * s, -13.5)], fill=RG, width=LW)
    d.rounded_rectangle([p6(16 * s - 2.5, -5.5), p6(16 * s + 2.5, -14.5)] if s > 0 else
                        [p6(-18.5, -5.5), p6(-13.5, -14.5)], radius=2.2 * S6, outline=RG, width=LW)
d.line([p6(-7.5, -0.5), p6(7.5, -0.5)], fill=RG, width=2)
d.line([p6(-7.5, 6.1), p6(7.5, 6.1)], fill=RG, width=2)
d.line([p6(0, -9.5), p6(0, -13.8)], fill=RG, width=LW)
d.line([p6(0, -8.8), p6(3.6, -4.8)], fill=RG, width=LW)
d.arc([p6(3.6 - 3.6, -4.8 + 3.6), p6(3.6 + 3.6, -4.8 - 3.6)], -60, 60, fill=RG, width=LW)


def lens(u, v, kind):
    if kind == 'ok':
        d.ellipse([p6(u - 2.2, v + 2.2), p6(u + 2.2, v - 2.2)], fill=C['GoGreen'], outline=C['ChromeTrim'])
    elif kind == 'dent':
        d.ellipse([p6(u - 2.2, v + 2.2), p6(u + 2.2, v - 2.2)], fill=C['ShuttleOrange'], outline=C['ChromeTrim'])
    else:
        d.polygon([p6(u, v + 3.1), p6(u + 2.7, v - 1.6), p6(u - 2.7, v - 1.6)], fill=C['HazardRed'])
        d.text(p6(u - 0.4, v + 1.8), "!", fill=C['Ink'], font=FS)


for (u, v), k in (((0, 10.8), 'hole'), ((-6.5, 3.8), 'ok'), ((6.5, 3.8), 'dent'), ((-6.5, -4.2), 'ok'), ((0, -12.2), 'ok'),
                  ((-16, -10), 'ok'), ((16, -10), 'hole'), ((3.6, -4.8), 'ok')):
    lens(u, v, k)
d.text(p6(-55, 13), "HULL", fill=C['HullCream'], font=FS); d.text(p6(-55, 8), "STATUS", fill=C['HullCream'], font=FS)
d.text(p6(30, 12), "legend as built", fill=C['Regolith'], font=FT)
d.text((960, 1740), "Min lamp spacing 7.8 cm: CabinPort-Hold 8.0, Antenna-EngineBay 8.2, CabinStbd-Antenna 9.1.",
       fill=C['Ink'], font=FS)
d.text((960, 1758), "Mounted on a roof wedge behind the glass top, face 30 deg down: straight ahead from the cockpit door.",
       fill=C['Ink'], font=FS)

# ------------------------------------------------------------------------------------------- 7. grey values
d.text((960, 1790), "7. Grey (Rec.709): the read pairs", fill=C['Ink'], font=F)
pairs = [('HiVisYellow', 'PanelSlate', "rail on its track / door hazard band"), ('ShuttleOrange', 'CabinTeal', "pilot vs co-pilot cushions"),
         ('ChromeTrim', 'PanelSlate', "porthole ring round its reveal"), ('HullCream', 'DeepSpace', "hull on space")]
for i, (a, b, t) in enumerate(pairs):
    y = 1818 + i * 32
    d.rectangle([960, y, 1000, y + 26], fill=C[a], outline=C['Ink'])
    d.rectangle([1000, y, 1040, y + 26], fill=C[b], outline=C['Ink'])
    d.text((1050, y + 5), "%s %d / %s %d: %s" % (a, grey(C[a]), b, grey(C[b]), t), fill=C['Ink'], font=FS)
used = ['HullCream', 'Starlight', 'ChromeTrim', 'HiVisYellow', 'Regolith', 'EarthSky', 'GoGreen', 'ShuttleOrange', 'SignalBlue',
        'CabinTeal', 'WalnutVeneer', 'HazardRed', 'PanelSlate', 'Ink', 'DeepSpace']
for i, n in enumerate(used):
    x, y = 1560 + (i % 3) * 110, 1818 + (i // 3) * 26
    d.rectangle([x, y, x + 22, y + 20], fill=C[n], outline=C['Ink'])
    d.text((x + 26, y + 3), "%s %d" % (n[:9], grey(C[n])), fill=C['Ink'], font=FT)

img.save(OUT)
img.convert("L").save(OUT.replace(".png", "_Gray.png"))
for n in used:
    print(n, grey(C[n]))
