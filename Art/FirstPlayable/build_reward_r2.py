# ================================================================ Reward loop R2: the Hangar and Gibby's Wish Book (look)
# The Wish Book lectern, its book, the pneumatic tube and capsule; the OPEN THE GATE lever (post, handle, lit lamp); the
# GATE CLOSED roll-up shutter (box, slats, the slate replacement slat, the sign); the cabin decor (the lava lamp on its
# shelf and its blobs, the bobblehead body and head); the Fit-Out Crew clipboard. Previews and review renders.
# Brief: Docs/Art/RewardLoop_Brief.md sections 1-4. Spec: Docs/RewardLoop_Plan.md "R2 build spec".
# exec'd by build_first_playable.py after build_vitals.py. Rebuild:
#   blender -b --factory-startup --python build_first_playable.py -- <out> --only RewardR2
#   (R2_NORENDER=1 skips the sheet 60_RewardR2). Import: import_to_unreal.py --set RewardR2.
# Baked text uses the kit's built-in font (bm_text, all caps), as every sign in the kit; the panel art carries the
# real fonts (Art/UI/WishBook). Text is the tri cost here: the over-budget meshes are reported in the post-build pass.
R2 = {}
R2_C = None
R2_Y0 = 1000.0           # preview studio (Blender Y, m). Was 43 km: float32 there snaps to 4 mm and broke text and badges (Review 1 W2/W3)
R2_BUDGET = {'SM_WishBook_Lectern': 1200, 'SM_WishBook_Book': 600, 'SM_WishBook_Tube': 900, 'SM_WishBook_Capsule': 160,
             'SM_GateLever_Post': 700, 'SM_GateLever_Handle': 300, 'SM_GateLever_Lamp_On': 40,
             'SM_GateShutter': 400, 'SM_GateShutter_Slat': 30, 'SM_GateShutter_SlatPatch': 60,
             'SM_GateShutter_Sign': 200,
             'SM_Decor_LavaLamp': 700, 'SM_Decor_LavaBlob': 40, 'SM_Decor_Bobblehead_Body': 500,
             'SM_Decor_Bobblehead_Head': 300, 'SM_FitOut_Sign': 150}
# lectern (m, Blender; pivot = the floor at the lectern's front centre, +X toward the reader, +Z up)
LT_C = Vector((-0.25, 0.0, 1.05))                # the top's centre (the reading surface)
LT_TILT = 15.0                                   # the top tilts toward the reader
LT_D, LT_W, LT_T = 0.45, 0.60, 0.035
LT_F = T(*LT_C) @ R(0, LT_TILT, 0)               # the top's frame: x toward the reader along the slope, z = the normal
LT_BOOK_X = 0.05                                 # the book's centre on the top (its front edge against the lip)
# tube path (lectern frame): mouth beside the top's back right corner (Blender +Y = the reader's right), up to the canopy
TB_X0, TB_Y = -0.50, 0.40
TB_R = 0.06
TB_GLASS = (1.55, 1.95)                          # the clear section (head height)
TB_TOP = 4.90                                    # Gate 3's canopy underside is 4.6-5.4 m over the deck (4.75 at the board)
# lever post (pivot = the floor centre, +X toward the puller)
LV_TOP = 1.20                                    # the post's top, the box above it
LV_PIV = Vector((0.0, 0.0, 1.34))                # the handle's hinge
# shutter (pivot = the floor centre of the opening, +X toward the deck)
SH_W, SH_H, SH_N = 3.00, 2.50, 20
SH_SLAT = SH_H / SH_N
SH_PATCH = 7                                     # slat index (0 = the bottom) that is the Panel Slate replacement
# lava lamp (pivot = the shelf's back centre at its underside, against the wall; +X out of the wall)
LL_X = 0.072                                     # the lamp's axis
LL_GLOBE = [(0.040, 0.120), (0.055, 0.190), (0.035, 0.340)]     # (r, z): the opaque teal bottle


def _r2(name, note, nocol=True, tool=True):
    a = (Tool if tool else Asset)(name, note, nocol=nocol)
    a.section = 'RewardR2'
    return a


def _globe_r(z):
    (r0, z0), (r1, z1), (r2, z2) = LL_GLOBE
    if z <= z1:
        return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return r1 + (r2 - r1) * (z - z1) / (z2 - z1)


def _circle(r, n):
    return [(r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def _coin(asset, r, frame, ring='ShuttleOrange', n=16, d=0.002):
    """The G badge as a coin (RewardLoop_Brief Review 1 W2/W3): a complete disc d thick (no back cap: it sits on a face),
    the cream disc and the Ink G stepped proud of it (no teal swoosh), so nothing z-fights or clips at any distance.
    ring=None: a cream coin with the G only (the lectern placard's back). frame z = out."""
    if ring:
        asset.add(bm_extrude(_circle(r, n), 0.0, d, back=False), ring, mat=frame)
        asset.add(bm_disc(0.8 * r, n), 'HullCream', mat=frame @ T(0, 0, d + 0.0005))
        text(asset, 'G', 0.9 * r, 'Ink', frame, 0, 0.12 * r, d + 0.001, res=2, bold=0.03 * r)   # bold: the bar joins
    else:
        asset.add(bm_extrude(_circle(r, n), 0.0, d, back=False), 'HullCream', mat=frame)
        text(asset, 'G', 1.1 * r, 'Ink', frame, 0, 0.15 * r, 2 * d, res=2)


def _arc_xz(c, R_, a0, a1, n):
    """Points on an arc in the XZ plane about c (deg, 0 = +X, 90 = +Z)."""
    return [c + Vector((R_ * math.cos(math.radians(a0 + (a1 - a0) * k / (n - 1))), 0.0,
                        R_ * math.sin(math.radians(a0 + (a1 - a0) * k / (n - 1))))) for k in range(n)]


def _bend(p0, p1, p2, r, n=4):
    """A rounded corner from the p0->p1 run into the p1->p2 run (a 60s elbow): n points on the fillet."""
    a, b = (p0 - p1).normalized(), (p2 - p1).normalized()
    ang = a.angle(b)
    d = r / math.tan(ang / 2)
    s, e = p1 + a * d, p1 + b * d
    out = []
    for k in range(n):
        t = k / (n - 1)
        q = (1 - t) ** 2 * s + 2 * (1 - t) * t * p1 + t ** 2 * e       # a quadratic Bezier: close to the arc at 90 deg
        out.append(q)
    return out


# ---------------------------------------------------------------- 1. the lectern
def _lectern():
    a = _r2('SM_WishBook_Lectern', "Gibby's Wish Book lectern (reward loop R2 brief 1): a 60s boomerang-legged lectern. A walnut top 60 W x 45 D x 3.5 at 105 cm, tilted 15 deg toward the reader, with a chrome book lip; two splayed chrome boomerang legs on slate feet, a walnut apron and modesty panel; a Shuttle Orange header placard 70 x 18 on a chrome stalk above the back edge: GIBBY'S WISH BOOK (cream) and ORDER TODAY, FITTED TODAY!* (cream); on the apron's front, *FITTING TIMES MAY VARY. / MOSTLY THEY DON'T. (Ink on a cream strip). Pivot = the floor at the front centre, +X toward the reader, +Z up. Socket Book (the book's pivot on the top, +X toward the reader along the slope, +Z = the top's normal) and Use (the reader's eye target, the book centre). Place SM_WishBook_Tube at the same transform. UCX: two boxes (the top and the leg/panel block).", nocol=False)
    F = LT_F
    a.add(bm_box(LT_D, LT_W, LT_T), 'WalnutVeneer', mat=F @ T(0, 0, -LT_T / 2))
    a.add(bm_box(0.012, LT_W + 0.02, 0.014), 'ChromeTrim', mat=F @ T(LT_D / 2 - 0.006, 0, 0.007))      # the book lip
    a.add(bm_box(LT_D - 0.06, LT_W - 0.08, 0.05), 'WalnutVeneer', mat=F @ T(-0.01, 0, -LT_T - 0.025))  # the apron
    # the fine print on the apron's front face (under the top lip)
    AF = F @ T((LT_D - 0.06) / 2 - 0.01 + 0.0005, 0, -LT_T - 0.025) @ FACE['+X']
    a.add(bm_flat_polys([rect(-0.15, -0.021, 0.15, 0.021)], 0.0), 'HullCream', mat=AF)
    text(a, '*FITTING TIMES MAY VARY.', 0.010, 'Ink', AF, 0, 0.007, 0.002, max_w=0.28, res=1)
    text(a, "MOSTLY THEY DON'T.", 0.010, 'Ink', AF, 0, -0.010, 0.002, max_w=0.28, res=1)
    # the boomerang legs: chrome tubes from a splayed foot, kinked back, up under the top
    for sy in (-1, 1):
        pts = [Vector((0.07, sy * 0.34, 0.012)), Vector((-0.30, sy * 0.27, 0.46)), Vector((-0.20, sy * 0.21, 0.93))]
        a.add(tube3d(pts, 0.018, 6), 'ChromeTrim', smooth_angle=50, sil='leg')
        a.add(bm_cyl(0.034, 0.012, 8), 'PanelSlate', mat=T(0.07, sy * 0.34, 0.006))
    # the modesty panel between the legs (a walnut trapezoid, its top under the apron)
    MP = T(-0.27, 0, 0) @ FACE['+X']
    a.add(bm_extrude([(-0.20, 0.26), (0.20, 0.26), (0.24, 0.93), (-0.24, 0.93)], -0.01, 0.01), 'WalnutVeneer', mat=MP)
    # the header placard on its stalk
    bx = LT_C.x - (LT_D / 2) * math.cos(math.radians(LT_TILT)) + 0.02
    bz = LT_C.z + (LT_D / 2) * math.sin(math.radians(LT_TILT))
    a.add(bm_cyl(0.012, 1.50 - bz + 0.02, 8), 'ChromeTrim', mat=T(bx, 0, (1.50 + bz) / 2))
    PF = T(bx, 0, 1.59) @ FACE['+X']
    a.add(bm_extrude(rrect(0.70, 0.18, 0.03, 2), -0.01, 0.01, cham=0.003), 'ShuttleOrange', mat=PF, sil='placard')
    # Review 1 W3: the text 2 mm proud of the closed board's front (it was 0.5 mm and broke up in shade); the back is
    # plain orange with a small cream G coin
    text(a, "GIBBY'S WISH BOOK", 0.06, 'HullCream', PF, 0, 0.024, 0.012, max_w=0.64, res=2)
    text(a, 'ORDER TODAY, FITTED TODAY!*', 0.018, 'HullCream', PF, 0, -0.052, 0.012, max_w=0.60, res=1)
    a.add(bm_box(0.002, 0.62, 0.004), 'HullCream', mat=T(bx + 0.011, 0, 1.59 - 0.022))                 # the cream rule
    _coin(a, 0.045, T(bx - 0.01, 0, 1.59) @ FACE['-X'], ring=None)
    a.socket('Book', mat=F @ T(LT_BOOK_X, 0, 0))
    a.socket('Use', mat=F @ T(LT_BOOK_X, 0, 0.06))
    a.col((LT_D + 0.02, LT_W + 0.02, 0.10), mat=F @ T(0, 0, -0.04))
    a.col((0.42, 0.66, 0.92), loc=(-0.16, 0, 0.46))


# ---------------------------------------------------------------- 1. the book
def _book():
    a = _r2('SM_WishBook_Book', "Gibby's Wish Book (reward loop R2 brief 1): a fat open catalogue 46 W x 32 D x 7, lying open. A Shuttle Orange cover shows round the Hull Cream page block; each page carries blank printed blocks (Station Panel lines, a Cabin Teal picture block, an orange price dot); three side tabs on the reader's right edge in Cabin Teal, Shuttle Orange and Panel Slate; a Hi-Vis ribbon bookmark 3 wide from the gutter over the front edge, hanging 12 cm (the Use cue at 1.5x). Pivot = the cover's underside centre, +X toward the reader (the spine runs along X), +Z up. Sits at SM_WishBook_Lectern socket Book. No collision.")
    a.add(bm_box(0.33, 0.47, 0.008), 'ShuttleOrange', mat=T(0, 0, 0.004))
    a.add(bm_box(0.33, 0.022, 0.012), 'ShuttleOrange', mat=T(0, 0, 0.006))                 # the spine's ridge
    PE = FACE['+X']                                                                      # drawing (x, y) = (Y, Z), extrude along X
    for sy in (-1, 1):
        prof = [(sy * 0.006, 0.008), (sy * 0.225, 0.008), (sy * 0.225, 0.050), (sy * 0.12, 0.068), (sy * 0.006, 0.052)]
        a.add(bm_extrude(prof, -0.155, 0.155), 'HullCream', mat=PE, sil='pages')
        # the printed blocks on the outer and inner slopes
        for (y0, z0), (y1, z1), blocks in (((0.12, 0.068), (0.225, 0.050), 'outer'), ((0.006, 0.052), (0.12, 0.068), 'inner')):
            ang = math.degrees(math.atan2(z1 - z0, y1 - y0))
            mid = Vector((0, sy * (y0 + y1) / 2, (z0 + z1) / 2 + 0.0008))
            Fp = T(*mid) @ R(ang if sy > 0 else -ang, 0, 0)      # the slope's frame: y across the slope, z its normal
            w_ = math.hypot(y1 - y0, z1 - z0) - 0.02
            if blocks == 'outer':
                a.add(bm_flat_polys([rect(-0.11, -w_ / 2, -0.01, w_ / 2)], 0.0), 'CabinTeal', mat=Fp)
                for k in range(3):
                    a.add(bm_flat_polys([rect(0.01, -w_ / 2 + 0.008 + 0.022 * k, 0.12, -w_ / 2 + 0.016 + 0.022 * k)], 0.0),
                          'StationPanel', mat=Fp)
            else:
                for k in range(4):
                    a.add(bm_flat_polys([rect(-0.12 + 0.065 * k, -w_ / 2, -0.07 + 0.065 * k, w_ / 2)], 0.0),
                          'StationPanel', mat=Fp)
                a.add(bm_disc(0.014, 8), 'ShuttleOrange', mat=Fp @ T(0.10, 0, 0.0004))
    # the side tabs on the reader's right (+Y)
    for k, sw in enumerate(('CabinTeal', 'ShuttleOrange', 'PanelSlate')):
        a.add(bm_box(0.04, 0.03, 0.006), sw, mat=T(-0.09 + 0.09 * k, 0.233, 0.036 - 0.008 * k))
    # the Hi-Vis ribbon: along the gutter, over the front edge, hanging 12 cm in front of the lectern
    ry, rz = -0.175, 0.0605                     # on the reader's left page, clear of the fine print below
    a.add(bm_box(0.255, 0.03, 0.002), 'HiVisYellow', mat=T(0.0275, ry, rz))
    ang = math.degrees(math.atan2(rz - 0.03, 0.19 - 0.155))
    L = math.hypot(rz - 0.03, 0.19 - 0.155)
    a.add(bm_box(L + 0.003, 0.03, 0.002), 'HiVisYellow', mat=T((0.155 + 0.19) / 2, ry, (rz + 0.03) / 2) @ R(0, ang, 0))
    a.add(bm_box(0.002, 0.03, 0.096), 'HiVisYellow', mat=T(0.19, ry, 0.03 - 0.048))


# ---------------------------------------------------------------- 1. the tube and capsule
def _tube_path():
    """The centre line (lectern frame): the mouth, up past the glass, a 60s elbow back, up, a second elbow back, up into
    the canopy. Returns the polyline and the capsule path points (every bend sampled, so the capsule stays inside)."""
    A = Vector((TB_X0, TB_Y, 1.10))
    B = Vector((TB_X0, TB_Y, 2.20))
    Cc = Vector((TB_X0 - 0.35, TB_Y, 2.55))
    D = Vector((TB_X0 - 0.35, TB_Y, 3.80))
    E = Vector((TB_X0 - 0.65, TB_Y, 4.10))
    Fp = Vector((TB_X0 - 0.65, TB_Y, TB_TOP))
    e1a = _bend(A, B, Cc, 0.18, 4)
    e1b = _bend(B, Cc, D, 0.18, 4)
    e2a = _bend(Cc, D, E, 0.16, 4)
    e2b = _bend(D, E, Fp, 0.16, 4)
    return [A] + e1a + e1b + e2a + e2b + [Fp]


def _tube():
    a = _r2('SM_WishBook_Tube', "The Wish Book's pneumatic tube (reward loop R2 brief 1): a chrome tube r 6 from a flared mouth beside the lectern's back right corner (a Panel Slate hinged flap, propped open) up 3.8 m into the Gate 3 canopy (its top at 4.9 m: the canopy underside is 4.75 m at the departure board) with two 60s elbows swinging back 0.65 m; a CLEAR section 40 long at head height (1.55-1.95 m) on MATERIAL SLOT 1 = M_Windshield_Glass (glints at vertex alpha 1) between two chrome collars; three Panel Slate clamp bands. Pivot = the lectern's pivot (place it at SM_WishBook_Lectern's transform). Sockets CapsulePath_0..N: the capsule's path from the mouth to the canopy, in order, each +X along the travel (the capsule rides them in 0.6 s; use every socket that exists, so the bends stay inside). No collision (it stands behind the lectern).")
    a.mats = [MAT, MAT_GLASS]
    path = _tube_path()
    g0, g1 = TB_GLASS
    lower = [p for p in path if p.z <= g0 + 1e-6] + [Vector((TB_X0, TB_Y, g0))]
    upper = [Vector((TB_X0, TB_Y, g1))] + [p for p in path if p.z > g1 + 1e-6]
    a.add(tube3d(lower, TB_R, 8), 'ChromeTrim', smooth_angle=50, sil='tube')
    a.add(tube3d(upper, TB_R, 8), 'ChromeTrim', smooth_angle=50, sil='tube')
    # the clear section: an open glass cylinder (outer face; the capsule shows through it)
    a.add(lathe_wind([(TB_R + 0.002, g0 - 0.01), (TB_R + 0.002, g1 + 0.01)], 10), None, mat=T(TB_X0, TB_Y, 0),
          mat_index=1, smooth_angle=50)
    f0 = len(a.bm.faces)
    th0, th1 = math.radians(-40), math.radians(-12)            # a glint strip, upper left as the reader sees it
    q = [Vector(((TB_R + 0.005) * math.cos(t_), (TB_R + 0.005) * math.sin(t_), z)) for t_, z in
         ((th0, g0 + 0.04), (th1, g0 + 0.04), (th1, g1 - 0.06), (th0, g1 - 0.06))]
    a.add(orient(bm_tris([q]), lambda c: Vector((c.x, c.y, 0.0))), None, mat=T(TB_X0, TB_Y, 0), mat_index=1)
    glint_mark(a, f0)
    for z in (g0, g1):                                         # the chrome collars
        a.add(lathe_wind([(TB_R + 0.010, z - 0.02), (TB_R + 0.010, z + 0.02)], 8), 'ChromeTrim', mat=T(TB_X0, TB_Y, 0))
    # the flared mouth and its slate flap (hinged on the back edge, propped 25 deg open)
    a.add(lathe_wind([(TB_R, 1.04), (TB_R + 0.012, 1.10), (TB_R + 0.03, 1.15)], 8), 'ChromeTrim',
          mat=T(TB_X0, TB_Y, 0), smooth_angle=50, sil='tube')
    a.add(bm_cyl(TB_R + 0.034, 0.006, 10), 'PanelSlate',
          mat=T(TB_X0 - TB_R - 0.03, TB_Y, 1.155) @ R(0, -25, 0) @ T(TB_R + 0.03, 0, 0.003))
    a.add(bm_cyl(0.006, 0.05, 6), 'ChromeTrim', mat=T(TB_X0 - TB_R - 0.03, TB_Y, 1.155) @ R(90, 0, 0))   # the hinge pin
    a.add(lathe_wind([(0.0, 0.99), (TB_R, 1.04)], 8), 'ChromeTrim', mat=T(TB_X0, TB_Y, 0), smooth_angle=50)   # the stub's end
    m, L = along(Vector((TB_X0 + 0.02, TB_Y - 0.05, 1.06)), Vector((TB_X0 + 0.06, 0.26, 1.06)))
    a.add(bm_box(0.03, 0.012, L), 'ChromeTrim', mat=m)                                                  # bracket to the lectern
    # three clamp bands
    for z, x in ((1.30, TB_X0), (3.10, TB_X0 - 0.35), (4.55, TB_X0 - 0.65)):
        a.add(lathe_wind([(TB_R + 0.008, z - 0.0125), (TB_R + 0.008, z + 0.0125)], 8), 'PanelSlate', mat=T(x, TB_Y, 0))
        a.add(bm_box(0.012, 0.02, 0.025), 'PanelSlate', mat=T(x + TB_R + 0.012, TB_Y, z))                 # the bolt lug
    # the capsule path
    pts = path
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        up = Vector((0, 1, 0)) if abs(d.y) < 0.9 else Vector((1, 0, 0))
        a.socket(f'CapsulePath_{i}', mat=sock_xz(p, d, up.cross(d)))
    R2['tube_n'] = len(pts)


def _capsule():
    a = _r2('SM_WishBook_Capsule', 'The order capsule (reward loop R2 brief 1): a chrome capsule r 5 x 18 with domed ends, a Shuttle Orange band round its middle and a slot showing the rolled cream requisition slip inside. Pivot = the centre, +X along the axis (the way it travels), +Z = the slot side. Rides SM_WishBook_Tube sockets CapsulePath_*. No collision.')
    RY = R(0, 90, 0)
    prof = [(0.0, -0.09), (0.032, -0.083), (0.05, -0.06), (0.05, 0.06), (0.032, 0.083), (0.0, 0.09)]
    a.add(lathe_wind(prof, 8), 'ChromeTrim', mat=RY, smooth_angle=50, sil='body')
    a.add(lathe_wind([(0.0515, -0.016), (0.0515, 0.016)], 8), 'ShuttleOrange', mat=RY, smooth_angle=50)
    a.add(bm_box(0.07, 0.022, 0.004), 'Ink', mat=T(0.035, 0, 0.0505))                 # the slot
    a.add(bm_box(0.064, 0.016, 0.004), 'HullCream', mat=T(0.035, 0, 0.0515))          # the slip inside


# ---------------------------------------------------------------- 2. the lever
def _lever():
    a = _r2('SM_GateLever_Post', 'OPEN THE GATE lever post (reward loop R2 brief 2): a square post 14 x 14 x 120 in the 45 deg hazard stripe (Hi-Vis and Ink: moving machinery) on a slate plinth, topped by a Hull Cream box 30 (along X) x 20 x 24 with a quadrant slot along its top (an Ink slot between two chrome toothed quadrant arcs); a Hull Cream placard 44 x 14 on the post under the box, facing the puller: OPEN THE GATE (Ink) and HOST ONLY. HOLD TO PULL. (Ink); a round lamp r 3 on the box front, Panel Slate (off) in a chrome bezel. Pivot = the floor centre, +X toward the puller, +Z up. Sockets Pivot (the handle\'s hinge: attach SM_GateLever_Handle there; its axis = socket Y) and Lamp (SM_GateLever_Lamp_On, shown while bInHangar is false: the gate is open). UCX: the post and the box.', nocol=False)
    a.add(bm_box(0.26, 0.26, 0.04), 'PanelSlate', mat=T(0, 0, 0.02))
    a.add(bm_box(0.14, 0.14, LV_TOP - 0.04), 'Ink', mat=T(0, 0, 0.04 + (LV_TOP - 0.04) / 2), sil='post')
    for face, F in (('+X', T(0.0701, 0, 0) @ FACE['+X']), ('-X', T(-0.0701, 0, 0) @ FACE['-X']),
                    ('+Y', T(0, 0.0701, 0) @ FACE['+Y']), ('-Y', T(0, -0.0701, 0) @ FACE['-Y'])):
        hazard(a, F, -0.07, 0.04, 0.07, LV_TOP, w=0.06, z=0.0)
    # the box with its quadrant slot
    BZ = LV_TOP + 0.12
    a.add(bm_box(0.30, 0.20, 0.24), 'HullCream', mat=T(0, 0, BZ), sil='box')
    a.add(bm_flat_polys([rect(-0.12, -0.016, 0.12, 0.016)], 0.0), 'Ink', mat=T(0, 0, LV_TOP + 0.2405))
    for sy in (-1, 1):
        arc = _arc_xz(Vector((0, sy * 0.026, LV_PIV.z)), 0.115, 50, 130, 6)
        a.add(tube3d(arc, 0.006, 4), 'ChromeTrim', smooth_angle=60)
        for k in range(4):                                   # the teeth
            p = _arc_xz(Vector((0, sy * 0.026, LV_PIV.z)), 0.122, 60 + 20 * k, 60 + 20 * k, 2)[0]
            a.add(bm_box(0.008, 0.008, 0.01), 'ChromeTrim', mat=T(*p))
    # the lamp (off) on the box front, in a chrome bezel
    LZ = BZ + 0.02
    a.add(lathe_wind([(0.036, 0.0), (0.036, 0.006), (0.031, 0.008)], 12), 'ChromeTrim', mat=T(0.15, 0, LZ) @ R(0, 90, 0))
    a.add(bm_disc(0.031, 12), 'PanelSlate', mat=T(0.1565, 0, LZ) @ R(0, 90, 0))
    a.socket('Lamp', mat=T(0.157, 0, LZ))
    # the placard under the box
    PF = T(0.0712, 0, LV_TOP - 0.11) @ FACE['+X']
    a.add(bm_extrude(rrect(0.44, 0.14, 0.015, 2), 0.0, 0.008), 'HullCream', mat=PF)
    text(a, 'OPEN THE GATE', 0.04, 'Ink', PF, 0, 0.022, 0.010, max_w=0.40, res=2)                  # 2 mm proud
    text(a, 'HOST ONLY. HOLD TO PULL.', 0.016, 'Ink', PF, 0, -0.036, 0.010, max_w=0.40, res=1)
    a.socket('Pivot', mat=T(*LV_PIV))
    a.col((0.16, 0.16, LV_TOP), loc=(0, 0, LV_TOP / 2))
    a.col((0.30, 0.20, 0.24), loc=(0, 0, BZ))
    a.col((0.02, 0.44, 0.14), mat=T(0.08, 0, LV_TOP - 0.11))

    h = _r2('SM_GateLever_Handle', 'OPEN THE GATE lever handle (reward loop R2 brief 2): a railway lever. A chrome hinge hub (along Y), a chrome shaft r 1.5 rising 41 cm, a Hi-Vis grip r 2.5 x 14 on top (1.5x: the Use cue) with a chrome thumb latch on the puller\'s side. Pivot = the hinge (SM_GateLever_Post socket Pivot), the shaft along +Z, +X toward the puller. The code pitches it about the socket\'s Y: rest = leaning 35 deg AWAY from the puller (UE relative pitch +35), pulled = 35 deg toward the puller (pitch -35): the 70 deg swing over the 1 s hold. No collision.')
    h.add(bm_cyl(0.026, 0.07, 10), 'ChromeTrim', mat=R(90, 0, 0), smooth_angle=50)
    h.add(bm_cyl(0.015, 0.41, 8), 'ChromeTrim', mat=T(0, 0, 0.205), smooth_angle=50, sil='shaft')
    h.add(lathe_wind([(0.0, 0.41), (0.025, 0.415), (0.025, 0.545), (0.0, 0.55)], 10), 'HiVisYellow', smooth_angle=50,
          sil='grip')
    h.add(bm_box(0.008, 0.014, 0.11), 'ChromeTrim', mat=T(0.034, 0, 0.46))                          # the thumb latch
    h.add(bm_cyl(0.004, 0.10, 4), 'ChromeTrim', mat=T(0.022, 0, 0.36))                              # its rod
    h.add(bm_box(0.026, 0.012, 0.012), 'ChromeTrim', mat=T(0.02, 0, 0.405))

    l_ = _r2('SM_GateLever_Lamp_On', 'OPEN THE GATE lamp, lit (reward loop R2 brief 2): a Go Green lamp lens r 3, a low dome, on MI_Palette_Lamp (the gate is open: done). Pivot = the lens\'s back centre, +X out (SM_GateLever_Post socket Lamp). No collision.')
    l_.add(lathe_wind([(0.031, 0.0), (0.024, 0.004), (0.0, 0.006)], 12), 'GoGreen_Lamp', mat=R(0, 90, 0), smooth_angle=60)


# ---------------------------------------------------------------- 2. the shutter
def _slat_profile():
    return [(-0.008, -SH_SLAT / 2), (0.004, -SH_SLAT / 2 + 0.006), (0.011, -0.022), (0.011, 0.022),
            (0.004, SH_SLAT / 2 - 0.006), (-0.008, SH_SLAT / 2)]


def _shutter():
    a = _r2('SM_GateShutter', 'GATE CLOSED roll-up shutter frame (reward loop R2 brief 2): a Shuttle Orange roller box 310 x 30 x 30 across the top of a 300 x 250 opening, carrying the round G badge on its front, with chrome end caps; two Panel Slate guide channels down the sides. The curtain is 20 separate slats (SM_GateShutter_Slat, slat 7 = SM_GateShutter_SlatPatch) so the code can roll it: Pivot = the floor centre of the opening, +X toward the deck, +Z up; sockets Slat_00..Slat_19 = each slat\'s closed position (00 at the floor), Sign = the sign on slat 10\'s front. Rolling up (1.5 s): move every slat up by the same offset; hide a slat once its centre passes Z 250 (into the box). Fit the entrance width by scaling Y (the width; the slats run 300 along Y) on the frame and every slat alike. UCX: the box and the two channels (the closed curtain gets its own blocking volume in the level if needed).', nocol=False)
    a.add(bm_box(0.30, SH_W + 0.10, 0.30), 'ShuttleOrange', mat=T(0, 0, SH_H + 0.15), sil='box')
    for sy in (-1, 1):
        a.add(bm_cyl(0.155, 0.012, 12), 'ChromeTrim', mat=T(0, sy * (SH_W / 2 + 0.056), SH_H + 0.15) @ R(90, 0, 0))
        a.add(bm_box(0.06, 0.05, SH_H), 'PanelSlate', mat=T(0, sy * (SH_W / 2 + 0.02), SH_H / 2))
    badge_lite(a, 0.11, T(0.1502, 0, SH_H + 0.15) @ FACE['+X'], n=14)
    a.add(bm_box(0.004, SH_W + 0.08, 0.02), 'HullCream', mat=T(0.151, 0, SH_H + 0.015))         # the lip stripe
    for i in range(SH_N):
        a.socket(f'Slat_{i:02d}', mat=T(0, 0, SH_SLAT / 2 + SH_SLAT * i))
    a.socket('Sign', mat=T(0.012, 0, SH_SLAT / 2 + SH_SLAT * 10))
    a.col((0.30, SH_W + 0.10, 0.30), loc=(0, 0, SH_H + 0.15))
    for sy in (-1, 1):
        a.col((0.06, 0.05, SH_H), loc=(0, sy * (SH_W / 2 + 0.02), SH_H / 2))

    PEX = FACE['-Y']                                    # drawing (x, y) = (X, Z), extrude along -Y
    s = _r2('SM_GateShutter_Slat', 'One GATE CLOSED shutter slat (reward loop R2 brief 2): Hull Cream, 300 long x 12.5 tall with a soft rounded front. Pivot = its centre, +X toward the deck (its front), +Z up. 19 of the 20 slats (all but slat 7) at SM_GateShutter sockets Slat_*. No collision.')
    s.add(bm_extrude(_slat_profile(), -SH_W / 2, SH_W / 2), 'HullCream', mat=PEX, smooth_angle=20)
    p = _r2('SM_GateShutter_SlatPatch', 'The mismatched replacement slat (reward loop R2 brief 2, the gag): SM_GateShutter_Slat in Panel Slate with two Hull Cream tape strips 8 cm wide across it, 4 mm proud. Slat 7 (socket Slat_07). Pivot as the slat. No collision.')
    p.add(bm_extrude(_slat_profile(), -SH_W / 2, SH_W / 2), 'PanelSlate', mat=PEX, smooth_angle=20)
    for y, rot in ((-0.62, 6), (0.48, -9)):                     # Review 1 N2: 8 cm wide, 4 mm proud of the front
        p.add(bm_box(0.006, 0.08, SH_SLAT + 0.04), 'HullCream', mat=T(0.012, y, 0) @ R(rot, 0, 0))

    g = _r2('SM_GateShutter_Sign', 'GATE CLOSED sign (reward loop R2 brief 2): a Hull Cream placard 120 x 40 x 1.5 with an Ink rim: GATE CLOSED (Ink) and BOARDING SOON. THANK YOU FOR YOUR PATIENCE! (Ink). Pivot = its back centre, +X out (SM_GateShutter socket Sign; attach it to slat 10 so it rises with it). No collision.')
    F = FACE['+X']
    g.add(bm_extrude(rrect(1.20, 0.40, 0.04, 2), 0.0, 0.015), 'Ink', mat=F)
    g.add(bm_extrude(rrect(1.16, 0.36, 0.03, 2), 0.0, 0.0165), 'HullCream', mat=F)
    text(g, 'GATE CLOSED', 0.10, 'Ink', F, 0, 0.045, 0.0185, max_w=1.08, res=2)                    # 2 mm proud
    text(g, 'BOARDING SOON. THANK YOU FOR YOUR PATIENCE!', 0.024, 'Ink', F, 0, -0.095, 0.0185, max_w=1.08, res=1)


# ---------------------------------------------------------------- 3a. the lava lamp
def _lavalamp():
    a = _r2('SM_Decor_LavaLamp', 'Lava lamp with its wall shelf (reward loop R2 brief 3a; cabin decor DECOR_LavaLamp): a walnut wall shelf 22 W x 14 D x 2 with a chrome front lip and two chrome brackets; a chrome cone foot r 6 to 3 x 10; the classic tapered bottle r 4 / 5.5 / 3.5 x 22 in OPAQUE Cabin Teal (12 sides); a chrome cone cap r 3.5 to 1.5 x 6. 40 cm tall from the shelf\'s underside. The blobs are separate (SM_Decor_LavaBlob, MI_Palette_Sign glow). Pivot = the shelf\'s back centre at its underside, against the wall; +X out of the wall, +Z up. Sockets Blob_0..2 (each blob\'s start, +X out of the bottle) and Sign (the Fit-Out clipboard\'s hang point, under the shelf lip). Blob motion (Should): each rises and sinks between Z 14 and Z 34 cm; keep it in the bottle\'s surface with its centre\'s offset from the axis (X 7.2 cm, Y 0) = r(z) - 0.5 cm, r(z) = 4.0 at Z 12 -> 5.5 at Z 19 -> 3.5 at Z 34 (linear), along the socket\'s direction. Placed on the cockpit\'s rear wall by the door (ACompanyDecorSocket). No collision.')
    a.add(bm_box(0.14, 0.22, 0.02), 'WalnutVeneer', mat=T(0.07, 0, 0.01), sil='shelf')
    a.add(bm_box(0.006, 0.22, 0.01), 'ChromeTrim', mat=T(0.137, 0, 0.025))
    for sy in (-1, 1):
        a.add(bm_box(0.004, 0.016, 0.08), 'ChromeTrim', mat=T(0.002, sy * 0.08, -0.04))
        m, L = along(Vector((0.004, sy * 0.08, -0.07)), Vector((0.11, sy * 0.08, -0.002)))
        a.add(bm_cyl(0.004, L, 4), 'ChromeTrim', mat=m)
    a.add(lathe_wind([(0.0, 0.02), (0.06, 0.02), (0.03, 0.12), (0.0, 0.12)], 12), 'ChromeTrim', mat=T(LL_X, 0, 0),
          smooth_angle=40, sil='lamp')
    gl = [(0.0, LL_GLOBE[0][1])] + LL_GLOBE + [(0.0, LL_GLOBE[-1][1])]
    a.add(lathe_wind(gl, 12), 'CabinTeal', mat=T(LL_X, 0, 0), smooth_angle=40, sil='lamp')
    a.add(lathe_wind([(0.0, 0.34), (0.035, 0.34), (0.015, 0.40), (0.0, 0.40)], 12), 'ChromeTrim', mat=T(LL_X, 0, 0),
          smooth_angle=40, sil='lamp')
    # Review 1 N3: each blob's centre 5 mm INSIDE the bottle, so a blob (scale <= 1) is at most 8 mm proud and stays
    # inside the outline seen from the front and the sides; Blob_0 up off the narrow foot, the azimuths nearer the front
    for i, (z, az) in enumerate(((0.17, -20.0), (0.23, 12.0), (0.29, 25.0))):
        r_ = _globe_r(z) - 0.005
        d = Vector((math.cos(math.radians(az)), math.sin(math.radians(az)), 0.0))
        a.socket(f'Blob_{i}', mat=sock_xz(Vector((LL_X, 0, z)) + d * r_, d, Vector((0, 0, 1))))
    a.socket('Sign', mat=T(0.142, 0.06, 0.0))
    b = _r2('SM_Decor_LavaBlob', 'A lava lamp blob (reward loop R2 brief 3a): a faceted lump r 2 (6 x 4 facets), squashed to 0.6 deep and 0.85 tall, Shuttle Orange glow (MI_Palette_Sign, a low glow, never red). Pivot = its centre, +X out of the bottle. Three at SM_Decor_LavaLamp sockets Blob_0..2 (scale 0.8-1.0: larger ones poke out of the bottle\'s outline). No collision.')
    b.add(bm_sphere(0.02, 6, 4), 'ShuttleOrange_Glow', mat=Matrix.Diagonal((0.6, 1.0, 0.85, 1.0)), smooth_angle=10)


# ---------------------------------------------------------------- 3b. the bobblehead
BB_SOCK = 0.072                                  # the spring's top (the head socket)


def _bobble():
    a = _r2('SM_Decor_Bobblehead_Body', "Dashboard Gibby bobblehead, body (reward loop R2 brief 3b; DECOR_Bobblehead): a walnut puck base r 4 x 1.5 with a cream plate 2 mm proud on the front (GIBBY, Ink); a chunky figure in the orange jumpsuit with teal collar and cuffs, the right arm raised in a wave with an open cream mitten (a flat palm facing the pilot, a short thumb angled toward the midline), a chrome spring at the neck. Faceless until Gibby's design is final: the head is a separate mesh. Pivot = the base's bottom centre, +X toward the pilot, +Z up. Sockets Head (the spring's top: SM_Decor_Bobblehead_Head attaches here; wobble it about this point) and Sign (the Fit-Out clipboard: hung from the mitten's thumb tip; leave the clipboard off here if it covers an instrument). On the pilot's glare shield, left end. No collision.")
    a.add(bm_cyl(0.04, 0.015, 12), 'WalnutVeneer', mat=T(0, 0, 0.0075), sil='base')
    # Review 1 W2: a flat cream slab 2 mm proud of the puck's front (the old flat plate's ends sank into the curve and
    # cut the letters), GIBBY as one line of Ink 1 mm proud of it, round letters (res 2)
    a.add(bm_box(0.010, 0.036, 0.011), 'HullCream', mat=T(0.037, 0, 0.0075))
    text(a, 'GIBBY', 0.0075, 'Ink', T(0.042, 0, 0.0075) @ FACE['+X'], 0, 0.0, 0.001, max_w=0.032, res=2)
    for sy in (-1, 1):                                                       # legs and boots
        a.add(bm_cyl(0.0075, 0.022, 6), 'ShuttleOrange', mat=T(0, sy * 0.008, 0.026))
        a.add(bm_box(0.018, 0.012, 0.006), 'PanelSlate', mat=T(0.003, sy * 0.008, 0.018))
    a.add(bm_cyl(0.017, 0.026, 8, r2=0.015), 'ShuttleOrange', mat=T(0, 0, 0.049), sil='body')         # the torso
    a.add(bm_cyl(0.013, 0.005, 8, r2=0.009), 'CabinTeal', mat=T(0, 0, 0.0645))                        # the collar
    # left arm (+Y: the figure faces +X, so its left is +Y) down at the side, teal cuff
    a.add(bm_cyl(0.0055, 0.022, 6), 'ShuttleOrange', mat=T(0, 0.021, 0.051) @ R(-12, 0, 0))
    a.add(bm_cyl(0.006, 0.004, 6), 'CabinTeal', mat=T(0, 0.023, 0.039))
    a.add(bm_sphere(0.0055, 6, 4), 'HullCream', mat=T(0, 0.024, 0.034))
    # right arm (-Y), raised in a wave: the upper arm out and down, the forearm up and out (clear of the head's +-20 deg
    # wobble), a teal cuff, an open cream mitten. Coordinator after Review 1: a fist with one upright digit read as a
    # rude gesture, so the hand is a chunky mitten 2.3 wide x 2.5 tall x 0.9 thick (the wrist is 1.0) facing the pilot,
    # turned 30 deg toward the pilot's seat (the pilot sits at the figure's left: +Y; turned, it never shows a thin
    # upright edge from the side either) and its top leaning 14 deg outward,
    # with a short thumb angled out of its inner edge toward the midline (a right hand, palm forward)
    sh, el, wr = Vector((0, -0.017, 0.058)), Vector((0.007, -0.037, 0.050)), Vector((0.013, -0.050, 0.068))
    for p0, p1 in ((sh, el), (el, wr)):
        m, L = along(p0, p1)
        a.add(bm_cyl(0.005, L + 0.004, 6), 'ShuttleOrange', mat=m)
    m, L = along(wr, wr + (wr - el).normalized() * 0.004)
    a.add(bm_cyl(0.0058, 0.004, 6), 'CabinTeal', mat=m)
    PM = T(0.015, -0.055, 0.082) @ R(0, 0, 30) @ R(14, 0, 0) @ FACE['+X']    # drawing x = the figure's left, y = up
    a.add(bm_extrude(rrect(0.023, 0.025, 0.009, 2), -0.0045, 0.0045), 'HullCream', mat=PM, sil='thumb')  # the palm
    ta = math.radians(35)
    t0, t1 = PM @ Vector((0.009, -0.004, 0.0)), PM @ Vector((0.009 + 0.008 * math.cos(ta), -0.004 + 0.008 * math.sin(ta), 0.0))
    m, L = along(t0, t1)
    a.add(bm_cyl(0.0036, L, 6), 'HullCream', mat=m, sil='thumb')                                     # the thumb, out
    # the spring: a chrome coil, 2.5 turns
    coil = [Vector((0.006 * math.cos(2 * math.pi * 2.5 * k / 15), 0.006 * math.sin(2 * math.pi * 2.5 * k / 15),
                    0.066 + 0.006 * k / 15)) for k in range(16)]
    a.add(tube3d(coil, 0.0015, 3), 'ChromeTrim', smooth_angle=60)
    a.socket('Head', mat=T(0, 0, BB_SOCK))
    a.socket('Sign', mat=T(*t1))                         # the thumb's tip: the clipboard hangs here
    print(f'R2 MITTEN thumb tip {tuple(round(c * 100, 2) for c in t1)} cm, clearance to the head ball (r 3.2, its '
          f'centre 3 cm over the Head socket): {((t1 - Vector((0, 0, BB_SOCK + 0.030))).length - 0.032) * 100:.1f} cm')

    h = _r2('SM_Decor_Bobblehead_Head', "Dashboard Gibby bobblehead, head (reward loop R2 brief 3b): a big orange ball r 3.2 (16 x 12, smooth) whose front is cut flat and carries the round G badge as the face: a complete coin r 2.4, 2 mm proud (orange ring, cream disc, Ink G; no swoosh); a Cabin Teal pilot cap with a chrome badge and a short Ink peak. No eyes, teeth or ears until Gibby is final: the real head swaps in here with no other change. Pivot = the neck point (SM_Decor_Bobblehead_Body socket Head), +X toward the pilot, +Z up; the ball's centre is 3 cm above it. Wobble (Should): a damped spring about the pivot, +-20 deg, settling in 1.5 s; a nod every 8 s at rest. No collision.")
    # Review 1 W2: a round ball (16 round x 12 pole to pole, smooth), its front cut flat where its radius is 2.4 cm, the
    # badge a complete coin r 2.4 standing 2 mm proud of the cut (ring, cream disc, Ink G; no teal swoosh: the bar of
    # the G plus the swoosh read as an eye and a moustache)
    Rb, zc = 0.032, 0.030
    face_x = 0.0212
    a_rim = math.degrees(math.acos(face_x / Rb))         # 48.5 deg from the face pole
    prof = [(0.0, -Rb)]
    for k in range(1, 12):                               # 15 deg rings from the back pole toward the face
        t_ = 180.0 - 15.0 * k
        if t_ <= a_rim + 1.0:
            break
        prof.append((Rb * math.sin(math.radians(t_)), Rb * math.cos(math.radians(t_))))
    prof += [(Rb * math.sin(math.radians(a_rim)), face_x), (0.0, face_x)]
    h.add(lathe_wind(prof, 16), 'ShuttleOrange', mat=T(0, 0, zc) @ R(0, 90, 0), smooth_angle=50, sil='head')
    _coin(h, 0.024, T(face_x, 0, zc) @ FACE['+X'], n=16)
    # the cap: a teal crown over the top of the ball, a chrome badge, an Ink peak over the face
    # the crown starts 1.5 mm above the badge coin's top (z +2.4) and closes its underside onto the ball
    h.add(lathe_wind([(0.019, 0.0255), (0.027, 0.0255), (0.031, 0.032), (0.025, 0.041), (0.012, 0.046), (0.0, 0.047)],
                     12), 'CabinTeal', mat=T(0, 0, zc), smooth_angle=40, sil='cap')
    h.add(bm_box(0.022, 0.04, 0.003), 'Ink', mat=T(0.037, 0, zc + 0.026) @ R(0, 8, 0))               # the peak
    h.add(bm_disc(0.0055, 8), 'ChromeTrim', mat=T(0.0312, 0, zc + 0.031) @ R(0, 60, 0) @ T(0, 0, 0.0005))


# ---------------------------------------------------------------- 4. the Fit-Out Crew clipboard
def _fitout_sign():
    a = _r2('SM_FitOut_Sign', "Gibby's Fit-Out Crew clipboard (reward loop R2 brief 4, Should): a walnut board 12 x 16 with a chrome clip, a cream paper: FITTED BY / GIBBY'S / FIT-OUT CREW / (MOSTLY) (the last tilted, Ink), hung on an Ink string loop. Pivot = the top of the string loop (the hang point: a decor mesh's socket Sign), it hangs down -Z, +X = its front. On first touch it drops (cosmetic, local) and goes after 3 s. No collision.")
    for sy in (-1, 1):
        a.add(tube3d([Vector((0.0, 0.0, 0.0)), Vector((0.0, sy * 0.03, -0.035))], 0.0012, 3), 'Ink')
    BZ0, BZ1 = -0.035, -0.195
    F = T(0, 0, (BZ0 + BZ1) / 2) @ FACE['+X']
    a.add(bm_extrude(rect(-0.06, -0.08, 0.06, 0.08), -0.003, 0.003), 'WalnutVeneer', mat=F)
    a.add(bm_flat_polys([rect(-0.052, -0.074, 0.052, 0.062)], 0.0), 'HullCream', mat=F @ T(0, 0, 0.0035))
    a.add(bm_box(0.008, 0.05, 0.014), 'ChromeTrim', mat=T(0.004, 0, BZ0 - 0.006))
    text(a, 'FITTED BY', 0.012, 'Ink', F, 0, 0.040, 0.004, max_w=0.09, res=1)
    text(a, "GIBBY'S", 0.014, 'Ink', F, 0, 0.012, 0.004, max_w=0.09, res=1)
    text(a, 'FIT-OUT CREW', 0.014, 'Ink', F, 0, -0.012, 0.004, max_w=0.095, res=1)
    a.add(bm_text('(MOSTLY)', 0.010, 0.07, 1), 'PanelSlate', mat=F @ T(0.01, -0.045, 0.004) @ R(0, 0, 8))


def reward_r2_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'RewardR2'
    _lectern()
    _book()
    _tube()
    _capsule()
    _lever()
    _shutter()
    _lavalamp()
    _bobble()
    _fitout_sign()
    SECTION = keep


def _uer(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def reward_r2_post_build():
    tot = 0
    for nm, b in R2_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        tot += a.tris * (SH_N - 1 if nm == 'SM_GateShutter_Slat' else 3 if nm == 'SM_Decor_LavaBlob' else 1)
        print(f'R2 TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  bounds X {min(xs) * 100:.1f}..'
              f'{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)'
              f'  UCX {len(a.cols) + len(a.hulls)}')
        for sn, sm in a.sockets:
            if sn.startswith('Slat_') and sn not in ('Slat_00', 'Slat_07', 'Slat_10', 'Slat_19'):
                continue
            print(f'R2 SOCKET {nm}.{sn}: UE loc {_uer(sm.translation)}  +X (UE) {_uer(sm.col[0].to_3d() / 100)}'
                  f'  +Z (UE) {_uer(sm.col[2].to_3d() / 100)}')
    print(f'R2 TRIS total as placed (19 slats, 3 blobs): {tot} (brief: about 7,200)')


# ---------------------------------------------------------------- previews (render-hidden) and the review sheet
def reward_r2_previews():
    global R2_C
    R2_C = bpy.data.collections.new('PreviewRewardR2')
    scene.collection.children.link(R2_C)
    R2_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, R2_Y0, 0)
    R2['B'] = B
    # 1. the Gate 3 deck (the real deck mesh when the E2 kit is built), the board, the lectern, the lever, the shutter
    if 'SM_Field_GateDeck' in ASSETS:
        inst('SM_Field_GateDeck', B)
        if 'SM_Gate_DepartureBoard' in ASSETS:
            inst('SM_Gate_DepartureBoard', B @ sk('SM_Field_GateDeck', 'Board') @ R(0, 0, 90))
    else:
        pv_mesh('pv_r2_deck', [(bm_box(14.0, 18.0, 0.2), 'StationPanel', B @ T(-7.0, 0, -0.1))])
    LW = B @ T(-11.0, -3.6, 0)                               # by the board, the reader facing the terminal
    inst('SM_WishBook_Lectern', LW)
    inst('SM_WishBook_Tube', LW)
    inst('SM_WishBook_Book', LW @ sk('SM_WishBook_Lectern', 'Book'))
    cap_s = sk('SM_WishBook_Tube', 'CapsulePath_0')
    inst('SM_WishBook_Capsule', LW @ T(0, 0, 0.65) @ cap_s)              # mid-way through the glass section
    R2['lectern'] = LW
    # the passenger entrance: the shutter across the terminal-side gap (X -14, Y 0), the lever beside it
    SHW = B @ T(-13.9, 0, 0)
    inst('SM_GateShutter', SHW)
    for i in range(SH_N):
        nm = 'SM_GateShutter_SlatPatch' if i == SH_PATCH else 'SM_GateShutter_Slat'
        inst(nm, SHW @ sk('SM_GateShutter', f'Slat_{i:02d}'))
    inst('SM_GateShutter_Sign', SHW @ sk('SM_GateShutter', 'Sign'))
    R2['shutter'] = SHW
    LVW = B @ T(-12.6, 2.1, 0)                               # beside the entrance, +X (the puller) toward the deck
    inst('SM_GateLever_Post', LVW)
    inst('SM_GateLever_Handle', LVW @ sk('SM_GateLever_Post', 'Pivot') @ R(0, -35, 0))     # rest: leaning away
    R2['lever'] = LVW
    # the lever study: rest, mid, pulled (lit) on a slate card
    LS = B @ T(4.0, 0, 0)
    pv_mesh('pv_r2_card', [(bm_box(0.05, 3.0, 2.4), 'PanelSlate', LS @ T(-0.6, 0, 1.2)),
                           (bm_box(3.0, 3.0, 0.05), 'StationPanel', LS @ T(0.8, 0, -0.025))])
    for k, (y, pitch, lit) in enumerate(((-0.9, -35, False), (0.0, 0, False), (0.9, 35, True))):
        P = LS @ T(0, y, 0)
        inst('SM_GateLever_Post', P)
        inst('SM_GateLever_Handle', P @ sk('SM_GateLever_Post', 'Pivot') @ R(0, pitch, 0))
        if lit:
            inst_lamp('SM_GateLever_Lamp_On', P @ sk('SM_GateLever_Post', 'Lamp'))
    R2['levers'] = LS
    # 2. the lectern close study, the capsule and book on their own
    LC = B @ T(8.0, 0, 0)
    pv_mesh('pv_r2_card2', [(bm_box(3.0, 3.0, 0.05), 'StationPanel', LC @ T(0, 0, -0.025))])
    inst('SM_WishBook_Lectern', LC)
    inst('SM_WishBook_Tube', LC)
    inst('SM_WishBook_Book', LC @ sk('SM_WishBook_Lectern', 'Book'))
    R2['lc'] = LC
    # 3. the cabin decor: a cream wall with the lava lamp on its shelf, a slate dash with the bobblehead, the clipboard
    DC = B @ T(12.0, 0, 0)
    pv_mesh('pv_r2_wall', [(bm_box(0.05, 2.0, 1.6), 'HullCream', DC @ T(-0.025, 0, 1.0)),
                           (bm_box(0.5, 1.2, 0.04), 'PanelSlate', DC @ T(0.25, 0.9, 0.98)),
                           (bm_box(2.0, 3.0, 0.05), 'CabinTeal', DC @ T(0.6, 0, -0.025))])
    LL = DC @ T(0, -0.3, 1.25)
    inst('SM_Decor_LavaLamp', LL)
    for i, sc in enumerate((1.0, 0.9, 0.8)):
        inst('SM_Decor_LavaBlob', LL @ sk('SM_Decor_LavaLamp', f'Blob_{i}') @ Matrix.Diagonal((sc, sc, sc, 1)))
    o = inst('SM_FitOut_Sign', LL @ sk('SM_Decor_LavaLamp', 'Sign'))
    BB = DC @ T(0.30, 0.9, 1.0)
    # the windshield frame behind the dash (in the cockpit the bobblehead sits in front of the windshield, not the cream
    # rear wall: the cream mitten is judged against that)
    pv_mesh('pv_r2_screen', [(bm_box(0.01, 0.8, 0.5), 'PanelSlate', DC @ T(0.005, 0.8, 1.25))])
    inst('SM_Decor_Bobblehead_Body', BB)
    hd = inst('SM_Decor_Bobblehead_Head', BB @ sk('SM_Decor_Bobblehead_Body', 'Head') @ R(0, 6, 8))
    hd.visible_shadow = False      # preview only: Eevee's sun shadow is coarser than the 3 cm ball (blotches, not facets)
    R2['decor'] = DC
    R2['lamp'] = LL
    R2['bobble'] = BB
    for o_ in [o_ for o_ in PREVIEW.objects if o_.name not in start]:
        PREVIEW.objects.unlink(o_)
        R2_C.objects.link(o_)
    for o_ in R2_C.objects:                              # the blobs glow as on MI_Palette_Sign
        if o_.data and o_.data.name == 'SM_Decor_LavaBlob':
            o_.material_slots[0].link = 'OBJECT'
            o_.material_slots[0].material = MAT_SIGN


def reward_r2_renders():
    if os.environ.get('R2_NORENDER'):
        return
    R2_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(50), 0, math.radians(200)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end, cam_d.clip_start = 500.0, 0.02
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_r2{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    B = R2['B'].translation
    ts(B + Vector((-1.5, 3.0, 1.7)), B + Vector((-12.0, -1.5, 1.4)), 22)               # the deck from the hold's door
    l_ = R2['lectern']
    eye = l_ @ Vector((1.0, 0.25, 1.62))
    ts(eye, l_ @ Vector((-0.2, 0.0, 1.15)), 30)                                         # the lectern at arm's length
    ts(l_ @ Vector((0.9, 1.1, 1.8)), l_ @ Vector((-0.5, 0.40, 1.75)), 40)               # the glass section, the capsule
    lc = R2['lc'].translation
    ts(lc + Vector((2.6, -1.8, 2.4)), lc + Vector((-0.6, 0.2, 2.2)), 26)                # the whole tube
    s = R2['shutter'].translation
    ts(s + Vector((5.5, 1.5, 1.6)), s + Vector((0, 0.6, 1.3)), 30)                      # the shutter and the lever
    lv = R2['levers'].translation
    ts(lv + Vector((2.6, 0.0, 1.5)), lv + Vector((0, 0, 1.2)), 35)                      # the lever: rest, mid, pulled
    ll = R2['lamp'].translation
    ts(ll + Vector((0.75, 0.15, 0.12)), ll + Vector((0.07, 0, 0.17)), 40)               # the lava lamp, the clipboard
    bb = R2['bobble'].translation
    ts(bb + Vector((0.45, -0.12, 0.10)), bb + Vector((0, 0, 0.075)), 45)                # the bobblehead at 60 cm
    ts(bb + Vector((0.45, -0.05, 0.07)), bb + Vector((0, 0, 0.056)), 80)                # its face and plate, close
    ts(bb + Vector((0.60, 0.0, 0.07)), bb + Vector((0, 0, 0.06)), 45)                   # the wave: from the front
    ts(bb + Vector((0.0, 0.60, 0.07)), bb + Vector((0, 0, 0.06)), 45)                   # from its left
    ts(bb + Vector((0.0, -0.60, 0.07)), bb + Vector((0, 0, 0.06)), 45)                  # from its right
    ts(bb + Vector((0.50, 0.28, 0.20)), bb + Vector((0, 0, 0.06)), 45)                  # from the pilot's seat, 60 cm
    lc_ = R2['lc']
    ts(lc_ @ Vector((-2.2, 0.9, 1.75)), lc_ @ Vector((-0.45, 0.0, 1.55)), 35)          # the placard from behind
    ts(s + Vector((4.0, -0.6, 1.3)), s + Vector((0, -0.3, 1.0)), 40)                    # the patched slat at 4 m
    contact_sheet(tiles, 4, '60_RewardR2.png', '60_RewardR2_Gray.png')
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    R2_C.hide_render = True
