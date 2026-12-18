"""Stage 13 art: shore leave. Brief: Docs/Art/Brief_Stage13_Lounge.md (+ the sketch Docs/Art/Stage13_Lounge_Sketch.png);
spec: Docs/PassengerExtras_Plan.md section 3, "Stage 13"; style: Docs/ArtStyle.md.

  Gibby's Starview Lounge (HF build, pivot = the HF origin like the depot berth; placed at the ship exterior transform):
    SM_Lounge_Shell_Interior, SM_Lounge_Shell_Exterior, SM_Lounge_Archway (+ blade sign, starburst), SM_Lounge_ArchShutter,
    SM_Lounge_WindowCard, SM_Lounge_WindowGlass, SM_Lounge_Corridor
  the props (own pivots, placed by editor-operator): Telescope, Vending_Fizz / _Snax / _Sundae, PhotoBooth (+ Flash_Off /
    _On), GibbyBoard, Bench, SputnikLamp, MoonRock, Poster_ShoreLeave, HornSpeaker, StaffDoor, CorridorLamp_On / _Off,
    SupplyCrate (+ _MoreNapkins, _Spoons), MopBucket
  the shore leave post: SM_ShoreLeavePost, _HornCap, _Lamp_Off / _On; the flip kit SM_Flip_Card_0.._9 / _Blank / _Slash,
    SM_Flip_Word_Aboard / _SoulsAboard / _Recall / _Blank, SM_Flip_FlapTop; the cabin repeater SM_Cabin_AboardRepeater

Not run on its own: build_first_playable.py exec's this file after build_f7a.py and calls lounge_meshes() before its build
loop, lounge_post_build() after it, lounge_previews() before the FBX export and lounge_renders() at the end. `--only
Lounge` exports this section and renders 41_Lounge.png (+ _Gray). LOUNGE_NORENDER=1 skips the renders;
LOUNGE_LIGHT="<sputnik W>,<world x>" tunes the interior preview light.

Frames. HF as build_ship.py (cm, +X nose, +Y starboard, +Z up, origin on the aft bulkhead's floor centre); Blender is
(x, -y, z) / 100. World (UE, both test levels) = (HF Y, -400 - HF X, 35 + HF Z): the ship exterior transform (0, -400, 35),
yaw -90. A prop at world yaw W sits in Blender at R(0, 0, -(W + 90)). Socket convention: +X out of the face toward the
reader (or the way a stand point faces), +Z up. Sockets quoted in UE local cm flip Blender's Y.
"""

LG = {}                                       # shared data: placements, preview objects, numbers for the checks
LGV = {}
LGC = None
LG_BUDGET = {'SM_Lounge_Shell_Interior': 5000, 'SM_Lounge_Shell_Exterior': 2500, 'SM_Lounge_Archway': 2500,
             'SM_Lounge_ArchShutter': 300, 'SM_Lounge_WindowCard': 1500, 'SM_Lounge_WindowGlass': 60,
             'SM_Lounge_Telescope': 1000, 'SM_Lounge_Vending_Fizz': 1300, 'SM_Lounge_Vending_Snax': 1300,
             'SM_Lounge_Vending_Sundae': 1300, 'SM_Lounge_PhotoBooth': 1800, 'SM_Lounge_PhotoBooth_Flash_Off': 60,
             'SM_Lounge_PhotoBooth_Flash_On': 60, 'SM_Lounge_GibbyBoard': 500, 'SM_Lounge_Bench': 900,
             'SM_Lounge_SputnikLamp': 700, 'SM_Lounge_MoonRock': 400, 'SM_Lounge_Poster_ShoreLeave': 60,
             'SM_Lounge_HornSpeaker': 300, 'SM_Lounge_StaffDoor': 800, 'SM_Lounge_Corridor': 1500,
             'SM_Lounge_CorridorLamp_On': 150, 'SM_Lounge_CorridorLamp_Off': 150, 'SM_Lounge_SupplyCrate': 200,
             'SM_Lounge_SupplyCrate_MoreNapkins': 200, 'SM_Lounge_SupplyCrate_Spoons': 200, 'SM_Lounge_MopBucket': 500,
             'SM_ShoreLeavePost': 2500, 'SM_ShoreLeavePost_HornCap': 200, 'SM_ShoreLeavePost_Lamp_Off': 60,
             'SM_ShoreLeavePost_Lamp_On': 60, 'SM_Flip_FlapTop': 40, 'SM_Cabin_AboardRepeater': 300}

# ---- the shell (HF cm)
X_SHIP_O, X_SHIP_I, X_AFT_I, X_AFT_O = -60.0, -80.0, -1240.0, -1260.0
Y_NEAR_O, Y_NEAR_I, Y_WIN_I, Y_WIN_O = -410.0, -430.0, -1390.0, -1410.0
Y_CARD = -1408.0                              # the painted card's face (glass at -1388: 2 cm into the room, card 20 cm behind)
Y_GLASS = -1388.0
XC, ARCH_W, ARCH_H, BAND = -380.0, 150.0, 270.0, 25.0      # arch centre, inner half width, apex, band width
WIN_X0, WIN_X1, WIN_Z0, WIN_Z1 = -180.0, -1140.0, 70.0, 300.0
MULLIONS = (-420.0, -660.0, -900.0)
DOOR_Y, DOOR_HW, DOOR_H = -515.0, 55.0, 210.0              # the STAFF ONLY opening (110 x 210) in the aft wall
LAMP_XS = (-300.0, -660.0, -1000.0)                        # sputnik lamps (HF X) at HF Y -900, hub Z 285
LAMP_Y, LAMP_Z = -900.0, 285.0
# ---- the blade sign (HF cm): raised to Z 360-520 so it clears the lintel plate (282-322) and the horn speaker on it
BLADE_Z0, BLADE_H, BLADE_OUT = 360.0, 160.0, 110.0
MAST_Y = -414.0
BURST_Z = 550.0
# ---- the corridor (HF cm)
COR_X0, COR_X1 = -1260.0, -1860.0
COR_Y0, COR_Y1 = -435.0, -595.0
COR_H, COR_T = 240.0, 15.0
COR_LAMPS = {'Lamp_1': (-1520.0, -515.0, 238.0), 'Lamp_2': (-1760.0, -515.0, 238.0)}



def lbox(sx, sy, sz, bev=0.0, segs=1):
    """bm_box with a one-segment chamfer by default (the main script's default is 3 segments, about 150 tris a box):
    the lounge's small trims read the same at play distance for a third of the tris."""
    return bm_box(sx, sy, sz, bev, segs)

def zc(y):
    """Interior ceiling height (HF Z) over HF Y: 300 at the near wall's inner face, 380 at the window wall's."""
    return 300.0 + 80.0 * (Y_NEAR_I - y) / (Y_NEAR_I - Y_WIN_I)


def zr(y):
    """Outer roof top (HF Z): 330 at the near wall's outer face, 410 at the window wall's."""
    return 330.0 + 80.0 * (Y_NEAR_O - y) / (Y_NEAR_O - Y_WIN_O)


# ================================================================ helpers (HF cm in, Blender metres out)
def H(x, y, z=0.0):
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def HT(x, y, z=0.0):
    return T(*H(x, y, z))


# face frames keyed by the face's HF normal: drawing x = the reader's right, y = up, z = out of the face
HFACE = {'+X': R(90, 0, 90), '-X': R(90, 0, -90), '+Y': R(90, 0, 0), '-Y': R(90, 0, 180)}
SWAPXY = Matrix(((0, 1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))


def HF_(n, x, y, z):
    return HT(x, y, z) @ HFACE[n]


def hbox(a, x0, x1, y0, y1, z0, z1, sw, mi=0, bev=0.0):
    a.add(lbox(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0, bev), sw,
          mat=HT((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), mat_index=mi)


def hcol(a, x0, x1, y0, y1, z0, z1):
    a.col((abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0), mat=HT((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))


def prof_y(a, pts, y0, y1, sw):
    """HF (x, z) cm polygon (any simple shape) extruded along HF Y from y0 to y1."""
    a.add(bm_profile_y([(x / 100.0, z / 100.0) for x, z in pts], -y0 / 100.0, -y1 / 100.0), sw, mat=Matrix.Identity(4))


def prof_x(a, pts, x0, x1, sw):
    """HF (y, z) cm polygon extruded along HF X from x0 to x1."""
    a.add(bm_profile_y([(-y / 100.0, z / 100.0) for y, z in pts], x0 / 100.0, x1 / 100.0), sw, mat=SWAPXY)


def cmp(pts):
    return [(x / 100.0, y / 100.0) for x, y in pts]


def strip_flat(outer, inner, z=0.0):
    """Single-sided quads (tris where the two lines meet) between two matching polylines, facing +Z."""
    polys = []
    for k in range(len(outer) - 1):
        q = [outer[k], outer[k + 1], inner[k + 1], inner[k]]
        out_ = []
        for p in q:
            if not out_ or (p[0] - out_[-1][0]) ** 2 + (p[1] - out_[-1][1]) ** 2 > 1e-10:
                out_.append(p)
        if len(out_) > 2 and (out_[0][0] - out_[-1][0]) ** 2 + (out_[0][1] - out_[-1][1]) ** 2 < 1e-10:
            out_.pop()
        if len(out_) >= 3:
            polys.append(out_)
    return bm_flat_polys(polys, z)


def stadium(w, h, n=6, cx=0.0, cy=0.0):
    return rrect(w, h, min(w, h) / 2 - 0.0005, n, cx, cy)


def inset(poly, d):
    """A convex CCW polygon moved in by d on every edge."""
    n = len(poly)
    lines = []
    for i in range(n):
        p, q = Vector(poly[i]), Vector(poly[(i + 1) % n])
        e = (q - p).normalized()
        nrm = Vector((-e.y, e.x))                        # inward (left) normal of a CCW polygon
        lines.append((p + nrm * d, e))
    out = []
    for i in range(n):
        (p1, e1), (p2, e2) = lines[i - 1], lines[i]
        den = e1.x * e2.y - e1.y * e2.x
        t = ((p2.x - p1.x) * e2.y - (p2.y - p1.y) * e2.x) / den
        v = p1 + e1 * t
        out.append((v.x, v.y))
    return out


def arch_pts(half, apex, n=24):
    """The parabola z = apex (1 - u^2) over x = XC + half u, u from -1 (aft) to +1 (toward the ship): HF (x, z) cm."""
    return [(XC + half * (-1 + 2 * k / n), apex * (1 - (-1 + 2 * k / n) ** 2)) for k in range(n + 1)]


def place(x, y, z=0.0, yaw_world=0.0):
    """Preview matrix of a prop placed at HF (x, y, z) cm with UE world yaw yaw_world, on the ship layout preview."""
    return SLM @ HT(x, y, z) @ R(0, 0, -(yaw_world + 90.0))


def world_of_hf(x, y, z=0.0):
    return (y, -400.0 - x, 35.0 + z)


def lg_asset(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    return a


# ================================================================ 1. the shell
def _lg_shell():
    a = lg_asset('SM_Lounge_Shell_Interior', "Gibby's Starview Lounge, inside (stage 13 brief section 1): the floor slab (Station Panel, laps the deck from HF Y -400), the Cabin Teal carpet inside a 40 cm Station Panel border with twelve Shuttle Orange boomerangs, the inner halves of the four walls in Hull Cream with a walnut dado 0-90 and an orange stripe 90-105 (2 proud), the archway cut (the band covers its edge), the STAFF ONLY opening (110 x 210) in the aft wall, the window wall with its 9.6 m opening (sill Z 70, head 300), the chrome frame and three mullions, the walnut sill shelf, the sloped Station Panel ceiling (Z 300 near -> 380 window side) and three chrome ceiling roses. HF build, pivot = the HF origin: place at the ship exterior transform (world (0, -400, 35), yaw -90). UCX: floor, near wall either side of the arch + the lintel, ship-end / aft (round the door) / window walls, ceiling.")
    # floor and carpet
    hbox(a, X_SHIP_O, X_AFT_O, -400.0, Y_WIN_O, -20.0, 0.0, 'StationPanel')
    hbox(a, X_SHIP_I - 40, X_AFT_I + 40, Y_NEAR_I - 40, Y_WIN_I + 40, 0.0, 0.3, 'CabinTeal')
    rng = __import__('random').Random(1313)
    spots = [(-200, -600), (-470, -560), (-380, -1000), (-560, -780), (-860, -560), (-470, -1290), (-820, -1300),
             (-1130, -720), (-1150, -1180), (-560, -1180), (-870, -1080), (-1090, -560)]
    for (x, y) in spots:
        polys = []
        for poly in boomerang(0, 0, 0.75):
            polys.append(rot2([(px * 0.53, py) for px, py in poly], rng.uniform(0, 360)))
        a.add(bm_flat_polys(polys, 0.0045), 'ShuttleOrange', mat=HT(x, y))
    LG['boomerangs'] = spots
    # ---- the near (archway) wall, inner half Y -420 .. -430, to Z 310: cut along the band's mid-line
    mid = arch_pts(ARCH_W + BAND / 2, ARCH_H + BAND / 2, 16)
    xa, xb = XC + ARCH_W + BAND / 2, XC - ARCH_W - BAND / 2
    prof_y(a, mid + [(xa, 310.0), (xb, 310.0)], -420.0, Y_NEAR_I, 'HullCream')
    hbox(a, X_SHIP_I, xa, -420.0, Y_NEAR_I, 0.0, 310.0, 'HullCream')
    hbox(a, xb, X_AFT_I, -420.0, Y_NEAR_I, 0.0, 310.0, 'HullCream')
    for x0, x1 in ((X_SHIP_I, XC + ARCH_W + BAND), (XC - ARCH_W - BAND, X_AFT_I)):
        hbox(a, x0, x1, Y_NEAR_I, Y_NEAR_I - 1.5, 0.0, 90.0, 'WalnutVeneer')
        hbox(a, x0, x1, Y_NEAR_I, Y_NEAR_I - 2.0, 90.0, 105.0, 'ShuttleOrange')
    # ---- the ship-end wall, inner half X -70 .. -80, sloped top
    prof_x(a, [(Y_NEAR_I, 0.0), (Y_WIN_I, 0.0), (Y_WIN_I, zc(Y_WIN_I) + 10), (Y_NEAR_I, zc(Y_NEAR_I) + 10)], -70.0, X_SHIP_I, 'HullCream')
    hbox(a, X_SHIP_I, X_SHIP_I - 1.5, Y_NEAR_I, Y_WIN_I, 0.0, 90.0, 'WalnutVeneer')
    hbox(a, X_SHIP_I, X_SHIP_I - 2.0, Y_NEAR_I, Y_WIN_I, 90.0, 105.0, 'ShuttleOrange')
    # ---- the aft wall, inner half X -1240 .. -1250, the STAFF ONLY opening Y -460 .. -570, Z 0 .. 210
    d0, d1 = DOOR_Y + DOOR_HW, DOOR_Y - DOOR_HW
    prof_x(a, [(Y_NEAR_I, 0.0), (d0, 0.0), (d0, zc(d0) + 10), (Y_NEAR_I, zc(Y_NEAR_I) + 10)], X_AFT_I, -1250.0, 'HullCream')
    prof_x(a, [(d1, 0.0), (Y_WIN_I, 0.0), (Y_WIN_I, zc(Y_WIN_I) + 10), (d1, zc(d1) + 10)], X_AFT_I, -1250.0, 'HullCream')
    prof_x(a, [(d0, DOOR_H), (d1, DOOR_H), (d1, zc(d1) + 10), (d0, zc(d0) + 10)], X_AFT_I, -1250.0, 'HullCream')
    for y0, y1 in ((Y_NEAR_I, d0 + 6), (d1 - 6, Y_WIN_I)):
        hbox(a, X_AFT_I, X_AFT_I + 1.5, y0, y1, 0.0, 90.0, 'WalnutVeneer')
        hbox(a, X_AFT_I, X_AFT_I + 2.0, y0, y1, 90.0, 105.0, 'ShuttleOrange')
    # ---- the window wall, body Y -1390 .. -1409.5 round the opening, to Z 390
    yb = -1409.5
    hbox(a, X_SHIP_I, X_AFT_I, Y_WIN_I, yb, 0.0, WIN_Z0, 'HullCream')
    hbox(a, X_SHIP_I, X_AFT_I, Y_WIN_I, yb, WIN_Z1, 390.0, 'HullCream')
    hbox(a, X_SHIP_I, WIN_X0, Y_WIN_I, yb, WIN_Z0, WIN_Z1, 'HullCream')
    hbox(a, WIN_X1, X_AFT_I, Y_WIN_I, yb, WIN_Z0, WIN_Z1, 'HullCream')
    hbox(a, X_SHIP_I, X_AFT_I, Y_WIN_I, Y_WIN_I + 1.5, 0.0, 66.0, 'WalnutVeneer')        # dado under the sill
    for x0, x1 in ((X_SHIP_I, WIN_X0 + 8), (WIN_X1 - 8, X_AFT_I)):                        # beside the window
        hbox(a, x0, x1, Y_WIN_I, Y_WIN_I + 1.5, 66.0, 90.0, 'WalnutVeneer')
        hbox(a, x0, x1, Y_WIN_I, Y_WIN_I + 2.0, 90.0, 105.0, 'ShuttleOrange')
    # window frame (chrome, 8 wide, 4 proud), mullions through the glass plane, walnut sill shelf (Z 63-72, 22 deep)
    hbox(a, WIN_X0 + 8, WIN_X1 - 8, Y_WIN_I + 4, Y_WIN_I, WIN_Z1, WIN_Z1 + 8, 'ChromeTrim')
    for x in (WIN_X0 + 4, WIN_X1 - 4):
        hbox(a, x - 4, x + 4, Y_WIN_I + 4, Y_WIN_I, WIN_Z0, WIN_Z1 + 8, 'ChromeTrim')
    for x in MULLIONS:
        hbox(a, x - 4, x + 4, Y_WIN_I + 4, Y_WIN_I - 6, WIN_Z0, WIN_Z1, 'ChromeTrim')
    hbox(a, WIN_X0 + 8, WIN_X1 - 8, Y_WIN_I + 22, Y_WIN_I - 4, 63.0, 72.0, 'WalnutVeneer')
    # ---- ceiling (sloped slab, Station Panel) and the roses
    prof_x(a, [(Y_NEAR_I, zc(Y_NEAR_I)), (Y_WIN_I, zc(Y_WIN_I)), (Y_WIN_I, zc(Y_WIN_I) + 10), (Y_NEAR_I, zc(Y_NEAR_I) + 10)],
           X_SHIP_I, X_AFT_I, 'StationPanel')
    for x in LAMP_XS:
        a.add(lathe_wind([(0.0, -0.03), (0.09, -0.03), (0.12, -0.015), (0.12, 0.0)], 16), 'ChromeTrim',
              mat=HT(x, LAMP_Y, zc(LAMP_Y) + 0.5), smooth_angle=50)
    # ---- collision (full wall thickness)
    hcol(a, X_SHIP_O, X_AFT_O, -400.0, Y_WIN_O, -20.0, 0.0)
    hcol(a, X_SHIP_O, XC + ARCH_W, Y_NEAR_O, Y_NEAR_I, 0.0, 330.0)
    hcol(a, XC - ARCH_W, X_AFT_O, Y_NEAR_O, Y_NEAR_I, 0.0, 330.0)
    hcol(a, XC + ARCH_W, XC - ARCH_W, Y_NEAR_O, Y_NEAR_I, ARCH_H, 330.0)
    hcol(a, X_SHIP_O, X_SHIP_I, Y_NEAR_I, Y_WIN_O, 0.0, 410.0)
    hcol(a, X_AFT_I, X_AFT_O, Y_NEAR_I, d0, 0.0, 410.0)
    hcol(a, X_AFT_I, X_AFT_O, d1, Y_WIN_O, 0.0, 410.0)
    hcol(a, X_AFT_I, X_AFT_O, d0, d1, DOOR_H, 410.0)
    hcol(a, X_SHIP_I, X_AFT_I, Y_GLASS, Y_WIN_O, 0.0, 410.0)
    hcol(a, WIN_X0 + 8, WIN_X1 - 8, Y_WIN_I + 22, Y_GLASS, 63.0, 72.0)
    ang = math.degrees(math.atan2(zc(Y_WIN_I) - zc(Y_NEAR_I), Y_NEAR_I - Y_WIN_I))
    yc_ = (Y_NEAR_I + Y_WIN_I) / 2
    a.col(((X_SHIP_O - X_AFT_O) / 100.0, (Y_NEAR_O - Y_WIN_O) / 100.0, 0.12),
          mat=HT((X_SHIP_O + X_AFT_O) / 2, yc_, zc(yc_) + 6) @ R(ang, 0, 0))

    e = lg_asset('SM_Lounge_Shell_Exterior', "Gibby's Starview Lounge, outside (brief section 1): the outer halves of the walls in Station Panel with the Shuttle Orange fascia band (30 tall under the roof edge, sloping with it), the archway cut on the near wall, the STAFF ONLY opening on the aft wall (the corridor covers it), the window wall as a solid skin, and the Panel Slate roof (outer top Z 330 near -> 410 window side, 15 cm overhang on the three far sides). The only part the approach needs (with the archway and the corridor). HF build, pivot = the HF origin. No collision: SM_Lounge_Shell_Interior's UCX cover the full wall thickness.", nocol=True)
    # near wall outer half Y -410 .. -420, Station Panel to 300, fascia 300-330
    prof_y(e, mid + [(xa, 300.0), (xb, 300.0)], Y_NEAR_O, -420.0, 'StationPanel')
    hbox(e, X_SHIP_O, xa, Y_NEAR_O, -420.0, 0.0, 300.0, 'StationPanel')
    hbox(e, xb, X_AFT_O, Y_NEAR_O, -420.0, 0.0, 300.0, 'StationPanel')
    hbox(e, X_SHIP_O, X_AFT_O, Y_NEAR_O, -420.0, 300.0, 330.0, 'ShuttleOrange')
    # ship-end wall outer half X -60 .. -70
    prof_x(e, [(Y_NEAR_O, 0.0), (Y_WIN_O, 0.0), (Y_WIN_O, zr(Y_WIN_O) - 30), (Y_NEAR_O, zr(Y_NEAR_O) - 30)], X_SHIP_O, -70.0, 'StationPanel')
    prof_x(e, [(Y_NEAR_O, zr(Y_NEAR_O) - 30), (Y_WIN_O, zr(Y_WIN_O) - 30), (Y_WIN_O, zr(Y_WIN_O)), (Y_NEAR_O, zr(Y_NEAR_O))], X_SHIP_O, -70.0, 'ShuttleOrange')
    # aft wall outer half X -1250 .. -1260, with the opening
    prof_x(e, [(Y_NEAR_O, 0.0), (d0, 0.0), (d0, zr(d0) - 30), (Y_NEAR_O, zr(Y_NEAR_O) - 30)], -1250.0, X_AFT_O, 'StationPanel')
    prof_x(e, [(d1, 0.0), (Y_WIN_O, 0.0), (Y_WIN_O, zr(Y_WIN_O) - 30), (d1, zr(d1) - 30)], -1250.0, X_AFT_O, 'StationPanel')
    prof_x(e, [(d0, DOOR_H), (d1, DOOR_H), (d1, zr(d1) - 30), (d0, zr(d0) - 30)], -1250.0, X_AFT_O, 'StationPanel')
    prof_x(e, [(Y_NEAR_O, zr(Y_NEAR_O) - 30), (Y_WIN_O, zr(Y_WIN_O) - 30), (Y_WIN_O, zr(Y_WIN_O)), (Y_NEAR_O, zr(Y_NEAR_O))], -1250.0, X_AFT_O, 'ShuttleOrange')
    # window wall skin (the card closes the opening from inside)
    hbox(e, X_SHIP_O, X_AFT_O, -1409.5, Y_WIN_O, 0.0, 380.0, 'StationPanel')
    hbox(e, X_SHIP_O, X_AFT_O, -1409.5, Y_WIN_O, 380.0, 410.0, 'ShuttleOrange')
    # roof: Panel Slate, 8 thick, overhang 15 on the ship-end, aft and window sides (none over the deck: the lintel horn)
    y_r0, y_r1 = Y_NEAR_O, Y_WIN_O - 15
    prof_x(e, [(y_r0, zr(y_r0) - 8), (y_r1, zr(y_r1) - 8), (y_r1, zr(y_r1)), (y_r0, zr(y_r0))], X_SHIP_O + 15, X_AFT_O - 15, 'PanelSlate')
    LG['xa_xb'] = (xa, xb)


# ================================================================ 2. the archway, blade sign, starburst; the shutter
BLADE_POLY = [(0.0, 0.0), (95.0, 0.0), (BLADE_OUT, 80.0), (95.0, BLADE_H), (0.0, BLADE_H)]      # (out, up) cm, CCW


def _blade_m():
    """Blade frame: local x = out over the deck (HF +Y), local y = up, local z = HF +X (thickness); origin at the wall
    face (HF Y -410), HF X -380, Z BLADE_Z0."""
    return HT(XC, Y_NEAR_O, BLADE_Z0) @ Matrix(((0, 0, 1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))


def _lg_archway():
    a = lg_asset('SM_Lounge_Archway', "The lounge's archway (brief section 2): a Shuttle Orange parabola 300 wide at the floor (HF X -230 .. -530), apex 270, the band 25 wide and 50 deep (15 proud of both wall faces) with 2 cm chrome edge strips on both outer edges; the lintel plate on the deck side (200 x 40, Z 282-322, Hull Cream with a Panel Slate lip): RETURN AT THE HORN / (WE MEAN IT); the double-sided blade sign over the deck (HF X -380, out from Y -410 to -300, Z 360-520: raised 60 cm from the brief so it clears the lintel and its horn) on a chrome mast from the roof edge, boomerang outline (chrome edge, orange border 6), GIBBY'S / STAR / VIEW / LOUNGE in Ink on cream under a G badge on both faces; the starburst at Z 550 (eight chrome spikes round a Starlight_Glow ball, steady). Slot 0 on MI_Palette_Lamp (only the ball is a glow cell). HF build, pivot = the HF origin. Socket HornSpeaker_Out (the lintel top, +X toward the deck). UCX: the two jamb feet, the lintel block.")
    F = HT(0, -420.0, 0) @ HFACE['+Y']            # drawing (HF X, Z) in metres, z out toward the deck (HF +Y)
    inner = cmp(arch_pts(ARCH_W, ARCH_H, 24))
    outer = cmp(arch_pts(ARCH_W + BAND, ARCH_H + BAND, 24))
    a.add(bm_band(outer, inner, -0.25, 0.25), 'ShuttleOrange', mat=F, smooth_angle=35)
    edge = cmp(arch_pts(ARCH_W + BAND - 2.0, ARCH_H + BAND - 2.0, 24))
    a.add(strip_flat(outer, edge, 0.2515), 'ChromeTrim', mat=F, **FLAT)
    a.add(strip_flat(outer, edge, 0.2515), 'ChromeTrim', mat=F @ Matrix.Diagonal((1, 1, -1, 1)), **FLAT)
    # lintel block (deck face at Y -391), lip on top
    hbox(a, XC + 100, XC - 100, -391.0, Y_NEAR_O, 282.0, 322.0, 'HullCream')
    hbox(a, XC + 102, XC - 102, -389.0, Y_NEAR_O, 320.0, 324.0, 'PanelSlate')
    LF = HF_('+Y', XC, -391.0, 0.0)
    text(a, 'RETURN AT THE HORN', 0.08, 'Ink', LF, 0.0, 3.07, 0.001, max_w=1.88)
    text(a, '(WE MEAN IT)', 0.03, 'Ink', LF, 0.0, 2.905, 0.001, max_w=1.0)
    a.socket('HornSpeaker_Out', mat=HT(XC, Y_NEAR_O, 324.0) @ R(0, 0, -90))
    # mast (chrome tube r 4 on the near wall's top, Z 330 .. 544), blade brackets, a stay
    a.add(bm_cyl(0.04, (544.0 - 330.0) / 100, 10), 'ChromeTrim', mat=HT(XC, MAST_Y, (544.0 + 330.0) / 2))
    for z in (BLADE_Z0 + 18, BLADE_Z0 + BLADE_H - 18):
        a.add(lbox(0.16, 0.14, 0.05, 0.01), 'ChromeTrim', mat=HT(XC, MAST_Y + 6, z))
    p0 = tuple(H(XC, -330.0, BLADE_Z0 + BLADE_H - 6))
    p1 = tuple(H(XC, MAST_Y, 536.0))
    cord(a, [p0, p1], 0.012, 'ChromeTrim', 6)
    # the blade: chrome edge (full outline, 12 thick), orange border (in 2, 12.4), cream panel (in 8, 12.8)
    B = _blade_m()
    a.add(bm_prism(cmp(BLADE_POLY), -0.06, 0.06), 'ChromeTrim', mat=B, **FLAT)
    a.add(bm_prism(cmp(inset(BLADE_POLY, 2.0)), -0.062, 0.062), 'ShuttleOrange', mat=B, **FLAT)
    a.add(bm_prism(cmp(inset(BLADE_POLY, 8.0)), -0.064, 0.064), 'HullCream', mat=B, **FLAT)
    oc = 50.0
    for nrm, sx in (('+X', 1), ('-X', -1)):
        def fr(h):
            return HF_(nrm, XC + sx * 6.45, Y_NEAR_O + oc, BLADE_Z0 + h)
        badge(a, 0.12, fr(139.0))
        text(a, "GIBBY'S", 0.12, 'Ink', fr(116.0), 0, 0, 0, max_w=0.80)
        text(a, 'STAR', 0.24, 'Ink', fr(89.0), 0, 0, 0, max_w=0.80)
        text(a, 'VIEW', 0.24, 'Ink', fr(59.0), 0, 0, 0, max_w=0.80)
        text(a, 'LOUNGE', 0.16, 'Ink', fr(29.0), 0, 0, 0, max_w=0.80)
    # the starburst on the mast top
    BC = H(XC, MAST_Y, BURST_Z)
    a.add(bm_sphere(0.06, 10, 6), 'Starlight_Glow', mat=T(*BC))
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                d = Vector((sx, sy, sz)).normalized()
                m_, L_ = along(tuple(BC + d * 0.05), tuple(BC + d * 0.30))
                a.add(bm_cyl(0.022, L_, 5, r2=0.002), 'ChromeTrim', mat=m_)
    # collision: the jamb feet (the band's 15 cm either side of the wall), the lintel block
    for x0, x1 in ((XC + ARCH_W + BAND, XC + ARCH_W - 2), (XC - ARCH_W + 2, XC - ARCH_W - BAND)):
        hcol(a, x0, x1, -395.0, -445.0, 0.0, 120.0)
    hcol(a, XC + 100, XC - 100, -391.0, Y_NEAR_O, 282.0, 322.0)
    LG['blade_m'] = B

    s = lg_asset('SM_Lounge_ArchShutter', "LOUNGE CLOSED shutter (brief section 2): a Panel Slate roll-down panel cut to the arch's inner parabola, 4 thick, hung 10 cm inside the arch from its deck face (HF Y -405 .. -409), Ink grooves every 10 cm on the deck face, a Hull Cream card at eye height: LOUNGE CLOSED / PASSENGER RUNS ONLY. Shown (with collision) on runs with no Shore Leave phase; hidden (no collision) on passenger and mixed runs. HF build, pivot = the HF origin. UCX: one box filling the opening.")
    sp = arch_pts(ARCH_W - 0.5, ARCH_H - 0.5, 24)
    prof_y(s, sp, -405.0, -409.0, 'PanelSlate')
    SF = HF_('+Y', 0, -405.0, 0)
    grooves = []
    for k in range(1, 27):
        z = 10.0 * k
        if z + 0.4 > ARCH_H - 6:
            break
        hw = (ARCH_W - 3) * math.sqrt(max(0.0, 1 - (z + 0.4) / (ARCH_H - 0.5)))
        if hw < 4:
            break
        grooves.append([(XC - hw, z - 0.4), (XC + hw, z - 0.4), (XC + hw, z + 0.4), (XC - hw, z + 0.4)])
    s.add(bm_flat_polys([cmp(g) for g in grooves], 0.001), 'Ink', mat=SF, **FLAT)
    hbox(s, XC + 45, XC - 45, -404.6, -405.0, 135.0, 165.0, 'HullCream')
    CF = HF_('+Y', XC, -404.6, 0)
    text(s, 'LOUNGE CLOSED', 0.10, 'Ink', CF, 0, 1.545, 0.001, max_w=0.84, res=1)
    text(s, 'PASSENGER RUNS ONLY', 0.03, 'Ink', CF, 0, 1.415, 0.001, max_w=0.80, res=1)
    hcol(s, XC + ARCH_W, XC - ARCH_W, -405.0, -409.0, 0.0, ARCH_H)


# ================================================================ 3. the window card and the glass
def _ring_pts(t0, t1, a_, b_, n, cx, cz, tilt):
    c, s_ = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
    out = []
    for k in range(n + 1):
        t = t0 + (t1 - t0) * k / n
        x, z = a_ * math.cos(t), b_ * math.sin(t)
        out.append((cx + x * c - z * s_, cz + x * s_ + z * c))
    return out


PLANET = (-800.0, 195.0, 75.0)
RING = (115.0, 23.0, 12.0)          # semi-axes and tilt
MOON = (-380.0, 250.0, 18.0)


def _lg_window():
    a = lg_asset('SM_Lounge_WindowCard', "The view (brief section 3): a flat painted backdrop 20 cm behind the glass (face at HF Y -1408), all geometry, matte: an Ink night sky, about sixty Starlight four-point sparkles (more toward the top), a 60s poster planet (Earth Sky disc r 75 at HF X -800, Z 195, a Cabin Teal crescent shadow lower right, three wavy Starlight cloud bands), a Sunset Haze ring 230 x 46 tilted 12 deg with an orange inner stripe (behind the planet's top, in front of its bottom), a Regolith moon with three Rock Dust craters; the gags: a Regolith tape seam down HF X -540, the top aft corner curling 35 deg toward the glass to show plywood with BACKDROP / 2 OF 2, and a chrome plaque on the sill front ACTUAL VIEW MAY VARY. HF build, pivot = the HF origin. No collision (the shell's window UCX).", nocol=True)
    F = HT(0, Y_CARD, 0) @ HFACE['+Y']           # drawing (HF X, Z) metres; z toward the room
    x0, x1, z0, z1 = WIN_X0 + 4, WIN_X1 - 4, WIN_Z0 - 4, WIN_Z1 + 4
    fold_a, fold_b = (-1096.0, z1), (x1, 256.0)
    card = [(x0, z0), (x1, z0), fold_b, fold_a, (x0, z1)]
    # the sky ground: Ink, from the face back 1.5 cm (corner cut where the card curls)
    a.add(bm_extrude(cmp(card), -0.015, 0.0), 'Ink', mat=F, **FLAT)
    # plywood behind the curl, with the stencil
    a.add(bm_flat_polys([cmp([fold_a, (x1, z1), fold_b])], -0.0148), 'WalnutVeneer', mat=F, **FLAT)
    text(a, 'BACKDROP', 0.03, 'Ink', F, -11.24, 2.915, -0.0145, max_w=0.28, res=1)
    text(a, '2 OF 2', 0.03, 'Ink', F, -11.28, 2.845, -0.0145, max_w=0.21, res=1)
    # the curl: the corner triangle folded 35 deg about the fold line toward the glass (front Ink, back plywood)
    P0 = Vector((fold_a[0] / 100, fold_a[1] / 100, 0.0))
    ax = (Vector((fold_b[0] / 100, fold_b[1] / 100, 0.0)) - P0).normalized()
    corner = Vector((x1 / 100, z1 / 100, 0.0))
    for sgn in (1, -1):
        Mf = T(*P0) @ Matrix.Rotation(math.radians(35 * sgn), 4, ax) @ T(*(-P0))
        if (Mf @ corner).z > 0:
            break
    tri = [(fold_a[0] / 100, fold_a[1] / 100), (x1 / 100, z1 / 100), (fold_b[0] / 100, fold_b[1] / 100)]
    a.add(bm_flat_polys([tri], 0.0005), 'Ink', mat=F @ Mf, **FLAT)
    a.add(bm_flat_polys([tri], -0.0005), 'WalnutVeneer', mat=F @ Mf @ Matrix.Diagonal((1, 1, -1, 1)), **FLAT)
    LG['curl_corner'] = F @ Mf @ corner
    # stars: two crossed rhombi each, 3-9 cm, more toward the top, clear of the planet, ring, moon, seam and the curl
    rng = __import__('random').Random(2026)
    stars, tries = [], 0
    px, pz, pr = PLANET
    while len(stars) < 60 and tries < 5000:
        tries += 1
        x = rng.uniform(WIN_X0 - 2, WIN_X1 + 2)
        z = WIN_Z0 + (WIN_Z1 - WIN_Z0) * math.sqrt(rng.random())
        s_ = rng.uniform(3.0, 9.0)
        if ((x - px) / (RING[0] + 18)) ** 2 + ((z - pz) / (pr + 12)) ** 2 < 1.0:
            continue
        if math.hypot(x - MOON[0], z - MOON[1]) < MOON[2] + 8 or abs(x + 540) < 8 + s_:
            continue
        if x < -1085 and z > 245:
            continue
        if any(math.hypot(x - sx_, z - sz_) < 12 for sx_, sz_, _ in stars):
            continue
        stars.append((x, z, s_))
    polys = []
    for x, z, s_ in stars:
        r_ = s_ / 2
        polys.append(cmp([(x - r_, z), (x, z - 0.22 * r_), (x + r_, z), (x, z + 0.22 * r_)]))
        polys.append(cmp([(x, z - r_), (x + 0.22 * r_, z), (x, z + r_), (x - 0.22 * r_, z)]))
    a.add(bm_flat_polys(polys, 0.001), 'Starlight', mat=F, **FLAT)
    LG['stars'] = len(stars)
    # the ring's back half (behind the planet), the planet, its clouds and shadow, the ring's front half
    ra, rb, rt = RING

    def ring_half(t0, t1, z):
        o = cmp(_ring_pts(t0, t1, ra, rb, 16, px, pz, rt))
        m_ = cmp(_ring_pts(t0, t1, ra - 6, rb - 2.6, 16, px, pz, rt))
        i_ = cmp(_ring_pts(t0, t1, ra - 9, rb - 4, 16, px, pz, rt))
        a.add(strip_flat(o, m_, z), 'SunsetHaze', mat=F, **FLAT)
        a.add(strip_flat(m_, i_, z + 0.0002), 'ShuttleOrange', mat=F, **FLAT)
    ring_half(0.0, math.pi, 0.002)
    a.add(bm_flat_polys([cmp(ngon(pr, 32, px, pz))], 0.003), 'EarthSky', mat=F, **FLAT)
    for dz, amp, w in ((35.0, 3.0, 5.0), (5.0, 2.5, 6.0), (-30.0, 3.0, 5.0)):
        hw = math.sqrt(max(0.0, pr * pr - dz * dz)) - 7
        top, bot = [], []
        for k in range(13):
            x = px - hw + 2 * hw * k / 12
            zz = pz + dz + amp * math.sin(2 * math.pi * 1.5 * k / 12 + dz)
            top.append((x, zz + w / 2)); bot.append((x, zz - w / 2))
        a.add(strip_flat(cmp(top), cmp(bot), 0.0035), 'Starlight', mat=F, **FLAT)
    # crescent shadow: the planet's lower right outside a twin disc moved 18 cm up-left
    u = Vector((-math.cos(math.radians(45)), math.sin(math.radians(45))))
    c2 = Vector((px, pz)) + u * 18.0
    al = math.degrees(math.acos(18.0 / (2 * pr)))
    th_u = math.degrees(math.atan2(u.y, u.x))
    o_arc, i_arc = [], []
    n_ = 14
    for k in range(n_ + 1):
        t = math.radians(th_u + al + (360 - 2 * al) * k / n_)
        o_arc.append((px + pr * math.cos(t), pz + pr * math.sin(t)))
    p_a, p_b = Vector(o_arc[0]), Vector(o_arc[-1])
    ta = math.atan2(p_a.y - c2.y, p_a.x - c2.x)
    tb = math.atan2(p_b.y - c2.y, p_b.x - c2.x)
    while tb < ta:
        tb += 2 * math.pi
    for k in range(n_ + 1):
        t = ta + (tb - ta) * k / n_
        i_arc.append((c2.x + pr * math.cos(t), c2.y + pr * math.sin(t)))
    if math.hypot(i_arc[n_ // 2][0] - px, i_arc[n_ // 2][1] - pz) > pr:   # took the far arc: go the other way round
        ta2 = ta + 2 * math.pi
        i_arc = [(c2.x + pr * math.cos(ta2 + (tb - ta2) * k / n_), c2.y + pr * math.sin(ta2 + (tb - ta2) * k / n_)) for k in range(n_ + 1)]
    a.add(strip_flat(cmp(o_arc), cmp(i_arc), 0.004), 'CabinTeal', mat=F, **FLAT)
    ring_half(math.pi, 2 * math.pi, 0.006)
    LG['ring_pt'] = _ring_pts(math.pi * 1.06, math.pi * 1.06, ra - 3, rb - 1.3, 1, px, pz, rt)[0]
    # the moon
    mx, mz, mr = MOON
    a.add(bm_flat_polys([cmp(ngon(mr, 16, mx, mz))], 0.003), 'Regolith', mat=F, **FLAT)
    a.add(bm_flat_polys([cmp(ngon(r_, 8, mx + dx, mz + dz)) for dx, dz, r_ in ((-6, 5, 4.5), (6, -4, 3.5), (3, 9, 2.5))], 0.004),
          'RockDust', mat=F, **FLAT)
    # the tape seam (6 wide, full height, 2 mm proud)
    rag = [(-543.0, z0), (-541.0, z0 + 1.5), (-539.5, z0), (-537.0, z0 + 1.0)]
    seam = rag + [(-537.0 + 0.4 * math.sin(k * 1.7), z0 + (z1 - z0) * k / 8) for k in range(1, 8)] + \
        [(-537.0, z1 - 1.0), (-539.0, z1), (-541.0, z1 - 1.5), (-543.0, z1)] + \
        [(-543.0 + 0.4 * math.sin(k * 2.3), z0 + (z1 - z0) * k / 8) for k in range(7, 0, -1)]
    a.add(bm_flat_tri([cmp(seam)], 0.002), 'Regolith', mat=F, **FLAT)
    for zc_, ang_ in ((118.0, 28.0), (262.0, -24.0)):          # two short cross tapes holding the halves together
        a.add(bm_flat_polys([[rot2([(x, y)], ang_)[0] for x, y in cmp(rect(-11, -3, 11, 3))]], 0.0026), 'Regolith',
              mat=F @ T(-5.40, zc_ / 100, 0), **FLAT)
    LG['seam_x'] = -540.0
    # the plaque on the sill front (the sill's front face at HF Y -1368, Z 63-72)
    hbox(a, PLANET[0] + 20, PLANET[0] - 20, -1368.0, -1367.4, 63.5, 71.5, 'ChromeTrim')
    text(a, 'ACTUAL VIEW MAY VARY', 0.025, 'Ink', HF_('+Y', PLANET[0], -1367.4, 67.5), 0, 0, 0.0005, max_w=0.37, res=1)

    g = lg_asset('SM_Lounge_WindowGlass', "The lounge window's glass (brief section 3): one single-sided plane 960 x 230 at HF Y -1388 facing the room, cartoon glint strips in each pane's upper corner (vertex alpha 1), on M_Windshield_Glass (its one slot, named for the glass material). HF build, pivot = the HF origin. No collision.", nocol=True)
    g.mats = [MAT_GLASS]
    GF = HT(0, Y_GLASS, 0) @ HFACE['+Y']
    g.add(bm_flat_polys([cmp(rect(WIN_X1, WIN_Z0, WIN_X0, WIN_Z1))], 0.0), None, mat=GF)
    f0 = len(g.bm.faces)
    edges = [WIN_X0] + list(MULLIONS) + [WIN_X1]
    gl = []
    for xa_, xb_ in zip(edges, edges[1:]):
        lx = xa_ - 30.0                                # the pane's left (from the room: HF +X is the right)
        gl.append(cmp(strip2d((lx - 22, WIN_Z1 - 40), 60.0, 8.0, d=(-0.7071, 0.7071))))
        gl.append(cmp(strip2d((lx - 40, WIN_Z1 - 50), 36.0, 3.0, d=(-0.7071, 0.7071))))
    g.add(bm_flat_polys(gl, 0.0005), None, mat=GF)
    glint_mark(g, f0)


# ================================================================ 4-8. the props
def _lg_telescope():
    a = lg_asset('SM_Lounge_Telescope', "Coin telescope (brief section 4): a 60s two-eyed viewer on a chrome post: Panel Slate plinth r 28 x 6 with four chrome bolts, chrome post r 6 to Z 115, a Hull Cream coin box on the viewer's side (ONE COIN / TWO MINUTES OF WONDER, chrome slot), a chrome yoke, the Shuttle Orange stadium head 44 W x 26 H x 34 D at Z 150 with a visor brim, two Ink eyepieces with rubber cups on the -X face, two chrome lens hoods with Deep Space glass on the +X face. Pivot: the base's floor centre, +X the way it looks (toward the window). Sockets Eyepiece (-X face, Z 156, +X out toward the viewer), Attract (-65, 0, 0, facing +X). UCX: plinth, post, head.")
    a.add(bm_cyl(0.28, 0.06, 16), 'PanelSlate', (0, 0, 0.03))
    for k in range(4):
        g = math.radians(45 + 90 * k)
        a.add(rivet(0.02, 5), 'ChromeTrim', mat=T(0.21 * math.cos(g), 0.21 * math.sin(g), 0.06))
    a.add(bm_cyl(0.06, 1.12, 8), 'ChromeTrim', (0, 0, 0.62))
    a.add(lbox(0.14, 0.18, 0.24, 0.01), 'HullCream', (-0.13, 0, 1.02))
    CB = M((-0.2005, 0, 1.02), (90, 0, -90))
    text(a, 'ONE COIN', 0.025, 'Ink', CB, 0, 0.055, 0.0, max_w=0.15, res=1)
    text(a, 'TWO MINUTES OF WONDER', 0.012, 'Ink', CB, 0, 0.022, 0.0, max_w=0.155, res=1)
    a.add(lbox(0.004, 0.05, 0.012), 'ChromeTrim', (-0.201, 0, 0.96))
    a.add(lbox(0.004, 0.034, 0.003), 'Ink', (-0.2035, 0, 0.96))
    for sy in (-1, 1):                                            # the yoke
        a.add(lbox(0.05, 0.025, 0.30), 'ChromeTrim', (0, sy * 0.235, 1.33))
    a.add(lbox(0.05, 0.495, 0.03), 'ChromeTrim', (0, 0, 1.18))
    a.add(bm_prism(stadium(0.26, 0.44, 4), -0.17, 0.17), 'ShuttleOrange', mat=T(0, 0, 1.50) @ R(0, 90, 0), smooth_angle=50)
    a.add(lbox(0.10, 0.36, 0.018, 0.006), 'ShuttleOrange', mat=T(0.19, 0, 1.635) @ R(0, -12, 0))
    for sy in (-1, 1):
        a.add(bm_cyl(0.045, 0.08, 8), 'Ink', mat=T(-0.21, sy * 0.07, 1.56) @ R(0, 90, 0))
        a.add(lathe_wind([(0.03, 0.0), (0.052, 0.0), (0.058, 0.02), (0.045, 0.03)], 8), 'Ink',
              mat=T(-0.25, sy * 0.07, 1.56) @ R(0, -90, 0), smooth_angle=60)
        a.add(lathe_wind([(0.08, -0.01), (0.10, -0.01), (0.10, 0.05), (0.085, 0.05), (0.085, 0.02)], 12), 'ChromeTrim',
              mat=T(0.17, sy * 0.11, 1.50) @ R(0, 90, 0), smooth_angle=50)
        a.add(bm_disc(0.085, 12), 'DeepSpaceGlass', mat=T(0.19, sy * 0.11, 1.50) @ R(0, 90, 0))
    a.socket('Eyepiece', mat=T(-0.28, 0, 1.56) @ R(0, 0, 180))
    a.socket('Attract', (-0.65, 0, 0))
    a.col((0.56, 0.56, 0.06), (0, 0, 0.03))
    a.col((0.30, 0.18, 1.10), (-0.07, 0, 0.62))
    a.col((0.36, 0.50, 0.30), (0, 0, 1.47))


VENDING = {'Fizz': ('ShuttleOrange', 'GIBBY FIZZ', 0.09), 'Snax': ('CabinTeal', 'CRATER SNAX', 0.09),
           'Sundae': ('WalnutVeneer', 'FREEZE-DRIED SUNDAE', 0.06)}


def _lg_vending(kind):
    body_sw, title, cap = VENDING[kind]
    extra = (' The Sundae machine: an OUT OF ORDER / KEEPS YOUR COIN card taped across the window\'s top corner with two Regolith tape strips.'
             if kind == 'Sundae' else '')
    a = lg_asset(f'SM_Lounge_Vending_{kind}', f"Vending machine, {kind} (brief section 5): 100 W x 80 D x 195 H, back flat to the wall; a {body_sw} body with its top front edge rounded r 20 on a 3 cm Panel Slate plinth, a Hull Cream marquee {title} (Ink), a chrome-framed bay window 60 x 120 (Z 45-165, glass on MATERIAL SLOT 1 = M_Windshield_Glass) with five chrome shelves of products, the chrome coin column (slot, six cream buttons with Ink numbers, a return lever) and the Ink tray flap. No Hi-Vis (passengers use it).{extra} Pivot: floor centre of the footprint, +X the front. Sockets Button (Z 120 on the coin panel, +X out), Tray (+X out), Attract (+105, 0, 0, facing the machine). UCX: one box.")
    a.mats = [MAT, MAT_GLASS]
    a.add(lbox(0.76, 0.96, 0.03), 'PanelSlate', (-0.05, 0, 0.015))
    prof = [(-0.40, 0.03), (0.30, 0.03), (0.30, 1.75)] + [(0.10 + 0.20 * math.cos(math.radians(g)), 1.75 + 0.20 * math.sin(math.radians(g)))
                                                         for g in (30, 60)] + [(0.10, 1.95), (-0.40, 1.95)]
    a.add(bm_profile_y(prof, -0.50, 0.50), body_sw, smooth_angle=35)
    # marquee
    a.add(lbox(0.14, 0.90, 0.20, 0.01), 'HullCream', (0.25, 0, 1.82))
    MF = M((0.3205, 0, 1.82), (90, 0, 90))
    text(a, title, cap, 'Ink', MF, 0, 0, 0.0, max_w=0.84)
    # the bay window: viewer's left (Blender -Y), centre y -0.15
    wy, wz = -0.15, 1.05
    for dy, dz, sy_, sz_ in ((0, 0.615, 0.64, 0.03), (0, -0.615, 0.64, 0.03), (0.315, 0, 0.03, 1.26), (-0.315, 0, 0.03, 1.26)):
        a.add(lbox(0.10, sy_, sz_, 0.005), 'ChromeTrim', (0.35, wy + dy, wz + dz))
    a.add(lbox(0.01, 0.60, 1.20), 'Ink', (0.305, wy, wz))
    a.add(bm_flat_polys([cmp(rect(-30, -60, 30, 60))], 0.0), None, mat=M((0.395, wy, wz), (90, 0, 90)), mat_index=1)
    f0 = len(a.bm.faces)
    a.add(bm_flat_polys([cmp(strip2d((-14, 40), 34, 4, d=(0.7071, 0.7071))), cmp(strip2d((-20, 30), 18, 1.5, d=(0.7071, 0.7071)))],
                        0.0005), None, mat=M((0.395, wy, wz), (90, 0, 90)), mat_index=1)
    glint_mark(a, f0)
    for k in range(5):
        zs = 0.47 + 0.235 * k
        a.add(lbox(0.08, 0.58, 0.01), 'ChromeTrim', (0.345, wy, zs))
        for j in range(3 if kind != 'Snax' else 4):
            n_ = 3 if kind != 'Snax' else 4
            yy = wy + (-0.21 + 0.42 * j / (n_ - 1))
            if kind == 'Fizz':
                a.add(bm_cyl(0.035, 0.12, 6), 'ShuttleOrange', (0.345, yy, zs + 0.065))
                a.add(bm_cyl(0.0365, 0.035, 6), 'HullCream', (0.345, yy, zs + 0.07))
            elif kind == 'Snax':
                sw_ = 'SunsetHaze' if (j + k) % 2 == 0 else 'WalnutVeneer'
                a.add(bm_prism(cmp([(-4.5, 0), (4.5, 0), (3.0, 16), (-3.0, 16)]), -0.025, 0.025), sw_, mat=T(0.345, yy, zs + 0.005) @ R(90, 0, 90))
            else:
                sw_ = 'Starlight' if (j + k) % 2 == 0 else 'EarthSky'
                a.add(bm_cyl(0.035, 0.07, 6, r2=0.045), 'Starlight', (0.345, yy, zs + 0.04))
                a.add(bm_cyl(0.045, 0.05, 6, r2=0.0), sw_, (0.345, yy, zs + 0.10))
    # the coin column (viewer's right, y +0.325), Z 0.70-1.65
    cy_ = 0.325
    a.add(lbox(0.015, 0.25, 0.95, 0.004), 'ChromeTrim', (0.3075, cy_, 1.175))
    a.add(lbox(0.008, 0.06, 0.03), 'Ink', (0.316, cy_, 1.56))
    CP = M((0.3155, cy_, 0.0), (90, 0, 90))
    for i in range(6):
        bz = 1.36 - 0.09 * (i // 2)
        by = -0.045 + 0.09 * (i % 2)
        a.add(lbox(0.012, 0.06, 0.06, 0.006), 'HullCream', (0.321, cy_ + by, bz))
        text(a, str(i + 1), 0.03, 'Ink', CP, by, bz, 0.0115, res=1)
    a.add(bm_cyl(0.012, 0.08, 6), 'ChromeTrim', mat=T(0.355, cy_, 0.95) @ R(0, 90, 0))
    a.add(bm_sphere(0.02, 8, 4), 'ChromeTrim', (0.40, cy_, 0.95))
    a.add(lbox(0.012, 0.50, 0.18, 0.01), 'Ink', (0.305, -0.05, 0.21))
    if kind == 'Sundae':
        OF = T(0.402, wy - 0.10, wz + 0.50) @ R(-14, 0, 0) @ R(90, 0, 90)
        a.add(lbox(0.48, 0.18, 0.003), 'HullCream', mat=OF @ T(0, 0, 0.0015))
        text(a, 'OUT OF ORDER', 0.05, 'Ink', OF, 0, 0.025, 0.0032, max_w=0.44, res=1)
        text(a, 'KEEPS YOUR COIN', 0.02, 'Ink', OF, 0, -0.05, 0.0032, max_w=0.40, res=1)
        for sx in (-1, 1):
            a.add(lbox(0.05, 0.10, 0.002), 'Regolith', mat=OF @ T(sx * 0.24, 0.0, 0.0045) @ R(0, 0, sx * 30))
    a.socket('Button', (0.33, cy_, 1.20))
    a.socket('Tray', (0.315, -0.05, 0.21))
    a.socket('Attract', mat=T(1.05, 0, 0) @ R(0, 0, 180))
    a.col((0.80, 1.00, 1.95), (0.0, 0, 0.975))


def _lg_booth():
    a = lg_asset('SM_Lounge_PhotoBooth', "Photo booth (brief section 6): a Hull Cream booth 110 W x 100 D x 210 H (walls 6 thick) with three vertical orange stripes on each side, an arch-topped cream fascia over the front (PHOTOS / 4 POSES . 1 COIN), the 70 x 190 opening on +X, a three-fold Cabin Teal curtain on a chrome rail at Z 195 hanging to Z 45 (the feet show) over two thirds of the opening (the open third on the window side, local +Y in Blender = UE -Y), inside a teal stool (seat Z 50, chrome post), the camera window (Ink in a chrome ring, Z 150) and the chrome flash dish (Z 180) on the back wall; outside on the -Y (Blender) wall a photo-strip display (G badge + three dummy portraits) and a print slot with a strip. Pivot: floor centre, +X the opening's direction. Sockets Attract (-20, 0, 0, facing -X toward the camera), Sit (the stool top, facing -X), Flash (the dish centre, +X out). UCX: two side walls, back wall, roof; the opening and the curtain are free.")
    for sy in (-1, 1):
        a.add(lbox(1.00, 0.06, 2.04), 'HullCream', (0, sy * 0.52, 1.02))
        for x in (-0.28, 0.0, 0.28):
            a.add(lbox(0.08, 0.002, 1.84), 'ShuttleOrange', (x, sy * 0.5510, 1.02))
    a.add(lbox(0.06, 0.98, 2.04), 'HullCream', (-0.47, 0, 1.02))
    a.add(lbox(1.00, 1.10, 0.06), 'HullCream', (0, 0, 2.07))
    for sy in (-1, 1):
        a.add(lbox(0.06, 0.15, 2.04), 'HullCream', (0.47, sy * 0.425, 1.02))
    a.add(lbox(0.06, 0.70, 0.14), 'HullCream', (0.47, 0, 1.97))
    a.add(lbox(0.96, 0.98, 0.02), 'Ink', (-0.02, 0, 0.01))
    fas = [(-50, 0), (50, 0), (50, 22)] + [(46 * math.cos(math.radians(g)), 22 + 14 * math.sin(math.radians(g))) for g in (20, 50, 90, 130, 160)] + [(-50, 22)]
    FF = M((0.50, 0, 2.06), (90, 0, 90))
    a.add(bm_prism(cmp(fas), 0.0, 0.025), 'HullCream', mat=FF, **FLAT)
    text(a, 'PHOTOS', 0.12, 'Ink', FF, 0, 0.195, 0.026, max_w=0.80)
    text(a, '4 POSES . 1 COIN', 0.03, 'Ink', FF, 0, 0.055, 0.026, max_w=0.80, res=1)
    # curtain rail and the three folds (y -0.35 .. +0.117), Z 0.45-1.95
    a.add(bm_cyl(0.01, 0.72, 6), 'ChromeTrim', mat=T(0.42, 0, 1.95) @ R(90, 0, 0))
    ys = [-0.35 + (0.467 * k / 6) for k in range(7)]
    outer = [(0.44 if k % 2 == 0 else 0.40, y) for k, y in enumerate(ys)]
    inner = [(x - 0.015, y) for x, y in outer]
    a.add(bm_band(outer, inner, 0.45, 1.94), 'CabinTeal', smooth_angle=60)
    # inside: the stool, the camera window, the flash dish
    a.add(bm_cyl(0.18, 0.06, 12, bev=0.015, segs=1), 'CabinTeal', (-0.20, 0, 0.47))
    a.add(bm_cyl(0.025, 0.44, 6), 'ChromeTrim', (-0.20, 0, 0.22))
    a.add(bm_cyl(0.15, 0.02, 10), 'ChromeTrim', (-0.20, 0, 0.01))
    a.add(bm_disc(0.10, 12), 'Ink', mat=T(-0.4395, 0, 1.50) @ R(0, 90, 0))
    a.add(lathe_wind([(0.10, 0.0), (0.13, 0.0), (0.13, 0.015), (0.10, 0.015)], 12), 'ChromeTrim', mat=T(-0.44, 0, 1.50) @ R(0, 90, 0), smooth_angle=50)
    a.add(lathe_wind([(0.0, 0.0), (0.06, 0.012), (0.14, 0.04), (0.14, 0.045), (0.06, 0.017), (0.0, 0.015)], 12), 'ChromeTrim',
          mat=T(-0.44, 0, 1.80) @ R(0, 90, 0), smooth_angle=60)
    # outside: the photo strip display and the print slot on the Blender -Y wall
    PF = M((0.10, -0.551, 1.38), (90, 0, 0))
    a.add(lbox(0.16, 0.56, 0.008), 'HullCream', mat=PF @ T(0, 0, 0.004))
    for k in range(4):
        fy = 0.195 - 0.13 * k
        a.add(bm_flat_polys([cmp(rect(-6, -6, 6, 6))], 0.0085), ('Ink' if k == 0 else ('PanelSlate', 'SunsetHaze', 'Regolith')[k - 1]),
              mat=PF @ T(0, fy, 0), **FLAT)
        if k == 0:
            badge(a, 0.045, PF @ T(0, fy, 0.009))
        else:
            tint = ('Regolith', 'WalnutVeneer', 'CabinTeal')[k - 1]
            a.add(bm_flat_polys([cmp(ngon(2.6, 10, 0, 1.2)), cmp([(-4.5, -6), (4.5, -6), (3.2, -2.2), (-3.2, -2.2)])], 0.0095),
                  tint, mat=PF @ T(0, fy, 0), **FLAT)
    a.add(lbox(0.12, 0.01, 0.015), 'ChromeTrim', (0.10, -0.556, 1.00))
    a.add(lbox(0.05, 0.002, 0.16), 'HullCream', mat=T(0.10, -0.562, 0.91) @ R(8, 0, 0))
    a.socket('Attract', mat=T(-0.20, 0, 0) @ R(0, 0, 180))
    a.socket('Sit', mat=T(-0.20, 0, 0.50) @ R(0, 0, 180))
    a.socket('Flash', (-0.425, 0, 1.80))
    for sy in (-1, 1):
        a.col((1.00, 0.06, 2.10), (0, sy * 0.52, 1.05))
    a.col((0.06, 0.98, 2.10), (-0.47, 0, 1.05))
    a.col((1.00, 1.10, 0.06), (0, 0, 2.07))
    for st, sw in (('Off', 'Regolith'), ('On', 'Starlight_Glow')):
        f = lg_asset(f'SM_Lounge_PhotoBooth_Flash_{st}', f"Photo booth flash lens {st} (brief section 6, Could): a {sw} lens r 5 in the dish{' on MI_Palette_Lamp, shown 0.1 s per pose with the pop' if st == 'On' else ''}. Pivot = the booth's Flash socket, +X out. No collision.", nocol=True)
        f.add(lathe_wind([(0.05, 0.0), (0.05, 0.006), (0.03, 0.014), (0.0, 0.016)], 10), sw, mat=R(0, 90, 0), smooth_angle=60)


def _lg_gibby_board():
    a = lg_asset('SM_Lounge_GibbyBoard', "BE GIBBY! face-in-hole board (brief section 6; a placeholder until Gibby's final design, open question 2): a 3 cm walnut cut-out of Gibby in the pilot uniform (orange jacket with chrome buttons, teal trousers, a walnut mitten raised in a thumbs-up), the head a plain walnut ring round the face hole (r 14 at Z 160) with an Ink outline: no face, no teeth, no muzzle; the Panel Slate pilot cap is the top of the silhouette (a crown flaring wider than the head to Z 212, an Ink visor, a chrome badge), two small ears r 6 low on the sides at the cap band, half behind it (review 1: no round ears on top); a cream BE GIBBY! strip above the cap (board 238 tall); back plain walnut with PROP. DO NOT LEAN., a rear strut and a walnut foot. Pivot: the foot's floor centre, +X the painted face. Socket Attract (+20, -90, 0 UE = beside it on the window side, facing +X). UCX: one thin box.")
    BF = M((0, 0, 0), (90, 0, 90))                 # drawing (u right, v up) in metres on the +X face
    CAP = [(-36, 172), (36, 172), (36, 186), (46, 204), (40, 212), (-40, 212), (-46, 204), (-36, 186)]   # visor + band + crown
    wal = [rect(-26, 0, 26, 64), [(-38, 62), (38, 62), (44, 112), (34, 124), (-34, 124), (-44, 112)], CAP, rect(-50, 216, 50, 238)]
    for p in wal:
        a.add(bm_prism(cmp(p), -0.03, 0.0), 'WalnutVeneer', mat=BF, **FLAT)
    a.add(bm_prism(cmp(rect(-10, 118, 10, 130)), -0.03, -0.006), 'WalnutVeneer', mat=BF, **FLAT)   # neck, behind the ring
    a.add(bm_prism(cmp(rect(-1.5, 212, 1.5, 216)), -0.03, -0.006), 'WalnutVeneer', mat=BF, **FLAT)  # header tab
    a.add(bm_lathe([(0.14, -0.03), (0.34, -0.03), (0.34, 0.0), (0.14, 0.0)], 18), 'WalnutVeneer', mat=BF @ T(0, 1.60, 0), smooth_angle=50)
    EARS = [(-38.0, 181.0), (38.0, 181.0)]                       # r 6, at the cap band, half behind the cap
    for eu, ev in EARS:
        a.add(bm_prism(cmp(ngon(6, 10, eu, ev)), -0.03, -0.004), 'WalnutVeneer', mat=BF, **FLAT)
    a.add(bm_prism(cmp(poly_beam((40, 110), (60, 148), 15)), -0.03, 0.0), 'WalnutVeneer', mat=BF, **FLAT)
    a.add(bm_prism(cmp(ngon(11, 10, 62, 157)), -0.03, 0.0), 'WalnutVeneer', mat=BF, **FLAT)
    a.add(bm_prism(cmp(rect(58, 164, 66, 176)), -0.03, 0.0), 'WalnutVeneer', mat=BF, **FLAT)
    # the painted front (2 mm)
    paint = [('CabinTeal', [rect(-24, 6, -2, 62), rect(2, 6, 24, 62)]), ('Ink', [rect(-26, 0, -1, 7), rect(1, 0, 26, 7)]),
             ('ShuttleOrange', [[(-38, 62), (38, 62), (44, 112), (34, 124), (-34, 124), (-44, 112)], poly_beam((40, 110), (59, 146), 13)]),
             ('PanelSlate', [[(-36, 178), (36, 178), (36, 186), (46, 204), (40, 212), (-40, 212), (-46, 204), (-36, 186)]]),
             ('Ink', [[(-36, 172), (36, 172), (36, 178), (-36, 178)], rect(-36, 185, 36, 186.5)]),
             ('HullCream', [rect(-49, 217, 49, 237)])]
    for sw, polys in paint:
        a.add(bm_flat_polys([cmp(p) for p in polys], 0.002), sw, mat=BF, **FLAT)
    a.add(bm_flat_polys([cmp(ngon(2.2, 8, 0, v)) for v in (78, 94, 110)], 0.003), 'ChromeTrim', mat=BF, **FLAT)
    a.add(bm_flat_polys([cmp(ngon(4.0, 10, 0, 197))], 0.003), 'ChromeTrim', mat=BF, **FLAT)            # the cap badge
    a.add(bm_flat_polys([cmp(ngon(2.2, 8, 0, 197))], 0.0035), 'PanelSlate', mat=BF, **FLAT)
    # head outline below the visor only (the cap covers the top: the ring meets Z 172 at 20.7 deg)
    o_, i_ = cmp(arc_pts(0, 160, 34, 159.3, 380.7, 18)), cmp(arc_pts(0, 160, 31.5, 159.3, 380.7, 18))
    a.add(strip_flat(o_, i_, 0.0025), 'Ink', mat=BF, **FLAT)
    for eu, ev in EARS:                                         # ear outlines on the half outside the cap
        a0 = -90 if eu > 0 else 90
        o_, i_ = cmp(arc_pts(eu, ev, 6, a0, a0 + 180, 6)), cmp(arc_pts(eu, ev, 4.6, a0, a0 + 180, 6))
        a.add(strip_flat(o_, i_, -0.0025), 'Ink', mat=BF, **FLAT)
    o_, i_ = cmp([(-36, 172), (-36, 186), (-46, 204), (-40, 212), (40, 212), (46, 204), (36, 186), (36, 172)]), \
        cmp([(-34.6, 173.4), (-34.6, 186.4), (-44.4, 203.8), (-39.2, 210.6), (39.2, 210.6), (44.4, 203.8), (34.6, 186.4), (34.6, 173.4)])
    a.add(strip_flat(o_, i_, 0.0028), 'Ink', mat=BF, **FLAT)        # the cap's Ink outline (open at the visor's foot)
    LG['gibby_face_z'] = 160.0
    o_, i_ = cmp(arc_pts(62, 157, 11, 0, 360, 10)), cmp(arc_pts(62, 157, 9.2, 0, 360, 10))
    a.add(strip_flat(o_, i_, 0.0025), 'Ink', mat=BF, **FLAT)
    text(a, 'BE GIBBY!', 0.10, 'Ink', BF, 0, 2.27, 0.003, max_w=0.94)
    text(a, 'PROP. DO NOT LEAN.', 0.03, 'Ink', M((-0.0305, 0, 0.0), (90, 0, -90)), 0, 0.95, 0.0, max_w=0.60, res=1)
    # rear strut and the foot
    # review 1: the old 150 cm strut's top poked 2 cm through the painted face under the face hole (the "buck teeth"); it now
    # runs from the foot's back (-50, 3) to the board's back face at Z 120 and stops 3 mm behind the painted face
    s0, s1 = Vector((-0.50, 0.0, 0.03)), Vector((-0.052, 0.0, 1.20))
    sd = s1 - s0
    a.add(lbox(0.04, 0.10, sd.length), 'WalnutVeneer', mat=T(*((s0 + s1) / 2)) @ R(0, math.degrees(math.atan2(sd.x, sd.z)), 0))
    a.add(lbox(0.60, 0.50, 0.03), 'WalnutVeneer', (-0.25, 0, 0.015))
    a.socket('Attract', (0.20, 0.90, 0))
    a.col((0.04, 1.26, 2.38), (-0.015, 0.11, 1.19))


def _lg_bench():
    a = lg_asset('SM_Lounge_Bench', "Lounge bench (brief section 7): 200 long (along Y) x 60 deep, three tufted Cabin Teal cushions (seat Z 45, one button dimple each), a low walnut back to Z 85, rounded walnut arms at both ends, a chrome sled base. Pivot: floor centre, +X the way a sitter faces. Sockets Sit_1 (UE 5, -45, 45), Sit_2 (UE 5, 45, 45), +X facing out; Lie (0, 0, 50), +X along UE +Y (the head end); Attract_1 (UE 80, -45, 0), Attract_2 (UE 80, 45, 0), facing +X like the bench. UCX: the seat box, a thin back box.")
    a.add(lbox(0.50, 1.92, 0.09), 'WalnutVeneer', (0.02, 0, 0.285))
    for k in (-1, 0, 1):
        a.add(lbox(0.50, 0.62, 0.12, 0.03, 2), 'CabinTeal', (0.04, k * 0.635, 0.39))
        a.add(bm_cyl(0.015, 0.004, 8), 'Ink', (0.04, k * 0.635, 0.451))
    a.add(lbox(0.07, 2.00, 0.55, 0.015, 1), 'WalnutVeneer', (-0.265, 0, 0.575))
    for sy in (-1, 1):
        a.add(lbox(0.60, 0.07, 0.30, 0.01, 1), 'WalnutVeneer', (-0.01, sy * 0.965, 0.47))
        a.add(bm_cyl(0.04, 0.60, 8), 'WalnutVeneer', mat=T(-0.01, sy * 0.965, 0.62) @ R(0, 90, 0))
    for sy in (-0.80, 0.80):
        cord(a, [(0.24, sy, 0.24), (0.27, sy, 0.02), (-0.27, sy, 0.02), (-0.24, sy, 0.24)], 0.014, 'ChromeTrim', 6)
    a.add(bm_cyl(0.012, 1.60, 6), 'ChromeTrim', mat=T(0.0, 0, 0.23) @ R(90, 0, 0))
    a.socket('Sit_1', (0.05, 0.45, 0.45))
    a.socket('Sit_2', (0.05, -0.45, 0.45))
    a.socket('Lie', mat=T(0, 0, 0.50) @ R(0, 0, -90))
    a.socket('Attract_1', (0.80, 0.45, 0))
    a.socket('Attract_2', (0.80, -0.45, 0))
    a.col((0.60, 2.00, 0.45), (0, 0, 0.225))
    a.col((0.08, 2.00, 0.40), (-0.265, 0, 0.65))


ICO = [(0, 1, 1.618), (0, -1, 1.618), (0, 1, -1.618), (0, -1, -1.618), (1, 1.618, 0), (-1, 1.618, 0), (1, -1.618, 0),
       (-1, -1.618, 0), (1.618, 0, 1), (-1.618, 0, 1), (1.618, 0, -1), (-1.618, 0, -1)]


def _lg_lamp_set():
    a = lg_asset('SM_Lounge_SputnikLamp', "Sputnik ceiling lamp (brief section 8): a chrome cap and drop rod (hub to +55, meeting the shell's ceiling rose), a chrome hub sphere r 10, twelve chrome rods r 1 x 35 along the icosahedron's axes, each ending in a Starlight_Glow bulb r 3. Slot 0 on MI_Palette_Lamp (only the bulbs are glow cells). Pivot = the hub centre (placed at HF Z 285, world Z 320). Socket Light (the hub) for editor-operator's warm point light. No collision.", nocol=True)
    a.add(bm_sphere(0.10, 12, 6), 'ChromeTrim', smooth_angle=60)
    a.add(bm_cyl(0.012, 0.45, 6), 'ChromeTrim', (0, 0, 0.30))
    a.add(bm_cyl(0.04, 0.04, 8), 'ChromeTrim', (0, 0, 0.53))
    for v in ICO:
        d = Vector(v).normalized()
        m_, L_ = along(tuple(d * 0.09), tuple(d * 0.45))
        a.add(bm_cyl(0.01, L_, 4), 'ChromeTrim', mat=m_)
        b = bmesh.new()
        bmesh.ops.create_icosphere(b, subdivisions=0, radius=0.03)
        a.add(b, 'Starlight_Glow', mat=T(*(d * 0.48)))
    a.socket('Light', (0, 0, 0))

    r = lg_asset('SM_Lounge_MoonRock', "GENUINE MOON ROCK (REPLICA) display (brief section 8): a chrome pedestal 100 tall (base, column, top plate), a faceted Rock Dust rock 30 across with Rock Shadow craters under a glass dome (MATERIAL SLOT 1 = M_Windshield_Glass, glints by vertex alpha), a chrome plate on a slanted lectern arm: GENUINE MOON ROCK / (REPLICA). Static. Pivot: floor centre, +X the plate side. UCX: one box (pedestal and dome).")
    r.mats = [MAT, MAT_GLASS]
    r.add(bm_cyl(0.24, 0.05, 12), 'ChromeTrim', (0, 0, 0.025))
    r.add(bm_cyl(0.07, 0.90, 8), 'ChromeTrim', (0, 0, 0.50))
    r.add(bm_cyl(0.23, 0.05, 12), 'ChromeTrim', (0, 0, 0.975))
    rk = bmesh.new()
    bmesh.ops.create_icosphere(rk, subdivisions=1, radius=0.15)
    jr = __import__('random').Random(19)
    for v in rk.verts:
        v.co *= jr.uniform(0.82, 1.08)
        v.co.z *= 0.75
    r.add(rk, 'RockDust', mat=T(0, 0, 1.11), **FLAT)
    for dx, dy, dz, rr in ((0.12, 0.02, 1.15, 0.03), (0.08, -0.09, 1.10, 0.022), (0.05, 0.08, 1.19, 0.018)):
        d = Vector((dx, dy, dz - 1.11)).normalized()
        r.add(bm_disc(rr, 7), 'RockShadow', mat=T(dx, dy, dz) @ d.to_track_quat('Z', 'Y').to_matrix().to_4x4() @ T(0, 0, 0.012))
    r.add(lathe_wind([(0.22, 1.0), (0.215, 1.07), (0.19, 1.15), (0.14, 1.21), (0.07, 1.245), (0.0, 1.255)], 12), None, mat_index=1, smooth_angle=60)
    f0 = len(r.bm.faces)
    r.add(bm_flat_polys([cmp(strip2d((-8, 0), 14, 3, d=(0.2, 0.98)))], 0.0), None,
          mat=T(0.16, -0.10, 1.12) @ R(0, 0, -30) @ R(90, 0, 90), mat_index=1)
    glint_mark(r, f0)
    PL = T(0.20, 0, 0.78) @ R(0, -35, 0) @ R(90, 0, 90)
    r.add(lbox(0.05, 0.05, 0.25), 'ChromeTrim', mat=T(0.11, 0, 0.74) @ R(0, 60, 0))
    r.add(lbox(0.44, 0.11, 0.008), 'ChromeTrim', mat=PL @ T(0, 0, -0.004))
    text(r, 'GENUINE MOON ROCK', 0.03, 'Ink', PL, 0, 0.018, 0.0005, max_w=0.41, res=1)
    text(r, '(REPLICA)', 0.015, 'Ink', PL, 0, -0.028, 0.0005, max_w=0.30, res=1)
    r.col((0.48, 0.48, 1.26), (0.02, 0, 0.63))

    p = lg_asset('SM_Lounge_Poster_ShoreLeave', "Shore leave poster (brief section 8): a 60 x 90 flat 60s ad on the ship-end wall: Hull Cream sheet, a Sunset Haze sky band, an Earth Sky planet with a ring, an orange coin telescope, the G badge, SHORE LEAVE IS / A PRIVILEGE (Ink) / (NOT A RIGHT). Pivot: the back centre, +X out of the wall. No collision.", nocol=True)
    PF = M((0, 0, 0), (90, 0, 90))
    p.add(lbox(0.004, 0.60, 0.90), 'HullCream', (0.002, 0, 0))
    p.add(bm_flat_polys([cmp(rect(-27, -8, 27, 30))], 0.0042), 'SunsetHaze', mat=PF, **FLAT)
    p.add(bm_flat_polys([cmp(ngon(12, 14, 10, 14))], 0.0044), 'EarthSky', mat=PF, **FLAT)
    p.add(strip_flat(cmp(_ring_pts(0, 2 * math.pi, 22, 5, 14, 10, 14, 12)), cmp(_ring_pts(0, 2 * math.pi, 19, 3.6, 14, 10, 14, 12)), 0.0046),
          'ShuttleOrange', mat=PF, **FLAT)
    p.add(bm_flat_polys([cmp(stadium(14, 7, 2, -12, 2)), cmp(rect(-13, -8, -11, -1))], 0.0046), 'ShuttleOrange', mat=PF, **FLAT)
    badge(p, 0.06, PF @ T(0.18, 0.37, 0.004))
    text(p, 'SHORE LEAVE IS', 0.04, 'Ink', PF, 0, -0.17, 0.0045, max_w=0.54, res=1)
    text(p, 'A PRIVILEGE', 0.04, 'Ink', PF, 0, -0.24, 0.0045, max_w=0.54, res=1)
    text(p, '(NOT A RIGHT)', 0.02, 'Ink', PF, 0, -0.30, 0.0045, max_w=0.40, res=1)

    h = lg_asset('SM_Lounge_HornSpeaker', "Horn speaker (brief section 8, placed x2: high on the lounge's ship-end wall inside, and on the lintel outside at the archway's HornSpeaker_Out socket): a 60s chrome trumpet horn, bell r 14, on a Panel Slate L-bracket (a back plate for a wall and a foot for a ledge, both through the pivot). Pivot: the bracket's back-bottom edge (the back on the wall, the foot on the ledge), +X the bell's direction, +Z up. Socket HornSpeaker (the bell mouth). No collision.", nocol=True)
    h.add(lbox(0.015, 0.12, 0.26), 'PanelSlate', (0.0075, 0, 0.13))
    h.add(lbox(0.18, 0.12, 0.015), 'PanelSlate', (0.09, 0, 0.0075))
    h.add(lbox(0.08, 0.04, 0.04), 'PanelSlate', (0.05, 0, 0.18))
    h.add(bm_cyl(0.05, 0.08, 8), 'PanelSlate', mat=T(0.10, 0, 0.18) @ R(0, 90, 0))
    h.add(lathe_wind([(0.025, 0.0), (0.03, 0.10), (0.045, 0.18), (0.08, 0.25), (0.14, 0.28)], 12), 'ChromeTrim',
          mat=T(0.14, 0, 0.18) @ R(0, 90, 0), smooth_angle=60)
    h.add(lathe_wind([(0.14, 0.28), (0.13, 0.275), (0.0, 0.20)], 12), 'Ink', mat=T(0.14, 0, 0.18) @ R(0, 90, 0), smooth_angle=60)
    h.socket('HornSpeaker', (0.42, 0, 0.18))


def _lg_staff():
    a = lg_asset('SM_Lounge_StaffDoor', "STAFF ONLY door (brief section 9): a 6 cm Panel Slate surround on the lounge face of the aft wall round the 110 x 210 opening, slate liners in the reveal, the Panel Slate leaf 105 x 205 x 5 hinged on the window side (Blender +Y) and propped open 70 deg into the corridor on a black rubber wedge, a cream STAFF ONLY / PLEASE KEEP CLOSED plate on the leaf at eye height and a second STAFF ONLY plate on the wall beside the frame (window side, readable with the leaf open). Pivot: the opening's floor centre on the lounge face (HF (-1240, -515, 0)), +X into the lounge. UCX: the propped leaf.")
    for sy in (-1, 1):
        a.add(lbox(0.02, 0.06, 2.16), 'PanelSlate', (0.01, sy * 0.58, 1.08))
        a.add(lbox(0.20, 0.005, 2.10), 'PanelSlate', (-0.10, sy * 0.5475, 1.05))
    a.add(lbox(0.02, 1.22, 0.06), 'PanelSlate', (0.01, 0, 2.13))
    a.add(lbox(0.20, 1.10, 0.005), 'PanelSlate', (-0.10, 0, 2.0975))
    HG = T(-0.20, 0.53, 0.0) @ R(0, 0, -70)
    a.add(lbox(0.05, 1.05, 2.05), 'PanelSlate', mat=HG @ T(-0.025, -0.525, 1.035))
    a.add(bm_cyl(0.012, 2.0, 6), 'ChromeTrim', mat=HG @ T(0, 0, 1.03))
    a.add(lbox(0.02, 0.02, 0.18), 'ChromeTrim', mat=HG @ T(0.02, -0.95, 1.0))   # pull handle
    LP = HG @ T(0.0005, -0.525, 1.50) @ R(90, 0, 90)
    a.add(lbox(0.70, 0.20, 0.005), 'HullCream', mat=LP @ T(0, 0, 0.0025))
    text(a, 'STAFF ONLY', 0.08, 'Ink', LP, 0, 0.035, 0.0055, max_w=0.64)
    text(a, 'PLEASE KEEP CLOSED', 0.025, 'Ink', LP, 0, -0.055, 0.0055, max_w=0.60, res=1)
    a.add(bm_prism(cmp([(-6, 0), (6, 0), (6, 3.5)]), -0.03, 0.03), 'Ink', mat=HG @ T(-0.06, -1.06, 0) @ R(90, 0, 0))
    WP = M((0.005, 0.99, 1.50), (90, 0, 90))
    a.add(lbox(0.70, 0.20, 0.005), 'HullCream', mat=WP @ T(0, 0, -0.0025))
    text(a, 'STAFF ONLY', 0.08, 'Ink', WP, 0, 0.0, 0.0005, max_w=0.64)
    a.col((0.06, 1.06, 2.06), mat=HG @ T(-0.025, -0.525, 1.035))
    LG['leaf_m'] = HG

    c = lg_asset('SM_Lounge_Corridor', "STAFF ONLY corridor (brief section 9): 6 m dead end behind the lounge's aft wall, inner HF X -1260 .. -1860, Y -435 .. -595, ceiling 240, walls 15 thick; Panel Slate walls to Z 120 and Station Panel above, a bare Panel Slate floor and ceiling, no dado, no carpet; on the end wall a cream sign NO EXIT / THIS IS NOT THE WAY BACK. HF build, pivot = the HF origin, placed with the shell. Sockets Lamp_1 (HF (-1520, -515, 238)), Lamp_2 (HF (-1760, -515, 238)) for SM_Lounge_CorridorLamp_On / _Off. UCX: floor, ceiling, both side walls, the end wall.")
    xe = COR_X1 - COR_T
    hbox(c, COR_X0, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, -20.0, 0.0, 'PanelSlate')
    for y0, y1 in ((COR_Y0 + COR_T, COR_Y0), (COR_Y1, COR_Y1 - COR_T)):
        hbox(c, COR_X0, xe, y0, y1, 0.0, 120.0, 'PanelSlate')
        hbox(c, COR_X0, xe, y0, y1, 120.0, COR_H, 'StationPanel')
    hbox(c, COR_X1, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, 0.0, 120.0, 'PanelSlate')
    hbox(c, COR_X1, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, 120.0, COR_H, 'StationPanel')
    hbox(c, COR_X0, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, COR_H, COR_H + 15.0, 'PanelSlate')
    hbox(c, COR_X1 + 0.5, COR_X1, -485.0, -545.0, 145.0, 175.0, 'HullCream')
    NF = HF_('+X', COR_X1 + 0.5, -515.0, 0)
    text(c, 'NO EXIT', 0.08, 'Ink', NF, 0, 1.655, 0.0005, max_w=0.56)
    text(c, 'THIS IS NOT THE WAY BACK', 0.03, 'Ink', NF, 0, 1.53, 0.0005, max_w=0.56, res=1)
    for nm, (x, y, z) in COR_LAMPS.items():
        c.socket(nm, mat=HT(x, y, z))
    hcol(c, COR_X0, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, -20.0, 0.0)
    hcol(c, COR_X0, xe, COR_Y0 + COR_T, COR_Y1 - COR_T, COR_H, COR_H + 15.0)
    hcol(c, COR_X0, xe, COR_Y0 + COR_T, COR_Y0, 0.0, COR_H)
    hcol(c, COR_X0, xe, COR_Y1, COR_Y1 - COR_T, 0.0, COR_H)
    hcol(c, COR_X1, xe, COR_Y0, COR_Y1, 0.0, COR_H)

    for st, sw in (('On', 'Starlight_Glow'), ('Off', 'StationPanel')):
        l_ = lg_asset(f'SM_Lounge_CorridorLamp_{st}', f"Corridor light fitting {st} (brief section 9): a 60s Panel Slate box 40 x 15 x 6 under the ceiling with a {sw} diffuser{' on MI_Palette_Lamp' if st == 'On' else ''}. Lamp_1 flickers (random dropouts 0.05-0.3 s at random gaps 0.5-4 s: swap On / Off with its point light); Lamp_2 is always Off. Pivot = the fitting's top centre at the corridor's Lamp_1 / Lamp_2 socket, +X along the corridor. No collision.", nocol=True)
        l_.add(lbox(0.40, 0.15, 0.05, 0.01, 1), 'PanelSlate', (0, 0, -0.025))
        l_.add(lbox(0.36, 0.11, 0.025, 0.008, 1), sw, (0, 0, -0.058))
        for sx in (-1, 1):
            l_.add(lbox(0.015, 0.155, 0.03), 'ChromeTrim', (sx * 0.19, 0, -0.06))

    for nm, word in (('SM_Lounge_SupplyCrate', 'NAPKINS'), ('SM_Lounge_SupplyCrate_MoreNapkins', 'MORE NAPKINS'),
                     ('SM_Lounge_SupplyCrate_Spoons', 'SOUVENIR SPOONS')):
        k = lg_asset(nm, f"Supply crate, {word} (brief section 9; three stencils, so three meshes): a walnut slat crate 80 (X) x 50 (Y) x 50 (Z), corner posts and three proud slats on each long face, the Ink stencil {word} on the Blender +Y face (UE -Y: the face toward the corridor's middle when placed at yaw 90 against the port wall). Not the cargo look (no band, no handles). Static, stacked two high (the second at Z 50). Pivot: floor centre. UCX: one box.")
        k.add(lbox(0.78, 0.48, 0.48), 'WalnutVeneer', (0, 0, 0.25))
        for sx in (-1, 1):
            for sy in (-1, 1):
                k.add(lbox(0.05, 0.05, 0.50), 'WalnutVeneer', (sx * 0.375, sy * 0.225, 0.25))
        for sy in (-1, 1):
            for z in (0.09, 0.25, 0.41):
                k.add(lbox(0.70, 0.012, 0.11), 'WalnutVeneer', (0, sy * 0.246, z))
        text(k, word, 0.06, 'Ink', M((0, 0.2525, 0.25), (90, 0, 180)), 0, 0, 0.0, max_w=0.66, res=1)
        k.col((0.80, 0.50, 0.50), (0, 0, 0.25))

    b = lg_asset('SM_Lounge_MopBucket', "Mop and bucket (brief section 9): a Cabin Teal bucket r 18 x 30 with a chrome wringer, a walnut mop leaning back to the wall on the -X side with a Regolith head in the bucket. Static. Pivot: the bucket's floor centre; put its -X side to a wall. UCX: one box.")
    b.add(lathe_wind([(0.15, 0.0), (0.18, 0.30), (0.185, 0.31)], 12), 'CabinTeal', smooth_angle=50)
    b.add(lathe_wind([(0.185, 0.31), (0.175, 0.31), (0.145, 0.02), (0.0, 0.02)], 12), 'CabinTeal', smooth_angle=50)
    b.add(bm_disc(0.15, 12), 'CabinTeal', mat=R(180, 0, 0))
    b.add(lbox(0.12, 0.34, 0.10, 0.01), 'ChromeTrim', (0.10, 0, 0.34))
    b.add(bm_cyl(0.01, 0.14, 6), 'ChromeTrim', mat=T(0.10, 0.10, 0.45) @ R(0, -20, 0))
    m_, L_ = along((-0.02, 0, 0.12), (-0.36, 0, 1.40))
    b.add(bm_cyl(0.015, L_, 6), 'WalnutVeneer', mat=m_)
    for k in range(6):
        g = math.radians(60 * k)
        b.add(bm_cyl(0.025, 0.16, 4, r2=0.01), 'Regolith', mat=T(-0.02 + 0.05 * math.cos(g), 0.05 * math.sin(g), 0.14) @ R(0, 15 * math.cos(g), 15 * math.sin(g)))
    b.col((0.40, 0.40, 0.42), (0, 0, 0.21))


# ================================================================ 10-12. the post, the flip kit, the repeater
POST_HX = -0.20                    # the head's centre (over the mast at the console's rear)
POST_HZ = 1.71
HEAD_D = 0.22
ROW1_V, ROW2_V = 0.12, -0.15       # rows' centres above / below the head centre (m)
ABOARD_U = [-0.171 + 0.148 * k for k in range(5)]          # card centres (drawing x, m), scale 1.4: 14 W + 0.8 gap (review 1:
# moved 6.4 cm right for the cap 7 ABOARD label; the ALL ABOARD lamp moved to the clock row's free right end)
LAMP_U, LAMP_V = 0.42, -0.15
CLOCK_U = [-0.01, 0.13, 0.234]
COLON_U = 0.06
WORD_U = (CLOCK_U[0] - 0.05 + CLOCK_U[2] + 0.05) / 2


def _post_face(n):
    """Face frame of the post head: n = +1 face A (+X, toward the rear door), -1 face B; drawing x = the reader's right."""
    return T(POST_HX + n * (HEAD_D / 2 + 0.001), 0, POST_HZ) @ (R(90, 0, 90) if n > 0 else R(90, 0, -90))


def _post_label(a, s, cap, Fc, u0, u1, v):
    """A bold Ink label at cap height `cap`, centred between u0 and u1 (drawing x, m) on row v, condensed sideways only
    if it would not fit (cap height is kept: review 1)."""
    bold = 0.06 * cap
    b = bm_text(s, cap, None, 2, bold)
    xs = [v_.co.x for v_ in b.verts]
    w = max(xs) - min(xs)
    k = min(1.0, (u1 - u0) / w)
    cx = (min(xs) + max(xs)) / 2
    # 2 mm proud: at 0.5 mm the face A labels z-fought the cream face in the 5 m lineup render
    a.add(b, 'Ink', mat=Fc @ T((u0 + u1) / 2, v, 0.002) @ Matrix.Diagonal((k, 1, 1, 1)) @ T(-cx, 0, 0))
    LG.setdefault('labels', []).append((s, cap, w, k, u1 - u0))


def _lg_post():
    a = lg_asset('SM_ShoreLeavePost', "The shore leave post (brief section 10): a 60s parking-meter pillar; Panel Slate plinth r 30 x 8 with four chrome bolts, a Shuttle Orange tapered pillar (r 18 -> 12 at Z 96) with a chrome ring, the Panel Slate console disc r 26 (Z 96-104, top tilted 12 deg toward face A) with the Hi-Vis horn collar and the RECALL HORN / PRESS TO END THE FUN plate, a chrome mast (r 3) from the console's rear to Z 205, the two-faced Hull Cream stadium head 130 x 62 x 22 (Z 140-202, chrome rim 2) over the mast; on both faces: ABOARD (Ink, bold, cap 7) + five card seats at scale 1.4; FREE TIME (Ink, bold, cap 6) + three card seats (M : S S, the colon printed) + the ALL ABOARD lamp ring at the clock row's right end; a brass-look (chrome) trumpet horn on the crown, bell r 12, toward face B, 30 deg up. Pivot: floor centre, +X = face A (toward the rear door). Sockets A_/B_Aboard_1..5, A_/B_Clock_1..3, A_/B_ClockWord, A_/B_Lamp (card centre-back poses, +X out of the face; the Aboard seats carry no scale: set the cards' relative scale 1.4), HornCap (the cap's rest pose, press along -Z), UsePoint (the cap top), HornSpeaker (the bell mouth). UCX: a 12-sided hull r 20 to Z 104, the console, the mast, the head.")
    a.add(bm_cyl(0.30, 0.08, 16), 'PanelSlate', (0, 0, 0.04))
    for k in range(4):
        g = math.radians(45 + 90 * k)
        a.add(rivet(0.022, 5), 'ChromeTrim', mat=T(0.23 * math.cos(g), 0.23 * math.sin(g), 0.08))
    a.add(bm_cyl(0.18, 0.88, 16, r2=0.12), 'ShuttleOrange', (0, 0, 0.52))
    a.add(bm_cyl(0.135, 0.025, 16), 'ChromeTrim', (0, 0, 0.955))
    CON = T(0, 0, 1.00) @ R(0, 12, 0)
    a.add(bm_cyl(0.26, 0.08, 20), 'PanelSlate', mat=CON)
    SEAT = CON @ T(0, 0, 0.04)
    a.add(lathe_wind([(0.13, 0.0), (0.13, 0.03), (0.09, 0.03), (0.09, 0.0)], 16), 'HiVisYellow', mat=SEAT, smooth_angle=50)
    PLT = SEAT @ T(0.185, 0, 0.0) @ R(0, 0, 90)
    a.add(lbox(0.28, 0.08, 0.004), 'HullCream', mat=PLT @ T(0, 0, 0.002))
    text(a, 'RECALL HORN', 0.03, 'Ink', PLT, 0, 0.013, 0.0045, max_w=0.26, res=1)
    text(a, 'PRESS TO END THE FUN', 0.012, 'Ink', PLT, 0, -0.022, 0.0045, max_w=0.24, res=1)
    a.add(bm_cyl(0.03, 1.09, 8), 'ChromeTrim', (POST_HX, 0, 1.505))
    # the head: chrome stadium body, cream faces inset 2
    HM = T(POST_HX, 0, POST_HZ) @ R(0, 90, 0)
    a.add(bm_prism(stadium(0.62, 1.30, 8), -HEAD_D / 2, HEAD_D / 2), 'ChromeTrim', mat=HM @ R(0, 0, 0), smooth_angle=40)
    for n in (1, -1):
        Fc = _post_face(n)
        a.add(bm_flat_polys([stadium(1.26, 0.58, 8)], 0.0), 'HullCream', mat=Fc, **FLAT)
        a.add(bm_flat_polys([rrect(0.75, 0.215, 0.01, 1, (ABOARD_U[0] + ABOARD_U[-1]) / 2, ROW1_V),
                             rrect(0.115, 0.155, 0.008, 1, CLOCK_U[0], ROW2_V),
                             rrect(0.215, 0.155, 0.008, 1, (CLOCK_U[1] + CLOCK_U[2]) / 2, ROW2_V)], 0.0005), 'Ink', mat=Fc, **FLAT)
        _post_label(a, 'ABOARD', 0.07, Fc, -0.570, ABOARD_U[0] - 0.077 - 0.02, ROW1_V)
        _post_label(a, 'FREE TIME', 0.06, Fc, -0.547, CLOCK_U[0] - 0.0575 - 0.02, ROW2_V)
        a.add(bm_flat_polys([cmp(ngon(1.1, 8, COLON_U * 100, ROW2_V * 100 + dv)) for dv in (-3.0, 3.0)], 0.0005), 'Ink', mat=Fc, **FLAT)
        a.add(lathe_wind([(0.058, 0.0), (0.058, 0.006), (0.045, 0.006), (0.045, 0.0)], 12), 'ChromeTrim', mat=Fc @ T(LAMP_U, LAMP_V, 0), smooth_angle=50)
        side = 'A' if n > 0 else 'B'
        rot = Matrix.Identity(4) if n > 0 else R(0, 0, 180)
        for k, u in enumerate(ABOARD_U):
            a.socket(f'{side}_Aboard_{k + 1}', mat=T(POST_HX + n * (HEAD_D / 2 + 0.0015), n * u, POST_HZ + ROW1_V) @ rot)
        for k, u in enumerate(CLOCK_U):
            a.socket(f'{side}_Clock_{k + 1}', mat=T(POST_HX + n * (HEAD_D / 2 + 0.0015), n * u, POST_HZ + ROW2_V) @ rot)
        a.socket(f'{side}_ClockWord', mat=T(POST_HX + n * (HEAD_D / 2 + 0.0015 + 0.013), n * WORD_U, POST_HZ + ROW2_V) @ rot)
        a.socket(f'{side}_Lamp', mat=T(POST_HX + n * (HEAD_D / 2 + 0.001), n * LAMP_U, POST_HZ + LAMP_V) @ rot)
    # the horn on the crown, toward face B, 30 deg up
    top = Vector((POST_HX, 0, POST_HZ + 0.31))
    a.add(bm_cyl(0.025, 0.08, 8), 'ChromeTrim', mat=T(*(top + Vector((0, 0, 0.03)))))
    d = Vector((-math.cos(math.radians(30)), 0, math.sin(math.radians(30))))
    base = top + Vector((0, 0, 0.07))
    HB = T(*base) @ d.to_track_quat('Z', 'X').to_matrix().to_4x4()
    a.add(lathe_wind([(0.03, 0.0), (0.025, 0.12), (0.04, 0.22), (0.07, 0.28), (0.12, 0.31)], 12), 'ChromeTrim', mat=HB, smooth_angle=60)
    a.add(lathe_wind([(0.12, 0.31), (0.11, 0.305), (0.0, 0.24)], 12), 'Ink', mat=HB, smooth_angle=60)
    a.socket('HornSpeaker', mat=T(*(base + d * 0.31)) @ d.to_track_quat('X', 'Z').to_matrix().to_4x4())
    a.socket('HornCap', mat=SEAT)
    a.socket('UsePoint', mat=SEAT @ T(0, 0, 0.06))
    LG['post_seat'] = SEAT
    a.col_hull([(0.20 * math.cos(2 * math.pi * k / 12), 0.20 * math.sin(2 * math.pi * k / 12), z) for k in range(12) for z in (0.0, 1.04)])
    a.col((0.54, 0.54, 0.14), (0, 0, 1.00))
    a.col((0.07, 0.07, 1.10), (POST_HX, 0, 1.50))
    a.col((HEAD_D, 1.30, 0.62), (POST_HX, 0, POST_HZ))

    c = lg_asset('SM_ShoreLeavePost_HornCap', "The recall horn's cap (brief section 10): a Hazard Red mushroom r 7.5, 6 tall, domed, on a short stem. Pivot: its seat (the post's HornCap socket); the code pushes it 2 cm along -Z on Use (0.15 s down, back up). No collision (the post's console UCX covers it).", nocol=True)
    c.add(bm_cyl(0.045, 0.025, 12), 'HazardRed', (0, 0, 0.0125))
    c.add(lathe_wind([(0.075, 0.022), (0.075, 0.035), (0.068, 0.048), (0.05, 0.056), (0.026, 0.06), (0.0, 0.061)], 16),
          'HazardRed', smooth_angle=60)
    c.add(bm_disc(0.075, 16), 'HazardRed', mat=T(0, 0, 0.022) @ R(180, 0, 0))
    for st, sw in (('Off', 'PanelSlate'), ('On', 'GoGreen_Lamp')):
        l_ = lg_asset(f'SM_ShoreLeavePost_Lamp_{st}', f"The post's ALL ABOARD lamp {st} (brief section 10): a {sw} lens r 4.5 {'on MI_Palette_Lamp, lit only after the horn once everyone is aboard, steady' if st == 'On' else '(unlit)'}; it sits in the head's chrome ring. Pivot = the A_Lamp / B_Lamp socket, +X out. No collision.", nocol=True)
        l_.add(lathe_wind([(0.045, 0.0), (0.045, 0.004), (0.035, 0.009), (0.018, 0.012), (0.0, 0.0125)], 12), sw, mat=R(0, 90, 0), smooth_angle=60)


FLIP_W, FLIP_H, FLIP_D = 0.10, 0.14, 0.012


def _flip_card(name, note, sw, w, lines):
    a = lg_asset(name, note, nocol=True)
    a.add(bm_prism(rrect(FLIP_H, w, 0.01, 2), 0.0, FLIP_D), sw, mat=R(0, 90, 0), **FLAT)
    Fc = T(FLIP_D, 0, 0) @ R(90, 0, 90)
    a.add(bm_flat_polys([[(-w / 2 + 0.003, -0.002), (w / 2 - 0.003, -0.002), (w / 2 - 0.003, 0.002), (-w / 2 + 0.003, 0.002)]], 0.0015),
          'PanelSlate', mat=Fc, **FLAT)
    for s_, cap, v in lines:
        text(a, s_, cap, 'Starlight', Fc, 0, v, 0.001, max_w=w - 0.02, res=2)
    return a


def _lg_flip():
    for d in list('0123456789') + ['Blank', 'Slash']:
        s_ = {'Blank': None, 'Slash': '/'}.get(d, d)
        _flip_card(f'SM_Flip_Card_{d}', f"Flip-digit card {d} (brief section 11): an Ink card 10 W x 14 H x 1.2 D, corners r 1, a Panel Slate hinge slot 0.4 tall across the middle (the split-flap line, over the figure), {'the figure ' + repr(s_) + ' in Starlight, cap 10' if s_ else 'no figure'}. Never lit. Pivot: the back face centre, +X out (the face), +Z up. Swap the static mesh on a seat to change a figure. No collision.",
                   'Ink', FLIP_W, [(s_, 0.10, 0.0)] if s_ else [])
    for nm, sw, lines in (('Aboard', 'Ink', [('ABOARD', 0.06, 0.0)]), ('SoulsAboard', 'Ink', [('SOULS', 0.045, 0.033), ('ABOARD', 0.045, -0.033)]),
                          ('Recall', 'HazardRed', [('RECALL', 0.08, 0.0)]), ('Blank', 'Ink', [])):
        _flip_card(f'SM_Flip_Word_{nm}', f"Flip word card {nm} (brief section 11): a {sw} card 34 W x 14 H x 1.2 D with the hinge line{', ' + ' / '.join(l[0] for l in lines) + ' in Starlight' if lines else ''}{' (the only coloured card: drops over the clock when the horn sounds)' if nm == 'Recall' else ''}. Pivot: the back face centre, +X out. No collision.",
                   sw, 0.34, lines)
    f = lg_asset('SM_Flip_FlapTop', "The falling half-flap (brief section 11, Could): the top half of a unit card (10 W x 7 H x 0.6 D, Ink) hinged at its bottom edge; rotate it down 180 deg in 0.12 s over a changing card and swap the new mesh in at the half-way point. Pivot: the hinge (bottom edge centre, back face), +X out. No collision.", nocol=True)
    f.add(lbox(0.006, FLIP_W, 0.07), 'Ink', (0.003, 0, 0.035))


REP_WORD_U = -0.276
REP_CARD_U = [-0.036 + 0.108 * k for k in range(5)]


def _lg_repeater():
    a = lg_asset('SM_Cabin_AboardRepeater', "The cabin's ABOARD repeater (brief section 12): a Hull Cream plate 100 W x 26 H x 3 with a 1.5 Panel Slate rim and four chrome screws, seats for one word card and five unit cards in a row: [word] d d / d d (Ink seat panels). Placed on bulkhead A's cabin face over the inner door: HF (1225, 0, 265), world (0, -1625, 300), yaw -90. Pivot: the plate's back centre, +X out of the cabin face. Sockets Word, Card_1..5 (+X out). No collision (above head height on the wall).", nocol=True)
    a.add(lbox(0.03, 1.00, 0.26), 'PanelSlate', (0.015, 0, 0))
    a.add(lbox(0.004, 0.97, 0.23), 'HullCream', (0.031, 0, 0))
    Fc = T(0.033, 0, 0) @ R(90, 0, 90)
    a.add(bm_flat_polys([rrect(0.355, 0.155, 0.008, 1, REP_WORD_U, 0), rrect(0.225, 0.155, 0.008, 1, (REP_CARD_U[0] + REP_CARD_U[1]) / 2, 0),
                         rrect(0.115, 0.155, 0.008, 1, REP_CARD_U[2], 0), rrect(0.225, 0.155, 0.008, 1, (REP_CARD_U[3] + REP_CARD_U[4]) / 2, 0)],
                        0.0), 'Ink', mat=Fc, **FLAT)
    for su in (-1, 1):
        for sv in (-1, 1):
            a.add(rivet(0.008, 5), 'ChromeTrim', mat=Fc @ T(su * 0.47, sv * 0.10, 0))
    a.socket('Word', (0.0335, REP_WORD_U, 0))
    for k, u in enumerate(REP_CARD_U):
        a.socket(f'Card_{k + 1}', (0.0335, u, 0))


def lounge_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Lounge'
    _lg_shell()
    _lg_archway()
    _lg_window()
    _lg_telescope()
    for k in VENDING:
        _lg_vending(k)
    _lg_booth()
    _lg_gibby_board()
    _lg_bench()
    _lg_lamp_set()
    _lg_staff()
    _lg_post()
    _lg_flip()
    _lg_repeater()
    SECTION = keep


# ================================================================ placements (the brief's table, HF cm + UE world yaw)
PLACE = {
    'Telescope_T1': ('SM_Lounge_Telescope', (-330, -1250, 0), 180), 'Telescope_T2': ('SM_Lounge_Telescope', (-660, -1250, 0), 180),
    'Telescope_T3': ('SM_Lounge_Telescope', (-990, -1250, 0), 180),
    'Bench_B1': ('SM_Lounge_Bench', (-260, -880, 0), 180), 'Bench_B2': ('SM_Lounge_Bench', (-720, -880, 0), 180),
    'Vending_Fizz': ('SM_Lounge_Vending_Fizz', (-780, -470, 0), 180), 'Vending_Snax': ('SM_Lounge_Vending_Snax', (-890, -470, 0), 180),
    'Vending_Sundae': ('SM_Lounge_Vending_Sundae', (-1000, -470, 0), 180),
    'PhotoBooth': ('SM_Lounge_PhotoBooth', (-1190, -955, 0), -90), 'GibbyBoard': ('SM_Lounge_GibbyBoard', (-1200, -1120, 0), -90),
    'Sputnik_1': ('SM_Lounge_SputnikLamp', (-300, -900, 285), 0), 'Sputnik_2': ('SM_Lounge_SputnikLamp', (-660, -900, 285), 0),
    'Sputnik_3': ('SM_Lounge_SputnikLamp', (-1000, -900, 285), 0),
    'MoonRock': ('SM_Lounge_MoonRock', (-140, -1330, 0), 0),
    'Poster': ('SM_Lounge_Poster_ShoreLeave', (-80, -760, 165), 90),
    'HornSpeaker_In': ('SM_Lounge_HornSpeaker', (-80, -900, 270), 90),
    'StaffDoor': ('SM_Lounge_StaffDoor', (-1240, -515, 0), -90),
    'Crate_1a': ('SM_Lounge_SupplyCrate', (-1410, -570, 0), 90), 'Crate_1b': ('SM_Lounge_SupplyCrate', (-1410, -570, 50), 90),
    'Crate_2a': ('SM_Lounge_SupplyCrate_MoreNapkins', (-1510, -570, 0), 90),
    'Crate_2b': ('SM_Lounge_SupplyCrate_MoreNapkins', (-1510, -570, 50), 90),
    'Crate_3a': ('SM_Lounge_SupplyCrate_Spoons', (-1610, -570, 0), 90), 'Crate_3b': ('SM_Lounge_SupplyCrate_Spoons', (-1610, -570, 50), 90),
    'MopBucket': ('SM_Lounge_MopBucket', (-1285, -455, 0), 180),
    'Post': ('SM_ShoreLeavePost', (-180, -170, 0), -45),
}
ATTRACT = [('Telescope_1', 'Telescope_T1', 'Attract'), ('Telescope_2', 'Telescope_T2', 'Attract'), ('Telescope_3', 'Telescope_T3', 'Attract'),
           ('Vending_1', 'Vending_Fizz', 'Attract'), ('Vending_2', 'Vending_Snax', 'Attract'), ('Vending_3', 'Vending_Sundae', 'Attract'),
           ('PhotoBooth_1', 'PhotoBooth', 'Attract'), ('PhotoBooth_2', 'GibbyBoard', 'Attract'),
           ('Bench_1a', 'Bench_B1', 'Attract_2'), ('Bench_1b', 'Bench_B1', 'Attract_1'),     # the brief's a = HF far end
           ('Bench_2a', 'Bench_B2', 'Attract_2'), ('Bench_2b', 'Bench_B2', 'Attract_1')]


def _ue_world(place_key, local=None):
    """World (UE cm) position and yaw of a placed prop, or of a Blender-local matrix on it."""
    nm, (x, y, z), yaw = PLACE[place_key]
    wx, wy, wz = world_of_hf(x, y, z)
    if local is None:
        return (wx, wy, wz), yaw
    p = local.translation
    lx, ly, lz = p.x * 100, -p.y * 100, p.z * 100           # UE local
    xd = local.to_3x3() @ Vector((1, 0, 0))
    dx, dy = xd.x, -xd.y
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    pos = (wx + lx * c - ly * s_, wy + lx * s_ + ly * c, wz + lz)
    fy = math.degrees(math.atan2(dx * s_ + dy * c, dx * c - dy * s_))
    return pos, fy


def lounge_post_build():
    def sk(asset, name):         # the main script's sk() is defined after the post-build pass
        return dict(ASSETS[asset].sockets)[name]
    for nm, a in ASSETS.items():
        if a.section != 'Lounge':
            continue
        b = LG_BUDGET.get(nm, 200 if nm.startswith('SM_Flip_Card') else 300)
        print(f'LOUNGE TRIS {nm}: {a.tris} / {b}' + ('  OVER BUDGET' if a.tris > b else ''))
    tot = sum(a.tris for a in ASSETS.values() if a.section == 'Lounge' and not a.name.startswith(('SM_Flip', 'SM_ShoreLeave', 'SM_Cabin')))
    print(f'LOUNGE TRIS set (one of each mesh, no post/cards/repeater): {tot}')
    print(f'LOUNGE stars on the card: {LG["stars"]}')
    for key, pk, sn in ATTRACT:
        nm = PLACE[pk][0]
        pos, fy = _ue_world(pk, sk(nm, sn))
        print(f'LOUNGE ATTRACT {key}: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f}) facing yaw {fy:.0f}  (from {nm} {sn})')
    for pk in ('PhotoBooth', 'Bench_B1', 'Bench_B2'):
        nm = PLACE[pk][0]
        for sn in ('Sit', 'Sit_1', 'Sit_2', 'Lie'):
            if sn in dict(ASSETS[nm].sockets):
                pos, fy = _ue_world(pk, sk(nm, sn))
                print(f'LOUNGE SOCKET {pk}.{sn}: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f}) yaw {fy:.0f}')
    for nm in ('HornSpeaker_Out',):
        p = sk('SM_Lounge_Archway', nm).translation
        print(f'LOUNGE SOCKET Archway.{nm}: HF ({p.x * 100:.0f}, {-p.y * 100:.0f}, {p.z * 100:.0f}) = world {world_of_hf(p.x * 100, -p.y * 100, p.z * 100)}')
    for nm in COR_LAMPS:
        p = sk('SM_Lounge_Corridor', nm).translation
        print(f'LOUNGE SOCKET Corridor.{nm}: world {tuple(round(v) for v in world_of_hf(p.x * 100, -p.y * 100, p.z * 100))}')
    for pk in ('Sputnik_1', 'Sputnik_2', 'Sputnik_3', 'HornSpeaker_In', 'Post'):
        pos, yaw = _ue_world(pk)
        print(f'LOUNGE PLACE {pk}: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f}) yaw {yaw}')
    pos, fy = _ue_world('HornSpeaker_In', sk('SM_Lounge_HornSpeaker', 'HornSpeaker'))
    print(f'LOUNGE SOCKET HornSpeaker_In.HornSpeaker: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f})')
    pos, fy = _ue_world('Post', sk('SM_ShoreLeavePost', 'HornSpeaker'))
    print(f'LOUNGE SOCKET Post.HornSpeaker: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f}) yaw {fy:.0f}')
    pos, fy = _ue_world('Post', sk('SM_ShoreLeavePost', 'UsePoint'))
    print(f'LOUNGE SOCKET Post.UsePoint: world ({pos[0]:.0f}, {pos[1]:.0f}, {pos[2]:.0f})')
    # the post against the berth (the F7 arms, pylon and collar): nearest berth vertex below 2.6 m, horizontal cm
    if 'SM_Depot_Berth' in ASSETS:
        me = ASSETS['SM_Depot_Berth'].obj.data
        pc = H(-180, -170)
        near = min(((Vector((v.co.x, v.co.y)) - pc.xy).length, v.co) for v in me.vertices if v.co.z < 2.6)
        print(f'LOUNGE POST clearance: post axis to the nearest berth geometry below 2.6 m {near[0] * 100:.0f} cm '
              f'(at HF ({near[1].x * 100:.0f}, {-near[1].y * 100:.0f}, {near[1].z * 100:.0f})); post radius 30 (plinth), head half-width 65')
        bl = [v.co for v in me.vertices]
        bm_ = ASSETS['SM_Lounge_Archway'].obj.data
        bv = [v.co for v in bm_.vertices if v.co.z > BLADE_Z0 / 100 - 0.01 and -v.co.y > -415 / 100]
        dmin = min((a_ - b_).length for a_ in bv[::3] for b_ in bl[::7])
        print(f'LOUNGE BLADE clearance to the berth (pylons, beam): {dmin * 100:.0f} cm')
    for s_, cap_, w_, k_, av_ in LG.get('labels', []):
        print(f'LOUNGE LABEL {s_!r} cap {cap_ * 100:.0f} bold: natural width {w_ * 100:.1f} cm, room {av_ * 100:.1f} cm, '
              f'sideways scale {k_:.2f}')
    print(f'LOUNGE GIBBY face hole centre Z {LG["gibby_face_z"]:.0f} (brief 160 +-5); board top Z 238')
    print(f'LOUNGE STAFFDOOR leaf free edge at local ({(LG["leaf_m"] @ Vector((0, -1.05, 0))).x * 100:.0f}, '
          f'{(LG["leaf_m"] @ Vector((0, -1.05, 0))).y * 100:.0f}) cm (Blender), hinge at (-20, 53)')


# ================================================================ previews
def lg_group(key, objs):
    LGV.setdefault(key, []).extend(objs if isinstance(objs, list) else [objs])


POST_STATES = [
    ('start', ['Blank', '4', 'Slash', 'Blank', '4'], ['1', '3', '0'], False, False),
    ('running', ['Blank', '7', 'Slash', '1', '2'], ['0', '4', '7'], False, False),
    ('horn', ['Blank', '9', 'Slash', '1', '2'], None, True, False),
    ('all_aboard', ['1', '2', 'Slash', '1', '2'], None, True, True),
]


def _post_inst(M_, state, faces=('A', 'B')):
    _nm, ab, clk, recall, lamp = state
    objs = [inst('SM_ShoreLeavePost', M_), inst('SM_ShoreLeavePost_HornCap', M_ @ sk('SM_ShoreLeavePost', 'HornCap'))]
    for f in faces:
        for k, d in enumerate(ab):
            objs.append(inst(f'SM_Flip_Card_{d}', M_ @ sk('SM_ShoreLeavePost', f'{f}_Aboard_{k + 1}') @ scl(1.4)))
        if recall:
            objs.append(inst('SM_Flip_Word_Recall', M_ @ sk('SM_ShoreLeavePost', f'{f}_ClockWord')))
        else:
            for k, d in enumerate(clk):
                objs.append(inst(f'SM_Flip_Card_{d}', M_ @ sk('SM_ShoreLeavePost', f'{f}_Clock_{k + 1}')))
        Ml = M_ @ sk('SM_ShoreLeavePost', f'{f}_Lamp')
        objs.append(inst_lamp('SM_ShoreLeavePost_Lamp_On', Ml) if lamp else inst('SM_ShoreLeavePost_Lamp_Off', Ml))
    return objs


def _rep_inst(M_, word, cards):
    objs = [inst('SM_Cabin_AboardRepeater', M_), inst(f'SM_Flip_Word_{word}', M_ @ sk('SM_Cabin_AboardRepeater', 'Word'))]
    for k, d in enumerate(cards):
        objs.append(inst(f'SM_Flip_Card_{d}', M_ @ sk('SM_Cabin_AboardRepeater', f'Card_{k + 1}')))
    return objs


def lounge_previews():
    """The lounge set at the docked pose on the ship layout preview (SLM), the props per the placement table, the post
    (horn sounded), the repeater on bulkhead A; a post-state lineup and a repeater lineup off to the side."""
    global LGC
    LGC = bpy.data.collections.new('PreviewLounge')
    scene.collection.children.link(LGC)
    LGC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = SLM
    set_ = [inst(n, B) for n in ('SM_Lounge_Shell_Interior', 'SM_Lounge_Shell_Exterior', 'SM_Lounge_WindowCard',
                                  'SM_Lounge_WindowGlass', 'SM_Lounge_Corridor')]
    set_.append(inst_lamp('SM_Lounge_Archway', B))
    shut = inst('SM_Lounge_ArchShutter', B)
    shut.hide_render = True
    LG['shutter'] = shut
    if 'SM_Depot_Berth' in ASSETS:
        set_.append(inst('SM_Depot_Berth', B))
    # the berth deck and its rails (the port rail cut at the archway: kept HF X 0 .. -210 and -550 .. -1000)
    deck = [(lbox(9.90, 8.0, 0.30), 'StationPanel', B @ HT(-505, 0, -15))]
    for x0, x1 in ((0, -210), (-550, -1000)):
        deck.append((lbox((x0 - x1) / 100, 0.10, 1.0), 'PanelSlate', B @ HT((x0 + x1) / 2, -405, 50)))
    deck.append((lbox(9.90, 0.10, 1.0), 'PanelSlate', B @ HT(-505, 405, 50)))
    deck.append((lbox(0.10, 8.2, 1.0), 'PanelSlate', B @ HT(-1005, 0, 50)))
    deck.append((lbox(4.0, 4.0, 0.01), 'HiVisYellow', B @ HT(-700, 0, 0.6)))           # the DELIVERIES pad
    deck.append((lbox(3.80, 2.56 / 2, 0.01), 'StationPanel', B @ HT(-700, 0, 0.8)))
    deck.append((lbox(2.56, 0.40, 3.30), 'StationPanel', B @ HT(-700, -370, 165)))   # the depot clock (stand-in)
    deck.append((bm_cyl(0.30, 1.5, 10), 'ShuttleOrange', B @ HT(-940, -310, 75)))        # the pump (stand-in)
    set_.append(pv_mesh('pv_lg_deck', deck))
    lg_group('set', set_)
    props = {}
    for key, (nm, (x, y, z), yaw) in PLACE.items():
        if key == 'Post':
            continue
        m_ = place(x, y, z, yaw)
        o = inst_lamp(nm, m_) if nm == 'SM_Lounge_SputnikLamp' else inst(nm, m_)
        props[key] = (o, m_)
    LG['props'] = props
    inst('SM_Lounge_HornSpeaker', B @ sk('SM_Lounge_Archway', 'HornSpeaker_Out'))
    BO = props['PhotoBooth'][1]
    inst('SM_Lounge_PhotoBooth_Flash_Off', BO @ sk('SM_Lounge_PhotoBooth', 'Flash'))
    LG['booth_m'] = BO
    C1 = B @ sk('SM_Lounge_Corridor', 'Lamp_1')
    C2 = B @ sk('SM_Lounge_Corridor', 'Lamp_2')
    inst_lamp('SM_Lounge_CorridorLamp_On', C1)
    inst('SM_Lounge_CorridorLamp_Off', C2)
    LG['cor_lamps'] = (C1, C2)
    # the post (horn sounded, 9 / 12 aboard)
    PM = place(-180, -170, 0, -45)
    LG['post_m'] = PM
    _post_inst(PM, POST_STATES[2])
    # passengers (grey-box stand-ins): at telescope 1, by the vending, a Panel Slate one before the ship-end wall's dado,
    # one in the booth (feet under the curtain), one posing at BE GIBBY, a sleeper on bench B1, one sitting on B2
    T1 = props['Telescope_T1'][1]
    standin('pv_lg_p1', T1 @ sk('SM_Lounge_Telescope', 'Attract') @ T(0.25, 0, 0), 'Regolith', 'SM_Pax_Hat_Pillbox')
    V2 = props['Vending_Snax'][1]
    standin('pv_lg_p2', V2 @ sk('SM_Lounge_Vending_Snax', 'Attract') @ T(0.45, 0, 0), 'SunsetHaze', 'SM_Pax_Hat_Fedora')
    standin('pv_lg_p3', SLM @ HT(-150, -800) @ R(0, 0, 90), 'PanelSlate', 'SM_Pax_Hat_SunHat')
    standin('pv_lg_p4', BO @ T(-0.08, 0, -0.06) @ R(0, 0, 180), 'WalnutVeneer', 'SM_Pax_Hat_Bowler', seated=True)
    GB = props['GibbyBoard'][1]
    standin('pv_lg_p5', GB @ sk('SM_Lounge_GibbyBoard', 'Attract'), 'StationPanel', 'SM_Pax_Hat_Bowler')
    L1 = props['Bench_B1'][1] @ sk('SM_Lounge_Bench', 'Lie')
    pv_mesh('pv_lg_sleeper', [(bm_capsule(0.17, 1.30, 12), 'Regolith', L1 @ T(0, 0, 0.12) @ R(0, 90, 0)),
                              (bm_sphere(0.11, 12, 8), 'Regolith', L1 @ T(0.72, 0, 0.16))])
    S2 = props['Bench_B2'][1] @ sk('SM_Lounge_Bench', 'Sit_1')
    standin('pv_lg_p6', S2 @ T(-0.13, 0, -0.56 + 0.10), 'SunsetHaze', 'SM_Pax_Hat_Pillbox', seated=True)
    # review 1: this walnut stand-in stood in front of telescope T1's post and read as a walnut post; now Regolith, beside it
    standin('pv_lg_p7', SLM @ HT(-1080, -1290) @ R(0, 0, 180), 'Regolith', 'SM_Pax_Hat_Fedora')
    # the repeater on bulkhead A (cabin face HF X 1225), ABOARD 9 / 12
    RM = SLM @ T(12.0, 0, 0) @ T(sk('SM_Ship_BulkheadA', 'Stage9').translation.x, 0, 2.65)
    LG['rep_m'] = RM
    _rep_inst(RM, 'Aboard', ['Blank', '9', 'Slash', '1', '2'])
    # lineups, at HF X -2600 .. off the far side of the depot (port side)
    LX = SLM @ HT(-2400, -2600, 0)
    LG['LX'] = LX
    pv_mesh('pv_lg_lineup_floor', [(lbox(22.0, 8.0, 0.1), 'StationPanel', LX @ T(-4.0, 0, -0.05))])
    LG['lineA'], LG['lineB'] = [], []
    for k, st in enumerate(POST_STATES):
        mA = LX @ T(0, -2.1 + 1.4 * k, 0)          # face A looks +X: seen from +X, start .. all aboard left to right
        _post_inst(mA, st, faces=('A',))
        LG['lineA'].append(mA)
        mB = LX @ T(-8.0, 2.1 - 1.4 * k, 0)        # face B looks -X: seen from -X, the same order
        _post_inst(mB, st, faces=('B',))
        LG['lineB'].append(mB)
    RL = LX @ T(7.5, -9.0, 0)
    LG['rep_line'] = RL
    pv_mesh('pv_lg_rep_wall', [(lbox(0.1, 2.8, 1.9), 'HullCream', RL @ T(-0.05, 0, 1.6))])
    _rep_inst(RL @ T(0, -0.6, 1.95), 'Aboard', ['Blank', '9', 'Slash', '1', '2'])
    _rep_inst(RL @ T(0, -0.6, 1.40), 'SoulsAboard', ['1', '2', 'Blank', 'Blank', 'Blank'])
    _rep_inst(RL @ T(0, 0.6, 1.95), 'Blank', ['Blank'] * 5)
    for d, r_ in (('0123456789', 0), ):
        for k, ch in enumerate(d):
            inst(f'SM_Flip_Card_{ch}', RL @ T(0, -0.495 + 0.11 * k, 0.95))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        LGC.objects.link(o)


# ================================================================ renders
def _lg_sample(fname, pts):
    """Luma (Rec.709 of the sRGB render, 0-255) at labelled world points in a rendered tile: the median of a 3 x 3 block."""
    from bpy_extras.object_utils import world_to_camera_view
    import numpy as np
    img = bpy.data.images.load(os.path.join(OUT, 'Renders', fname))
    W_, H_ = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(H_, W_, 4)
    bpy.data.images.remove(img)
    res = {}
    for lab, p in pts:
        c = world_to_camera_view(scene, cam, Vector(p))
        x_, y_ = int(c.x * W_), int(c.y * H_)
        if 1 <= x_ < W_ - 1 and 1 <= y_ < H_ - 1 and c.z > 0:
            blk = px[y_ - 1:y_ + 2, x_ - 1:x_ + 2, :3].reshape(-1, 3) @ np.array([0.2126, 0.7152, 0.0722])
            res[lab] = float(np.median(blk)) * 255
            print(f'LOUNGE GREY {fname[:-4]} {lab}: {res[lab]:.0f}')
        else:
            print(f'LOUNGE GREY {fname[:-4]} {lab}: off frame')
    return res


def _lg_zzz_tile(fname, W, H_):
    """The Zzz sticker over a mood face, on a Hull Cream and a deep-space strip: full size (256 face + 128 Zzz) and at
    a quarter (64 + 32), composited from the PNGs."""
    import numpy as np
    icons = os.path.join(OUT, 'Textures', 'Icons')

    def load(n):
        im = bpy.data.images.load(os.path.join(icons, n + '.png'))
        w, h = im.size
        a = np.array(im.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1]      # top row first
        bpy.data.images.remove(im)
        return a

    def down(a, k):
        h, w = a.shape[:2]
        pm = a.copy()
        pm[..., :3] *= pm[..., 3:4]
        pm = pm.reshape(h // k, k, w // k, k, 4).mean(axis=(1, 3))
        out = pm.copy()
        out[..., :3] = np.where(pm[..., 3:4] > 1e-6, pm[..., :3] / np.maximum(pm[..., 3:4], 1e-6), 0)
        return out

    def over(dst, src, x, y):
        h, w = src.shape[:2]
        a = src[..., 3:4]
        dst[y:y + h, x:x + w, :3] = src[..., :3] * a + dst[y:y + h, x:x + w, :3] * (1 - a)
    face = load('T_Mood_Fine')
    zzz = load('T_Pax_Asleep_Zzz')
    out = np.ones((H_, W, 4), dtype=np.float32)
    cream = hex_srgb(SW[IDX['HullCream']][1])
    space = hex_srgb(SW[IDX['DeepSpaceGlass']][1])
    out[:, :W // 2, :3] = cream
    out[:, W // 2:, :3] = space
    for x0 in (20, W // 2 + 20):
        over(out, face, x0, 150)
        over(out, zzz, x0 + 256 - 96, 150 - 40)
        f4, z4 = down(face, 4), down(zzz, 4)
        over(out, f4, x0 + 300, 250)
        over(out, z4, x0 + 300 + 64 - 24, 250 - 10)
    im = bpy.data.images.new(fname, W, H_, alpha=False)
    im.pixels.foreach_set(out[::-1].ravel())
    im.filepath_raw = os.path.join(OUT, 'Renders', fname)
    im.file_format = 'PNG'
    im.save()
    bpy.data.images.remove(im)


def lounge_renders():
    if os.environ.get('LOUNGE_NORENDER'):
        return
    SLC.hide_render = False
    LGC.hide_render = False
    hide = []
    for nm in ('pv_sl_depot', 'pv_sl_space', 'pv_sl_stars', 'pv_sl_planet'):
        o = bpy.data.objects.get(nm)
        if o is not None:
            hide.append((o, o.hide_render))
            o.hide_render = True
    lights = []

    def lamp(loc, e=150, col='FFF6D8', size=0.3):
        pl = bpy.data.lights.new(f'LGLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin(col)[:3]
        pl.shadow_soft_size = size
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
        return po
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    W, H_ = 800, 450
    scene.render.resolution_x, scene.render.resolution_y = W, H_
    tiles = []

    def ts(loc, target, lens_=24):
        tiles.append(f'_lg{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens_)
        return tiles[-1]

    def V(x, y, z):
        return tuple(SLM @ H(x, y, z))
    se, wm = (float(v) for v in os.environ.get('LOUNGE_LIGHT', '1400,0.6').split(','))
    suns = [(o.data, o.data.energy) for o in bpy.data.objects if o.type == 'LIGHT' and o.data.type == 'SUN']
    bgs = ([(n, n.inputs[1].default_value) for n in scene.world.node_tree.nodes if n.type == 'BACKGROUND']
           if scene.world and scene.world.use_nodes else [])

    def indoor(on):
        for d_, e_ in suns:
            d_.energy = e_ * (0.25 if on else 1.0)
        for n_, e_ in bgs:
            n_.inputs[1].default_value = e_ * (wm if on else 1.0)
    # interior lights: the three sputniks (warm), a weak fill over the middle, the corridor's Lamp_1 (cool), none at Lamp_2
    lit = [lamp(V(x, LAMP_Y, LAMP_Z - 5), se, 'FFE9C4', 0.5) for x in LAMP_XS]
    lit.append(lamp(V(-660, -600, 250), se * 0.35, 'FFF1DC', 1.0))
    lit.append(lamp(V(-660, -1200, 300), se * 0.35, 'FFF1DC', 1.0))
    c1 = LG['cor_lamps'][0].translation
    lit.append(lamp(tuple(c1 + Vector((0, 0, -0.25))), 90, 'EAF2FF', 0.2))
    indoor(True)
    print(f'LOUNGE light: sputniks {se:.0f} W each, fills {se * 0.35:.0f} W, corridor 90 W; sun x0.25, world x{wm} for the interior tiles')
    # 1. the lounge from the archway (eye 165)
    f1 = ts(V(-380, -385, 165), V(-640, -1390, 135), 20)
    _lg_sample(f1, [('carpet', V(-560, -1000, 0.5)), ('wall cream (ship-end)', V(-81, -1150, 230)),
                    ('dado (ship-end)', V(-81.6, -1150, 45)), ('window sky', V(-1080, Y_CARD + 0.2, 280)),
                    ('planet', V(PLANET[0] - 30, Y_CARD + 0.4, PLANET[1] + 20)),
                    ('ring', V(LG['ring_pt'][0], Y_CARD + 0.7, LG['ring_pt'][1])),
                    ('telescope head T3', tuple(LG['props']['Telescope_T3'][1] @ Vector((0, 0, 1.58)))),
                    ('Panel Slate passenger head', tuple((SLM @ HT(-150, -800, 162)).translation)),
                    ('wall behind that head', V(-81, -940, 170))])
    # 2. the window card close: the planet, the seam, the plaque, the curl
    ts(V(-840, -1030, 205), V(-840, -1400, 185), 18)
    # 3. the three vending machines
    f3 = ts(V(-890, -900, 150), V(-890, -470, 105), 22)
    _lg_sample(f3, [(f'vending {k}', tuple(LG['props'][f'Vending_{k}'][1] @ Vector((0.31, -0.40, 1.60)))) for k in VENDING]
               + [('wall cream (near)', V(-1150, -431, 200))])
    # 4. the booth (a passenger on the stool, the feet under the curtain) and BE GIBBY
    ts(V(-820, -1020, 150), V(-1190, -1040, 105), 22)
    # 5. the STAFF ONLY corner and the corridor through the propped door
    f5 = ts(V(-940, -700, 165), V(-1300, -520, 120), 22)
    lm = LG['props']['StaffDoor'][1]
    _lg_sample(f5, [('STAFF ONLY leaf', tuple(lm @ LG['leaf_m'] @ Vector((-0.06, -0.25, 0.80)))),
                    ('aft wall cream', V(-1239, -760, 200))])
    indoor(False)
    for o in lit:
        o.hide_render = True
    # 6. the archway and the blade sign from the rear door (the post in front)
    lamp(V(-300, 300, 600), 600)
    f6 = ts(V(-20, 40, 168), V(-340, -360, 300), 20)          # from the rear door's centre (eye 168)
    _lg_sample(f6, [('arch band', V(XC + ARCH_W + 10, -394, 60)), ('outer wall', V(-120, -409, 150)),
                    ('blade cream', V(XC + 6.5, -360, BLADE_Z0 + 8)), ('post head', tuple(LG['post_m'] @ Vector((POST_HX + 0.112, 0.58, POST_HZ - 0.24)))),
                    ('horn cap', tuple(LG['post_m'] @ LG['post_seat'] @ Vector((0.0, 0, 0.061)))),
                    ('horn collar', tuple(LG['post_m'] @ LG['post_seat'] @ Vector((0.115, 0, 0.031))))])
    # 7, 8. the post's four states, face A and face B
    LX = LG['LX']
    lamp(tuple((LX @ T(3.0, 0.0, 3.2)).translation), 500)
    lamp(tuple((LX @ T(-11.0, 0.0, 3.2)).translation), 500)
    f7 = ts(tuple((LX @ T(4.7, 0.0, 1.72)).translation), tuple((LX @ T(0.0, 0, 1.62)).translation), 28)
    mA = LG['lineA'][0]
    _lg_sample(f7, [('post head (A)', tuple(mA @ Vector((POST_HX + 0.112, 0.40, POST_HZ - 0.24)))),
                    ('card Ink (blank tens)', tuple(mA @ sk('SM_ShoreLeavePost', 'A_Aboard_1') @ Vector((0.013, 0.03, 0.04)))),
                    ('horn cap', tuple(mA @ LG['post_seat'] @ Vector((0.0, 0, 0.061)))),
                    ('horn collar', tuple(mA @ LG['post_seat'] @ Vector((0.115, 0, 0.031))))])
    ts(tuple((LX @ T(-12.7, 0.0, 1.72)).translation), tuple((LX @ T(-8.0, 0, 1.62)).translation), 28)
    # 9. the repeater from the cabin's far seat (5.3 m), 10. the repeater words lineup
    RM = LG['rep_m']
    rp = RM.translation
    lamp(tuple(rp + Vector((2.0, 0.6, -0.4))), 200)
    lamp(tuple(rp + Vector((4.0, -0.6, -0.4))), 200)
    ts(tuple(rp + Vector((5.3, 0.55, -1.5))), tuple(rp), 35)
    RL = LG['rep_line']
    lamp(tuple((RL @ T(2.0, 0, 2.2)).translation), 150)
    ts(tuple((RL @ T(3.2, 0.0, 1.70)).translation), tuple((RL @ T(0, 0.0, 1.70)).translation), 35)
    # 11. the Zzz sticker over a mood face
    tiles.append('_lg_zzz.png')
    _lg_zzz_tile(tiles[-1], W, H_)
    contact_sheet(tiles, 3, '41_Lounge.png', '41_Lounge_Gray.png')
    for o, h_ in hide:
        o.hide_render = h_
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    LGC.hide_render = True
    SLC.hide_render = True
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
