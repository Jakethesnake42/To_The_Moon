# ================================================================ Reward loop R3: the first three ship upgrades (look)
# SM_TieDown_QuickRatchet (on every tie-down point), SM_Fuel_LongReachCollar (on the fuel port), SM_Cabin_Seat_Padded
# (an overlay on every passenger seat). Previews on the meshes they attach to, clearance checks, the review sheet.
# Brief: Docs/Art/RewardLoop_Brief.md R3.0-R3.8. Spec: Docs/RewardLoop_Plan.md "R3 build spec".
# exec'd by build_first_playable.py after build_reward_r2.py. Rebuild:
#   blender -b --factory-startup --python build_first_playable.py -- <out> --only RewardR3
#   (R3_NORENDER=1 skips the sheet 61_RewardR3). Import: import_to_unreal.py --set RewardR3 (not added yet).
# The brief is in cm; this script is in metres (Blender), UE = (x, -y, z) x 100.
# Names here are r3_-prefixed: build_reward_r2.py shares this namespace.
R3 = {}
R3_C = None
R3_Y0 = 1060.0           # preview studio (Blender Y, m): near the origin (float32), 60 m from R2's
R3_BUDGET = {'SM_TieDown_QuickRatchet': 220, 'SM_Fuel_ShipPort_RingLamp': 300, 'SM_Fuel_LongReachCollar': 832, 'SM_Cabin_Seat_Padded': 360,
             'SM_Cabin_Seat_Tufted': 900}
# tie-down (pivot = the floor D-ring position, +X along the rail): the rail is 8 wide x 3 tall (top z 0.03), the Hi-Vis
# D-ring a torus R 6 / r 1.6 in the XZ plane round (0, 0, 8.5), on a slate block 5 x 10 x 3
QR_X0, QR_X1 = 0.11, 0.21                        # the body on the rail (beside the ring, never over it)
QR_Z0, QR_TOP = 0.03, 0.07                       # sits on the rail top; at most 7 cm high (the brief's cap)
QR_RING_C, QR_RING_R, QR_RING_T = Vector((0.0, 0.0, 0.085)), 0.06, 0.016
# fuel port (pivot = the hull surface, +X out): the boss front is at x 0.09, the Ink mouth r 0.09 to x 0.13, the ring
# lamp a torus R 0.17 / r 0.02 at x 0.095 (inner edge r 0.15)
LR_X0, LR_X1 = 0.09, 0.12                        # the flange: from the boss face, 3 cm proud
LR_RI, LR_RO = 0.096, 0.135
LR_TIP = Vector((0.55, 0.0, 0.08))               # AFuelPumpStation::NozzleSpoutTipLocal (55, 0, 8) cm, in Blender
LR_CONE = (0.25, 35.0)                           # the seat cone: 25 cm, 35 deg
# seat: BACK (build_first_playable.py) = the back's rear-bottom edge frame, tilted 12 deg; its box is x 0-0.12,
# y +-0.27, z 0-0.74 with a 5 cm bevel; the antimacassar covers its front from z 0.545; the pan's top is z 0.5125
PS_PAN_TOP = 0.5125
PS_BEV = 0.05


def _r3(name, note, nocol=True):
    a = Tool(name, note, nocol=nocol)
    a.section = 'RewardR3'
    if os.environ.get('R3_PARTS'):                   # debug: the tris of every part as it is added
        add0 = a.add

        def add_(part, sw, *ar, **kw):
            print(f'R3 PART {name} {sw}: {sum(len(f.verts) - 2 for f in part.faces)}')
            return add0(part, sw, *ar, **kw)
        a.add = add_
    return a


def reward_r3_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'RewardR3'
    r3_ratchet()
    r3_ringlamp()
    r3_collar()
    r3_padded()                                  # and SM_Cabin_Seat_Tufted
    SECTION = keep


# ---------------------------------------------------------------- R3.1 Quick-Ratchet head
def r3_ratchet():
    a = _r3('SM_TieDown_QuickRatchet', "Quick-Ratchet head (reward loop R3.1, UPG_QuickRatchet; Review R3-1 R1): a chrome ratchet block 10 L x 6 W x 2.5 H on the tie-down rail at X +11 to +21 (beside the Hi-Vis D-ring, never over it), its X ends chamfered; on its top a Shuttle Orange plate 8 x 4, 2 mm proud, with a cream G badge r 1.2 (the read from standing: a row of orange dots along the rail beside the yellow rings); at its +X end the gear housing, two chrome cheeks (X +19 to +22.5) with a 12-tooth gear wheel r 2.4 showing between them (6.6 cm over the floor at most); a chrome lever along the block's -Y side lying back toward the ring, with a Hi-Vis grip 4 long (1.5x) beside the ring (1 cm clear of its tube); the side tag on the +Y face, an orange tab 4 x 2.4 with the G badge and Q-R (Blender +Y = UE -Y: gameplay-coder yaws the mesh 180 deg where that face would point at the wall). Pivot = the floor D-ring position (the ATieDownPoint's origin, as SM_Zone_TieDown_Popped), +X along the rail, +Z up. Hide it while the point is popped; it shows over SM_Zone_TieDown_Bolted (the splice plate and its bolts stay inside the block). No collision.")
    zt = QR_Z0 + 0.025                                                    # the block's top (5.5 cm)
    side = [(QR_X0, QR_Z0), (QR_X1, QR_Z0), (QR_X1, zt - 0.006), (QR_X1 - 0.006, zt), (QR_X0 + 0.006, zt), (QR_X0, zt - 0.006)]
    a.add(bm_extrude(side, -0.03, 0.03), 'ChromeTrim', mat=FACE['-Y'], sil='qr')     # z -> -Y: Y -0.03..0.03
    # the orange top plate and its cream G badge (a cream disc and an Ink G: the plate is the badge's orange ring)
    TP = T(0.153, 0, zt)
    a.add(bm_extrude(rect(-0.040, -0.020, 0.040, 0.020), 0.0, 0.002, back=False), 'ShuttleOrange', mat=TP, sil='plate')
    a.add(bm_disc(0.012, 10), 'HullCream', mat=TP @ T(-0.018, 0, 0.0023))
    text(a, 'G', 0.011, 'Ink', TP @ R(0, 0, 180), 0.018, 0.0015, 0.0026, res=1)    # upright to a reader on the +Y side
    # the gear housing at the +X end: two cheeks standing on the rail, the gear's tooth band between them
    gx, gz, gr = 0.207, 0.042, 0.024
    ch = [(0.190, QR_Z0), (0.225, QR_Z0), (0.225, 0.058), (0.214, 0.066), (0.196, 0.066), (0.190, 0.060)]
    a.add(bm_extrude([(-x, z) for x, z in ch], 0.020, 0.030, back=False), 'ChromeTrim', mat=FACE['+Y'], sil='qr')
    a.add(bm_extrude(ch, 0.020, 0.030, back=False), 'ChromeTrim', mat=FACE['-Y'], sil='qr')
    b = bmesh.new()
    ring = []
    for k in range(9):
        ang = math.radians(-20 + 220 * k / 8)
        r_ = gr if k % 2 == 0 else gr - 0.0045
        ring.append([b.verts.new((gx + r_ * math.cos(ang), y_, gz + r_ * math.sin(ang))) for y_ in (-0.009, 0.009)])
    for A, B_ in zip(ring, ring[1:]):
        b.faces.new((A[0], B_[0], B_[1], A[1]))
    b.normal_update()
    for f in b.faces:                                                     # face away from the gear's axis
        c_ = f.calc_center_median()
        if f.normal.dot(Vector((c_.x - gx, 0, c_.z - gz))) < 0:
            f.normal_flip()
    a.add(b, 'ChromeTrim')
    # the lever along the block's -Y side, from the gear's axis back toward the ring; the Hi-Vis grip on its end
    ly = -0.039
    pv = Vector((gx, ly, gz))
    tip = Vector((0.085, ly, QR_Z0 + 0.016))
    m, L = along(pv, tip)
    a.add(bm_cyl(0.008, L, 5), 'ChromeTrim', mat=m)
    gdir = (pv - tip).normalized()
    m, L = along(tip, tip + gdir * 0.040)
    a.add(bm_cyl(0.0135, L, 6), 'HiVisYellow', mat=m, sil='grip')
    # the side tag on the block's +Y face: an orange tab 4 x 2.4, the G badge and Q-R (FACE['+Y']: x = the reader's right)
    TF = T(0.150, 0.0302, QR_Z0 + 0.0125) @ FACE['+Y']
    a.add(bm_extrude(rect(-0.020, -0.012, 0.020, 0.012), 0.0, 0.0012, back=False), 'ShuttleOrange', mat=TF)
    badge_lite(a, 0.009, TF @ T(-0.0095, 0, 0.0012), n=8)
    text(a, 'Q-R', 0.009, 'HullCream', TF, 0.0095, 0.0, 0.0018, max_w=0.018, res=1)


# ---------------------------------------------------------------- the port's switchable ring lamp (R3.0 call 6, R3.6)
def r3_ringlamp():
    a = _r3('SM_Fuel_ShipPort_RingLamp', "The fuel port's ring lamp, split out of SM_Fuel_ShipPort (reward loop R3) so the code's lamp states show on the ring itself: the torus R 17 / r 2 round the mouth at x 9.5 (24 x 6), on the GoGreen_Lamp cell (MI_Palette_Lamp by default). AFuelPortSocket::RingLamp sets its slot 0 to MI_RefuelLamp_Off / _Green / _Red (surge warning, 2 Hz). It covers the base mesh's dark lens (r 1.7) exactly. Pivot and axes = SM_Fuel_ShipPort (the hull surface, +X out); zero offset. No collision.")
    a.add(bm_torus(0.17, 0.02, 24, 6), 'GoGreen_Lamp', (0.095, 0, 0), (0, 90, 0))


# ---------------------------------------------------------------- R3.2 Long-Reach collar
def r3_collar():
    a = _r3('SM_Fuel_LongReachCollar', "Long-Reach collar (reward loop R3.2, UPG_LongHose): a chrome flange ring round the port's mouth, inner r 9.6 (clear of the Ink mouth r 9), outer r 13.5 (inside the ring lamp's tube, inner edge r 15), from the boss face (x 9) 3 cm proud to x 12, 20 segments; a Shuttle Orange band 2.0 wide (r 11.1-13.1) on the flange's FRONT face, where it reads from the pump inside the green ring lamp (the outer face is hidden behind the lamp's tube), with LONG-REACH twice round it (cream, at 12 and 6 o'clock, both upright to a reader at the port) and the G badge r 0.85 on the band at 3 and 9 o'clock between the words; two chrome spring clamps at 3 and 9 o'clock inside the band (a coil r 0.8 x 3 lying round the flange's inner edge, a jaw 2.5 long reaching 5 mm in past the flange's edge (r 9.1) toward the mouth's rim, every vertex outside the 25 cm / 35 deg seat cone); a tiny orange plate on the boss at 6 o'clock below the collar and the ring lamp, CERTIFIED / PLEASE RETURN THE HOSE (a close-up gag). Pivot and axes = SM_Fuel_ShipPort (the hull surface, +X out); add at zero offset. The depot nozzle still seats at DepotSeatPoint. No collision.")
    AX = R(0, 90, 0)                                                      # lathe Z -> +X (out of the hull)
    a.add(lathe_wind([(LR_RO, LR_X0), (LR_RO, LR_X1), (LR_RI, LR_X1), (LR_RI, LR_X0)], 20), 'ChromeTrim', mat=AX,
          smooth_angle=50, sil='collar')
    ri, ro, xb = 0.111, 0.131, LR_X1 + 0.0008             # Review R3-1 N1: 2.0 wide (was 1.4, r 11.25-12.65)
    b = bmesh.new()
    vi = [b.verts.new((xb, ri * math.cos(2 * math.pi * k / 20), ri * math.sin(2 * math.pi * k / 20))) for k in range(20)]
    vo = [b.verts.new((xb, ro * math.cos(2 * math.pi * k / 20), ro * math.sin(2 * math.pi * k / 20))) for k in range(20)]
    for k in range(20):
        b.faces.new((vi[k], vo[k], vo[(k + 1) % 20], vi[(k + 1) % 20]))
    b.normal_update()
    for f in b.faces:
        if f.normal.x < 0:
            f.normal_flip()
    a.add(b, 'ShuttleOrange')
    rc, xt_ = (ri + ro) / 2, xb + 0.0008
    for top in (True, False):                                             # LONG-REACH at 12 and 6, upright to the reader
        b = bm_text('LONG-REACH', 0.009, None, 1)
        for v in b.verts:
            u, w = v.co.x, v.co.y
            ph = math.radians(90) - u / rc if top else math.radians(270) + u / rc
            rr = rc + w if top else rc - w
            v.co = Vector((xt_, rr * math.cos(ph), rr * math.sin(ph)))
        b.normal_update()
        for f in b.faces:
            if f.normal.x < 0:
                f.normal_flip()
        a.add(b, 'HullCream', mat=Matrix.Identity(4))
    for sgn in (1, -1):                                                   # the G badges on the band at 3 and 9
        badge_lite(a, 0.0085, T(xb + 0.0002, sgn * rc, 0) @ FACE['+X'], n=8)
    # the spring clamps at 3 and 9 o'clock, inside the band: a coil lying round the flange's inner edge (its axis
    # along the circumference) and a jaw from the coil's top down over the flange's edge onto the mouth's rim
    R3['jaw_tips'] = []
    cone_t = math.tan(math.radians(LR_CONE[1]))
    for sgn in (1, -1):
        e = Vector((0, sgn, 0))
        c0 = Vector((LR_X1 + 0.008, 0, 0)) + e * 0.104
        coil = []
        for k in range(11):
            t_ = k / 10
            ang = 2 * math.pi * 2.0 * t_
            coil.append(c0 + Vector((0, 0, -0.015 + 0.030 * t_)) + (e * math.cos(ang) + Vector((1, 0, 0)) * math.sin(ang)) * 0.0075)
        a.add(tube3d(coil, 0.0015, 3), 'ChromeTrim', smooth_angle=60)
        j0 = Vector((LR_X1 + 0.0155, 0, 0)) + e * 0.106                   # over the coil's top
        j1 = Vector((LR_X1 + 0.0055, 0, 0)) + e * 0.091                   # the lip: 5 mm in past the flange's edge (no more)
        d = (j1 - j0).normalized()
        zx = Vector((0, 0, 1))
        yx = d.cross(zx)
        m = Matrix.Identity(4)
        for i_, col in enumerate((zx, yx, d)):                            # local X = the circumference, Z = along the jaw
            for j_ in range(3):
                m[j_][i_] = col[j_]
        m.translation = (j0 + j1) / 2
        a.add(bm_box(0.012, 0.003, (j1 - j0).length), 'ChromeTrim', mat=m)
        R3['jaw_tips'].append((j1.x, abs(j1.y), j1.x * cone_t))
    # the gag plate on the boss's front at 6 o'clock, below the collar and the ring lamp (r 19.3-21.1: between the
    # lamp's tube, outer r 19, and the boss's edge bevel) (FACE['+X']: drawing x = +Y, y = +Z, z = +X)
    PF = T(LR_X0, 0, -0.202) @ FACE['+X']
    a.add(bm_extrude(rect(-0.030, -0.0095, 0.030, 0.0095), 0.0, 0.0012, back=False), 'ShuttleOrange', mat=PF)
    text(a, 'CERTIFIED', 0.005, 'HullCream', PF, 0, 0.0042, 0.0018, max_w=0.054, res=1)
    text(a, 'PLEASE RETURN THE HOSE', 0.0038, 'HullCream', PF, 0, -0.0042, 0.0018, max_w=0.056, res=1)


# ---------------------------------------------------------------- R3.3 padded seat overlay
def _tuft_pad(w, h, t, nx, ny, depth=0.008, rim=0.006):
    """A diamond-tufted pad, w (x) by h (y), t thick, standing on z 0, open underneath. The top is a lattice of
    (2 nx + 1) x (2 ny + 1) points: the cell centres and the inner cell corners are the buttons (pushed in by depth),
    the edge midpoints stay high, the rim drops by rim; each small cell splits along the diagonal joining its two
    buttons, so the creases run button to button (flat facets between, low poly). Returns (bmesh, button points)."""
    b = bmesh.new()
    NX, NY = 2 * nx, 2 * ny
    grid, buttons = {}, []
    for i in range(NX + 1):
        for j in range(NY + 1):
            x, y = -w / 2 + w * i / NX, -h / 2 + h * j / NY
            border = i in (0, NX) or j in (0, NY)
            btn = not border and i % 2 == j % 2
            z = t - (depth if btn else rim if border else 0.0)
            grid[i, j] = b.verts.new((x, y, z))
            if btn:
                buttons.append(Vector((x, y, z)))
    for i in range(NX):
        for j in range(NY):
            a_, b_, c_, d_ = grid[i, j], grid[i + 1, j], grid[i + 1, j + 1], grid[i, j + 1]
            if i % 2 == j % 2:                                    # (i, j) and (i+1, j+1) share parity: that diagonal
                b.faces.new((a_, b_, c_)); b.faces.new((a_, c_, d_))
            else:
                b.faces.new((a_, b_, d_)); b.faces.new((b_, c_, d_))
    ring = [grid[i, 0] for i in range(NX)] + [grid[NX, j] for j in range(NY)] + \
           [grid[i, NY] for i in range(NX, 0, -1)] + [grid[0, j] for j in range(NY, 0, -1)]
    low = [b.verts.new((v.co.x, v.co.y, 0.0)) for v in ring]
    for k in range(len(ring)):
        k2 = (k + 1) % len(ring)
        b.faces.new((ring[k], low[k], low[k2], ring[k2]))
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    for f in b.faces:                                             # the top faces up (the mesh is open, so check)
        if abs(f.normal.z) > 0.5 and f.normal.z < 0:
            f.normal_flip()
    return b, buttons


def r3_padded():
    r3_seat_overlay('SM_Cabin_Seat_Padded', "Deluxe Padded Seats overlay (reward loop R3.3, UPG_PaddedSeats; the Must): plump Cabin Teal pads on SM_Cabin_Seat. A pan pad 42 D x 44 W x 2.4 (rounded, chamfered top) on the pan, 2 cm in from the pan's sides so the open belt's tongues hang clear; a back pad 46 W x 41.5 H x 2.5 on the back's front face from 12 above its bottom edge up to the cream antimacassar (which stays), with Shuttle Orange piping 1.2 thick round its edge; two shoulder rolls r 3 x 13 on the back's top, 6 cm clear of the belt lamp's dome each side; behind, a chrome trim along the back's rear outline (sides and top, on the rounded edge) and a Shuttle Orange piping line 1.2 thick inside it on the rear face (the we-bought-that read from the aisle). The label plate, the G badge, the call lamp's root, the belt lamp and SitPoint are untouched. Pivot = SM_Cabin_Seat's (floor centre, the passenger faces +X); add at zero offset beside the belt sibling. Cargo runs too. No collision.", False)
    r3_seat_overlay('SM_Cabin_Seat_Tufted', "Deluxe Padded Seats overlay, tufted (reward loop R3.3, the Should; the code picks it over SM_Cabin_Seat_Padded when it exists): as _Padded, but the pan pad (42 D x 44 W x 2.4) is diamond tufted on a 4 x 3 grid and the back pad (46 W x 41.5 H x 2.5) on a 4 x 4 grid: every button pushed in 0.8 cm (flat facets between the buttons, creases button to button) with a chrome stud r 0.7 on each; the rims drop 0.6. The piping, shoulder rolls, rear chrome trim and rear piping are _Padded's. Pivot = SM_Cabin_Seat's; add at zero offset. No collision.", True)


def r3_seat_overlay(name, note, tufted):
    a = _r3(name, note)
    z0, z1 = 0.12, 0.535
    BF = BACK @ T(0.12, 0, (z0 + z1) / 2) @ FACE['+X']
    PF = T(0.045, 0, PS_PAN_TOP)
    if tufted:
        for frame, w_, h_, t_, nx, ny, sil in ((PF, 0.42, 0.44, 0.024, 3, 4, 'pan'), (BF, 0.46, z1 - z0, 0.025, 4, 4, 'back')):
            b, btn = _tuft_pad(w_, h_, t_, nx, ny)
            a.add(b, 'CabinTeal', mat=frame, smooth_angle=1, sil=sil)
            for p in btn:
                a.add(bm_disc(0.007, 6), 'ChromeTrim', mat=frame @ T(p.x, p.y, p.z + 0.0012))
        pip = [BF @ Vector((x * 1.004, y * 1.004, 0.013)) for x, y in rrect(0.46, z1 - z0, 0.012, 1)]
    else:
        # the pan pad: its rear edge 5 mm clear of the back's front face at the pad's height
        a.add(bm_extrude(rrect(0.42, 0.44, 0.05, 2), 0.0, 0.024, cham=0.008, back=False), 'CabinTeal', mat=PF,
              smooth_angle=50, sil='pan')
        # the back pad (BACK frame +X = the back's front normal; FACE['+X']: drawing x = +Y, y = up the back)
        a.add(bm_extrude(rrect(0.46, z1 - z0, 0.05, 2), 0.0, 0.025, cham=0.009, back=False), 'CabinTeal', mat=BF,
              smooth_angle=50, sil='back')
        pip = [BF @ Vector((x * 1.004, y * 1.004, 0.014)) for x, y in rrect(0.46, z1 - z0, 0.05, 1)]
    a.add(tube3d(pip + [pip[0]], 0.006, 3), 'ShuttleOrange', smooth_angle=60)          # Review R3-1 N4: 1.2 wide
    # the shoulder rolls on the back's top, either side of the belt lamp (dome r 5 + chrome ring 0.7: 6 cm clear)
    for sy in (-1, 1):
        y0_ = LAMP_R + 0.007 + 0.060
        a.add(bm_cyl(0.03, 0.13, 6), 'CabinTeal', mat=BACK @ T(0.06, sy * (y0_ + 0.065), 0.765) @ R(90, 0, 0),
              smooth_angle=70, sil='rolls')
    # the rear: chrome trim on the 45 deg line of the back's rounded rear edge (sides and top), orange piping inside it
    xt = PS_BEV - (PS_BEV + 0.004) * math.sqrt(0.5)       # depth of the bevel's 45 deg line, 4 mm out along its normal
    yc, zc = 0.27 - PS_BEV, 0.74 - PS_BEV                  # the corner's centre line (y 0.22, z 0.69)
    ro = (PS_BEV + 0.004) * math.sqrt(0.5)                 # the path's radius round that centre, in the rear plane

    def u_path(x, y_half, z_top, r_c, z_bot, n=3):
        """A U along the back's sides and top in the BACK frame at depth x: up the -Y side, round, across, round,
        down the +Y side (corners of radius r_c round (y_half - r_c, z_top - r_c))."""
        P = [Vector((x, -y_half, z_bot))]
        for k in range(n + 1):
            g = math.radians(180 - 90 * k / n)
            P.append(Vector((x, -(y_half - r_c) + r_c * math.cos(g), (z_top - r_c) + r_c * math.sin(g))))
        for k in range(n + 1):
            g = math.radians(90 - 90 * k / n)
            P.append(Vector((x, (y_half - r_c) + r_c * math.cos(g), (z_top - r_c) + r_c * math.sin(g))))
        P.append(Vector((x, y_half, z_bot)))
        return [BACK @ p for p in P]

    a.add(tube3d(u_path(xt, yc + ro, zc + ro, ro, 0.10), 0.006, 3), 'ChromeTrim', smooth_angle=50, sil='trim')
    a.add(tube3d(u_path(-0.001, 0.212, 0.680, 0.03, 0.10), 0.006, 3), 'ShuttleOrange', smooth_angle=60)   # N4: 1.2 wide
    R3['trim_x'] = xt


def _r3_uer(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def reward_r3_post_build():
    for nm, b in R3_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'R3 TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  bounds X {min(xs) * 100:.1f}..'
              f'{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)'
              f'  UCX {len(a.cols) + len(a.hulls)}')
    # ratchet: its height, and the grip's clearance to the D-ring's tube
    qa = ASSETS['SM_TieDown_QuickRatchet'].obj.data.vertices
    print(f'R3 CHECK ratchet top {max(v.co.z for v in qa) * 100:.1f} cm (cap 7.0); lowest X {min(v.co.x for v in qa) * 100:.1f} cm')
    worst = 9.0
    for v in qa:
        p = v.co
        d_c = math.hypot(math.hypot(p.x - QR_RING_C.x, p.z - QR_RING_C.z) - QR_RING_R, p.y)   # to the ring's centre line
        worst = min(worst, d_c - QR_RING_T)
    print(f'R3 CHECK ratchet vertices to the D-ring tube surface: {worst * 100:.2f} cm (> 0: clear)')
    bv = [v.co for v in ASSETS['SM_Zone_TieDown_Bolted'].obj.data.vertices]
    poke = [p for p in bv if QR_X0 <= p.x <= QR_X1 and abs(p.y) <= 0.03 and p.z > QR_Z0 + 0.025]
    print(f'R3 CHECK bolted splice inside the ratchet footprint above its block top: {len(poke)} vertices '
          f'(0: no bolt pokes through; the bolt at X +16 tops out at {max((p.z for p in bv if abs(p.x - 0.16) < 0.03), default=0) * 100:.1f} cm, the block top is {(QR_Z0 + 0.025) * 100:.1f})')
    # collar: the jaws against the seat cone, and the seated nozzle against the collar (sampled on its triangles)
    cone_t = math.tan(math.radians(LR_CONE[1]))
    cv = [v.co for v in ASSETS['SM_Fuel_LongReachCollar'].obj.data.vertices if 0.0 < v.co.x < LR_CONE[0]]
    worst = min(cv, key=lambda p: math.hypot(p.y, p.z) - p.x * cone_t)
    print(f'R3 CHECK collar vs the seat cone (25 cm, 35 deg): every vertex outside by >= '
          f'{(math.hypot(worst.y, worst.z) - worst.x * cone_t) * 100:.2f} cm (worst at x {worst.x * 100:.1f}, '
          f'r {math.hypot(worst.y, worst.z) * 100:.2f})')
    for x_, r_, rc in R3['jaw_tips']:
        print(f'R3 CHECK collar jaw lip at x {x_ * 100:.1f} cm, r {r_ * 100:.2f} cm; the 35 deg cone there r {rc * 100:.2f} cm '
              f'({"outside" if r_ > rc else "INSIDE"})')
    NZ = R(0, 0, 180) @ T(*(-LR_TIP))                    # the seated depot nozzle in the port's frame
    nm_ = ASSETS['SM_Fuel_Nozzle'].obj.data
    worst_r, worst_x = 9.0, 0.0
    for poly in nm_.polygons:
        vv = [NZ @ nm_.vertices[i].co for i in poly.vertices]
        for i in range(1, len(vv) - 1):
            A, B, C = vv[0], vv[i], vv[i + 1]
            for s_ in range(7):
                for t_ in range(7 - s_):
                    p = A + (B - A) * (s_ / 6) + (C - A) * (t_ / 6)
                    if LR_X0 - 0.005 <= p.x <= LR_X1 + 0.02:
                        rr = math.hypot(p.y, p.z)
                        if LR_RI - rr < worst_r:
                            worst_r, worst_x = LR_RI - rr, p.x
    print(f'R3 CHECK seated depot nozzle vs the collar: its widest point in x {(LR_X0 - 0.005) * 100:.1f}-{(LR_X1 + 0.02) * 100:.1f} cm '
          f'is {(LR_RI - worst_r) * 100:.1f} cm off the axis (x {worst_x * 100:.1f}); the flange starts at r {LR_RI * 100:.1f}, '
          f'the jaw lips at r 9.1: clear by {(0.091 - (LR_RI - worst_r)) * 100:.1f} cm')
    # seat: the pads against the belt siblings, the belt lamp and SitPoint
    for ov in ('SM_Cabin_Seat_Padded', 'SM_Cabin_Seat_Tufted'):
        pv_ = [v.co for v in ASSETS[ov].obj.data.vertices]
        for sib in ('SM_Cabin_Seat_BeltOpen', 'SM_Cabin_Seat_BeltBuckled'):
            sv = [v.co for v in ASSETS[sib].obj.data.vertices]
            d = min((p - q).length for p in pv_ for q in sv)
            print(f'R3 CHECK {ov[14:]} vs {sib}: nearest vertices {d * 100:.1f} cm apart')
        lamp_c = (LAMP @ Vector((0, 0, LAMP_LIFT + 0.012))).to_3d()
        d = min(math.hypot(p.y - lamp_c.y, p.x - lamp_c.x) for p in pv_ if p.z > lamp_c.z - 0.03)
        print(f'R3 CHECK {ov[14:]} vs the belt lamp: nearest pad vertex near the dome height is {d * 100:.1f} cm off its axis '
              f'(dome r {LAMP_R * 100:.0f}, chrome ring r {(LAMP_R + 0.007) * 100:.1f})')
        sp_ = dict(ASSETS['SM_Cabin_Seat'].sockets)['SitPoint'].translation
        print(f'R3 CHECK SitPoint at z {sp_.z * 100:.1f} cm; the pan pad top {(PS_PAN_TOP + 0.024) * 100:.1f} cm (the seated body sinks '
              f'{(PS_PAN_TOP + 0.024 - sp_.z) * 100:.1f} cm into it, hidden; nothing moves)')
        call_ = [v.co for v in ASSETS['SM_Cabin_Seat_CallLampOff'].obj.data.vertices]
        d = min((p - q).length for p in pv_ for q in call_)
        print(f'R3 CHECK {ov[14:]} vs the call lamp (root and stalk): nearest vertices {d * 100:.1f} cm apart')


# ---------------------------------------------------------------- previews (render-hidden) and the review sheet
def reward_r3_previews():
    global R3_C
    R3_C = bpy.data.collections.new('PreviewRewardR3')
    scene.collection.children.link(R3_C)
    R3_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, R3_Y0, 0)
    R3['B'] = B
    # 1. the hold: one segment, a ratchet at every D-ring (both rails), one point popped (no ratchet), one bolted
    HS = 'SM_Ship_HoldSegment' if 'SM_Ship_HoldSegment' in ASSETS else 'SM_Hold_Segment'
    inst(HS, B)
    for y in (-0.8, 0.8):
        for x in (0.5, 1.5, 2.5, 3.5):
            P = B @ T(x, y, 0) @ (R(0, 0, 180) if y > 0 else Matrix.Identity(4))   # the code's yaw: side tags face the aisle
            if (x, y) == (2.5, -0.8):
                inst('SM_Zone_TieDown_Popped', P)
                continue
            if (x, y) == (1.5, -0.8):
                inst('SM_Zone_TieDown_Bolted', P)
            inst('SM_TieDown_QuickRatchet', P)
    inst('SM_Crate_Standard', B @ T(2.6, 0.25, 0) @ R(0, 0, 8))
    R3['hold'] = B
    # the plain hold beside it for the with / without pair
    B2 = B @ T(0, 6.0, 0)
    inst(HS, B2)
    inst('SM_Crate_Standard', B2 @ T(2.6, 0.25, 0) @ R(0, 0, 8))
    R3['hold0'] = B2
    # 2. the fuel port on a slate hull wall, the depot nozzle seated, with and without the collar
    for k, coll in enumerate((True, False)):
        P = B @ T(10.0, 2.0 * k, 1.0)
        pv_mesh(f'pv_r3_hull{k}', [(bm_box(0.05, 1.6, 1.6), 'PanelSlate', P @ T(-0.025, 0, 0)),
                                   (bm_box(2.5, 1.6, 0.05), 'StationPanel', P @ T(1.25, 0, -1.0))])
        inst('SM_Fuel_ShipPort', P)
        inst_lamp('SM_Fuel_ShipPort_RingLamp', P)
        if coll:
            inst('SM_Fuel_LongReachCollar', P)
        inst('SM_Fuel_Nozzle', P @ R(0, 0, 180) @ T(*(-LR_TIP)))
        R3[f'port{k}'] = P
    R3['port_open'] = B @ T(10.0, 4.0, 1.0)                # the collar alone on a port (no nozzle) for the clamp read
    pv_mesh('pv_r3_hull2', [(bm_box(0.05, 1.6, 1.6), 'PanelSlate', R3['port_open'] @ T(-0.025, 0, 0))])
    inst('SM_Fuel_ShipPort', R3['port_open'])
    inst_lamp('SM_Fuel_ShipPort_RingLamp', R3['port_open'])
    inst('SM_Fuel_LongReachCollar', R3['port_open'])
    # the ring lamp's states side by side, collar on: off (no lamp mesh: the base's dark lens), green, red (warning)
    PS = B @ T(10.0, 8.0, 1.0)
    pv_mesh('pv_r3_hull3', [(bm_box(0.05, 2.6, 0.9), 'PanelSlate', PS @ T(-0.025, 0.7, 0))])
    for k, st in enumerate(('off', 'green', 'red')):
        P = PS @ T(0, 0.7 * k, 0)
        inst('SM_Fuel_ShipPort', P)
        inst('SM_Fuel_LongReachCollar', P)
        if st == 'green':
            inst_lamp('SM_Fuel_ShipPort_RingLamp', P)
        elif st == 'red':
            o_ = pv_mesh('pv_r3_ring_red', [(bm_torus(0.17, 0.02, 24, 6), 'HazardRed_Glow', P @ T(0.095, 0, 0) @ R(0, 90, 0))])
    R3['port_states'] = PS
    # 3. the cabin: two columns of four seats facing +X (the crew walk in from -X), padded; a plain column beside
    CB = B @ T(16.0, 0, 0)
    pv_mesh('pv_r3_cabin', [(bm_box(8.0, 5.0, 0.05), 'CabinTeal', CB @ T(2.0, 0, -0.025))])
    for col_, y in enumerate((-0.9, -0.3, 0.9)):
        for row in range(4):
            m = CB @ T(0.9 * row, y, 0)
            inst('SM_Cabin_Seat', m)
            belt = 'SM_Cabin_Seat_BeltBuckled' if (row + col_) % 2 else 'SM_Cabin_Seat_BeltOpen'
            inst(belt, m)
            inst_sign_face('SM_Cabin_Seat_CallLampOn' if (row, col_) == (1, 0) else 'SM_Cabin_Seat_CallLampOff', m)
            if y < 0.5:
                inst('SM_Cabin_Seat_Padded', m)
    R3['cabin'] = CB
    # the one-seat study: plain / padded, belt open; padded, belt buckled, a passenger seated, the call lamp lit
    SS = B @ T(26.0, 0, 0)
    pv_mesh('pv_r3_seatfloor', [(bm_box(3.0, 4.0, 0.05), 'CabinTeal', SS @ T(0, 0, -0.025))])
    for k, (pad, belt, pax, lamp) in enumerate(((False, 'SM_Cabin_Seat_BeltOpen', False, 'SM_Cabin_Seat_CallLampOff'),
                                                (True, 'SM_Cabin_Seat_BeltOpen', False, 'SM_Cabin_Seat_CallLampOff'),
                                                (True, 'SM_Cabin_Seat_BeltBuckled', True, 'SM_Cabin_Seat_CallLampOn'))):
        m = SS @ T(0, -0.75 + 0.75 * k, 0)
        inst('SM_Cabin_Seat', m)
        inst(belt, m)
        inst_sign_face(lamp, m)
        if pad:
            inst('SM_Cabin_Seat_Padded', m)
        if pax:
            standin('pv_r3_pax', m, 'SunsetHaze', 'SM_Pax_Hat_Fedora', seated=True)
    R3['seats'] = SS
    # the tufted Should: one seat with the plain and padded beside it again, belt open, for the front-quarter close-up
    TS = B @ T(26.0, 3.0, 0)
    pv_mesh('pv_r3_tuftfloor', [(bm_box(3.0, 3.0, 0.05), 'CabinTeal', TS @ T(0, 0, -0.025))])
    for k, ov in enumerate((None, 'SM_Cabin_Seat_Padded', 'SM_Cabin_Seat_Tufted')):
        m = TS @ T(0, -0.75 + 0.75 * k, 0)
        inst('SM_Cabin_Seat', m)
        inst('SM_Cabin_Seat_BeltOpen', m)
        inst_sign_face('SM_Cabin_Seat_CallLampOff', m)
        if ov:
            inst(ov, m)
    R3['tufts'] = TS
    for o_ in [o_ for o_ in PREVIEW.objects if o_.name not in start]:
        PREVIEW.objects.unlink(o_)
        R3_C.objects.link(o_)


def reward_r3_renders():
    if os.environ.get('R3_NORENDER'):
        return
    R3_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(50), 0, math.radians(200)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end, cam_d.clip_start = 500.0, 0.02
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_r3{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    h = R3['hold'].translation
    h0 = R3['hold0'].translation
    ts(h + Vector((-0.3, 0.6, 1.62)), h + Vector((2.0, -0.7, 0.0)), 30)                # the aisle, 1.5-4 m from the -Y rail's points
    ts(h0 + Vector((-0.3, 0.6, 1.62)), h0 + Vector((2.0, -0.7, 0.0)), 30)              # the same, no upgrade
    ts(h + Vector((1.9, -0.25, 0.75)), h + Vector((1.5, -0.8, 0.05)), 40)              # bolted point, close
    ts(h + Vector((0.55, 0.15, 0.45)), h + Vector((0.6, 0.8, 0.07)), 45)               # the +Y rail from the aisle
    ts(h + Vector((0.80, -0.15, 1.05)), h + Vector((0.62, -0.8, 0.05)), 50)            # one ratchet at 1.2 m, looking down
    p0, p1, po = R3['port0'].translation, R3['port1'].translation, R3['port_open'].translation
    ts(p0 + Vector((2.6, -1.4, 0.6)), p0, 30)                                           # the port from the pump, 3 m
    ts(p1 + Vector((2.6, -1.4, 0.6)), p1, 30)                                           # the same, no collar
    ts(p0 + Vector((0.8, -0.55, 0.25)), p0 + Vector((0.08, 0, 0)), 45)                  # the port at 1 m, nozzle seated
    ts(p0 + Vector((0.25, 0.0, 0.60)), p0 + Vector((0.10, 0, 0)), 45)                   # from above: the spout in the collar
    ts(po + Vector((0.55, -0.25, 0.12)), po + Vector((0.10, 0, 0)), 50)                 # the clamps and the band, close
    ps_ = R3['port_states'].translation
    ts(ps_ + Vector((2.2, 0.7, 0.4)), ps_ + Vector((0.1, 0.7, 0)), 35)                  # ring lamp off / green / red, collar on
    c = R3['cabin'].translation
    ts(c + Vector((-6.0, -0.6, 1.6)), c + Vector((1.3, -0.3, 0.8)), 50)                # the seat backs from the rear door
    s = R3['seats'].translation
    ts(s + Vector((-1.6, -0.2, 1.5)), s + Vector((0, 0, 0.75)), 32)                     # plain / padded / buckled from behind
    ts(s + Vector((0.2, -1.9, 1.4)), s + Vector((0, 0, 0.6)), 32)                       # from the aisle, 1 m-ish, side
    ts(s + Vector((1.3, -0.6, 1.3)), s + Vector((0, 0, 0.6)), 30)                       # from the front
    t_ = R3['tufts'].translation
    ts(t_ + Vector((1.5, -1.2, 1.35)), t_ + Vector((0, 0.1, 0.65)), 32)                 # plain / padded / tufted, front quarter
    ts(t_ + Vector((0.95, 0.35, 1.25)), t_ + Vector((-0.05, 0.75, 0.62)), 40)           # the tufted seat at 1 m
    contact_sheet(tiles, 4, '61_RewardR3.png', '61_RewardR3_Gray.png')
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    R3_C.hide_render = True
