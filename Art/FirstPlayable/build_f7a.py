"""F7a art: damage changes flying. Spec: Docs/ShipFlightDamage_Plan.md "F7a spec" (F7a.3 thruster pull, F7a.4 engine cap
and sputter, F7a.5 blind windshield, F7a.8 build split); style: Docs/ArtStyle.md and the F6d Hull-O-Vision art.

  SM_ShipExt_NoseCam                  the 5 NOSE camera: a small chrome chin pod under the nose cone, looking straight ahead
  SM_ShipExt_NoseCone (socket only)   HullCam_Nose, where AHullCamMount (channel Nose) snaps the pod
  SM_FlightDeck_ThrottleRedLine       the lit red line on the throttle quadrant at the engine cap (pivot = the arc centre)
  SM_FlightDeck_EngineLimitLamp_*     ENGINE / LIMIT tile, Off / On (Shuttle Orange caution, steady)
  SM_FlightDeck_ThrusterLamp_L_* / _R_*   THRUSTER / LEFT and RIGHT tiles, Off / Amber (Dented) / Red (Broken), steady
  SM_FX_Puff_Ink                      the black puff shape for NS_EngineCough (built in the editor by
                                      Tools/Tests/fx/f7a_fx_build.py: Niagara mesh particles, as every other NS_)

Not run on its own: build_first_playable.py exec's this file after build_docking.py and calls f7a_meshes() before its
build loop, f7a_post_build() after it, f7a_previews() before the FBX export and f7a_renders() at the end. `--only F7a`
exports this section (and SM_ShipExt_NoseCone for its new socket) and renders 39_F7a.png (+ _Gray) and 40_F7a_Feeds.png
(the NOSE feed ahead, and the cough on the DOOR and TAIL feeds). F7A_NORENDER=1 skips the renders.

Frames. HF as build_ship.py (cm, +X nose, +Y starboard, +Z up, origin on the aft bulkhead's floor centre); Blender is
(x, -y, z) / 100 (+Y = PORT). The console is the deck frame (metres, Blender axes): the hood face is fd_hood()'s
plane, +Y the pilot's side (port).
"""

F7A = {}                                      # shared data: placements, preview objects, numbers for the checks
F7AV = {}
F7AC = None
F7A_BUDGET = {'SM_ShipExt_NoseCam': 700, 'SM_FlightDeck_ThrottleRedLine': 40, 'SM_FX_Puff_Ink': 40}

# ---- the NOSE camera (HF cm / Blender m)
NC_X = float(os.environ.get('F7A_NC_X', '2490'))      # the mount's centre on the belly (HF X)
NC_DROP = float(os.environ.get('F7A_NC_DROP', '0.15'))  # the pod's axis this far under the mount (m)
NC_R = 0.042                                  # bullet radius
NC_FOV = 70.0                                 # the hull-cam capture FOV (HullCamMount.cpp: Capture->FOVAngle = 70)
# ---- the cockpit lamps: hood-face spots between the course ball (y 0.58) and the radar (y 0.00), deck frame (m)
LAMP_W, LAMP_H = 0.10, 0.045                  # as the DOCKING STN tile
LAMP_SPOTS = {'EngineLimit': (0.29, 0.945), 'Thruster_L': (0.3475, 0.88), 'Thruster_R': (0.2325, 0.88)}
# ---- the throttle red line
RL_CAP_FRAC = 105.0 / 200.0                   # Economy.md: draw the red line at 105 m/s; full throttle 200 m/s


def f7a_belly_z(X):
    """The nose cone mesh's bottom line (phi -90 is a vertex column; the mesh is linear between the stations), m."""
    xs = CONE_XS
    for a_, b_ in zip(xs, xs[1:]):
        if a_ <= X <= b_:
            f = (X - a_) / (b_ - a_)
            return cone_pt(a_, -90).z * (1 - f) + cone_pt(b_, -90).z * f
    return cone_pt(min(max(X, xs[0]), xs[-1]), -90).z


# ================================================================ the NOSE camera pod
def _f7a_nose_cam():
    zb = f7a_belly_z(NC_X)
    slope = math.degrees(math.atan2(f7a_belly_z(NC_X + 8) - f7a_belly_z(NC_X - 8), 0.16))
    F7A['nc_belly'] = (zb, slope)
    ZA = -NC_DROP                                 # the bullet's axis in the pod frame
    a = Asset('SM_ShipExt_NoseCam', f'Hull camera 5 NOSE (F7a.5): a small chrome 60s chin camera under the nose cone, looking straight ahead (the F6d Hull-O-Vision family: the same three-barrel lens turret with Ink glass). A Panel Slate pad 13 x 8.5 (tilted {slope:.1f} deg to sit flat on the belly, 4 mm sunk into it) with four chrome rivets; a slate streamlined pylon 6.4 chord x 2 down to a chrome bullet r {NC_R * 100:.1f} x 23 with a rounded tail and a little slate keel fin; a Hull Cream band with NOSE stencilled on each side (Ink, cap 1.6); a chrome lens turret disc r 5 and three barrels (r 1.8 x 4.5 on the axis, r 1.3 x 2.8 and r 1.05 x 2.1 below it) with Ink glass. Pivot = the mount point on the belly (the nose cone\'s HullCam_Nose socket, HF ({NC_X:.0f}, 0, {zb * 100:.1f})), +X = the view (straight ahead, level), +Z up: the pod hangs {NC_DROP * 100:.0f} cm below the pivot. Sockets Lens (the capture origin on the main barrel\'s glass, +X along the view, +Z = picture up) and Base (the pivot). UCX: one box.')
    a.section = 'F7a'
    PAD = R(0, -slope, 0)
    a.add(bm_box(0.13, 0.085, 0.012, 0.003, 1), 'PanelSlate', mat=PAD @ T(0, 0, -0.002))
    for sx in (-1, 1):
        for sy in (-1, 1):
            a.add(rivet(0.006, 5), 'ChromeTrim', mat=PAD @ T(sx * 0.050, sy * 0.030, -0.008) @ R(180, 0, 0))
    strut = [(0.032, 0.0), (0.02, 0.008), (0.0, 0.010), (-0.02, 0.008), (-0.032, 0.0), (-0.02, -0.008), (0.0, -0.010), (0.02, -0.008)]
    a.add(bm_extrude(strut, ZA + 0.02, 0.0), 'PanelSlate', mat=T(-0.005, 0, 0), smooth_angle=50)
    BX = T(0, 0, ZA) @ R(0, 90, 0)                # lathe z = +X along the view
    a.add(lathe_wind([(0.0, -0.115), (0.02, -0.11), (0.034, -0.097), (0.041, -0.078), (NC_R, -0.06), (NC_R, -0.035)], 16),
          'ChromeTrim', mat=BX, smooth_angle=50)
    a.add(lathe_wind([(NC_R + 0.0005, -0.035), (NC_R + 0.0005, 0.025)], 16), 'HullCream', mat=BX, smooth_angle=50)
    a.add(lathe_wind([(NC_R, 0.025), (NC_R, 0.055), (0.0, 0.055)], 16), 'ChromeTrim', mat=BX, smooth_angle=50)
    a.add(bm_extrude([(0.0, 0.0), (-0.045, 0.0), (-0.03, -0.04), (0.0, -0.025)], -0.003, 0.003), 'PanelSlate',
          mat=T(-0.045, 0, ZA - NC_R + 0.008) @ R(90, 0, 0))
    a.add(bm_cyl(0.05, 0.014, 16), 'ChromeTrim', mat=T(0.062, 0, ZA) @ R(0, 90, 0))
    lens_x = 0.069
    for (oy, oz), r_, L_ in (((0.0, 0.0), 0.018, 0.045), ((0.027, -0.019), 0.013, 0.028), ((-0.027, -0.019), 0.0105, 0.021)):
        a.add(bm_cyl(r_, L_, 10), 'ChromeTrim', mat=T(lens_x + L_ / 2, oy, ZA + oz) @ R(0, 90, 0))
        a.add(bm_disc(r_ * 0.78, 10), 'Ink', mat=T(lens_x + L_ + 0.0005, oy, ZA + oz) @ R(0, 90, 0))
    for sy, Fc in ((1, FACE['+Y']), (-1, FACE['-Y'])):
        text(a, 'NOSE', 0.016, 'Ink', T(-0.005, sy * (NC_R + 0.0009), ZA) @ Fc, 0, 0, 0.0, max_w=0.055, res=1)
    lens = T(lens_x + 0.045 + 0.001, 0, ZA)
    a.socket('Lens', mat=lens)
    a.socket('Base', (0, 0, 0))
    a.col((0.235, 0.10, NC_DROP + 0.078), (0.0, 0, (ZA - 0.074 + 0.004) / 2))
    F7A['nc_lens_local'] = lens
    # the cone's socket: the pod's frame on the belly (level, +X forward)
    cn = ASSETS['SM_ShipExt_NoseCone']
    cn.socket('HullCam_Nose', mat=T(NC_X / 100.0, 0, zb))
    cn.note += (f' F7a: socket HullCam_Nose (channel 5 NOSE: on the belly under the point, HF ({NC_X:.0f}, 0, {zb * 100:.1f}), '
                '+X straight ahead and level, +Z up: SM_ShipExt_NoseCam hangs from it).')
    cn.also = tuple(sorted(set(getattr(cn, 'also', ())) | {'F7a'}))


# ================================================================ the throttle red line
def _f7a_red_line():
    a = Asset('SM_FlightDeck_ThrottleRedLine', f'Throttle quadrant red line (F7a.4: the engine cap, drawn at {RL_CAP_FRAC * 200:.0f} m/s = lever {RL_CAP_FRAC:.3f}): two lit Hazard Red strips 0.8 wide x 3.6 long across the chrome top plates either side of the slot (the slot stays open for the lever shafts), 2.5 mm proud of the arc, HazardRed_Glow on MI_Palette_Lamp. Pivot = the quadrant top\'s arc centre (quadrant frame (0, 0, {TQ_ZC * 100:.0f}) cm, r {TQ_R * 100:.0f}), the strips on top at the arc\'s centre (lever 0.5): attach to the quadrant there and pitch it like the lever (lever f -> pitch Lerp(30, -30, f) in UE, within 2.2 deg of the scale everywhere). Hidden when the cap is off. No collision.', nocol=True)
    a.section = 'F7a'
    for sy in (-1, 1):
        a.add(bm_box(0.008, 0.036, 0.0025), 'HazardRed_Glow', (0, sy * 0.049, TQ_R + 0.00525))


# ================================================================ cockpit lamp tiles (the DOCKING STN tile style)
def f7a_tile(name, legend, states, mark, note):
    """A cockpit annunciator tile SM_FlightDeck_<name>_<state> per (state, lens swatch): a rounded lens LAMP_W x LAMP_H
    with its shape mark at the left and a two-line legend. Pivot = the seat centre, +Z out of the face, +X up (the kit's
    lens convention; drawing frame HB_F: x = reader's right, y = up). Off: a Panel Slate lens with the legend in Regolith;
    lit: the lamp cell on MI_Palette_Lamp with an Ink legend, steady (ArtStyle: no amber lamp ever blinks)."""
    w, h = LAMP_W, LAMP_H
    lines = legend.split(' / ')
    for st, lens_sw in states:
        lit = st != 'Off'
        ink = 'Ink' if lit else 'Regolith'
        what = f'lit: {lens_sw} on MI_Palette_Lamp, Ink legend, steady' if lit else 'off: a Panel Slate lens, the legend in Regolith (readable unlit)'
        a = Asset(f'SM_FlightDeck_{name}_{st}', f'Cockpit lamp "{legend.replace(" / ", " ")}" ({w * 100:.0f} x {h * 100:.1f} cm, the DOCKING STN tile style), {what}. {note}Pivot = the tile seat centre on the console\'s hood face, +Z out of the face, +X up. No collision.', nocol=True)
        a.section = 'F7a'
        a.add(bm_extrude(rrect(w, h, 0.006, 2), -0.004, 0.004, cham=0.0015, back=False), lens_sw, mat=HB_F)
        mx = -w / 2 + 0.013
        if mark == 'left':
            poly = [ngon(0.0085, 3, mx, 0, rot=180)]
        elif mark == 'right':
            poly = [ngon(0.0085, 3, mx, 0, rot=0)]
        else:                                    # 'bar': the limit line
            poly = [rect(mx - 0.007, -0.0022, mx + 0.007, 0.0022), rect(mx - 0.0012, -0.008, mx + 0.0012, 0.008)]
        a.add(bm_flat_polys(poly, 0.005), ink, mat=HB_F)          # 1 mm proud: 0.2 mm z-fought in the renders
        tx = mx + 0.011 + (w / 2 - 0.005 - (mx + 0.011)) / 2
        tw = w / 2 - 0.005 - (mx + 0.011)
        text(a, lines[0], 0.0115, ink, HB_F, tx, 0.0095, 0.005, max_w=tw, res=1)
        text(a, lines[1], 0.0115, ink, HB_F, tx, -0.0095, 0.005, max_w=tw, res=1)


def _f7a_lamps():
    f7a_tile('EngineLimitLamp', 'ENGINE / LIMIT', (('Off', 'PanelSlate'), ('On', 'ShuttleOrange_Glow')), 'bar',
             'F7a.4: lit while the engine is capped (engine bay Holed or on fire); the bar mark is the throttle\'s red line. ')
    for side, word, mk in (('L', 'LEFT', 'left'), ('R', 'RIGHT', 'right')):
        f7a_tile(f'ThrusterLamp_{side}', f'THRUSTER / {word}', (('Off', 'PanelSlate'), ('Amber', 'ShuttleOrange_Glow'),
                                                               ('Red', 'HazardRed_Glow')), mk,
                 f'F7a.3: the {word.lower()} pod: Amber = Dented, Red = Broken (steady, the spec\'s call); the arrowhead points to the pod\'s side. ')


# ================================================================ the cough puff shape
def _f7a_puff():
    a = Asset('SM_FX_Puff_Ink', 'Soot puff (F7a NS_EngineCough): icosahedron r 0.10, flat-shaded (Ink, MI_Palette, lit, never emissive), the black sibling of SM_FX_Puff.' + FX_NOTE, nocol=True)
    a.section = 'F7a'
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=1, radius=0.10)
    a.add(b, 'Ink', **FLAT)


def f7a_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'F7a'
    _f7a_nose_cam()
    _f7a_red_line()
    _f7a_lamps()
    _f7a_puff()
    SECTION = keep


# ================================================================ checks
def _f7a_tile_frames():
    """Console-frame matrices of the three lamp spots (on the hood face, lens seat on the face)."""
    return {k: fd_hood(y_, z_, 0.0) for k, (y_, z_) in LAMP_SPOTS.items()}


def _ue_tf(M, scale_cm=100.0):
    """A Blender asset-frame matrix -> the UE TF(...) text for editor-operator (cm, Y flipped, rzx(z, x))."""
    p = M.translation
    xa = M.to_3x3() @ Vector((1, 0, 0))
    za = M.to_3x3() @ Vector((0, 0, 1))
    return (f'TF(({p.x * scale_cm:.1f}, {-p.y * scale_cm:.1f}, {p.z * scale_cm:.1f}), '
            f'rzx(({za.x:.4f}, {-za.y:.4f}, {za.z:.4f}), ({xa.x:.4f}, {-xa.y:.4f}, {xa.z:.4f})))')


def f7a_post_build():
    from mathutils.bvhtree import BVHTree
    for nm, a in ASSETS.items():
        if a.section != 'F7a':
            continue
        b = F7A_BUDGET.get(nm, 200)
        print(f'F7A TRIS {nm}: {a.tris} / {b}' + ('  OVER BUDGET' if a.tris > b else ''))
    zb, slope = F7A['nc_belly']
    print(f'F7A NOSECAM mount HF ({NC_X:.0f}, 0, {zb * 100:.1f}), belly slope {slope:.1f} deg, pod axis HF Z {(zb - NC_DROP) * 100:.1f}, '
          f'lens HF X {NC_X + (F7A["nc_lens_local"].translation.x) * 100:.1f}')
    # NOSE view: the share of the 70 deg (4:3) frame the ship itself blocks, on a 32 x 24 ray grid from the lens, against
    # the nose cone and the hull (the pod excluded); also for a few other mounts (where to move it if the cone changes)
    me = ASSETS['SM_ShipExt_NoseCone'].obj.data
    bvh = BVHTree.FromPolygons([v.co.copy() for v in me.vertices], [tuple(p.vertices) for p in me.polygons])
    th = math.tan(math.radians(NC_FOV / 2))
    tv = th * 0.75

    def blocked(lx, lz):
        o, n = Vector((lx, 0, lz)), 0
        top = 0.0
        for j in range(24):
            for i in range(32):
                d = Vector((1.0, ((i + 0.5) / 32 * 2 - 1) * th, ((j + 0.5) / 24 * 2 - 1) * tv)).normalized()
                hit = bvh.ray_cast(o + d * 0.002, d, 30.0)
                if hit[0] is not None:
                    n += 1
                    top = max(top, 24 - j)
        return n / (32 * 24), top
    lens = F7A['nc_lens_local'].translation
    res = []
    for X_, dr in ((NC_X, NC_DROP), (NC_X - 30, NC_DROP), (NC_X, NC_DROP - 0.03), (NC_X, NC_DROP + 0.03), (NC_X - 50, NC_DROP + 0.03)):
        zb_ = f7a_belly_z(X_)
        frac, _t = blocked(X_ / 100.0 + lens.x, zb_ - dr)
        res.append((X_, dr, frac))
    F7A['nc_blocked'] = res[0][2]
    print('F7A NOSEVIEW blocked share of the frame (mount X, drop): ' +
          '; '.join(f'({x_:.0f}, {d_ * 100:.0f} cm) {f_ * 100:.1f} %' for x_, d_, f_ in res) + '  (built: the first)')
    print('F7A LAMPS console-local (UE cm, for editor-operator; tile +Z out of the hood face, +X up it):')
    for k, M in _f7a_tile_frames().items():
        print(f'F7A LAMP {k}: {_ue_tf(M)}')
    # lamp spots: the gap from each tile's outline to the neighbours' meshes on the hood (the course ball housing, the
    # radar scope, the other tiles' outlines), cm; and the tile's lens seat against the hood face (it sits on the plane)
    cs = dict(ASSETS['SM_FlightDeck_Console'].sockets)
    near = []
    for an, sn in (('SM_FlightDeck_CourseBallHousing', 'CourseBall'), ('SM_FlightDeck_RadarScope', 'Slot_Radar')):
        Mn = cs[sn]
        near.append((an[13:], [Mn @ v.co for v in ASSETS[an].obj.data.vertices]))
    outl = {}
    for k, M in _f7a_tile_frames().items():
        pts = []
        for i in range(24):
            u = i / 24.0
            if u < 0.25:
                q = (-LAMP_H / 2 + LAMP_H * u * 4, -LAMP_W / 2)
            elif u < 0.5:
                q = (LAMP_H / 2, -LAMP_W / 2 + LAMP_W * (u - 0.25) * 4)
            elif u < 0.75:
                q = (LAMP_H / 2 - LAMP_H * (u - 0.5) * 4, LAMP_W / 2)
            else:
                q = (-LAMP_H / 2, LAMP_W / 2 - LAMP_W * (u - 0.75) * 4)
            pts.append(M @ Vector((q[0], q[1], 0.004)))       # tile +X = up the face, +Y = across (HB_F drawing)
        outl[k] = pts
    for k, pts in outl.items():
        gaps = [f'{nm_} {100 * min((p - v).length for p in pts for v in vs):.1f}' for nm_, vs in near]
        gaps += [f'{k2} {100 * min((p - q).length for p in pts for q in pts2):.1f}' for k2, pts2 in outl.items() if k2 != k]
        print(f'F7A LAMPCLEAR {k}: ' + ', '.join(gaps) + ' cm')
    print(f'F7A REDLINE cap {RL_CAP_FRAC * 200:.0f} m/s = lever {RL_CAP_FRAC:.3f}: UE pitch {math.degrees(-math.asin((0.32 * RL_CAP_FRAC - 0.16) / TQ_R)):.2f} '
          f'deg on the scale (the lever\'s own formula gives {30 - 60 * RL_CAP_FRAC:.2f}); attach at quadrant (0, 0, {TQ_ZC * 100:.0f}) cm')


# ================================================================ previews
def f7a_group(key, objs):
    F7AV.setdefault(key, []).extend(objs)


def f7a_previews():
    """On the ship layout preview (SLM): the NOSE pod, the three lamps on the hood (lit: ENGINE LIMIT, LEFT red, RIGHT
    amber), the red line on the quadrant, a frozen cough at both pod nozzles; plus a lamp lineup off to the side."""
    global F7AC
    F7AC = bpy.data.collections.new('PreviewF7a')
    scene.collection.children.link(F7AC)
    F7AC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    NC = SLM @ sk('SM_ShipExt_NoseCone', 'HullCam_Nose')
    F7A['nc_m'] = NC
    F7A['nc_obj'] = inst('SM_ShipExt_NoseCam', NC)
    CN = SL_EYES['console']
    F7A['CN'] = CN
    st = {'EngineLimit': 'EngineLimitLamp_On', 'Thruster_L': 'ThrusterLamp_L_Red', 'Thruster_R': 'ThrusterLamp_R_Amber'}
    for k, M in _f7a_tile_frames().items():
        inst_lamp('SM_FlightDeck_' + st[k], CN @ M)
    TQ = CN @ sk('SM_FlightDeck_Console', 'Throttle')
    F7A['TQ'] = TQ
    phi = math.degrees(math.asin((0.32 * RL_CAP_FRAC - 0.16) / TQ_R))
    inst_lamp('SM_FlightDeck_ThrottleRedLine', TQ @ T(0, 0, TQ_ZC) @ R(0, phi, 0))
    # the lever past the line (0.75): move the ship preview's lever there for the renders (back at the end)
    lv = [o for o in bpy.data.objects if o.name.startswith('SM_FlightDeck_ThrottleLever_pv')
          and (o.matrix_world.translation - (TQ @ Vector((0, 0, 0.05)))).length < 0.01]
    F7A['lever'] = [(o, o.matrix_world.copy()) for o in lv]
    # a frozen cough (t = 0.35 s of NS_EngineCough) at each pod's Exhaust socket: soot puffs and two slate smoke puffs
    rng = __import__('random').Random(73)
    cough = []
    for sd in (1, -1):
        P = SLM @ T(POD_PIV[0], sd * POD_Y, POD_PIV[1]) @ Matrix.Diagonal((1, sd, 1, 1))
        EX = P @ sk('SM_ThrusterPod_Root', 'Kink') @ sk('SM_ThrusterPod_Tip', 'Exhaust')
        o = EX.translation
        d = (EX.to_3x3() @ Vector((1, 0, 0))).normalized()      # Exhaust +X = aft, out of the nozzle
        for k in range(9):
            t = 0.15 + 1.0 * rng.random()
            off = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))) * 0.25 * t
            s = 0.8 + 1.6 * t
            cough.append(inst('SM_FX_Puff_Ink', T(*(o + d * t + off)) @ R(rng.uniform(0, 90), rng.uniform(0, 90), 0) @ scl(s)))
        for k in range(3):
            t = 0.3 + 0.6 * rng.random()
            off = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 1))) * 0.3
            cough.append(inst('SM_FX_Puff', T(*(o + d * t + off)) @ R(rng.uniform(0, 90), 0, rng.uniform(0, 90)) @ scl(1.8 + 0.8 * t)))
        cough.append(inst_lamp('SM_FX_Spark_Orange', T(*(o + d * 0.08)) @ scl(5.0)))
        F7A.setdefault('ex', []).append(EX)
    f7a_group('cough', cough)
    # the lamp lineup (every state), off to the side of the docking lineup
    LX = T(SLX + 30.0, 34.0, 0)
    F7A['LX'] = LX
    pv_mesh('pv_f7a_board', [(bm_box(0.02, 0.60, 0.40), 'PanelSlate', LX @ T(0, 0, 1.0))])
    names = [('EngineLimitLamp', ('Off', 'On')), ('ThrusterLamp_L', ('Off', 'Amber', 'Red')), ('ThrusterLamp_R', ('Off', 'Amber', 'Red'))]
    for i, (nm, sts) in enumerate(names):
        for j, s_ in enumerate(sts):
            m_ = LX @ m_on((0.011, -0.15 + 0.15 * i, 1.12 - 0.075 * j), (0, 0, 1), (1, 0, 0))
            (inst_lamp if s_ != 'Off' else inst)(f'SM_FlightDeck_{nm}_{s_}', m_)
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        F7AC.objects.link(o)
    for o in F7AV.get('cough', []):
        o.hide_render = True


# ================================================================ renders
def f7a_renders():
    if os.environ.get('F7A_NORENDER'):
        return
    import numpy as np
    SLC.hide_render = False
    F7AC.hide_render = False
    hide = []
    for nm in ('pv_sl_depot', 'pv_sl_space', 'pv_sl_stars', 'pv_sl_planet'):
        o = bpy.data.objects.get(nm)
        if o is not None:
            hide.append((o, o.hide_render))
            o.hide_render = True
    lights = []

    def lamp(loc, e=150):
        pl = bpy.data.lights.new(f'F7Lamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
        return po
    rng = __import__('random').Random(41)
    extra = [pv_mesh('pv_f7a_stars', [(bm_box(0.25, 0.25, 0.25), 'Starlight', T(SLX + rng.uniform(-200, 200), rng.uniform(-200, 200), rng.uniform(-120, 160)))
                                      for _ in range(700)])]
    # three rocks ahead of the nose for the NOSE feed (25, 45 and 70 m out)
    for nm, x_, y_, z_, s_ in (('SM_Asteroid_Medium_01', 25.0, 3.0, 1.0, 1.0), ('SM_Asteroid_Large_02', 45.0, -7.0, 2.5, 1.0),
                               ('SM_Asteroid_Small_03', 70.0, 5.0, -3.0, 1.6)):
        if nm in ASSETS:
            extra.append(inst(nm, SLM @ T(25.45 + x_, y_, 0.3 + z_) @ R(20, 30, 10) @ scl(s_)))
    for o in extra:
        o.hide_render = False
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    tiles = []
    scene.render.resolution_x, scene.render.resolution_y = 800, 450

    def ts(loc, target, lens_=30):
        tiles.append(f'_f7{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens_)

    def V(x, y, z):                              # HF cm on the ship preview -> Blender world
        return tuple(SLM @ hf(x, y, z))
    NC = F7A['nc_m']
    # 1. the NOSE pod under the nose, from below, ahead and to starboard; 2. close, from the side
    lamp(V(2600, 150, -120), 120)
    ts(V(2780, 260, -110), V(2470, 0, 0), 30)
    ts(V(2490, 120, -20), V(2490, 0, -3), 40)
    # 3. the hood row from PilotEye: ENGINE LIMIT lit, LEFT red, RIGHT amber (between the course ball and the radar)
    CN = F7A['CN']
    pe = SL_EYES['pilot'].translation
    lamp(tuple(CN @ Vector((-0.9, 0.2, 1.7))), 60)
    tgt = CN @ Vector((-0.03, 0.29, 0.90))
    ts(tuple(pe), tuple(tgt), 30)
    # 4. the lamp lineup (Off, lit states)
    LX = F7A['LX']
    lamp(tuple((LX @ T(0.9, 0, 1.4)).translation), 120)
    ts(tuple((LX @ T(0.55, 0.0, 1.06)).translation), tuple((LX @ T(0.0, 0.0, 1.05)).translation), 40)
    # 5. the throttle quadrant from above the pilot's shoulder: the red line lit, the lever past it (0.75)
    TQ = F7A['TQ']
    for o, m0 in F7A['lever']:
        o.matrix_world = TQ @ fd_sock('SM_FlightDeck_ThrottleQuadrant', 'LeverPivot') @ R(0, -30 + 60 * 0.75, 0)
    lamp(tuple((TQ @ T(-0.3, 0.3, 0.6)).translation), 25)
    ts(tuple((TQ @ T(-0.42, 0.30, 0.42)).translation), tuple((TQ @ T(0.0, 0.0, 0.07)).translation), 40)
    # 6. the cough at the port pod's nozzle, from aft and above (the DOOR camera's side)
    for o in F7AV['cough']:
        o.hide_render = False
    ex = F7A['ex'][0].translation
    lamp(tuple(ex + Vector((-2.0, 1.5, 2.0))), 300)
    ts(tuple(ex + Vector((-4.2, 2.6, 2.4))), tuple(ex + Vector((-0.6, 0, 0))), 30)
    contact_sheet(tiles, 3, '39_F7a.png', '39_F7a_Gray.png')
    tiles.clear()
    # ---- the feeds (160 x 120 amber, posterized like M_HullCamScreen): NOSE ahead (no cough); DOOR and TAIL with the cough
    INK, AMB, STAR = [np.array(hex_srgb(h), dtype=np.float32) for h in ('1B1B1F', 'FFA530', 'FFF6D8')]

    def feed(raw):
        img = bpy.data.images.load(os.path.join(OUT, 'Renders', raw))
        a = np.array(img.pixels[:], dtype=np.float32).reshape(120, 160, 4)[::-1, :, :3]
        bpy.data.images.remove(img)
        os.remove(os.path.join(OUT, 'Renders', raw))
        Lm = a @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
        s = np.minimum(np.floor(np.clip(Lm, 0, 1) * 5), 4) / 4
        t1 = np.clip(s / 0.5, 0, 1)[..., None]
        t2 = np.clip((s - 0.5) / 0.5, 0, 1)[..., None]
        col = np.where((s <= 0.5)[..., None], INK + (AMB - INK) * t1, AMB + (STAR - AMB) * t2)
        vv = np.mgrid[0:120, 0:160][0]
        return col * np.where((vv % 2 == 1)[..., None], 0.6, 1.0)

    def save_rgb(arr_top, fname):
        h, w_ = arr_top.shape[:2]
        im = bpy.data.images.new(fname, w_, h, alpha=False)
        px = np.ones((h, w_, 4), dtype=np.float32)
        px[..., :3] = arr_top[::-1]
        im.pixels.foreach_set(px.ravel())
        im.filepath_raw = os.path.join(OUT, 'Renders', fname)
        im.file_format = 'PNG'
        im.save()
    scene.render.resolution_x, scene.render.resolution_y = 160, 120
    F7A['nc_obj'].hide_render = True                 # the pod's own body sits behind its lens
    cams = [('5 NOSE', NC @ F7A['nc_lens_local'], False)]
    if 'cams' in F6D:
        cams.append(('1 DOOR', F6D['cams']['1 DOOR'] @ R(0, -8, 0) @ F6D['lens_local'], True))   # HC_AIM 1: up 8
        cams.append(('2 TAIL', F6D['cams']['2 TAIL'] @ F6D['lens_local'], True))
    feeds = []
    for lab, L_, cough in cams:
        for o in F7AV['cough']:
            o.hide_render = not cough
        raw = f'_f7raw{len(feeds)}.png'
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.matrix_world = L_ @ T(0.01, 0, 0) @ R(90, 0, -90)
        cam_d.angle = math.radians(NC_FOV)
        scene.render.filepath = os.path.join(OUT, 'Renders', raw)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        feeds.append(feed(raw))
        print('F7A FEED', lab, 'cough shown' if cough else '')
    big = [np.repeat(np.repeat(f_, 4, axis=0), 4, axis=1) for f_ in feeds]
    gap = np.zeros((480, 8, 3), dtype=np.float32)
    row = []
    for b_ in big:
        row += [b_, gap]
    save_rgb(np.concatenate(row[:-1], 1), '40_F7a_Feeds.png')
    print('rendered 40_F7a_Feeds.png:', ', '.join(c[0] for c in cams))
    F7A['nc_obj'].hide_render = False
    # put everything back
    for o, m0 in F7A['lever']:
        o.matrix_world = m0
    for o in F7AV['cough']:
        o.hide_render = True
    for o, h_ in hide:
        o.hide_render = h_
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    for o in extra:
        bpy.data.objects.remove(o, do_unlink=True)
    F7AC.hide_render = True
    SLC.hide_render = True
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
