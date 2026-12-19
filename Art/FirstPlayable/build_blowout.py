"""Passenger stage 11 art: the rear door blowout and the rescue. Brief: Docs/Art/Brief_Stage11_Blowout.md (+ the sketch
Docs/Art/Stage11_Blowout_Sketch.png); style: Docs/ArtStyle.md "Blowout and rescue (stage 11)"; the tug: EVA_Brief.md
section 21.

  SM_SealWarn_DoorHousing, SM_SealWarn_DoorFace_Off / _On     the big SEAL WARNING lamp over the rear door (2a)
  SM_SealWarn_Tile_Off / _On, SM_SealWarn_TileBracket          the 1.5x annunciator tile on both CYCLE panels (2b)
  SM_Airlock_Lens_Red_OffInk                                   the REAR DOOR lens's blink-off state (2c)
  SM_GrabHandle                                                the hold-on handle, 24 placed (3)
  SM_LifeRing_Board, SM_LifeRing, SM_LifeRing_RopeDrum,
  SM_LifeRing_ReelPlate, SM_LifeRing_RopeSegment               the LIFE RING station, bay 300 starboard (4)
  SM_Float_Bubble                                              the complimentary bubble (5a)
  SM_FloatRing_Full / _Half / _Low / _Flat, SM_FloatRing_Whip  the worn float in four deflate stages, the beacon whip (5b, 5c)
  SM_RecoveryTug                                               Gopher Recovery Tug 7 with the butterfly net (EVA_Brief 21)

Not run on its own: build_first_playable.py exec's this file after build_lounge.py and calls blowout_meshes() before
its build loop, blowout_post_build() after it, blowout_previews() before the FBX export and blowout_renders() at the
end. `--only Blowout` exports this section and renders 42_Blowout.png (+ _Gray). BLOWOUT_NORENDER=1 skips the renders.

Frames. HF as build_ship.py (cm, +X nose, +Y starboard, +Z up, origin on the aft bulkhead's floor centre); Blender is
(x, -y, z) / 100. UE world = (HF Y, -400 - HF X, 35 + HF Z). Wall props: pivot on the wall, +X out of the wall, +Z up,
+Y = the reader's right; their face drawing frame is T(d, 0, 0) @ FACE['+X'] (x = reader's right, y = up, z = out).
"""

BO = {}                                        # shared data: placements, numbers for the checks
BOC = None
BO_BUDGET = {'SM_SealWarn_DoorHousing': 500, 'SM_SealWarn_DoorFace_Off': 400, 'SM_SealWarn_DoorFace_On': 400,
             'SM_SealWarn_Tile_Off': 250, 'SM_SealWarn_Tile_On': 250, 'SM_SealWarn_TileBracket': 80,
             'SM_Airlock_Lens_Red_OffInk': 100, 'SM_GrabHandle': 360,
             'SM_LifeRing_Board': 900, 'SM_LifeRing': 1100, 'SM_LifeRing_RopeDrum': 300, 'SM_LifeRing_ReelPlate': 40,
             'SM_LifeRing_RopeSegment': 80, 'SM_Float_Bubble': 900, 'SM_FloatRing_Full': 900, 'SM_FloatRing_Half': 900,
             'SM_FloatRing_Low': 900, 'SM_FloatRing_Flat': 900, 'SM_FloatRing_Whip': 60, 'SM_RecoveryTug': 2500}

# ---- placements (HF cm). Handles: (key, HF x, HF y, facing as an HF direction)
HANDLE_Z = 140.0
HANDLES = [('RearDoor_P', 15, -112, '+X'), ('RearDoor_S', 15, 112, '+X'),
           ('Rib200_P', 200, -188, '+Y'), ('Rib200_S', 200, 188, '-Y'), ('Rib400_P', 400, -188, '+Y'),
           ('Bay300_S', 385, 200, '-Y'), ('Rib600_P', 600, -188, '+Y'), ('Bay700_S', 615, 200, '-Y'),
           ('Rib800_P', 800, -188, '+Y'), ('Rib800_S', 800, 188, '-Y'), ('Rib1000_P', 1000, -188, '+Y'),
           ('Rib1000_S', 1000, 188, '-Y'), ('Bay1100_P', 1170, -200, '+Y'), ('Bay1100_S', 1170, 200, '-Y'),
           ('BhdAHold_P', 1200, -70, '-X'), ('BhdAHold_S', 1200, 70, '-X'),
           ('BhdACabin_P', 1225, -70, '+X'), ('BhdACabin_S', 1225, 70, '+X'),
           ('CabinAft_P', 1250, -200, '+Y'), ('CabinAft_S', 1250, 200, '-Y'),
           ('Rib1400_P', 1400, -188, '+Y'), ('Rib1400_S', 1400, 188, '-Y'),
           ('Rib1600_P', 1600, -188, '+Y'), ('Rib1600_S', 1600, 188, '-Y')]
FACING_YAW_B = {'+X': 0.0, '-X': 180.0, '+Y': -90.0, '-Y': 90.0}      # Blender yaw that turns +X to the HF facing
FACING_YAW_UE = {'+X': -90.0, '-X': 90.0, '+Y': 0.0, '-Y': 180.0}     # UE world yaw of the same facing
DOOR_LAMP = (15.0, 0.0, 262.0)                                         # the housing's back centre on the aft bulkhead
HOLD_PANEL = (40.0, -200.0, 133.0)                                     # the hold CYCLE panel actor (world (-200, -440, 168))
# the LIFE RING board: its pivot is where its standoffs meet the hold wall's arc (r 200 round HF (Y 0, Z 150)) at the
# board's centre height, so the brief's spot is the pivot itself; the board is pitched to the arc's tangent there
LR_PIVOT_Z = 208.0
LR_THETA = math.degrees(math.asin((LR_PIVOT_Z - 150.0) / 200.0))
LR_PIVOT = (300.0, 200.0 * math.cos(math.radians(LR_THETA)), LR_PIVOT_Z)
LR_REEL = (232.0, 200.0, 95.0)                                         # the reel's wall mount (axle out of the wall)
# ---- the LIFE RING board (board frame, m: +X out of the board, +Z up the board, pivot on the wall)
LR_W, LR_H, LR_T = 0.84, 1.12, 0.03
LR_SAG = 2.0 - math.sqrt(2.0 ** 2 - (LR_H / 2) ** 2)    # a flat 112 board on the r 200 arc: the ends touch, the middle
LR_F = LR_SAG + LR_T                                     # stands off by the sagitta (8 cm); the board's front plane
RING_R, RING_T = 0.26, 0.09                              # the thrown ring: tube centre r 26, tube r 9 (outer 35, inner 17)
RING_CV = -0.10                                          # the hung ring's centre on the board (v)
RING_X = LR_F + 0.01 + RING_T                            # the hung ring's plane (1 cm off the board)
HOOK_V = RING_CV + (RING_R - RING_T) - 0.018             # the hook bar under the ring's inner top
# ---- the float ring (wearer frame: +X forward, +Y the wearer's left, +Z up; pivot = the ring's centre)
FL_IN = 0.25                                             # the inner radius every stage keeps (clears the mannequin hips)
FL_STAGES = {'Full': 10.0, 'Half': 20.0, 'Low': 30.0, 'Flat': 40.0}   # the whip socket's lean back (deg)


def _frame(loc, X, Zhint):
    """Orthonormal socket/part frame: +X exactly X, +Z as close to Zhint as X allows."""
    X = Vector(X).normalized()
    Z = Vector(Zhint) - X * X.dot(Vector(Zhint))
    if Z.length < 1e-6:
        Z = X.orthogonal()
    return sock_xz(Vector(loc), X, Z.normalized())


def _wall_df(d=0.0):
    return T(d, 0, 0) @ FACE['+X']


def _bo_label(a, s, cap, sw, F, u, v, z, room, kmin=0.8, res=1):
    """Ink-style label centred at (u, v) on frame F, cap height kept, condensed sideways down to kmin to fit room;
    below that, shrunk evenly. Logs BLOWOUT LABEL."""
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
    BO.setdefault('labels', []).append((a.name, s, cap * f, k))


def _bo_asset(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    a.section = 'Blowout'
    return a


# ================================================================ 2a. the rear door lamp
def _bo_door_lamp():
    a = _bo_asset('SM_SealWarn_DoorHousing', 'SEAL WARNING door lamp housing (stage 11 brief 2a): a Panel Slate rounded box 72 W x 28 H x 8 deep (corner r 5, 1 cm chamfer) with a 1.5 chrome lip round the front and four chrome screw heads on it; a taped Hull Cream card 48 x 14 to the reader\'s right of it on the wall, 6 cm off the housing (two Regolith tape tabs): IF FLASHING, HOLD ON / (TO ANYTHING BOLTED DOWN) (cap 4.5 / 2.4, condensed to fit). Pivot = the housing\'s back centre on the wall, +X out of the wall into the hold, +Z up. Socket Face (the face pair\'s seat, 0.5 proud of the housing front, +X out). No collision (above head height).', nocol=True)
    a.add(bm_extrude(rrect(0.72, 0.28, 0.05, 3), 0.0, 0.08, cham=0.01, back=False), 'PanelSlate', mat=_wall_df())
    a.add(bm_rim(rrect(0.70, 0.26, 0.04, 3), rrect(0.67, 0.23, 0.025, 3), 0.076, 0.086), 'ChromeTrim', mat=_wall_df(),
          smooth_angle=50)
    for su in (-1, 1):
        for sv in (-1, 1):
            a.add(rivet(0.007, 4), 'ChromeTrim', mat=_wall_df() @ T(su * 0.3425, sv * 0.1175, 0.086))
    # Review 1 (E): the card 48 x 14, its near edge 6 cm off the housing (centre 66 out), cap 4.5 / 2.4 condensed to fit
    CC = _wall_df() @ T(0.66, 0.0, 0.001) @ R(0, 0, -2)
    a.add(bm_flat_polys([rect(-0.24, -0.07, 0.24, 0.07)], 0.0), 'HullCream', mat=CC)
    _bo_label(a, 'IF FLASHING, HOLD ON', 0.045, 'Ink', CC, 0, 0.018, 0.0015, 0.44, kmin=0.6)
    _bo_label(a, '(TO ANYTHING BOLTED DOWN)', 0.024, 'Ink', CC, 0, -0.045, 0.0015, 0.44, kmin=0.6)
    for cx_, g in ((-0.24, 25), (0.24, -25)):
        a.add(bm_flat_polys([rot2(rect(-0.011, -0.03, 0.011, 0.03), g, cx_, 0.0)], 0.0025), 'Regolith', mat=CC)
    a.socket('Face', (0.0805, 0, 0))

    # the face pair: a slate inset 66 x 22 carrying the triangle lens (side 16, an Ink "!" 3 mm proud) and the legend face
    tri = [(-y * 16 / 4.6, x * 16 / 4.6) for x, y in rtri(0.046, 0.004, 3)]     # rtri points +X: turned to point up
    LU, LV = -0.215, -0.006
    tri = [(LU + x, LV + y) for x, y in tri]
    ex = [[(LU + x * 0.008 * 16 / 4.6, LV + y * 0.008 * 16 / 4.6) for x, y in p] for p in EXCL_CM]
    for st in ('Off', 'On'):
        lit = st == 'On'
        lsw = 'HazardRed_Glow' if lit else 'Ink'
        ink = 'Ink' if lit else 'PanelSlate'
        f = _bo_asset(f'SM_SealWarn_DoorFace_{st}', f'SEAL WARNING door lamp face, {"lit: the triangle lens and the legend face Hazard Red glow on MI_Palette_Sign (it carries text), the letters and the \"!\" Ink" if lit else "off: the lens and the legend face Ink, the letters and the \"!\" Panel Slate (readable up close when dark)"}. A Panel Slate inset 66 x 22 (3.5 thick) with a rounded triangle lens (side 16, pointing up, 4 proud) at the left and the legend face 40 x 18 at the right: SEAL / WARNING (cap 6.5, condensed). Blinks 1 Hz for the 3 s warning, on-phase first; off after it. Pivot = the face\'s back centre (the housing socket Face), +X out, +Z up. No collision.', nocol=True)
        FF = _wall_df()
        f.add(bm_extrude(rrect(0.66, 0.22, 0.02, 3), 0.0, 0.0035, cham=0.001, back=False), 'PanelSlate', mat=FF)
        f.add(bm_extrude(tri, 0.0035, 0.0075, cham=0.0015, back=False), lsw, mat=FF)
        for p in ex:
            f.add(bm_extrude(p, 0.007, 0.0105), ink, mat=FF)
        f.add(bm_extrude(rrect(0.40, 0.18, 0.012, 2, 0.105, 0.0), 0.0035, 0.006, back=False), lsw, mat=FF)
        _bo_label(f, 'SEAL', 0.065, ink, FF, 0.105, 0.045, 0.008, 0.37)
        _bo_label(f, 'WARNING', 0.065, ink, FF, 0.105, -0.045, 0.008, 0.37)


# ================================================================ 2b. the CYCLE panel tile and its bracket
def _bo_tile():
    k = 1.5
    w, h = 0.13 * k, 0.055 * k
    for st in ('Off', 'On'):
        lens_sw = 'HazardRed_Glow' if st == 'On' else 'Ink'
        ink = 'Ink' if st == 'On' else 'PanelSlate'
        a = _bo_asset(f'SM_SealWarn_Tile_{st}', f'SEAL WARNING annunciator tile (stage 11 brief 2b): the docking tile recipe (dk_tile_set, mark tri, blink) at 1.5x, {w * 100:.1f} x {h * 100:.2f} cm; {"lit: Hazard Red glow on MI_Palette_Lamp, an Ink triangle mark and legend" if st == "On" else "off: an Ink lens (a blinking red lamp goes dark to Ink), the mark and legend Panel Slate"}. Blinks 1 Hz for the 3 s warning. Pivot = the tile seat centre, +Z out of the face, +X up (the kit\'s lens convention): the bracket\'s Tile socket. No collision.', nocol=True)
        a.add(bm_extrude(rrect(w, h, 0.006 * k, 2), -0.004 * k, 0.004 * k, cham=0.0015 * k, back=False), lens_sw, mat=HB_F)
        mx = -w / 2 + 0.014 * k
        a.add(bm_flat_polys([ngon(0.009 * k, 3, mx, -0.002 * k, rot=90)], 0.0075), ink, mat=HB_F)
        tw = w / 2 - 0.006 * k - (mx + 0.012 * k)
        tx = mx + 0.012 * k + tw / 2
        text(a, 'SEAL', 0.0115 * k, ink, HB_F, tx, 0.0095 * k, 0.0075, max_w=tw, res=1)
        text(a, 'WARNING', 0.0115 * k, ink, HB_F, tx, -0.0095 * k, 0.0075, max_w=tw, res=1)
    # the bracket: built in the CYCLE panel's own frame (pivot = the panel's back plate centre on the wall), so it
    # goes at the panel actor's transform; two slate straps hook over the back plate's top edge (Z +18, front X 3)
    cp = ASSETS['SM_Airlock_CyclePanel']
    top = max(v.co.z for v in cp.bm.verts)
    TZ = top + 0.07
    BO['tile_z'] = (top, TZ)
    b = _bo_asset('SM_SealWarn_TileBracket', f'SEAL WARNING tile bracket (stage 11 brief 2b): a Panel Slate frame 22 x 10.5 x 2 with a chrome lip round the tile seat, on two slate straps that hook over the CYCLE panel\'s back plate top edge (bolted on later, cut-corner kit), clear of the taped PATIENCE card: the straps hook over the plate\'s top corners, 12.5 cm either side of centre, on a cross bar under the frame. Built in the CYCLE panel\'s frame: pivot = the panel\'s back plate centre on the wall, +X out of the wall, +Z up: place it at the SM_Airlock_CyclePanel actor\'s own transform (both panels). The tile centre is {TZ * 100:.1f} cm above that pivot, 7 cm over the panel\'s highest point (the card, {top * 100:.1f}). Socket Tile (the tile seat: +Z out, +X up). No collision.', nocol=True)
    fz0, fz1 = 0.012, 0.026
    b.add(bm_extrude(rrect(0.22, 0.105, 0.012, 1, 0, TZ), fz0, fz1, back=False), 'PanelSlate', mat=_wall_df())
    b.add(bm_rim(rrect(0.215, 0.10, 0.01, 1, 0, TZ), rrect(0.200, 0.085, 0.006, 1, 0, TZ), fz1 - 0.002, fz1 + 0.003),
          'ChromeTrim', mat=_wall_df())
    # Review 1 (D): the tabs hook over the back plate's top corners (12.5 cm out, clear of the taped card's ends at
    # 8.5), on a slate cross bar under the frame
    zb = TZ - 0.0525
    b.add(bm_box(0.008, 0.268, 0.018), 'PanelSlate', (0.016, 0, zb + 0.009))
    for su in (-1, 1):
        prof = [(0.012, zb + 0.018), (0.020, zb + 0.018), (0.020, 0.188), (0.037, 0.188), (0.037, 0.165),
                (0.032, 0.165), (0.032, 0.183), (0.012, 0.183)]
        b.add(bm_profile_y(prof, su * 0.125 - 0.009, su * 0.125 + 0.009), 'PanelSlate')
    b.socket('Tile', mat=sock_xz((fz1 + 0.004, 0, TZ), (0, 0, 1), (1, 0, 0)))


# ================================================================ 2c. the REAR DOOR lens's blink-off
def _bo_lens_offink():
    a = _bo_asset('SM_Airlock_Lens_Red_OffInk', 'Airlock lamp, the Hazard Red rounded triangle (side 4.6) with its body on Ink: the off phase of the 1 Hz blink only (a blinking red lamp goes dark to Ink); the steady off stays SM_Airlock_Lens_Red_Off (Panel Slate). The "!" 2 mm proud in Panel Slate so it still reads dark-on-dark. Pivot = the seat centre, +Z out of the face, +X up. No collision.', nocol=True)
    a.add(bm_extrude(rtri(0.046, 0.004, 3), -0.007, 0.003, cham=0.003, back=False), 'Ink')
    for p in [[(x * 0.008, y * 0.008) for x, y in p] for p in EXCL_CM]:
        a.add(bm_extrude(p, 0.0025, 0.005), 'PanelSlate', mat=HB_F)


# ================================================================ 3. the grab handle
def _bo_handle():
    a = _bo_asset('SM_GrabHandle', 'Grab handle (stage 11 brief 3): a 60s bus grab bar: a Panel Slate backing plate 10 W x 46 H x 1.5 (corner r 4, chamfer 0.5) with two chrome screw heads; a chrome loop (r 2.2, 10 sides) on two round standoffs 36 apart (Z -18 / +18) bending (r 4) into the grip bar 8 out from the wall; a Hi-Vis Yellow rubber sleeve r 2.6 over the middle 24 with three Ink grooves. Pivot = the plate\'s back centre on the wall, +X out of the wall, +Z up. Sockets UsePoint (the sleeve centre, +X out), Hand_R (the sleeve centre, +Z along the bar), Anchor (the plate centre on the wall). UCX: one box round the loop and plate, 11 deep x 10 x 46.')
    a.add(bm_extrude(rrect(0.10, 0.46, 0.04, 2), 0.0, 0.015, cham=0.005, back=False), 'PanelSlate', mat=_wall_df())
    for sv in (-1, 1):
        a.add(rivet(0.008, 5), 'ChromeTrim', mat=_wall_df() @ T(0, sv * 0.205, 0.015))
    BX = 0.08
    lo = [(0.006, -0.18), (0.04, -0.18), (0.04 + 0.04 * math.cos(math.radians(-45)), -0.14 + 0.04 * math.sin(math.radians(-45))),
          (BX, -0.14), (BX, -0.115)]
    for sz in (1, -1):
        pts = [(x, 0, sz * z) for x, z in lo]
        a.add(tube3d(pts, 0.022, 8), 'ChromeTrim', smooth_angle=60)
    a.add(bm_cyl(0.026, 0.24, 12), 'HiVisYellow', (BX, 0, 0), smooth_angle=60)
    for z_ in (-0.06, 0.0, 0.06):
        a.add(lathe_wind([(0.0263, z_ - 0.002), (0.0263, z_ + 0.002)], 10), 'Ink', mat=T(BX, 0, 0), smooth_angle=60)
    a.socket('UsePoint', (BX, 0, 0))
    a.socket('Hand_R', (BX, 0, 0))
    a.socket('Anchor', (0, 0, 0))
    a.col((0.11, 0.10, 0.46), (0.055, 0, 0))


# ================================================================ 4. the LIFE RING station
def _bo_wall_x(v):
    """The hold wall's arc (r 200) in the board frame: its distance out from the pivot plane at height v (m)."""
    return 2.0 - math.sqrt(2.0 ** 2 - v * v)


def _bo_board():
    a = _bo_asset('SM_LifeRing_Board', f'LIFE RING board (stage 11 brief 4a): a Panel Slate board 84 W x 112 H x 3 (corner r 6, 1 cm chamfer) with a 1.5 chrome lip; a Hull Cream header 80 x 23 at the top: LIFE RING (Ink, cap 8) / IN CASE OF PASSENGER (Ink, cap 3.2); a chrome J-hook from a round boss r 4: a bar r 1.8 out 22 from the board and turned up 6 (22, not 14: the ring\'s 18 cm tube must sit inside the J), set {HOOK_V * 100:.1f} cm above the board centre so the hung ring (centre {RING_CV * 100:.0f}) clears the header (at +28 the ring would hide half of it); a Hull Cream halo 1 mm proud where the ring hangs (the ring\'s face-on outline grown 1.2 cm: an empty hook shows where it goes); two slate standoff rails behind it that fit the hold wall\'s r 200 arc: a flat board on the arc touches it at its ends and stands {LR_SAG * 100:.1f} cm off it in the middle. Pivot = the rails\' back at the board\'s centre height, on the wall (the brief\'s spot HF (300, +191, 208)), +X out of the wall (the board is {LR_F * 100:.1f} cm out at its centre), +Z up the board: pitch the actor {LR_THETA:.1f} deg so it lies on the wall\'s tangent. Sockets Hook (the hook\'s seat: the ring\'s HookPoint goes here; +X out, +Z up), UsePoint (the hung ring\'s centre). UCX: one box round the board.')
    DF = _wall_df()
    a.add(bm_extrude(rrect(LR_W, LR_H, 0.06, 3), LR_SAG, LR_F, cham=0.01, back=False), 'PanelSlate', mat=DF)
    a.add(bm_rim(rrect(LR_W - 0.02, LR_H - 0.02, 0.05, 3), rrect(LR_W - 0.05, LR_H - 0.05, 0.035, 3), LR_F - 0.004, LR_F + 0.0025),
          'ChromeTrim', mat=DF, smooth_angle=50)
    hv = LR_H / 2 - 0.125
    a.add(bm_extrude(rrect(0.78, 0.23, 0.012, 2, 0, hv), LR_F, LR_F + 0.003, back=False), 'HullCream', mat=DF)
    text(a, 'LIFE RING', 0.08, 'Ink', DF, 0, hv + 0.035, LR_F + 0.005, max_w=0.72, res=1)
    text(a, 'IN CASE OF PASSENGER', 0.032, 'Ink', DF, 0, hv - 0.068, LR_F + 0.005, max_w=0.72, res=1)
    # the halo: the hung ring's face-on outline grown 1.2 cm
    ro, ri = RING_R + RING_T + 0.012, RING_R - RING_T - 0.012
    o_ = arc_pts(0, RING_CV, ro, 0, 360, 32)
    i_ = arc_pts(0, RING_CV, ri, 0, 360, 32)
    a.add(strip_flat(o_, i_, LR_F + 0.0015), 'HullCream', mat=DF)
    # the J-hook
    a.add(lathe_wind([(0.04, 0.0), (0.04, 0.012), (0.03, 0.018), (0.0, 0.018)], 12), 'ChromeTrim',
          mat=T(LR_F, 0, HOOK_V) @ R(0, 90, 0), smooth_angle=50)
    tip = LR_F + 0.22
    hook = [(LR_F + 0.01, 0, HOOK_V), (tip - 0.02, 0, HOOK_V), (tip - 0.006, 0, HOOK_V + 0.008), (tip, 0, HOOK_V + 0.025),
            (tip, 0, HOOK_V + 0.06)]
    a.add(tube3d(hook, 0.018, 8), 'ChromeTrim', smooth_angle=60)
    # the standoff rails on the arc
    vs = [-0.50 + 0.125 * k for k in range(9)]
    for su in (-1, 1):
        prof = [(_bo_wall_x(v) + 0.001, v) for v in vs] + [(LR_SAG + 0.002, vs[-1]), (LR_SAG + 0.002, vs[0])]
        a.add(bm_profile_y(prof, su * 0.30 - 0.02, su * 0.30 + 0.02), 'PanelSlate')
    a.socket('Hook', (RING_X, 0, HOOK_V + 0.018))
    a.socket('UsePoint', (RING_X, 0, RING_CV))
    a.col((LR_T, LR_W, LR_H), (LR_SAG + LR_T / 2, 0, 0))
    BO['board_hook'] = (HOOK_V, RING_CV, RING_X)


def _bo_partial_torus(R_, r, a0, a1, nu, nv=8):
    """An open torus section from angle a0 to a1 (deg), ring in XY."""
    rows = []
    for i in range(nu + 1):
        a = math.radians(a0 + (a1 - a0) * i / nu)
        rows.append([Vector(((R_ + r * math.cos(2 * math.pi * j / nv)) * math.cos(a),
                             (R_ + r * math.cos(2 * math.pi * j / nv)) * math.sin(a), r * math.sin(2 * math.pi * j / nv)))
                     for j in range(nv)])
    return orient(bm_tris(qstrip(rows, closed=True)), lambda c: Vector((c.x, c.y, 0)).normalized() * -R_ + c)


def _bo_ring():
    a = _bo_asset('SM_LifeRing', 'The thrown LIFE RING (stage 11 brief 4b, ALifeRing, 2 kg): a Hi-Vis Yellow torus, outer r 35 (tube r 9, 24 x 8, smooth), four Panel Slate wraps 6 wide at 0 / 90 / 180 / 270 deg (the brief\'s sockets sit on the 0, 90 and 270 deg wraps, so the wraps are at the four points; the classic ring-buoy look), a Hull Cream grab line (r 1.5, 6 sides) in four swags round the outside between the wraps, sagging 5. No text. Pivot = the ring\'s centre, +Z along its axis, +X "up" when it hangs. Sockets HookPoint (the inner top (+17, 0, 0); +X along the axis, +Z = ring +X: it matches the board\'s Hook socket), RopePoint (the 0 deg wrap\'s outside, +X out radially), Hand_R (the 270 deg wrap), Hand_L (the 90 deg wrap) (+X out radially, +Z along the axis), Catch (the centre). UCX: a 16-sided disc r 35 x 18 (convex: it bounces and lies flat).')
    a.add(bm_torus(RING_R, RING_T, 24, 8), 'HiVisYellow', smooth_angle=80)
    half = math.degrees(0.03 / RING_R)
    for k in range(4):
        a.add(_bo_partial_torus(RING_R, RING_T + 0.003, 90 * k - half, 90 * k + half, 2), 'PanelSlate', smooth_angle=80)
    ro = RING_R + RING_T + 0.004
    for k in range(4):
        a0, a1 = 90 * k + half, 90 * (k + 1) - half
        pts = []
        for i in range(7):
            t = i / 6
            g = math.radians(a0 + (a1 - a0) * t)
            rr = ro + 0.05 * math.sin(math.pi * t)
            pts.append((rr * math.cos(g), rr * math.sin(g), 0.0))
        a.add(tube3d(pts, 0.015, 6), 'HullCream', smooth_angle=60)
    a.socket('HookPoint', mat=sock_xz((RING_R - RING_T, 0, 0), (0, 0, 1), (1, 0, 0)))
    a.socket('RopePoint', (RING_R + RING_T + 0.003, 0, 0))
    a.socket('Hand_R', mat=sock_xz((0, -RING_R, 0), (0, -1, 0), (0, 0, 1)))
    a.socket('Hand_L', mat=sock_xz((0, RING_R, 0), (0, 1, 0), (0, 0, 1)))
    a.socket('Catch', (0, 0, 0))
    ro_ = RING_R + RING_T
    a.col_hull([(ro_ * math.cos(2 * math.pi * k / 16), ro_ * math.sin(2 * math.pi * k / 16), s * RING_T)
                for k in range(16) for s in (-1, 1)])


def _bo_reel_parts():
    dr = _bo_asset('SM_LifeRing_RopeDrum', 'LIFE RING reel drum (stage 11 brief 4c): SM_TetherReel_Drum\'s build (the wound rope r 17 x 18 between the flanges as six twisted bands, an Ink hub r 5) with the bands Hull Cream and Panel Slate (the ring rope). Pivot = the reel body pivot (attach at the same transform), spins about +X: one turn per 107 cm of rope. No collision.', nocol=True)
    rings = []
    for i, x_ in enumerate((0.035, 0.125, 0.205)):
        tw = math.radians(30 * i)
        rings.append([Vector((x_, 0.17 * math.cos(2 * math.pi * k / 24 + tw), 0.17 * math.sin(2 * math.pi * k / 24 + tw))) for k in range(24)])
    for k in range(24):
        q = [[rings[i][k], rings[i][(k + 1) % 24], rings[i + 1][(k + 1) % 24], rings[i + 1][k]] for i in range(2)]
        dr.add(orient(bm_tris(q), lambda c: Vector((0, c.y, c.z))), 'HullCream' if (k // 4) % 2 == 0 else 'PanelSlate',
               mat=Matrix.Identity(4))
    dr.add(bm_disc(0.05, 12), 'Ink', mat=T(0.2215, 0, 0) @ R(0, 90, 0))
    pl = _bo_asset('SM_LifeRing_ReelPlate', 'LIFE RING reel plate (stage 11 brief 4c): an Ink life-ring pictogram (ring outline outer r 1.8, stroke 0.6, four wrap ticks) on a Hull Cream plate 5 x 6, at the reel body\'s Number socket (the tether reels\' number plate seat). Pivot = the plate centre, +X out of the face, +Z up. No collision.', nocol=True)
    pl.add(bm_flat_polys([rect(-0.025, -0.03, 0.025, 0.03)], 0.0), 'HullCream', mat=FACE['+X'])
    # Review 1 (C): an Ink ring outline (outer r 1.8, stroke 0.6) with four short wrap ticks, no text
    pl.add(strip_flat(arc_pts(0, 0, 0.018, 0, 360, 16), arc_pts(0, 0, 0.012, 0, 360, 16), 0.0015), 'Ink', mat=FACE['+X'])
    for g in (45, 135, 225, 315):
        pl.add(bm_flat_polys([rot2(rect(0.009, -0.0015, 0.021, 0.0015), g, 0.0, 0.0)], 0.0016), 'Ink', mat=FACE['+X'])
    sg = _bo_asset('SM_LifeRing_RopeSegment', 'LIFE RING rope segment (stage 11 brief 4d): SM_Tether_Segment\'s build exactly (one metre along +X, 10-sided tube r 2.0, the two-tone twist as stepped halves turning 72 deg every 25 cm) in Hull Cream and Panel Slate on one MI_Palette slot (never orange: orange-and-cream is the suit tether). Pivot at the start (the hose tether pattern, EHoseMeshAxis::X). Open ends. No collision.', nocol=True)
    for i in range(4):
        rows = [[Vector((x_, 0.02 * math.cos(2 * math.pi * k / 10), 0.02 * math.sin(2 * math.pi * k / 10))) for k in range(10)]
                for x_ in (0.25 * i, 0.25 * (i + 1))]
        for k in range(10):
            q = [rows[0][k], rows[0][(k + 1) % 10], rows[1][(k + 1) % 10], rows[1][k]]
            sg.add(orient(bm_tris([q]), lambda c: Vector((0, c.y, c.z))), 'HullCream' if (k + 2 * i) % 10 < 5 else 'PanelSlate',
                   mat=Matrix.Identity(4), smooth_angle=60)


# ================================================================ 5a. the bubble
def _bo_bubble():
    a = _bo_asset('SM_Float_Bubble', 'The complimentary bubble (stage 11 brief 5a): a sphere r 22 (24 x 12) on MATERIAL SLOT 1 (M_Windshield_Glass: vertex alpha 0, two curved glint strips upper left at vertex alpha 1, as the suit helmet); a Shuttle Orange collar at the base (r 12-20, 7 tall) with a Hull Cream band 2 wide round its middle; a lumpy Hull Cream party-balloon knot r 3, 3 tall, with two little tails at the crown. A round ball, never the crew helmet\'s egg: no ear discs, no tanks. Pivot = the bubble\'s centre on the head (attach at HelmetSocket on head), +X forward, +Z up. Socket HatTop (stage 9 brief 6: the top centre, Z +20, +X forward, level: a hat rides there while the bubble is on). No collision; owner-no-see.', nocol=True)
    a.mats = [MAT, MAT_GLASS]
    r = 0.22
    a.add(bm_sphere(r, 24, 12), None, mat_index=1, smooth_angle=80)
    f0 = len(a.bm.faces)
    for th0, th1, ph0, ph1 in ((30, 38, 110, 162), (46, 51, 118, 146)):          # upper left as seen from the front (+X)
        rows = []
        for th in (th0, th1):
            row = []
            for k in range(7):
                ph = math.radians(ph0 + (ph1 - ph0) * k / 6 - 180 + 90)
                t_ = math.radians(th)
                row.append(Vector((1.006 * r * math.sin(t_) * math.cos(ph), 1.006 * r * math.sin(t_) * math.sin(ph),
                                   1.006 * r * math.cos(t_))))
            rows.append(row)
        a.add(orient(bm_tris(qstrip(rows)), lambda c: c), None, mat_index=1)
    glint_mark(a, f0)
    z0, z1 = -0.235, -0.165
    a.add(lathe_wind([(0.12, z0), (0.195, z0 + 0.004), (0.205, (z0 + z1) / 2), (0.195, z1 - 0.004), (0.12, z1)], 16),
          'ShuttleOrange', smooth_angle=60)
    zm = (z0 + z1) / 2
    a.add(lathe_wind([(0.2075, zm - 0.01), (0.2075, zm + 0.01)], 16), 'HullCream', smooth_angle=60)
    # the knot: three lumps and two tails at the crown
    a.add(bm_sphere(0.022, 8, 5), 'HullCream', mat=T(0, 0, r + 0.012) @ Matrix.Diagonal((1.0, 1.0, 0.75, 1)))
    a.add(bm_sphere(0.016, 6, 4), 'HullCream', mat=T(0.008, 0.006, r + 0.028))
    a.add(bm_cyl(0.012, 0.016, 6, r2=0.006), 'HullCream', (0, 0, r + 0.0))
    for g in (30, 150):
        p0 = Vector((0, 0, r + 0.03))
        d = Vector((math.cos(math.radians(g)), math.sin(math.radians(g)), 0.6)).normalized()
        a.add(tube3d([p0, p0 + d * 0.025, p0 + d * 0.045 + Vector((0, 0, -0.01))], 0.004, 4), 'HullCream', smooth_angle=60)
    a.socket('HatTop', (0, 0, 0.20))              # stage 9 (Brief_Stage9_Lever.md 6): the hat rides on the glass, its knot in the crown


# ================================================================ 5b, 5c. the float ring stages and the whip
def _fl_shape(stage):
    """Per-angle section of a stage: centre radius, z, radial and vertical half-axes, section tilt (deg, + = outer edge
    down). phi in radians, 0 = the front (+X)."""
    def full(phi):
        r = 0.13
        return FL_IN + r, 0.0, r, r, 0.0

    def half(phi):
        c = math.cos(phi)
        dent = 0.022 * (math.exp(-((phi - math.radians(55)) / 0.30) ** 2) + math.exp(-((phi + math.radians(120)) / 0.30) ** 2))
        r = 0.10 - dent
        return FL_IN + 0.10, -0.04 * max(0.0, c) ** 2, r * 1.05, r * 0.95, 6.0 * max(0.0, c)

    def low(phi):
        # Review 1 (A): round in plan; the front third drops 6 and slims to r 6, the back rides up 3 at r 7; one soft
        # crease across the tube at the front (one row pinched, so it is two facets wide; 30 deg right of the badge)
        c = math.cos(phi)
        w = min(1.0, max(0.0, (c - 0.5) / 0.5))
        w = w * w * (3 - 2 * w)
        crease = 1.0 if abs(((phi + math.pi) % (2 * math.pi)) - math.pi + math.radians(30)) < 1e-3 else 0.0   # right of the badge
        r = 0.07 - 0.01 * w
        return (FL_IN + 0.07, -0.06 * w + 0.03 * max(0.0, -c) ** 2, r * (1.0 + 0.12 * crease), r * (1.0 - 0.30 * crease),
                8.0 * w)

    def flat(phi):
        # Review 1 (B): no twist. Round in plan, the whole hoop tilted front-down (front 15 below the back), the tube
        # flattened to 14 x 3 with its outer edge drooping 15 deg, and a slow wave along the outer edge (4 crests, 2 high)
        c = math.cos(phi)
        return (FL_IN + 0.07, -0.02 - 0.075 * c, 0.07, 0.015, 15.0, 0.01 * (1.0 + math.sin(4 * phi)))
    return {'Full': full, 'Half': half, 'Low': low, 'Flat': flat}[stage]


def _fl_point(stage, phi, th, grow=0.0):
    rc, z, ra, rb, tilt, *wave = _fl_shape(stage)(phi)
    # the section in its own (radial, up) frame, tilted about the tangent; an optional wave lifts the outer edge
    u, w = (ra + grow) * math.cos(th), (rb + grow) * math.sin(th)
    if wave:
        w += wave[0] * max(0.0, math.cos(th)) ** 2
    t = math.radians(tilt)
    u, w = u * math.cos(t) + w * math.sin(t), -u * math.sin(t) + w * math.cos(t)
    return Vector(((rc + u) * math.cos(phi), (rc + u) * math.sin(phi), z + w))


def _fl_sweep(stage, a0, a1, nu, nv, grow=0.0, closed=False):
    rows = []
    for i in range(nu if closed else nu + 1):
        phi = math.radians(a0 + (a1 - a0) * i / nu)
        rows.append([_fl_point(stage, phi, 2 * math.pi * j / nv, grow) for j in range(nv)])
    quads = []
    for i in range(len(rows) if closed else len(rows) - 1):
        A, B_ = rows[i], rows[(i + 1) % len(rows)]
        for j in range(nv):
            quads.append([A[j], B_[j], B_[(j + 1) % nv], A[(j + 1) % nv]])
    return quads


def _fl_frame(stage, phi_deg, th_deg, grow=0.0):
    """Surface point and an outward-ish frame at (phi, th): returns (point, normal, tangent along phi)."""
    phi, th = math.radians(phi_deg), math.radians(th_deg)
    p = _fl_point(stage, phi, th, grow)
    e = 1e-3
    dphi = (_fl_point(stage, phi + e, th, grow) - _fl_point(stage, phi - e, th, grow)).normalized()
    dth = (_fl_point(stage, phi, th + e, grow) - _fl_point(stage, phi, th - e, grow)).normalized()
    n = dphi.cross(dth).normalized()
    return p, n, dphi


def _fl_out(stage):
    """orient() direction: from the tube's centre line out to the face."""
    def fn(c):
        phi = math.atan2(c.y, c.x)
        rc, z = _fl_shape(stage)(phi)[:2]
        return c - Vector((rc * math.cos(phi), rc * math.sin(phi), z))
    return fn


def _bo_float_rings():
    notes = {'Full': 'plump: tube r 13, inner r 25 (the brief\'s "outer r 38" is the tube\'s centre line: the inner r 25 it asks for to clear the hips)',
             'Half': 'tube r 10, the front sagging 4 down, two soft dents',
             'Low': 'tube r 7, round in plan; the front third dropping 6 and slimming to r 6 with one soft crease, the back riding up 3',
             'Flat': 'round in plan, the hoop tilted front-down (front 15 below the back), the tube flattened to 14 x 3 with a slow 4-crest wave along its outer edge: deflated on the hips'}
    shown = {'Full': '45 to 30 s left', 'Half': '30 to 15 s left', 'Low': '15 to 5 s left', 'Flat': '5 to 0 s left and the 10 s tug wait'}
    for st, lean in FL_STAGES.items():
        a = _bo_asset(f'SM_FloatRing_{st}', f'The worn float ring, stage {st} ({shown[st]}; stage 11 brief 5b): a kid\'s swim ring at the waist, {notes[st]}; Shuttle Orange (smooth, 24 x 10) with four Hull Cream bands 8 wide at 45 / 135 / 225 / 315 deg, the G badge placeholder on a cream disc r 6 at the front, a chrome valve stub r 1.5 at the back-left. Sibling of the other three stages at one pivot (the ring\'s centre, +Z = the wearer\'s up, +X forward). Sockets Whip (the back, on top of the tube; +Z along the whip, leaning back {lean:.0f} deg), Valve (the stub, +X out), Hand_L (the top of the tube at the left front). No collision.', nocol=True)
        a.add(orient(bm_tris(_fl_sweep(st, 0, 360, 24, 10, closed=True)), _fl_out(st)), 'ShuttleOrange', smooth_angle=80)
        half = math.degrees(0.04 / (FL_IN + 0.1))
        for k in range(4):
            g = 45 + 90 * k
            a.add(orient(bm_tris(_fl_sweep(st, g - half, g + half, 2, 10, grow=0.003, closed=False)), _fl_out(st)),
                  'HullCream', smooth_angle=80)
        p, n, t = _fl_frame(st, 0.0, 0.0, 0.0)
        up = (Vector((0, 0, 1)) - n * n.dot(Vector((0, 0, 1)))).normalized()
        Fb = Matrix((up.cross(n).normalized(), up, n)).transposed().to_4x4()
        Fb.translation = p + n * 0.002
        a.add(bm_disc(0.06, 14), 'HullCream', mat=Fb)
        badge_lite(a, 0.048, Fb @ T(0, 0, 0.0005), n=14)
        pv, nv_, _ = _fl_frame(st, 135.0, 25.0)
        a.add(bm_cyl(0.015, 0.03, 8), 'ChromeTrim', mat=_frame(pv + nv_ * 0.012, Vector((0, 0, 1)).cross(nv_), nv_))
        a.add(bm_disc(0.009, 8), 'Ink', mat=_frame(pv + nv_ * 0.0275, Vector((0, 0, 1)).cross(nv_), nv_))
        a.socket('Valve', mat=_frame(pv + nv_ * 0.028, nv_, (0, 0, 1)))
        pw, _, _ = _fl_frame(st, 180.0, 90.0)
        L = math.radians(lean)
        a.socket('Whip', mat=sock_xz(pw, (math.cos(L), 0, math.sin(L)), (-math.sin(L), 0, math.cos(L))))
        ph, _, _ = _fl_frame(st, 45.0, 90.0)
        a.socket('Hand_L', ph)
        BO.setdefault('float_dims', {})[st] = (max(v.co.x for v in a.bm.verts) * 2, min(v.co.z for v in a.bm.verts),
                                               max(v.co.z for v in a.bm.verts))
    wh = _bo_asset('SM_FloatRing_Whip', 'The float ring\'s beacon whip (stage 11 brief 5c): a chrome whip r 1.0 x 50 (6 sides) with a ferrule at its foot and a ball at the tip. Pivot = its foot (the ring\'s Whip socket), +Z along the whip. Socket Beacon (the tip: SM_Suit_Beacon_Off / _On, blinking 1 Hz; +X forward, +Z along the whip). No collision.', nocol=True)
    wh.add(bm_cyl(0.010, 0.50, 6, r2=0.008), 'ChromeTrim', (0, 0, 0.25), smooth_angle=60)
    wh.add(bm_cyl(0.016, 0.03, 6), 'ChromeTrim', (0, 0, 0.015), smooth_angle=60)
    wh.socket('Beacon', (0, 0, 0.50))


# ================================================================ EVA_Brief 21: the recovery tug
TUG_L, TUG_R = 1.50, 1.00


def _tug_r(x):
    """The hull's radius at x (a super-ellipse of revolution 300 long x 200 round)."""
    q = min(1.0, abs(x) / TUG_L)
    return TUG_R * (1.0 - q ** 2.6) ** (1 / 2.6)


def _bo_tug():
    a = _bo_asset('SM_RecoveryTug', 'The Gopher Recovery Tug #7 (EVA_Brief section 21; built with stage 11): a 60s tugboat in space: a round Hull Cream hull 300 long x 200 round; a Shuttle Orange fender ring round its middle with five chunky Ink tyre bumpers; a cabin bubble on top (MATERIAL SLOT 1 = M_Windshield_Glass, glints by vertex alpha) on a chrome ring, with one Starlight Glow dome lamp on a chrome cap; TUG 7 (Ink, cap 40) on both sides and the G badge; a chrome stern nozzle (the little motor); the cut-corner kit: a giant butterfly net on a three-stage telescopic chrome arm from the bow: a Panel Slate hoop r 80 facing forward, the net a coarse Regolith wire lattice (8 ribs x 3 rings, two-sided flat ribbons: a net, not a sack). Pivot = the hull\'s centre, +X forward, +Z up. Sockets Net (the hoop\'s centre, +X out of the hoop: the floater hides at the swing), Lamp (the dome lamp), Engine (the nozzle, +X back along the thrust), Honk (the cabin roof). No collision (scenery; the pickup is a teleport).', nocol=True)
    a.mats = [MAT, MAT_GLASS]
    xs = [-TUG_L, -1.40, -1.20, -0.85, -0.40, 0.0, 0.40, 0.85, 1.20, 1.40, TUG_L]
    prof = [(_tug_r(x), x) for x in xs]
    prof[0] = (0.0, -TUG_L)
    prof[-1] = (0.0, TUG_L)
    a.add(lathe_wind(prof, 16), 'HullCream', mat=R(0, 90, 0), smooth_angle=60)
    # the stern nozzle
    a.add(lathe_wind([(0.20, -0.12), (0.24, -0.25), (0.30, -0.25), (0.36, -0.05)], 12), 'ChromeTrim',
          mat=T(-TUG_L + 0.08, 0, 0) @ R(0, 90, 0), smooth_angle=50)
    a.add(bm_disc(0.21, 12), 'Ink', mat=T(-TUG_L - 0.08, 0, 0) @ R(0, -90, 0))
    a.socket('Engine', mat=sock_xz((-TUG_L - 0.17, 0, 0), (-1, 0, 0), (0, 0, 1)))
    # the fender ring at z -0.15, 6 cm off the hull, and its five tyres
    zf = -0.15
    loop = []
    for k in range(28):
        g = 2 * math.pi * k / 28
        # the horizontal section of the hull at zf is about an ellipse; push 6 cm out along its normal
        ax, ay = TUG_L * (1 - (abs(zf) / TUG_R) ** 2.6) ** (1 / 2.6), math.sqrt(max(0.0, TUG_R ** 2 - zf ** 2))
        p = Vector((ax * math.cos(g), ay * math.sin(g), zf))
        nrm = Vector((math.cos(g) / ax, math.sin(g) / ay, 0)).normalized()
        loop.append(p + nrm * 0.04)
    rows = []
    for i, p in enumerate(loop):
        t = (loop[(i + 1) % 28] - loop[i - 1]).normalized()
        u = Vector((0, 0, 1))
        w = t.cross(u).normalized()
        rows.append([p + (u * math.sin(2 * math.pi * j / 6) - w * math.cos(2 * math.pi * j / 6)) * 0.075 for j in range(6)])
    a.add(orient(bm_tris(qstrip(rows + rows[:1], closed=True)), lambda c: c - min(loop, key=lambda q: (q - c).length)), 'ShuttleOrange',
          mat=Matrix.Identity(4), smooth_angle=70)
    for i in (0, 4, 9, 19, 24):
        p = loop[i]
        t = (loop[(i + 1) % 28] - loop[i - 1]).normalized()
        nrm = t.cross(Vector((0, 0, 1))).normalized()
        if nrm.dot(Vector((p.x, p.y, 0))) < 0:
            nrm = -nrm
        Mt = sock_xz(p + nrm * 0.09 + Vector((0, 0, -0.06)), t, nrm)
        a.add(bm_torus(0.13, 0.065, 8, 5), 'Ink', mat=Mt, smooth_angle=70)
    # the cabin bubble on a chrome ring, the dome lamp
    bx, bz, br = 0.15, 0.78, 0.55
    a.add(lathe_wind([(br + 0.05, -0.02), (br + 0.05, 0.03), (br - 0.01, 0.05)], 16), 'ChromeTrim',
          mat=T(bx, 0, bz), smooth_angle=50)
    hb = bmesh.new()
    bmesh.ops.create_uvsphere(hb, u_segments=16, v_segments=8, radius=br)
    bmesh.ops.delete(hb, geom=[v for v in hb.verts if v.co.z < -1e-4], context='VERTS')
    a.add(hb, None, mat=T(bx, 0, bz + 0.04), mat_index=1, smooth_angle=80)
    f0 = len(a.bm.faces)
    rows = []
    for th in (38, 50):
        rows.append([Vector((1.01 * br * math.sin(math.radians(th)) * math.cos(math.radians(ph)),
                             1.01 * br * math.sin(math.radians(th)) * math.sin(math.radians(ph)),
                             1.01 * br * math.cos(math.radians(th)))) for ph in range(100, 171, 14)])
    a.add(orient(bm_tris(qstrip(rows)), lambda c: c), None, mat=T(bx, 0, bz + 0.04), mat_index=1)
    glint_mark(a, f0)
    top = bz + 0.04 + br
    a.add(bm_cyl(0.06, 0.04, 10), 'ChromeTrim', (bx, 0, top + 0.01), smooth_angle=50)
    hl = bmesh.new()
    bmesh.ops.create_uvsphere(hl, u_segments=10, v_segments=6, radius=0.075)
    bmesh.ops.delete(hl, geom=[v for v in hl.verts if v.co.z < -1e-4], context='VERTS')
    a.add(hl, 'Starlight_Glow', mat=T(bx, 0, top + 0.03), smooth_angle=80)
    a.socket('Lamp', (bx, 0, top + 0.08))
    a.socket('Honk', (bx, 0, top + 0.02))
    # TUG 7 and the G badge on both sides, projected onto the hull
    for side in (1, -1):
        b = bm_text('TUG 7', 0.40, 1.5, 1)
        xs_ = [v.co.x for v in b.verts]
        cx = (max(xs_) + min(xs_)) / 2
        for v in b.verts:
            x = (v.co.x - cx) * (-side) - 0.45
            z = v.co.y + 0.12
            yv = math.sqrt(max(0.0, _tug_r(x) ** 2 - z * z)) + 0.004
            v.co = Vector((x, side * yv, z))
        bmesh.ops.recalc_face_normals(b, faces=b.faces)
        for f in b.faces:
            f.normal_update()
            if f.normal.y * side < 0:
                f.normal_flip()
        a.add(b, 'Ink', mat=Matrix.Identity(4), smooth_angle=80)
        gx, gz = 0.88, 0.30
        gy = math.sqrt(max(0.0, _tug_r(gx) ** 2 - gz * gz))
        nrm = Vector((gx * (TUG_R / TUG_L) ** 2 * 1.4, side * gy, gz)).normalized()
        up = (Vector((0, 0, 1)) - nrm * nrm.dot(Vector((0, 0, 1)))).normalized()
        Fg = Matrix((up.cross(nrm).normalized(), up, nrm)).transposed().to_4x4()
        Fg.translation = Vector((gx, side * gy, gz)) + nrm * 0.012
        badge_lite(a, 0.15, Fg, n=14)
    # the telescopic arm and the net
    base = Vector((TUG_L - 0.12, 0, -0.25))
    ang = math.radians(12)
    d = Vector((math.cos(ang), 0, math.sin(ang)))
    L_ = 1.90
    for k, (r_, l0, l1) in enumerate(((0.06, 0.0, 0.75), (0.048, 0.70, 1.35), (0.038, 1.30, L_))):
        a.add(bm_cyl(r_, l1 - l0, 8), 'ChromeTrim', mat=sock_xz(base + d * ((l0 + l1) / 2), Vector((0, 1, 0)).cross(d), d),
              smooth_angle=60)
        if k < 2:
            a.add(bm_cyl(r_ + 0.008, 0.03, 8), 'Ink', mat=sock_xz(base + d * (l1 - 0.015), Vector((0, 1, 0)).cross(d), d))
    tipp = base + d * L_
    HR = 0.80
    hc = tipp + Vector((0.0, 0, HR + 0.02))
    a.add(bm_box(0.06, 0.08, 0.06), 'PanelSlate', mat=T(*(tipp + Vector((0, 0, 0.02)))))
    hoop = bm_torus(HR, 0.03, 24, 4)
    a.add(hoop, 'PanelSlate', mat=T(*hc) @ R(0, 90, 0), smooth_angle=70)
    a.socket('Net', mat=sock_xz(hc, (1, 0, 0), (0, 0, 1)))
    # the net: 8 ribs from the hoop to the tail, 3 rings, as flat two-sided ribbons 3 cm wide
    def bag(i8, ring):
        g = 2 * math.pi * i8 / 8
        rr = HR * (1.0, 0.62, 0.28, 0.04)[ring]           # Review 1 (optional): a rounded cone, not a cage
        dx = (0.0, -0.55, -1.00, -1.18)[ring]
        return hc + Vector((dx, rr * math.cos(g), rr * math.sin(g) - 0.12 * ring))
    rib_polys = []
    for i8 in range(8):
        for ring in range(3):
            p, q = bag(i8, ring), bag(i8, ring + 1)
            w = (q - p).cross(p - Vector((p.x, hc.y, hc.z))).normalized() * 0.015
            rib_polys.append([p - w, q - w, q + w, p + w])
    for ring in (1, 2):
        for i8 in range(8):
            p, q = bag(i8, ring), bag((i8 + 1) % 8, ring)
            w = Vector((0.015, 0, 0))
            rib_polys.append([p - w, q - w, q + w, p + w])
    a.add(bm_tris(rib_polys), 'Regolith', mat=Matrix.Identity(4), smooth_angle=10)
    a.add(bm_tris([list(reversed(p)) for p in rib_polys]), 'Regolith', mat=Matrix.Identity(4), smooth_angle=10)
    BO['tug_net'] = (hc.copy(), HR)


def blowout_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Blowout'
    _bo_door_lamp()
    _bo_tile()
    _bo_lens_offink()
    _bo_handle()
    _bo_board()
    _bo_ring()
    _bo_reel_parts()
    _bo_bubble()
    _bo_float_rings()
    _bo_tug()
    SECTION = keep


# ================================================================ checks
def bo_world(hf, yaw_ue=None):
    w = world_of_hf(*hf)
    return f'({w[0]:.0f}, {w[1]:.0f}, {w[2]:.0f})' + (f' yaw {yaw_ue:.0f}' if yaw_ue is not None else '')


def blowout_post_build():
    tot = 0
    for nm, b in BO_BUDGET.items():
        a = ASSETS[nm]
        print(f'BLOWOUT TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  sockets {[n for n, _ in a.sockets]}  UCX {len(a.ucx)}')
        tot += a.tris
    print(f'BLOWOUT TRIS handles x 24: {ASSETS["SM_GrabHandle"].tris * 24}')
    for nm, s, cap, k in BO.get('labels', []):
        print(f'BLOWOUT LABEL {nm} {s!r}: cap {cap * 100:.1f} cm, sideways {k:.2f}')
    top, TZ = BO['tile_z']
    print(f'BLOWOUT TILE CYCLE panel highest point {top * 100:.1f} cm over its pivot; the tile centre {TZ * 100:.1f}')
    hv, cv, rx = BO['board_hook']
    print(f'BLOWOUT BOARD sagitta {LR_SAG * 100:.1f} cm, pitch {LR_THETA:.1f} deg, hook bar Z {hv * 100:.1f}, ring centre Z {cv * 100:.1f} '
          f'(ring top {(cv + RING_R + RING_T) * 100:.1f}, header from {(LR_H / 2 - 0.125 - 0.115) * 100:.1f}), ring plane X {rx * 100:.1f}')
    for st, (dia, z0, z1) in BO['float_dims'].items():
        print(f'BLOWOUT FLOAT {st}: across {dia * 100:.0f} cm, Z {z0 * 100:.0f} .. {z1 * 100:.0f}')
    print(f'BLOWOUT PLACE door lamp housing HF {DOOR_LAMP} world {bo_world(DOOR_LAMP, -90)}')
    print(f'BLOWOUT PLACE LIFE RING board pivot HF ({LR_PIVOT[0]:.0f}, {LR_PIVOT[1]:.1f}, {LR_PIVOT[2]:.0f}) world {bo_world(LR_PIVOT, 180)} pitch {-LR_THETA:.1f}')
    print(f'BLOWOUT PLACE LIFE RING reel mount HF {LR_REEL} world {bo_world(LR_REEL, 180)}')
    for key, x, y, f in HANDLES:
        print(f'BLOWOUT PLACE handle {key}: HF ({x}, {y}, {HANDLE_Z:.0f}) world {bo_world((x, y, HANDLE_Z), FACING_YAW_UE[f])}')


# ================================================================ previews
def _bo_hf(x, y, z, yaw_b=0.0):
    return SLM @ T(x / 100, -y / 100, z / 100) @ R(0, 0, yaw_b)


def _bo_rope(name, p0, p1, sag):
    """Preview rope from p0 to p1 sagging by sag (m): SM_LifeRing_RopeSegment instances scaled along X per piece."""
    pts = []
    for i in range(9):
        t = i / 8
        pts.append(p0.lerp(p1, t) + Vector((0, 0, -sag * 4 * t * (1 - t))))
    objs = []
    for a_, b_ in zip(pts, pts[1:]):
        d = b_ - a_
        m = _frame(a_, d, (0, 0, 1) if abs(d.normalized().z) < 0.99 else (1, 0, 0))
        objs.append(inst('SM_LifeRing_RopeSegment', m @ Matrix.Diagonal((d.length, 1, 1, 1))))
    return objs


def _bo_floater(name, base, stage, tint='Regolith', hat='SM_Pax_Hat_Pillbox', beacon=True):
    standin(name, base, tint, hat)
    inst('SM_Float_Bubble', base @ T(0, 0, 1.62))
    RM = base @ T(0, 0, 0.95)
    inst(f'SM_FloatRing_{stage}', RM)
    W = RM @ sk(f'SM_FloatRing_{stage}', 'Whip')
    inst('SM_FloatRing_Whip', W)
    B = W @ sk('SM_FloatRing_Whip', 'Beacon')
    (inst_lamp if beacon else inst)('SM_Suit_Beacon_' + ('On' if beacon else 'Off'), B)
    return RM


BX, SX_ = 13000.0, 13100.0                     # the lineup studio and the space area (Blender X, m)


def blowout_previews():
    global BOC
    BOC = bpy.data.collections.new('PreviewBlowout')
    scene.collection.children.link(BOC)
    BOC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    # ---- in the hold (the ship layout preview at SLM)
    H_ = _bo_hf(*DOOR_LAMP)
    inst('SM_SealWarn_DoorHousing', H_)
    fo = inst('SM_SealWarn_DoorFace_On', H_ @ sk('SM_SealWarn_DoorHousing', 'Face'))
    fo.material_slots[0].link = 'OBJECT'
    fo.material_slots[0].material = MAT_SIGN
    BO['door_m'] = H_
    for key, x, y, f in HANDLES:
        inst('SM_GrabHandle', _bo_hf(x, y, HANDLE_Z, FACING_YAW_B[f]))
    # the hold CYCLE panel (a level prop: shown here for the tile) and its bracket + lit tile
    P_ = _bo_hf(*HOLD_PANEL, -90)
    place_panel(P_, 'Lamp_Sealed')
    inst('SM_SealWarn_TileBracket', P_)
    inst_lamp('SM_SealWarn_Tile_On', P_ @ sk('SM_SealWarn_TileBracket', 'Tile'))
    BO['panel_m'] = P_
    CP = SLM @ T(12.0, 0, 0) @ sk('SM_Ship_BulkheadA', 'CyclePanel')
    inst('SM_SealWarn_TileBracket', CP)
    inst('SM_SealWarn_Tile_Off', CP @ sk('SM_SealWarn_TileBracket', 'Tile'))
    # the LIFE RING station
    th = math.radians(LR_THETA)
    BM = SLM @ sock_xz(Vector((LR_PIVOT[0] / 100, -LR_PIVOT[1] / 100, LR_PIVOT[2] / 100)),
                       (0, math.cos(th), -math.sin(th)), (0, math.sin(th), math.cos(th)))
    inst('SM_LifeRing_Board', BM)
    RGM = BM @ sk('SM_LifeRing_Board', 'Hook') @ sk('SM_LifeRing', 'HookPoint').inverted()
    inst('SM_LifeRing', RGM)
    BO['board_m'], BO['ring_m'] = BM, RGM
    WM = _bo_hf(*LR_REEL, 90)
    inst('SM_TetherReel_WallMount', WM)
    RB = WM @ sk('SM_TetherReel_WallMount', 'Reel')
    nm = 'SM_TetherReel_Body_Aft'
    inst(nm, RB)
    inst('SM_LifeRing_RopeDrum', RB)
    inst('SM_TetherReel_Crank', RB @ sk(nm, 'Crank'))
    inst('SM_TetherReel_Lever', RB @ sk(nm, 'Lever') @ R(0, -40, 0))
    inst('SM_TetherReel_Needle', RB @ sk(nm, 'Needle') @ R(0, 0, dial_angle(1.0)))
    inst('SM_LifeRing_ReelPlate', RB @ sk(nm, 'Number'))
    p0 = (RB @ sk(nm, 'LineExit')).translation
    p1 = (RGM @ sk('SM_LifeRing', 'RopePoint')).translation
    _bo_rope('hold', p0, p1, 0.25)
    BO['reel_m'] = RB
    # ---- the lineup studio: a cream wall with a slate rib, the kit in a row
    S0 = T(BX, 0, 0)
    pv_mesh('pv_bo_studio', [(bm_box(0.1, 14.0, 3.2), 'HullCream', S0 @ T(-0.05, -1.5, 1.6)),
                             (bm_box(3.0, 14.0, 0.1), 'StationPanel', S0 @ T(1.5, -1.5, -0.05)),
                             (bm_box(0.12, 0.25, 3.2), 'PanelSlate', S0 @ T(0.06, 1.30, 1.6))])
    W0 = S0 @ R(0, 0, 0)
    # door faces: Off (left) and On (right) on two housings
    for k, st in enumerate(('Off', 'On')):
        Hm = W0 @ T(0, 3.6 - 1.55 * k, 2.35)          # 1.55 apart: the 48 cm card sits between them
        inst('SM_SealWarn_DoorHousing', Hm)
        o = inst(f'SM_SealWarn_DoorFace_{st}', Hm @ sk('SM_SealWarn_DoorHousing', 'Face'))
        if st == 'On':
            o.material_slots[0].link = 'OBJECT'
            o.material_slots[0].material = MAT_SIGN
    # tiles Off / On on two CYCLE panels with brackets
    for k, st in enumerate(('Off', 'On')):
        Pm = W0 @ T(0, 3.15 - 0.62 * k, 1.20)
        place_panel(Pm, 'Lamp_Sealed')
        inst('SM_SealWarn_TileBracket', Pm)
        (inst_lamp if st == 'On' else inst)(f'SM_SealWarn_Tile_{st}', Pm @ sk('SM_SealWarn_TileBracket', 'Tile'))
    # the three REAR DOOR lens states on a slate strip (Off steady, OffInk blink-off, On)
    pv_mesh('pv_bo_lensplate', [(bm_box(0.02, 0.34, 0.12), 'PanelSlate', W0 @ T(0.01, 1.62, 1.55))])
    for k, nm_ in enumerate(('SM_Airlock_Lens_Red_Off', 'SM_Airlock_Lens_Red_OffInk', 'SM_Airlock_Lens_Red_On')):
        Lm = W0 @ T(0.027, 1.73 - 0.11 * k, 1.55) @ sock_xz(Vector(), (0, 0, 1), (1, 0, 0))
        (inst_lamp if nm_.endswith('_On') else inst)(nm_, Lm)
    # handles: one on the cream wall, one on the slate rib
    inst('SM_GrabHandle', W0 @ T(0, 0.80, 1.40))
    inst('SM_GrabHandle', W0 @ T(0.12, 1.30, 1.40))
    # the board with its ring off the hook (the halo shows), and the ring on its own, lying flat
    BB = W0 @ T(0, 0.10, 1.65)
    inst('SM_LifeRing_Board', BB)
    inst('SM_LifeRing', W0 @ T(1.2, 0.0, RING_T) @ R(0, 0, 0))
    # the reel with the rope drum, plate, and a rope segment on the floor
    RW = W0 @ T(0, -1.15, 1.00)
    inst('SM_TetherReel_WallMount', RW)
    RB2 = RW @ sk('SM_TetherReel_WallMount', 'Reel')
    inst(nm, RB2)
    inst('SM_LifeRing_RopeDrum', RB2)
    inst('SM_TetherReel_Crank', RB2 @ sk(nm, 'Crank'))
    inst('SM_TetherReel_Lever', RB2 @ sk(nm, 'Lever') @ R(0, -40, 0))
    inst('SM_TetherReel_Needle', RB2 @ sk(nm, 'Needle') @ R(0, 0, dial_angle(0.6)))
    inst('SM_LifeRing_ReelPlate', RB2 @ sk(nm, 'Number'))
    BO['reel2_m'] = RB2
    inst('SM_LifeRing_RopeSegment', W0 @ T(0.6, -1.6, 0.02) @ R(0, 0, 90))
    # the float stages and the bubble, bare, on stands
    for k, st in enumerate(FL_STAGES):
        Fm = W0 @ T(1.2, -2.3 - 0.0 * k, 0) @ T(0, -1.15 * k, 0.95)
        pv_mesh(f'pv_bo_stand{k}', [(bm_cyl(0.03, 0.95, 8), 'PanelSlate', Fm @ T(0, 0, -0.475))])
        inst(f'SM_FloatRing_{st}', Fm)
        Wm = Fm @ sk(f'SM_FloatRing_{st}', 'Whip')
        inst('SM_FloatRing_Whip', Wm)
        inst_lamp('SM_Suit_Beacon_On', Wm @ sk('SM_FloatRing_Whip', 'Beacon'))
    BO['studio'] = W0
    # ---- in space: four floaters (one per stage), the tug netting a fifth
    S1 = T(SX_, 0, 0)
    o = pv_mesh('pv_bo_space', [(bm_box(70, 70, 70), 'HullCream', S1 @ T(-8, 0, 0))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS['DeepSpace']
    rng = __import__('random').Random(11)
    stars = []
    for _ in range(700):
        d = Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized()
        k = 34.8 / max(abs(d.x), abs(d.y), abs(d.z))
        stars.append((bm_box(0.12, 0.12, 0.12), 'Starlight', S1 @ T(-8 + d.x * k, d.y * k, d.z * k)))
    so_ = pv_mesh('pv_bo_stars', stars)
    for ob in (o, so_):
        ob.visible_shadow = False                    # the enclosing sky box must not shade the sun
    looks = [('Regolith', 'SM_Pax_Hat_Pillbox'), ('SunsetHaze', 'SM_Pax_Hat_Bowler'), ('PanelSlate', 'SM_Pax_Hat_Pillbox'),
             ('StationPanel', 'SM_Pax_Hat_Bowler')]
    fl = []
    for k, st in enumerate(FL_STAGES):
        bm_ = S1 @ T(-2.0 - 1.4 * k, 2.4 - 1.6 * k, 0.4 * (k % 2)) @ R(0, 8 * (k - 1.5), 25 + 30 * k)
        fl.append(_bo_floater(f'pv_bo_fl{k}', bm_, st, *looks[k], beacon=(k != 2)))
    BO['floaters'] = fl
    TG = S1 @ T(-14.0, 0.0, 0.0) @ R(0, 0, -15)
    inst('SM_RecoveryTug', TG)
    NM = TG @ sk('SM_RecoveryTug', 'Net')
    BO['tug_m'], BO['net_m'] = TG, NM
    _bo_floater('pv_bo_netted', NM @ T(-0.25, 0, -0.95) @ R(0, 0, 160), 'Flat', 'SunsetHaze', 'SM_Pax_Hat_Bowler')
    # a crew member drifting near the tug for scale is not built here (the crew mesh is the mannequin in game)
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        BOC.objects.link(o)


# ================================================================ renders
def _bo_sample(fname, pts):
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
            rgb = tuple(int(v * 255) for v in np.median(blk, axis=0))
            print(f'BLOWOUT GREY {fname[:-4]} {lab}: {lum:.0f}  rgb {rgb}')
        else:
            print(f'BLOWOUT GREY {fname[:-4]} {lab}: off frame')


def blowout_renders():
    if os.environ.get('BLOWOUT_NORENDER'):
        return
    SLC.hide_render = False
    BOC.hide_render = False
    hide = []
    for nm in ('pv_sl_space', 'pv_sl_stars', 'pv_sl_planet'):
        o = bpy.data.objects.get(nm)
        if o is not None:
            hide.append((o, o.hide_render))
            o.hide_render = True
    lights = []

    def lamp(loc, e=150, col='FFF6D8', size=0.3, kind='POINT'):
        pl = bpy.data.lights.new(f'BOLamp{len(lights)}', kind); pl.energy = e; pl.color = lin(col)[:3]
        if kind == 'POINT':
            pl.shadow_soft_size = size
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po)
        if isinstance(loc, Matrix):
            po.matrix_world = loc
        else:
            po.location = loc
        lights.append(po)
        return po
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    W, H_ = 800, 450
    scene.render.resolution_x, scene.render.resolution_y = W, H_
    tiles = []

    def ts(loc, target, lens_=24):
        tiles.append(f'_bo{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
        return tiles[-1]

    def V(x, y, z):
        return tuple(SLM @ Vector((x / 100, -y / 100, z / 100)))
    suns = [(o.data, o.data.energy) for o in bpy.data.objects if o.type == 'LIGHT' and o.data.type == 'SUN']
    bgs = ([(n, n.inputs[1].default_value) for n in scene.world.node_tree.nodes if n.type == 'BACKGROUND']
           if scene.world and scene.world.use_nodes else [])

    def mood(sun_k, world_k):
        for d_, e_ in suns:
            d_.energy = e_ * sun_k
        for n_, e_ in bgs:
            n_.inputs[1].default_value = e_ * world_k
    # ---- the hold: dome-light lamps down the middle, the door end lit as in game
    hold = [lamp(V(x, 0, 300), 150, 'FFF1DC', 0.5) for x in (100, 350, 600, 850, 1100)]
    mood(0.25, 0.6)
    # 1. the hold from bulkhead A looking aft: the lit door lamp, the handles, the LIFE RING station (left)
    f1 = ts(V(1150, 40, 168), V(0, 0, 175), 22)
    dm = BO['door_m']
    _bo_sample(f1, [('door housing slate', tuple(dm @ Vector((0.081, 0.27, 0.10)))),
                    ('door face lit', tuple(dm @ Vector((0.087, 0.15, 0.0)))),
                    ('bulkhead cream', V(16, -60, 290)),
                    ('LIFE RING (ring)', tuple(BO['ring_m'] @ Vector((0.0, RING_R, RING_T)))),
                    ('LIFE RING board', tuple(BO['board_m'] @ Vector((LR_F + 0.001, 0.36, -0.45))))])
    # 2. the LIFE RING station from the rear doorway (3 m)
    f2 = ts(V(40, -20, 165), V(285, 191, 160), 26)
    bm_ = BO['board_m']
    _bo_sample(f2, [('header cream', tuple(bm_ @ Vector((LR_F + 0.004, 0.36, LR_H / 2 - 0.05)))),
                    ('board slate', tuple(bm_ @ Vector((LR_F + 0.001, -0.36, -0.45)))),
                    ('ring yellow', tuple(BO['ring_m'] @ Vector((0.0, -RING_R, RING_T)))),
                    ('ring wrap slate', tuple(BO['ring_m'] @ Vector((-RING_R, 0, RING_T + 0.003)))),
                    ('halo cream', tuple(bm_ @ Vector((LR_F + 0.0015, 0.0, RING_CV - RING_R - RING_T - 0.006))))])
    # 3. a handle from 2 m in first person (rib 200 starboard) and the door lamp beyond
    f3 = ts(V(530, 70, 165), V(385, 200, 140), 30)
    hm = _bo_hf(385, 200, HANDLE_Z, FACING_YAW_B['-Y'])
    _bo_sample(f3, [('sleeve yellow', tuple(hm @ Vector((0.106, 0, 0.03)))), ('plate slate', tuple(hm @ Vector((0.016, 0.0, 0.17)))),
                    ('loop chrome', tuple(hm @ Vector((0.08, 0, -0.13))))])
    # 4. the hold CYCLE panel with the lit SEAL WARNING tile (1.5 m)
    pm = BO['panel_m']
    ts(tuple(pm @ Vector((1.4, 0.25, 0.10))), tuple(pm @ Vector((0, 0, 0.12))), 35)
    # 5. the door lamp close, lit (2.5 m)
    ts(tuple(dm @ Vector((2.4, -0.4, -0.75))), tuple(dm @ Vector((0, 0.15, 0))), 35)
    for o in hold:
        o.hide_render = True
    mood(1.0, 1.0)
    # ---- the studio lineup
    W0 = BO['studio']
    nm_reel = 'SM_TetherReel_Body_Aft'
    mood(0.35, 0.6)
    st_l = [lamp(tuple((W0 @ Vector((2.6, y, 2.8)))), 160, 'FFF6D8', 1.0) for y in (2.4, 0.0, -2.4)]
    ts(tuple(W0 @ Vector((2.4, 2.25, 1.85))), tuple(W0 @ Vector((0, 2.25, 1.8))), 28)
    ts(tuple(W0 @ Vector((3.6, -1.0, 1.35))), tuple(W0 @ Vector((0.6, -1.0, 1.05))), 26)
    st_l.append(lamp(tuple((W0 @ Vector((3.2, -4.0, 2.4)))), 160, 'FFF6D8', 1.0))
    ts(tuple(W0 @ Vector((4.4, -4.0, 1.55))), tuple(W0 @ Vector((1.2, -4.0, 0.95))), 28)
    # the reel plate's pictogram up close (arm's length) and the bracket tabs clear of the PATIENCE card
    RB2 = BO['reel2_m']
    pp = (RB2 @ sk(nm_reel, 'Number')).translation
    ts(tuple(pp + (W0.to_3x3() @ Vector((0.75, 0.25, 0.15)))), tuple(pp), 40)
    for o in st_l:
        o.hide_render = True
    # ---- space: the floaters and the tug, lit by one sun from the upper front
    mood(1.0, 0.15)
    S1 = T(SX_, 0, 0)
    sun = bpy.data.lights.new('BOSun', 'SUN'); sun.energy = 4.0; sun.color = lin('FFF6D8')[:3]
    so = bpy.data.objects.new('BOSun', sun); scene.collection.objects.link(so)
    so.rotation_euler = (math.radians(50), 0, math.radians(60))
    lights.append(so)
    fl = BO['floaters']
    f8 = ts(tuple(S1 @ Vector((4.5, 0.2, 1.4))), tuple(S1 @ Vector((-4.0, -0.0, 0.9))), 30)
    _bo_sample(f8, [('float orange (Full)', tuple(fl[0] @ Vector((0.0, -0.38, 0.12)))),
                    ('float cream band (Full)', tuple(fl[0] @ _fl_point('Full', math.radians(-45), math.radians(60)))),
                    ('space', tuple(S1 @ Vector((-29.0, 6.0, 8.0))))])
    # the same four from 12 m (the far read: shapes and beacons)
    ts(tuple(S1 @ Vector((14.0, 0.2, 1.0))), tuple(S1 @ Vector((-4.0, -0.0, 0.9))), 30)
    # the tug's net round a floater
    TG = BO['tug_m']
    ts(tuple(TG @ Vector((3.0, -7.0, 1.8))), tuple(TG @ Vector((1.6, 0, 0.4))), 30)
    contact_sheet(tiles, 3, '42_Blowout.png', '42_Blowout_Gray.png')
    for o, h_ in hide:
        o.hide_render = h_
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    mood(1.0, 1.0)
    BOC.hide_render = True
    SLC.hide_render = True
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
