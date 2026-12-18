# Sketch for Docs/Art/Brief_Stage11_Blowout.md (art-director, 18 Dec 2026).
# Top: plan of the hold and cabin (HF cm, +X to the right = toward the nose, +Y down = starboard) with the
# 24 grab handles and the SEAL WARNING lamps. Bottom left: the hold's starboard wall, bays 0-400, seen from
# inside (LIFE RING station). Bottom right: the float ring's four stages and the bubble helmet, on space.
# Run: python Docs/Art/stage11_blowout_sketch.py
from PIL import Image, ImageDraw, ImageFont
import math, os

C = {"bg": "#14172E", "cream": "#F4EAD5", "slate": "#4A5266", "orange": "#FF7A2F", "teal": "#1F7A8C",
     "ink": "#1B1B1F", "chrome": "#C9D1D9", "walnut": "#8B5A3C", "red": "#E63946", "hivis": "#FFC93C",
     "star": "#FFF6D8", "regolith": "#BFC0C9", "station": "#D9D4C7", "sky": "#8ECAE6", "green": "#1DB07A"}
W, H = 1500, 1060
img = Image.new("RGB", (W, H), C["bg"])
d = ImageDraw.Draw(img)
_rect, _rrect = d.rectangle, d.rounded_rectangle
def _norm(xy):
    (x0, y0), (x1, y1) = xy
    return [(min(x0, x1), min(y0, y1)), (max(x0, x1), max(y0, y1))]
d.rectangle = lambda xy, **k: _rect(_norm(xy) if isinstance(xy[0], tuple) else xy, **k)
d.rounded_rectangle = lambda xy, **k: _rrect(_norm(xy) if isinstance(xy[0], tuple) else xy, **k)
try:
    F = ImageFont.truetype("arial.ttf", 13); FS = ImageFont.truetype("arial.ttf", 11)
    FB = ImageFont.truetype("arialbd.ttf", 15)
except OSError:
    F = FS = FB = ImageFont.load_default()

# ---------- Plan (HF): X 0..1800 -> px 60..1440 ; Y -220..220 -> py 70..400
def P(x, y):
    return (60 + x * 0.7667, 235 + y * 0.75)
d.text((60, 20), "PLAN (HF cm): hold X 15-1,200, bulkhead A 1,200-1,225, cabin to 1,800. Yellow = grab handle (24). Red triangle = SEAL WARNING.",
       fill=C["star"], font=FB)
d.rectangle([P(0, -200), P(1200, 200)], fill=C["slate"], outline=C["chrome"])
d.rectangle([P(1225, -200), P(1800, 200)], fill=C["teal"], outline=C["chrome"])
d.rectangle([P(1200, -200), P(1225, 200)], fill=C["cream"])
d.rectangle([P(1200, -50), P(1225, 50)], fill=C["bg"])
d.rectangle([P(0, -90), P(15, 90)], fill=C["orange"])
d.text(P(20, -15), "rear door", fill=C["star"], font=FS)
d.text(P(520, -40), "HOLD (the airlock)", fill=C["star"], font=FB)
d.text(P(1400, -40), "CABIN", fill=C["star"], font=FB)
for x in range(0, 1201, 200):
    d.line([P(x, -200), P(x, -188)], fill=C["chrome"], width=3)
    d.line([P(x, 200), P(x, 188)], fill=C["chrome"], width=3)
handles = [(x, s * 188) for x in (200, 800, 1000) for s in (-1, 1)]
handles += [(400, -188), (600, -188), (385, 200), (615, 200)]           # starboard 400/600 move off the rack
handles += [(1170, -200), (1170, 200)]
handles += [(1196, -70), (1196, 70), (1229, -70), (1229, 70)]
handles += [(x, s * 188) for x in (1400, 1600) for s in (-1, 1)] + [(1250, -200), (1250, 200)]
handles += [(11, -112), (11, 112)]
# luggage rack (bay 500 starboard), READY, AFT extinguisher, cabin fixtures
d.rectangle([P(402, 30), P(598, 174)], outline=C["regolith"], width=2)
d.text(P(430, 95), "luggage rack", fill=C["regolith"], font=FS)
d.rectangle([P(142, 178), P(188, 200)], fill=C["orange"])
d.text(P(120, 150), "AFT ext.", fill=C["star"], font=FS)
d.rectangle([P(40, 190), P(50, 200)], fill=C["green"])
d.text(P(25, 165), "READY", fill=C["star"], font=FS)
for (x0, x1, y0, y1, t) in ((1270, 1380, -200, -160, "suit locker"), (1655, 1745, -200, -110, "toilet (res.)"),
                            (1440, 1560, 185, 200, "repair locker")):
    d.rectangle([P(x0, y0), P(x1, y1)], outline=C["regolith"], width=2)
    d.text(P(x0, y0 + (45 if y0 < 0 else -60)), t, fill=C["regolith"], font=FS)
for (x, y) in handles:
    cx, cy = P(x, y)
    d.rectangle([cx - 5, cy - 5, cx + 5, cy + 5], fill=C["hivis"], outline=C["ink"])
d.text((60, 410), f"{len(handles)} handles: hold ribs 200-1,000 (starboard 400 / 600 on the wall at 385 / 615, off the rack) + wall X 1,170 (12); "
       "bulkhead A beside the surround, both faces (4); cabin ribs 1,400 / 1,600 + wall X 1,250 (6); rear door, inside face beside the jambs (2)", fill=C["star"], font=F)
def tri(cx, cy, s, fill):
    d.polygon([(cx, cy - s), (cx - s, cy + s * 0.8), (cx + s, cy + s * 0.8)], fill=fill, outline=C["ink"])
tri(*P(15, 0), 9, C["red"])
tri(*P(40, -200), 6, C["red"])
tri(*P(1228, 88), 6, C["red"])
d.text(P(40, -235), "CYCLE (hold) + tab", fill=C["star"], font=FS)
d.text(P(1040, 115), "CYCLE twin + tab", fill=C["star"], font=FS)
# life ring station
cx, cy = P(300, 182)
d.ellipse([cx - 12, cy - 12, cx + 12, cy + 12], outline=C["hivis"], width=4)
d.text(P(255, 120), "LIFE RING", fill=C["hivis"], font=FS)

# ---------- Elevation: starboard wall X 0..420, Z 0..260 (seen from inside: nose to the right)
ox, oy, s = 60, 930, 1.55
def E(x, z):          # seen from inside the hold, facing starboard: the nose is to the LEFT
    return (ox + (420 - x) * s, oy - z * s)
d.text((60, 470), "HOLD STARBOARD WALL, bays 0-400, from inside (nose to the LEFT, door to the right)", fill=C["star"], font=FB)
d.rectangle([E(0, 0), E(420, 260)], fill=C["cream"])
d.rectangle([E(0, 0), E(420, 60)], fill=C["slate"])
d.rectangle([E(0, 60), E(420, 75)], fill=C["orange"])
d.line([E(0, 150), E(420, 150)], fill=C["regolith"], width=1)
d.text(E(140, 258), "wall arcs in above Z 150", fill=C["ink"], font=FS)
for x in (0, 200, 400):
    d.rectangle([E(x - 4, 0), E(x + 4, 260)], fill=C["slate"])
for x in (100, 300):
    c = E(x, 108); r = 38 * s
    d.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=C["chrome"])
    r2 = 32 * s
    d.ellipse([c[0] - r2, c[1] - r2, c[0] + r2, c[1] + r2], fill=C["bg"])
# READY button (HF X 45, Z 110) and AFT extinguisher bracket (X 142-188, to Z 159)
d.rectangle([E(35, 100), E(55, 120)], fill=C["green"], outline=C["ink"])
d.text(E(60, 96), "READY", fill=C["ink"], font=FS)
d.rectangle([E(150, 8), E(180, 125)], fill=C["orange"], outline=C["ink"])
d.rectangle([E(142, 0), E(188, 159)], outline=C["slate"], width=2)
d.text(E(190, -10), "AFT ext.", fill=C["ink"], font=FS)
# grab handle on rib 200 (plate 10 x 46, sleeve)
d.rectangle([E(195, 117), E(205, 163)], fill=C["slate"], outline=C["ink"])
d.rectangle([E(198, 128), E(202, 152)], fill=C["hivis"])
d.text(E(236, 172), "handle Z 140", fill=C["ink"], font=FS)
# LIFE RING board on the arc facet above the bay-300 porthole: Z 152-264, header 240-264
d.rounded_rectangle([E(258, 264), E(342, 152)], radius=6, fill=C["slate"], outline=C["chrome"])
d.rectangle([E(262, 262), E(338, 240)], fill=C["cream"])
d.text(E(324, 260), "LIFE RING", fill=C["ink"], font=FS)
d.text(E(336, 249), "IN CASE OF PASSENGER", fill=C["ink"], font=ImageFont.truetype("arial.ttf", 8) if FS != F else FS)
c = E(300, 200); ro, ri = 35 * s, 17 * s
d.ellipse([c[0] - ro, c[1] - ro, c[0] + ro, c[1] + ro], fill=C["hivis"], outline=C["ink"])
d.ellipse([c[0] - ri, c[1] - ri, c[0] + ri, c[1] + ri], fill=C["slate"])
for a_ in (45, 135, 225, 315):
    ax, az = 300 + 26 * math.cos(math.radians(a_)), 200 + 26 * math.sin(math.radians(a_))
    p = E(ax, az); d.rectangle([p[0] - 5, p[1] - 9, p[0] + 5, p[1] + 9], fill=C["slate"])
d.rectangle([E(296, 238), E(304, 226)], fill=C["chrome"])
# reel on its wall mount between rib 200 and the porthole
c = E(232, 95); r = 22 * s
d.rectangle([E(217, 80), E(247, 110)], fill=C["slate"])
d.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=C["chrome"], outline=C["ink"], width=2)
d.ellipse([c[0] - 17 * s, c[1] - 17 * s, c[0] + 17 * s, c[1] + 17 * s], fill=C["regolith"])
d.ellipse([c[0] - 6, c[1] - 6, c[0] + 6, c[1] + 6], fill=C["ink"])
d.line([E(232, 95), E(247, 77)], fill=C["slate"], width=4)
p = E(247, 77); d.ellipse([p[0] - 5, p[1] - 5, p[0] + 5, p[1] + 5], fill=C["hivis"])
d.text(E(262, 70), "reel (hold Use)", fill=C["ink"], font=FS)
d.line([E(240, 115), E(270, 175)], fill=C["cream"], width=3)
d.line([E(240, 115), E(270, 175)], fill=C["slate"], width=1)




d.text((60, 960), "Board centre HF (300, +191, 208) = world (191, -700, 243), on the arc facet, tilted 17 deg. Reel centre HF (232, +200, 95) = world (200, -632, 130).", fill=C["star"], font=F)
d.text((60, 978), "The plan's spot HF (180, +190, 110) is the AFT extinguisher bracket (X 142-188, Z to 159), so the station moves to bay 300.", fill=C["star"], font=F)

# ---------- Float ring stages + bubble helmet on space
d.text((780, 470), "FLOAT RING (Full / Half / Low / Flat) + BUBBLE HELMET + beacon, on space", fill=C["star"], font=FB)
for i, (tube, label, t) in enumerate(((12, "Full 45-30 s left", 0), (9, "Half 30-15 s", 1), (6, "Low 15-5 s", 2),
                                      (3, "Flat 5-0 s", 3))):
    cx, cy = 860 + i * 175, 760
    d.ellipse([cx - 22, cy - 150, cx + 22, cy - 106], outline=C["chrome"], width=2, fill=C["bg"])   # helmet
    d.arc([cx - 14, cy - 138, cx - 4, cy - 128], 180, 270, fill=C["star"], width=3)
    d.rectangle([cx - 13, cy - 110, cx + 13, cy - 102], fill=C["cream"])
    d.rounded_rectangle([cx - 15, cy - 102, cx + 15, cy - 20], radius=8, fill=C["regolith"])          # body
    k = 3.0
    ro = (34 + tube) * k / 2.2; ri = max(34 - tube, 28) * k / 2.2
    sag = t * 6
    d.ellipse([cx - ro, cy - 62 - tube * 1.2 + sag, cx + ro, cy - 62 + tube * 1.2 + sag], fill=C["orange"], outline=C["ink"])
    for j in (-1, 1):
        d.rectangle([cx + j * ro * 0.55 - 4, cy - 62 - tube * 1.2 + sag, cx + j * ro * 0.55 + 4, cy - 62 + tube * 1.2 + sag],
                    fill=C["cream"])
    bx, by = cx + ro * 0.7, cy - 62 + sag                     # the whip from the ring's back, leaning more as it empties
    lean = 10 + t * 10
    tx, ty = bx + 70 * math.sin(math.radians(lean)), by - 70 * math.cos(math.radians(lean))
    d.line([(bx, by), (tx, ty)], fill=C["chrome"], width=2)
    tri(tx, ty - 4, 6, C["red"] if i % 2 == 0 else C["ink"])
    d.ellipse([cx - 4, cy - 156, cx + 4, cy - 148], fill=C["cream"])  # the balloon knot
    d.text((cx - 35, cy + 5), label, fill=C["star"], font=F)
d.text((780, 800), "Orange 145 + cream bands 235 on space ~25; the built suit beacon on a chrome whip blinks 1 Hz (off = Ink),",
       fill=C["star"], font=F)
d.text((780, 818), "in step with the HUD chip: 'someone is adrift'. Stages swap at 30 / 15 / 5 s left of the 45 s timer.",
       fill=C["star"], font=F)
d.text((780, 836), "The thrown LIFE RING is Hi-Vis Yellow with slate wraps (a tool); the worn float ring is Shuttle Orange (airline issue).", fill=C["star"], font=F)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Stage11_Blowout_Sketch.png")
img.save(out); img.convert("L").save(out.replace(".png", "_Gray.png"))
print(out, img.size)
