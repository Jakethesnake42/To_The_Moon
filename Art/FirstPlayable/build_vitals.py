# ================================================================ Stage 17 V5: vitals and death (look): the halo, the dizzy
# star, the crew economy hood, the spare air canister and its EMPTY tag, the SPARE AIR rack; previews and review renders
# Brief: Docs/Art/Brief_Stage17V5_Vitals.md section 4. Style: Docs/ArtStyle.md "Vitals and death (stage 17)".
# exec'd by build_first_playable.py after build_f6e.py. Rebuild:
#   blender -b --factory-startup --python build_first_playable.py -- <out> --only Vitals
#   (VITALS_NORENDER=1 skips the sheet 57_Vitals). Import: import_to_unreal.py --set Vitals.
# The toe tag (4f, Could) is left out: its two lines of text alone are over its 60-tri budget.
VT = {}
VT_C = None
VT_Y0 = 41000.0                                   # preview studio (Blender Y, m): far from the dome (+20 km) and F6e (-20 km)
VT_BUDGET = {'SM_Body_Halo': 240, 'SM_FX_DizzyStar': 40, 'SM_Float_Hood_Crew': 700, 'SM_AirCanister': 900,
             'SM_AirCanister_EmptyTag': 60, 'SM_SpareAirRack': 1000}
# canister (m, +X along the bottle toward the nozzle, +Z = the lever side, pivot = the centre of mass)
AC_R = 0.06
AC_X0, AC_X1 = -0.225, 0.165                      # the base pole, the shoulder's top
AC_HEAD = (0.17, 0.27)
AC_SPOUT_A = 20.0
# rack (m, +X out of the wall, +Z up, pivot = the wall contact at the back centre)
RK_W, RK_H, RK_T = 0.70, 0.72, 0.03
RK_SAG = 2.0 - math.sqrt(2.0 ** 2 - (RK_H / 2) ** 2)     # a flat 72 cm plate on the hold's r 200 arc: the ends touch,
                                                         # the middle stands off by the sagitta (3.3 cm), as the LIFE
                                                         # RING board
RK_FRONT = RK_SAG + RK_T
RK_BAYS = (-0.22, 0.0, 0.22)                      # drawing x of bays 1-3 (reader's left to right); 1, 2 are the code's
RK_BAY_Y = -0.115                                 # drawing y of a hung canister's pivot


def _vt(name, note, nocol=True, tool=False):
    a = (Tool if tool else Asset)(name, note, nocol=nocol)
    a.section = 'Vitals'
    return a


def _wrap(asset, bm, sw, fn, mat_index=0):
    """Add a flat (x, y, +Z out) bmesh bent through fn((x, y, z)) -> Vector, keeping each face's front outward."""
    for v in bm.verts:
        v.co = fn(v.co)
    bm.normal_update()
    asset.add(bm, sw, mat=Matrix.Identity(4), mat_index=mat_index)


def _wrap_badge(asset, r, fn):
    """badge_lite's layers (orange disc, cream disc, Ink G, teal swoosh) bent through fn."""
    _wrap(asset, bm_disc(r, 10), 'ShuttleOrange', lambda c: fn(Vector((c.x, c.y, 0.0003))))
    _wrap(asset, bm_disc(0.8 * r, 10), 'HullCream', lambda c: fn(Vector((c.x, c.y, 0.0006))))
    _wrap(asset, bm_text('G', 0.9 * r, None, 1), 'Ink', lambda c: fn(Vector((c.x, c.y + 0.12 * r, 0.0009))))
    o_, i_ = [], []
    for k in range(7):
        t = k / 6
        a_ = math.radians(212 + 116 * t)
        th = 0.12 * r * (0.15 + 0.85 * math.sin(math.pi * t))
        o_.append((0.7 * r * math.cos(a_), 0.25 * r + 0.7 * r * math.sin(a_)))
        i_.append(((0.7 * r - th) * math.cos(a_), 0.25 * r + (0.7 * r - th) * math.sin(a_)))
    _wrap(asset, bm_flat_tri([o_ + i_[::-1]]), 'CabinTeal', lambda c: fn(Vector((c.x, c.y, 0.0009))))


def _arc_tube(c, R_, r, a0, a1, n_pts, sides, plane='XY'):
    pts = []
    for k in range(n_pts):
        a_ = math.radians(a0 + (a1 - a0) * k / (n_pts - 1))
        pts.append(c + Vector((R_ * math.cos(a_), R_ * math.sin(a_), 0.0)))
    return tube3d(pts, r, sides)


# ---------------------------------------------------------------- 4a. the halo
def _halo():
    a = _vt('SM_Body_Halo', 'The halo (stage 17 V5 brief 4a): a flat torus r 14 by tube r 1.6 (20 x 6 segments, the tube squashed to 0.6 so its top reads as a bevelled flat face), Starlight_Glow: slot 0 gets MI_Palette_Sign (the one emissive here: "recover this body"). Pivot = the ring\'s centre, +Z up. The code hangs it 26 cm above the head bone in world space, tilts it 12 deg and bobs it +-2 cm at 0.5 Hz. No collision.')
    a.add(bm_torus(0.14, 0.016, 20, 6), 'Starlight_Glow', mat=Matrix.Diagonal((1, 1, 0.6, 1)), smooth_angle=40)


# ---------------------------------------------------------------- 4b. the dizzy star
def _dizzy_star():
    a = _vt('SM_FX_DizzyStar', 'Dizzy star (stage 17 V5 brief 4b, NS_DizzyStars particle mesh): a faceted four-point Starlight star 7 cm across, 2 cm thick (a front and a back pyramid on an eight-point outline), lit (MI_Palette, never emissive). Pivot = the centre; it faces +-X, points up +Z. No collision.')
    out = []
    for k in range(8):
        ang = math.radians(90 + 45 * k)
        rr = 0.035 if k % 2 == 0 else 0.012
        out.append(Vector((0.0, rr * math.cos(ang), rr * math.sin(ang))))
    f_, b_ = Vector((0.01, 0, 0)), Vector((-0.01, 0, 0))
    tris = []
    for k in range(8):
        p, q = out[k], out[(k + 1) % 8]
        tris += [[f_, p, q], [b_, q, p]]
    a.add(orient(bm_tris(tris), lambda c: c), 'Starlight', mat=Matrix.Identity(4))


# ---------------------------------------------------------------- 4c. the crew economy hood
HD_A, HD_B = 0.17, 0.20                           # widest half-depth (X), half-width (Y)
HD_RINGS = [(-0.185, 0.56), (-0.12, 0.86), (-0.045, 1.0), (0.020, 1.0), (0.060, 1.0), (0.13, 0.92), (0.195, 0.70),
            (0.245, 0.36)]                        # (z, profile scale); rings 3-4 bound the printed band
HD_N = 10


def _hd_pt(k, z, s, lump=0.0):
    th = 2 * math.pi * (k + 0.5) / HD_N            # a facet centred on the front (+X)
    return Vector((HD_A * s * (1 + lump) * math.cos(th), HD_B * s * (1 + lump) * math.sin(th), z))


def _hood():
    a = _vt('SM_Float_Hood_Crew', 'The crew economy hood (stage 17 V5 brief 4c): a cheap clear bag, never a helmet. A lumpy tall bag 40 W x 34 D x 46 H, deliberately coarse (10 round, 7 bands), three pinched creases down each side, narrowing to the neck; MATERIAL SLOT 1 = M_Windshield_Glass (glint strips upper left at vertex alpha 1, as SM_Float_Bubble). A Hull Cream printed band 4 tall round its widest part reading ECONOMY - ONE SIZE (Ink, cap 1.6) on the front; an Ink drawstring cinch r 11 x 1.2 at the neck with two cord ends 8 long; at the crown a tuft of bag twisted shut by a Shuttle Orange twist-tie, bent over. Pivot as SM_Float_Bubble (the head centre at HelmetSocket), +X forward, +Z up. Shown instead of the bubble for crew with an economy hood; owner-no-see. No collision.', nocol=True)
    a.mats = [MAT, MAT_GLASS]
    rng = random.Random(1717)
    rows = []
    for i, (z, s) in enumerate(HD_RINGS):
        row = []
        for k in range(HD_N):
            lump = 0.0 if i in (3, 4) else rng.uniform(-0.045, 0.045)
            side = abs(math.sin(2 * math.pi * (k + 0.5) / HD_N)) > 0.9       # the facets' corners at the sides
            if side and i in (1, 2, 5):
                lump -= 0.10 if (i + k) % 2 else 0.04                        # the pinched creases
            row.append(_hd_pt(k, z, s, lump))
        rows.append(row)
    c_ax = lambda c: Vector((c.x, c.y, 0.0))
    bag = qstrip(rows[:4], closed=True) + qstrip(rows[4:], closed=True)
    # the tuft: the crown twisted shut (a narrow neck turned 40 deg, a little flare turned 80 deg, a cap)
    neck = [Vector((0.016 * math.cos(2 * math.pi * k / HD_N + 0.7), 0.016 * math.sin(2 * math.pi * k / HD_N + 0.7), 0.272))
            for k in range(HD_N)]
    flare = [Vector((0.030 * math.cos(2 * math.pi * k / HD_N + 1.4), 0.030 * math.sin(2 * math.pi * k / HD_N + 1.4), 0.305))
             for k in range(HD_N)]
    bag += qstrip([rows[-1], neck, flare], closed=True)
    apex = Vector((0.0, 0.0, 0.312))
    bag += [[flare[k], flare[(k + 1) % HD_N], apex] for k in range(HD_N)]
    a.add(orient(bm_tris(bag), lambda c: c - Vector((0, 0, min(max(c.z, -0.1), 0.28)))), None, mat_index=1, smooth_angle=30)
    # the band (rings 3-4, no lumps): Hull Cream
    a.add(orient(bm_tris(qstrip(rows[3:5], closed=True)), c_ax), 'HullCream')
    # glints upper left (as the bubble): two strips standing 4 mm off the bag
    f0 = len(a.bm.faces)
    for z0, z1, k0, k1 in ((0.10, 0.20, 1.15, 2.4), (0.205, 0.235, 1.35, 2.2)):
        rows_g = []
        for z in (z0, z1):
            s = 0.92 + (0.70 - 0.92) * (z - 0.13) / (0.195 - 0.13) if z > 0.13 else 1.0 - 0.08 * (z - 0.06) / 0.07
            row = []
            for j in range(5):
                th = 2 * math.pi * (k0 + (k1 - k0) * j / 4) / HD_N
                row.append(Vector(((HD_A * s + 0.006) * math.cos(th), (HD_B * s + 0.006) * math.sin(th), z)))
            rows_g.append(row)
        a.add(orient(bm_tris(qstrip(rows_g)), c_ax), None, mat_index=1)
    glint_mark(a, f0)
    # the band's print: ECONOMY - ONE SIZE, bent along the facets, centred on the front
    poly = [_hd_pt(k, 0.0, 1.0) for k in range(HD_N)]
    edges = [(poly[k], poly[(k + 1) % HD_N]) for k in range(HD_N)]
    lens = [(q - p).length for p, q in edges]
    s_front = lens[-1] * 0.5                      # the front facet is edge 9 (vertices 9 -> 0); its middle is the front

    def band_fn(c):
        s = c.x                                   # arc length from the front, + = the reader's right (Blender +Y)
        e = HD_N - 1
        s_ = s + s_front
        while s_ < 0:
            e = (e - 1) % HD_N; s_ += lens[e]
        while s_ > lens[e]:
            s_ -= lens[e]; e = (e + 1) % HD_N
        p, q = edges[e]
        t_ = (q - p).normalized()
        nrm = Vector((t_.y, -t_.x, 0.0))
        if nrm.dot(p) < 0:
            nrm = -nrm
        P = p + t_ * s_ + nrm * (0.0015 + c.z)
        return Vector((P.x, P.y, 0.040 + c.y))
    w1 = bm_text('ECONOMY', 0.016, None, 1)
    w2 = bm_text('ONE SIZE', 0.016, None, 1)
    x1 = max(v.co.x for v in w1.verts) - min(v.co.x for v in w1.verts)
    x2 = max(v.co.x for v in w2.verts) - min(v.co.x for v in w2.verts)
    gap = 0.028
    tot = x1 + gap + x2
    for v in w1.verts:
        v.co.x += -tot / 2 + x1 / 2
    for v in w2.verts:
        v.co.x += tot / 2 - x2 / 2
    _wrap(a, w1, 'Ink', band_fn)
    _wrap(a, w2, 'Ink', band_fn)
    dot = bm_disc(0.0035, 6)
    for v in dot.verts:
        v.co.x += -tot / 2 + x1 + gap / 2
    _wrap(a, dot, 'Ink', band_fn)
    # the drawstring cinch and its two cord ends
    a.add(bm_torus(0.105, 0.012, 12, 4), 'Ink', mat=T(0, 0, -0.185), smooth_angle=60)
    for sy in (-1, 1):
        p0 = Vector((0.098, sy * 0.022, -0.19))
        a.add(tube3d([p0, p0 + Vector((0.02, sy * 0.012, -0.035)), p0 + Vector((0.026, sy * 0.02, -0.078))], 0.004, 4),
              'Ink', smooth_angle=60)
    # the twist-tie: a Shuttle Orange band round the twist, its ends bent over to one side
    a.add(bm_torus(0.019, 0.0035, 8, 3), 'ShuttleOrange', mat=T(0, 0, 0.276))
    for sx in (-1, 1):
        p0 = Vector((0.0, sx * 0.02, 0.276))
        a.add(tube3d([p0, p0 + Vector((0.012, sx * 0.012, 0.012)), p0 + Vector((0.034, sx * 0.016, 0.002))], 0.0035, 4),
              'ShuttleOrange')


# ---------------------------------------------------------------- 4d. the canister and its EMPTY tag
def _cyl_fn(r, phi0=0.0):
    """Flat (x across, y along the bottle, z out) -> the canister's surface: around +X, centred on +Z at phi0 (deg),
    x growing to the reader's right (seen from outside, bottle upright = +X up)."""
    def fn(c):
        ph = math.radians(phi0) + c.x / r
        rr = r + c.z
        return Vector((c.y, -rr * math.sin(ph), rr * math.cos(ph)))
    return fn


def _canister():
    a = _vt('SM_AirCanister', 'Spare air canister (stage 17 V5 brief 4d): a 60s chrome soda siphon about 54 cm long. A ChromeTrim bottle r 6 x 38 with a domed base and its shoulder rounded into the head (16 sides); a Cabin Teal rubber foot ring 2 tall; a Hull Cream label band 14 tall: SPARE AIR (Ink, cap 3) and Fresh from Earth! Shake well. (cap 1) round the lever side, the G badge on the far side; a Panel Slate siphon head 10 long (the grip sleeve) with a Hi-Vis lever trigger on top (1.5x); a short chrome spout angled 20 deg down. No red cap. Pivot = the centre of mass: +X along the bottle toward the nozzle, +Z = the lever side. Sockets Grip (the head: the hand), Nozzle (the spout tip, +X out of it: the hiss puff), Tag (under the head: SM_AirCanister_EmptyTag\'s hinge). One convex UCX, a capsule r 6.5 x 50. Mass 4 kg (code).', tool=True)
    RY = R(0, 90, 0)                               # lathe Z -> +X
    prof = [(0.0, AC_X0), (0.042, AC_X0 + 0.008), (AC_R, AC_X0 + 0.030),
            (AC_R, 0.135), (0.052, 0.156), (0.032, AC_X1)]
    a.add(lathe_wind(prof, 16), 'ChromeTrim', mat=RY, smooth_angle=50, sil='body')
    a.add(lathe_wind([(0.0595, -0.209), (0.0635, -0.207), (0.0635, -0.189)], 16), 'CabinTeal', mat=RY,
          smooth_angle=50)
    LZ0, LZ1 = -0.105, 0.035                      # the label band (14 tall)
    a.add(lathe_wind([(AC_R + 0.0012, LZ0), (AC_R + 0.0012, LZ1)], 16), 'HullCream', mat=RY, smooth_angle=50)
    fn = _cyl_fn(AC_R + 0.0012)
    # two short lines, so the name reads from the front of a r 6 bottle (one 15 cm line wraps 140 deg round it)
    for s_, cap, y_ in (('SPARE', 0.03, 0.013), ('AIR', 0.03, -0.027), ('Fresh from Earth!', 0.01, -0.062),
                        ('Shake well.', 0.01, -0.079)):
        _wrap(a, bm_text(s_, cap, 0.10, 1), 'Ink', lambda c, y_=y_: fn(Vector((c.x, c.y + y_, c.z + 0.0012))))
    _wrap_badge(a, 0.028, lambda c: _cyl_fn(AC_R + 0.0012, 180.0)(Vector((c.x, c.y - 0.035, c.z + 0.0004))))
    # the head: a tapered Panel Slate sleeve, a chrome cap ring, the Hi-Vis lever, the spout
    h0, h1 = AC_HEAD
    a.add(lathe_wind([(0.033, h0), (0.034, h0 + 0.06), (0.029, h1 - 0.006), (0.020, h1), (0.0, h1)], 10),
          'PanelSlate', mat=RY, smooth_angle=45, sil='head')
    a.add(lathe_wind([(0.0345, h0 + 0.004), (0.0345, h0 + 0.014)], 10), 'ChromeTrim', mat=RY)
    lv0 = Vector((h1 - 0.01, 0, 0.026))
    lv1 = Vector((h0 - 0.012, 0, 0.060))
    L_ = (lv1 - lv0).length
    a.add(bm_box(0.026, 0.012, L_ + 0.01, 0.003, 1), 'HiVisYellow',
          mat=sock_xz((lv0 + lv1) / 2, Vector((0, 1, 0)), (lv1 - lv0).normalized()), sil='lever')
    a.add(bm_box(0.014, 0.03, 0.014, 0.002, 1), 'HiVisYellow', mat=T(lv1.x, 0, lv1.z + 0.002))           # the thumb pad
    a.add(bm_box(0.012, 0.016, 0.02, 0.002, 1), 'PanelSlate', mat=T(lv0.x, 0, lv0.z - 0.006))            # the pivot lug
    sa = math.radians(AC_SPOUT_A)
    sd = Vector((math.cos(sa), 0, -math.sin(sa)))
    s0 = Vector((h1 - 0.004, 0, 0.004))
    s1 = s0 + sd * 0.05
    m, L_ = along(s0, s1)
    a.add(bm_cyl(0.0085, L_, 8, r2=0.0075), 'ChromeTrim', mat=m, smooth_angle=50, sil='head')
    a.socket('Grip', mat=T(0.215, 0, 0))
    a.socket('Nozzle', mat=sock_xz(s1, sd, Vector((math.sin(sa), 0, math.cos(sa)))))
    a.socket('Tag', mat=T(0.195, 0, -0.034))
    pts = []
    for x_, r_ in ((-0.225, 0.0), (-0.206, 0.046), (-0.16, 0.065), (0.21, 0.065), (0.256, 0.046), (0.275, 0.0)):
        if r_ == 0:
            pts.append(Vector((x_, 0, 0)))
        else:
            pts += [Vector((x_, r_ * math.cos(2 * math.pi * k / 10), r_ * math.sin(2 * math.pi * k / 10))) for k in range(10)]
    a.col_hull(pts)
    # the EMPTY tag
    t = _vt('SM_AirCanister_EmptyTag', 'EMPTY tag for the spare air canister (stage 17 V5 brief 4d): a Starlight paper luggage tag 7 W x 4 H x 0.2 (its top corners clipped) on a 3 cm Ink string, EMPTY in Ink on both faces. Pivot = the string\'s top (the hinge at SM_AirCanister socket Tag); it hangs down -Z and its faces look +-Y, so the code can let it swing about X. Shown from the replicated Empty state. No collision.', nocol=True)
    t.add(bm_cyl(0.0015, 0.03, 4), 'Ink', mat=T(0, 0, -0.015))
    shape = [(-0.035, -0.07), (0.035, -0.07), (0.035, -0.042), (0.024, -0.03), (-0.024, -0.03), (-0.035, -0.042)]
    t.add(bm_extrude(shape, -0.001, 0.001), 'Starlight', mat=R(90, 0, 0) @ Matrix.Identity(4))
    for side, sgn in ((1, 1), (-1, -1)):
        e = bm_text('EMPTY', 0.016, 0.06, 1)
        Fm = R(90, 0, 0) if side > 0 else R(90, 0, 180)
        t.add(e, 'Ink', mat=Fm @ T(0, -0.051, 0.0014))


# ---------------------------------------------------------------- 4e. the rack
def _rack():
    a = _vt('SM_SpareAirRack', 'SPARE AIR rack (stage 17 V5 brief 4e): trustworthy safety kit. A Panel Slate back plate 70 W x 72 H x 3 (corners r 6), standing off the hold\'s r 200 wall by the arc\'s sagitta (3.3 cm) on a hidden mount, as the LIFE RING board; a Hull Cream header plate 60 x 12 with SPARE AIR (Ink, cap 6) and Two per flight. Breathe responsibly. (cap 1.6); three Hull Cream canister shadow-board shapes; bays 1 and 2 with chrome spring clips (C-loops r 7 at +-12 round the bottle); bay 3 has no clips, only a taped Starlight card BAY 3: / BUDGET CUT (Ink) under two Hull Cream tape strips (decoration). Pivot = the wall contact at the back centre: +X out of the wall, +Z up. Sockets Bay_0 and Bay_1 (aliases Home_CanisterL, Home_CanisterR for ASpareAirRack): a hung canister\'s pivot, socket +X UP (the canister\'s nozzle end) and +Z out of the wall (its lever faces the room), so the tool sits at the socket transform as it is. One UCX box on the plate.', nocol=False, tool=True)
    a.add(bm_box(0.06, 0.40, 0.10), 'PanelSlate', mat=T(RK_SAG / 2 + 0.001, 0, 0))     # hidden mount (wall -> plate)
    PF = T(RK_SAG, 0, 0) @ FACE['+X']             # drawing frame on the plate's back plane: x = reader's right, y up
    a.add(bm_extrude(rrect(RK_W, RK_H, 0.06, 2), 0.0, RK_T, cham=0.004), 'PanelSlate', mat=PF, smooth_angle=40, sil='plate')
    F = T(RK_FRONT, 0, 0) @ FACE['+X']            # drawing frame on the plate's front
    a.add(bm_extrude(rrect(0.60, 0.12, 0.012, 2, cy=0.285), 0.0, 0.004), 'HullCream', mat=F)
    text(a, 'SPARE AIR', 0.06, 'Ink', F, 0, 0.300, 0.0045, max_w=0.56, res=1)
    text(a, 'Two per flight. Breathe responsibly.', 0.016, 'Ink', F, 0, 0.250, 0.0045, max_w=0.56, res=1)
    # the shadow-board shapes (a hung canister's outline, 1.2 cm halo): body, shoulder, head, lever
    cy = RK_BAY_Y
    for bx in RK_BAYS:
        shapes = [rrect(0.148, 0.404, 0.03, 2, cx=bx, cy=cy - 0.03),
                  rect(bx - 0.045, cy + 0.165, bx + 0.045, cy + 0.19),
                  rrect(0.09, 0.115, 0.012, 2, cx=bx, cy=cy + 0.225)]
        a.add(bm_flat_polys([ccw(s_) for s_ in shapes], 0.0015), 'HullCream', mat=F)
    cz = AC_R + 0.005                             # the canister axis stands off the plate's front
    for bi, bx in enumerate(RK_BAYS[:2]):
        for dz in (-0.12, 0.12):
            # a C-loop round the bottle: an open ring r 7 (a horizontal arc round the axis, open to the room)
            c = Vector((RK_FRONT + cz, bx, cy + 0.0 + dz))
            a.add(_arc_tube(Vector((0, 0, 0)), 0.07, 0.005, 40, 320, 7, 4), 'ChromeTrim',
                  mat=T(c.x, c.y, c.z), smooth_angle=60)     # open to the room; its back sits in the plate
        S_ = sock_xz(Vector((RK_FRONT + cz, bx, cy)), Vector((0, 0, 1)), Vector((1, 0, 0)))
        a.socket(f'Bay_{bi}', mat=S_)
        a.socket('Home_CanisterL' if bi == 0 else 'Home_CanisterR', mat=S_)
    # bay 3: the taped card
    bx = RK_BAYS[2]
    CF = F @ T(bx, cy + 0.02, 0.003) @ R(0, 0, -4)
    a.add(bm_flat_polys([rect(-0.07, -0.045, 0.07, 0.045)], 0.0), 'Starlight', mat=CF)
    text(a, 'BAY 3:', 0.018, 'Ink', CF, 0, 0.016, 0.0012, max_w=0.12, res=1)
    text(a, 'BUDGET CUT', 0.016, 'Ink', CF, 0, -0.016, 0.0012, max_w=0.125, res=1)
    for sx in (-1, 1):
        a.add(bm_flat_polys([ccw(rrect(0.05, 0.016, 0.001, 1))], 0.0), 'HullCream',
              mat=CF @ T(sx * 0.062, 0.040, 0.0024) @ R(0, 0, -sx * 35))
    a.col((RK_FRONT, RK_W, RK_H), loc=(RK_FRONT / 2, 0, 0))


def vitals_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Vitals'
    _halo()
    _dizzy_star()
    _hood()
    _canister()
    _rack()
    SECTION = keep


def _uev(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def vitals_post_build():
    for nm, b in VT_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'VITALS TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  bounds X {min(xs) * 100:.1f}..'
              f'{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)'
              f'  UCX {len(a.cols) + len(a.hulls)}')
        for sn, sm in a.sockets:
            print(f'VITALS SOCKET {nm}.{sn}: UE loc {_uev(sm.translation)}  +X (UE) {_uev(sm.col[0].to_3d() / 100)}'
                  f'  +Z (UE) {_uev(sm.col[2].to_3d() / 100)}')


# ---------------------------------------------------------------- previews (render-hidden) and the review sheet
def vitals_previews():
    global VT_C
    VT_C = bpy.data.collections.new('PreviewVitals')
    scene.collection.children.link(VT_C)
    VT_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, VT_Y0, 0)
    VT['B'] = B
    # 1. inside on cream: a blacked-out crewmate with the stars, a dead one with the halo, the rack with the LIFE RING
    pv_mesh('pv_vt_floor', [(bm_box(14.0, 10.0, 0.1), 'StationPanel', B @ T(2.0, 0, -0.05)),
                            (bm_box(0.2, 10.0, 3.2), 'HullCream', B @ T(-1.2, 0, 1.6))])
    f6_suit(B @ T(0.4, -1.0, 0), 'CherryRed', number=1, unsuited=True)
    head = B @ T(0.4, -1.0, 1.64)
    for k in range(3):
        ang = math.radians(120 * k + 20)
        inst('SM_FX_DizzyStar', head @ T(0.18 * math.cos(ang), 0.18 * math.sin(ang), 0.22 + 0.02 * math.sin(3 * ang))
             @ R(0, 0, math.degrees(ang) + 90))
    f6_suit(B @ T(0.4, 1.0, 0), 'CobaltBlue', number=2, unsuited=True)
    inst('SM_Body_Halo', B @ T(0.4, 1.0, 1.64 + 0.26) @ R(12, 0, 0))
    VT['pair'] = B @ T(0.4, 0, 1.4)
    # the rack on the wall, two canisters, the LIFE RING board beside it
    RW = B @ T(-1.1, -3.2, 1.25)
    inst('SM_SpareAirRack', RW)
    for s_ in ('Bay_0', 'Bay_1'):
        inst('SM_AirCanister', RW @ esk('SM_SpareAirRack', s_))
    inst('SM_LifeRing_Board', B @ T(-1.1, -4.3, 2.08) @ R(0, 0, 0))
    VT['rack'] = RW
    # 2. the canister close-up: full, and empty with its tag, on a slate card
    CK = B @ T(4.0, 0, 1.0)
    pv_mesh('pv_vt_card', [(bm_box(0.05, 1.4, 0.9), 'PanelSlate', CK @ T(-0.3, 0, 0))])
    UP = sock_xz(Vector((0, 0, 0)), Vector((0, 0, 1)), Vector((1, 0, 0)))     # upright, the lever to the camera
    inst('SM_AirCanister', CK @ T(0, -0.25, 0.1) @ UP)
    E = CK @ T(0.05, 0.25, 0.05) @ R(0, 0, 90)                                  # empty, as held: level, lever up
    inst('SM_AirCanister', E)
    inst('SM_AirCanister_EmptyTag', T(*(E @ esk('SM_AirCanister', 'Tag')).translation) @ R(0, 0, 90) @ R(10, 0, 0))
    VT['can'] = CK
    # 3. outside (Deep Space): suited crew, a passenger in the bubble, crew in the hood (the silhouette test), a halo
    O = B @ T(0, 80.0, 0)                          # well clear of the inside set
    f6_suit(O @ T(0, -1.2, 0), 'ShuttleOrange', number=1)
    standin('pv_vt_pax', O @ T(0, 0, 0), 'Regolith', 'SM_Pax_Hat_Pillbox')
    inst('SM_Float_Bubble', O @ T(0, 0, 1.62))
    f6_suit(O @ T(0, 1.2, 0), 'Avocado', number=2, unsuited=True)
    inst('SM_Float_Hood_Crew', O @ T(0, 1.2, 1.62))
    inst('SM_Body_Halo', O @ T(0, -2.6, 1.9) @ R(12, 0, 0))
    VT['out'] = O
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        VT_C.objects.link(o)


def vitals_renders():
    if os.environ.get('VITALS_NORENDER'):
        return
    VT_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(50), 0, math.radians(200)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end, cam_d.clip_start = 500.0, 0.02
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_vt{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    p = VT['pair'].translation
    ts(p + Vector((3.2, 0, 0.5)), p + Vector((0, 0, 0.2)), 40)                         # stars vs halo on cream
    h = VT['pair'].translation + Vector((0, 1.0, 0.5))
    ts(h + Vector((0.9, 0.2, 0.15)), h, 45)                                            # the halo close on cream
    r = VT['rack'].translation
    ts(r + Vector((3.0, -0.4, 0.2)), r + Vector((0, -0.4, 0.1)), 35)                   # the rack at 3 m with the LIFE RING
    ts(r + Vector((1.0, 0.35, 0.0)), r + Vector((0, 0.0, -0.05)), 40)                  # the rack close, bay 3
    c = VT['can'].translation
    ts(c + Vector((1.0, 0, 0.15)), c + Vector((0, 0, 0.05)), 45)                       # canisters full and empty
    ts(c + Vector((0.55, 0.05, 0.25)), c + Vector((0.05, 0.25, 0.05)), 45)             # empty, the tag hanging
    o = VT['out'].translation
    ts(o + Vector((10.0, 0, 1.3)), o + Vector((0, 0, 1.3)), 50)                        # the silhouettes at 10 m
    ts(o + Vector((1.4, 1.6, 1.8)), o + Vector((0, 1.2, 1.65)), 45)                    # the hood close
    contact_sheet(tiles, 4, '57_Vitals.png', '57_Vitals_Gray.png')
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    VT_C.hide_render = True
