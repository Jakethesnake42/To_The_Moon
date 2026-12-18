# Top-down layout sketch for Docs/Art/Brief_Stage13_Lounge.md (art-director, 18 Dec 2026).
# World cm (the depot as built in Lvl_CargoRun / Lvl_PassengerRun): image right = world +X (starboard),
# image down = world +Y (aft, away from the ship). Run: python Docs/Art/stage13_lounge_sketch.py
from PIL import Image, ImageDraw, ImageFont
import os

S = 0.4                      # px per cm
X0, Y0 = -1950, -1000        # world origin of the image's top-left corner
W, H = int((750 - X0) * S), int((1550 - Y0) * S)

COL = {
    "bg": "#14172E", "deck": "#4A5266", "rail": "#C9D1D9", "hull": "#F4EAD5", "orange": "#FF7A2F",
    "teal": "#1F7A8C", "ink": "#1B1B1F", "cream": "#F4EAD5", "station": "#D9D4C7", "walnut": "#8B5A3C",
    "red": "#E63946", "yellow": "#FFC93C", "sky": "#8ECAE6", "star": "#FFF6D8", "regolith": "#BFC0C9",
}

img = Image.new("RGB", (W, H), COL["bg"])
d = ImageDraw.Draw(img)
try:
    F = ImageFont.truetype("arial.ttf", 13)
    FS = ImageFont.truetype("arial.ttf", 11)
    FB = ImageFont.truetype("arialbd.ttf", 15)
except OSError:
    F = FS = FB = ImageFont.load_default()


def p(x, y):
    return ((x - X0) * S, (y - Y0) * S)


def box(x1, y1, x2, y2, fill, outline=None, w=1):
    a, b = p(min(x1, x2), min(y1, y2)), p(max(x1, x2), max(y1, y2))
    d.rectangle([a, b], fill=fill, outline=outline, width=w)


def circ(x, y, r, fill, outline=None):
    cx, cy = p(x, y)
    d.ellipse([cx - r * S, cy - r * S, cx + r * S, cy + r * S], fill=fill, outline=outline)


def text(x, y, s, fill="#FFF6D8", font=None, anchor="la"):
    d.text(p(x, y), s, fill=fill, font=font or F, anchor=anchor)


# Ship (hull 4.4 m across, aft face at Y -390), wing span 9 m, pods at X +-310 to Y -320
box(-220, -1000, 220, -390, COL["hull"], COL["ink"])
d.polygon([p(-220, -440), p(-450, -560), p(-450, -640), p(-220, -1000)], fill=COL["hull"], outline=COL["ink"])
d.polygon([p(220, -440), p(450, -560), p(450, -640), p(220, -1000)], fill=COL["hull"], outline=COL["ink"])
for sx in (-310, 310):
    box(sx - 34, -560, sx + 34, -320, COL["regolith"], COL["ink"])
box(-90, -395, 90, -385, COL["orange"])
text(0, -700, "SHIP (aft end)", COL["ink"], FB, "mm")
text(0, -425, "rear door", COL["ink"], FS, "mm")

# Berth deck 8 x 10 m and rails
box(-400, -400, 400, 600, COL["deck"])
box(-410, -400, -400, -190, COL["rail"])
box(-410, 150, -400, 600, COL["rail"])
box(400, -400, 410, 600, COL["rail"])
box(-410, 600, 410, 610, COL["rail"])
box(-405, -400, -205, -390, COL["rail"])
box(205, -400, 405, -390, COL["rail"])
text(250, 560, "berth deck 8 x 10 m", COL["star"], FS, "mm")

# F7 berth: collar walls, pylons, arms (plan view)
for sx in (-1, 1):
    box(sx * 94, -387, sx * 108, -345, COL["station"])
    box(sx * 280, -230, sx * 320, -190, COL["station"], COL["orange"])
    d.line([p(sx * 106, -351), p(sx * 290, -185)], fill=COL["rail"], width=3)
text(0, -330, "F7 collar ring", COL["star"], FS, "mm")
text(300, -170, "pylon", COL["star"], FS, "mm")

# Depot props as built
box(-200, 200, 200, 400, COL["yellow"])
text(0, 300, "DELIVERIES pad", COL["ink"], FS, "mm")
box(285, 230, 355, 370, COL["walnut"])
text(320, 390, "desk", COL["star"], FS, "mm")
box(-390, 172, -350, 428, COL["station"])
text(-345, 300, "depot clock", COL["star"], FS, "lm")
box(-386, 493, -252, 575, COL["orange"])
text(-319, 590, "pump", COL["star"], FS, "mm")
circ(120, -385, 10, COL["orange"])
text(130, -365, "fuel port", COL["star"], FS, "lm")
d.line([p(-319, 534), p(120, -380)], fill=COL["ink"], width=2)
text(30, -150, "hose (12 m)", COL["star"], FS, "lm")

# Shore leave post
circ(-170, -220, 22, COL["orange"], COL["ink"])
text(-125, -230, "SHORE LEAVE POST", COL["orange"], FB, "lm")
text(-125, -205, "(-170, -220)", COL["star"], FS, "lm")

# Lounge shell: outer X -410..-1410, Y -340..860; inner X -430..-1390, Y -320..840 (world)
box(-1410, -340, -410, 860, COL["station"])
box(-1390, -320, -430, 840, COL["teal"])
# Archway gap (world Y -170..130) and jambs
box(-432, -170, -408, 130, COL["teal"])
box(-440, -190, -400, -170, COL["orange"])
box(-440, 130, -400, 150, COL["orange"])
text(-385, 80, "ARCHWAY 3 m (centre -410, -20)", COL["orange"], FB, "lm")
# blade sign over the deck
box(-410, -24, -300, -16, COL["cream"])
# Window on the far wall (world X -1390), Y -220..740
box(-1410, -220, -1394, 740, COL["sky"])
text(-1385, 690, "WINDOW CARD 9.6 m", COL["star"], FS, "lm")
# Telescopes
for i, y in enumerate((-70, 260, 590), 1):
    circ(-1250, y, 30, COL["orange"], COL["ink"])
    text(-1215, y, f"T{i}", COL["star"], FS, "lm")
# Benches (200 along Y, 60 deep)
for i, y in enumerate((-140, 320), 1):
    box(-910, y - 100, -850, y + 100, COL["teal"], COL["cream"], 2)
    text(-840, y, f"B{i}", COL["star"], FS, "lm")
# Vending (100 wide along Y, 80 deep from the near wall)
for i, (y, c) in enumerate(((380, COL["orange"]), (490, COL["teal"]), (600, COL["walnut"])), 1):
    box(-510, y - 50, -430, y + 50, c, COL["ink"])
    text(-520, y, f"V{i}", COL["star"], FS, "rm")
# Photo booth and Gibby board
box(-1010, 740, -900, 840, COL["cream"], COL["orange"], 2)
text(-955, 720, "BOOTH", COL["star"], FS, "mm")
box(-1180, 795, -1060, 805, COL["orange"])
text(-1120, 770, "BE GIBBY", COL["star"], FS, "mm")
# Moon rock display (corner by the window)
circ(-1330, -260, 22, "#71675B", COL["rail"])
# STAFF ONLY door and corridor (world X -435..-595, Y 860..1460)
box(-610, 860, -420, 1475, COL["deck"])
box(-595, 860, -435, 1460, COL["ink"])
box(-570, 840, -460, 862, COL["deck"])
text(-515, 885, "STAFF ONLY", COL["star"], FS, "mm")
for y in (1010, 1110, 1210):
    box(-595, y, -545, y + 80, COL["walnut"])
circ(-470, 910, 14, COL["teal"])
circ(-515, 1120, 8, COL["star"])
circ(-515, 1360, 8, COL["deck"])
text(-660, 1160, "corridor 6 m (dead end)", COL["star"], FS, "rm")
circ(-515, 1400, 10, COL["red"])

# Passenger route (door -> archway -> lounge) and the lounge label
route = [(0, -345), (-60, -200), (-250, -60), (-410, -20), (-600, -20), (-850, 100)]
d.line([p(*q) for q in route], fill=COL["star"], width=2)
text(-900, -260, "GIBBY'S STARVIEW LOUNGE  12 x 10 m", COL["cream"], FB, "mm")
text(-900, 860 + 40, "lounge floor flush with the deck (world Z 35)", COL["star"], FS, "mm")

# Legend
lx, ly = 150, 900
text(lx, ly, "Top-down, world cm (= ShipExt frame:", COL["star"], FS)
text(lx, ly + 40, "world = (HF Y, -400 - HF X, 35 + HF Z))", COL["star"], FS)
text(lx, ly + 80, "right = world +X = starboard", COL["star"], FS)
text(lx, ly + 120, "down = world +Y = aft, away from the ship", COL["star"], FS)
text(lx, ly + 160, "white line: the passengers' walk", COL["star"], FS)
text(lx, ly + 200, "red dot: StaffOnly attraction point", COL["star"], FS)
text(lx, ly + 240, "scale: 1 m = 40 px", COL["star"], FS)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Stage13_Lounge_Sketch.png")
img.save(out)
img.convert("L").save(out.replace(".png", "_Gray.png"))
print(out, img.size)
