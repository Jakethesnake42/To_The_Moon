# ################################################################################################################
# F6d: player suit colours and the hull-camera monitor (Docs/Art/EVA_Brief.md sections 22-23, Jake's calls of
# 17 Dec 2026; sketch Docs/Art/EVA_ColoursCam_Sketch.png). Exec'd by build_first_playable.py after build_ship.py, in
# its namespace. Section 'F6d': `--only F6d` exports the new meshes and every mesh F6d changed in place (helmet,
# backpack, chest box, tether segment: their slot faces are built in build_eva.py; console, fin, wing: their F6d parts
# and sockets are added here), and renders 34_SuitColours and 35_HullCam.
#   f6d_meshes()      before the build: suit trim parts, uniform collar and cuffs, the monitor, its plate, the hull
#                     camera and its boom; the console's cheek block and sockets; the fin and wingtip camera sockets
#   f6d_post_build()  budgets and LAYOUT HULLCAM (side and front panes from PilotEye, the block and cabinet in the shell)
#   f6d_previews()    its own render-hidden collection: suit lineups, walkers on the ship preview, cameras, monitor
#   f6d_renders()     34_SuitColours (+ _Gray), 35_HullCam (+ _Gray)
# Slot names are the contract with the code: PlayerColour, PlayerTrim, TetherPair (Blender material names, from
# build_eva.py's slot_mat) and M_HullCamScreen (the monitor's screen, slot 1).
# ################################################################################################################
F6D = {}                                  # data shared by the F6d functions
F6V = {}                                  # preview objects by group (render toggles)
F6C = None
F6X = 9600.0                              # suit lineup area (clear of SLX 9000 + the ship)
F6D_BUDGET = {'SM_Suit_Glove_L': 250, 'SM_Suit_Glove_R': 250, 'SM_Suit_Boot_L': 300, 'SM_Suit_Boot_R': 300,
              'SM_Suit_KneePad': 80, 'SM_FlightDeck_HullCamMonitor': 1200, 'SM_ShipExt_HullCam': 500,
              'SM_ShipExt_HullCamBoom': 200}

# ---- console cheek block (deck frame, metres; +Y = port = the pilot's side)
CB_X0, CB_X1, CB_Y0, CB_Y1 = -0.40, -0.05, 1.32, 1.70
CB_TOP = float(os.environ.get('F6D_CB_TOP', '0.64'))
CB_INSET = 0.006                          # the walnut inset on the block top (the monitor stands on it)
SEL_Z = min(0.52, CB_TOP - 0.05)          # the selector plate's centre on the block's aft face
MON_TARGET = (-0.22, 1.51)                # the screen centre in plan (brief: about (-22, +151))

# ---- monitor (cabinet frame: +X out of the screen, +Z up the face, origin the cabinet centre)
MON_TILT = 20.0
MON_SCALE = float(os.environ.get('F6D_MON_SCALE', '1.25'))                        # Jake, 20 Dec 2026: "just a little bit bigger": the whole set scaled about its base
MON_W, MON_H = 0.36, 0.30                 # brief 34 x 28: +2 each so the 3 cm plate and the knobs fit round the bezel
MON_D0, MON_D1 = 0.13, 0.13               # full-section front block, tapered tube housing behind it
SCR_W, SCR_H, SCR_R, SCR_BZ = 0.24, 0.18, 0.03, 0.025
SCR_C = (-0.02, 0.02)                     # screen centre on the face (drawing x right, y up)
KNOBS = [(0.145, 0.07), (0.145, 0.015)]


def _mon_low():
    """Lowest point of the tilted cabinet under its centre (the front block's back-bottom edge, or the tube's)."""
    t = math.radians(MON_TILT)
    pts = [(x, z) for x in (0.0, MON_D0) for z in (-MON_H / 2, MON_H / 2)] + [(-MON_D1, z) for z in (-0.09, 0.09)]
    return min(x * math.sin(t) + z * math.cos(t) for x, z in pts)


MON_H0 = -_mon_low() + 0.02               # cabinet centre over the base: 2 cm of swivel under the lowest edge
MON_CAB = T(0, 0, MON_H0) @ R(0, -MON_TILT, 0)


def _hex_lin(hx):
    return [srgb_to_lin(c) for c in hex_srgb(hx)] + [1.0]


def f6_ring(sec, a0, a1, n):
    """Sweep a closed (r, z) section round Z from a0 to a1 deg in n steps; capped ends unless it is a full turn."""
    full = abs(a1 - a0) >= 360 - 1e-6
    bm = bmesh.new()
    cnt = n if full else n + 1
    rings = []
    for k in range(cnt):
        g = math.radians(a0 + (a1 - a0) * k / n)
        rings.append([bm.verts.new((r * math.cos(g), r * math.sin(g), z)) for r, z in sec])
    m = len(sec)
    for k in range(n):
        A, B = rings[k], rings[(k + 1) % cnt]
        for i in range(m):
            j = (i + 1) % m
            bm.faces.new((A[i], A[j], B[j], B[i]))
    if not full:
        bm.faces.new(rings[0])
        bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def f6_loft(o0, z0, o1, z1, cap1=True):
    """Two outlines with the same point count, o0 at z0 and o1 at z1, joined; o1 capped; faces pointed outward."""
    bm = bmesh.new()
    A = [bm.verts.new((x, y, z0)) for x, y in o0]
    B = [bm.verts.new((x, y, z1)) for x, y in o1]
    n = len(A)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((A[i], A[j], B[j], B[i]))
    if cap1:
        f = bm.faces.new(B)
        bmesh.ops.triangulate(bm, faces=[f], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    return bm_outward(bm, (0, 0, (z0 + z1) / 2))


# ================================================================ 22. suit parts
MAT_UB, MAT_UP = slot_mat('UniformBand'), slot_mat('UniformPiping')


def _f6d_suit_parts():
    for side, L in ((1, 'L'), (-1, 'R')):
        ts = -side                                   # the thumb: +Y is the wearer's left with the palm down
        g = Asset(f'SM_Suit_Glove_{L}', f'Suit gauntlet ({"left" if side > 0 else "right"}), F6d (EVA_Brief section 22): a chunky 60s mitten 1.3x the hand (back 13 x 11.5 x 5, the finger mitt curled 15 deg, a thumb block), a cuff 12 long flaring to r 6.8 over the forearm, a chrome wrist ring r 5.9, an Ink seam round the cuff\'s end. MATERIAL SLOT 0 = the palette (ring ChromeTrim, seam Ink), SLOT 1 PlayerTrim (mitten and cuff; Cabin Teal in the build = the orange suit\'s trim). Pivot at the wrist centre, +X toward the fingertips, +Z the back of the hand, the thumb on {"-Y" if side > 0 else "+Y"}. Attach at hand_{L.lower()} (third person, owner-no-see) and on the first-person arms\' hand_{L.lower()} (only-owner-see); the bone-relative rotation is set by eye in the editor. No collision.', nocol=True)
        g.mats = [MAT, MAT_PT]
        g.section = 'F6d'
        g.add(bm_box(0.13, 0.115, 0.05, 0.016, 1), 'CabinTeal', (0.07, 0, 0), mat_index=1)
        g.add(bm_box(0.085, 0.105, 0.044, 0.018, 1), 'CabinTeal', mat=T(0.165, 0, -0.008) @ R(0, 15, 0), mat_index=1)
        g.add(bm_box(0.075, 0.036, 0.034, 0.014, 1), 'CabinTeal', mat=T(0.075, ts * 0.064, -0.006) @ R(0, 0, ts * 35),
              mat_index=1)
        g.add(bm_cyl(0.068, 0.12, 12, r2=0.054), 'CabinTeal', mat=T(-0.06, 0, 0) @ R(0, 90, 0), mat_index=1)
        g.add(bm_cyl(0.059, 0.016, 12), 'ChromeTrim', mat=R(0, 90, 0))
        seam = bm_cyl(0.0695, 0.008, 12)
        bmesh.ops.delete(seam, geom=[f for f in seam.faces if len(f.verts) > 4], context='FACES_ONLY')
        g.add(seam, 'Ink', mat=T(-0.116, 0, 0) @ R(0, 90, 0))

        b = Asset(f'SM_Suit_Boot_{L}', f'Moon boot ({"left" if side > 0 else "right"}), F6d: a rounded box over the foot 29 L x 13 W x 8.5 H, a cuff 18 tall (r 7.5 flaring to 8) with a rolled top r 8.8, an Ink sole 2 thick with three tread ribs under it. MATERIAL SLOT 0 = the palette (sole Ink), SLOT 1 PlayerTrim (foot, cuff, roll). Pivot at the ankle, +X toward the toes, +Z up; the ribs\' bottom is 12 cm under the pivot. Attach at foot_{L.lower()} (third person); the bone-relative rotation and height are set by eye in the editor. The two boots are the same shape (two names so each foot can be tuned). No collision.', nocol=True)
        b.mats = [MAT, MAT_PT]
        b.section = 'F6d'
        b.add(bm_box(0.29, 0.13, 0.085, 0.03, 1), 'CabinTeal', (0.06, 0, -0.0525), mat_index=1)
        b.add(bm_cyl(0.075, 0.18, 12, r2=0.08), 'CabinTeal', (0, 0, 0.07), mat_index=1)
        b.add(bm_cyl(0.088, 0.022, 12), 'CabinTeal', (0, 0, 0.165), mat_index=1)
        b.add(bm_box(0.30, 0.14, 0.02, 0.006, 1), 'Ink', (0.06, 0, -0.105))
        for x_ in (-0.04, 0.06, 0.16):
            b.add(bm_box(0.022, 0.13, 0.006), 'Ink', (x_, 0, -0.118))

    kp = Asset('SM_Suit_KneePad', 'Knee pad, F6d: a rounded pad 12 tall x 10 wide x 3 thick, wrapped 1 cm round the knee. One MATERIAL SLOT, PlayerTrim. Pivot at the pad\'s back centre, +X out of the pad (forward), +Z up. Place twice, on calf_l and calf_r at the knee (the bone-relative transform set by eye). No collision.', nocol=True)
    kp.mats = [MAT_PT]
    kp.section = 'F6d'
    pb = bm_box(0.03, 0.10, 0.12, 0.012, 1)
    for v in pb.verts:
        v.co.x -= 2.0 * v.co.y ** 2
    kp.add(pb, 'CabinTeal', (0.015, 0, 0))

    # the uniform's collar and cuffs (coordinator's call, 17 Dec 2026: the indoor uniform carries the player colour too)
    # EVA_Brief Review 1 (F6d) fix 3: the bands are the body colour with trim piping, except for Shuttle Orange (the
    # uniform's own colour): solid Cabin Teal bands with Ink piping. Own slot names, so the code picks BandMI / PipingMI
    # from Palette_Player.csv and the rule lives in the data. Widened: the collar a 6 cm ring, the cuffs 8 cm.
    co = Asset('SM_Uniform_Collar', 'Uniform collar, F6d (coordinator\'s call: the indoor uniform carries the player colour on the collar and cuffs, so friends are easy to tell apart inside; Review 1: a 6 cm ring): a 60s mandarin collar 6 high (a 5.2 band and a piping 8 mm tall along its top edge) round a neck r 6.6-7.5, open 50 deg at the front, MATERIAL SLOT 0 UniformBand, SLOT 1 UniformPiping. The code puts BandMI / PipingMI from Palette_Player.csv on them (the body colour and its trim; Shuttle Orange: Cabin Teal and Ink). Pivot at the neck\'s base centre, +Z up the neck, +X forward (the opening). Attach at neck_01 while the crew member is NOT suited (hidden while suited). No collision.', nocol=True)
    co.mats = [MAT_UB, MAT_UP]
    co.section = 'F6d'
    co.add(f6_ring([(0.066, 0.0), (0.074, 0.0), (0.071, 0.052), (0.065, 0.052)], 25, 335, 14), 'ShuttleOrange')
    co.add(f6_ring([(0.066, 0.051), (0.075, 0.051), (0.075, 0.060), (0.066, 0.060)], 25, 335, 14), 'CabinTeal',
           mat_index=1)
    cf = Asset('SM_Uniform_Cuff', 'Uniform cuff, F6d (Review 1: 8 cm): a band r 4.6-5.2 x 7.2 long round the forearm near the wrist and a piping 8 mm wide round its hand end (r 4.7-5.6), 8 cm in all, MATERIAL SLOT 0 UniformBand, SLOT 1 UniformPiping (BandMI / PipingMI from Palette_Player.csv, as the collar). Pivot at the band centre on the arm\'s axis, +X toward the hand. Place two (one mesh for both arms) on lowerarm_l / lowerarm_r just above the wrist while NOT suited. No collision.', nocol=True)
    cf.mats = [MAT_UB, MAT_UP]
    cf.section = 'F6d'
    cf.add(f6_ring([(0.046, -0.040), (0.052, -0.040), (0.052, 0.032), (0.046, 0.032)], 0, 360, 12), 'ShuttleOrange',
           mat=R(0, 90, 0))
    cf.add(f6_ring([(0.047, 0.032), (0.056, 0.032), (0.056, 0.040), (0.047, 0.040)], 0, 360, 12), 'CabinTeal',
           mat=R(0, 90, 0), mat_index=1)


# ================================================================ 23. the hull-camera monitor, plate, camera, boom
def _f6d_monitor():
    scr = bpy.data.materials.new('M_HullCamScreen')          # slot 1's name in Unreal; previews swap in the feed
    scr.use_nodes = True
    _b = next(n for n in scr.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    _b.inputs['Base Color'].default_value = _hex_lin('1B1B1F')
    F6D['mat_screen'] = scr
    mo = Asset('SM_FlightDeck_HullCamMonitor', f'Hull-O-Vision monitor, F6d (EVA_Brief section 23): a 60s portable TV. Cabinet {MON_W * 100:.0f} W x {MON_H * 100:.0f} H x 26 D (brief 34 x 28: 2 cm more each way so the plate and knobs fit round a full-size screen), Hull Cream, corners r 4, a 1.5 chamfer on the face; the back half tapers to 20 x 18 in Panel Slate (the tube); tilted back {MON_TILT:.0f} deg on a chrome swivel (base disc r 7, a post, a cradle bar and two side arms to hinge bolts on the cabinet sides). Face: a ChromeTrim bezel {SCR_BZ * 100:.1f} wide, 1.2 proud, round a rounded-rectangle screen 24 x 18 (4:3), corner r 3, domed 1 cm (8 x 6 segments) on MATERIAL SLOT 1 (M_HullCamScreen; real 0-1 UVs: U to the right, V down in Unreal), an Ink backing under it; two chrome knobs r 1.5 to the right of the screen; under it a cream plate HULL-O-VISION (Ink, cap 2.4). On the cabinet top a taped Starlight card, KEEP AN EYE ON THEM. / THEY\'RE NOT INSURED. (Ink, cap 1.4 / 1.1), two Regolith tabs. Pivot = the swivel\'s base centre on the block top, +X toward the viewer (horizontal), +Z up: place at the console\'s HullCamMonitor socket. Socket Screen (the screen centre on the dome, +X out of the screen, +Z up the screen): the SFX_HullCamOn source. UCX: one box round the cabinet.')
    mo.mats = [MAT, scr]
    mo.section = 'F6d'
    t = math.radians(MON_TILT)
    FR = MON_CAB @ T(MON_D0, 0, 0) @ FACE['+X']                  # face drawing frame: x right, y up, z out
    mo.add(bm_extrude(rrect(MON_W, MON_H, 0.04, 3), -MON_D0, 0.0, cham=0.015), 'HullCream', mat=FR, smooth_angle=50)
    mo.add(f6_loft(rrect(MON_W - 0.03, MON_H - 0.03, 0.035, 3), -MON_D0, rrect(0.20, 0.18, 0.03, 3), -MON_D0 - MON_D1),
           'PanelSlate', mat=FR, smooth_angle=50)
    # the bezel: outer wall, the front ring, the inner wall down to the screen's rim
    O = rrect(SCR_W + 2 * SCR_BZ, SCR_H + 2 * SCR_BZ, SCR_R + SCR_BZ, 3, *SCR_C)
    I_ = rrect(SCR_W, SCR_H, SCR_R, 3, *SCR_C)
    bz = bmesh.new()
    o0 = [bz.verts.new((x, y, 0.0)) for x, y in O]
    o1 = [bz.verts.new((x, y, 0.012)) for x, y in O]
    i1 = [bz.verts.new((x, y, 0.012)) for x, y in I_]
    i0 = [bz.verts.new((x, y, 0.002)) for x, y in I_]
    cx_, cy_ = SCR_C
    for ring_a, ring_b, want in ((o0, o1, 'out'), (o1, i1, 'up'), (i1, i0, 'in')):
        for i in range(len(O)):
            j = (i + 1) % len(O)
            f = bz.faces.new((ring_a[i], ring_a[j], ring_b[j], ring_b[i]))
            f.normal_update()
            c = f.calc_center_median()
            d = Vector((c.x - cx_, c.y - cy_, 0)).normalized()
            ok = f.normal.z > 0 if want == 'up' else (f.normal.dot(d) > 0) == (want == 'out')
            if not ok:
                f.normal_flip()
    mo.add(bz, 'ChromeTrim', mat=FR, smooth_angle=50)
    mo.add(bm_flat_polys([I_], 0.001), 'Ink', mat=FR)
    # the screen: a dome 1 cm over a 9 x 7 grid, the four corner points pulled onto the corner arcs
    hw, hh = SCR_W / 2, SCR_H / 2
    sb = bmesh.new()
    G = []
    for i in range(9):
        col = []
        for j in range(7):
            x, y = -hw + SCR_W * i / 8, -hh + SCR_H * j / 6
            if i in (0, 8) and j in (0, 6):
                sx, sy = (1 if i else -1), (1 if j else -1)
                x = sx * (hw - SCR_R + SCR_R * math.cos(math.radians(45)))
                y = sy * (hh - SCR_R + SCR_R * math.sin(math.radians(45)))
            z = 0.002 + 0.010 * (1 - (x / hw) ** 2) * (1 - (y / hh) ** 2)
            col.append(sb.verts.new((x, y, z)))
        G.append(col)
    for i in range(8):
        for j in range(6):
            sb.faces.new((G[i][j], G[i + 1][j], G[i + 1][j + 1], G[i][j + 1]))
    mo.add(sb, None, mat=FR @ T(cx_, cy_, 0), mat_index=1, planar=True, smooth_angle=60)
    for kx, ky in KNOBS:
        mo.add(bm_cyl(0.015, 0.014, 10), 'ChromeTrim', mat=FR @ T(kx, ky, 0.007))
        mo.add(bm_flat_polys([rect(-0.0018, 0.0, 0.0018, 0.012)], 0.0142), 'Ink', mat=FR @ T(kx, ky, 0))
    PL = FR @ T(-0.02, -0.116, 0)
    mo.add(bm_extrude(rrect(0.25, 0.030, 0.005, 2), 0.0, 0.003, back=False), 'HullCream', mat=PL)
    text(mo, 'HULL-O-VISION', 0.024, 'Ink', PL, 0, 0, 0.0035, max_w=0.235, res=1)
    # the taped card on the top (read from in front of the cabinet: text up = toward the back)
    TP = MON_CAB @ T(0.06, 0.0, MON_H / 2) @ R(0, 0, 90) @ R(0, 0, 3)
    mo.add(bm_flat_polys([rect(-0.10, -0.028, 0.10, 0.028)], 0.001), 'Starlight', mat=TP)
    text(mo, 'KEEP AN EYE ON THEM.', 0.014, 'Ink', TP, 0, 0.010, 0.0015, max_w=0.185, res=1)
    text(mo, "THEY'RE NOT INSURED.", 0.011, 'Ink', TP, 0, -0.013, 0.0015, max_w=0.185, res=1)
    for sx, g_ in ((-1, 20), (1, -20)):
        mo.add(bm_flat_polys([rot2(rect(-0.009, -0.02, 0.009, 0.02), g_, sx * 0.10, 0.0)], 0.002), 'Regolith', mat=TP)
    # the swivel
    low = MON_H0 - (MON_H / 2) * math.cos(t)                    # the cabinet's bottom edge over the base
    mo.add(bm_cyl(0.07, 0.012, 16), 'ChromeTrim', (0, 0, 0.006))
    mo.add(bm_cyl(0.016, low - 0.012, 10), 'ChromeTrim', (0, 0, 0.012 + (low - 0.012) / 2))
    mo.add(bm_box(0.03, 0.40, 0.012), 'ChromeTrim', (0, 0, low - 0.008))
    for sy in (-1, 1):
        H = MON_CAB @ Vector((0.0, sy * (MON_W / 2 + 0.012), -0.02))
        beam(mo, Vector((0, sy * 0.195, low - 0.008)), H, 0.025, 0.01, 'ChromeTrim')
        mo.add(bm_cyl(0.014, 0.012, 10), 'ChromeTrim', mat=MON_CAB @ T(0.0, sy * (MON_W / 2 + 0.022), -0.02) @ R(90, 0, 0))
    mo.socket('Screen', mat=MON_CAB @ T(MON_D0 + 0.012, SCR_C[0], SCR_C[1]))
    mo.col((MON_D0 + MON_D1 + 0.012, MON_W + 0.06, MON_H), mat=MON_CAB @ T((MON_D0 + 0.012 - MON_D1) / 2, 0, 0))
    if MON_SCALE != 1.0:                       # scale everything about the base pivot (the swivel disc stays on the block)
        bmesh.ops.scale(mo.bm, vec=(MON_SCALE,) * 3, verts=list(mo.bm.verts))

        def _sc(m_):
            m2 = m_.copy()
            m2.translation = m_.translation * MON_SCALE
            return m2
        mo.sockets = [(n_, _sc(m_)) for n_, m_ in mo.sockets]
        mo.cols = [(tuple(c * MON_SCALE for c in sz), _sc(m_)) for sz, m_ in mo.cols]
        mo.note += (f' Scaled x{MON_SCALE:g} about the base (Jake, 20 Dec 2026): cabinet {MON_W * MON_SCALE * 100:.0f} W x '
                    f'{MON_H * MON_SCALE * 100:.0f} H, screen {SCR_W * MON_SCALE * 100:.0f} x {SCR_H * MON_SCALE * 100:.0f}.')

    # the channel selector plate (the F4 radar range plate's frame: back centre, +Z out, +X up; HB_F drawing frame)
    pl = Asset('SM_FlightDeck_HullCamPlate', 'Hull camera selector plate, F6d: Hull Cream 14 x 9, corner r 1.5, 0.4 thick; six Ink legends round the knob at its 30 deg detents, AUTO / 1 DOOR / 2 TAIL / 3 PORT / 4 STBD over it from the viewer\'s left and 5 NOSE (F7a) level with it on the right (cap 0.65), an Ink tick at each detent. SOCKET_Knob 2.5 below the plate centre on its face (+Z out, +X up) for SM_FlightDeck_RadarKnob (the F4 range knob, Hi-Vis): knob rotation about its local Z, AUTO = +60 deg, 1 DOOR = +30, 2 TAIL = 0, 3 PORT = -30, 4 STBD = -60, 5 NOSE = -90 (positive turns the pointer to the viewer\'s left; UE yaw is the negative: HullCamSelector DetentYawDeg -60 .. 90). Pivot at the plate back centre, +Z out, +X up; mount at the console\'s HullCamSelector socket. SFX_HullCamChannel plays from the knob. No collision.', nocol=True)
    pl.section = 'F6d'
    pl.add(bm_extrude(rrect(0.14, 0.09, 0.015, 3), 0.0, 0.004, back=False), 'HullCream', mat=HB_F)
    kn_y = -0.025
    for k, lbl in enumerate(('AUTO', '1 DOOR', '2 TAIL', '3 PORT', '4 STBD', '5 NOSE')):
        a_ = math.radians(60 - 30 * k)
        dx, dy = -math.sin(a_), math.cos(a_)
        # F7a: 5 NOSE at -90 lies along its tick, level with the knob: 5 mm past the pointer's tip (r 5.4) and 2.6 wide so it
        # keeps 3 mm off the plate's right edge
        rr, mw = (0.054, 0.026) if k == 5 else (0.055, 0.03)
        text(pl, lbl, 0.0065, 'Ink', HB_F, dx * rr, kn_y + dy * rr, 0.0045, max_w=mw, res=1)
        pl.add(bm_flat_polys([poly_beam((dx * 0.031, kn_y + dy * 0.031), (dx * 0.0365, kn_y + dy * 0.0365) if k == 5 else
                                        (dx * 0.038, kn_y + dy * 0.038), 0.0022)], 0.0045), 'Ink', mat=HB_F)
    pl.socket('Knob', (kn_y, 0, 0.004))
    F6D['knob_deg'] = {'AUTO': 60, '1 DOOR': 30, '2 TAIL': 0, '3 PORT': -30, '4 STBD': -60, '5 NOSE': -90}


def _f6d_camera():
    cm = Asset('SM_ShipExt_HullCam', 'Hull camera, F6d (EVA_Brief section 23): a tiny 60s TV studio camera. A Hull Cream box 20 L x 12 W x 14 H, bevel 2, on a Panel Slate pan-tilt yoke (pan disc and fork) on a slate base plate 16 x 12 with four chrome rivets; at the front a chrome lens turret (disc r 7 x 2) with three lens barrels (r 2.2 x 6 on the view axis, r 1.8 x 4 and r 1.5 x 3 off it) with Ink glass; SMILE stencilled on each side (Ink, cap 2). Pivot = the base plate\'s bottom centre, +X = the view, +Z up: place it on a hull socket (HullCam_Tail / _Port / _Stbd on the fin and wing, or the boom\'s CamMount), which carries the aim (the whole camera tilts with it). Sockets Lens (the capture origin on the main barrel\'s glass, +X along the view, +Z = picture up) and Base. UCX: one box.')
    cm.section = 'F6d'
    cm.add(bm_box(0.16, 0.12, 0.01), 'PanelSlate', (0, 0, 0.005))
    for sx in (-1, 1):
        for sy in (-1, 1):
            cm.add(bm_cyl(0.008, 0.004, 4), 'ChromeTrim', (sx * 0.065, sy * 0.045, 0.012))
    cm.add(bm_cyl(0.035, 0.02, 8), 'PanelSlate', (0, 0, 0.02))
    for sy in (-1, 1):
        cm.add(bm_box(0.03, 0.012, 0.075), 'PanelSlate', (0, sy * 0.068, 0.0675))
        cm.add(bm_cyl(0.012, 0.01, 6), 'ChromeTrim', mat=T(0, sy * 0.079, 0.095) @ R(90, 0, 0))
    BOX_Z = 0.135
    cm.add(bm_box(0.20, 0.12, 0.14, 0.02, 1), 'HullCream', (0, 0, BOX_Z))
    cm.add(bm_cyl(0.07, 0.02, 12), 'ChromeTrim', mat=T(0.11, 0, BOX_Z) @ R(0, 90, 0))
    for (oy, oz), r_, L_ in (((0.0, 0.0), 0.022, 0.06), ((0.038, -0.024), 0.018, 0.04), ((-0.038, -0.024), 0.015, 0.03)):
        cm.add(bm_cyl(r_, L_, 8), 'ChromeTrim', mat=T(0.12 + L_ / 2, oy, BOX_Z + oz) @ R(0, 90, 0))
        cm.add(bm_disc(r_ * 0.78, 8), 'Ink', mat=T(0.12 + L_ + 0.0005, oy, BOX_Z + oz) @ R(0, 90, 0))
    for sy, Fc in ((1, FACE['+Y']), (-1, FACE['-Y'])):
        text(cm, 'SMILE', 0.02, 'Ink', T(0, sy * 0.06, BOX_Z) @ Fc, 0, 0, 0.0005, max_w=0.15, res=1)
    cm.socket('Lens', (0.18 + 0.001, 0, BOX_Z))
    cm.socket('Base', (0, 0, 0))
    cm.col((0.28, 0.17, 0.205), (0.04, 0, 0.1025))
    F6D['lens_local'] = T(0.181, 0, BOX_Z)

    # the boom: built in the fin's trailing-edge face frame (pivot = the flange's back face centre, +X out of the face,
    # +Z up the edge), the tube dropping BOOM_DROP deg below the face normal
    fe = Vector((0.20, 2.25)).normalized()                        # the fin's trailing edge, (X, Z), going up
    n_face = Vector((-fe.y, fe.x))                                # its outward normal: aft and a little up
    want = Vector((-1.50, -0.30)).normalized()                    # brief: (0, 0, 590) -> (-150, 0, 560)
    drop = math.degrees(math.acos(max(-1.0, min(1.0, n_face.dot(want)))))
    F6D['boom_drop'] = drop
    bo = Asset('SM_ShipExt_HullCamBoom', f'Hull camera boom (channel 1 DOOR), F6d: a chrome flange r 6 on the fin\'s trailing edge, a chrome tube r 2.5 x 150 dropping {drop:.1f} deg below the flange\'s normal (so it runs aft and 11 deg down, as the brief\'s (0, 0, 590) -> (-150, 0, 560)), a diagonal strut r 1.2 from the tube\'s middle to a foot on the fin 35 below the flange, and a drop link at the end (30 down, then 6 square to the camera\'s base) carrying the camera under the tube. Pivot = the flange\'s back face centre, +X out of the fin\'s trailing edge, +Z up the edge: place at the fin\'s HullCamBoom socket. Socket CamMount: SM_ShipExt_HullCam\'s base, aimed 65 deg down and forward at the aft face\'s top centre (picture up = forward). UCX: one box round the tube.')
    bo.section = 'F6d'
    bo.add(bm_cyl(0.06, 0.012, 12), 'ChromeTrim', mat=T(0.006, 0, 0) @ R(0, 90, 0))
    dvec = Vector((math.cos(math.radians(drop)), 0, -math.sin(math.radians(drop))))
    tip = Vector((0.012, 0, 0)) + dvec * 1.50
    bo.add(tube3d([Vector((0.012, 0, 0)), tip], 0.025, 10), 'ChromeTrim')
    foot = Vector((0.006, 0, -0.35))
    bo.add(bm_box(0.012, 0.05, 0.06), 'ChromeTrim', foot)
    bo.add(tube3d([foot + Vector((0.006, 0, 0)), Vector((0.012, 0, 0)) + dvec * 0.75], 0.012, 6), 'ChromeTrim')
    # the camera's frame in ship axes: aim 65 deg down and forward, picture up = forward-up; the fin's face frame in
    # ship axes is X = n_face, Z = fe (both in the XZ plane), so convert through it
    A = Vector((math.cos(math.radians(65)), 0, -math.sin(math.radians(65))))
    Zc = Vector((math.sin(math.radians(65)), 0, math.cos(math.radians(65))))
    Ff = Matrix((Vector((n_face.x, 0, n_face.y)), Vector((0, 1, 0)), Vector((fe.x, 0, fe.y)))).transposed()
    Fi = Ff.inverted()
    A_l, Z_l = Fi @ A, Fi @ Zc
    B = tip + (Fi @ Vector((0.05, 0, -0.25)))
    K = B - Z_l * 0.06
    bo.add(tube3d([tip, K, B - Z_l * 0.005], 0.012, 6), 'ChromeTrim')
    bo.add(bm_box(0.012, 0.05, 0.05), 'ChromeTrim', mat=m_on(B - Z_l * 0.006, Z_l, A_l.cross(Z_l)))
    bo.socket('CamMount', mat=m_on(B, A_l, Z_l))
    mid = Vector((0.012, 0, 0)) + dvec * 0.75
    bo.col((1.52, 0.12, 0.12), mat=m_on(mid, dvec, Vector((math.sin(math.radians(drop)), 0, math.cos(math.radians(drop))))))
    F6D['fin_face'] = (n_face, fe)


def _deck_wall(xd, z):
    """The cockpit shell's inner half-width at deck x and height z (the cone clamp included)."""
    return ck_wall_y((xd + 22.10) * 100.0, max(z, 0.0))


_WG = {}


def _wall(xd, z):
    """_deck_wall, bilinear on a cached 1 x 2 cm grid (the cone clamp is a 3D search: too slow per vertex)."""
    gx, gz = (xd + 0.60) / 0.01, max(z, 0.0) / 0.02
    i, k = int(math.floor(gx)), int(math.floor(gz))
    fx, fz = gx - i, gz - k

    def w(ii, kk):
        if (ii, kk) not in _WG:
            _WG[(ii, kk)] = _deck_wall(-0.60 + 0.01 * ii, 0.02 * kk)
        return _WG[(ii, kk)]
    return (w(i, k) * (1 - fx) + w(i + 1, k) * fx) * (1 - fz) + (w(i, k + 1) * (1 - fx) + w(i + 1, k + 1) * fx) * fz


def _planes():
    if 'planes' not in F6D:
        F6D['planes'] = ws_planes(0.02)               # the shell's skin is clamped 2 cm inside the glass planes
    return F6D['planes']


def _skin_clear(pd):
    """Clearance (m) of a deck point to the cockpit skin: the walls (cone clamp) and the glass planes (the shell is
    clamped to them where they cross it)."""
    pS = pd + Vector((22.10, 0, 0))
    d = min((P - pS).dot(n_) for P, n_ in _planes())
    if pd.z > 0.02:
        d = min(d, _wall(pd.x, pd.z) - abs(pd.y))
    return d


CB_MARGIN = 0.055                         # the block's face 5.5 cm in: its stripe (4 mm proud) stays 5 cm in


def _cb_out(xd, z):
    """The cheek block's outboard face at deck x, height z: the brief's +170, or CB_MARGIN inside the shell (wall and
    glass planes) where that is less."""
    y = min(CB_Y1, _wall(xd, z) - CB_MARGIN)
    pS0 = Vector((xd + 22.10, 0.0, z))
    for P, n_ in _planes():
        if n_.y > 1e-6:
            y = min(y, ((P - pS0).dot(n_) - CB_MARGIN) / n_.y)
    return y


def _cb_squish(bm):
    """Pull the block's outboard side in to _cb_out (each vertex scaled toward the inboard face at Y0)."""
    for v in bm.verts:
        if v.co.y > CB_Y0 + 1e-4:
            t = (v.co.y - CB_Y0) / (CB_Y1 - CB_Y0)
            v.co.y = CB_Y0 + t * (_cb_out(v.co.x, min(v.co.z, CB_TOP)) - CB_Y0)
    return bm


def f6_pane_samples(F, outl, step=0.01):
    o = ccw(outl)
    xs = [p[0] for p in o]; ys = [p[1] for p in o]
    n = len(o)
    out = []
    y = min(ys) + step / 2
    while y < max(ys):
        x = min(xs) + step / 2
        while x < max(xs):
            if all((o[(i + 1) % n][0] - o[i][0]) * (y - o[i][1]) - (o[(i + 1) % n][1] - o[i][1]) * (x - o[i][0]) >= 0
                   for i in range(n)):
                out.append(F @ Vector((x, y, 0)))
            x += step
        y += step
    return out


def _slope_top(x):
    """The console's top at deck x (main slope, then the hood): what the cabinet must clear over the console."""
    if x < -0.40:
        return 0.0
    if x <= -0.08:
        return 0.60 + (x + 0.40) * 0.14 / 0.32
    return 1.06


def _mon_place(tx, ty, top):
    E = EYE_S - Vector((22.10, 0, 0))
    s_loc = dict(ASSETS['SM_FlightDeck_HullCamMonitor'].sockets)['Screen'].translation
    psi = math.degrees(math.atan2(E.y - ty, E.x - tx))
    Rz = R(0, 0, psi)
    off = Rz @ Vector((s_loc.x, s_loc.y, 0))
    return T(tx - off.x, ty - off.y, top + CB_INSET) @ Rz, psi


def _mon_solve():
    """Place the monitor and pick the block's height. Its screen centre goes as near the brief's (-22, +151) as the
    shell allows, on the brief's block top (64) if possible, else 58 or 52. A place passes when every vertex of the
    cabinet and swivel stays 3 cm inside the skin, the cabinet clears the console by 10 cm over its slope (the launch
    key), the swivel disc sits on the block top, and from PilotEye the cabinet hides at most a 3 deg patch of the side
    pane and nothing of the front panes."""
    global CB_TOP, CB_X0
    from mathutils.bvhtree import BVHTree
    mb = ASSETS['SM_FlightDeck_HullCamMonitor'].bm
    mb.verts.index_update()
    mv = [v.co.copy() for v in mb.verts]
    mp = [[v.index for v in f.verts] for f in mb.faces]
    side = f6_pane_samples(SF_S[-1][0], SP_OUT, 0.012)
    front = [p for k_ in ('Pilot', 'Copilot') for p in f6_pane_samples(PF_S, WS_PANES[k_], 0.03)]
    E = EYE_S
    DECK = T(22.10, 0, 0)

    def azel(p):
        d = p - E
        return math.degrees(math.atan2(d.y, d.x)), math.degrees(math.atan2(d.z, d.xy.length))
    cands = []
    # Jake's bigger set (20 Dec 2026) only fits lower and further aft, where the cone is wider: blocks down to Z 40 and
    # aft faces back to X -64 (still 9 cm forward of the yoke's pivot and 1 m outboard of it)
    for x0, px in ((-0.40, 0.0), (-0.46, 0.03), (-0.52, 0.06), (-0.58, 0.09), (-0.64, 0.12)):
        for top, pen in ((0.64, 0.0), (0.58, 0.02), (0.52, 0.05), (0.46, 0.08), (0.40, 0.11)):
            for i in range(-22, 9):
                for j in range(-45, 6):
                    tx, ty = MON_TARGET[0] + 0.02 * i, MON_TARGET[1] + 0.01 * j
                    cands.append((math.hypot(0.02 * i, 0.01 * j) + pen + px, tx, ty, top, x0))
    cands.sort()
    fails = {}
    if os.environ.get('F6D_DIAG'):
        print('F6D DIAG cb_out at Z 64: ' + ', '.join(f'{x * 100:.0f}: {_cb_out(x, 0.64) * 100:.1f}' for x in (-0.40, -0.33, -0.25, -0.18, -0.12, -0.05)))
        for top in (0.64, 0.52):
            for tx, ty in ((-0.22, 1.51), (-0.30, 1.45), (-0.36, 1.40), (-0.30, 1.35), (-0.20, 1.40)):
                CB_TOP = top
                M, psi = _mon_place(tx, ty, top)
                P = [M @ v for v in mv]
                cl = [(_skin_clear(p), p) for p in P]
                w_, wp = min(cl, key=lambda c: c[0])
                con = [p for p in P if abs(p.y) < 1.31 and p.z < _slope_top(p.x) + 0.10]
                print(f'F6D DIAG top {top} target ({tx}, {ty}): base ({M.translation.x:.3f}, {M.translation.y:.3f}), skin '
                      f'{w_ * 100:.1f} cm at ({wp.x:.2f}, {wp.y:.2f}, {wp.z:.2f}), console hits {len(con)}, '
                      f'y span {min(p.y for p in P):.2f}..{max(p.y for p in P):.2f}, z {min(p.z for p in P):.2f}..{max(p.z for p in P):.2f}')
    for sc, tx, ty, top, x0 in cands:
        CB_TOP, CB_X0 = top, x0
        M, psi = _mon_place(tx, ty, top)
        b = M.translation
        why = None
        mr = 0.07 * MON_SCALE                                         # the swivel disc's radius
        if not (CB_X0 + mr <= b.x <= CB_X1 - mr and CB_Y0 + mr <= b.y <= _cb_out(b.x, top) - mr):
            why = 'base'
        else:
            P = [M @ v for v in mv]
            if min(_skin_clear(p) for p in P) < 0.03:
                why = 'skin'
            elif any(abs(p.y) < 1.31 and p.z < _slope_top(p.x) + 0.10 for p in P):
                why = 'console'
        if why is None:
            bvh = BVHTree.FromPolygons([DECK @ p for p in P], mp)
            hid = [azel(p) for p in side if bvh.ray_cast(E, (p - E).normalized(), (p - E).length)[0] is not None]
            fr = sum(1 for p in front if bvh.ray_cast(E, (p - E).normalized(), (p - E).length)[0] is not None)
            ext = max(max(a for a, e in hid) - min(a for a, e in hid), max(e for a, e in hid) - min(e for a, e in hid)) if hid else 0.0
            if ext > 3.0 or fr:
                why = 'view'
        if why is None:
            print(f'F6D MONITOR placed: screen target deck ({tx * 100:.0f}, {ty * 100:.0f}) (brief (-22, 151)), block top '
                  f'Z {top * 100:.0f} (brief 64), block aft face X {x0 * 100:.0f} (brief -40); nearer places rejected: {fails}')
            return M, psi, (tx, ty)
        fails[why] = fails.get(why, 0) + 1
    CB_TOP, CB_X0 = 0.64, -0.40
    print(f'F6D MONITOR NO PLACE PASSES ({fails}); using the brief\'s target')
    M, psi = _mon_place(MON_TARGET[0], MON_TARGET[1], CB_TOP)
    return M, psi, MON_TARGET


SEL_W, SEL_H = 0.14, 0.09                 # the selector plate (local Y x local X)
SEL_KN = -0.025                           # the knob centre on the plate (local X)
SEL_DEG = (60, 30, 0, -30, -60)           # the detents (AUTO .. 4 STBD), local Z rotation of the knob
SEL_RING = float(os.environ.get('F6D_SEL_RING', '0.05'))   # clear sight ring round the knob centre (its tip at 3.6)


def _sel_points(M, degs=SEL_DEG):
    """Deck points of the selector seen from PilotEye: a 5 x 3 grid on the plate face, the legends and the knob's
    pointer tip at each detent. (The placement solve keeps the F6d five, so the solved place does not move; the scene
    check adds F7a's 5 NOSE at -90.)"""
    pts = [M @ Vector((x, y, 0.005)) for x in (-0.035, 0.0, 0.035) for y in (-0.06, -0.03, 0.0, 0.03, 0.06)]
    for d in degs:
        a_ = math.radians(d)
        pts.append(M @ Vector((SEL_KN + 0.055 * math.cos(a_), 0.055 * math.sin(a_), 0.005)))
        pts.append(M @ Vector((SEL_KN + 0.033 * math.cos(a_), 0.033 * math.sin(a_), 0.022)))
    return pts


def _sel_pedestal(M, top):
    """The pedestal under the plate: the hull of a 9 x 6.6 patch of the plate's back (the plate overhangs it 2.5 cm
    each side and 1.2 cm top and bottom), the same 1.5 cm behind, and a 9 x 7 foot on the block top under the plate
    centre, squared to the plate in plan: a tapered 60s pod.
    Returns (all hull points, the foot's four corners)."""
    pts = []
    for z in (0.0, -0.015):
        for x in (-SEL_H / 2 + 0.012, SEL_H / 2 - 0.012):
            for y in (-SEL_W / 2 + 0.025, SEL_W / 2 - 0.025):
                pts.append(M @ Vector((x, y, z)))
    c = M.translation
    ax = (M.to_3x3() @ Vector((0, 1, 0)))
    ax = Vector((ax.x, ax.y, 0)).normalized()
    ay = Vector((-ax.y, ax.x, 0))
    foot = [Vector((c.x, c.y, top)) + ax * sx * 0.045 + ay * sy * 0.035 for sx in (-1, 1) for sy in (-1, 1)]
    return pts + foot, foot


SEL_AIM = float(os.environ.get('F6D_SEL_AIM', '0.90'))   # share of the selector's UseZone fan aimable from PilotEye
ZONE_SOCKETS = ('LaunchKey', 'GyroToggle', 'SeatBeltPlate')   # PreflightControlBase UseZones: 24 x 24 x 16, 3 cm up +Z


def _box_polys(M, hx, hy, z0, z1, base=0):
    """A box (local X +-hx, Y +-hy, Z z0..z1) under matrix M: (vertices, quads) for a BVH."""
    vs = [M @ Vector((x, y, z)) for x in (-hx, hx) for y in (-hy, hy) for z in (z0, z1)]
    fs = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return vs, [tuple(base + i for i in f) for f in fs]


def _zone_fan(M, hx, hy, z0, z1):
    """5 x 5 x 5 points through a UseZone box (the coordinator's 125-ray seat fan)."""
    return [M @ Vector((hx * u / 2, hy * v / 2, z0 + (z1 - z0) * w / 4)) for u in range(-2, 3) for v in range(-2, 3)
            for w in range(5)]


def _aim_share(E, pts, own_t, blockers, skin=True):
    """Share of rays from E to pts that reach own_t (the control's own UseZone) before any blocker or the skin."""
    ok = 0
    for p in pts:
        d = p - E
        n_ = d.normalized()
        hit = own_t.ray_cast(E, n_, d.length + 0.2)
        reach = hit[3] if hit[0] is not None else d.length
        if any(t_.ray_cast(E, n_, reach - 0.002)[0] is not None for t_ in blockers):
            continue
        if skin and any(_skin_clear(E + n_ * (reach * k / 12)) < 0.0 for k in range(6, 12)):
            continue
        ok += 1
    return ok / max(len(pts), 1)


def _sel_solve(cn, HCM):
    """Cockpit walls review, item 2: the HullCam selector plate goes on a pedestal on the cheek block's top, beside the
    monitor screen, facing PilotEye (the plate's +Z points at the eye, +X up the plate). Candidates on a 1 cm grid over
    the block top and 5-35 cm above it; the winner is the one nearest the screen as seen from PilotEye (plus 4 deg per
    10 cm of pedestal) whose pedestal foot stands on the block top (the plate may overhang it, 2 cm over the console),
    whose pedestal stays 5.2 cm and plate and knob 3 cm inside the skin, all 2 cm clear of the monitor and 3 cm clear of
    the deck's instruments, whose plate face, legends and pointer tips all have a clear line from PilotEye past the
    monitor, the console and the deck's instruments (and a clear ring SEL_RING round the knob, the hand's way in), that
    hides nothing of the side or front panes or of the monitor's screen, and that is within 1.5 m of the eye.
    Returns the socket matrix and the pedestal bmesh (deck = console asset space)."""
    from mathutils.bvhtree import BVHTree
    E = EYE_S - Vector((22.10, 0, 0))
    top = CB_TOP + CB_INSET
    mb = ASSETS['SM_FlightDeck_HullCamMonitor'].bm
    mon_t = BVHTree.FromPolygons([HCM @ v.co for v in mb.verts], [[v.index for v in f.verts] for f in mb.faces])
    cn_t = BVHTree.FromBMesh(cn.bm)
    # the rest of the deck the way sl_deck() places it on the console's sockets (the instruments, levers, yoke and the
    # pilot's seat; the previews don't exist yet when the console is built), in deck coordinates
    I4 = Matrix.Identity(4)
    def ks(a_, n_):
        return dict(ASSETS[a_].sockets).get(n_, I4) if a_ in ASSETS else I4    # (sk() is defined later)
    parts = [('SM_FlightDeck_PilotSeat', 'PilotSeat', I4), ('SM_FlightDeck_YokeColumn', 'YokePivot', I4),
             ('SM_FlightDeck_YokeWheel', 'YokePivot', ks('SM_FlightDeck_YokeColumn', 'Wheel')),
             ('SM_FlightDeck_CourseBallHousing', 'CourseBall', I4),
             ('SM_FlightDeck_DialFace_Speed', 'Dial_Speed', I4), ('SM_FlightDeck_DialFace_Fuel', 'Dial_Fuel', I4),
             ('SM_FlightDeck_DialFace_Hull', 'Slot_HullDial', I4), ('SM_FlightDeck_RadarScope', 'Slot_Radar', I4),
             ('SM_FlightDeck_RadarKnobPlate', 'RadarKnob', I4), ('SM_FlightDeck_AutoBase', 'Auto', I4),
             ('SM_FlightDeck_AutoCap_Off', 'Auto', I4), ('SM_FlightDeck_ThrottleQuadrant', 'Throttle', I4),
             ('SM_FlightDeck_ThrottleLever', 'Throttle', ks('SM_FlightDeck_ThrottleQuadrant', 'LeverPivot')),
             ('SM_Ctrl_LaunchKey_Base', 'LaunchKey', I4), ('SM_Ctrl_LaunchKey', 'LaunchKey', T(0, 0, 0.03) @ R(0, 0, -45)),
             ('SM_Ctrl_Toggle_Base', 'GyroToggle', I4), ('SM_Ctrl_Toggle_Arm', 'GyroToggle', T(0, 0, 0.025) @ R(0, 25, 0)),
             ('SM_Ctrl_SeatBeltPlate', 'SeatBeltPlate', I4), ('SM_FlightDeck_ThreatBar', 'ThreatBar', I4),
             ('SM_FlightDeck_CrewBar', 'CrewBar', I4), ('SM_FlightDeck_DoorAirPanel', 'DoorAirPanel', I4)]
    cs_ = dict(cn.sockets)
    dv, dp, n_occ = [], [], 0
    for a_, sn, off in parts:
        if a_ not in ASSETS or sn not in cs_ or ASSETS[a_].bm is None or not ASSETS[a_].bm.is_valid:
            print(f'F6D SELECTOR occluder missing: {a_} at {sn}')
            continue
        Md = cs_[sn] @ off
        b_ = ASSETS[a_].bm
        b_.verts.index_update()
        base = len(dv)
        dv += [Md @ v.co for v in b_.verts]
        dp += [[base + v.index for v in f.verts] for f in b_.faces]
        n_occ += 1
    deck_t = BVHTree.FromPolygons(dv, dp) if dp else None
    occ = [t_ for t_ in (mon_t, cn_t, deck_t) if t_ is not None]
    # the preflight controls' UseZones block the pilot's interaction trace (Visibility) like walls: the 1.25x round's
    # selector passed every sight line to its meshes, yet from the seat 93 of 125 rays hit the launch key's zone first
    zv, zp = [], []
    for sn in ZONE_SOCKETS:
        if sn in cs_:
            v_, f_ = _box_polys(cs_[sn], 0.12, 0.12, -0.05, 0.11, len(zv))
            zv += v_
            zp += f_
    zone_t = BVHTree.FromPolygons(zv, zp) if zp else None
    occ_aim = occ + ([zone_t] if zone_t else [])
    key_M = cs_.get('LaunchKey')
    key_fan = _zone_fan(key_M, 0.12, 0.12, -0.05, 0.11) if key_M else []
    key_t = BVHTree.FromPolygons(*_box_polys(key_M, 0.12, 0.12, -0.05, 0.11)) if key_M else None
    key_base = _aim_share(E, key_fan, key_t, [t_ for t_ in occ if t_ is not cn_t], skin=False) if key_M else 1.0
    scr = HCM @ dict(ASSETS['SM_FlightDeck_HullCamMonitor'].sockets)['Screen'].translation
    DS = Vector((22.10, 0, 0))
    side = [p - DS for p in f6_pane_samples(SF_S[-1][0], SP_OUT, 0.012)]
    front = [p - DS for k_ in ('Pilot', 'Copilot') for p in f6_pane_samples(PF_S, WS_PANES[k_], 0.03)]
    ds = (scr - E).normalized()
    SCRm = HCM @ dict(ASSETS['SM_FlightDeck_HullCamMonitor'].sockets)['Screen']
    screen = [SCRm @ Vector((0.0, SCR_W * MON_SCALE * u / 8, SCR_H * MON_SCALE * w / 6)) for u in range(-4, 5) for w in range(-3, 4)]
    if os.environ.get('F6D_SEL_FACE', '1') == '1':       # keep the pod off the whole cabinet face (knobs, plate), not just the screen
        screen += [SCRm @ Vector((-0.01, 0.95 * MON_W * MON_SCALE * u / 8, 0.95 * MON_H * MON_SCALE * w / 6))
                   for u in range(-4, 5) for w in range(-3, 4)]

    def frame(c):
        n_ = (E - c).normalized()
        up = (Vector((0, 0, 1)) - n_ * n_.z).normalized()
        return sock_xz(c, up, n_)
    cands = []
    for i in range(int(round((CB_X1 - CB_X0) / 0.01)) + 1):
        for j in range(0, 31):
            for k in range(5, int(os.environ.get('F6D_SEL_KMAX', '50'))):
                c = Vector((CB_X0 + 0.01 * i, CB_Y0 + 0.01 * j, top + 0.01 * k))
                if (c - E).length > 1.5:
                    continue
                ang = math.degrees((c - E).normalized().angle(ds))
                cands.append((ang + 40.0 * (c.z - top), c))
    cands.sort(key=lambda t: t[0])
    fails = {}
    best_aim = [0.0, None]
    for sc, c in cands:
        M = frame(c)
        ped, foot = _sel_pedestal(M, top)
        plate = [M @ Vector((x, y, z)) for x in (-SEL_H / 2, SEL_H / 2) for y in (-SEL_W / 2, SEL_W / 2) for z in (0.0, 0.004)]
        knob = [M @ Vector((SEL_KN + 0.036 * math.cos(math.radians(d)), 0.036 * math.sin(math.radians(d)), z))
                for d in range(-90, 271, 30) for z in (0.0, 0.03)]
        why = None
        if min(p.z for p in plate + knob) < top + 0.015:
            why = 'low'
        elif any(not (CB_X0 + 0.015 <= p.x <= CB_X1 - 0.015 and CB_Y0 + 0.015 <= p.y <= _cb_out(p.x, CB_TOP) - 0.015)
               for p in foot):
            why = 'footprint'
        elif min(_skin_clear(p) for p in ped) < 0.052 or min(_skin_clear(p) for p in plate + knob) < 0.03:
            why = 'skin'                            # the pod is console (LAYOUT CONSOLE: 5 cm); plate and knob 3 cm
        elif min(mon_t.find_nearest(p)[3] for p in ped + plate + knob) < 0.02:
            why = 'monitor'
        elif any(p.y < CB_Y0 + 0.005 and p.z < _slope_top(p.x) + 0.02 for p in ped + plate + knob):
            why = 'console'
        elif deck_t is not None and min(deck_t.find_nearest(p)[3] for p in ped + plate + knob) < 0.03:
            why = 'instruments'
        else:
            blocked = 0
            for p in _sel_points(M):
                d = p - E
                for t_ in occ:
                    if t_.ray_cast(E, d.normalized(), d.length - 0.006)[0] is not None:
                        blocked += 1
                        break
            for k_ in range(12):                     # a clear ring SEL_RING round the knob: the hand's (and the
                a_ = math.radians(30 * k_)          # interaction trace's) way in, past the launch key and levers
                p = M @ Vector((SEL_KN + SEL_RING * math.cos(a_), SEL_RING * math.sin(a_), 0.02))
                d = p - E
                if any(t_.ray_cast(E, d.normalized(), d.length)[0] is not None for t_ in (mon_t, deck_t) if t_ is not None):
                    blocked += 1
            if blocked:
                why = 'view'
            else:
                sel_t = BVHTree.FromPolygons(*_box_polys(M, 0.07, 0.07, 0.0, 0.06))
                aim = _aim_share(E, _zone_fan(M, 0.07, 0.07, 0.0, 0.06), sel_t, occ_aim)
                if aim < SEL_AIM:
                    why = 'aim'
                    if aim > best_aim[0]:
                        best_aim[:] = [aim, c.copy()]
        if why is None:
            b = bmesh.new()
            bmesh.ops.convex_hull(b, input=[b.verts.new(p) for p in ped])
            for v in [v for v in b.verts if not v.link_faces]:
                b.verts.remove(v)
            bmesh.ops.recalc_face_normals(b, faces=b.faces[:])
            pb = BVHTree.FromBMesh(b)
            pl = BVHTree.FromPolygons([M @ Vector((x, y, 0.03)) for x, y in        # the plate and knob, as a slab
                                       ((-SEL_H / 2, -SEL_W / 2), (SEL_H / 2, -SEL_W / 2), (SEL_H / 2, SEL_W / 2),
                                        (-SEL_H / 2, SEL_W / 2))], [(0, 1, 2, 3)])
            hid = sum(1 for p in side + front + screen for t_ in (pb, pl)
                      if t_.ray_cast(E, (p - E).normalized(), (p - E).length)[0] is not None)
            if hid:
                why = 'panes'
                b.free()
            elif key_M is not None:
                key_aim = _aim_share(E, key_fan, key_t, [pb, pl] + [t_ for t_ in occ if t_ is not cn_t], skin=False)
                if key_aim < key_base - 0.02:
                    why = 'key'
                    b.free()
        if why is None:
            v = c - E
            F6D['sel_view'] = (math.degrees(math.atan2(v.y, v.x)), math.degrees(math.atan2(v.z, v.xy.length)), v.length,
                               math.degrees(v.normalized().angle(ds)), c.z - top)
            F6D['sel_aim'] = (aim, key_aim if key_M is not None else None, key_base)
            print(f'F6D SELECTOR aim from PilotEye: {aim * 100:.0f} % of its UseZone fan (need {SEL_AIM * 100:.0f}; the '
                  f'UseZones of {", ".join(ZONE_SOCKETS)} block), the launch key\'s fan {key_aim * 100 if key_M else 0:.0f} % '
                  f'(without the selector {key_base * 100:.0f} %)')
            print(f'F6D SELECTOR placed: plate centre deck ({c.x * 100:.0f}, {c.y * 100:.0f}, {c.z * 100:.0f}), pedestal '
                  f'{(c.z - top) * 100:.0f} cm over the block top; from PilotEye {F6D["sel_view"][0]:.1f} deg left, '
                  f'{F6D["sel_view"][1]:.1f} deg, {v.length:.2f} m, {F6D["sel_view"][3]:.1f} deg from the screen centre; '
                  f'nearer places rejected: {fails}; sight lines checked against the monitor, the console and {n_occ} '
                  f'deck meshes')
            return M, b
        fails[why] = fails.get(why, 0) + 1
    raise RuntimeError(f'F6D SELECTOR: no place passes ({fails}); best aim {best_aim[0] * 100:.0f} % at {best_aim[1]}')


def _f6d_console():
    """The cheek block on SM_FlightDeck_Console (rebuilt in place) and its HullCamMonitor / HullCamSelector sockets."""
    cn = ASSETS['SM_FlightDeck_Console']
    print('F6D WALL deck x: ' + '  '.join(f'{x * 100:.0f}' for x in (-0.45, -0.40, -0.30, -0.20, -0.10, -0.05, 0.0)))
    for z in (0.0, 0.2, 0.4, 0.64, 0.8, 0.95, 1.05):
        print(f'F6D WALL z {z * 100:3.0f}: ' + '  '.join(f'{_deck_wall(x, z) * 100:.1f}'
                                                       for x in (-0.45, -0.40, -0.30, -0.20, -0.10, -0.05, 0.0)))
    global SEL_Z
    HCM, psi, tgt = _mon_solve()                                     # sets CB_TOP
    SEL_Z = min(0.52, CB_TOP - 0.05)
    cx, cy = (CB_X0 + CB_X1) / 2, (CB_Y0 + CB_Y1) / 2
    sx, sy = CB_X1 - CB_X0, CB_Y1 - CB_Y0
    I4 = Matrix.Identity(4)
    cn.add(_cb_squish(bm_xf(bm_box(sx, sy, CB_TOP, 0.01, 1), T(cx, cy, CB_TOP / 2))), 'PanelSlate', mat=I4)
    cn.add(_cb_squish(bm_xf(bm_box(sx - 0.04, sy - 0.04, CB_INSET, 0.002, 1), T(cx, cy, CB_TOP + CB_INSET / 2))),
           'WalnutVeneer', mat=I4)
    zs = 0.525 if CB_TOP >= 0.60 else CB_TOP - 0.035                 # the knee stripe (Z 50-55), carried round
    for b_, loc in ((bm_box(0.004, sy, 0.05), (CB_X0 - 0.002, cy, zs)), (bm_box(sx, 0.004, 0.05), (cx, CB_Y1 + 0.002, zs)),
                    (bm_box(0.004, sy, 0.05), (CB_X1 + 0.002, cy, zs))):
        cn.add(_cb_squish(bm_xf(b_, T(*loc))), 'ShuttleOrange', mat=I4)
    cn.col_hull([(x, y, z) for x in (CB_X0, CB_X1) for z in (0.0, CB_TOP) for y in (CB_Y0, _cb_out(x, z))])
    F6D['cb_out'] = {(x, z): _cb_out(x, z) for x in (CB_X0, CB_X1) for z in (0.0, CB_TOP)}
    cn.socket('HullCamMonitor', mat=HCM)
    sel, ped = _sel_solve(cn, HCM)
    cn.col_hull([tuple(v.co) for v in ped.verts])                   # (before add(), which frees the bmesh)
    cn.add(ped, 'PanelSlate', mat=I4)
    cn.socket('HullCamSelector', mat=sel)
    F6D['HCM'], F6D['SEL'], F6D['psi'], F6D['target'] = HCM, sel, psi, tgt
    o_ = F6D['cb_out']
    cn.note += (f' F6d (EVA_Brief section 23): a cheek block at the pilot\'s left end, deck X {CB_X0 * 100:.0f} to '
                f'{CB_X1 * 100:.0f}, Y +{CB_Y0 * 100:.0f} to the brief\'s +{CB_Y1 * 100:.0f} or 5 cm inside the shell where the '
                f'cone narrows (outboard face at +{o_[(CB_X0, 0.0)] * 100:.0f} / +{o_[(CB_X1, 0.0)] * 100:.0f} on the floor, '
                f'+{o_[(CB_X0, CB_TOP)] * 100:.0f} / +{o_[(CB_X1, CB_TOP)] * 100:.0f} at the top, aft / fore), floor to Z '
                f'{CB_TOP * 100:.0f}: Panel Slate, a walnut inset on top, the orange knee stripe carried round its aft, '
                f'outboard and fore faces; one more UCX (a hull of the block). Sockets HullCamMonitor (the monitor\'s '
                f'base on the inset, yawed {psi:.1f} deg to face PilotEye) and HullCamSelector (the selector plate on a Panel '
                f'Slate pedestal on the block top beside the screen, facing PilotEye: +Z out toward the pilot\'s eye, +X '
                f'up the plate; one more UCX, a hull of the pedestal).')
    cn.also = tuple(sorted(set(getattr(cn, 'also', ())) | {'F6d'}))


def _f6d_hull_sockets():
    """Camera sockets on the fin (TAIL, the boom) and the wingtips (PORT, STBD). Each socket is the camera base's frame
    with the aim built in (+X = the view, +Z = picture up)."""
    fn = ASSETS['SM_ShipExt_Fin']
    t15 = math.radians(15)
    lift = 0.08 * math.sin(t15) + 0.002                              # the plate's front edge just clear of the fin top
    fn.socket('HullCam_Tail', mat=m_on((1.20, 0, 5.80 + lift), (math.cos(t15), 0, -math.sin(t15)),
                                       (math.sin(t15), 0, math.cos(t15))))
    n_face, fe = F6D['fin_face']
    z_ = 5.70
    x_ = 0.0 + 0.20 * (z_ - 3.55) / 2.25
    fn.socket('HullCamBoom', mat=m_on((x_, 0, z_), (n_face.x, 0, n_face.y), (fe.x, 0, fe.y)))
    fn.note += (' F6d: sockets HullCam_Tail (channel 2 TAIL: on the top near the front corner, HF (120, 0, 580 + the '
                'fin\'s placement), aimed forward along the crown 15 deg down) and HullCamBoom (on the trailing edge at '
                'Z 570, +X out of the edge, +Z up it: SM_ShipExt_HullCamBoom, whose CamMount carries channel 1 DOOR).')
    fn.also = tuple(sorted(set(getattr(fn, 'also', ())) | {'F6d'}))
    wg = ASSETS['SM_ShipExt_Wing']
    pts = [v.co for v in wg.bm.verts if abs(v.co.y) > 4.25 and 1.55 <= v.co.x <= 1.95]
    tops = {}
    for sd in (1, -1):
        zz = [p.z for p in pts if p.y * sd > 0]
        tops[sd] = max(zz) if zz else 0.883
    F6D['wing_top'] = tops
    for sd, nm in ((1, 'Port'), (-1, 'Stbd')):
        u, i_ = math.radians(8), math.radians(10)
        X = Vector((math.cos(u) * math.cos(i_), -sd * math.cos(u) * math.sin(i_), math.sin(u)))
        Z = (Vector((0, 0, 1)) - X * X.z).normalized()
        lift = 0.08 * math.sin(u) + 0.002
        wg.socket(f'HullCam_{nm}', mat=m_on((1.78, sd * 4.40, tops[sd] + lift), X, Z))
    wg.note += (' F6d: sockets HullCam_Port / HullCam_Stbd (channels 3 PORT / 4 STBD: on the wingtip tops near the leading '
                'corner, about HF (178, -+440), aimed forward, 10 deg inboard, 8 deg up; +Z = picture up).')
    wg.also = tuple(sorted(set(getattr(wg, 'also', ())) | {'F6d'}))


def f6d_meshes():
    global SECTION
    SECTION = 'F6d'
    _f6d_suit_parts()
    _f6d_monitor()
    _f6d_camera()
    _f6d_console()
    _f6d_hull_sockets()
    for n_ in ('SM_FlightDeck_Console', 'SM_FlightDeck_HullCamMonitor'):    # --only HullVision re-exports just these two
        ASSETS[n_].also = tuple(getattr(ASSETS[n_], 'also', ())) + ('HullVision',)
    SECTION = 'Kit'


# ================================================================ post build: budgets and LAYOUT HULLCAM
def f6d_post_build():
    from mathutils.bvhtree import BVHTree
    for nm, a in ASSETS.items():
        if a.section != 'F6d' and 'F6d' not in getattr(a, 'also', ()):
            continue
        b = F6D_BUDGET.get(nm)
        flag = '' if b is None or a.tris <= b else '  OVER'
        print(f'F6D TRIS {nm}: {a.tris}' + (f' / {b}{flag}' if b else ''))
    DECK = T(22.10, 0, 0)                                           # deck -> ship frame S
    HCM = F6D['HCM']
    mon = ASSETS['SM_FlightDeck_HullCamMonitor'].obj.data
    E = EYE_S
    scr = DECK @ HCM @ dict(ASSETS['SM_FlightDeck_HullCamMonitor'].sockets)['Screen'].translation
    v = scr - E
    print(f'LAYOUT HULLCAM screen centre deck ({(scr.x - 22.10) * 100:.0f}, {scr.y * 100:.0f}, {scr.z * 100:.0f}) (brief about '
          f'(-22, 151, 80)); from PilotEye {math.degrees(math.atan2(v.y, v.x)):.1f} deg left, '
          f'{math.degrees(math.atan2(v.z, v.xy.length)):.1f} deg down/up, {v.length:.2f} m (brief 54 left, 20 down, 1.2 m); '
          f'cabinet yaw {F6D["psi"]:.1f} deg, block top Z {CB_TOP * 100:.0f}')

    def az_el(p):
        d = p - E
        return math.degrees(math.atan2(d.y, d.x)), math.degrees(math.atan2(d.z, d.xy.length))

    side = f6_pane_samples(SF_S[-1][0], SP_OUT)
    front = [p for k_ in ('Pilot', 'Copilot') for p in f6_pane_samples(PF_S, WS_PANES[k_], 0.02)]
    sa = [az_el(p) for p in side]
    print(f'LAYOUT HULLCAM the pilot\'s side pane from PilotEye spans {min(a for a, e in sa):.1f} to {max(a for a, e in sa):.1f} '
          f'deg left, {min(e for a, e in sa):.1f} to {max(e for a, e in sa):.1f} deg (brief 19-49 left, -16 to +12)')

    def occl(dz):
        M = DECK @ T(0, 0, dz) @ HCM
        vs = [M @ Vector(vv.co) for vv in mon.vertices]
        polys = [tuple(p.vertices) for p in mon.polygons]
        bvh = BVHTree.FromPolygons(vs, polys)
        hid = []
        for p in side:
            d = p - E
            h = bvh.ray_cast(E, d.normalized(), d.length)
            if h[0] is not None:
                hid.append(az_el(p))
        fr = 0
        for p in front:
            d = p - E
            if bvh.ray_cast(E, d.normalized(), d.length)[0] is not None:
                fr += 1
        if hid:
            w_ = max(a for a, e in hid) - min(a for a, e in hid)
            h_ = max(e for a, e in hid) - min(e for a, e in hid)
        else:
            w_ = h_ = 0.0
        frac = len(hid) / max(1, len(side)) * 100
        return w_, h_, frac, fr, len(hid)

    for dz in (0.0,):
        w_, h_, frac, fr, nh = occl(dz)
        tag = 'as built'
        res = 'PASS' if max(w_, h_) <= 3.0 and fr == 0 else 'FAIL'
        print(f'LAYOUT HULLCAM occlusion ({tag}): the cabinet hides {nh} side-pane samples ({frac:.1f} % of the pane), '
              f'a patch {w_:.1f} x {h_:.1f} deg (<= 3), and {fr} front-pane samples (must be 0): {res}')
    # the block and the cabinet against the cockpit skin (the walls with the cone clamp, the glass planes)
    def clearance(pts):
        worst, wp = 9.0, None
        for p in pts:
            d = _skin_clear(p)
            if d < worst:
                worst, wp = d, p
        return worst, wp
    blk = [Vector((x, y, z)) for x in (CB_X0, CB_X1) for z in (0.03, 0.30, CB_TOP) for y in (CB_Y0, _cb_out(x, z) + 0.004)]
    w_, wp = clearance(blk)
    print(f'LAYOUT HULLCAM cheek block clearance to the cockpit skin: {w_ * 100:.1f} cm (>= 5, the stripe 4 mm proud '
          f'included) at deck ({wp.x * 100:.0f}, {wp.y * 100:.0f}, {wp.z * 100:.0f}): {"PASS" if w_ >= 0.0495 - 0.004 else "FAIL"}')
    w_, wp = clearance([HCM @ Vector(vv.co) for vv in mon.vertices])
    print(f'LAYOUT HULLCAM monitor clearance to the cockpit skin: {w_ * 100:.1f} cm at deck ({wp.x * 100:.0f}, '
          f'{wp.y * 100:.0f}, {wp.z * 100:.0f})')
    # the swivel's base disc on the block top
    b = HCM.translation
    mr = 0.07 * MON_SCALE
    inside = (CB_X0 + mr <= b.x <= CB_X1 - mr) and (CB_Y0 + mr <= b.y <= _cb_out(b.x, CB_TOP) - mr)
    print(f'LAYOUT HULLCAM monitor base deck ({b.x * 100:.1f}, {b.y * 100:.1f}, {b.z * 100:.1f}): the r {mr * 100:.1f} disc '
          f'{"sits on" if inside else "OVERHANGS"} the block top')
    # the cameras: lens positions in HF (Unreal-handed) for the report
    fnm = T(0, 0, 0.10)
    sk_ = lambda a_, n_: dict(ASSETS[a_].sockets)[n_]
    for nm, M in (('2 TAIL', fnm @ sk_('SM_ShipExt_Fin', 'HullCam_Tail')),
                  ('1 DOOR', fnm @ sk_('SM_ShipExt_Fin', 'HullCamBoom') @ sk_('SM_ShipExt_HullCamBoom', 'CamMount')),
                  ('3 PORT', sk_('SM_ShipExt_Wing', 'HullCam_Port')), ('4 STBD', sk_('SM_ShipExt_Wing', 'HullCam_Stbd'))):
        L = M @ F6D['lens_local']
        p, x = L.translation, L.to_3x3().col[0]
        print(f'HULLCAM {nm}: lens at HF ({p.x * 100:.0f}, {-p.y * 100:.0f}, {p.z * 100:.0f}), view '
              f'{math.degrees(math.atan2(-x.y, x.x)):.0f} deg yaw (Unreal), {math.degrees(math.asin(max(-1, min(1, x.z)))):.0f} deg pitch')
    print(f'HULLCAM boom drops {F6D["boom_drop"]:.1f} deg below the fin edge normal; wing tops {F6D["wing_top"]}')


# ================================================================ previews
def f6_mat(name, hx, rough=0.5, metal=0.0):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        b.inputs['Base Color'].default_value = _hex_lin(hx)
        b.inputs['Roughness'].default_value = rough
        b.inputs['Metallic'].default_value = metal
    return m


def f6_colours(cell_name):
    """(body, trim, pair) preview materials for a player colour."""
    _, hx, tr, pa = next(p for p in PLAYER_SW if p[0] == cell_name)
    swd = {s[0]: s for s in SW}
    body = f6_mat('M_pv_Suit_' + cell_name, hx, 0.5)
    trim = f6_mat('M_pv_Trim_' + tr, swd[tr][1], swd[tr][2], swd[tr][3])
    pair = f6_mat('M_pv_Trim_' + pa, swd[pa][1], swd[pa][2], swd[pa][3])
    return body, trim, pair


def f6_band(cell_name):
    """(band, piping) swatch names of the indoor uniform's collar and cuffs (Review 1 fix 3)."""
    _, hx, tr, pa = next(p for p in PLAYER_SW if p[0] == cell_name)
    return ('CabinTeal', 'Ink') if cell_name == 'ShuttleOrange' else (None, tr)


def f6_paint(objs, cell_name, body_too=()):
    body, trim, pair = f6_colours(cell_name)
    swd = {s_[0]: s_ for s_ in SW}
    bnd, pip = f6_band(cell_name)
    band = body if bnd is None else f6_mat('M_pv_Trim_' + bnd, swd[bnd][1], swd[bnd][2], swd[bnd][3])
    piping = f6_mat('M_pv_Trim_' + pip, swd[pip][1], swd[pip][2], swd[pip][3])
    for o in objs:
        for slot in o.material_slots:
            nm = slot.material.name if slot.material else ''
            m = {'PlayerColour': body, 'PlayerTrim': trim, 'TetherPair': pair, 'UniformBand': band,
                 'UniformPiping': piping}.get(nm)
            if o in body_too:
                m = body
            if m is not None:
                slot.link = 'OBJECT'
                slot.material = m


def f6_suit(base, cell_name, number=1, tether=None, unsuited=False):
    """A crew stand-in with limbs (preview only; in game the body is the UE mannequin) wearing the F6d parts:
    feet at the base origin, facing +X. tether: a list of points (world) for a tether run from the backpack."""
    k = len(F6V.setdefault('_n', []))
    F6V['_n'].append(k)
    parts = [(bm_cyl(0.17, 0.56, 16, r2=0.15), 'ShuttleOrange', base @ T(0, 0, 1.20)),        # torso
             (bm_box(0.22, 0.34, 0.16, 0.05, 1), 'ShuttleOrange', base @ T(0, 0, 0.96)),        # hips
             (bm_cyl(0.065, 0.08, 10), 'ShuttleOrange', base @ T(0, 0, 1.51))]                  # neck
    for sy in (1, -1):
        parts += [(bm_cyl(0.085, 0.42, 12, r2=0.075), 'ShuttleOrange', base @ T(0, sy * 0.10, 0.72)),
                  (bm_cyl(0.07, 0.40, 12, r2=0.06), 'ShuttleOrange', base @ T(0, sy * 0.10, 0.32)),
                  (bm_sphere(0.075, 10, 6), 'ShuttleOrange', base @ T(0, sy * 0.24, 1.42))]
        sh, el, wr = Vector((0, sy * 0.25, 1.40)), Vector((0.03, sy * 0.27, 1.12)), Vector((0.08, sy * 0.26, 0.88))
        for p0, p1, r_ in ((sh, el, 0.062), (el, wr, 0.055)):
            m, L_ = along(p0, p1)
            parts.append((bm_cyl(r_, L_ + 0.04, 10), 'ShuttleOrange', base @ m))
    body = pv_mesh(f'pv_f6_body{k}', parts)
    os_ = [body]
    for sy, L in ((1, 'L'), (-1, 'R')):
        wr = Vector((0.08, sy * 0.26, 0.88))
        hx_ = Vector((0.20, 0, -1)).normalized()
        # (preview: the stand-in's forearm is fatter than the mannequin's, so the cuff is shown 1.3x round)
        os_.append(inst(f'SM_Suit_Glove_{L}', base @ m_on(wr, hx_, (0, sy, 0))) if not unsuited else
                   inst('SM_Uniform_Cuff', base @ m_on(wr + Vector((-0.05, 0, 0.12)) * 0.5, hx_, (0, sy, 0))
                        @ Matrix.Diagonal((1.0, 1.3, 1.3, 1.0))))
        if not unsuited:
            os_.append(inst(f'SM_Suit_Boot_{L}', base @ T(0, sy * 0.10, 0.121)))
            os_.append(inst('SM_Suit_KneePad', base @ T(0.07, sy * 0.10, 0.52)))
    if unsuited:
        os_.append(inst('SM_Uniform_Collar', base @ T(0, 0, 1.485) @ Matrix.Diagonal((1.12, 1.12, 1.0, 1.0))))
        head = pv_mesh(f'pv_f6_head{k}', [(bm_sphere(0.11, 14, 8), 'StationPanel', base @ T(0, 0, 1.64))]
                       + [(bm_box(0.24, 0.11, 0.10, 0.03, 1), 'PanelSlate', base @ T(0.04, sy * 0.10, 0.05)) for sy in (1, -1)])
        os_.append(head)
        f6_paint(os_, cell_name)
        body.material_slots[0].link = 'OBJECT'
        body.material_slots[0].material = f6_mat('M_pv_Uniform', 'FF7A2F', 0.5)        # the uniform stays Shuttle Orange
        return os_
    os_.append(inst('SM_Suit_Helmet', base @ T(0, 0, 1.62)))
    BP = base @ T(-0.16, 0, 1.30)
    os_.append(inst('SM_Suit_Backpack', BP))
    os_.append(ev_lens('SM_Suit_Beacon', BP @ esk('SM_Suit_Backpack', 'Beacon'), False))
    os_.append(inst(f'SM_Suit_Number_{number}', BP @ esk('SM_Suit_Backpack', 'Number')))
    CB = base @ T(0.15, 0, 1.28)
    os_.append(inst('SM_Suit_ChestBox', CB))
    os_.append(ev_lens('SM_Suit_ChestLamp', CB @ esk('SM_Suit_ChestBox', 'Lamp'), True))
    os_.append(inst('SM_Suit_Belt', base @ T(0, 0, 0.98)))
    for s_ in ('Number_L', 'Number_R'):
        os_.append(inst(f'SM_Suit_EarNumber_{number}', base @ T(0, 0, 1.62) @ esk('SM_Suit_Helmet', s_)))
    TP = BP @ esk('SM_Suit_Backpack', 'TetherPoint')
    os_.append(inst('SM_Tether_Hook', TP))
    if tether:
        pts = [TP.translation] + [Vector(p) for p in tether]
        for a_, b_ in zip(pts, pts[1:]):
            d_ = b_ - a_
            os_.append(inst('SM_Tether_Segment', T(*a_) @ d_.to_track_quat('X', 'Z').to_matrix().to_4x4()
                            @ Matrix.Diagonal((d_.length, 1, 1, 1))))
    f6_paint(os_, cell_name, body_too=(body,))
    return os_


def f6_group(key, objs):
    F6V.setdefault(key, []).extend(objs)


def f6d_previews():
    global F6C
    F6C = bpy.data.collections.new('PreviewF6d')
    scene.collection.children.link(F6C)
    F6C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    names = [p[0] for p in PLAYER_SW]
    # ---- the lineup area: three rows of the eight suits on Deep Space cards (front, back, side with tethers)
    for row, (yy, rz, cy_) in enumerate(((0.0, -90, 2.0), (20.0, -90, 18.0), (40.0, 180, 42.0))):
        o = pv_mesh(f'pv_f6_card{row}', [(bm_box(14.0, 0.1, 6.0), 'HullCream', T(F6X + 3.0, cy_, 1.5))])
        o.material_slots[0].link = 'OBJECT'
        o.material_slots[0].material = MAT_CARDS['DeepSpace']
        f6_group(f'row{row}', [o])
        for k, nm in enumerate(names):
            B = T(F6X + 0.85 * k, yy, 0) @ R(0, 0, rz)
            teth = None
            if row == 2:
                p0 = B @ Vector((-0.45, 0, 1.25))
                teth = [p0, B @ Vector((-0.9, 0.0, 0.7)), B @ Vector((-1.2, 0.0, 0.05))]
            f6_group(f'row{row}', f6_suit(B, nm, 1 + k % 2, tether=teth))
    # ---- close-ups: Jet Black and Moon White, front 3/4 and back
    for k, (nm, rz) in enumerate((('JetBlack', -60), ('MoonWhite', -60), ('JetBlack', 150), ('MoonWhite', 150))):
        f6_group('close', f6_suit(T(F6X + 0.9 * k, 60.0, 0) @ R(0, 0, rz), nm, 1 + k % 2))
    o = pv_mesh('pv_f6_card_close', [(bm_box(8.0, 0.1, 4.0), 'HullCream', T(F6X + 1.4, 61.5, 1.5))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS['HullCream']
    f6_group('close', [o])
    # ---- the uniform: the default four, unsuited, collar and cuffs in their colour, on the hold's cream wall colour
    for k, nm in enumerate(PLAYER_DEFAULT):
        f6_group('uniform', f6_suit(T(F6X + 0.75 * k, 80.0, 0) @ R(0, 0, -55), nm, unsuited=True))
    o = pv_mesh('pv_f6_card_uni', [(bm_box(6.0, 0.1, 4.0), 'HullCream', T(F6X + 1.2, 81.5, 1.5))])
    f6_group('uniform', [o])
    # ---- on the ship preview (SLM): the crown (sunlit), the shaded flank, the hold
    sun_ = bpy.data.objects.get('Sun')
    L = (sun_.matrix_world.to_3x3() @ Vector((0, 0, -1))) if sun_ else Vector((0.3, -0.5, -0.8))
    shade = 1 if L.y > 0 else -1                  # light travelling toward +Y leaves the +Y (port) flank in shade
    F6D['shade_side'] = shade
    for k, nm in enumerate(names):
        f6_group('crown', f6_suit(SLM @ T(5.6 + 0.8 * k, (0.25 if k % 2 else -0.25), SH_WALL + SH_OR) @ R(0, 0, 0), nm,
                                  1 + k % 2))
        f6_group('flank', f6_suit(SLM @ T(7.5 + 0.75 * k, shade * (SH_OR + 0.55), 0.70) @ R(0, 0, 90 * shade), nm,
                                  1 + k % 2))
        f6_group('hold', f6_suit(SLM @ T(3.0 + 0.9 * k, 1.15, 0.0) @ R(0, 0, -90), nm, 1 + k % 2))
    # ---- the four walkers for the feeds (the default colours), and the cameras and boom on the ship
    for nm, B, teth in ((PLAYER_DEFAULT[0], SLM @ T(-0.70, 0.60, 1.10) @ R(0, 0, 160), None),
                        (PLAYER_DEFAULT[1], SLM @ T(8.0, 0.30, SH_WALL + SH_OR), None),
                        (PLAYER_DEFAULT[2], SLM @ T(11.0, SH_OR + 0.55, 1.30) @ R(0, 0, 90), None),
                        (PLAYER_DEFAULT[3], SLM @ T(14.5, -(SH_OR + 0.55), 1.30) @ R(0, 0, -90), None)):
        f6_group('walkers', f6_suit(B, nm, 1, tether=teth))
    FN = SLM @ T(0, 0, 0.10)
    cams = {'2 TAIL': FN @ sk('SM_ShipExt_Fin', 'HullCam_Tail'), '3 PORT': SLM @ sk('SM_ShipExt_Wing', 'HullCam_Port'),
            '4 STBD': SLM @ sk('SM_ShipExt_Wing', 'HullCam_Stbd')}
    BM = FN @ sk('SM_ShipExt_Fin', 'HullCamBoom')
    f6_group('cams', [inst('SM_ShipExt_HullCamBoom', BM)])
    cams['1 DOOR'] = BM @ sk('SM_ShipExt_HullCamBoom', 'CamMount')
    for nm, M in cams.items():
        f6_group('cams', [inst('SM_ShipExt_HullCam', M)])
    F6D['cams'] = {k: cams[k] for k in ('1 DOOR', '2 TAIL', '3 PORT', '4 STBD')}
    # ---- the monitor, plate and knob on the SLM console
    CN = SL_EYES['console']
    MON = CN @ sk('SM_FlightDeck_Console', 'HullCamMonitor')
    F6D['mon_obj'] = inst('SM_FlightDeck_HullCamMonitor', MON)
    SEL = CN @ sk('SM_FlightDeck_Console', 'HullCamSelector')
    f6_group('deck', [F6D['mon_obj'], inst('SM_FlightDeck_HullCamPlate', SEL),
                      inst('SM_FlightDeck_RadarKnob', SEL @ sk('SM_FlightDeck_HullCamPlate', 'Knob') @ R(0, 0, 60))])
    F6D['MON'], F6D['SELW'] = MON, SEL
    _sel_scene_check(SEL)
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        F6C.objects.link(o)
    for k_, objs in F6V.items():
        if k_ == '_n':
            continue
        for o in objs:
            o.hide_render = True


def _sel_scene_check(SEL):
    """LAYOUT SELECTOR (cockpit walls review): in the placed preview, sight lines from PilotEye to the plate face (5 x 3),
    the five legends and the knob's pointer tip at each detent, against every preview mesh within 2 m of the eye but
    the plate and its knob. Must be 0 blocked. Also prints where the plate sits from the eye and how far it is."""
    from mathutils.bvhtree import BVHTree
    Ew = SL_EYES['pilot'].translation
    own = {'SM_FlightDeck_HullCamPlate'}
    dv, dp = [], []
    knob_near = None
    for o in list(PREVIEW.objects) + list(F6C.objects if F6C else []):
        if o.type != 'MESH' or o.data.name in own:
            continue
        if o.data.name == 'SM_FlightDeck_RadarKnob' and (o.matrix_world.translation - SEL.translation).length < 0.06:
            continue                                                    # the selector's own knob
        bb = [o.matrix_world @ Vector(c_) for c_ in o.bound_box]
        lo = Vector([min(q[i] for q in bb) for i in range(3)])
        hi = Vector([max(q[i] for q in bb) for i in range(3)])
        if all(lo[i] - 0.02 <= Ew[i] <= hi[i] + 0.02 for i in range(3)) or ((lo + hi) / 2 - Ew).length - (hi - lo).length / 2 > 2.0:
            continue
        base = len(dv)
        dv += [o.matrix_world @ v.co for v in o.data.vertices]
        dp += [[base + i for i in p_.vertices] for p_ in o.data.polygons]
    bvh = BVHTree.FromPolygons(dv, dp)
    pts = _sel_points(SEL, SEL_DEG + (-90,))           # F7a: and 5 NOSE
    bad = []
    for p in pts:
        d = p - Ew
        h = bvh.ray_cast(Ew, d.normalized(), d.length - 0.006)
        if h[0] is not None:
            bad.append(tuple(round(c, 2) for c in p))
    v = SEL.translation - Ew
    print(f'LAYOUT SELECTOR from PilotEye: {len(bad)} of {len(pts)} sight lines to the plate face, legends and pointer '
          f'tips blocked by the deck (must be 0); plate {math.degrees(math.atan2(v.y, v.x)):.1f} deg left, '
          f'{math.degrees(math.atan2(v.z, v.xy.length)):.1f} deg, {v.length * 100:.0f} cm from the eye (grab reach 200)'
          + (f'; blocked {bad[:4]}: FAIL' if bad else ': PASS'))


# ================================================================ renders 34 and 35
def f6d_renders():
    if os.environ.get('F6D_NORENDER'):
        return
    import numpy as np
    F6C.hide_render = False
    SLC.hide_render = False
    keep_slc = [(o, o.hide_render) for o in SLC.all_objects]
    depot = bpy.data.objects.get('pv_sl_depot')
    lights = []

    def lamp(loc, e=260, world=False):
        pl = bpy.data.lights.new(f'F6Lamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = _hex_lin('FFF6D8')[:3]
        pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po)
        po.location = tuple(Vector(loc) if world else SLM @ Vector(loc))
        lights.append(po)

    def show(keys, on):
        for k_ in keys:
            for o in F6V.get(k_, []):
                o.hide_render = not on

    def look(fname, loc, target, lens=35):
        shot(fname, tuple(loc), tuple(target), lens)

    def view_m(fname, M, hfov):
        """Render from a frame whose +X is the view and +Z the picture's up."""
        cam_d.sensor_fit = 'HORIZONTAL'
        cam_d.angle = math.radians(hfov)
        R3 = M.to_3x3().normalized()
        Mc = R3 @ Matrix(((0, 0, -1), (-1, 0, 0), (0, 1, 0)))
        cam.matrix_world = Matrix.Translation(M.translation) @ Mc.to_4x4()
        scene.render.filepath = os.path.join(OUT, 'Renders', fname)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        print('rendered', fname)

    def head(E, yaw, pitch):
        return E @ R(0, 0, yaw) @ R(0, -pitch, 0)

    # ---------------------------------------------------------------- 34: suit colours
    tiles = []
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    for o in SLC.all_objects:
        o.hide_render = True
    lamp((F6X + 3.0, -6.0, 4.0), 1500, True)
    lamp((F6X + 3.0, 26.0, 5.0), 1500, True)
    lamp((F6X + 3.0, 34.0, 4.0), 1500, True)
    lamp((F6X + 1.4, 54.0, 3.0), 500, True)
    lamp((F6X + 1.2, 74.0, 3.0), 500, True)
    for row, (loc, tgt) in enumerate((((F6X + 2.98, -6.9, 1.25), (F6X + 2.98, 0, 0.95)),          # front
                                      ((F6X + 2.98, 26.6, 2.9), (F6X + 2.98, 20.0, 0.95)),        # back, from above
                                      ((F6X + 3.35, 32.6, 1.3), (F6X + 3.35, 40.0, 0.90)))):      # side, tethers
        show([f'row{row}'], True)
        tiles.append(f'_f6s{len(tiles):02d}.png')
        look(tiles[-1], loc, tgt, 35)
        show([f'row{row}'], False)
    # the ship: crown (sunlit) from above and behind, the shaded flank, the hold
    for o, h_ in keep_slc:
        o.hide_render = h_
    if depot:
        depot.hide_render = True
    W = lambda v: SLM @ Vector(v)
    shade = F6D['shade_side']
    show(['crown'], True)
    tiles.append(f'_f6s{len(tiles):02d}.png')
    look(tiles[-1], W((-3.0, -6.0, 9.5)), W((8.4, 0, 3.7)), 30)
    show(['crown'], False)
    show(['flank'], True)
    tiles.append(f'_f6s{len(tiles):02d}.png')
    look(tiles[-1], W((10.1, shade * 13.0, 2.6)), W((10.1, shade * 2.4, 1.5)), 30)
    show(['flank'], False)
    for x_ in (2.0, 6.0, 10.0):
        lamp((x_, 0, 2.7), 150)
    show(['hold'], True)
    tiles.append(f'_f6s{len(tiles):02d}.png')
    look(tiles[-1], W((6.2, -1.6, 1.6)), W((6.2, 1.2, 1.0)), 16)
    show(['hold'], False)
    for o in SLC.all_objects:
        o.hide_render = True
    show(['close'], True)
    tiles.append(f'_f6s{len(tiles):02d}.png')
    look(tiles[-1], (F6X + 1.35, 55.6, 1.5), (F6X + 1.35, 60.0, 0.95), 30)
    show(['close'], False)
    show(['uniform'], True)
    tiles.append(f'_f6s{len(tiles):02d}.png')
    look(tiles[-1], (F6X + 1.1, 76.6, 1.55), (F6X + 1.1, 80.0, 1.2), 30)
    show(['uniform'], False)
    contact_sheet(tiles, 2, '34_SuitColours.png', '34_SuitColours_Gray.png')
    for o, h_ in keep_slc:
        o.hide_render = h_
    if depot:
        depot.hide_render = True

    # ---------------------------------------------------------------- the feeds (160 x 120, amber, posterized)
    lab_path = os.path.join(OUT, 'Textures', 'Icons', 'T_UI_HullCamLabels.png')
    lab = None
    if os.path.isfile(lab_path):
        li = bpy.data.images.load(lab_path)
        lab = np.array(li.pixels[:], dtype=np.float32).reshape(li.size[1], li.size[0], 4)[::-1]   # top-down
        bpy.data.images.remove(li)
    INK, AMB, STAR = [np.array(hex_srgb(h), dtype=np.float32) for h in ('1B1B1F', 'FFA530', 'FFF6D8')]

    def feed(raw, ch):
        """The screen material's look on a raw capture (display values): barrel, 5-step posterize through Ink, Scope
        Amber and Starlight, scanlines, the rounded edge, the channel label. Returns 120 x 160 x 3, top row first."""
        img = bpy.data.images.load(os.path.join(OUT, 'Renders', raw))
        a = np.array(img.pixels[:], dtype=np.float32).reshape(120, 160, 4)[::-1, :, :3]
        bpy.data.images.remove(img)
        os.remove(os.path.join(OUT, 'Renders', raw))
        vv, uu = np.mgrid[0:120, 0:160]
        u, v = (uu + 0.5) / 160, (vv + 0.5) / 120
        cu, cv = u - 0.5, v - 0.5
        k = 1 + 0.06 * 4 * (cu * cu + cv * cv)
        su, sv = 0.5 + cu * k, 0.5 + cv * k
        inb = (su >= 0) & (su < 1) & (sv >= 0) & (sv < 1)
        src = a[np.clip((sv * 120).astype(int), 0, 119), np.clip((su * 160).astype(int), 0, 159)]
        Lm = src @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
        s = np.minimum(np.floor(np.clip(Lm, 0, 1) * 5), 4) / 4
        t1 = np.clip(s / 0.5, 0, 1)[..., None]
        t2 = np.clip((s - 0.5) / 0.5, 0, 1)[..., None]
        col = np.where((s <= 0.5)[..., None], INK + (AMB - INK) * t1, AMB + (STAR - AMB) * t2)
        col = col * np.where((vv % 2 == 1)[..., None], 0.6, 1.0)
        if lab is not None:                      # on the glass: the undistorted UV, 2 label texels a feed pixel
            def lab_a(du, dv):
                lu = (u - du - 0.075) / 0.40
                lv = (v - dv - 0.075) / (8 / 120)
                m_ = (lu >= 0) & (lu < 1) & (lv >= 0) & (lv < 1)
                ly = np.clip(((ch + lv) / 5 * 80).astype(int), 0, 79)
                lx = np.clip((lu * 128).astype(int), 0, 127)
                return m_ & (lab[ly, lx, 3] > 0.5)
            col = np.where(lab_a(1 / 160, 1 / 120)[..., None], INK, col)       # the drop shadow
            col = np.where(lab_a(0.0, 0.0)[..., None], STAR, col)
        p = np.stack([(su - 0.5) * 4, (sv - 0.5) * 3], -1)
        q = np.abs(p) - np.array([1.5, 1.0])
        sdf = np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(np.max(q, -1), 0) - 0.5
        edge = np.clip(-sdf / 0.06, 0, 1)[..., None] * inb[..., None]
        return INK + (col - INK) * edge

    def save_rgb(arr_top, fname):
        h, w_ = arr_top.shape[:2]
        im = bpy.data.images.new(fname, w_, h, alpha=False)
        px = np.ones((h, w_, 4), dtype=np.float32)
        px[..., :3] = arr_top[::-1]
        im.pixels.foreach_set(px.ravel())
        im.filepath_raw = os.path.join(OUT, 'Renders', fname)
        im.file_format = 'PNG'
        im.save()
        return im

    show(['walkers', 'cams'], True)
    for o in F6V['cams']:
        o.hide_render = True                    # the camera's own body would sit in front of its lens
    feeds = {}
    scene.render.resolution_x, scene.render.resolution_y = 160, 120
    for ch, (nm, fov) in enumerate((('1 DOOR', 80), ('2 TAIL', 70), ('3 PORT', 70), ('4 STBD', 70)), start=1):
        Lm = F6D['cams'][nm] @ F6D['lens_local']
        raw = f'_f6raw{ch}.png'
        view_m(raw, Lm @ T(0.01, 0, 0), fov)
        feeds[nm] = feed(raw, ch)
    show(['cams'], True)
    # the monitor's screen in the previews: the 1 DOOR feed on an emissive material
    im = save_rgb(feeds['1 DOOR'], '_f6screen.png')
    sm_ = bpy.data.materials.new('M_pv_HullCamScreen')
    sm_.use_nodes = True
    nt = sm_.node_tree
    nt.nodes.clear()
    o_ = nt.nodes.new('ShaderNodeOutputMaterial')
    e_ = nt.nodes.new('ShaderNodeEmission')
    e_.inputs['Strength'].default_value = 1.6
    tx = nt.nodes.new('ShaderNodeTexImage')
    tx.image = im
    tx.interpolation = 'Closest'
    tx.image.colorspace_settings.name = 'sRGB'
    nt.links.new(tx.outputs['Color'], e_.inputs['Color'])
    nt.links.new(e_.outputs[0], o_.inputs['Surface'])
    mo = F6D['mon_obj']
    mo.material_slots[1].link = 'OBJECT'
    mo.material_slots[1].material = sm_

    # ---------------------------------------------------------------- 35: the cockpit, the cameras, the feeds
    tiles = []
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    lamp((18.8, 0, 2.7), 70)
    lamp((20.4, 0.0, 1.9), 25)
    lamp((21.2, 1.0, 1.6), 12)
    if depot:
        depot.hide_render = False
    show(['deck'], True)
    E = SL_EYES['pilot']
    for yaw, pitch, fov in ((0, 0, 90), (0, -8, 90), (45, -8, 90), (54, -20, 40)):
        tiles.append(f'_f6c{len(tiles):02d}.png')
        view_m(tiles[-1], head(E, yaw, pitch), fov)
    D = SLM @ Vector((18.3, -0.2, 1.62))                                      # from the cockpit door
    tiles.append(f'_f6c{len(tiles):02d}.png')
    look(tiles[-1], D, F6D['MON'].translation + Vector((0, 0, 0.15)), 20)
    S_ = F6D['SELW']
    tiles.append(f'_f6c{len(tiles):02d}.png')                                 # the selector, close
    look(tiles[-1], (S_ @ Vector((0.05, 0.10, 0.35))), S_.translation, 40)
    Mn = F6D['MON']
    tiles.append(f'_f6c{len(tiles):02d}.png')                                 # the monitor 3/4, close
    look(tiles[-1], Mn @ Vector((0.75, -0.45, 0.45)), Mn @ Vector((0.05, 0, 0.18)), 40)
    # the cameras close up
    for nm in ('1 DOOR', '2 TAIL', '3 PORT', '4 STBD'):
        M = F6D['cams'][nm]
        c = M @ Vector((0.05, 0, 0.12))
        side_ = M.to_3x3() @ Vector((0, 1, 0))
        up_ = M.to_3x3() @ Vector((0, 0, 1))
        fwd = M.to_3x3() @ Vector((1, 0, 0))
        tiles.append(f'_f6c{len(tiles):02d}.png')
        look(tiles[-1], c + fwd * 0.9 + side_ * 0.9 + up_ * 0.5, c, 30)
    tiles.append(f'_f6c{len(tiles):02d}.png')                                 # the boom and the tail camera, wider
    look(tiles[-1], W((-4.0, 4.5, 7.0)), W((-0.4, 0, 5.4)), 30)
    for nm in ('1 DOOR', '2 TAIL', '3 PORT', '4 STBD'):                       # the feeds, as the screen draws them
        ti = np.zeros((450, 800, 3), dtype=np.float32) + INK
        big = np.repeat(np.repeat(feeds[nm], 3, axis=0), 3, axis=1)
        ti[45:405, 160:640] = big
        tiles.append(f'_f6c{len(tiles):02d}.png')
        bpy.data.images.remove(save_rgb(ti, tiles[-1]))
    show(['deck', 'walkers', 'cams'], False)
    contact_sheet(tiles, 4, '35_HullCam.png', '35_HullCam_Gray.png')
    os.remove(os.path.join(OUT, 'Renders', '_f6screen.png'))
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    for o, h_ in keep_slc:
        o.hide_render = h_
    if depot:
        depot.hide_render = False
    SLC.hide_render = True
    F6C.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
