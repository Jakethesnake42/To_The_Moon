"""Cabin refit C1 art (Docs/ShipLayout_Plan.md section 19; brief Docs/Art/Brief_CabinRefit.md; style Docs/ArtStyle.md).

  SM_Cockpit_JumpSeat, _Pan, _Lamp_Off / _On, _Fasten_Off / _On    the crew jump seats on bulkhead B's cockpit face (1)
  SM_ShipExt_Roundel                                                the Gibby roundel on the hull's Roundel_* sockets (2)
  SM_RepairLocker (added to)                                        the SHIP MAP plate over the old porthole cut-out (3)
  SM_Cabin_GalleyFascia                                             REFRESHMENT & RELIEF CENTRE over the galley (4)
  SM_Cabin_WC_Shell, _DoorLeaf, _DoorLeaf_Fore, _Slider_Vacant /
  _Occupied, _Loo                                                   the toilet cubicle, starboard forward corner (5)

build_ship.py carries the rest of C1: SM_Ship_CabinSegment_Solid, the hull to X 2050 with its Roundel_* sockets, the
rails (NOSE_DX), reel 1 in the Fore pose and the preview moved 2 m forward.

Not run on its own: build_first_playable.py exec's this file after build_blowout.py and calls refit_meshes() before its
build loop, refit_post_build() after it, refit_previews() before the FBX export and refit_renders() at the end.
`--only Refit` exports this section plus the assets tagged also=('Refit',) (the solid cabin segment, the hull, the
repair locker) and renders 43_CabinRefit.png (+ _Gray). REFIT_NORENDER=1 skips the renders.

Frames. HF as build_ship.py (cm, +X nose, +Y starboard, +Z up); Blender is (x, -y, z) / 100. UE world = (HF Y,
-400 - HF X, 35 + HF Z). Blender meshes import with Y flipped, so a brief's UE-local +Y is Blender -Y: the cubicle's
"outboard +Y" is built at Blender -Y (_wy below).
"""

RF = {}                                        # shared data: labels, placements, numbers for the checks
RFC = None
RF_BUDGET = {'SM_Cockpit_JumpSeat': 650, 'SM_Cockpit_JumpSeat_Pan': 450, 'SM_Cockpit_JumpSeat_Lamp_Off': 60,
             'SM_Cockpit_JumpSeat_Lamp_On': 60, 'SM_Cockpit_JumpSeat_Fasten_Off': 80, 'SM_Cockpit_JumpSeat_Fasten_On': 80,
             'SM_ShipExt_Roundel': 120, 'SM_Cabin_GalleyFascia': 450, 'SM_Cabin_WC_Shell': 800,
             'SM_Cabin_WC_DoorLeaf': 150, 'SM_Cabin_WC_DoorLeaf_Fore': 150, 'SM_Cabin_WC_Slider_Vacant': 60,
             'SM_Cabin_WC_Slider_Occupied': 60, 'SM_Cabin_WC_Loo': 400, 'SM_Ship_CabinSegment_Solid': 3000}

# ---- placements (HF cm; UE yaw)
JS_PIVOT = {'Port': (2015.0, -120.0, 0.0), 'Stbd': (2015.0, 120.0, 0.0)}    # bulkhead B's cockpit face, facing the nose
WC_PIVOT = (1905.0, 110.0, 0.0)                                             # the cubicle's inboard aft corner, floor
FASCIA_C = (1902.0, 108.0, 227.0)                                           # the fascia's back centre
LOCKER_REFIT = (1900.0, -200.0, 0.0)                                        # F5_RepairLocker, port wall, UE yaw +90
FIZZ_REFIT = (1845.0, 165.0, 0.0)                                           # PX_GibbyFizz, UE yaw 180
SEAT_ROWS = (1450.0, 1600.0, 1750.0)
NEW_HANDLES = [('Rib1800_P', 1800, -188, '+Y'), ('Rib1800_S', 1800, 188, '-Y'), ('BhdBCabin_P', 2000, -180, '-X')]

# ---- jump seat (Blender local = the brief's frame: +X out of the wall to the nose, +Y the sitter's left, +Z up)
JS_HINGE = (0.06, 0.47)                        # the pan's hinge axis (X, Z): its top back edge, so folded it lies in front of the back
JS_LAMP = (0.06, 0.18, 1.20)                   # the belt lamp's base on the frame's top edge (sitter's left)
JS_FASTEN = (0.03, 0.0, 1.28)                  # the mini FASTEN sign's face

# ---- the cubicle (shell frame: +X nose, UE +Y outboard = Blender -Y, +Z up; pivot = the inboard aft corner, floor)
WC_L, WC_H, WC_T = 0.90, 2.05, 0.04
WC_X1 = 0.945                                  # the inboard wall and roof run on to 5 mm short of bulkhead B (HF 2000)
WC_DOOR = (0.14, 0.76, 1.92)                   # the opening: x0, x1, top
WC_PLANE = 0.02                                # the door leaves' centre plane (UE y)
WC_LEAF = (0.30, 1.90, 0.03)


def _wy(y_ue):
    return -y_ue


def _wc_arc_y(z, r=1.99):
    """The cabin's inner hull (r 2.00 round (0, 1.50); straight below 1.50) at height z, as shell UE y (outboard)."""
    yh = r if z <= SH_WALL else math.sqrt(max(r * r - (z - SH_WALL) ** 2, 0.0))
    return yh - WC_PIVOT[1] / 100.0


def _rf_asset(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    a.section = 'Refit'
    return a


def _rf_label(a, s, cap, sw, F, u, v, z, room, kmin=0.75, res=1):
    """Text centred at (u, v) on frame F, cap kept, condensed sideways down to kmin to fit room; below that shrunk
    evenly. Logs REFIT LABEL."""
    b = bm_text(s, cap, None, res)
    xs = [q.co.x for q in b.verts]
    w = max(xs) - min(xs)
    cx = (max(xs) + min(xs)) / 2
    k = min(1.0, room / w)
    f = 1.0
    if k < kmin:
        f = room / (w * kmin)
        k = kmin
    a.add(b, sw, mat=F @ T(u, v, z) @ Matrix.Diagonal((k * f, f, 1, 1)) @ T(-cx, 0, 0))
    RF.setdefault('labels', []).append((a.name, s, cap * f, k))


def _rf_arc_label(a, s, cap, sw, F, cx, cy, R_, z, res=1):
    """Text bent round a circle of radius R_ (its cap line's centre) about (cx, cy) on frame F, reading left to right
    over the top."""
    b = bm_text(s, cap, None, res)
    xs = [q.co.x for q in b.verts]
    c0 = (max(xs) + min(xs)) / 2
    for v in b.verts:
        ang = (v.co.x - c0) / R_
        rr = R_ + v.co.y
        v.co = Vector((cx + rr * math.sin(ang), cy + rr * math.cos(ang), 0.0))
    b.normal_update()
    a.add(b, sw, mat=F @ T(0, 0, z))
    RF.setdefault('labels', []).append((a.name, s, cap, 1.0))


def _annulus(ro, ri, n, a0=0.0):
    out = []
    for k in range(n):
        t0, t1 = a0 + 2 * math.pi * k / n, a0 + 2 * math.pi * (k + 1) / n
        out.append([(ro * math.cos(t0), ro * math.sin(t0)), (ro * math.cos(t1), ro * math.sin(t1)),
                    (ri * math.cos(t1), ri * math.sin(t1)), (ri * math.cos(t0), ri * math.sin(t0))])
    return out


def _swoosh(r):
    """badge_lite's teal swoosh (r = the badge's outer radius), as one flat polygon."""
    o_, i_ = [], []
    for k in range(7):
        t = k / 6
        a_ = math.radians(212 + 116 * t)
        th = 0.12 * r * (0.15 + 0.85 * math.sin(math.pi * t))
        o_.append((0.7 * r * math.cos(a_), 0.25 * r + 0.7 * r * math.sin(a_)))
        i_.append(((0.7 * r - th) * math.cos(a_), 0.25 * r + (0.7 * r - th) * math.sin(a_)))
    return o_ + i_[::-1]


# ================================================================ 1. the jump seat
def _rf_jumpseat():
    F = FACE['+X']                                         # drawing x = +Y (the viewer's right, facing the seat), y = Z, z = +X
    a = _rf_asset('SM_Cockpit_JumpSeat', 'Cockpit crew jump seat, the fixed back (Brief_CabinRefit section 1): Panel Slate back frame 50 W x 80 H x 2 (Z 40-120, r 5, 0.8 chamfer) with a 1 cm Chrome lip; a Cabin Teal cushion 44 x 56 x 4 (Z 56-112) as three tufted pads; CREW ONLY (Ink, cap 3.5) on a Hull Cream plate 30 x 6 at Z 113-119; two Chrome barrel hinges r 2 x 8 at Y +-18 on slate brackets, axis along Y at X 6, Z 47; a Chrome lamp ring on the top edge at Y +18 (the sitter\'s left); a slate mini sign housing 16 x 6.5 at Z 128; two Shuttle Orange lap belt halves 5 wide hanging from Z 47 to 32 just outside the pan\'s sides (Y +-24.5) with Chrome buckle halves 4 x 6, so they hang right with the pan down or folded. Pivot on the wall face at floor level under the seat\'s centre line: +X out of the wall (toward the nose), +Y the sitter\'s left (UE local -Y), +Z up. Sockets: SitPoint (27, 0, 47), EyePoint (30, 0, 122: the copilot\'s 75 over the cushion), UsePoint (9, 0, 90: the folded pull tab), Lamp, Fasten, PanHinge (6, 0, 47: the pan\'s pivot; UE pitch +90 folds it up), ExitPoint (75, 0, 0). UCX: one box 6 x 50 x 80.')
    a.add(bm_extrude(rrect(0.50, 0.80, 0.05, 3, 0, 0.80), 0.0, 0.02, cham=0.008, back=False), 'PanelSlate', mat=F)
    a.add(bm_rim(rrect(0.50, 0.80, 0.05, 3, 0, 0.80), rrect(0.48, 0.78, 0.04, 3, 0, 0.80), 0.02, 0.025), 'ChromeTrim', mat=F)
    for z0, z1 in ((0.56, 0.74), (0.75, 0.93), (0.94, 1.12)):          # the tufting grooves: 1 cm gaps between pads
        a.add(bm_extrude(rrect(0.44, z1 - z0, 0.03, 2, 0, (z0 + z1) / 2), 0.02, 0.06, cham=0.01, back=False), 'CabinTeal',
              mat=F, smooth_angle=40)
    a.add(bm_extrude(rect(-0.15, 1.13, 0.15, 1.19), 0.025, 0.028, back=False), 'HullCream', mat=F)
    text(a, 'CREW ONLY', 0.035, 'Ink', F, 0, 1.16, 0.0295, max_w=0.28, res=1)
    for sy in (-1, 1):                                     # the lap belt halves hang from the back beside the pan (both states)
        a.add(bm_box(0.05, 0.006, 0.15), 'ShuttleOrange', (0.09, sy * 0.245, 0.395))
        a.add(bm_box(0.04, 0.01, 0.06, 0.002, 1), 'ChromeTrim', (0.09, sy * 0.248, 0.30))
    hx, hz = JS_HINGE
    for sy in (-1, 1):
        a.add(bm_box(0.04, 0.06, 0.05, 0.004, 1), 'PanelSlate', (0.04, sy * 0.18, hz - 0.01))
        a.add(bm_cyl(0.02, 0.08, 8), 'ChromeTrim', mat=T(hx, sy * 0.18, hz) @ R(90, 0, 0))
    lx, ly, lz = JS_LAMP
    a.add(bm_lathe([(0.0, 0.0), (0.057, 0.0), (0.057, 0.01), (0.045, 0.012)], 10), 'ChromeTrim', mat=T(lx, ly, lz))
    a.add(bm_box(0.03, 0.16, 0.065, 0.004, 1), 'PanelSlate', (0.015, 0, JS_FASTEN[2]))
    a.socket('SitPoint', (0.27, 0, 0.47))
    a.socket('EyePoint', (0.30, 0, 0.47 + (1.22 - 0.47)))
    a.socket('UsePoint', (0.09, 0, 0.90))
    a.socket('Lamp', (lx, ly, lz + 0.012))
    a.socket('Fasten', JS_FASTEN)
    a.socket('PanHinge', (hx, 0, hz))
    a.socket('ExitPoint', (0.75, 0, 0))
    a.col((0.06, 0.50, 0.80), (0.03, 0, 0.80))

    # ---- the pan (pivot on the hinge axis at its top back edge; down at rotation 0, folded at UE pitch +90)
    p = _rf_asset('SM_Cockpit_JumpSeat_Pan', 'Jump seat pan (the moving part): a Hull Cream shell 46 W x 42 D x 3 (r 4, 1 cm chamfer) under a Cabin Teal cushion 42 x 38 x 2, top at the pivot (Z 47 on the back); underside a Panel Slate skin with PLEASE RETURN SEAT TO / THE UPRIGHT POSITION (Ink, cap 2.6, condensed) on a Hull Cream plate 34 x 9, reading when folded; a Hi-Vis pull tab 12 x 4 x 1.5 on the front edge with PULL (Ink, cap 1.6) under it (the top of the folded seat); no belt (the lap belt halves hang from the back beside it). Pivot on the hinge axis at the pan\'s top back edge centre (the back\'s PanHinge socket): +X forward along the pan, +Z up. Rotation 0 = down; UE pitch +90 (FRotator(90, 0, 0)) = folded up against the back, 6-11 out from the wall. UCX: one box 42 x 46 x 5.')
    p.add(bm_extrude(rrect(0.42, 0.46, 0.04, 3, 0.21, 0), -0.05, -0.02, cham=0.01), 'HullCream')
    p.add(bm_extrude(rrect(0.38, 0.42, 0.03, 2, 0.21, 0), -0.02, 0.0, cham=0.008, back=False), 'CabinTeal', smooth_angle=40)
    UND = Matrix(((0, 1, 0, 0), (1, 0, 0, 0), (0, 0, -1, -0.05), (0, 0, 0, 1)))      # underside: x = +Y, y = +X, out = -Z
    p.add(bm_flat_polys([rrect(0.40, 0.44, 0.03, 2, 0, 0.21)], 0.0008), 'PanelSlate', mat=UND)
    p.add(bm_flat_polys([rect(-0.17, 0.165, 0.17, 0.255)], 0.0022), 'HullCream', mat=UND)
    _rf_label(p, 'PLEASE RETURN SEAT TO', 0.026, 'Ink', UND, 0, 0.227, 0.0037, 0.32, kmin=0.7)
    _rf_label(p, 'THE UPRIGHT POSITION', 0.026, 'Ink', UND, 0, 0.191, 0.0037, 0.32, kmin=0.7)
    p.add(bm_box(0.04, 0.12, 0.015, 0.003, 1), 'HiVisYellow', (0.44, 0, -0.0425))
    _rf_label(p, 'PULL', 0.016, 'Ink', UND, 0, 0.44, 0.0015, 0.10)
    p.col((0.42, 0.46, 0.05), (0.21, 0, -0.025))

    # ---- the belt lamp (dome only: the chrome ring is on the back)
    for nm, sw in (('SM_Cockpit_JumpSeat_Lamp_Off', 'PanelSlate'), ('SM_Cockpit_JumpSeat_Lamp_On', 'GoGreen_Lamp')):      # Review 1 A: cell 23 on MI_Palette_Lamp
        l = _rf_asset(nm, f'Jump seat belt lamp, {"off (Panel Slate)" if sw == "PanelSlate" else "lit (GoGreen_Lamp, cell 23, on MI_Palette_Lamp): someone is belted in"}: a dome r 5 (the passenger seat\'s 1.5x lamp) on the back\'s Lamp socket. Pivot = the dome\'s base centre, +Z up. No collision.', nocol=True)
        l.add(bm_lathe([(0.0, 0.05), (0.05 * math.sin(math.radians(45)), 0.05 * math.cos(math.radians(45))), (0.05, 0.0)], 10), sw)
    # ---- the mini FASTEN sign faces (the cabin sign's look)
    for nm, on in (('SM_Cockpit_JumpSeat_Fasten_Off', False), ('SM_Cockpit_JumpSeat_Fasten_On', True)):
        plate, ink = ('Starlight_Glow', 'Ink') if on else ('PanelSlate', 'StationPanel')
        f = _rf_asset(nm, f'Jump seat mini FASTEN sign face 14 x 5, {"lit (Starlight glow, Ink belt icon and FASTEN; MI_Palette_Sign)" if on else "off (Panel Slate, Station Panel icon and text)"}, driven by the console seat belt switch. Pivot = the back\'s Fasten socket (the housing\'s face), +X out. No collision.', nocol=True)
        FF = FACE['+X']
        f.add(bm_flat_polys([rect(-0.07, -0.025, 0.07, 0.025)], 0.0015), plate, mat=FF)      # ink 1.5 mm over it
        f.add(bm_flat_polys([poly_beam((-0.060, 0.016), (-0.047, -0.006), 0.006), poly_beam((-0.032, 0.016), (-0.045, -0.006), 0.006),
                             ngon(0.008, 6, -0.046, -0.010)], 0.003), ink, mat=FF)
        _rf_label(f, 'FASTEN', 0.020, ink, FF, 0.017, 0.0, 0.003, 0.088)          # Review 1 B: Ink cell 4, cap 2.0


# ================================================================ 2. the roundel
def _rf_roundel():
    a = _rf_asset('SM_ShipExt_Roundel', 'Gibby roundel for the windowless bay 1900 (Brief_CabinRefit section 2): the G badge at r 30, flat on the hull flank: an Ink rim r 30-31.5, a Shuttle Orange ring r 24-30 and a Hull Cream disc r 24 side by side in one plane (no stacked layers), the Ink G (cap 26) and the Cabin Teal swoosh 1.5 mm over the disc. Pivot = the disc centre on its back face, +X out of the hull, +Z up; it reads from outside on both flanks with plain (unmirrored) socket rotations. Place on SM_ShipExt_Hull sockets Roundel_Port / Roundel_Stbd. No collision.', nocol=True)
    F = FACE['+X']
    n = 18
    a.add(bm_flat_polys(_annulus(0.315, 0.30, n), 0.002), 'Ink', mat=F)
    a.add(bm_flat_polys(_annulus(0.30, 0.24, n), 0.002), 'ShuttleOrange', mat=F)
    a.add(bm_flat_polys([ngon(0.24, n, rot=0.0)], 0.002), 'HullCream', mat=F)
    text(a, 'G', 0.26, 'Ink', F, 0, 0.12 * 0.30, 0.0035, res=1)
    a.add(bm_flat_tri([_swoosh(0.30)], 0.0035), 'CabinTeal', mat=F)


# ================================================================ 3. the SHIP MAP plate on the repair board
def _rf_map_plate():
    lk = ASSETS['SM_RepairLocker']
    lk.also = tuple(getattr(lk, 'also', ())) + ('Refit',)
    lk.note = lk.note.replace("sawn round the hold\\'s porthole (cut r 31 at z 1.10)", "with the SHIP MAP plate (cabin refit: the old porthole cut-out filled)") \
        .replace("sawn round the hold's porthole (cut r 31 at z 1.10)", "with the SHIP MAP plate (cabin refit: the old porthole cut-out filled)")
    lk.note += (' Cabin refit (Brief_CabinRefit section 3): the porthole cut-out is filled flush with slate and a Hull Cream SHIP MAP '
                'plate r 28 sits there (centre x 0, z 110; 0.5 proud, a Chrome rim 1.5 wide, four Chrome screws): SHIP MAP over '
                'the top arc, a plan of the ship 44 long in Ink line 0.6 (tube, cone, wings, bulkheads A and B; HOLD, CABIN, '
                'FLIGHT / DECK, cap 1.6) with the nose to the reader\'s right on the port wall, a Signal Blue diamond on the '
                'repair kit\'s spot, YOU ARE HERE / (APPROXIMATELY) under it. Placed on the port wall at HF (1900, -200), UE yaw '
                '+90, its +X points aft.')
    W = WF                                                   # x = the reader's right (local -X), y = up, z = out of the board
    cx, cy = 0.0, 1.10
    z0 = LK_FRONT
    lk.add(bm_extrude(ngon(0.28, 24, cx, cy), z0, z0 + 0.005, back=False), 'HullCream', mat=W)
    lk.add(bm_rim([(cx + x, cy + y) for x, y in ngon(0.28, 24)], [(cx + x, cy + y) for x, y in ngon(0.265, 24)],
                  z0 + 0.005, z0 + 0.0095), 'ChromeTrim', mat=W)
    for k in range(4):
        g = math.radians(45 + 90 * k)
        lk.add(bm_cyl(0.008, 0.004, 6), 'ChromeTrim', mat=W @ T(cx + 0.245 * math.cos(g), cy + 0.245 * math.sin(g), z0 + 0.0065))   # base 0.5 mm into the plate (Review 1 D: no cap on its face)
    zt = z0 + 0.0065                                       # Ink 1.5 mm over the plate (0.5 mm z-fought in the renders)
    _rf_arc_label(lk, 'SHIP MAP', 0.035, 'Ink', W, cx, cy, 0.215, zt)
    _rf_label(lk, 'YOU ARE HERE', 0.03, 'Ink', W, cx, cy - 0.155, zt, 0.40)
    _rf_label(lk, '(APPROXIMATELY)', 0.018, 'Ink', W, cx, cy - 0.20, zt, 0.30)
    # the plan: nose to the right (u = +X along the ship), port up (v = -HF Y)
    s = 0.44 / 27.6
    xm = (-0.10 + 27.50) / 2
    vy = cy + 0.012

    def P(X, Yhf):
        return (cx + (X - xm) * s, vy - Yhf * s)
    cone = [(X / 100.0 + NOSE_DX, hw) for X, _t, _b, hw in CONE_T if X > 1860] + [(27.45, 0.0)]
    top = [P(-0.10, -2.20), P(20.50, -2.20)] + [P(X, -hw) for X, hw in cone]
    bot = [P(X, hw) for X, hw in reversed(cone)] + [P(20.50, 2.20), P(-0.10, 2.20)]
    lines = stroke(top + bot[1:], 0.006, closed=True)
    for sd in (-1, 1):                                        # the wings: root TE X 40, LE back from 790 to the tip 40-200 at 450
        lines += stroke([P(7.90, sd * 2.20), P(2.00, sd * 4.50), P(0.40, sd * 4.50), P(0.40, sd * 2.20)], 0.006)
    for X in (12.0, 20.0):                                    # bulkheads A and B
        lines += stroke([P(X, -2.20), P(X, 2.20)], 0.006)
    lk.add(bm_flat_polys(lines, zt), 'Ink', mat=W)
    _rf_label(lk, 'HOLD', 0.016, 'Ink', W, *P(6.0, 0.0), zt, 0.12)
    _rf_label(lk, 'CABIN', 0.016, 'Ink', W, *P(16.0, 0.0), zt, 0.10)
    _rf_label(lk, 'FLIGHT', 0.016, 'Ink', W, P(22.9, 0)[0], P(22.9, 0)[1] + 0.011, zt, 0.075)
    _rf_label(lk, 'DECK', 0.016, 'Ink', W, P(22.9, 0)[0], P(22.9, 0)[1] - 0.011, zt, 0.075)
    hx, hy = P(19.0, -1.85)                                   # the repair kit: port wall, bay 1900
    lk.add(bm_flat_polys([ngon(0.015, 4, hx, hy)], zt + 0.0004), 'SignalBlue', mat=W)
    RF['map_scale'] = s


# ================================================================ 4. the fascia
def _rf_fascia():
    a = _rf_asset('SM_Cabin_GalleyFascia', 'REFRESHMENT & RELIEF CENTRE fascia over the Gibby Fizz galley and the toilet cubicle (Brief_CabinRefit section 4): a Cabin Teal board 180 W x 30 H x 3 (r 4, chamfered) with a Chrome lip; Hull Cream REFRESHMENT & RELIEF CENTRE (cap 7, condensed) / (PLEASE DO NOT MIX THEM UP) (cap 3); the G badge r 8 at the left (forward) end; two Chrome drop rods r 1 from the aft half\'s top edge up to the hull arc, two slate brackets under the forward half onto the cubicle roof. Pivot = the board\'s back centre: +X out toward the aisle, +Z up (local +Y aft in Blender; place UE yaw 180 at HF (1902, 108, 227)). No collision.', nocol=True)
    F = T(0.0, 0, 0) @ FACE['+X']                           # drawing x = Blender +Y = aft (the reader's right), y = up, z = out
    a.add(bm_extrude(rrect(1.80, 0.30, 0.04, 3), 0.0, 0.03, cham=0.006, back=False), 'CabinTeal', mat=F)
    a.add(bm_rim(rrect(1.80, 0.30, 0.04, 3), rrect(1.77, 0.27, 0.03, 3), 0.03, 0.034), 'ChromeTrim', mat=F)
    badge(a, 0.08, F @ T(-0.80, 0.0, 0.03))
    _rf_label(a, 'REFRESHMENT & RELIEF CENTRE', 0.07, 'HullCream', F, 0.07, 0.035, 0.0325, 1.50, kmin=0.75)
    _rf_label(a, '(PLEASE DO NOT MIX THEM UP)', 0.03, 'HullCream', F, 0.07, -0.085, 0.0325, 1.20)
    # mounts: rods from the aft half's top to the hull arc (r 2.00 round (0, 1.50)), brackets onto the cubicle roof (HF 205)
    yb = (FASCIA_C[1] - 1.5) / 100.0                        # the rods' HF Y (board mid-thickness)
    top_z = SH_WALL + math.sqrt(2.0 ** 2 - yb ** 2) + 0.01 - FASCIA_C[2] / 100.0
    for u in (0.35, 0.80):
        a.add(bm_cyl(0.01, top_z - 0.15, 6), 'ChromeTrim', (0.015, u, 0.15 + (top_z - 0.15) / 2))
    z_roof = 2.05 - FASCIA_C[2] / 100.0
    for u in (-0.70, -0.25):
        a.add(bm_box(0.05, 0.04, -0.15 - z_roof, 0.004, 1), 'PanelSlate', (-0.025, u, (z_roof - 0.15) / 2))
    RF['fascia_rod'] = top_z - 0.15


# ================================================================ 5. the toilet cubicle
def _rf_wc():
    a = _rf_asset('SM_Cabin_WC_Shell', 'Toilet cubicle shell (Brief_CabinRefit section 5; stage 8), starboard forward corner of bay 1900, footprint 90 x 90 (HF X 1905-1995, HF Y 110-200): the aft wall and the inboard wall 4 thick, 205 tall, the aft wall\'s outboard edge trimmed to the hull arc above 150; a 62 x 192 door opening centred in the inboard wall; a roof at Z 201-205 trimmed to the arc; the inboard wall and roof run on to 5 mm short of bulkhead B (local X 94.5); Hull Cream with the cabin\'s walnut dado 0-60 and orange band 60-75 on the outside faces, Chrome corner, top and jamb trims. Pivot = floor at the inboard aft corner: +X toward the nose, +Y outboard (UE; Blender -Y), +Z up; place UE yaw -90 at world (110, -2305, 35). Sockets: DoorHinge (the aft jamb on the door plane, floor; +X along the shut door to the nose), Slider (the slider seat on the shut aft leaf, +X out to the aisle), UsePoint (the door centre at Z 110, +X to the aisle), StowawaySpot (inside, floor, facing the door), ExitPoint (60 into the aisle from the door, facing the aisle). UCX: aft wall, two jambs, lintel, roof.')
    x0d, x1d, ztop = WC_DOOR
    zr0 = WC_H - 0.04
    # aft wall (x 0..0.04), its outboard edge on the arc above the straight wall
    arc = [(_wc_arc_y(z), z) for z in (SH_WALL, 1.65, 1.80, 1.95, WC_H)]
    pts = [(_wy(0.0), 0.0), (_wy(_wc_arc_y(0.0)), 0.0)] + [(_wy(y), z) for y, z in arc] + [(_wy(0.0), WC_H)]
    a.add(bm_extrude(ccw(pts), 0.0, WC_T), 'HullCream', mat=FACE['+X'])
    # inboard wall (UE y 0..0.04): aft jamb, fore jamb, lintel
    for xa, xb, za, zb in ((0.0, x0d, 0.0, WC_H), (x1d, WC_X1, 0.0, WC_H), (x0d, x1d, ztop, zr0)):
        a.add(bm_box(xb - xa, WC_T, zb - za), 'HullCream', ((xa + xb) / 2, _wy(WC_T / 2), (za + zb) / 2))
        a.col((xb - xa, WC_T, zb - za), ((xa + xb) / 2, _wy(WC_T / 2), (za + zb) / 2))
    a.col((WC_T, _wc_arc_y(0.0), WC_H), (WC_T / 2, _wy(_wc_arc_y(0.0) / 2), WC_H / 2))
    # roof (z 2.01..2.05), out to the arc
    yr = _wc_arc_y(WC_H) - 0.01
    a.add(bm_box(WC_X1, yr, 0.04), 'HullCream', (WC_X1 / 2, _wy(yr / 2), WC_H - 0.02))
    a.col((WC_X1, yr, 0.04), (WC_X1 / 2, _wy(yr / 2), WC_H - 0.02))
    # dado and band on the outside faces: the aft face (-X) and the aisle face (UE -y), 4 mm proud
    ya = _wc_arc_y(0.0)
    for z0, z1, sw in ((0.0, 0.60, 'WalnutVeneer'), (0.60, 0.75, 'ShuttleOrange')):
        a.add(bm_box(0.004, ya + 0.004, z1 - z0), sw, (-0.002, _wy((ya - 0.004) / 2), (z0 + z1) / 2))
        for xa, xb in ((-0.004, x0d), (x1d, WC_X1)):
            a.add(bm_box(xb - xa, 0.004, z1 - z0), sw, ((xa + xb) / 2, _wy(-0.002), (z0 + z1) / 2))
    # chrome trims: the outside corner, the top edges, the door jambs and head
    a.add(bm_box(0.02, 0.02, WC_H + 0.01, 0.004, 1), 'ChromeTrim', (0.0, _wy(0.0), WC_H / 2))
    a.add(bm_box(WC_X1 + 0.01, 0.02, 0.02, 0.004, 1), 'ChromeTrim', (WC_X1 / 2, _wy(0.0), WC_H))
    a.add(bm_box(0.02, yr, 0.02, 0.004, 1), 'ChromeTrim', (0.0, _wy(yr / 2), WC_H))
    for xj in (x0d, x1d):
        a.add(bm_box(0.015, 0.05, ztop, 0.003, 1), 'ChromeTrim', (xj, _wy(WC_T / 2), ztop / 2))
    a.add(bm_box(x1d - x0d + 0.015, 0.05, 0.015, 0.003, 1), 'ChromeTrim', ((x0d + x1d) / 2, _wy(WC_T / 2), ztop))
    aisle = (0, 1, 0)                                       # UE -Y = Blender +Y
    a.socket('DoorHinge', (x0d + 0.005, _wy(WC_PLANE), 0.0))
    a.socket('Slider', mat=sock_xz(Vector((x0d + 0.005 + 0.15, _wy(WC_PLANE - WC_LEAF[2] / 2), 1.45)), aisle, (0, 0, 1)))
    a.socket('UsePoint', mat=sock_xz(Vector(((x0d + x1d) / 2, _wy(0.0), 1.10)), aisle, (0, 0, 1)))
    a.socket('StowawaySpot', mat=sock_xz(Vector((0.47, _wy(0.38), 0.0)), aisle, (0, 0, 1)))
    a.socket('ExitPoint', mat=sock_xz(Vector(((x0d + x1d) / 2, _wy(-0.60), 0.0)), aisle, (0, 0, 1)))

    # ---- door leaves (pivot on the hinge edge, floor, door plane: +X along the leaf, UE +Y into the cubicle)
    lw, lh, lt = WC_LEAF
    for nm, aft in (('SM_Cabin_WC_DoorLeaf', True), ('SM_Cabin_WC_DoorLeaf_Fore', False)):
        l = _rf_asset(nm, f'Toilet bifold door, the {"aft leaf (hinged on the shell\'s DoorHinge; slate pull knob r 2.5 at Z 100 by its free edge, a Chrome slider bezel 18 x 6 at Z 145 with socket Slider, socket Leaf2 at its free edge for the fore leaf)" if aft else "fore leaf (hinged on the aft leaf\'s Leaf2 socket; no knob)"}: Hull Cream 30 W x 190 H x 3, r 2, a Chrome piano hinge on its hinge edge, a slate kick plate 0-20 on both faces. Pivot on the hinge edge at the floor, in the door plane: +X along the leaf toward the nose when shut, +Y into the cubicle (UE; Blender -Y), +Z up. UCX: one box. (The brief\'s one leaf mesh placed twice is two meshes here so the knob is on the aft leaf only.)')
        l.add(bm_extrude(rrect(lw - 0.004, lh, 0.02, 2, -(lw / 2), 0.01 + lh / 2), -lt / 2, lt / 2, cham=0.003), 'HullCream', mat=FACE['+Y'])
        l.add(bm_box(0.012, lt + 0.004, lh, 0.002, 1), 'ChromeTrim', (0.006, 0, 0.01 + lh / 2))
        for sd in (1, -1):
            l.add(bm_box(lw - 0.03, 0.002, 0.20), 'PanelSlate', (lw / 2, sd * (lt / 2 + 0.001), 0.11))
        if aft:
            l.add(bm_cyl(0.025, 0.03, 8), 'PanelSlate', mat=T(lw - 0.05, _wy(-lt / 2 - 0.015), 1.00) @ R(90, 0, 0))
            l.add(bm_rim(rect(-0.09, -0.03, 0.09, 0.03), rect(-0.075, -0.02, 0.075, 0.02), 0.0, 0.004), 'ChromeTrim',
                  mat=T(0.15, _wy(-lt / 2), 1.45) @ FACE['+Y'])
            l.socket('Slider', mat=sock_xz(Vector((0.15, _wy(-lt / 2), 1.45)), aisle, (0, 0, 1)))
            l.socket('Leaf2', (lw, 0, 0))
        l.col((lw, lt, lh), (lw / 2, 0, 0.01 + lh / 2))
    # ---- the slider pair (pivot = the Slider socket: +X out to the aisle)
    for nm, occ in (('SM_Cabin_WC_Slider_Vacant', False), ('SM_Cabin_WC_Slider_Occupied', True)):
        bg, ink = ('Ink', 'HullCream') if occ else ('HullCream', 'Ink')
        s_ = _rf_asset(nm, f'Toilet door slider window 15 x 4 in a Panel Slate bezel 1.2 wide (17.4 x 6.4 overall), {"OCCUPIED (Hull Cream on Ink)" if occ else "VACANT (Ink on Hull Cream)"}, cap 2.6: a value flip that reads from 2 m in grey (not red / green: Brief_CabinRefit art call). Pivot = the slider seat (the aft leaf\'s or the shell\'s Slider socket), +X out to the aisle, +Z up. No collision.', nocol=True)
        FF = FACE['+X']
        s_.add(bm_flat_polys([rect(-0.075, -0.02, 0.075, 0.02)], 0.002), bg, mat=FF)
        bw = 0.012                                          # Review 1 C: a Panel Slate bezel 1.2 wide round the window
        s_.add(bm_flat_polys([rect(-0.075 - bw, 0.02, 0.075 + bw, 0.02 + bw), rect(-0.075 - bw, -0.02 - bw, 0.075 + bw, -0.02),
                              rect(-0.075 - bw, -0.02, -0.075, 0.02), rect(0.075, -0.02, 0.075 + bw, 0.02)], 0.0025), 'PanelSlate', mat=FF)
        _rf_label(s_, 'OCCUPIED' if occ else 'VACANT', 0.026, ink, FF, 0, 0, 0.0035, 0.14, kmin=0.7)
    # ---- the loo (same pivot as the shell)
    lo = _rf_asset('SM_Cabin_WC_Loo', 'Toilet (Should; seen when the door bursts open): a Panel Slate plinth, a Chrome bowl, a Hull Cream lid, against the hull opposite the door; a taped Hull Cream card on the hull behind it: PLEASE DO NOT FLUSH / DURING LAUNCH (Ink, cap 3 / 2) with two Regolith tape tabs. Same pivot as SM_Cabin_WC_Shell (place at the same transform). UCX: one box round the plinth and bowl.')
    bx, by = 0.45, _wy(0.68)
    lo.add(bm_box(0.26, 0.30, 0.24, 0.01, 1), 'PanelSlate', (bx, _wy(0.74), 0.12))
    lo.add(bm_cyl(0.12, 0.18, 12, r2=0.20), 'ChromeTrim', mat=T(bx, by, 0.33))
    lo.add(bm_cyl(0.205, 0.02, 12), 'HullCream', mat=T(bx, by, 0.43))
    lo.add(bm_box(0.36, 0.14, 0.30, 0.01, 1), 'HullCream', (bx, _wy(0.82), 0.55))           # the cistern
    yc = _wc_arc_y(1.20) - 0.005
    CF = T(bx, _wy(yc), 1.20) @ FACE['+Y']                      # on the hull, facing the door; x = the reader's right (-X)
    lo.add(bm_flat_polys([rect(-0.24, -0.06, 0.24, 0.06)], 0.0), 'HullCream', mat=CF)
    _rf_label(lo, 'PLEASE DO NOT FLUSH', 0.03, 'Ink', CF, 0, 0.018, 0.0015, 0.44)
    _rf_label(lo, 'DURING LAUNCH', 0.02, 'Ink', CF, 0, -0.025, 0.0015, 0.40)
    for u, g in ((-0.21, 30), (0.21, -30)):
        lo.add(bm_flat_polys([rot2(rect(-0.012, -0.03, 0.012, 0.03), g, u, 0.05)], 0.0025), 'Regolith', mat=CF)
    lo.col((0.40, 0.44, 0.45), (bx, _wy(0.68), 0.225))


def refit_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Refit'
    _rf_jumpseat()
    _rf_roundel()
    _rf_map_plate()
    _rf_fascia()
    _rf_wc()
    hull = ASSETS['SM_ShipExt_Hull']
    hull.also = tuple(getattr(hull, 'also', ())) + ('Refit',)
    SECTION = keep


# ================================================================ checks
def rf_world(hf_, yaw_ue=None):
    w = world_of_hf(*hf_)
    return f'({w[0]:.0f}, {w[1]:.0f}, {w[2]:.0f})' + (f' yaw {yaw_ue:.0f}' if yaw_ue is not None else '')


def refit_post_build():
    tot = 0
    for nm, b in RF_BUDGET.items():
        a = ASSETS[nm]
        print(f'REFIT TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  sockets {[n for n, _ in a.sockets]}  UCX {len(a.ucx)}')
        tot += a.tris
    for nm in ('SM_ShipExt_Hull', 'SM_RepairLocker'):
        a = ASSETS[nm]
        print(f'REFIT TRIS {nm} (re-export): {a.tris}  sockets {[n for n, _ in a.sockets]}  UCX {len(a.ucx)}')
    js = sum(ASSETS[n].tris for n in ('SM_Cockpit_JumpSeat', 'SM_Cockpit_JumpSeat_Pan', 'SM_Cockpit_JumpSeat_Lamp_On', 'SM_Cockpit_JumpSeat_Fasten_On'))
    wc = sum(ASSETS[n].tris for n in ('SM_Cabin_WC_Shell', 'SM_Cabin_WC_DoorLeaf', 'SM_Cabin_WC_DoorLeaf_Fore', 'SM_Cabin_WC_Slider_Vacant', 'SM_Cabin_WC_Loo'))
    print(f'REFIT TRIS placed: jump seats 2 x {js}, roundels 2 x {ASSETS["SM_ShipExt_Roundel"].tris}, fascia {ASSETS["SM_Cabin_GalleyFascia"].tris}, '
          f'cubicle {wc}; total {2 * js + 2 * ASSETS["SM_ShipExt_Roundel"].tris + ASSETS["SM_Cabin_GalleyFascia"].tris + wc} (brief about 5,200 + the map plate)')
    for nm, s, cap, k in RF.get('labels', []):
        print(f'REFIT LABEL {nm} {s!r}: cap {cap * 100:.1f} cm, sideways {k:.2f}')
    print(f'REFIT FASCIA drop rods {RF["fascia_rod"] * 100:.0f} cm long (board top to the hull arc)')
    for sd, p in JS_PIVOT.items():
        print(f'REFIT PLACE JS_JumpSeat_{sd}: HF {p} world {rf_world(p, -90)}; pan centre down at world {rf_world((p[0] + 27, p[1], 44.5))}')
    print(f'REFIT PLACE WC shell (+ _Loo at the same transform): HF {WC_PIVOT} world {rf_world(WC_PIVOT, -90)}')
    print(f'REFIT PLACE fascia: HF {FASCIA_C} world {rf_world(FASCIA_C, 180)}')
    print(f'REFIT PLACE F5_RepairLocker: HF {LOCKER_REFIT} world {rf_world(LOCKER_REFIT, 90)}')
    print(f'REFIT PLACE PX_GibbyFizz: HF {FIZZ_REFIT} world {rf_world(FIZZ_REFIT, 180)}')
    for side, sd in (('Port', -1), ('Stbd', 1)):
        print(f'REFIT PLACE roundel {side}: hull socket Roundel_{side} at HF (1900, {sd * 220}, 108) world {rf_world((1900, sd * 220.1, 108))}')
    for key, x, y, f in NEW_HANDLES:
        print(f'REFIT PLACE handle {key}: HF ({x}, {y}, 140) world {rf_world((x, y, 140), FACING_YAW_UE[f])}')


# ================================================================ previews
def _rf_hf(x, y, z=0.0, yaw_b=0.0):
    return SLM @ T(x / 100, -y / 100, z / 100) @ R(0, 0, yaw_b)


RX = -600.0                                    # the lineup studio (Blender X, m). Near the origin: at 9-14 km float32 steps 1-2 mm
                                               # and EEVEE draws fine vertical shadow streaks on flat faces (Review 1 D)


def _rf_crank_check():
    for lab, lx, dy in (('as built', 1325, 0), ('reel 1 10 cm inboard (the plan\'s fix)', 1325, 10), ('locker 5 cm forward', 1330, 0)):
        print(f'REFIT CRANK case: {lab}')
        _rf_crank_case(lx, dy)


def _rf_crank_case(lock_x=1325, reel1_in=0):
    """Plan 19.4: reel 1's crank knob sweep (r 22 + the knob r 2.5) against the suit locker (centred HF lock_x on the
    port wall); reel1_in: reel 1 moved that many cm inboard."""
    from mathutils.bvhtree import BVHTree
    LKm = _rf_hf(lock_x, -200)                             # SM_SuitLocker: front -Y (inboard), +X along the ship
    me = ASSETS['SM_SuitLocker'].obj.data
    tree = BVHTree.FromPolygons([LKm @ v.co for v in me.vertices], [tuple(p_.vertices) for p_ in me.polygons])
    lo = Vector([min((LKm @ v.co)[i] for v in me.vertices) for i in range(3)])
    hi = Vector([max((LKm @ v.co)[i] for v in me.vertices) for i in range(3)])
    for k in (1, 2):
        B = SHIPL.get(f'reel_{k}')
        if B is None:
            continue
        H = (T(0, -reel1_in / 100, 0) if k == 1 else Matrix.Identity(4)) @ B @ esk('SM_TetherReel_Body', 'Crank')
        best, inside, worst = 9.0, 0, None
        for th in range(0, 360, 5):
            Rm = Matrix.Rotation(math.radians(th), 4, 'X')
            for xk in (0.015, 0.04, 0.065, 0.09, 0.115):
                for ph in range(0, 360, 45):
                    q = H @ Rm @ Vector((xk, 0.025 * math.cos(math.radians(ph)), -0.22 + 0.025 * math.sin(math.radians(ph))))
                    d = (tree.find_nearest(q)[0] - q).length
                    if all(lo[i] <= q[i] <= hi[i] for i in range(3)):
                        inside += 1
                    if d < best:
                        best, worst = d, (q - SLM.translation, th)
        hb = H.translation - SLM.translation
        print(f'REFIT CRANK reel {k}: hub at HF ({hb.x * 100:.0f}, {-hb.y * 100:.0f}, {hb.z * 100:.0f}); the knob sweep comes within '
              f'{best * 100:.1f} cm of the suit locker (HF X {(lo.x - SLM.translation.x) * 100:.0f}-{(hi.x - SLM.translation.x) * 100:.0f}, '
              f'Y {-(hi.y - SLM.translation.y) * 100:.0f}..{-(lo.y - SLM.translation.y) * 100:.0f}); {inside} knob samples inside its bounding box'
              + (f'; closest at crank angle {worst[1]} deg, HF ({worst[0].x * 100:.0f}, {-worst[0].y * 100:.0f}, {worst[0].z * 100:.0f})' if worst else ''))
    RF['locker_box'] = (lo, hi)


def refit_previews():
    global RFC
    RFC = bpy.data.collections.new('PreviewRefit')
    scene.collection.children.link(RFC)
    RFC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    RF['v'] = {}
    # ---- in the ship layout preview (SLM)
    inst('SM_SuitLocker', _rf_hf(1325, -200))
    inst('SM_RepairLocker', _rf_hf(*LOCKER_REFIT[:2], 0, 180))
    inst('SM_Galley_FizzDispenser', _rf_hf(*FIZZ_REFIT[:2], 0, 180))
    for x_ in SEAT_ROWS:
        for y_ in (-110, 110):
            m = _rf_hf(x_, y_)
            inst('SM_Cabin_Seat', m)
            inst('SM_Cabin_Seat_BeltBuckled', m)
    W = _rf_hf(*WC_PIVOT[:2])
    inst('SM_Cabin_WC_Shell', W)
    inst('SM_Cabin_WC_Loo', W)
    L1 = W @ sk('SM_Cabin_WC_Shell', 'DoorHinge')
    inst('SM_Cabin_WC_DoorLeaf', L1)
    inst('SM_Cabin_WC_DoorLeaf_Fore', L1 @ sk('SM_Cabin_WC_DoorLeaf', 'Leaf2'))
    inst('SM_Cabin_WC_Slider_Occupied', L1 @ sk('SM_Cabin_WC_DoorLeaf', 'Slider'))
    inst('SM_Cabin_GalleyFascia', _rf_hf(FASCIA_C[0], FASCIA_C[1], FASCIA_C[2], 90))
    for key, x, y, f in NEW_HANDLES:
        inst('SM_GrabHandle', _rf_hf(x, y, HANDLE_Z, FACING_YAW_B[f]))
    for sd, p in JS_PIVOT.items():
        Bk = _rf_hf(*p)
        inst('SM_Cockpit_JumpSeat', Bk)
        down = sd == 'Port'
        inst('SM_Cockpit_JumpSeat_Pan', Bk @ sk('SM_Cockpit_JumpSeat', 'PanHinge') @ (Matrix.Identity(4) if down else R(0, -90, 0)))
        (inst_lamp if down else inst)('SM_Cockpit_JumpSeat_Lamp_' + ('On' if down else 'Off'), Bk @ sk('SM_Cockpit_JumpSeat', 'Lamp'))
        o = inst('SM_Cockpit_JumpSeat_Fasten_' + ('On' if down else 'Off'), Bk @ sk('SM_Cockpit_JumpSeat', 'Fasten'))
        if down:
            o.material_slots[0].link = 'OBJECT'
            o.material_slots[0].material = MAT_SIGN
        RF['v'][f'js_{sd}'] = Bk
    _rf_crank_check()
    # ---- the lineup studio
    pv_mesh('pv_rf_floor', [(bm_box(12.0, 8.0, 0.1), 'StationPanel', T(RX + 3.0, 0, -0.05)),
                            (bm_box(0.1, 8.0, 4.0), 'HullCream', T(RX - 0.05, 0, 2.0))])
    S = T(RX, 0, 0)
    for k, down in ((0, True), (1, False)):                 # two jump seats on the studio wall (+X out of it)
        Bk = S @ T(0, 0.7 - 1.0 * k, 0)
        inst('SM_Cockpit_JumpSeat', Bk)
        inst('SM_Cockpit_JumpSeat_Pan', Bk @ sk('SM_Cockpit_JumpSeat', 'PanHinge') @ (Matrix.Identity(4) if down else R(0, -90, 0)))
        (inst_lamp if down else inst)('SM_Cockpit_JumpSeat_Lamp_' + ('On' if down else 'Off'), Bk @ sk('SM_Cockpit_JumpSeat', 'Lamp'))
        o = inst('SM_Cockpit_JumpSeat_Fasten_' + ('On' if down else 'Off'), Bk @ sk('SM_Cockpit_JumpSeat', 'Fasten'))
        if down:
            o.material_slots[0].link = 'OBJECT'
            o.material_slots[0].material = MAT_SIGN
    # the cubicle twice: shut (OCCUPIED) and open (leaves folded back, VACANT), seen from the aisle side (+Y)
    for k, open_ in ((0, False), (1, True)):
        Wm = S @ T(2.2 + 1.6 * k, 0.9, 0)
        inst('SM_Cabin_WC_Shell', Wm)
        inst('SM_Cabin_WC_Loo', Wm)
        L1 = Wm @ sk('SM_Cabin_WC_Shell', 'DoorHinge') @ R(0, 0, 80 if open_ else 0)
        inst('SM_Cabin_WC_DoorLeaf', L1)
        inst('SM_Cabin_WC_DoorLeaf_Fore', L1 @ sk('SM_Cabin_WC_DoorLeaf', 'Leaf2') @ R(0, 0, -160 if open_ else 0))
        inst('SM_Cabin_WC_Slider_' + ('Vacant' if open_ else 'Occupied'), L1 @ sk('SM_Cabin_WC_DoorLeaf', 'Slider'))
    # the fascia, the roundel and the slider pair on the studio wall
    inst('SM_Cabin_GalleyFascia', S @ T(0.0, -2.6, 2.3))
    inst('SM_ShipExt_Roundel', S @ T(0.0, -2.6, 1.2))
    inst('SM_Cabin_WC_Slider_Vacant', S @ T(0.0, -3.2, 1.6))
    inst('SM_Cabin_WC_Slider_Occupied', S @ T(0.0, -3.2, 1.5))
    # Review 1: the repair board (SHIP MAP) on its own wall section, front +X (locker local +Y), for the close-up
    pv_mesh('pv_rf_wall2', [(bm_box(0.1, 3.0, 2.0), 'HullCream', T(RX - 0.05, -5.5, 1.0)),
                            (bm_box(3.0, 3.0, 0.1), 'StationPanel', T(RX + 1.5, -5.5, -0.05))])
    inst('SM_RepairLocker', S @ T(0.0, -5.5, 0.0) @ R(0, 0, -90))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        RFC.objects.link(o)


def _rf_sample(fname, pts):
    from bpy_extras.object_utils import world_to_camera_view
    import numpy as np
    img = bpy.data.images.load(os.path.join(OUT, 'Renders', fname))
    W_, H_ = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(H_, W_, 4)
    bpy.data.images.remove(img)
    for lab, p in pts:
        c = world_to_camera_view(scene, cam, Vector(p))
        x_, y_ = int(c.x * W_), int(c.y * H_)
        if 1 <= x_ < W_ - 1 and 1 <= y_ < H_ - 1 and c.z > 0:
            blk = px[y_ - 1:y_ + 2, x_ - 1:x_ + 2, :3].reshape(-1, 3)
            lum = float(np.median(blk @ np.array([0.2126, 0.7152, 0.0722]))) * 255
            print(f'REFIT GREY {fname[:-4]} {lab}: {lum:.0f}')
        else:
            print(f'REFIT GREY {fname[:-4]} {lab}: off frame')


def refit_renders():
    if os.environ.get('REFIT_NORENDER'):
        return
    SLC.hide_render = False
    RFC.hide_render = False
    lights = []

    def lamp(loc, e=150, size=0.3):
        pl = bpy.data.lights.new(f'RFLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = size
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
    for x_ in (13.0, 15.0, 17.0, 19.0):
        lamp(tuple(SLM @ Vector((x_, 0, 2.7))), 110)
    lamp(tuple(SLM @ Vector((21.2, 0, 2.3))), 60)
    lamp(tuple(SLM @ Vector((22.6, 0, 1.9))), 25)
    for x_, y_ in ((RX + 2.0, 0.0), (RX + 2.0, 3.0), (RX + 2.0, -3.0)):
        lamp((x_, y_, 3.2), 260, 0.6)
    lamp((RX + 1.6, -5.5, 2.4), 120, 0.6)                    # the repair board's wall section
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tiles = []

    def ts(loc, target, lens_=24):
        tiles.append(f'_rf{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
        return tiles[-1]

    def V(x, y, z):
        return tuple(SLM @ Vector((x / 100, -y / 100, z / 100)))
    hide = []
    for nm in ('pv_sl_space', 'pv_sl_stars', 'pv_sl_planet', 'pv_sl_depot'):
        o = bpy.data.objects.get(nm)
        if o is not None:
            hide.append((o, o.hide_render))
            o.hide_render = True
    # 1-2: outside, the roundels and the longer tube
    f_ = ts(V(1600, -700, 250), V(2050, 0, 130), 24)                   # port flank three-quarter
    _rf_sample(f_, [('roundel port ring', V(1900, -220.5, 108 + 27)), ('roundel port disc', V(1880, -220.5, 108)),
                    ('hull cream', V(1900, -220, 60))])
    ts(V(1960, 520, 110), V(1900, 220, 108), 40)                       # the starboard roundel, close
    ts(V(1960, -520, 110), V(1900, -220, 108), 40)                     # the port roundel, close (Review 1: the G reads right on both)
    for o, h in hide:
        o.hide_render = h
    # 3-6: inside
    ts(V(1330, 0, 165), V(2000, 0, 120), 16)                           # the cabin forward from row 1's aisle
    f_ = ts(V(1900, 70, 160), V(1900, -200, 100), 17)                  # the service bay's port wall: the repair kit
    _rf_sample(f_, [('board slate', V(1900, -196, 90)), ('map plate', V(1900, -195.4, 125))])
    f_ = ts((RX + 0.85, -5.5, 1.10), (RX, -5.5, 1.10), 30)             # the SHIP MAP plate from 85 cm (studio: no 9 km streaks)
    _rf_sample(f_, [('board slate', (RX + 0.045, -5.5 + 0.45, 0.80)), ('map plate', (RX + 0.046, -5.5 + 0.12, 1.21))])
    f_ = ts(V(1640, -60, 165), V(1930, 150, 150), 18)                  # the galley, the cubicle, the fascia
    _rf_sample(f_, [('fascia teal', V(1880, 104.6, 237)), ('slider', V(1934.5, 110, 145))])
    # 7-9: the cockpit
    ts(V(2300, 0, 150), V(2015, 0, 70), 16)                            # the jump seats from the pilots' backs
    E = RF['v']['js_Port'] @ sk('SM_Cockpit_JumpSeat', 'EyePoint')
    ts(E.translation, E.translation + Vector((5.0, 0, -0.5)), 16)      # seated in the port jump seat
    ts(V(1380, -122, 165), V(1235, -122, 95), 24)                      # both reel dials from the operator's spot
    # 10-12: the studio
    ts((RX + 2.4, 1.2, 1.3), (RX, 0.2, 0.75), 30)                      # jump seats: down + lit, folded + off (the underside stencil)
    ts((RX + 3.0, 4.6, 1.6), (RX + 3.0, 0.9, 1.0), 26)                 # the cubicle shut and open
    ts((RX + 2.6, -2.9, 1.8), (RX, -2.85, 1.75), 32)                   # fascia, roundel, sliders
    f_ = ts((RX + 0.35, -3.2, 1.55), (RX, -3.2, 1.55), 30)             # Review 1 C: the sliders in their slate bezels
    _rf_sample(f_, [('slider bezel', (RX + 0.003, -3.2 + 0.081, 1.6)), ('vacant window', (RX + 0.003, -3.2 + 0.05, 1.6))])
    E2 = T(RX, 0.7, 0) @ sk('SM_Cockpit_JumpSeat', 'Fasten')
    ts((E2.translation + Vector((0.45, -0.12, -0.05))), (E2.translation + Vector((0, 0.08, -0.04))), 40)   # Review 1 A, B: lamp and FASTEN lit
    contact_sheet(tiles, 3, '43_CabinRefit.png', '43_CabinRefit_Gray.png')
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    RFC.hide_render = True
    SLC.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
