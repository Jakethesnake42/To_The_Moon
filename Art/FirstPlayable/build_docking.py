"""Docking art (milestone 4F, stage F7: docking from the docking station). Spec: Docs/ShipFlightDamage_Plan.md "F7 spec:
docking from the docking station" (F7D.3, F7D.9); brief: Docs/Art/Docking_Brief.md.

  the docking station on bulkhead A's cabin face (Jake's circled spot, the Stage9 socket): a 60s wall CRT for the DOCK
  camera with a painted crosshair, RANGE and CLOSING dials, the annunciator lamps, the strike lamps, the RCS stick and
  the IN / HOLD / OUT lever on a walnut ledge;
  the DOCK camera pod on the aft face above the rear door;
  Gibby's Orbital Depot: berth 3 (the docking collar the ship backs into, the gantry with the standoff target and the
  light bars, the latches, the wave-off beacons) and the station behind it (saucer, spire, sign, pier, solar paddles);
  the approach gate; the cockpit DOCKING STN lamp.

Not run on its own: build_first_playable.py exec's this file into its own globals after build_pillbox.py and calls
docking_meshes() before its build loop, docking_post_build() after it, docking_previews() before the FBX export and
docking_renders() at the end. `--only Docking` exports this section and renders 37_Docking.png (+ _Gray) and
38_DockCam.png (the amber DOCK camera feed at 35, 8 and 1 m, offset and centred).

Frames. HF as build_ship.py: cm, +X nose, +Y starboard, +Z up, origin on the aft bulkhead's floor centre; Blender is
(x, -y, z) / 100 (Blender +Y = PORT), hf() converts. The aft face is at HF X -10 (the contact plane). The depot pieces use
the HF origin of a clean dock as their pivot (one actor at the ship's ShipExt transform when docked), so berth, lights,
station and ship line up with no offsets. The docking station's pivot is bulkhead A's Stage9 socket (the cabin face at
floor level, HF Y +152): +X out of the wall into the cabin, +Y the reader's right (HF -Y), +Z up.
"""

DK = {}                                       # shared data: preview objects, frames, numbers for the post-build checks
DKV = {}
DKC = None
DK_BUDGET = {'SM_DockStation_Panel': 6500, 'SM_DockStation_DialNeedle': 60, 'SM_DockStation_Stick': 400,
             'SM_DockStation_Lever': 260, 'SM_ShipExt_DockCam': 700, 'SM_Depot_Berth': 7000,
             'SM_Depot_BerthLights_On': 1300, 'SM_Depot_BerthLights_Off': 1300, 'SM_Depot_Latch': 320,
             'SM_Depot_WaveOffBeacon_On': 120, 'SM_Depot_WaveOffBeacon_Off': 120, 'SM_Depot_Station': 9000,
             'SM_Depot_ApproachGate': 3000}

# ---- the DOCK camera and the berth axis (HF cm)
DOCK_CAM_Z = 342.0                            # the camera's axis height = the target's centre height
DOCK_CAM_PLATE_X = -10.0                      # mounted on the aft face
DOCK_CAM_LENS = 20.5                          # lens glass this far aft of the plate
DOCK_FOV = 40.0                               # brief: horizontal FOV of the DOCK capture (4:3)
# ---- the berth (HF cm, a clean dock)
COL_FRONT = -13.5                             # the seal's face: 3.5 cm aft of the aft face (the slate door frame is at -13)
COL_DEPTH = 42.0
COL_IN_W, COL_IN_B, COL_IN_T = 94.0, -2.0, 234.0     # opening: Y +-94, Z -2 .. 234 (the door is +-90, 0 .. 230)
COL_OUT_W, COL_OUT_B, COL_OUT_T = 108.0, -16.0, 248.0
GANTRY_X = -190.0                             # gantry plane (pylons and beam centre)
PYL_Y = 300.0
BEAM_Z0, BEAM_Z1 = 445.0, 475.0
BOARD_X = -172.0                              # target board front face
BOARD_R = 90.0
STANDOFF = 50.0                               # the standoff cross stands this far in front of the board
DECK_Z = 0.0                                  # the ship's floor level = the depot deck (the level's SM_Dock_Platform)
# ---- the station body (HF cm)
SAUCER_C = (-1700.0, 1500.0, -700.0)
SAUCER_R = 700.0


def bh(x, y, z):
    """HF cm -> Blender metres (alias of build_ship's hf, kept local so this file reads alone)."""
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def dk_dome_z(x, y, hw, hh, base=0.002, rise=0.010):
    return base + rise * (1 - (x / hw) ** 2) * (1 - (y / hh) ** 2)


def dk_strip(a, p0, p1, w, sw, frame, zfn, lift, seg=0.015):
    """A painted stroke from p0 to p1 (2D, drawing frame) lying on a surface z = zfn(x, y) + lift: a quad strip."""
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    L = d.length
    n = max(1, int(math.ceil(L / seg)))
    nx = Vector((-d.y, d.x)).normalized() * (w / 2)
    b = bmesh.new()
    rows = []
    for k in range(n + 1):
        c = p0 + d * (k / n)
        rows.append([b.verts.new((q.x, q.y, zfn(q.x, q.y) + lift)) for q in (c - nx, c + nx)])
    for A, B in zip(rows, rows[1:]):
        b.faces.new((A[0], B[0], B[1], A[1]))
    orient(b, lambda c: Vector((0, 0, 1)))
    a.add(b, sw, mat=frame)


def dk_ring_strokes(a, cx, cy, r, w, sw, frame, zfn, lift, n=24):
    pts = [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
    outer = [(cx + (r + w / 2) * math.cos(2 * math.pi * k / n), cy + (r + w / 2) * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
    inner = [(cx + (r - w / 2) * math.cos(2 * math.pi * k / n), cy + (r - w / 2) * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
    b = bmesh.new()
    O = [b.verts.new((x, y, zfn(x, y) + lift)) for x, y in outer]
    I_ = [b.verts.new((x, y, zfn(x, y) + lift)) for x, y in inner]
    for k in range(n):
        b.faces.new((O[k], O[k + 1], I_[k + 1], I_[k]))
    orient(b, lambda c: Vector((0, 0, 1)))
    a.add(b, sw, mat=frame)


def dk_dial(a, frame, k, bands, legend, labels):
    """A small F1-family dial built into asset a (frame: +Z out of the face, +X = 12 o'clock). k = scale of the F1 dial
    (r 0.115). bands: (v0, v1, swatch, mark) with mark 'dot' / 'tri' / 'sq'. labels: (value 0..1, text)."""
    a.add(bm_lathe([(0.096 * k, 0.0), (0.115 * k, 0.0), (0.115 * k, 0.032 * k), (0.109 * k, 0.044 * k), (0.099 * k, 0.044 * k),
                    (0.097 * k, 0.04 * k)], 16), 'ChromeTrim', mat=frame)
    a.add(bm_cyl(0.098 * k, 0.04 * k, 16), 'HullCream', mat=frame @ T(0, 0, 0.02 * k))
    zf = 0.04 * k
    for v0, v1, sw, mark in bands:
        a.add(bm_sector(0.068 * k, 0.092 * k, dial_angle(v0), dial_angle(v1), max(2, int(round(18 * (v1 - v0)))), zf, zf + 0.0012), sw,
              mat=frame)
        am = math.radians(dial_angle((v0 + v1) / 2))
        poly = (ngon(0.0055 * k, 8) if mark == 'dot' else ngon(0.0085 * k, 3, rot=math.degrees(am)) if mark == 'tri'
                else rrect(0.010 * k, 0.010 * k, 0.002 * k, 1))
        a.add(bm_flat_polys([poly]), 'Ink', mat=frame @ T(0.08 * k * math.cos(am), 0.08 * k * math.sin(am), zf + 0.0016))
    for i in range(9):
        am = math.radians(dial_angle(i / 8))
        L = 0.016 * k if i % 2 == 0 else 0.010 * k
        a.add(bm_box(L, 0.004 * k, 0.001), 'Ink', mat=frame @ T((0.062 * k - L / 2 + 0.008 * k) * math.cos(am),
                                                                (0.062 * k - L / 2 + 0.008 * k) * math.sin(am), zf + 0.0006) @ R(0, 0, math.degrees(am)))
    TF = frame @ T(0, 0, zf + 0.0005) @ R(0, 0, -90)          # x = reader's right, y = up
    text(a, legend, 0.020 * k, 'Ink', TF, 0, -0.034 * k, 0.0, max_w=0.080 * k, res=1)
    for v, s in labels:
        am = math.radians(dial_angle(v))
        # TF's x = -frame y, y = frame x: a point at angle am (frame) sits at (-sin, cos) in TF
        text(a, s, 0.013 * k, 'Ink', TF, -0.044 * k * math.sin(am), 0.044 * k * math.cos(am) - 0.004 * k, 0.0, res=1)


def dk_tile_set(name, legend, on_sw, mark, blink=False, w=0.13, h=0.055, note=''):
    """An annunciator tile pair SM_DockStation_Tile_<name>_Off / _On: a rounded lens w x h with its shape mark at the
    left and the legend (one or two lines). Pivot = the seat centre, +Z out of the face, +X up (the kit's lens
    convention; drawing frame HB_F: x = reader's right, y = up)."""
    lines = legend.split(' / ')
    for st in ('Off', 'On'):
        lens_sw = on_sw if st == 'On' else ('Ink' if blink else 'PanelSlate')
        ink = 'Ink' if st == 'On' else ('PanelSlate' if blink else 'Regolith')
        what = (f'lit: {on_sw} on MI_Palette_Lamp, Ink legend' + (' (blinks 1 Hz; its off state is the _Off mesh, Ink)' if blink else ', steady')
                if st == 'On' else ('off: an Ink lens (a blinking red lamp goes dark to Ink, ArtStyle), Panel Slate legend' if blink
                                     else 'off: a Panel Slate lens, the legend in Regolith (readable unlit)'))
        a = Asset(f'SM_DockStation_Tile_{name}_{st}', f'Docking station annunciator tile "{legend.replace(" / ", " ")}" ({w * 100:.0f} x {h * 100:.1f} cm), {what}. {note}Shape mark at the left: {mark}. Pivot = the tile seat centre on the panel, +Z out of the face, +X up: place at the panel socket Tile_{name}. No collision.', nocol=True)
        a.section = 'Docking'
        a.add(bm_extrude(rrect(w, h, 0.006, 2), -0.004, 0.004, cham=0.0015, back=False), lens_sw, mat=HB_F)
        mx = -w / 2 + 0.014
        if mark == 'diamond':
            poly = [ngon(0.0085, 4, mx, 0)]
        elif mark == 'circle':
            poly = [ngon(0.0075, 12, mx, 0)]
        elif mark == 'tri':
            poly = [ngon(0.009, 3, mx, -0.002, rot=90)]
        elif mark == 'square':
            poly = [rrect(0.013, 0.013, 0.002, 1, mx, 0)]
        else:                                   # 'bar'
            poly = [rect(mx - 0.007, -0.0022, mx + 0.007, 0.0022)]
        a.add(bm_flat_polys(poly, 0.0042), ink, mat=HB_F)
        tx = mx + 0.012 + (w / 2 - 0.006 - (mx + 0.012)) / 2
        tw = w / 2 - 0.006 - (mx + 0.012)
        if len(lines) == 1:
            text(a, lines[0], 0.013, ink, HB_F, tx, 0, 0.0042, max_w=tw, res=1)
        else:
            text(a, lines[0], 0.0115, ink, HB_F, tx, 0.0095, 0.0042, max_w=tw, res=1)
            text(a, lines[1], 0.0115, ink, HB_F, tx, -0.0095, 0.0042, max_w=tw, res=1)


# ================================================================ the docking station (bulkhead A, cabin face)
# Panel frame P (pivot = Stage9: the wall face at floor level): +X out of the wall, +Y the reader's right, +Z up.
# Drawing frame on the panel face: DF(w) = T(w, 0, 0) @ FACE['+X'] -> x = reader's right, y = up (Z), z = out.
DS_W, DS_Z0, DS_Z1 = 0.70, 0.88, 2.02         # panel 70 wide, Z 88 .. 202
DS_T = 0.03                                   # back plate thickness
MON_CZ, MON_W2, MON_H2, MON_D = 1.58, 0.40, 0.34, 0.15     # CRT cabinet centre Z, width, height, depth out of the plate
SCR2_W, SCR2_H, SCR2_R = 0.30, 0.225, 0.03                  # screen (4:3), corner r
SCR2_CY = 0.017                                              # screen centre above the cabinet centre
DIAL_K = 0.56                                                # dials at 0.56 x the F1 dial (r 6.4 cm)
DIAL_U, DIAL_Z = 0.278, 1.595
TILE_U = (-0.2175, -0.0725, 0.0725, 0.2175)
TILE_Z = (1.285, 1.220)
STRIKE_Z = 1.150
LEDGE_Z0, LEDGE_Z1, LEDGE_D = 0.93, 1.00, 0.20             # the control ledge: bottom, top, depth out of the plate
STICK_U, LEVER_U = -0.165, 0.165
LEVER_DEG_CLICK, LEVER_CLICKS_IN, LEVER_CLICKS_OUT = 3.5, 12, 2


def DF(w=DS_T):
    return T(w, 0, 0) @ FACE['+X']


def _dk_station_panel():
    scr_mat = F6D.get('mat_screen')
    a = Asset('SM_DockStation_Panel', 'Docking station (F7D.3; Docs/Art/Docking_Brief.md section 2): a slate wall panel 70 W x 114 H (Z 88-202) on bulkhead A\'s cabin face at Jake\'s circled spot, outboard of the CYCLE twin. Hull Cream header DOCKING CONTROL with a Gibby badge; a chunky 60s wall CRT (Hull Cream cabinet 40 x 34, 15 deep, its bottom at Z 141 so the operator sees the lamps under it, chrome bezel) whose 30 x 22.5 (4:3) screen, domed 1 cm, is on MATERIAL SLOT 1 = M_HullCamScreen (the Hull-O-Vision tech: real 0-1 UVs, U right, V down in Unreal); a Starlight crosshair with Ink edges painted on the glass (lines with a centre gap, a centre circle r 3, ticks every 2.5 cm, corner brackets); OBJECTS ON SCREEN ARE CLOSER THAN THEY APPEAR on the cabinet\'s plate; RANGE (0-40 m, orange under 5 m) and CLOSING (0-3 m/s: green to 0.6, orange to 1.5, red above) dials either side (F1 dial family at 0.56 scale); eight annunciator tile seats in two rows; STRIKES with three triangle seats; the parking beeper grille; a walnut-topped control ledge at Z 93-100 with the RCS stick boot (left) and the IN / HOLD / OUT lever quadrant (right, 14 detent ticks); a taped card on the wall under the panel: BACK IN SLOWLY. / THE STATION IS BIGGER THAN US. Pivot = bulkhead A\'s Stage9 socket (the cabin face at floor level, HF Y +152): +X out of the wall, +Y the reader\'s right, +Z up. Sockets Screen, Needle_Range, Needle_Closing, Tile_<Name> x 8, Strike_1..3, Stick, Lever, Beeper, Operator, OperatorEye. UCX: one box.')
    a.section = 'Docking'
    a.mats = [MAT, scr_mat] if scr_mat is not None else [MAT]
    cz = (DS_Z0 + DS_Z1) / 2
    H = DS_Z1 - DS_Z0
    # back plate and chrome lip
    a.add(bm_extrude(rrect(DS_W, H, 0.03, 3, 0, cz), 0.0, DS_T, cham=0.006, back=False), 'PanelSlate', mat=DF(0.0))
    o_ = rrect(DS_W + 0.02, H + 0.02, 0.04, 3, 0, cz)
    i_ = rrect(DS_W - 0.004, H - 0.004, 0.028, 3, 0, cz)
    a.add(bm_band(o_ + o_[:1], i_ + i_[:1], 0.0, DS_T + 0.006), 'ChromeTrim', mat=DF(0.0), smooth_angle=50)
    for su in (-1, 1):
        for zz in (DS_Z0 + 0.025, DS_Z1 - 0.025):
            a.add(rivet(0.008, 5), 'ChromeTrim', mat=DF() @ T(su * (DS_W / 2 - 0.025), zz, 0))
    # header
    HZ = DS_Z1 - 0.045
    a.add(bm_extrude(rrect(0.62, 0.064, 0.008, 2, 0, HZ), 0.0, 0.004, back=False), 'HullCream', mat=DF())
    badge(a, 0.026, DF(DS_T + 0.004) @ T(-0.275, HZ, 0))
    text(a, 'DOCKING CONTROL', 0.040, 'Ink', DF(), 0.025, HZ, 0.0045, max_w=0.50, res=1)
    # ---- the CRT
    FR = DF(DS_T) @ T(0, MON_CZ, 0)                         # cabinet face frame origin at the plate (z out)
    a.add(bm_extrude(rrect(MON_W2, MON_H2, 0.045, 3), 0.0, MON_D, cham=0.018), 'HullCream', mat=FR, smooth_angle=50)
    a.add(bm_extrude(rrect(MON_W2 + 0.03, MON_H2 + 0.03, 0.05, 3), 0.0, 0.02, cham=0.006, back=False), 'PanelSlate', mat=FR)
    # a little slate visor over the screen
    a.add(bm_box(MON_W2 - 0.05, 0.05, 0.012, 0.004, 1), 'PanelSlate', mat=FR @ T(0, MON_H2 / 2 - 0.01, MON_D + 0.02) @ R(-20, 0, 0))
    SF = FR @ T(0, SCR2_CY, MON_D)                          # screen frame on the cabinet face
    BZ = 0.022
    O = rrect(SCR2_W + 2 * BZ, SCR2_H + 2 * BZ, SCR2_R + BZ, 3)
    I_ = rrect(SCR2_W, SCR2_H, SCR2_R, 3)
    bz = bmesh.new()
    o0 = [bz.verts.new((x, y, 0.0)) for x, y in O]
    o1 = [bz.verts.new((x, y, 0.012)) for x, y in O]
    i1 = [bz.verts.new((x, y, 0.012)) for x, y in I_]
    i0 = [bz.verts.new((x, y, 0.002)) for x, y in I_]
    for ra, rb, want in ((o0, o1, 'out'), (o1, i1, 'up'), (i1, i0, 'in')):
        for i in range(len(O)):
            j = (i + 1) % len(O)
            f = bz.faces.new((ra[i], ra[j], rb[j], rb[i]))
            f.normal_update()
            c = f.calc_center_median()
            d = Vector((c.x, c.y, 0)).normalized()
            ok = f.normal.z > 0 if want == 'up' else (f.normal.dot(d) > 0) == (want == 'out')
            if not ok:
                f.normal_flip()
    a.add(bz, 'ChromeTrim', mat=SF, smooth_angle=50)
    a.add(bm_flat_polys([I_], 0.001), 'Ink', mat=SF)
    hw, hh = SCR2_W / 2, SCR2_H / 2
    sb = bmesh.new()
    G = []
    for i in range(11):
        col = []
        for j in range(9):
            x, y = -hw + SCR2_W * i / 10, -hh + SCR2_H * j / 8
            if i in (0, 10) and j in (0, 8):
                sx, sy = (1 if i else -1), (1 if j else -1)
                x = sx * (hw - SCR2_R + SCR2_R * math.cos(math.radians(45)))
                y = sy * (hh - SCR2_R + SCR2_R * math.sin(math.radians(45)))
            col.append(sb.verts.new((x, y, dk_dome_z(x, y, hw, hh))))
        G.append(col)
    for i in range(10):
        for j in range(8):
            sb.faces.new((G[i][j], G[i + 1][j], G[i + 1][j + 1], G[i][j + 1]))
    a.add(sb, None, mat=SF, mat_index=1 if scr_mat is not None else 0, planar=True, smooth_angle=60)
    DK['screen_frame_local'] = SF
    # the painted crosshair: Ink under-stroke 6 mm, Starlight stroke 3.5 mm on top (lifted 1.0 / 1.6 mm off the glass)
    zf = lambda x, y: dk_dome_z(x, y, hw, hh)
    gap, cr = 0.045, 0.030
    for sw_, w_, lift in (('Ink', 0.0065, 0.0010), ('Starlight', 0.0035, 0.0016)):
        for p0, p1 in (((-hw + 0.012, 0), (-gap, 0)), ((gap, 0), (hw - 0.012, 0)), ((0, -hh + 0.012), (0, -gap)), ((0, gap), (0, hh - 0.012))):
            dk_strip(a, p0, p1, w_, sw_, SF, zf, lift)
        dk_ring_strokes(a, 0, 0, cr, w_, sw_, SF, zf, lift)
        for t_ in (0.025 * k for k in range(1, 6)):       # ticks every 2.5 cm along both lines (the 5 cm ones longer)
            L = 0.012 if round(t_ / 0.025) % 2 == 0 else 0.007
            for s_ in (-1, 1):
                if gap < t_ < hw - 0.015:
                    dk_strip(a, (s_ * t_, -L / 2), (s_ * t_, L / 2), w_, sw_, SF, zf, lift)
                if gap < t_ < hh - 0.015:
                    dk_strip(a, (-L / 2, s_ * t_), (L / 2, s_ * t_), w_, sw_, SF, zf, lift)
        # corner brackets: the "berth fills the screen" box at about 1.5 m
        bx, by, bl = 0.085, 0.064, 0.022
        for sx in (-1, 1):
            for sy in (-1, 1):
                dk_strip(a, (sx * bx, sy * by), (sx * (bx - bl), sy * by), w_, sw_, SF, zf, lift)
                dk_strip(a, (sx * bx, sy * by), (sx * bx, sy * (by - bl)), w_, sw_, SF, zf, lift)
    # the plate under the screen and the two knobs
    PL = FR @ T(0, -MON_H2 / 2 + 0.024, MON_D)
    a.add(bm_extrude(rrect(0.30, 0.022, 0.004, 2), 0.0, 0.003, back=False), 'Starlight', mat=PL)
    text(a, 'OBJECTS ON SCREEN ARE CLOSER THAN THEY APPEAR', 0.0105, 'Ink', PL, 0, 0, 0.0035, max_w=0.285, res=1)
    for kx in (-0.17, 0.17):
        a.add(bm_cyl(0.011, 0.012, 10), 'ChromeTrim', mat=PL @ T(kx, 0.0, 0.006))
    a.socket('Screen', mat=DF(DS_T + MON_D + 0.012) @ T(0, MON_CZ + SCR2_CY, 0) @ FACE['+X'].inverted() @ Matrix.Identity(4))
    # ---- dials
    DK['dial_frames'] = {}
    for nm, su, bands, legend, labels in (
            ('Range', -1, [(0.0, 5 / 40, 'ShuttleOrange', 'sq')], 'RANGE M', [(0.0, '0'), (0.5, '20'), (1.0, '40')]),
            ('Closing', 1, [(0.0, 0.2, 'GoGreen', 'dot'), (0.2, 0.5, 'ShuttleOrange', 'sq'), (0.5, 1.0, 'HazardRed', 'tri')],
             'CLOSING M/S', [(0.0, '0'), (0.5, '1.5'), (1.0, '3')])):
        Fd = m_on((DS_T, su * DIAL_U, DIAL_Z), (0, 0, 1), (1, 0, 0))
        dk_dial(a, Fd, DIAL_K, bands, legend, labels)
        a.socket('Needle_' + nm, mat=Fd @ T(0, 0, 0.05 * DIAL_K))
        DK['dial_frames'][nm] = Fd
    # ---- annunciator seats: chrome frames round eight tile seats, the strike seats, labels
    tiles = [('StandBy', 'Starlight_Glow'), ('YouHaveControl', 'SignalBlue_Glow'), ('AutoHasControl', 'ShuttleOrange_Glow'),
             ('TugHasControl', 'ShuttleOrange_Glow'), ('OnCentre', 'GoGreen_Lamp'), ('TooFast', 'HazardRed_Glow'),
             ('WaveOff', 'ShuttleOrange_Glow'), ('BerthClosed', 'HazardRed_Glow')]
    a.add(bm_extrude(rrect(0.62, 0.155, 0.012, 2, 0, (TILE_Z[0] + TILE_Z[1]) / 2 - 0.005), 0.0, 0.003, back=False), 'Ink', mat=DF())
    DK['tile_frames'] = {}
    for idx, (nm, sw) in enumerate(tiles):
        u, z = TILE_U[idx % 4], TILE_Z[idx // 4]
        o_ = rrect(0.140, 0.064, 0.008, 2, u, z)
        i_ = rrect(0.131, 0.0555, 0.006, 2, u, z)
        a.add(bm_band(o_ + o_[:1], i_ + i_[:1], 0.003, 0.009), 'ChromeTrim', mat=DF(), smooth_angle=50)
        Ft = m_on((DS_T + 0.007, u, z), (0, 0, 1), (1, 0, 0))
        a.socket('Tile_' + nm, mat=Ft)
        DK['tile_frames'][nm] = Ft
    text_left(a, 'STRIKES', 0.016, 'HullCream', DF(), -0.29, STRIKE_Z, 0.0005, res=1)
    for k in range(3):
        u = -0.17 + 0.05 * k
        a.add(bm_extrude(ngon(0.019, 12, u, STRIKE_Z), 0.0, 0.006, back=False), 'ChromeTrim', mat=DF())
        Fs = m_on((DS_T + 0.006, u, STRIKE_Z), (0, 0, 1), (1, 0, 0))
        a.socket(f'Strike_{k + 1}', mat=Fs)
        DK.setdefault('strike_frames', []).append(Fs)
    # the beeper: a chrome grille with slots, BEEP-O-MATIC
    GU = 0.20
    a.add(bm_extrude(ngon(0.030, 16, GU, STRIKE_Z), 0.0, 0.008, cham=0.003, back=False), 'ChromeTrim', mat=DF())
    for k in range(5):
        yy = STRIKE_Z - 0.016 + 0.008 * k
        half = math.sqrt(max(0.0, 0.022 ** 2 - (yy - STRIKE_Z) ** 2))
        a.add(bm_flat_polys([rect(GU - half, yy - 0.0018, GU + half, yy + 0.0018)], 0.0085), 'Ink', mat=DF())
    text(a, 'BEEP-O-MATIC', 0.011, 'HullCream', DF(), 0.085, STRIKE_Z, 0.0005, max_w=0.09, res=1)
    a.socket('Beeper', (DS_T + 0.01, GU, STRIKE_Z))
    # ---- the control ledge: slate body, walnut top inset, chrome nosing, two brackets
    lw = 0.66
    a.add(bm_box(LEDGE_D, lw, LEDGE_Z1 - LEDGE_Z0, 0.01, 1), 'PanelSlate', (DS_T + LEDGE_D / 2, 0, (LEDGE_Z0 + LEDGE_Z1) / 2))
    a.add(bm_box(LEDGE_D - 0.03, lw - 0.03, 0.004), 'WalnutVeneer', (DS_T + LEDGE_D / 2 - 0.005, 0, LEDGE_Z1 + 0.002))
    a.add(bm_box(0.012, lw + 0.004, 0.02, 0.004, 1), 'ChromeTrim', (DS_T + LEDGE_D, 0, LEDGE_Z1 - 0.01))
    for su in (-1, 1):
        a.add(bm_prism([(0.0, 0.0), (0.0, -0.12), (0.12, 0.0)], -0.012, 0.012), 'PanelSlate',
              mat=T(DS_T, su * (lw / 2 - 0.05), LEDGE_Z0) @ R(90, 0, 0))
    # stick boot: chrome ring and an Ink rubber gaiter
    SX = DS_T + LEDGE_D / 2
    a.add(bm_cyl(0.034, 0.008, 16), 'ChromeTrim', (SX, STICK_U, LEDGE_Z1 + 0.004))
    a.add(bm_cyl(0.026, 0.024, 12, r2=0.012), 'Ink', (SX, STICK_U, LEDGE_Z1 + 0.008 + 0.012))
    a.socket('Stick', (SX, STICK_U, LEDGE_Z1 + 0.026))
    # labels round the stick on the walnut: arrows UP / DN / L / R as Hull Cream ticks
    for ang, lbl in ((0, 'UP'), (180, 'DN')):
        F_ = T(SX + (-0.05 if ang == 0 else 0.05), STICK_U, LEDGE_Z1 + 0.0045) @ R(0, 0, 90)
        text(a, lbl, 0.011, 'HullCream', F_, 0, 0, 0.0, res=1)
    for su, lbl in ((-1, 'L'), (1, 'R')):
        F_ = T(SX, STICK_U + su * 0.05, LEDGE_Z1 + 0.0045) @ R(0, 0, 90)
        text(a, lbl, 0.012, 'HullCream', F_, 0, 0, 0.0, res=1)
    # lever quadrant: a chrome plate along X with the slot, 14 detent ticks, IN (wall end) / HOLD / OUT (your end)
    LX0 = DS_T + LEDGE_D / 2 + 0.01
    piv_z = LEDGE_Z1 - 0.03                                  # the hinge is under the plate
    a.add(bm_box(0.15, 0.04, 0.004, 0.002, 1), 'ChromeTrim', (LX0 - 0.03, LEVER_U, LEDGE_Z1 + 0.002))
    a.add(bm_box(0.12, 0.010, 0.002), 'Ink', (LX0 - 0.033, LEVER_U, LEDGE_Z1 + 0.0045))
    arm = 0.10

    hz = LEDGE_Z1 + 0.005 - piv_z + arm               # the handle's height over the hinge: ticks sit under it
    for c in range(-LEVER_CLICKS_IN, LEVER_CLICKS_OUT + 1):
        x_ = LX0 + math.sin(math.radians(c * LEVER_DEG_CLICK)) * hz
        big = c in (0, -4, -8, -12, 2)
        for sy in (-1, 1):
            a.add(bm_box(0.0022, 0.016 if big else 0.009, 0.0012), 'HullCream' if c == 0 else 'Ink',
                  (x_, LEVER_U + sy * (0.033 if big else 0.0295), LEDGE_Z1 + 0.0045))
    for lbl, x_ in (('IN', LX0 + math.sin(math.radians(-LEVER_CLICKS_IN * LEVER_DEG_CLICK)) * hz - 0.012),
                    ('HOLD', LX0 + 0.0), ('OUT', LX0 + math.sin(math.radians(LEVER_CLICKS_OUT * LEVER_DEG_CLICK)) * hz + 0.016)):
        F_ = T(x_, LEVER_U + 0.068, LEDGE_Z1 + 0.0045) @ R(0, 0, 90)
        text(a, lbl, 0.011, 'HullCream', F_, 0, 0, 0.0, res=1)
    a.socket('Lever', (LX0, LEVER_U, piv_z))
    DK['lever_piv'] = (LX0, LEVER_U, piv_z)
    # the taped card under the ledge
    CF = DF(0.0) @ T(0.0, 0.825, 0.001) @ R(0, 0, -1.5)
    a.add(bm_flat_polys([rect(-0.21, -0.03, 0.21, 0.03)]), 'Starlight', mat=CF)
    text(a, 'BACK IN SLOWLY.', 0.020, 'Ink', CF, 0, 0.011, 0.0005, max_w=0.39, res=1)
    text(a, 'THE STATION IS BIGGER THAN US.', 0.0135, 'Ink', CF, 0, -0.014, 0.0005, max_w=0.39, res=1)
    for sx, g_ in ((-1, 20), (1, -15)):
        a.add(bm_flat_polys([rot2(rect(-0.01, -0.022, 0.01, 0.022), g_, sx * 0.21, 0.02)], 0.0008), 'Regolith', mat=CF)
    # operator: where the standing operator's feet go, and the eye (looks at the screen)
    a.socket('Operator', mat=T(0.62, 0, 0) @ R(0, 0, 180))
    eye = Vector((0.62, 0.0, 1.64))
    tgt = Vector((DS_T + MON_D, 0.0, MON_CZ - 0.05))
    a.socket('OperatorEye', mat=m_on(eye, (tgt - eye).normalized(), Vector((0, 0, 1)) - (tgt - eye).normalized() * (tgt - eye).normalized().z))
    a.col((DS_T + LEDGE_D + 0.01, DS_W + 0.02, DS_Z1 - DS_Z0 + 0.02), (0.5 * (DS_T + LEDGE_D + 0.01), 0, (DS_Z0 + DS_Z1) / 2))

    # ---- moving parts
    nd = Asset('SM_DockStation_DialNeedle', 'Docking station dial needle (RANGE and CLOSING): an Ink tapered blade 5 cm along local +X (12 o\'clock at rotation 0) with a chrome hub cap. Pivot at the hub (panel sockets Needle_Range / Needle_Closing); value v (0..1) = rotation about local +Z, angle = 135 - 270 v deg. RANGE v = range / 40 m; CLOSING v = closing speed / 3 m/s. No collision.', nocol=True)
    nd.section = 'Docking'
    nd.add(bm_prism([(0.0, -0.0045), (0.050, -0.0014), (0.050, 0.0014), (0.0, 0.0045)], 0.0, 0.002), 'Ink')
    nd.add(bm_cyl(0.008, 0.004, 10), 'ChromeTrim', (0, 0, 0.003))
    st = Asset('SM_DockStation_Stick', 'Docking station RCS stick: a chrome shaft r 0.9 x 8 cm and a Hi-Vis Yellow ball knob r 2.2 with an Ink thumb ring on top, on a slate collar r 1.6. Pivot = the boot top (panel socket Stick), +Z up the shaft, +X out of the wall (toward the operator), +Y the operator\'s right. Tilt up to 18 deg: about local X for sideways (A / D: a negative X roll tips the knob toward +Y, the operator\'s right), about local Y for up / down (W tips it toward the wall: the ship rises). No collision.', nocol=True)
    st.section = 'Docking'
    st.add(bm_cyl(0.016, 0.02, 10), 'PanelSlate', (0, 0, 0.01))
    st.add(bm_cyl(0.009, 0.08, 8), 'ChromeTrim', (0, 0, 0.06))
    st.add(bm_sphere(0.022, 12, 8), 'HiVisYellow', (0, 0, 0.112))
    st.add(bm_torus(0.011, 0.0032, 12, 6), 'Ink', (0, 0, 0.1305))
    lv = Asset('SM_DockStation_Lever', f'Docking station IN / HOLD / OUT lever: a chrome arm r 0.7 rising {arm * 100:.0f} cm from the hinge to a Hi-Vis Yellow T handle (8 wide, r 1.3) with Ink end caps. Pivot = the hinge under the quadrant (panel socket Lever), +Z up the arm at HOLD, +X out of the wall. Rotation about local Y: 0 = HOLD, each detent click {LEVER_DEG_CLICK} deg (0.25 m/s); IN (toward the wall) = negative, up to -{LEVER_CLICKS_IN * LEVER_DEG_CLICK:.0f} deg at 3 m/s; OUT = positive, up to +{LEVER_CLICKS_OUT * LEVER_DEG_CLICK:.0f} deg at 0.5 m/s. No collision.', nocol=True)
    lv.section = 'Docking'
    lv.add(bm_cyl(0.007, arm, 8), 'ChromeTrim', (0, 0, arm / 2))
    lv.add(bm_cyl(0.013, 0.08, 10), 'HiVisYellow', mat=T(0, 0, arm + 0.008) @ R(90, 0, 0))
    for sy in (-1, 1):
        lv.add(bm_cyl(0.0135, 0.008, 10), 'Ink', mat=T(0, sy * 0.042, arm + 0.008) @ R(90, 0, 0))
    lv.add(bm_cyl(0.012, 0.02, 10), 'PanelSlate', mat=R(90, 0, 0))
    # ---- the lamps
    dk_tile_set('StandBy', 'STAND BY', 'Starlight_Glow', 'bar', note='Lit before the hand-off (the station is manned or not, nothing to do yet). ')
    dk_tile_set('YouHaveControl', 'YOU HAVE / CONTROL', 'SignalBlue_Glow', 'diamond', note='Lit steady while the manned station has the back-in (with the hand-off chime). Signal Blue matches the cockpit DOCKING STN lamp. ')
    dk_tile_set('AutoHasControl', 'AUTO HAS / CONTROL', 'ShuttleOrange_Glow', 'square', note='Lit steady while AUTO flies the back-in (caution orange: Gibby\'s bargain autopilot). ')
    dk_tile_set('TugHasControl', 'TUG HAS / CONTROL', 'ShuttleOrange_Glow', 'square', note='Lit steady on a TOWED ship. ')
    dk_tile_set('OnCentre', 'ON CENTRE', 'GoGreen_Lamp', 'circle', note='Lit when the offset is within 0.6 m. ')
    dk_tile_set('TooFast', 'TOO FAST', 'HazardRed_Glow', 'tri', blink=True, note='Blinks when the closing speed is over 0.6 m/s inside 5 m. ')
    dk_tile_set('WaveOff', 'WAVE-OFF', 'ShuttleOrange_Glow', 'square', note='Lit steady through an AUTO go-around (with the buzzer). ')
    dk_tile_set('BerthClosed', 'BERTH / CLOSED', 'HazardRed_Glow', 'tri', blink=True, note='Blinks after the third AUTO miss (the berth is refused). ')
    for st_ in ('Off', 'On'):
        s = Asset(f'SM_DockStation_Strike_{st_}', f'Docking station strike lamp (placed three times, Strike_1..3): a triangle lens side 3.2 in the chrome cup, {"lit HazardRed_Glow on MI_Palette_Lamp with an Ink !, steady (a strike stays lit for the docking)" if st_ == "On" else "off: Panel Slate (steady red lamps keep the Panel Slate off)"}. Pivot = the seat centre, +Z out, +X up. No collision.', nocol=True)
        s.section = 'Docking'
        s.add(bm_extrude(ngon(0.0185, 3, 0, -0.002, rot=90), -0.002, 0.004, cham=0.001, back=False),
              'HazardRed_Glow' if st_ == 'On' else 'PanelSlate', mat=HB_F)
        s.add(bm_flat_polys([rect(-0.0016, -0.003, 0.0016, 0.006), ngon(0.0018, 6, 0, -0.0068)], 0.0042),
              'Ink' if st_ == 'On' else 'Regolith', mat=HB_F)
    # the cockpit DOCKING STN lamp (a small tile; editor-operator seats it on the console beside the AUTO cap)
    dk_tile_set('DockingStn', 'DOCKING / STN', 'SignalBlue_Glow', 'diamond', w=0.10, h=0.045,
                note='The COCKPIT repeater (F7D.3): lit while the docking station has control; mount on the console beside the AUTO cap (editor-operator picks the spot on the pedestal). ')
    for st_ in ('Off', 'On'):
        ASSETS[f'SM_DockStation_Tile_DockingStn_{st_}'].name = f'SM_FlightDeck_DockStnLamp_{st_}'
        ASSETS[f'SM_FlightDeck_DockStnLamp_{st_}'] = ASSETS.pop(f'SM_DockStation_Tile_DockingStn_{st_}')


# ================================================================ the DOCK camera pod (aft face)
def _dk_dock_cam():
    a = Asset('SM_ShipExt_DockCam', f'DOCK camera pod (F7D.3, F7D.9): a small chrome 60s reversing camera on the aft face above the rear door, on the berth axis. A slate mount plate 18 x 14 x 1.5 with four chrome rivets; a chrome bullet housing r 6.5 from the plate to {DOCK_CAM_LENS - 2:.1f} out; a Panel Slate sun visor over the front; an Ink-lined lens hood r 5.5 and the Ink glass r 4.2 with a Starlight glint; DOCK stencilled on both sides (Ink, cap 2.2); a Hi-Vis tally lamp dot on the top. Pivot = the plate\'s back centre = the camera axis: place on the aft face at HF (-10, 0, {DOCK_CAM_Z:.0f}) with yaw 180 (+X = the view, straight aft; it clears the home lamp, top 326.5, by 9.5 cm and the hazard band and top rail far below). Socket Lens (the capture origin on the glass, +X along the view, +Z picture up). Brief: capture FOV {DOCK_FOV:.0f} deg horizontal, 160 x 120. UCX: one box.')
    a.section = 'Docking'
    a.add(bm_box(0.015, 0.18, 0.14, 0.004, 1), 'PanelSlate', (0.0075, 0, 0))
    for sy in (-1, 1):
        for sz in (-1, 1):
            a.add(rivet(0.008, 5), 'ChromeTrim', mat=T(0.015, sy * 0.07, sz * 0.052) @ R(0, 90, 0))
    L = DOCK_CAM_LENS / 100.0
    a.add(lathe_wind([(0.050, 0.0), (0.065, 0.02), (0.065, L - 0.03), (0.060, L - 0.02)], 16), 'ChromeTrim',
          mat=T(0.015, 0, 0) @ R(0, 90, 0), smooth_angle=50)
    a.add(lathe_wind([(0.060, L - 0.02), (0.058, L - 0.005), (0.044, L - 0.005), (0.044, L - 0.03)], 16), 'Ink',
          mat=T(0.015, 0, 0) @ R(0, 90, 0), smooth_angle=50)
    a.add(bm_disc(0.044, 16), 'Ink', mat=T(0.015 + L - 0.026, 0, 0) @ R(0, 90, 0))
    a.add(bm_flat_polys([rot2(rect(-0.018, -0.004, 0.018, 0.004), 45, -0.012, 0.012)], 0.0005), 'Starlight',
          mat=T(0.015 + L - 0.026, 0, 0) @ R(0, 90, 0) @ R(0, 0, 90))
    a.add(bm_box(L * 0.75, 0.15, 0.008, 0.003, 1), 'PanelSlate', mat=T(0.015 + L * 0.55, 0, 0.072) @ R(0, -6, 0))
    a.add(bm_sphere(0.008, 8, 4), 'HiVis_Glow', (0.06, 0, 0.068))
    for sy, Fc in ((1, FACE['+Y']), (-1, FACE['-Y'])):
        text(a, 'DOCK', 0.022, 'Ink', T(0.015 + L * 0.45, sy * 0.0655, 0) @ Fc, 0, 0, 0.0, max_w=0.10, res=1)
    a.socket('Lens', (0.015 + L - 0.026 + 0.001, 0, 0))
    a.col((0.015 + L, 0.18, 0.16), ((0.015 + L) / 2, 0, 0.01))
    DK['lens_local'] = T(0.015 + L - 0.026 + 0.001, 0, 0)


# ================================================================ Gibby's Orbital Depot: berth 3
def _dk_lamp_mat():
    """Material slot 1 of SM_Depot_Berth (MI_Palette_Lamp in Unreal): a copy of the palette material with the emissive
    mask at strength 1.0, the way section 8's M_Palette_Lamp stand-in is made (that one is created later in the run)."""
    m = bpy.data.materials.get('M_Palette_BerthLamp')
    if m is None:
        m = MAT.copy()
        m.name = 'M_Palette_BerthLamp'
        next(n for n in m.node_tree.nodes if n.type == 'MATH').inputs[1].default_value = 1.0
    return m


def _dk_berth():
    a = Asset('SM_Depot_Berth', 'Gibby\'s Orbital Depot, berth 3 (F7D.9; Docs/Art/Docking_Brief.md section 4). Built in HF at a clean dock: pivot = the HF origin, so the actor goes at the ship\'s ShipExt transform when docked and the nav pose moves it in flight (ShipExteriorRoot Destination layer). The docking collar: a door-shaped ring the aft face backs into (opening Y +-94, Z -2..234; outside Y +-108, Z -16..248, so it clears the arch rails, the fuel port at Y +120 and the home lamp), an Ink rubber seal on its face at X -13.5, a chrome lip, a Station Panel body 42 deep with a Hi-Vis / Ink hazard band, four Ink dock bumpers, two latch hinges (SM_Depot_Latch); two diagonal arms to the gantry. The gantry 1.9 m aft: two tapered Googie pylons (Station Panel, Shuttle Orange caps) at Y +-300 from a lower beam under the deck (Z -160) to the beam at Z 445-475; BERTH 3 and GOPHER ONLY boards on top of the beam; the target board hung on two chrome hangers: a Hull Cream disc r 90 at X -172 centred on the DOCK camera axis (Z 342) with Ink rings (r 82-90, 48-54, 16-21) and thin Ink cross lines, and the standoff: a chrome post 50 cm toward the ship carrying a bold Ink cross (arms 44 x 8). Aligned, the standoff cross sits in the centre ring. Under the deck the lower beam joins the pier stub (the station mesh carries the rest of the pier). Sockets Target (the board centre, +X toward the ship), Standoff (the cross centre), CollarFace (the seal\'s centre at the contact plane), Latch_L / Latch_R, WaveOff_L / WaveOff_R, Lights (the HF origin, for SM_Depot_BerthLights_*). No collision (Destination scenery; the level\'s deck carries the walking).', nocol=True)
    a.section = 'Docking'
    a.mats = [MAT, _dk_lamp_mat()]           # slot 1 = MI_Palette_Lamp: the lit target face (DOCK camera feed fix)
    H = lambda x, y, z: bh(x, y, z)
    # ---- the collar (drawn in the YZ plane, extruded along -X); drawing frame CF: x = Blender +Y (HF -Y), y = Z, z = +X
    CF = lambda x_cm: T(x_cm / 100.0, 0, 0) @ FACE['+X']
    cz_i = (COL_IN_B + COL_IN_T) / 200.0
    cz_o = (COL_OUT_B + COL_OUT_T) / 200.0

    def door_shape(w, b, t, rt, rb, n=6):
        """Door-shaped outline (cm in, metres out): bottom corners r rb, top corners r rt; CCW."""
        w, b, t, rt, rb = w / 100, b / 100, t / 100, rt / 100, rb / 100
        pts = []
        for cx, cy, a0, rr in ((w - rb, b + rb, 270, rb), (w - rt, t - rt, 0, rt), (-w + rt, t - rt, 90, rr if False else rt), (-w + rb, b + rb, 180, rb)):
            for k in range(n + 1):
                g = math.radians(a0 + 90 * k / n)
                pts.append((cx + rr * math.cos(g), cy + rr * math.sin(g)))
        return pts
    outer = door_shape(COL_OUT_W, COL_OUT_B, COL_OUT_T, 40, 6)
    inner = door_shape(COL_IN_W, COL_IN_B, COL_IN_T, 30, 3)
    seal_o = door_shape(COL_OUT_W - 1, COL_OUT_B + 1, COL_OUT_T - 1, 39, 6)
    seal_i = door_shape(COL_IN_W + 1.5, COL_IN_B - 1.5, COL_IN_T + 1.5, 31.5, 3)
    # body (Station Panel) from the lip back
    a.add(bm_band(outer + outer[:1], inner + inner[:1], 0.0, (COL_DEPTH - 6) / 100.0), 'StationPanel',
          mat=CF(COL_FRONT - COL_DEPTH), smooth_angle=35)
    # hazard band round the outside (a ring 2 mm proud, 45 deg stripes approximated by alternating chunks along the outline)
    band_o = [(x * 1.0, y * 1.0) for x, y in door_shape(COL_OUT_W + 0.4, COL_OUT_B - 0.4, COL_OUT_T + 0.4, 40.4, 6.4)]
    nseg = len(band_o)
    per = []
    acc = 0.0
    for i in range(nseg):
        per.append(acc)
        acc += (Vector(band_o[(i + 1) % nseg]) - Vector(band_o[i])).length
    stripe = 0.16
    for i in range(nseg):
        p0, p1 = Vector(band_o[i]), Vector(band_o[(i + 1) % nseg])
        L_ = (p1 - p0).length
        if L_ < 1e-6:
            continue
        nsub = max(1, int(math.ceil(L_ / 0.04)))
        for s in range(nsub):
            q0 = p0.lerp(p1, s / nsub)
            q1 = p0.lerp(p1, (s + 1) / nsub)
            mid = per[i] + L_ * (s + 0.5) / nsub
            sw = 'HiVisYellow' if int(mid / stripe) % 2 == 0 else 'Ink'
            d = (q1 - q0).normalized()
            nrm = Vector((d.y, -d.x))
            b = bmesh.new()
            # a strip on the outside wall from X front-0.08 to front-0.22
            v = [b.verts.new((COL_FRONT / 100 - 0.08, q0.x, q0.y)), b.verts.new((COL_FRONT / 100 - 0.08, q1.x, q1.y)),
                 b.verts.new((COL_FRONT / 100 - 0.22, q1.x, q1.y)), b.verts.new((COL_FRONT / 100 - 0.22, q0.x, q0.y))]
            b.faces.new(v)
            orient(b, lambda c, n_=nrm: Vector((0, n_.x, n_.y)))
            a.add(b, sw, mat=Matrix.Identity(4))
    # the chrome lip and the Ink seal
    a.add(bm_band(outer + outer[:1], inner + inner[:1], 0.0, 0.03), 'ChromeTrim', mat=CF(COL_FRONT - 6.0), smooth_angle=35)
    a.add(bm_band(seal_o + seal_o[:1], seal_i + seal_i[:1], 0.0, 0.03), 'Ink', mat=CF(COL_FRONT - 3.0), smooth_angle=35)
    # the four bumpers (Ink rubber blocks on the lip, 1 mm behind the seal face)
    for y_, z_ in ((-1, 0.20), (1, 0.20), (-1, 1.95), (1, 1.95)):
        a.add(bm_box(0.06, 0.10, 0.16, 0.015, 1), 'Ink', (COL_FRONT / 100 - 0.06, y_ * (COL_OUT_W + COL_IN_W) / 200, z_))
    # the floor plate across the sill (Hi-Vis edge), so the collar reads as "walk through here"
    a.add(bm_box(COL_DEPTH / 100, 2 * COL_IN_W / 100, 0.02), 'PanelSlate', (COL_FRONT / 100 - COL_DEPTH / 200, 0, -0.01))
    a.add(bm_box(0.05, 2 * COL_IN_W / 100, 0.003), 'HiVisYellow', (COL_FRONT / 100 - 0.03, 0, 0.0015))
    # latch hinges (the latches are their own mesh) and their sockets: on each side at Z 120, on the outside wall
    for side, nm in ((1, 'L'), (-1, 'R')):                 # Blender +Y = HF port = the camera's right
        yb = side * (COL_OUT_W / 100 + 0.01)
        a.add(bm_box(0.12, 0.03, 0.16, 0.006, 1), 'PanelSlate', (COL_FRONT / 100 - 0.12, yb, 1.20))
        a.socket(f'Latch_{nm}', mat=m_on((COL_FRONT / 100 - 0.12, yb + side * 0.015, 1.20), (1, 0, 0), (0, side, 0)))
    # ---- the gantry
    gx = GANTRY_X / 100
    for side in (1, -1):
        y0 = side * PYL_Y / 100
        # tapered Googie pylon from the lower beam (Z -1.6) to the top cap (Z 5.15)
        a.add(bm_cyl(0.26, 6.75, 4, r2=0.15), 'StationPanel', mat=T(gx, y0, -1.6 + 3.375) @ R(0, 0, 45))
        a.add(bm_cyl(0.20, 0.28, 4, r2=0.12), 'ShuttleOrange', mat=T(gx, y0, 5.15 + 0.14) @ R(0, 0, 45))
        a.add(bm_box(0.36, 0.36, 0.10, 0.02, 1), 'ShuttleOrange', (gx, y0, BEAM_Z0 / 100 - 0.06))
        # diagonal arm from the collar's side to the pylon (chrome tube)
        p0 = Vector((COL_FRONT / 100 - COL_DEPTH / 100 + 0.04, side * (COL_OUT_W / 100 - 0.02), 1.90))
        p1 = Vector((gx + 0.05, side * (PYL_Y / 100 - 0.12), 2.10))
        a.add(tube3d([p0, p1], 0.05, 8), 'ChromeTrim')
        q0 = Vector((COL_FRONT / 100 - COL_DEPTH / 100 + 0.04, side * (COL_OUT_W / 100 - 0.02), 0.30))
        q1 = Vector((gx + 0.05, side * (PYL_Y / 100 - 0.10), 0.10))
        a.add(tube3d([q0, q1], 0.04, 8), 'ChromeTrim')
        a.socket(f'WaveOff_{"L" if side > 0 else "R"}', mat=m_on((gx, y0, 5.43), (1, 0, 0), (0, 0, 1)))
    # the top beam (slate box with chrome edges) and the sign boards on its front
    bw = 2 * PYL_Y / 100 + 0.50
    bz = (BEAM_Z0 + BEAM_Z1) / 200
    a.add(bm_box(0.36, bw, (BEAM_Z1 - BEAM_Z0) / 100, 0.03, 1), 'PanelSlate', (gx, 0, bz))
    for zz in (BEAM_Z0 / 100, BEAM_Z1 / 100):
        a.add(bm_box(0.03, bw, 0.025, 0.008, 1), 'ChromeTrim', (gx + 0.18, 0, zz))
    # the lower beam under the deck and the pier stub (joins the station's pier)
    a.add(bm_box(0.40, bw, 0.30, 0.03, 1), 'PanelSlate', (gx, 0, -1.55))
    a.add(bm_box(1.6, 1.4, 0.5, 0.04, 1), 'PanelSlate', (gx - 0.9, 0, -1.55))
    # BERTH 3 boards either side of the hangers, facing the ship (drawing frame FACE['+X']: x = the camera's right)
    for side in (1, -1):                                    # Blender +Y = the camera's right
        yc = side * 1.85
        Fb = T(gx + 0.10, yc, BEAM_Z1 / 100 + 0.20) @ FACE['+X']
        a.add(bm_extrude(rrect(1.7, 0.32, 0.04, 2), -0.03, 0.0, cham=0.008), 'HullCream', mat=Fb)
        a.add(bm_box(0.04, 0.06, 0.06), 'PanelSlate', (gx + 0.06, yc - 0.6, BEAM_Z1 / 100 + 0.02))
        a.add(bm_box(0.04, 0.06, 0.06), 'PanelSlate', (gx + 0.06, yc + 0.6, BEAM_Z1 / 100 + 0.02))
        text(a, 'GOPHER ONLY' if side > 0 else 'BERTH 3', 0.19, 'Ink', Fb, 0, 0, 0.001, max_w=1.55, res=1)
    # ---- the target board, its hangers and the standoff cross
    tz = DOCK_CAM_Z / 100
    bx = BOARD_X / 100
    r = BOARD_R / 100
    for sy in (-1, 1):
        a.add(bm_cyl(0.02, BEAM_Z0 / 100 - (tz + r - 0.05), 8), 'ChromeTrim', (bx - 0.03, sy * 0.45, (BEAM_Z0 / 100 + tz + r - 0.05) / 2))
    TB = T(bx, 0, tz) @ FACE['+X']                          # board frame: x = the camera's right, y = up, z = toward the ship
    a.add(bm_extrude(ngon(r + 0.02, 32), -0.05, 0.0, cham=0.01), 'PanelSlate', mat=TB)
    # DOCK feed fix: the board faces the ship, so in flight the sun lights its back and the capture (no shadows, no
    # fill) saw a black disc. Its face is a lit sign now: Starlight_Glow on slot 1 (MI_Palette_Lamp), the Ink rings and
    # cross lines stay dark on top of it (Ink has no emissive mask), the quadrant ticks HiVis_Glow.
    a.add(bm_flat_polys([ngon(r, 32)], 0.001), 'Starlight_Glow', mat=TB, mat_index=1)
    for r0, r1 in ((r - 0.08, r), (0.48, 0.54), (0.16, 0.21)):
        o_ = ngon(r1, 32)
        i_ = ngon(r0, 32)
        a.add(bm_band(o_ + o_[:1], i_ + i_[:1], 0.001, 0.0025), 'Ink', mat=TB)
    for poly in (rect(-(r - 0.08), -0.018, -0.21, 0.018), rect(0.21, -0.018, r - 0.08, 0.018),
                 rect(-0.018, -(r - 0.08), 0.018, -0.21), rect(-0.018, 0.21, 0.018, r - 0.08)):
        a.add(bm_flat_polys([poly], 0.002), 'Ink', mat=TB)
    # four Hi-Vis tick blocks on the outer ring at 45 deg (the "you're close" quadrant marks)
    for k in range(4):
        g = math.radians(45 + 90 * k)
        a.add(bm_flat_polys([rot2(rect(-0.05, -0.025, 0.05, 0.025), math.degrees(g), (r - 0.04) * math.cos(g), (r - 0.04) * math.sin(g))], 0.003),
              'HiVis_Glow', mat=TB, mat_index=1)
    so = STANDOFF / 100
    a.add(bm_cyl(0.025, so, 8), 'ChromeTrim', mat=TB @ T(0, 0, so / 2))
    SC = TB @ T(0, 0, so)
    a.add(bm_extrude(rect(-0.22, -0.04, 0.22, 0.04), -0.02, 0.02, cham=0.005), 'Ink', mat=SC)
    a.add(bm_extrude(rect(-0.04, -0.22, 0.04, 0.22), -0.0205, 0.0205, cham=0.005), 'Ink', mat=SC)
    # a lit Starlight halo 1.5 cm round the cross, 3 cm behind it (toward the board): the Ink cross reads on the lit
    # board and, off centre, on black space too (the brief's grease-pencil rule: Starlight with an Ink edge)
    for poly in (rect(-0.235, -0.055, 0.235, 0.055), rect(-0.055, -0.235, 0.055, 0.235)):
        a.add(bm_flat_polys([poly], -0.03), 'Starlight_Glow', mat=SC, mat_index=1)
    a.socket('Target', mat=T(bx + 0.003, 0, tz))
    a.socket('Standoff', mat=T(bx + so, 0, tz))
    a.socket('CollarFace', mat=T(COL_FRONT / 100, 0, cz_i))
    a.socket('Lights', mat=Matrix.Identity(4))
    DK['berth_bounds'] = (gx, PYL_Y / 100)

    # ---- the berth lights (pivot = the HF origin, place with the berth): crossbeam row and pylon lead-in rows
    for st in ('On', 'Off'):
        L = Asset(f'SM_Depot_BerthLights_{st}', f'Berth 3 lights, {"lit (MI_Palette_Lamp): Starlight_Glow lenses, the centre one a Signal Blue diamond on the berth axis" if st == "On" else "off (BERTH CLOSED: the lights go out on the DOCK camera): Panel Slate lenses"}. Nine square lenses 14 x 14 on the beam\'s front (Y -240 .. +240, Z 460) and seven up each pylon\'s front face (Z 60 .. 420): read on the 160 x 120 amber feed as a lit frame round the target from 35 m. Pivot = the HF origin (the berth\'s Lights socket). No collision.', nocol=True)
        L.section = 'Docking'
        for k in range(9):
            y_ = -2.40 + 0.60 * k
            if k == 4:
                L.add(bm_extrude(ngon(0.11, 4), 0.0, 0.03, cham=0.006, back=False), 'SignalBlue_Glow' if st == 'On' else 'PanelSlate',
                      mat=T(gx + 0.18, y_, 4.60 + 0.0) @ FACE['+X'])
            else:
                L.add(bm_extrude(rrect(0.14, 0.14, 0.02, 1), 0.0, 0.03, cham=0.006, back=False), 'Starlight_Glow' if st == 'On' else 'PanelSlate',
                      mat=T(gx + 0.18, y_, 4.60) @ FACE['+X'])
        for side in (1, -1):
            for k in range(7):
                z_ = 0.60 + 0.60 * k
                # the pylon's inner face at this height (tapered square: half-diagonal from 0.26 at Z -1.6 to 0.15 at 5.15)
                rr = 0.26 + (0.15 - 0.26) * (z_ + 1.6) / 6.75
                Fl = T(gx + rr * 0.7071, side * PYL_Y / 100, z_) @ FACE['+X']
                L.add(bm_extrude(rrect(0.12, 0.12, 0.02, 1), 0.0, 0.03, cham=0.006, back=False),
                      'Starlight_Glow' if st == 'On' else 'PanelSlate', mat=Fl)
    # ---- wave-off beacons (on the pylon tops), latches
    for st in ('On', 'Off'):
        w = Asset(f'SM_Depot_WaveOffBeacon_{st}', f'Berth wave-off beacon (one per pylon top, WaveOff_L / _R): a triangle lens side 30 facing the ship on a slate stalk, {"lit HazardRed_Glow on MI_Palette_Lamp: blinks 2 Hz through a wave-off and the berth refusal" if st == "On" else "off: Ink (a blinking red lamp goes dark to Ink)"}. Pivot = the stalk foot (the pylon cap top), +X toward the ship, +Z up. No collision.', nocol=True)
        w.section = 'Docking'
        w.add(bm_cyl(0.03, 0.18, 6), 'PanelSlate', (0, 0, 0.09))
        w.add(bm_extrude(ngon(0.17, 3, 0, -0.02, rot=90), -0.04, 0.04, cham=0.01), 'HazardRed_Glow' if st == 'On' else 'Ink',
              mat=T(0, 0, 0.36) @ FACE['+X'])
    lt = Asset('SM_Depot_Latch', 'Collar latch (two, Latch_L / Latch_R): a Hi-Vis / Ink striped hook arm 30 long that swings from the collar\'s side onto the ship\'s hazard band at contact. Pivot = the hinge (the berth socket), +X toward the ship, +Z out of the collar\'s side. Open = rotated 75 deg about local Y (the arm folds back along the collar); latched = 0 (the hook lies against the aft face). Animate it with the clamp clunk. No collision.', nocol=True)
    lt.section = 'Docking'
    for k in range(5):
        lt.add(bm_box(0.06, 0.06, 0.05, 0.006, 1), 'HiVisYellow' if k % 2 == 0 else 'Ink', (0.03 + 0.06 * k, 0, 0.03))
    lt.add(bm_box(0.05, 0.06, 0.12, 0.008, 1), 'HiVisYellow', (0.31, 0, -0.03))
    lt.add(bm_cyl(0.035, 0.09, 10), 'ChromeTrim', mat=T(0, 0, 0.03) @ R(90, 0, 0))


# ================================================================ the station body
def _dk_station():
    a = Asset('SM_Depot_Station', 'Gibby\'s Orbital Depot, the station behind berth 3 (Docs/Art/Docking_Brief.md section 5): a Googie flying-saucer station below the berth\'s starboard quarter (centre HF (-1700, +1500, -700)) so the DOCK camera\'s axis looks past it into space. The saucer r 7 m (Station Panel top, Panel Slate underside, a Signal Blue window band round the rim, a chrome rim strip), a glass dome (Deep Space Glass with chrome ribs) and a tapered spire (Shuttle Orange) to a Starlight starburst 16 m up; the GIBBY\'S / ORBITAL DEPOT boomerang sign on the spire (Hull Cream, orange border, Ink letters, both sides); a big Gibby badge on the rim facing the approach; a stalk under the saucer to a lower pod with three fins; two solar paddles (Panel Slate cells, chrome frames); a dish antenna; the pier truss from the berth\'s pier stub to the saucer. Pivot = the HF origin of a clean dock (as SM_Depot_Berth). It stays within 47.1 m of the ship\'s pivot (the 50 m starfield sphere). No collision.', nocol=True)
    a.section = 'Docking'
    C = bh(*SAUCER_C)
    R7 = SAUCER_R / 100
    # saucer: lathe profile (r, z) relative to C
    top = [(R7, 0.0), (R7 - 0.25, 0.30), (R7 * 0.72, 0.75), (R7 * 0.45, 1.10), (2.6, 1.20)]
    a.add(lathe_wind(list(reversed(top)), 40), 'StationPanel', mat=T(*C), smooth_angle=25)
    bot = [(R7, 0.0), (R7 - 0.30, -0.45), (R7 * 0.6, -1.20), (1.6, -1.70), (1.2, -1.75)]
    a.add(lathe_wind(bot, 40), 'PanelSlate', mat=T(*C), smooth_angle=25)
    a.add(lathe_wind([(R7 + 0.06, -0.16), (R7 + 0.06, 0.16)], 40), 'ChromeTrim', mat=T(*C), smooth_angle=30)
    # window band: 28 lit Signal Blue windows just above the rim
    for k in range(28):
        g = 2 * math.pi * (k + 0.5) / 28
        rr = R7 - 0.18
        Fw = T(C.x + rr * math.cos(g), C.y + rr * math.sin(g), C.z + 0.24) @ m_on((0, 0, 0), (0, 0, 1),
                                                                                  (math.cos(g), math.sin(g), 0.55))
        a.add(bm_extrude(rrect(0.55, 0.22, 0.08, 2), 0.0, 0.03, back=False), 'SignalBlue_Glow', mat=Fw @ R(0, 0, 90))
    # dome and ribs
    a.add(lathe_wind([(2.6, 1.20), (2.5, 2.0), (2.0, 2.9), (1.2, 3.45), (0.0, 3.65)], 24), 'DeepSpaceGlass', mat=T(*C), smooth_angle=40)
    for k in range(8):
        g = 2 * math.pi * k / 8
        pts = [Vector((C.x + rr_ * math.cos(g), C.y + rr_ * math.sin(g), C.z + z_)) for rr_, z_ in
               ((2.64, 1.20), (2.54, 2.0), (2.04, 2.9), (1.24, 3.45), (0.3, 3.68))]
        a.add(tube3d(pts, 0.05, 6), 'ChromeTrim')
    # spire with a starburst
    a.add(bm_cyl(0.55, 12.0, 4, r2=0.10), 'ShuttleOrange', mat=T(C.x, C.y, C.z + 3.6 + 6.0) @ R(0, 0, 45))
    SB = T(C.x, C.y, C.z + 15.9)
    a.add(bm_sphere(0.45, 12, 6), 'Starlight_Glow', mat=SB)
    for i in range(8):
        a.add(bm_cyl(0.10, 1.6, 6, r2=0.015), 'Starlight_Glow', mat=SB @ R(0, 45 * i, 0) @ T(0, 0, 1.0))
    for sy in (-1, 1):
        a.add(bm_cyl(0.08, 1.1, 6, r2=0.015), 'Starlight_Glow', mat=SB @ R(90 * sy, 0, 0) @ T(0, 0, 0.75))
    # the boomerang sign on the spire, facing +X (the approach) and -X; Hull Cream with an orange border
    SG = T(C.x, C.y, C.z + 8.2)
    sign_out = [(-3.2, 0.9), (2.6, 1.45), (3.4, 0.3), (2.6, -1.0), (-3.2, -0.6), (-2.6, 0.15)]
    sign_in = offset_poly(ccw(sign_out), -0.16)
    a.add(bm_extrude(ccw(sign_out), -0.12, 0.12, cham=0.03), 'ShuttleOrange', mat=SG @ FACE['+X'])
    for sd, Fc in ((1, FACE['+X']), (-1, FACE['-X'])):
        Fs = SG @ T(sd * 0.125, 0, 0) @ Fc
        a.add(bm_flat_polys([sign_in]), 'HullCream', mat=SG @ T(sd * 0.121, 0, 0) @ Fc if sd > 0 else
              SG @ T(sd * 0.121, 0, 0) @ Fc @ M((0, 0, 0), scale=(-1, 1, 1)))
        text(a, "GIBBY'S", 0.70, 'Ink', Fs, -0.15, 0.62, 0.002, max_w=4.6, res=2)
        text(a, 'ORBITAL DEPOT', 0.50, 'Ink', Fs, -0.10, -0.30, 0.002, max_w=5.0, res=2)
    # Gibby badge on the rim, facing the approach (+X) and tilted up a little
    gb = math.radians(160)
    Fb = T(C.x + (R7 - 0.9) * math.cos(gb) + 0.0, C.y + (R7 - 0.9) * math.sin(gb), C.z + 0.95)
    badge(a, 1.25, Fb @ m_on((0, 0, 0), (0, 0, 1), (0.95, 0, 0.30)) @ R(0, 0, -90))
    # under the saucer: a stalk to a lower pod with three fins
    a.add(bm_cyl(0.9, 3.2, 12, r2=0.55), 'PanelSlate', mat=T(C.x, C.y, C.z - 1.7 - 1.6))
    a.add(bm_sphere(1.6, 16, 8), 'HullCream', mat=T(C.x, C.y, C.z - 5.5))
    a.add(lathe_wind([(1.62, -0.15), (1.62, 0.15)], 16), 'ShuttleOrange', mat=T(C.x, C.y, C.z - 5.5))
    for k in range(3):
        g = 90 + 120 * k
        a.add(bm_prism([(1.2, 0.0), (3.2, -1.4), (3.2, -2.2), (1.2, -1.2)], -0.06, 0.06), 'ShuttleOrange',
              mat=T(C.x, C.y, C.z - 4.7) @ R(0, 0, g) @ R(90, 0, 0))
    # solar paddles off the stalk (along X, so they stay inside the starfield sphere)
    for sd in (1, -1):
        PF = T(C.x + sd * 4.6, C.y, C.z - 3.0)
        a.add(tube3d([Vector((C.x + sd * 0.6, C.y, C.z - 3.0)), Vector((C.x + sd * 2.0, C.y, C.z - 3.0))], 0.08, 6), 'ChromeTrim')
        a.add(bm_box(5.2, 2.4, 0.06, 0.02, 1), 'PanelSlate', mat=PF)
        for i in range(-2, 3):
            a.add(bm_box(0.04, 2.44, 0.07), 'ChromeTrim', mat=PF @ T(i * 1.04, 0, 0))
        a.add(bm_box(5.24, 0.04, 0.07), 'ChromeTrim', mat=PF)
    # dish antenna on the saucer's far side
    DA = T(C.x - 3.6, C.y - 3.0, C.z + 1.0)
    a.add(bm_cyl(0.08, 1.6, 6), 'ChromeTrim', mat=DA @ T(0, 0, 0.8))
    a.add(lathe_wind([(0.0, 0.0), (0.6, 0.12), (1.1, 0.42)], 16), 'StationPanel', mat=DA @ T(0, 0, 1.7) @ R(0, -50, 30))
    # the pier truss: from the berth's pier stub (HF X -280, Y 0, Z -155) to the saucer rim
    p0 = bh(-280, 0, -155)
    g_ = math.atan2(p0.y - C.y, p0.x - C.x)
    p1 = Vector((C.x + (R7 - 0.4) * math.cos(g_), C.y + (R7 - 0.4) * math.sin(g_), C.z + 0.0))
    d = (p1 - p0)
    side = Vector((-d.y, d.x, 0)).normalized()
    up = d.cross(side).normalized()
    if up.z < 0:
        up = -up
    rails = [p0 + side * sy * 0.55 + up * sz * 0.45 for sy in (-1, 1) for sz in (-1, 1)]
    for rp in rails:
        a.add(tube3d([rp, rp + d], 0.07, 6), 'PanelSlate')
    nb = int(d.length / 1.4)
    for i in range(nb + 1):
        q = p0 + d * (i / nb)
        ring = [q + side * sy * 0.55 + up * sz * 0.45 for sy, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for j in range(4):
            a.add(tube3d([ring[j], ring[(j + 1) % 4]], 0.035, 4), 'ChromeTrim')
        if i < nb:
            q2 = p0 + d * ((i + 1) / nb)
            a.add(tube3d([q + side * -0.55 + up * -0.45, q2 + side * 0.55 + up * -0.45], 0.03, 4), 'ChromeTrim')
            a.add(tube3d([q + side * 0.55 + up * 0.45, q2 + side * -0.55 + up * 0.45], 0.03, 4), 'ChromeTrim')
    DK['station_c'] = C


# ================================================================ the approach gate
def _dk_gate():
    a = Asset('SM_Depot_ApproachGate', 'Approach gate (F7D.2: the ring of beacon lights 80 m off the berth; Docs/Art/Docking_Brief.md section 6): a slim Panel Slate hoop r 8 m (tube r 0.18, 32 sides) with chrome joints, eight beacon pods (Station Panel bodies, a Signal Blue glow diamond 0.9 m across on each face: the waypoint) and four Hi-Vis / Ink chevron plates pointing in at 12, 3, 6 and 9 o\'clock; a GATE / SLOW TO 15 board on top. Reads through the windshield at 300 m (16 m across = 3 deg) and fills the docking reticle at about 45 m. Pivot = the gate centre, +X = the way through (toward the station), the hoop in the YZ plane. No collision.', nocol=True)
    a.section = 'Docking'
    Rg = 8.0
    n = 32
    pts = [Vector((0, Rg * math.cos(2 * math.pi * k / n), Rg * math.sin(2 * math.pi * k / n))) for k in range(n + 1)]
    a.add(tube3d(pts, 0.18, 8), 'PanelSlate')
    for k in range(8):
        g = 2 * math.pi * (k + 0.5) / 8
        P = Vector((0, Rg * math.cos(g), Rg * math.sin(g)))
        a.add(bm_box(0.9, 0.7, 0.7, 0.08, 1), 'StationPanel', mat=T(*P) @ R(math.degrees(g), 0, 0))
        for sd, Fc in ((1, FACE['+X']), (-1, FACE['-X'])):
            a.add(bm_extrude(ngon(0.45, 4), 0.0, 0.05, cham=0.01, back=False), 'SignalBlue_Glow', mat=T(P.x + sd * 0.45, P.y, P.z) @ Fc)
    for k in range(4):
        g = 2 * math.pi * k / 4
        P = Vector((0, (Rg - 0.9) * math.cos(g), (Rg - 0.9) * math.sin(g)))
        a.add(tube3d([Vector((0, Rg * math.cos(g), Rg * math.sin(g))), P], 0.05, 6), 'ChromeTrim')
        for sd, Fc in ((1, FACE['+X']), (-1, FACE['-X'])):
            F_ = T(P.x + sd * 0.02, P.y, P.z) @ Fc @ R(0, 0, math.degrees(g) * (1 if sd > 0 else -1) + (0 if sd > 0 else 180))
            for j, sw in enumerate(('HiVisYellow', 'Ink', 'HiVisYellow')):
                a.add(bm_extrude([(-0.35 + 0.22 * j, 0.45), (-0.15 + 0.22 * j, 0.45), (0.15 + 0.22 * j - 0.1, 0.0),
                                  (-0.15 + 0.22 * j, -0.45), (-0.35 + 0.22 * j, -0.45), (-0.05 + 0.22 * j - 0.1, 0.0)],
                                 0.0, 0.02, back=False), sw, mat=F_ @ R(0, 0, 180))
    # the board on top
    SBF = T(0, 0, Rg + 1.2)
    a.add(bm_box(0.12, 4.4, 1.5, 0.04, 1), 'PanelSlate', mat=SBF)
    a.add(tube3d([Vector((0, -1.2, Rg + 0.15)), Vector((0, -1.2, Rg + 0.5))], 0.06, 6), 'ChromeTrim')
    a.add(tube3d([Vector((0, 1.2, Rg + 0.15)), Vector((0, 1.2, Rg + 0.5))], 0.06, 6), 'ChromeTrim')
    for sd, Fc in ((-1, FACE['-X']), (1, FACE['+X'])):
        Fs = SBF @ T(sd * 0.062, 0, 0) @ Fc
        a.add(bm_flat_polys([rrect(4.2, 1.3, 0.1, 2)], 0.0), 'HullCream', mat=Fs)
        text(a, 'GATE', 0.55, 'Ink', Fs, 0, 0.25, 0.002, max_w=3.8, res=2)
        text(a, 'SLOW TO 15', 0.34, 'HazardRed', Fs, 0, -0.35, 0.002, max_w=3.8, res=2)


def docking_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Docking'
    _dk_station_panel()
    _dk_dock_cam()
    _dk_berth()
    _dk_station()
    _dk_gate()
    SECTION = keep


def docking_post_build():
    for nm, a in ASSETS.items():
        if a.section != 'Docking':
            continue
        b = DK_BUDGET.get(nm)
        print(f'DOCKING TRIS {nm}: {a.tris}' + (f' / {b}' if b else '') + ('  OVER BUDGET' if b and a.tris > b else ''))
    # clearances (HF cm): the collar against the rails, the fuel port and the door; the camera pod against the home lamp
    print(f'DOCKING CLEAR collar outside Y +-{COL_OUT_W:.0f} vs the arch legs Y +-124 (hoop end, Z 215) and the fuel port '
          f'Y +120: {min(124, 120) - COL_OUT_W:.0f} cm; collar top {COL_OUT_T:.0f} vs the top rail Z 256.5: {256.5 - 2.5 - COL_OUT_T:.1f} cm; '
          f'opening Y +-{COL_IN_W:.0f} Z {COL_IN_B:.0f}..{COL_IN_T:.0f} vs the door +-90, 0..230')
    print(f'DOCKING CLEAR camera plate bottom Z {DOCK_CAM_Z - 7:.0f} vs the home lamp top 326.5: {DOCK_CAM_Z - 7 - 326.5:.1f} cm')
    # target visibility over the collar from 35 m and 8 m (the collar top occludes the board's low edge)
    lens_x = DOCK_CAM_PLATE_X - DOCK_CAM_LENS
    for d in (3500.0, 800.0, 100.0):
        cam_x = lens_x + d
        f = (cam_x - COL_FRONT) / (cam_x - BOARD_X)
        lowest = DOCK_CAM_Z - (DOCK_CAM_Z - COL_OUT_T) / f
        print(f'DOCKING VIEW at {d / 100:.0f} m: the board is clear of the collar above Z {lowest:.0f} '
              f'(board bottom {DOCK_CAM_Z - BOARD_R:.0f}): {"whole board" if lowest <= DOCK_CAM_Z - BOARD_R else "bottom cut"}')
    C = DK.get('station_c')
    if C is not None:
        piv = bh(1500, 0, 0)
        far = max((piv - Vector((C.x + dx, C.y + dy, C.z + dz))).length for dx in (-7.1, 7.1) for dy in (-7.1, 7.1) for dz in (-7.3, 16.4))
        print(f'DOCKING STATION farthest corner from the ship pivot (HF X 1500): {far:.1f} m (starfield sphere 50 m)')


# ================================================================ previews
def dk_group(key, objs):
    DKV.setdefault(key, []).extend(objs)


def docking_previews():
    global DKC
    DKC = bpy.data.collections.new('PreviewDocking')
    scene.collection.children.link(DKC)
    DKC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    # the depot at its docked pose against the ship layout preview (SLM), moved aft by the range in dk_pose()
    B = SLM
    objs = [inst('SM_Depot_Berth', B), inst('SM_Depot_Station', B)]
    lights_on = inst_lamp('SM_Depot_BerthLights_On', B)
    lights_off = inst('SM_Depot_BerthLights_Off', B)
    lat = [inst('SM_Depot_Latch', B @ sk('SM_Depot_Berth', f'Latch_{s}') @ R(0, -75, 0)) for s in ('L', 'R')]
    wv = [inst('SM_Depot_WaveOffBeacon_Off', B @ sk('SM_Depot_Berth', f'WaveOff_{s}')) for s in ('L', 'R')]
    wv_on = [inst_lamp('SM_Depot_WaveOffBeacon_On', B @ sk('SM_Depot_Berth', f'WaveOff_{s}')) for s in ('L', 'R')]
    deck = pv_mesh('pv_dk_deck', [(bm_box(10.0, 8.0, 0.3), 'StationPanel', T(SLX - 0.1 - 5.0 - 0.2, 0, -0.15)),
                                  (bm_box(10.0, 0.06, 0.06), 'SignalBlue_Glow', T(SLX - 5.3, 4.0, -0.05)),
                                  (bm_box(10.0, 0.06, 0.06), 'SignalBlue_Glow', T(SLX - 5.3, -4.0, -0.05))])
    DK['depot'] = objs + [lights_on, lights_off, deck] + lat + wv + wv_on
    DK['depot_base'] = {o.name: o.matrix_world.copy() for o in DK['depot']}
    DK['lights'] = (lights_on, lights_off)
    DK['wave'] = (wv, wv_on)
    DK['latches'] = lat
    gate = inst('SM_Depot_ApproachGate', SLM @ T(80.0, 0, 3.4) @ R(0, 0, 180))
    DK['gate'] = gate
    # the docking station on bulkhead A (the ship preview's bulkhead A is at SLM @ T(12, 0, 0))
    P = SLM @ T(12.0, 0, 0) @ sk('SM_Ship_BulkheadA', 'Stage9')
    DK['panel_m'] = P
    pn = [inst('SM_DockStation_Panel', P)]
    pn.append(inst('SM_DockStation_Stick', P @ sk('SM_DockStation_Panel', 'Stick') @ R(-12, 6, 0)))
    pn.append(inst('SM_DockStation_Lever', P @ sk('SM_DockStation_Panel', 'Lever') @ R(0, -4 * LEVER_DEG_CLICK, 0)))
    for nm, v in (('Range', 0.31), ('Closing', 0.13)):
        pn.append(inst('SM_DockStation_DialNeedle', P @ sk('SM_DockStation_Panel', 'Needle_' + nm) @ R(0, 0, dial_angle(v))))
    lit = {'YouHaveControl', 'OnCentre'}
    for nm in ('StandBy', 'YouHaveControl', 'AutoHasControl', 'TugHasControl', 'OnCentre', 'TooFast', 'WaveOff', 'BerthClosed'):
        m_ = P @ sk('SM_DockStation_Panel', 'Tile_' + nm)
        pn.append(inst_lamp(f'SM_DockStation_Tile_{nm}_On', m_) if nm in lit else inst(f'SM_DockStation_Tile_{nm}_Off', m_))
    for k in range(3):
        m_ = P @ sk('SM_DockStation_Panel', f'Strike_{k + 1}')
        pn.append(inst_lamp('SM_DockStation_Strike_On', m_) if k == 0 else inst('SM_DockStation_Strike_Off', m_))
    DK['panel_objs'] = pn
    # the DOCK camera on the aft face
    CM = SLM @ T(*bh(DOCK_CAM_PLATE_X, 0, DOCK_CAM_Z)) @ R(0, 0, 180)
    DK['cam_m'] = CM
    DK['cam_obj'] = inst('SM_ShipExt_DockCam', CM)
    # a parts lineup off to the side: every tile on and off, the strike lamps, the cockpit lamp, latch, beacons, stick, lever
    LX = T(SLX + 30.0, 30.0, 0)
    DK['LX'] = LX
    names = ['StandBy', 'YouHaveControl', 'AutoHasControl', 'TugHasControl', 'OnCentre', 'TooFast', 'WaveOff', 'BerthClosed']
    pv_mesh('pv_dk_board', [(bm_box(0.02, 0.86, 0.60), 'PanelSlate', LX @ T(0, 0, 0.95))])
    for i, nm in enumerate(names):
        for j, st in enumerate(('Off', 'On')):
            m_ = LX @ T(0.012, -0.30 + 0.2 * (i % 4) - 0.0 + 0.0, 0.0) @ T(0, 0, 1.17 - 0.075 * (i // 4) - 0.16 * j) @ R(0, 90, 0) @ R(0, 0, 0)
            m_ = LX @ m_on((0.011, -0.30 + 0.20 * (i % 4), 1.17 - 0.075 * (i // 4) - 0.17 * j), (0, 0, 1), (1, 0, 0))
            (inst_lamp if st == 'On' else inst)(f'SM_DockStation_Tile_{nm}_{st}', m_)
    for j, st in enumerate(('Off', 'On')):
        (inst_lamp if st == 'On' else inst)(f'SM_FlightDeck_DockStnLamp_{st}', LX @ m_on((0.011, -0.33 + 0.12 * j, 0.77), (0, 0, 1), (1, 0, 0)))
        (inst_lamp if st == 'On' else inst)('SM_DockStation_Strike_' + st, LX @ m_on((0.011, -0.05 + 0.06 * j, 0.77), (0, 0, 1), (1, 0, 0)))
    inst('SM_DockStation_Stick', LX @ T(0.10, 0.12, 0.70))
    inst('SM_DockStation_Lever', LX @ T(0.10, 0.26, 0.70))
    pv_mesh('pv_dk_shelf', [(bm_box(0.25, 0.86, 0.04), 'WalnutVeneer', LX @ T(0.12, 0, 0.68))])
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        DKC.objects.link(o)


def dk_pose(range_m, off_y=0.0, off_z=0.0, lights=True, wave=False, latched=False, ahead=None):
    """Moves the depot so the ship sits range_m metres off a clean dock, tail first (off_y / off_z in Blender metres:
    +y moves the berth to the port side = the DOCK camera's right, +z lowers it). ahead = metres: the approach instead,
    the station turned round so its berth faces the ship's nose that far ahead of the aft face."""
    if ahead is not None:
        D = SLM @ T(ahead, 0, 0) @ R(0, 0, 180) @ SLM.inverted()
    else:
        D = T(-range_m, off_y, -off_z)          # the depot moves away from the still ship
    for o in DK['depot']:
        o.matrix_world = D @ DK['depot_base'][o.name]
    on, off = DK['lights']
    on.hide_render = not lights
    off.hide_render = lights
    wv, wv_on = DK['wave']
    for o in wv:
        o.hide_render = wave
    for o in wv_on:
        o.hide_render = not wave
    for o, s in zip(DK['latches'], ('L', 'R')):
        o.matrix_world = D @ SLM @ sk('SM_Depot_Berth', f'Latch_{s}') @ R(0, 0 if latched else -75, 0)


def docking_renders():
    if os.environ.get('DOCKING_NORENDER'):
        return
    import numpy as np
    fast = bool(os.environ.get('DOCKING_FAST'))
    SLC.hide_render = False
    DKC.hide_render = False
    keep_hidden = []
    depot_pv = bpy.data.objects.get('pv_sl_depot')
    for nm in ('pv_sl_depot', 'pv_sl_space', 'pv_sl_stars', 'pv_sl_planet'):
        o = bpy.data.objects.get(nm)
        if o is not None:
            keep_hidden.append((o, o.hide_render))
            o.hide_render = True
    lights = []

    def lamp(loc, e=150, kind='POINT', rot=None):
        pl = bpy.data.lights.new(f'DKLamp{len(lights)}', kind); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        if kind == 'POINT':
            pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        if rot is not None:
            po.rotation_euler = rot
        lights.append(po)
        return po
    # a starfield shell for the space shots (preview only)
    rng = __import__('random').Random(37)
    stars = pv_mesh('pv_dk_stars', [(bm_box(0.25, 0.25, 0.25), 'Starlight', T(SLX + rng.uniform(-200, 200), rng.uniform(-200, 200), rng.uniform(-120, 160)))
                                    for _ in range(700)])
    stars.hide_render = False
    tiles = []
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 8 if fast else 16
    W, H_ = (400, 225) if fast else (800, 450)
    scene.render.resolution_x, scene.render.resolution_y = W, H_

    def ts(loc, target, lens_=30):
        tiles.append(f'_dk{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens_)

    def V(x, y, z):                              # HF cm relative to the ship preview -> Blender world
        return tuple(SLM @ bh(x, y, z))
    sun_keep = None
    # 1. the ship backing in, 6 m out, from above the starboard quarter: berth, collar, target, gantry, station
    dk_pose(6.0, 0.4, 0.0)
    ts(V(900, 2600, 900), V(-900, 300, 200), 24)
    # 2. the berth from the deck, looking at the ship's tail docked: collar, latches shut, target above, lights
    dk_pose(0.0, latched=True)
    ts(V(-560, 420, 170), V(-40, -40, 230), 26)
    # 3. the whole depot from the approach side: station, spire, sign, gate in the foreground
    dk_pose(12.0)
    ts(V(700, -2300, 650), V(-1500, 500, 150), 26)
    # 4. the docking station in the cabin, from the operator's spot (the feed comes from the next block)
    P = DK['panel_m']
    eye = P @ sk('SM_DockStation_Panel', 'OperatorEye')
    tiles_before_panel = len(tiles)
    # ---- the DOCK camera feeds (160 x 120 amber, posterized like M_HullCamScreen; the painted crosshair is on the glass,
    # so it is drawn over the feed here for the 38 sheet only)
    INK, AMB, STAR = [np.array(hex_srgb(h), dtype=np.float32) for h in ('1B1B1F', 'FFA530', 'FFF6D8')]

    def feed(raw):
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
        p = np.stack([(su - 0.5) * 4, (sv - 0.5) * 3], -1)
        q = np.abs(p) - np.array([1.5, 1.0])
        sdf = np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(np.max(q, -1), 0) - 0.5
        edge = np.clip(-sdf / 0.06, 0, 1)[..., None] * inb[..., None]
        return INK + (col - INK) * edge

    def overlay(img, scale):
        """The painted crosshair as the operator sees it over the feed (the glass, not the capture)."""
        h, w = img.shape[:2]
        out = img.copy()
        cy, cx = h / 2, w / 2
        px = w / SCR2_W                              # pixels per metre of glass
        yy, xx = np.mgrid[0:h, 0:w]
        X = (xx + 0.5 - cx) / px
        Y = (cy - yy - 0.5) / px
        hw_, hh_ = SCR2_W / 2, SCR2_H / 2
        gap_, cr_ = 0.045, 0.030

        def strokes(wd):
            m = np.zeros((h, w), bool)
            m |= (np.abs(Y) < wd / 2) & (np.abs(X) > gap_) & (np.abs(X) < hw_ - 0.012)
            m |= (np.abs(X) < wd / 2) & (np.abs(Y) > gap_) & (np.abs(Y) < hh_ - 0.012)
            m |= np.abs(np.hypot(X, Y) - cr_) < wd / 2
            for t_ in (0.025 * k for k in range(1, 6)):
                L = 0.012 if round(t_ / 0.025) % 2 == 0 else 0.007
                for s_ in (-1, 1):
                    if gap_ < t_ < hw_ - 0.015:
                        m |= (np.abs(X - s_ * t_) < wd / 2) & (np.abs(Y) < L / 2)
                    if gap_ < t_ < hh_ - 0.015:
                        m |= (np.abs(Y - s_ * t_) < wd / 2) & (np.abs(X) < L / 2)
            bx, by, bl = 0.085, 0.064, 0.022
            for sx in (-1, 1):
                for sy in (-1, 1):
                    m |= (np.abs(Y - sy * by) < wd / 2) & ((X * sx) <= bx) & ((X * sx) >= bx - bl)
                    m |= (np.abs(X - sx * bx) < wd / 2) & ((Y * sy) <= by) & ((Y * sy) >= by - bl)
            return m
        out[strokes(0.0065)] = INK
        out[strokes(0.0035)] = STAR
        return out

    def up(arr, f):
        return np.repeat(np.repeat(arr, f, axis=0), f, axis=1)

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

    DK['cam_obj'].hide_render = True                 # the pod's own body sits in front of its lens
    keep_res = (scene.render.resolution_x, scene.render.resolution_y)
    scene.render.resolution_x, scene.render.resolution_y = 160, 120
    lens_m = DK['cam_m'] @ DK['lens_local']
    feeds = []
    for rng_, oy, oz, lab in ((35.0, 1.6, -0.8, '35 m, 1.6 m right, 0.8 m low'), (8.0, 0.9, 0.0, '8 m, 0.9 m right'),
                              (8.0, 0.0, 0.0, '8 m, on centre'), (1.0, 0.0, 0.0, '1 m, on centre')):
        dk_pose(rng_, oy, oz)
        raw = f'_dkraw{len(feeds)}.png'
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.matrix_world = lens_m @ T(0.01, 0, 0) @ R(90, 0, -90)
        cam_d.angle = math.radians(DOCK_FOV)
        scene.render.filepath = os.path.join(OUT, 'Renders', raw)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        feeds.append((feed(raw), lab))
    # the worst case in flight (F7 feed fix): the sun behind the board and the capture without shadows or fill, so the
    # berth is unlit: every lamp and the world light off, only the emissive cells (the lit target face, the berth
    # lights) show. 38_DockCam_Unlit.png: 35 m offset and 8 m on centre, as the 38 sheet.
    keep_e = [(o.data, o.data.energy) for o in scene.objects if o.type == 'LIGHT']
    for d_, _e in keep_e:
        d_.energy = 0.0
    bg = [n for n in scene.world.node_tree.nodes if n.type == 'BACKGROUND'] if scene.world and scene.world.use_nodes else []
    keep_bg = [(n, n.inputs['Strength'].default_value) for n in bg]
    for n, _v in keep_bg:
        n.inputs['Strength'].default_value = 0.0
    unlit = []
    for rng_, oy, oz in ((35.0, 1.6, -0.8), (8.0, 0.0, 0.0)):
        dk_pose(rng_, oy, oz)
        raw = f'_dkrawu{len(unlit)}.png'
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.matrix_world = lens_m @ T(0.01, 0, 0) @ R(90, 0, -90)
        cam_d.angle = math.radians(DOCK_FOV)
        scene.render.filepath = os.path.join(OUT, 'Renders', raw)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        unlit.append(feed(raw))
    for d_, e_ in keep_e:
        d_.energy = e_
    for n, v_ in keep_bg:
        n.inputs['Strength'].default_value = v_
    save_rgb(np.concatenate([overlay(up(f_, 4), 4) for f_ in unlit], 1), '38_DockCam_Unlit.png')
    print('rendered 38_DockCam_Unlit.png: unlit (lamps only), 35 m offset and 8 m on centre')
    scene.render.resolution_x, scene.render.resolution_y = keep_res
    DK['cam_obj'].hide_render = False
    # the 38 sheet: four feeds at 4x with the painted crosshair, 2 x 2
    big = [overlay(up(f_, 4), 4) for f_, _ in feeds]
    sheet = np.concatenate([np.concatenate(big[0:2], 1), np.concatenate(big[2:4], 1)], 0)
    save_rgb(sheet, '38_DockCam.png')
    print('rendered 38_DockCam.png:', '; '.join(l for _, l in feeds))
    # the monitor's screen in the previews: the 8 m offset feed on an emissive material
    im = save_rgb(feeds[1][0], '_dkscreen.png')
    sm_ = bpy.data.materials.new('M_pv_DockCamScreen')
    sm_.use_nodes = True
    nt = sm_.node_tree
    nt.nodes.clear()
    o_ = nt.nodes.new('ShaderNodeOutputMaterial')
    e_ = nt.nodes.new('ShaderNodeEmission')
    tx = nt.nodes.new('ShaderNodeTexImage')
    tx.image = im
    tx.interpolation = 'Closest'
    nt.links.new(tx.outputs['Color'], e_.inputs['Color'])
    e_.inputs['Strength'].default_value = 1.2
    nt.links.new(e_.outputs['Emission'], o_.inputs['Surface'])
    pobj = DK['panel_objs'][0]
    if len(pobj.material_slots) > 1:
        pobj.material_slots[1].link = 'OBJECT'
        pobj.material_slots[1].material = sm_
    # 4. the docking station from the operator's spot, 5. close on the lamps and the ledge, 6. from the cabin aisle
    dk_pose(8.0, 0.9, 0.0)
    for x_ in (11.4, 13.6):
        lamp(tuple(SLM @ Vector((x_, -1.0, 2.9))), 120)
    E = eye.translation
    tgt = (P @ Vector((DS_T + MON_D, 0, 1.35))).to_3d()
    ts(tuple(E), tuple(tgt), 17)
    ts(tuple(P @ Vector((0.55, 0.25, 1.30))), tuple(P @ Vector((0.05, 0.0, 1.17))), 30)
    ts(tuple(SLM @ Vector((15.6, 0.35, 1.62))), tuple(SLM @ Vector((12.25, -1.0, 1.3))), 24)
    # 7. the DOCK camera pod on the aft face (from aft, above the deck), 8. the parts lineup
    dk_pose(4.0)
    lamp(tuple(SLM @ Vector((-1.6, -0.6, 3.8))), 90)
    ts(V(-150, 70, 360), V(-10, 0, 320), 30)
    LX = DK['LX']
    lamp(tuple((LX @ T(1.2, 0, 1.6)).translation), 200)
    ts(tuple((LX @ T(1.15, 0.0, 0.98)).translation), tuple((LX @ T(0.0, 0.0, 0.92)).translation), 40)
    # 9. through the windshield toward the gate (the approach), the gate 45 m ahead
    dk_pose(0.0, ahead=21.0 + 45.0 + 80.0)
    DK['gate'].matrix_world = SLM @ T(21.0 + 45.0, 0, 3.4)
    pe = SL_EYES.get('pilot')
    if pe is not None:
        tv_loc = pe.translation if hasattr(pe, 'translation') else Vector(pe)
        tiles.append(f'_dk{len(tiles):02d}.png')
        cam.location = tuple(tv_loc)
        cam.rotation_euler = Vector((1, 0, -0.06)).to_track_quat('-Z', 'Y').to_euler()
        cam_d.sensor_fit = 'HORIZONTAL'
        cam_d.angle = math.radians(90.0)
        scene.render.filepath = os.path.join(OUT, 'Renders', tiles[-1])
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
    contact_sheet(tiles, 3, '37_Docking.png', '37_Docking_Gray.png')
    tiles.clear()
    os.remove(os.path.join(OUT, 'Renders', '_dkscreen.png')) if os.path.isfile(os.path.join(OUT, 'Renders', '_dkscreen.png')) else None
    for o, h_ in keep_hidden:
        o.hide_render = h_
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.objects.remove(stars, do_unlink=True)
    DKC.hide_render = True
    SLC.hide_render = True
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
