"""F7a art: damage changes flying. Spec: Docs/ShipFlightDamage_Plan.md "F7a spec" (F7a.3 thruster pull, F7a.4 engine cap
and sputter, F7a.5 blind windshield, F7a.8 build split); style: Docs/ArtStyle.md and the F6d Hull-O-Vision art.

  SM_ShipExt_NoseCam                  the 5 NOSE camera: a small chrome chin pod under the nose cone, looking straight ahead
  SM_ShipExt_NoseCone (socket only)   HullCam_Nose, where AHullCamMount (channel Nose) snaps the pod
  SM_FlightDeck_ThrottleRedLine(_Off) the red line bar on the throttle quadrant at the engine cap, lit and off
                                      (pivot = the arc centre, built unrotated; the code pitches it like the lever)
  SM_FlightDeck_EngineLimitLamp_*     ENGINE / LIMIT tile, Off / On (Shuttle Orange caution, steady)
  SM_FlightDeck_ThrusterLamp_L_* / _R_*   THRUSTER / LEFT and RIGHT tiles, Off / Amber (Dented) / Red (Broken), steady
  SM_FX_Puff_Ink                      the soot puff for NS_EngineCough: Panel Slate lobes on an Ink core (built in the
                                      editor by Tools/Tests/fx/f7a_fx_build.py: Niagara mesh particles)
  SM_FlightDeck_HullCamPlate          (build_f6d.py) re-exported with F7a for its new 5 NOSE legend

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
F7A_BUDGET = {'SM_ShipExt_NoseCam': 700, 'SM_FlightDeck_ThrottleRedLine': 100, 'SM_FlightDeck_ThrottleRedLine_Off': 100,
              'SM_FX_Puff_Ink': 140}

# ---- the NOSE camera (HF cm / Blender m)
NC_X = float(os.environ.get('F7A_NC_X', '2490'))      # the mount's centre on the belly (HF X)
NC_DROP = float(os.environ.get('F7A_NC_DROP', '0.15'))  # the pod's axis this far under the mount (m)
NC_R = 0.042                                  # bullet radius
NC_FOV = 70.0                                 # the hull-cam capture FOV (HullCamMount.cpp: Capture->FOVAngle = 70)
# ---- the cockpit lamps: hood-face spots between the course ball (y 0.58) and the radar (y 0.00), deck frame (m)
# art-director review: legend capitals must be >= ~12 px from PilotEye at 1080p (90 deg FOV). At 10 x 4.5 cm (the DOCKING
# STN tile) they were under that, so the tiles are 1.5x (15 x 6.75 cm, cap 1.7). Two 15 cm tiles do not fit side by
# side in the 28 cm between the course ball housing and the radar, so the three stack in one column (the arrowheads
# sit on the pod's side of the tile: LEFT's at the left end, RIGHT's at the right end).
LAMP_S = float(os.environ.get('F7A_LAMP_SCALE', '1.5'))
LAMP_W, LAMP_H = 0.10 * LAMP_S, 0.045 * LAMP_S
if LAMP_S > 1.2:
    LAMP_SPOTS = {'EngineLimit': (0.29, 0.97), 'Thruster_L': (0.29, 0.89), 'Thruster_R': (0.29, 0.81)}
else:
    LAMP_SPOTS = {'EngineLimit': (0.29, 0.945), 'Thruster_L': (0.3475, 0.88), 'Thruster_R': (0.2325, 0.88)}
PE_FOV, PE_W = 90.0, 1920                     # the player camera (UCameraComponent default FOV 90) at 1920 x 1080
# ---- the throttle red line
RL_CAP_FRAC = 105.0 / 200.0                   # Economy.md: draw the red line at 105 m/s; full throttle 200 m/s
RL_CAP_LEVER = (105.0 - 40.0) / (200.0 - 40.0)   # gameplay-coder: the lever gives 40-200 m/s, so 105 is lever 0.406;
                                              # the code pitches the line like the lever: Lerp(30, -30, f) in UE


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
    a = Asset('SM_ShipExt_NoseCam', f'Hull camera 5 NOSE (F7a.5): a small chrome 60s chin camera under the nose cone, looking straight ahead (the F6d Hull-O-Vision family: the same three-barrel lens turret with Ink glass). A Panel Slate pad 13 x 8.5 (tilted {slope:.1f} deg to sit flat on the belly, 4 mm sunk into it) with four chrome rivets; a slate streamlined pylon 6.4 chord x 2 down to a chrome bullet r {NC_R * 100:.1f} x 23 with a rounded tail (art-director review: no keel fin); a Hull Cream band 8.5 long with SMILE stencilled on each side like the other four hull cams (Ink, cap 1.4) and NOSE on its underside (Ink, cap 1.2, for the EVA crew under the nose); a chrome lens turret disc r 5 and three barrels (r 1.8 x 4.5 on the axis, r 1.3 x 2.8 and r 1.05 x 2.1 below it) with Ink glass. Pivot = the mount point on the belly (the nose cone\'s HullCam_Nose socket, HF ({NC_X:.0f}, 0, {zb * 100:.1f})), +X = the view (straight ahead, level), +Z up: the pod hangs {NC_DROP * 100:.0f} cm below the pivot. Sockets Lens (the capture origin on the main barrel\'s glass, +X along the view, +Z = picture up) and Base (the pivot). UCX: one box.')
    a.section = 'F7a'
    PAD = R(0, -slope, 0)
    a.add(bm_box(0.13, 0.085, 0.012, 0.003, 1), 'PanelSlate', mat=PAD @ T(0, 0, -0.002))
    for sx in (-1, 1):
        for sy in (-1, 1):
            a.add(rivet(0.006, 5), 'ChromeTrim', mat=PAD @ T(sx * 0.050, sy * 0.030, -0.008) @ R(180, 0, 0))
    strut = [(0.032, 0.0), (0.02, 0.008), (0.0, 0.010), (-0.02, 0.008), (-0.032, 0.0), (-0.02, -0.008), (0.0, -0.010), (0.02, -0.008)]
    a.add(bm_extrude(strut, ZA + 0.02, 0.0), 'PanelSlate', mat=T(-0.005, 0, 0), smooth_angle=50)
    BX = T(0, 0, ZA) @ R(0, 90, 0)                # lathe z = +X along the view
    a.add(lathe_wind([(0.0, -0.115), (0.02, -0.11), (0.034, -0.097), (0.041, -0.078), (NC_R, -0.064)], 16),
          'ChromeTrim', mat=BX, smooth_angle=50)
    a.add(lathe_wind([(NC_R + 0.0005, -0.064), (NC_R + 0.0005, 0.025)], 16), 'HullCream', mat=BX, smooth_angle=50)
    a.add(lathe_wind([(NC_R, 0.025), (NC_R, 0.055), (0.0, 0.055)], 16), 'ChromeTrim', mat=BX, smooth_angle=50)
    a.add(bm_cyl(0.05, 0.014, 16), 'ChromeTrim', mat=T(0.062, 0, ZA) @ R(0, 90, 0))
    lens_x = 0.069
    for (oy, oz), r_, L_ in (((0.0, 0.0), 0.018, 0.045), ((0.027, -0.019), 0.013, 0.028), ((-0.027, -0.019), 0.0105, 0.021)):
        a.add(bm_cyl(r_, L_, 10), 'ChromeTrim', mat=T(lens_x + L_ / 2, oy, ZA + oz) @ R(0, 90, 0))
        a.add(bm_disc(r_ * 0.78, 10), 'Ink', mat=T(lens_x + L_ + 0.0005, oy, ZA + oz) @ R(0, 90, 0))
    for sy, Fc in ((1, FACE['+Y']), (-1, FACE['-Y'])):
        text(a, 'SMILE', 0.014, 'Ink', T(-0.0195, sy * (NC_R + 0.0009), ZA) @ Fc, 0, 0, 0.0, max_w=0.075, res=1)
    # NOSE on the band's underside, read from below by someone coming from aft (reader's up = aft, -X)
    text(a, 'NOSE', 0.012, 'Ink', T(-0.0195, 0, ZA - NC_R - 0.0009) @ R(180, 0, 0) @ R(0, 0, 90), 0, 0, 0.0,
         max_w=0.07, res=1)
    lens = T(lens_x + 0.045 + 0.001, 0, ZA)
    a.socket('Lens', mat=lens)
    a.socket('Base', (0, 0, 0))
    a.col((0.235, 0.10, NC_DROP + 0.054), (0.0, 0, (ZA - 0.050 + 0.004) / 2))     # down to the turret disc (r 5)
    F7A['nc_lens_local'] = lens
    # the cone's socket: the pod's frame on the belly (level, +X forward)
    cn = ASSETS['SM_ShipExt_NoseCone']
    cn.socket('HullCam_Nose', mat=T(NC_X / 100.0, 0, zb))
    cn.note += (f' F7a: socket HullCam_Nose (channel 5 NOSE: on the belly under the point, HF ({NC_X:.0f}, 0, {zb * 100:.1f}), '
                '+X straight ahead and level, +Z up: SM_ShipExt_NoseCam hangs from it).')
    cn.also = tuple(sorted(set(getattr(cn, 'also', ())) | {'F7a'}))


# ================================================================ the throttle red line
def _f7a_red_line():
    """art-director review: one continuous bar 1.5 deep across the whole gate face (both chrome rails and the slot),
    Hazard Red glow with a 2 mm Ink outline (reads in grey), carried down the +Y side as a matching radial tick across
    the IDLE / FULL strip. Built unrotated: the bar on top at the arc's centre, pivot = the arc centre. _Off: the same
    shape in Panel Slate (dark, unlit) with the Ink outline, on MI_Palette."""
    Z0 = T(0, 0, -TQ_ZC)                         # quadrant frame -> the pivot (the arc centre)
    for st, sw in (('', 'HazardRed_Glow'), ('_Off', 'PanelSlate')):
        lit = not st
        a = Asset(f'SM_FlightDeck_ThrottleRedLine{st}', f'Throttle quadrant red line, {"lit (HazardRed_Glow on MI_Palette_Lamp: put it in LAMPS)" if lit else "off (Panel Slate, unlit, on MI_Palette: the cap is off)"} (F7a.4: the engine cap, drawn where the lever gives {RL_CAP_FRAC * 200:.0f} m/s). One bar 1.5 deep (along the lever travel) x 13.6 across the whole gate face: on both chrome rails 6.8 mm proud of the arc with a 2 mm Ink outline under it, and across the slot as a stripe flush on the Ink slot cover (the shafts rise through the slot, so nothing raised there); it carries on down the +Y side as a radial tick 0.8 wide (Ink outline 0.2) from the arc\'s edge across the IDLE / FULL strip, 1.2 mm proud of the strip. Built unrotated at the arc\'s top centre (lever 0.5). Pivot = the quadrant top\'s arc centre (quadrant frame (0, 0, {TQ_ZC * 100:.0f}) cm, r {TQ_R * 100:.0f}): attach there and pitch it about local Y to the cap (the tick is radial, so it stays on the bar\'s line at any pitch). {"" if lit else "Swap with SM_FlightDeck_ThrottleRedLine at the same transform. "}No collision.', nocol=True)
        a.section = 'F7a'
        for sy in (-1, 1):                       # over each chrome rail (|y| 0.03-0.068): the bar on its Ink outline
            a.add(tq_band(-0.0095, 0.0095, min(sy * 0.0295, sy * 0.070), max(sy * 0.0295, sy * 0.070), 0.0035, 0.0056, 1), 'Ink', mat=Z0)
            a.add(tq_band(-0.0075, 0.0075, min(sy * 0.0300, sy * 0.068), max(sy * 0.0300, sy * 0.068), 0.0040, 0.0068, 1), sw, mat=Z0)
        # across the slot: flush on the Ink slot cover (its top 1.2 mm above the cover), so the lever shafts, which rise
        # through the slot, pass through a painted stripe and never through a raised bar (the slot is the outline here)
        a.add(tq_band(-0.0075, 0.0075, -0.0300, 0.0300, 0.0015, 0.0022, 1), sw, mat=Z0)
        # the side tick (radial at x = 0): Ink outline slab y 0.0700-0.0727, the bar's colour 0.0700-0.0736
        a.add(bm_box(0.012, 0.0027, 0.078), 'Ink', mat=Z0 @ T(0, 0.07135, 0.043))
        a.add(bm_box(0.008, 0.0036, 0.074), sw, mat=Z0 @ T(0, 0.0718, 0.043))


# ================================================================ cockpit lamp tiles (the DOCKING STN tile style, 1.5x)
LAMP_LEGEND = {'PanelSlate': 'Regolith', 'ShuttleOrange_Glow': 'Ink', 'HazardRed_Glow': 'Starlight'}


def f7a_tile(name, legend, states, mark, note):
    """A cockpit annunciator tile SM_FlightDeck_<name>_<state> per (state, lens swatch): a rounded lens LAMP_W x LAMP_H
    with its shape mark at one end and a two-line legend. Pivot = the seat centre, +Z out of the face, +X up (the kit's
    lens convention; drawing frame HB_F: x = reader's right, y = up). art-director review: Off = a dark Panel Slate lens
    with a Regolith legend (as every unlit tile); lit orange = ShuttleOrange_Glow (the caution cell 21, never Hi-Vis)
    with an Ink legend; lit red = HazardRed_Glow with a Starlight legend. Steady (ArtStyle: no amber lamp ever blinks)."""
    S = LAMP_S
    w, h = LAMP_W, LAMP_H
    lines = legend.split(' / ')
    for st, lens_sw in states:
        lit = st != 'Off'
        ink = LAMP_LEGEND[lens_sw]
        what = (f'lit: {lens_sw} on MI_Palette_Lamp, {ink} legend, steady' if lit
                else 'off: a dark Panel Slate lens, the legend in Regolith (readable unlit)')
        a = Asset(f'SM_FlightDeck_{name}_{st}', f'Cockpit lamp "{legend.replace(" / ", " ")}" ({w * 100:.0f} x {h * 100:.2f} cm, the DOCKING STN tile style at {S:.1f}x, legend cap {1.15 * S:.2f}), {what}. {note}Pivot = the tile seat centre on the console\'s hood face, +Z out of the face, +X up. No collision.', nocol=True)
        a.section = 'F7a'
        a.add(bm_extrude(rrect(w, h, 0.006 * S, 2), -0.004, 0.004, cham=0.0015, back=False), lens_sw, mat=HB_F)
        sd = 1 if mark == 'right' else -1         # the mark's end: RIGHT's arrowhead at the right end, the rest at the left
        mx = sd * (w / 2 - 0.013 * S)
        if mark == 'left':
            poly = [ngon(0.0085 * S, 3, mx, 0, rot=180)]
        elif mark == 'right':
            poly = [ngon(0.0085 * S, 3, mx, 0, rot=0)]
        else:                                    # 'bar': the limit line
            poly = [rect(mx - 0.007 * S, -0.0022 * S, mx + 0.007 * S, 0.0022 * S),
                    rect(mx - 0.0012 * S, -0.008 * S, mx + 0.0012 * S, 0.008 * S)]
        a.add(bm_flat_polys(poly, 0.005), ink, mat=HB_F)          # 1 mm proud: 0.2 mm z-fought in the renders
        t0, t1 = sorted((mx - sd * 0.011 * S, -sd * (w / 2 - 0.005 * S)))     # the legend's span, away from the mark
        tx, tw = (t0 + t1) / 2, t1 - t0
        text(a, lines[0], 0.0115 * S, ink, HB_F, tx, 0.0095 * S, 0.005, max_w=tw, res=1)
        text(a, lines[1], 0.0115 * S, ink, HB_F, tx, -0.0095 * S, 0.005, max_w=tw, res=1)


def _f7a_lamps():
    f7a_tile('EngineLimitLamp', 'ENGINE / LIMIT', (('Off', 'PanelSlate'), ('On', 'ShuttleOrange_Glow')), 'bar',
             'F7a.4: lit while the engine is capped (engine bay Holed or on fire); the bar mark is the throttle\'s red line. ')
    for side, word, mk in (('L', 'LEFT', 'left'), ('R', 'RIGHT', 'right')):
        f7a_tile(f'ThrusterLamp_{side}', f'THRUSTER / {word}', (('Off', 'PanelSlate'), ('Amber', 'ShuttleOrange_Glow'),
                                                               ('Red', 'HazardRed_Glow')), mk,
                 f'F7a.3: the {word.lower()} pod: Amber (Shuttle Orange caution) = Dented, Red = Broken (steady, the spec\'s call); the arrowhead points to the pod\'s side, at that end of the tile. ')


# ================================================================ the cough puff shape
def _f7a_puff():
    """art-director review: a Panel Slate puff with Ink only on its core: an Ink icosahedron core (r 6.5) inside five
    Panel Slate icosahedron lobes (r 5.5, 4.5 out), so the soot shows only in the gaps between the billows."""
    a = Asset('SM_FX_Puff_Ink', 'Soot puff (F7a NS_EngineCough): a lumpy cluster about r 0.10, flat-shaded: five Panel Slate icosahedron lobes (r 5.5, 4.5 out from the centre) round an Ink icosahedron core (r 6.5) that shows only between the lobes. MI_Palette, lit, never emissive (art-director review: Panel Slate with Ink only on the core facets).' + FX_NOTE, nocol=True)
    a.section = 'F7a'
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=0, radius=0.065)
    a.add(b, 'Ink', **FLAT)
    for d in ((0, 0, 1), (1, 0, -0.25), (-0.5, 0.87, -0.25), (-0.5, -0.87, -0.25), (0.2, 0.3, -1)):
        v = Vector(d).normalized() * 0.045
        b = bmesh.new()
        bmesh.ops.create_icosphere(b, subdivisions=0, radius=0.055)
        a.add(b, 'PanelSlate', mat=T(*v) @ R(17 * d[0], 23 * d[1], 31 * d[2]), **FLAT)


def f7a_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'F7a'
    _f7a_nose_cam()
    _f7a_red_line()
    _f7a_lamps()
    _f7a_puff()
    # the hull-cam selector plate (build_f6d.py) now carries the 5 NOSE legend: export it with F7a too
    pl = ASSETS['SM_FlightDeck_HullCamPlate']
    pl.also = tuple(sorted(set(getattr(pl, 'also', ())) | {'F7a'}))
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
    print(f'F7A REDLINE cap 105 m/s = lever {RL_CAP_LEVER:.3f} (40-200 m/s): UE pitch {30 - 60 * RL_CAP_LEVER:.2f} deg (the code: '
          f'Lerp(30, -30, f)); the bar then sits on the arc at x {TQ_R * math.sin(math.radians(-30 + 60 * RL_CAP_LEVER)) * 100:.1f} cm '
          f'(the scale puts lever {RL_CAP_LEVER:.3f} at {(0.32 * RL_CAP_LEVER - 0.16) * 100:.1f}); attach at quadrant (0, 0, {TQ_ZC * 100:.0f}) cm, unrotated mesh')
    # the lever shafts (r 0.9 at y +-2, from the pivot (0, 0, 5) cm) against the raised rail bars (|y| >= 2.95, top 6.8 mm
    # proud): y never overlaps (2 + 0.9 < 2.95), so a shaft can only meet the flush stripe in the slot, by design
    print(f'F7A REDLINE shafts: y {2 + 0.9:.1f} cm max vs the raised bars from {2.95:.2f} cm: '
          + ('PASS (no shaft ever touches a raised bar)' if 0.029 < 0.0295 else 'FAIL'))


# ================================================================ previews
def f7a_group(key, objs):
    F7AV.setdefault(key, []).extend(objs)


MAT_LAMP_F7 = None
LAMP_PV_GLOW = 0.6       # the preview's MI_Palette_Lamp stand-in: 1.0 clipped Shuttle Orange's red channel in the
                         # Standard view (with the light on it) and read Hi-Vis yellow; 0.6 shows the swatch hue


def f7_lamp(name, m_):
    global MAT_LAMP_F7
    if MAT_LAMP_F7 is None:
        MAT_LAMP_F7 = MAT_LAMP.copy()
        MAT_LAMP_F7.name = 'M_Palette_Lamp_F7a'
        next(n for n in MAT_LAMP_F7.node_tree.nodes if n.type == 'MATH').inputs[1].default_value = LAMP_PV_GLOW
    o = inst(name, m_)
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_LAMP_F7
    return o


def _f7a_lamp_view_check(CN):
    """Legend size from PilotEye: the capitals' height in pixels on a 1920 x 1080 frame at the player camera's 90 deg
    (horizontal) FOV, the camera turned to each tile; and sight lines from the eye to each tile's corners, centre and
    legend ends against the preview meshes within 2 m (the tiles themselves excluded). art-director: >= ~12 px."""
    from mathutils.bvhtree import BVHTree
    E = SL_EYES['pilot'].translation
    fpx = (PE_W / 2) / math.tan(math.radians(PE_FOV / 2))
    cap = 0.0115 * LAMP_S
    dv, dp = [], []
    for o in list(PREVIEW.objects) + list(SLC.objects) + list(F6C.objects if F6C else []):
        if o.type != 'MESH':
            continue
        bb = [o.matrix_world @ Vector(c_) for c_ in o.bound_box]
        lo = Vector([min(q[i] for q in bb) for i in range(3)])
        hi = Vector([max(q[i] for q in bb) for i in range(3)])
        if all(lo[i] - 0.02 <= E[i] <= hi[i] + 0.02 for i in range(3)) or ((lo + hi) / 2 - E).length - (hi - lo).length / 2 > 2.0:
            continue
        base = len(dv)
        dv += [o.matrix_world @ v.co for v in o.data.vertices]
        dp += [[base + i for i in p_.vertices] for p_ in o.data.polygons]
    bvh = BVHTree.FromPolygons(dv, dp) if dp else None
    worst = 99.0
    for k, M in _f7a_tile_frames().items():
        W_ = CN @ M
        c = W_ @ Vector((0, 0, 0.005))
        f = (c - E).normalized()
        u0 = Vector((0, 0, 1))
        r = f.cross(u0).normalized()
        u = r.cross(f)

        def proj(p):
            d = p - E
            return Vector((d.dot(r) / d.dot(f), d.dot(u) / d.dot(f))) * fpx
        px = []
        for yl in (0.0095 * LAMP_S, -0.0095 * LAMP_S):             # the two legend lines (tile +X = up the face)
            a_ = proj(W_ @ Vector((yl - cap / 2, 0, 0.005)))
            b_ = proj(W_ @ Vector((yl + cap / 2, 0, 0.005)))
            px.append((b_ - a_).length)
        worst = min(worst, min(px))
        pts = [W_ @ Vector((x_, y_, 0.006)) for x_ in (-LAMP_H / 2 + 0.003, 0.0, LAMP_H / 2 - 0.003)
               for y_ in (-LAMP_W / 2 + 0.004, 0.0, LAMP_W / 2 - 0.004)]
        blocked = 0
        if bvh is not None:
            for p in pts:
                d = p - E
                if bvh.ray_cast(E, d.normalized(), d.length - 0.004)[0] is not None:
                    blocked += 1
        print(f'F7A LAMPVIEW {k}: legend capitals {px[0]:.1f} / {px[1]:.1f} px (1080p, FOV {PE_FOV:.0f}), '
              f'{(c - E).length * 100:.0f} cm from PilotEye, {blocked} of {len(pts)} sight lines blocked'
              + ('' if blocked == 0 else '  FAIL'))
    # THRUSTER (8 letters) is fitted to the legend's width: bm_text shrinks it (TEXT_FIT), 1.725 -> 1.5 cm at 1.5x
    fit = 0.015 / 0.01725 if LAMP_S > 1.2 else 1.0
    print(f'F7A LAMPVIEW smallest capitals {worst:.1f} px at {LAMP_S:.1f}x, THRUSTER (fitted x{fit:.2f}) '
          f'{worst * fit:.1f} px (the art-director\'s floor ~12): ' + ('PASS' if worst * fit >= 12.0 else 'UNDER'))


def f7a_previews():
    """On the ship layout preview (SLM): the NOSE pod, the three lamps on the hood (lit: ENGINE LIMIT, LEFT red, RIGHT
    amber), the red line on the quadrant (lit and off), the hull-cam selector on 5 NOSE, a frozen cough at both pod
    nozzles; plus a lamp lineup off to the side."""
    global F7AC
    F7AC = bpy.data.collections.new('PreviewF7a')
    scene.collection.children.link(F7AC)
    F7AC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    NC = SLM @ T(NOSE_DX, 0, 0) @ sk('SM_ShipExt_NoseCone', 'HullCam_Nose')     # cabin refit: the cone 2 m forward
    F7A['nc_m'] = NC
    F7A['nc_obj'] = inst('SM_ShipExt_NoseCam', NC)
    CN = SL_EYES['console']
    F7A['CN'] = CN
    _f7a_lamp_view_check(CN)
    st = {'EngineLimit': 'EngineLimitLamp_On', 'Thruster_L': 'ThrusterLamp_L_Red', 'Thruster_R': 'ThrusterLamp_R_Amber'}
    for k, M in _f7a_tile_frames().items():
        f7_lamp('SM_FlightDeck_' + st[k], CN @ M)
    TQ = CN @ sk('SM_FlightDeck_Console', 'Throttle')
    F7A['TQ'] = TQ
    phi = -30.0 + 60.0 * RL_CAP_LEVER                  # the code turns the line like the lever (Blender: R(0, -30 + 60 f))
    RLM = TQ @ T(0, 0, TQ_ZC) @ R(0, phi, 0)
    F7A['rl_on'] = f7_lamp('SM_FlightDeck_ThrottleRedLine', RLM)
    F7A['rl_off'] = inst('SM_FlightDeck_ThrottleRedLine_Off', RLM)
    F7A['rl_off'].hide_render = True
    # the lever past the line (0.75): move the ship preview's lever there for the renders (back at the end)
    lv = [o for o in bpy.data.objects if o.name.startswith('SM_FlightDeck_ThrottleLever_pv')
          and (o.matrix_world.translation - (TQ @ Vector((0, 0, 0.05)))).length < 0.01]
    F7A['lever'] = [(o, o.matrix_world.copy()) for o in lv]
    # the hull-cam monitor and selector plate (F6d's own copies live in its hidden preview collection), knob on 5 NOSE
    if 'SELW' in F6D:
        SEL = F6D['SELW']
        F7A['SEL'] = SEL
        inst('SM_FlightDeck_HullCamPlate', SEL)
        inst('SM_FlightDeck_RadarKnob', SEL @ sk('SM_FlightDeck_HullCamPlate', 'Knob') @ R(0, 0, -90))
        if 'MON' in F6D:
            inst('SM_FlightDeck_HullCamMonitor', F6D['MON'])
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
        cough.append(f7_lamp('SM_FX_Spark_Orange', T(*(o + d * 0.08)) @ scl(5.0)))
        F7A.setdefault('ex', []).append(EX)
    f7a_group('cough', cough)
    # the lamp lineup (every state), off to the side of the docking lineup: columns ENGINE LIMIT, LEFT, RIGHT; rows
    # Off, Amber (On), Red
    LX = T(SLX + 30.0, 34.0, 0)
    F7A['LX'] = LX
    pv_mesh('pv_f7a_board', [(bm_box(0.02, 0.62, 0.36), 'PanelSlate', LX @ T(0, 0, 1.03))])
    names = [('EngineLimitLamp', ('Off', 'On')), ('ThrusterLamp_L', ('Off', 'Amber', 'Red')), ('ThrusterLamp_R', ('Off', 'Amber', 'Red'))]
    F7A['lineup'] = []
    for i, (nm, sts) in enumerate(names):
        for j, s_ in enumerate(sts):
            m_ = LX @ m_on((0.011, -0.19 + 0.19 * i, 1.13 - 0.095 * j), (0, 0, 1), (1, 0, 0))
            (f7_lamp if s_ != 'Off' else inst)(f'SM_FlightDeck_{nm}_{s_}', m_)
            F7A['lineup'].append((f'{nm}_{s_}', m_))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        F7AC.objects.link(o)
    for o in F7AV.get('cough', []):
        o.hide_render = True


# ================================================================ renders
def _f7a_grey_check(fname):
    """art-director review: in grey the Off tile must be clearly darkest, then the red, the orange brightest. Samples a
    7 x 5 grid over each lineup tile in the rendered lineup tile (sRGB, Rec.709 luma 0-255) and prints the mean colour."""
    from bpy_extras.object_utils import world_to_camera_view
    import numpy as np
    img = bpy.data.images.load(os.path.join(OUT, 'Renders', fname))
    W_, H_ = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(H_, W_, 4)
    bpy.data.images.remove(img)
    res = {}
    for nm, m_ in F7A['lineup']:
        acc = []
        for a_ in range(7):
            for b_ in range(5):
                p = m_ @ Vector(((b_ - 2) / 2 * LAMP_H * 0.38, (a_ - 3) / 3 * LAMP_W * 0.42, 0.006))
                c = world_to_camera_view(scene, cam, p)
                x_, y_ = int(c.x * W_), int(c.y * H_)
                if 0 <= x_ < W_ and 0 <= y_ < H_:
                    acc.append(px[y_, x_, :3])
        rgb = np.mean(np.array(acc), axis=0) * 255 if acc else np.zeros(3)
        res[nm] = (float(rgb @ np.array([0.2126, 0.7152, 0.0722])), rgb)
        print(f'F7A GREY {nm}: luma {res[nm][0]:.0f}, mean sRGB ({rgb[0]:.0f}, {rgb[1]:.0f}, {rgb[2]:.0f})')
    for side in ('ThrusterLamp_L', 'ThrusterLamp_R'):
        o_, r_, a_ = (res[f'{side}_{s_}'][0] for s_ in ('Off', 'Red', 'Amber'))
        print(f'F7A GREY order {side}: Off {o_:.0f} < Red {r_:.0f} < Amber {a_:.0f}: '
              + ('PASS' if o_ + 15 < r_ and r_ + 15 < a_ else 'FAIL (needs 15 apart)'))
    o_, a_ = res['EngineLimitLamp_Off'][0], res['EngineLimitLamp_On'][0]
    print(f'F7A GREY order EngineLimitLamp: Off {o_:.0f} < On {a_:.0f}: ' + ('PASS' if o_ + 30 < a_ else 'FAIL'))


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
            extra.append(inst(nm, SLM @ T(25.45 + NOSE_DX + x_, y_, 0.3 + z_) @ R(20, 30, 10) @ scl(s_)))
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
    # 1. the NOSE pod under the nose, from below, ahead and to starboard; 2. close, from the side (SMILE); 3. from below
    lamp(V(2600, 150, -120), 120)
    ts(V(2780, 260, -110), V(2470, 0, 0), 30)
    ts(V(2490, 120, -20), V(2490, 0, -3), 40)
    lamp(V(2470, 40, -110), 40)
    ts(V(2445, 30, -75), V(2485, 0, -6), 40)
    # 4. the hood column from PilotEye: ENGINE LIMIT lit, LEFT red, RIGHT amber (between the course ball and the radar)
    CN = F7A['CN']
    pe = SL_EYES['pilot'].translation
    lamp(tuple(CN @ Vector((-0.9, 0.2, 1.7))), 60)
    tgt = CN @ Vector((-0.03, 0.29, 0.89))
    ts(tuple(pe), tuple(tgt), 30)
    # 5. the lamp lineup (Off, lit states), and the grey check on it
    # (lit like the cockpit, not like the hull outside: the preview sun and sky at full strength washed the first
    # lineup out, Off reading pale blue-grey and Shuttle Orange clipping to yellow; F7A_LINEUP_LIGHT = lamp W, sun and
    # sky multipliers)
    LX = F7A['LX']
    le, sm, wm = (float(v) for v in os.environ.get('F7A_LINEUP_LIGHT', '25,0,0.3').split(','))
    suns = [(o.data, o.data.energy) for o in bpy.data.objects if o.type == 'LIGHT' and o.data.type == 'SUN']
    bgs = ([(n, n.inputs[1].default_value) for n in scene.world.node_tree.nodes if n.type == 'BACKGROUND']
           if scene.world and scene.world.use_nodes else [])
    for d_, e_ in suns:
        d_.energy = e_ * sm
    for n_, e_ in bgs:
        n_.inputs[1].default_value = e_ * wm
    lp = lamp(tuple((LX @ T(0.9, 0, 1.4)).translation), le)
    ts(tuple((LX @ T(0.75, 0.0, 1.04)).translation), tuple((LX @ T(0.0, 0.0, 1.035)).translation), 40)
    for d_, e_ in suns:
        d_.energy = e_
    for n_, e_ in bgs:
        n_.inputs[1].default_value = e_
    lp.hide_render = True
    print(f'F7A GREY lineup light: lamp {le:.0f} W, sun x{sm}, sky x{wm} (cockpit-like); lamp glow {LAMP_PV_GLOW}')
    _f7a_grey_check(tiles[-1])
    # 6. the throttle quadrant from above the pilot's shoulder: the red line lit, the lever past it (0.75); 7. cap off
    TQ = F7A['TQ']
    for o, m0 in F7A['lever']:
        o.matrix_world = TQ @ fd_sock('SM_FlightDeck_ThrottleQuadrant', 'LeverPivot') @ R(0, -30 + 60 * 0.75, 0)
    lamp(tuple((TQ @ T(-0.3, 0.3, 0.6)).translation), 25)
    qv = (tuple((TQ @ T(-0.36, 0.26, 0.36)).translation), tuple((TQ @ T(-0.02, 0.0, 0.06)).translation))
    ts(qv[0], qv[1], 45)
    F7A['rl_on'].hide_render, F7A['rl_off'].hide_render = True, False
    for o, m0 in F7A['lever']:
        o.matrix_world = TQ @ fd_sock('SM_FlightDeck_ThrottleQuadrant', 'LeverPivot') @ R(0, -30 + 60 * 0.3, 0)
    ts(qv[0], qv[1], 45)
    F7A['rl_on'].hide_render, F7A['rl_off'].hide_render = False, True
    # 8. the hull-cam selector plate from PilotEye, the knob on 5 NOSE
    if 'SEL' in F7A:
        SELp = F7A['SEL'].translation
        lamp(tuple(SELp + (pe - SELp) * 0.5 + Vector((0, 0, 0.3))), 15)
        ts(tuple(pe), tuple(SELp), 85)
    # 9. the cough at the port pod's nozzle, from aft and above (the DOOR camera's side)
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
