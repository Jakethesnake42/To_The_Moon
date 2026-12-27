# ================================================================ EARTH LAUNCH E2: Gibby Field art
# Brief: Docs/Art/EarthLaunch_DomeTerminal_Brief.md (Part A); spec: Docs/EarthLaunch_Plan.md ("Gibby Field", stage E2);
# style: Docs/ArtStyle.md "Earth launch and the dome terminal". exec'd by build_first_playable.py after
# build_stage14d.py, so every kit helper (Asset, merge, bm_*, text, M, T, R, inst, pv_mesh, shot, contact_sheet,
# place_exterior, YZ_TO_XYZ, FACE, beam...) is in scope.
# Rebuild: blender -b --factory-startup --python build_first_playable.py -- <out> --only EarthField
#   (EARTHFIELD_NORENDER=1 skips 50_EarthField_Assets.png and 50_EarthField_Layout.png).
# Kit rules: Blender metres, +Z up, one MI_Palette slot (cells 28 Tarmac, 29 Fir, 30 Canopy are new), sockets on the
# meshes, +X out of a socket's face. UE = (x, -y, z) * 100.
import random

E2 = {}
E2_C = None
FX0 = -20000.0                      # the field preview origin (Blender X, m): far from every other studio
GD_H = 2.2                          # gate deck top above the apron = the hold floor's height over the apron. E1 sets
                                    # the apron's Z under the ship; keep this in step (the ship's belly is 0.20 below
                                    # the hold floor, the pods 0.30, so the landing gear is about 1.9 m tall)
GD_L, GD_W = 14.0, 18.0             # gate deck: X -14..0 (0 = the ship side), Y -9..9
E2_BUDGET = {'SM_Field_GateDeck': 3000, 'SM_Field_Terminal': 4000, 'SM_Field_Pylon': 800, 'SM_Field_Tower': 1500,
             'SM_Field_FuelTruck': 1200, 'SM_Tree_Fir': 60, 'SM_Tree_Lollipop': 60,
             'SM_Field_Hill_01': 200, 'SM_Field_Hill_02': 200, 'SM_Field_Hill_03': 200, 'SM_Field_Hill_04': 200,
             'SM_Field_Runway': 1200, 'SM_Field_Taxiway': 200, 'SM_Field_Taxiway_Corner': 200,
             'SM_Field_Apron': 300, 'SM_Field_TaxiLine': 60, 'SM_Field_StopBar': 400, 'SM_Field_StopBar_Clear': 400,
             'SM_Field_StopBar_SignLamps': 60, 'SM_Field_EdgePost': 40, 'SM_Field_EdgePost_Down': 40,
             'SM_ShipExt_GearNose': 350, 'SM_ShipExt_GearMain': 400, 'SM_ShipExt_GearWheel': 120,
             'SM_ShipExt_GearWheel_Whitewall': 170, 'SM_Field_CanopyCan': 48}
FLAT = 1                            # smooth_angle: every facet flat-shaded (trees, hills)


def _e2(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    a.section = 'EarthField'
    return a


def _ue2(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def _flat(a, polys, sw, z):
    """Single-sided +Z quads at height z (markings, seams, deck lines)."""
    if polys:
        a.add(bm_flat_polys(polys, z), sw, mat=Matrix.Identity(4), smooth_angle=FLAT)


def _band(r, n, z0, z1, rot=0.0):
    """The side wall of an n-gon prism from z0 to z1, no caps."""
    bm = bmesh.new()
    P = ngon(r, n, rot=rot)
    lo = [bm.verts.new((x, y, z0)) for x, y in P]
    hi = [bm.verts.new((x, y, z1)) for x, y in P]
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    bm.normal_update()
    for f in bm.faces:
        c = f.calc_center_median()
        if f.normal.dot(Vector((c.x, c.y, 0))) < 0:
            f.normal_flip()
    return bm


def _tube(a, p0, p1, r, sw, n=6):
    """A capped n-sided rod from p0 to p1 (rails, struts)."""
    m, L = along(p0, p1)
    a.add(bm_cyl(r, L, n), sw, mat=m)


# ---------------------------------------------------------------- 1. the gate deck (Gate 3) and its canopy
CN_Z0, CN_Z1, CN_X0, CN_X1 = 4.6, 5.4, -14.6, -0.6     # canopy underside: Z 4.6 at the back rising to 5.4 at the ship edge


def _cn_under(x):
    return CN_Z0 + (CN_Z1 - CN_Z0) * (x - CN_X0) / (CN_X1 - CN_X0)


def _canopy_can():
    """Review 8 L1: the canopy downlight, a Googie saucer can in the soffit. A Chrome Trim rim, a frustum from r 22 at the
    soffit to r 18 at 4 cm down (16 segments, open at the top: it sits against the soffit), and a flat Starlight_Glow
    lens r 18 on slot 1 (M_SignFace = MI_Palette_Sign in Unreal: a neutral lit face, not a signal colour)."""
    a = _e2('SM_Field_CanopyCan', 'Earth launch, Gate 3 canopy downlight (EarthLaunch_DomeTerminal_Brief Review 8 L1): a '
            'Googie saucer can, Chrome Trim rim r 22 at the top tapering to r 18 at 4 cm down, 16 segments, open at the top '
            '(it sits flush on the canopy soffit), and a flat Starlight_Glow lens r 18 on slot 1 (MI_Palette_Sign). Pivot = '
            'the centre of the top (mounting) face, +Z up into the soffit. Socket Light: the lens centre, 5 mm below it, '
            '+X straight down (a Spot Light attached there points down). The soffit rises 3.3 deg toward the ship: pitch '
            'the can to match or leave it level (a 3 deg tilt does not show). No collision.', nocol=True)
    a.mats = [MAT, MAT_SIGNFACE]
    a.also = ('GateSign',)
    n, r0, r1, d = 16, 0.22, 0.18, 0.04
    bm = bmesh.new()
    top = [bm.verts.new((r0 * math.cos(2 * math.pi * k / n), r0 * math.sin(2 * math.pi * k / n), 0.0)) for k in range(n)]
    bot = [bm.verts.new((r1 * math.cos(2 * math.pi * k / n), r1 * math.sin(2 * math.pi * k / n), -d)) for k in range(n)]
    for k in range(n):                               # (b_k, b_k+1, t_k+1, t_k): normals out and down
        bm.faces.new([bot[k], bot[(k + 1) % n], top[(k + 1) % n], top[k]])
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    a.add(bm, 'ChromeTrim', mat=Matrix.Identity(4), smooth_angle=30)
    lens = bm_disc(r1 - 0.001, n)                    # facing +Z; turned to face down, 0.5 mm inside the rim's bottom
    a.add(lens, 'Starlight_Glow', mat=T(0, 0, -d + 0.0005) @ R(180, 0, 0), mat_index=1)
    a.socket('Light', mat=T(0, 0, -d - 0.005) @ R(0, 90, 0))


def _deck():
    a = _e2('SM_Field_GateDeck', 'Earth launch E2 (EarthLaunch_DomeTerminal_Brief Part A): Gate 3 at Gibby Field, a raised '
            f'boarding deck {GD_L:.0f} x {GD_W:.0f} m whose top is the hold floor\'s height ({GD_H} m over the apron), so '
            'crates roll straight in through the rear door. Station Panel top with Panel Slate joints on a 2 m grid, a '
            'Panel Slate body, two Ink fenders at the door, chrome rails (1.1 m) round '
            'the sides with a 6.4 m opening at the door, a 3.2 m gap at the terminal and the stairs; stairs down to the '
            'apron on the +Y side (12 risers); a Cabin Teal canopy on four chrome posts rising toward the ship (4.6 to '
            '5.4 m over the deck) with a Shuttle Orange fascia reading GATE 3 toward the apron. Pivot = the deck top at '
            'the middle of the ship-side edge: place it 2 cm behind the rear door threshold, +X toward the ship\'s nose. '
            'Sockets for today\'s gate kit (+X = the way each faces). UCX: the slab, rails, posts, the stairs as a ramp, '
            'the canopy.')
    # slab: Station Panel top skin, Panel Slate body
    a.add(bm_box(GD_L, GD_W, 0.2), 'StationPanel', (-GD_L / 2, 0, -0.1))
    a.add(bm_box(GD_L - 0.04, GD_W - 0.04, GD_H - 0.2), 'PanelSlate', (-GD_L / 2, 0, -0.2 - (GD_H - 0.2) / 2))
    lines = [rect(-GD_L + 0.05, y - 0.03, -0.05, y + 0.03) for y in (-7, -5, -3, 3, 5, 7)]       # joints (not under the door lane)
    lines += [rect(x - 0.03, -GD_W / 2 + 0.05, x + 0.03, GD_W / 2 - 0.05) for x in (-2, -4, -6, -8, -10, -12)]
    _flat(a, lines, 'PanelSlate', 0.002)
    # (Review 1 N2: no hazard strip at the door: the rear door is not a ramp, nothing moving lands here)
    for sy in (-1, 1):                                                  # rubber fenders on the ship face (10 cm proud)
        a.add(bm_box(0.1, 0.5, 0.6), 'Ink', (0.05, sy * 2.6, -0.45))
    # rails: top r 4, mid r 2.5, posts r 3.5 at most 2.2 apart; runs (x0, y0) -> (x1, y1)
    S = GD_W / 2 - 0.1
    runs = [((-GD_L + 0.1, -S), (-0.3, -S)),                            # the -Y side
            ((-GD_L + 0.1, S), (-12.6, S)), ((-10.4, S), (-0.3, S)),    # the +Y side, the stairs between
            ((-0.3, -S), (-0.3, -3.2)), ((-0.3, 3.2), (-0.3, S)),       # the ship edge: the door lane open
            ((-GD_L + 0.1, -S), (-GD_L + 0.1, -1.6)), ((-GD_L + 0.1, 1.6), (-GD_L + 0.1, S))]   # the terminal side
    for (x0, y0), (x1, y1) in runs:
        p0, p1 = Vector((x0, y0, 0)), Vector((x1, y1, 0))
        for z, r in ((1.1, 0.04), (0.55, 0.025)):
            _tube(a, p0 + Vector((0, 0, z)), p1 + Vector((0, 0, z)), r, 'ChromeTrim')
        L = (p1 - p0).length
        k = max(1, math.ceil(L / 2.2))
        for i in range(k + 1):
            p = p0.lerp(p1, i / k)
            a.add(bm_cyl(0.035, 1.1, 6), 'ChromeTrim', (p.x, p.y, 0.55))
        a.col((abs(x1 - x0) + 0.1, abs(y1 - y0) + 0.1, 1.15), ((x0 + x1) / 2, (y0 + y1) / 2, 0.575))
    # stairs down to the apron: +Y side, X -12.5..-10.5, 12 risers of GD_H / 12, 0.3 treads
    rise, run_ = GD_H / 12, 0.3
    pts = [(S, -GD_H)]
    for k in range(1, 12):
        pts += [(S + (k - 1) * run_, -k * rise), (S + k * run_, -k * rise)]
    pts += [(S + 11 * run_, -GD_H)]
    a.add(bm_extrude(pts, -12.5, -10.5), 'StationPanel', mat=YZ_TO_XYZ, smooth_angle=FLAT)
    yb = S + 12 * run_
    for x in (-12.55, -10.45):                                          # stair rails and newel posts
        _tube(a, (x, S, 1.0), (x, yb, 1.0 - GD_H), 0.04, 'ChromeTrim')
        a.add(bm_cyl(0.035, 1.0, 6), 'ChromeTrim', (x, yb, 0.5 - GD_H))
    a.col_hull([(x, y, z) for x in (-12.5, -10.5) for y, z in ((S, 0.0), (S, -GD_H), (yb, -GD_H))])
    # the canopy: a teal slab rising toward the ship, a Shuttle Orange fascia with GATE 3 facing the apron
    tilt = -math.degrees(math.atan((CN_Z1 - CN_Z0) / (CN_X1 - CN_X0)))
    cx, cz = (CN_X0 + CN_X1) / 2, (CN_Z0 + CN_Z1) / 2 + 0.175
    CF = T(cx, 0, cz) @ R(0, tilt, 0)
    a.add(bm_box(CN_X1 - CN_X0, GD_W + 1.2, 0.35), 'CabinTeal', mat=CF)
    a.col((CN_X1 - CN_X0, GD_W + 1.2, 0.4), mat=CF)
    a.add(bm_box(0.25, GD_W + 1.6, 0.7), 'ShuttleOrange', (CN_X1 + 0.12, 0, CN_Z1 + 0.15))
    text(a, 'GATE 3', 0.42, 'Ink', T(CN_X1 + 0.25, 0, CN_Z1 + 0.15) @ FACE['+X'], 0, 0, 0.002, bold=0.01)
    for x in (-1.4, -13.2):                                             # posts
        for sy in (-1, 1):
            h = _cn_under(x)
            a.add(bm_cyl(0.2, h, 8), 'ChromeTrim', (x, sy * 8.4, h / 2))
            a.add(bm_cyl(0.32, 0.12, 8), 'PanelSlate', (x, sy * 8.4, 0.06))
            a.col((0.4, 0.4, h), (x, sy * 8.4, h / 2))
    a.col((GD_L, GD_W, GD_H), (-GD_L / 2, 0, -GD_H / 2))
    # sockets for today's gate kit (+X = the way each faces; +Z up)
    a.socket('Board', (-12.6, -5.5, 0), (0, 0, 0))          # departure board, face toward the ship (SM_Gate_DepartureBoard faces -Y: add yaw +90)
    a.socket('Queue', (-2.5, 3.6, 0), (0, 0, 0))            # head of the passenger queue; the queue runs back along -X
    a.socket('BagDrop', (-6.5, 6.6, 0), (0, 0, 0))          # the BAG DROP mat's centre
    for i, (x, y) in enumerate(((-3.5, -4.0), (-3.5, -7.0), (-7.0, -4.0), (-7.0, -7.0))):
        a.socket(f'Pallet_{i + 1}', (x, y, 0), (0, 0, 0))   # the client's pallets / crates
    a.socket('Poster', (-9.0, 7.6, 0), (0, 0, 0))           # Gibby poster (dawdle point)
    a.socket('StairsTop', (-11.5, S, 0), (0, 0, 90))         # +X down the stairs
    a.socket('StairsFoot', (-11.5, yb + 0.6, -GD_H), (0, 0, 90))
    a.socket('ApronLost', (-6.0, S + 6.0, -GD_H), (0, 0, 0))   # where a crate off the deck lands: "lost on the apron"
    return a


# ---------------------------------------------------------------- 2. the terminal and its pylon
TM_L, TM_D, TM_H = 70.0, 18.0, 7.0
RF_A = 7.5                                                  # roof slab tilt (deg): low in the middle, up at the ends


def _terminal():
    a = _e2('SM_Field_Terminal', 'Earth launch E2: the Gibby Field terminal, a long low Googie box 70 x 18 x 7 m, Hull Cream '
            'walls, a dark glass front (Deep Space Glass, opaque; not enterable) with chrome mullions every 6 m, GIBBY '
            'FIELD in Ink over the glass, a boomerang roof (two Shuttle Orange slabs meeting low in the middle, 7.5 deg up '
            'to the ends, 4 m eaves front and back) with dark glass clerestory gables and a Cabin Teal fascia along the '
            'front edge. Pivot = the ground at the middle of the front (glass) wall, +X out of the front. Sockets GateDeck '
            '(the gate deck\'s back edge meets the front here; the deck pivot is 14 m out along +X and 2.2 up), Pylon. '
            'UCX: the body and both roof slabs.')
    a.add(bm_box(TM_D, TM_L, TM_H), 'HullCream', (-TM_D / 2, 0, TM_H / 2))
    a.add(bm_box(0.3, TM_L + 0.2, 0.5), 'PanelSlate', (0.15, 0, 0.25))                     # kick band
    a.add(bm_box(0.06, TM_L - 4, 5.4), 'DeepSpaceGlass', (0.03, 0, 3.3))                 # the glass front
    for i in range(12):
        y = -(TM_L - 4) / 2 + i * 6.0
        a.add(bm_box(0.3, 0.3, 5.6), 'ChromeTrim', (0.12, y, 3.3))
    a.add(bm_box(0.3, 0.3, 5.6), 'ChromeTrim', (0.12, (TM_L - 4) / 2, 3.3))
    for z in (0.6, 6.0):
        a.add(bm_box(0.3, TM_L - 3.7, 0.25), 'ChromeTrim', (0.12, 0, z))
    text(a, 'GIBBY FIELD', 0.5, 'Ink', T(0.002, -16.0, 6.5) @ FACE['+X'], 0, 0, 0.002, bold=0.01)
    # boomerang roof
    half = TM_L / 2 + 2.0
    for sy in (-1, 1):
        th = math.radians(RF_A)
        F = T(-TM_D / 2, sy * half / 2 * math.cos(th), TM_H + 0.35 + half / 2 * math.sin(th)) @ R(sy * RF_A, 0, 0)
        a.add(bm_box(TM_D + 8, half, 0.7), 'ShuttleOrange', mat=F)
        a.col((TM_D + 8, half, 0.7), mat=F)
        a.add(bm_box(0.3, half, 0.9), 'CabinTeal', mat=F @ T((TM_D + 8) / 2 + 0.15, 0, -0.1))    # the front fascia
        for x, sgn in ((0.01, 1), (-TM_D - 0.01, -1)):                   # dark glass clerestory gables
            y1 = sy * TM_L / 2
            z1 = TM_H + abs(y1) * math.tan(th)
            tri = [Vector((x, 0, TM_H)), Vector((x, y1, TM_H)), Vector((x, y1, z1))]
            b = bm_tris([tri])
            orient(b, lambda c, s_=sgn: Vector((s_, 0, 0)))
            a.add(b, 'DeepSpaceGlass', mat=Matrix.Identity(4), smooth_angle=FLAT)
    a.col((TM_D, TM_L, TM_H), (-TM_D / 2, 0, TM_H / 2))
    a.socket('GateDeck', (0, 20.0, 0), (0, 0, 0))
    a.socket('Pylon', (3.0, -TM_L / 2 - 2.0, 0), (0, 0, 0))
    return a


def _pylon():
    a = _e2('SM_Field_Pylon', 'Earth launch E2: the Googie sign pylon by the terminal, a tapered chrome mast 22 m tall leaning '
            '10 deg (toward -Y), a Cabin Teal sign box 12 x 3.4 x 1.7 m round the mast with Hull Cream panels and GOPHER / SPACELINES in Ink on '
            'both faces (+-X), a Starlight starburst on top (Starlight_Glow cells: slot 0 gets MI_Palette_Sign). Pivot = '
            'the plinth\'s base centre. Place at the terminal\'s Pylon socket. UCX: plinth, mast, sign.')
    L = R(10, 0, 0)
    a.add(bm_box(2.6, 2.6, 0.4), 'PanelSlate', (0, 0, 0.2))
    a.add(bm_cyl(1.0, 22.0, 4, r2=0.6), 'ChromeTrim', mat=L @ T(0, 0, 11.0) @ R(0, 0, 45))
    a.col((1.6, 1.6, 22.0), mat=L @ T(0, 0, 11.0))
    a.col((2.6, 2.6, 0.4), (0, 0, 0.2))
    sc = L @ Vector((0, 0, 14.5))
    SG = T(*sc)
    a.add(bm_box(1.7, 12.0, 3.4), 'CabinTeal', mat=SG)                  # deep enough to swallow the mast (0.77 at the sign)
    a.col((1.7, 12.0, 3.4), mat=SG)
    for sx, fk in ((1, '+X'), (-1, '-X')):
        a.add(bm_box(0.04, 11.2, 2.8), 'HullCream', mat=SG @ T(sx * 0.86, 0, 0))
        Fr = SG @ T(sx * 0.88, 0, 0) @ FACE[fk]
        text(a, 'GOPHER', 0.95, 'Ink', Fr, 0, 0.62, 0.012, res=2, bold=0.02)
        text(a, 'SPACELINES', 0.95, 'Ink', Fr, 0, -0.62, 0.012, res=2, bold=0.02)
    top = L @ T(0, 0, 22.6)
    a.add(bm_sphere(0.55, 8, 4), 'Starlight_Glow', mat=top)
    for i in range(8):                                                  # spikes in the sign's plane (seen from the apron)
        ln = 3.2 if i % 2 == 0 else 2.0
        a.add(bm_cyl(0.28, ln, 4, r2=0.02), 'Starlight_Glow', mat=top @ R(45 * i, 0, 0) @ T(0, 0, 0.4 + ln / 2))
    for sx in (-1, 1):
        a.add(bm_cyl(0.22, 1.4, 4, r2=0.02), 'Starlight_Glow', mat=top @ R(0, 90 * sx, 0) @ T(0, 0, 1.0))
    return a


# ---------------------------------------------------------------- 3. the control tower (Gibby Ground)
def _tower():
    a = _e2('SM_Field_Tower', 'Earth launch E2: the Gibby Field control tower (the voice of Gibby Ground): a Hull Cream 10-sided '
            'shaft 26 m on a slate plinth with an Ink door and a Shuttle Orange band, a Googie saucer (cream underside), a '
            'cab of dark glass leaning out with 8 chrome mullions, a Shuttle Orange cap, a chrome antenna with a red '
            'obstruction lamp (HazardRed_Glow). Pivot = the base centre. UCX: the shaft, the cab.')
    a.add(bm_cyl(4.0, 0.6, 10), 'PanelSlate', (0, 0, 0.3))
    a.add(bm_cyl(3.0, 25.4, 10, r2=2.2), 'HullCream', mat=T(0, 0, 0.6 + 12.7) @ R(0, 0, 18))
    a.add(bm_cyl(2.42, 1.2, 10, r2=2.38), 'ShuttleOrange', mat=T(0, 0, 22.0) @ R(0, 0, 18))
    a.add(bm_box(0.12, 1.4, 2.4), 'Ink', (2.88, 0, 1.8))
    a.add(bm_cyl(5.0, 2.2, 16, r2=9.0), 'HullCream', (0, 0, 27.1))
    a.add(bm_cyl(6.5, 3.0, 16, r2=7.5), 'DeepSpaceGlass', (0, 0, 29.7))
    for i in range(8):
        c, s = math.cos(math.radians(22.5 + 45 * i)), math.sin(math.radians(22.5 + 45 * i))
        beam(a, (6.6 * c, 6.6 * s, 28.2), (7.6 * c, 7.6 * s, 31.2), 0.25, 0.25, 'ChromeTrim')
    a.add(bm_cyl(8.6, 0.8, 16, r2=6.5), 'ShuttleOrange', (0, 0, 31.6))
    a.add(bm_cyl(1.6, 0.8, 8), 'PanelSlate', (0, 0, 32.4))
    a.add(bm_cyl(0.15, 8.0, 6), 'ChromeTrim', (0, 0, 36.8))
    a.add(bm_sphere(0.45, 8, 4), 'HazardRed_Glow', (0, 0, 40.9))
    a.col_hull([(r * math.cos(t), r * math.sin(t), z) for z, r in ((0.0, 3.0), (26.0, 2.2))
                for t in [2 * math.pi * k / 10 for k in range(10)]])
    a.col_hull([(r * math.cos(t), r * math.sin(t), z) for z, r in ((26.0, 5.0), (28.2, 9.0), (31.2, 7.5), (32.0, 6.5))
                for t in [2 * math.pi * k / 12 for k in range(12)]])
    return a


# ---------------------------------------------------------------- 4. the fuel truck
def _truck():
    a = _e2('SM_Field_FuelTruck', 'Earth launch E2: the Gibby Fuel truck, 9.2 x 2.5 x 3.5 m, that stands where the dock pump '
            'stands today. Shuttle Orange cab with dark glass and chrome grille, a Hull Cream 12-sided tank with an orange '
            'band and GIBBY FUEL (Ink) both sides, a Panel Slate chassis, six Ink tyres with chrome hubs, and at the back an '
            'orange pump cabinet: a chrome hose reel (Ink hose), a Hi-Vis holster, a Hull Cream readout panel and a lamp '
            'housing, a chrome trim bar along the top. Pivot = the ground under the middle, +X = the cab. Sockets PumpRoot (the ground under the rear face, '
            '+X out of it) and HoseReel, Holster, PressureLamp, TankReadout, PumpReadout at the heights AFuelPumpStation '
            'uses today (90, 110, 150, 165, 150 cm): move the station\'s components onto them. UCX: three boxes.')
    a.add(bm_box(8.6, 1.4, 0.35), 'PanelSlate', (0, 0, 0.95))
    a.add(bm_box(2.3, 2.5, 2.2, 0.15, 1), 'ShuttleOrange', (3.35, 0, 2.2))
    a.add(bm_box(0.05, 2.1, 0.85), 'DeepSpaceGlass', (4.51, 0, 2.7))
    for sy in (-1, 1):
        a.add(bm_box(1.1, 0.05, 0.75), 'DeepSpaceGlass', (3.55, sy * 1.26, 2.7))
    a.add(bm_box(0.05, 1.4, 0.55), 'ChromeTrim', (4.51, 0, 1.6))
    for sy in (-1, 1):
        a.add(bm_cyl(0.17, 0.06, 8), 'Starlight', mat=T(4.52, sy * 0.95, 1.6) @ R(0, 90, 0))
    a.add(bm_box(0.25, 2.6, 0.3), 'Ink', (4.62, 0, 1.0))
    TK = T(-0.65, 0, 2.3) @ R(0, 90, 0) @ R(0, 0, 15)
    a.add(bm_cyl(1.2, 5.0, 12), 'HullCream', mat=TK)
    a.add(bm_cyl(1.225, 0.5, 12), 'ShuttleOrange', mat=T(0.9, 0, 2.3) @ R(0, 90, 0) @ R(0, 0, 15))
    rf = 1.2 * math.cos(math.radians(15))
    for fk, sy in (('-Y', -1), ('+Y', 1)):
        text(a, 'GIBBY FUEL', 0.36, 'Ink', T(-1.0, sy * (rf + 0.004), 2.3) @ FACE[fk], 0, 0, 0.0, res=1, bold=0.01)
    for x in (3.3, -1.8, -3.0):                                         # tyres and hubs
        for sy in (-1, 1):
            a.add(bm_cyl(0.5, 0.36, 12), 'Ink', mat=T(x, sy * 1.07, 0.5) @ R(90, 0, 0))
            a.add(bm_cyl(0.22, 0.04, 8), 'ChromeTrim', mat=T(x, sy * 1.27, 0.5) @ R(90, 0, 0))
    # the pump cabinet: rear face at X -4.6, facing -X
    a.add(bm_box(1.0, 2.4, 1.9), 'ShuttleOrange', (-4.1, 0, 1.65))
    RF = -4.6
    a.add(bm_cyl(0.38, 0.06, 12), 'ChromeTrim', mat=T(RF - 0.03, -0.45, 1.05) @ R(0, 90, 0))     # reel: front flange
    a.add(bm_cyl(0.27, 0.16, 12), 'Ink', mat=T(RF - 0.08, -0.45, 1.05) @ R(0, 90, 0))           # wound hose
    a.add(bm_cyl(0.38, 0.03, 12), 'ChromeTrim', mat=T(RF - 0.17, -0.45, 1.05) @ R(0, 90, 0))
    a.add(bm_box(0.18, 0.2, 0.16), 'HiVisYellow', (RF - 0.09, 0.6, 1.10))                       # holster
    a.add(bm_box(0.06, 0.8, 0.45), 'HullCream', (RF - 0.03, 0.05, 1.62))                        # readout panel
    a.add(bm_cyl(0.07, 0.12, 8), 'PanelSlate', mat=T(RF - 0.06, 0.62, 1.50) @ R(0, 90, 0))      # lamp housing
    a.add(bm_box(0.04, 0.9, 0.12), 'ChromeTrim', (RF - 0.02, 0, 2.45))                         # chrome trim bar (Review 1 M2: was a lit bar that read Hi-Vis)
    PR = T(RF, 0, 0) @ R(0, 0, 180)
    a.socket('PumpRoot', mat=PR)
    a.socket('HoseReel', mat=PR @ T(0.18, 0.45, 1.05))       # PR-local: +X out of the face, +Y the reader's left
    a.socket('Holster', mat=PR @ T(0.18, -0.6, 1.10))
    a.socket('PressureLamp', mat=PR @ T(0.12, -0.62, 1.50))
    a.socket('TankReadout', mat=PR @ T(0.07, -0.05, 1.70))
    a.socket('PumpReadout', mat=PR @ T(0.07, -0.05, 1.52))
    a.col((9.2, 2.5, 1.1), (0, 0, 0.55))
    a.col((2.3, 2.5, 2.2), (3.35, 0, 2.2))
    a.col((6.6, 2.5, 2.4), (-1.3, 0, 2.3))
    return a


# ---------------------------------------------------------------- 5. trees and hills
def _trees():
    f = _e2('SM_Tree_Fir', 'Earth launch E2: fir tree, a six-sided Fir cone (r 3, 11 tall from Z 2.5) on a 5-sided Walnut trunk, '
            'flat-shaded. Pivot = the trunk base (sunk 0.3). Instanced: scale 0.8-1.7, random yaw. No collision.', nocol=True)
    f.add(bm_cyl(3.0, 11.0, 6, r2=0.0), 'Fir', (0, 0, 8.0), smooth_angle=FLAT)
    f.add(bm_cyl(0.45, 3.3, 5, r2=0.35), 'WalnutVeneer', (0, 0, 1.35), smooth_angle=FLAT)
    l = _e2('SM_Tree_Lollipop', 'Earth launch E2: lollipop tree, a Canopy icosahedron (r 4.2, stretched 1.15 tall, centre Z 6.5) '
            'on a 5-sided Walnut trunk, flat-shaded. Pivot = the trunk base (sunk 0.3). Instanced. No collision.', nocol=True)
    ico = bmesh.new()
    bmesh.ops.create_icosphere(ico, subdivisions=1, radius=4.2)
    l.add(ico, 'Canopy', mat=T(0, 0, 6.5) @ Matrix.Diagonal((1, 1, 1.15, 1)), smooth_angle=FLAT)
    l.add(bm_cyl(0.45, 3.6, 5, r2=0.35), 'WalnutVeneer', (0, 0, 1.5), smooth_angle=FLAT)


HILLS = ((1, 520.0, 0.30, 11), (2, 760.0, 0.26, 12), (3, 980.0, 0.22, 13), (4, 1250.0, 0.18, 14))


def _hills():
    for k, rad, hk, seed in HILLS:
        rnd = random.Random(seed)
        a = _e2(f'SM_Field_Hill_{k:02d}', f'Earth launch E2: background hill {k}, a flat-faceted mound {2 * rad:.0f} m across and '
                f'{rad * hk:.0f} m high (half a jittered icosphere), Canopy with a few Fir facets; fog fades it. Pivot = the '
                'base centre (the rim sunk 2 % of the height). No collision.', nocol=True)
        ico = bmesh.new()
        bmesh.ops.create_icosphere(ico, subdivisions=3, radius=1.0)   # 320 faces; the lower half goes
        bmesh.ops.delete(ico, geom=[f_ for f_ in ico.faces if f_.calc_center_median().z < -0.12], context='FACES')
        for v in ico.verts:
            j = 1.0 + 0.10 * (rnd.random() - 0.5)
            z = max(v.co.z, 0.0)
            v.co = Vector((v.co.x * rad * j, v.co.y * rad * j, z * rad * hk * (0.85 + 0.3 * rnd.random()) - 0.02 * rad * hk))
        fir = bmesh.new()
        ids = [f_.index for f_ in ico.faces]
        ico.faces.ensure_lookup_table()
        pick = {i for i in ids if rnd.random() < 0.18 and ico.faces[i].calc_center_median().z > 0.25 * rad * hk}
        fb = ico.copy()
        fb.faces.ensure_lookup_table()
        bmesh.ops.delete(fb, geom=[f_ for f_ in fb.faces if f_.index not in pick], context='FACES')
        bmesh.ops.delete(ico, geom=[f_ for f_ in ico.faces if f_.index in pick], context='FACES')
        a.add(ico, 'Canopy', mat=Matrix.Identity(4), smooth_angle=FLAT)
        a.add(fb, 'Fir', mat=Matrix.Identity(4), smooth_angle=FLAT)
        fir.free()


# ---------------------------------------------------------------- 6. the tarmac kit, the taxi line, the stop bar, the posts
RW_L, RW_W = 1600.0, 45.0
TW_W = 23.0


def _seams(L, W, step, x0=0.0):
    """Ink expansion joints across a slab every step metres (the tick the plan times at 12 m)."""
    return [rect(x0 + x - 0.075, -W / 2 + 0.3, x0 + x + 0.075, W / 2 - 0.3) for x in
            [step * k for k in range(1, int(L / step) + 1) if step * k < L - 0.5]]


def _tarmac():
    rw = _e2('SM_Field_Runway', f'Earth launch E2: runway 27, a Tarmac slab {RW_L:.0f} x {RW_W:.0f} m (top Z 0, 0.3 deep), '
             'Starlight markings 2 cm up: edge lines 0.9, centreline dashes 30 m long every 50 m, threshold piano keys '
             '(7 bars each side, 30 x 1.8) at both ends, 27 (cap 9 m) read by a pilot lined up at the -X end looking +X '
             '(the takeoff direction), 09 at the +X end. Pivot = the top centre, +X = the takeoff direction. UCX: one '
             'box. Tarmac pieces butt, never overlap (coplanar tops would z-fight).')
    rw.add(bm_box(RW_L, RW_W, 0.3), 'Tarmac', (0, 0, -0.15))
    st = []
    for sy in (-1, 1):
        st.append(rect(-RW_L / 2 + 2, sy * (RW_W / 2 - 1.5), RW_L / 2 - 2, sy * (RW_W / 2 - 0.6)))
    x = -RW_L / 2 + 120
    while x + 30 < RW_L / 2 - 120:
        st.append(rect(x, -0.45, x + 30, 0.45))
        x += 50
    for end in (-1, 1):
        for sy in (-1, 1):
            for k in range(7):
                y = sy * (3.0 + k * 2.7)
                x0 = end * (RW_L / 2 - 6) - (30 if end > 0 else 0)
                st.append(rect(x0, y - 0.9, x0 + 30, y + 0.9))
    _flat(rw, st, 'Starlight', 0.02)
    text(rw, '27', 9.0, 'Starlight', T(-RW_L / 2 + 50.0, 0, 0) @ R(0, 0, -90), 0, 0, 0.02, res=2, bold=0.12)
    text(rw, '09', 9.0, 'Starlight', T(RW_L / 2 - 50.0, 0, 0) @ R(0, 0, 90), 0, 0, 0.02, res=2, bold=0.12)
    rw.col((RW_L, RW_W, 0.5), (0, 0, -0.25))
    rw.socket('Threshold27', (-RW_L / 2 + 40.0, 0, 0))                  # line-up point for the takeoff roll (+X)
    tw = _e2('SM_Field_Taxiway', f'Earth launch E2: taxiway straight, a Tarmac slab 100 x {TW_W:.0f} m (top Z 0, 0.3 deep) with Ink '
             'expansion joints every 12 m. Pivot = the top centre of the -X end, +X along it: chain them end to end, or '
             'scale X for a short piece (joints stretch with it). UCX: one box.')
    tw.add(bm_box(100.0, TW_W, 0.3), 'Tarmac', (50.0, 0, -0.15))
    _flat(tw, _seams(100.0, TW_W, 12.0), 'Ink', 0.012)
    tw.col((100.0, TW_W, 0.5), (50.0, 0, -0.25))
    tc = _e2('SM_Field_Taxiway_Corner', f'Earth launch E2: taxiway corner, a {TW_W:.0f} m Tarmac square with a 12 m fillet in the '
             'inner corner: straights butt onto its -X and +Y edges (a left turn for traffic heading +X); mirror Y for a '
             'right turn. Pivot = the top centre of the square. UCX: the square, the fillet.')
    h = TW_W / 2
    tc.add(bm_box(TW_W, TW_W, 0.3), 'Tarmac', (0, 0, -0.15))
    fil = [(-h, h), (-h - 12.0, h), (-h, h + 12.0)]
    tc.add(bm_extrude(fil, -0.3, 0.0), 'Tarmac', mat=Matrix.Identity(4), smooth_angle=FLAT)
    tc.col((TW_W, TW_W, 0.5), (0, 0, -0.25))
    tc.col_hull([(x, y, z) for x, y in fil for z in (-0.5, 0.0)])
    ap = _e2('SM_Field_Apron', 'Earth launch E2: the apron by the terminal, a Tarmac slab 90 x 140 m (top Z 0, 0.3 deep) with Ink '
             'expansion joints every 12 m both ways. Pivot = the top centre, +X out from the terminal. UCX: one box.')
    ap.add(bm_box(90.0, 140.0, 0.3), 'Tarmac', (0, 0, -0.15))
    sm = _seams(90.0, 140.0, 12.0, -45.0)
    sm += [rect(-44.7, y - 0.075, 44.7, y + 0.075) for y in [-70 + 12 * k for k in range(1, 12)]]
    _flat(ap, sm, 'Ink', 0.012)
    ap.col((90.0, 140.0, 0.5), (0, 0, -0.25))
    # the taxi guide line: one 30 m spline-mesh tile
    tl = _e2('SM_Field_TaxiLine', 'Earth launch E2: the Signal Blue taxi guide line, one 30 m spline-mesh tile along +X: four '
             'dashes 3.2 x 0.5 on a 6 m pitch and a diamond (1.6 square turned 45 deg) in the fifth place. Flat, 3 cm over '
             'the tarmac (over the runway markings at the line-up). Pivot = the tile start, +X along the line. Spline mesh: '
             'forward axis X, 30 m per segment. No collision.', nocol=True)
    pl = [rect(6 * k + 1.4, -0.25, 6 * k + 4.6, 0.25) for k in range(4)]
    pl.append([(27.0 - 1.13, 0), (27.0, -1.13), (27.0 + 1.13, 0), (27.0, 1.13)])
    _flat(tl, pl, 'SignalBlue', 0.03)


def _stopbar():
    def lamps(a, sw):
        for i in range(11):
            y = -10.0 + 2.0 * i
            a.add(bm_extrude(ngon(0.32, 6), 0.0, 0.2, back=False), 'PanelSlate', mat=T(0, y, 0), smooth_angle=FLAT)
            a.add(bm_extrude(ngon(0.22, 6), 0.2, 0.34, back=False), sw, mat=T(0, y, 0), smooth_angle=FLAT)

    def sign(a):
        a.add(bm_cyl(0.05, 2.2, 4), 'ChromeTrim', (0.05, 12.5, 1.1))
        FR = T(-0.02, 12.5, 2.0) @ FACE['-X']
        tri = lambda s: [(0, s * 0.62), (-s * 0.54, -s * 0.31), (s * 0.54, -s * 0.31)]
        a.add(bm_extrude(tri(1.0), -0.04, 0.0), 'HazardRed', mat=FR, smooth_angle=FLAT)
        a.add(bm_flat_polys([tri(0.72)], 0.002), 'Starlight', mat=FR, smooth_angle=FLAT)
        a.add(bm_flat_polys([rect(-0.045, -0.05, 0.045, 0.24), rect(-0.045, -0.17, 0.045, -0.09)], 0.004), 'Ink',
              mat=FR, smooth_angle=FLAT)
    for nm, sw, what in (('SM_Field_StopBar', 'HazardRed_Glow', 'Hazard Red lamps lit: hold short, do not cross'),
                         ('SM_Field_StopBar_Clear', 'GoGreen_Lamp', 'Go Green lamps lit: Gibby Ground has cleared the ship')):
        a = _e2(nm, f'Earth launch E2: the hold-short stop bar across taxiway A, 11 raised lamps 2 m apart (Y -10..10) on '
                f'slate bases, {what}; a triangle warning sign on a chrome post beside it (Y +12.5, Hazard Red with a '
                'Starlight face and an Ink !). Slot 0 gets MI_Palette_Lamp. Pivot = the taxiway centreline at the bar, '
                'traffic comes from -X (the sign faces -X). The sign\'s three corner lamps are SM_Field_StopBar_SignLamps '
                '(blink its visibility). No collision (the field moves; posts and bars are 2D checks).', nocol=True)
        lamps(a, sw)
        sign(a)
    s = _e2('SM_Field_StopBar_SignLamps', 'Earth launch E2: the three Hazard Red corner lamps of the stop bar\'s triangle sign, '
            'on their own so code can blink them (place at the bar\'s pivot). MI_Palette_Lamp. No collision.', nocol=True)
    FR = T(-0.02, 12.5, 2.0) @ FACE['-X']
    for x, y in ((0, 0.62), (-0.54, -0.31), (0.54, -0.31)):
        s.add(bm_extrude(ngon(0.09, 6, x, y), 0.0, 0.06, back=False), 'HazardRed_Glow', mat=FR, smooth_angle=FLAT)


def _posts():
    def post(a, Mx):
        segs = ((0.0, 0.75, 'HullCream'), (0.75, 0.88, 'Ink'), (0.88, 1.02, 'HullCream'), (1.02, 1.2, 'Ink'))
        for z0, z1, sw in segs:
            a.add(_band(0.13, 5, z0, z1, 90), sw, mat=Mx, smooth_angle=FLAT)
        a.add(bm_flat_polys([ngon(0.13, 5, rot=90)], 1.2), 'Ink', mat=Mx, smooth_angle=FLAT)
    p = _e2('SM_Field_EdgePost', 'Earth launch E2: taxiway edge post, a five-sided Hull Cream post r 13, 1.2 m, with two Ink bands '
            '(the top one runs to the Ink cap). Pivot = the base. Swap to SM_Field_EdgePost_Down when the ship\'s footprint '
            'crosses it. No collision.', nocol=True)
    post(p, Matrix.Identity(4))
    d = _e2('SM_Field_EdgePost_Down', 'Earth launch E2: the knocked-over edge post, lying on the tarmac along +X from its base, '
            'turned 8 deg. Same pivot as SM_Field_EdgePost. No collision.', nocol=True)
    post(d, T(0, 0, 0.105) @ R(0, 0, 8) @ R(0, 90, 0) @ R(0, 0, 18))


# ---------------------------------------------------------------- 7. the landing gear (Review 1 M3; retracts: coordinator's call)
# HF frame (the ship's hold floor = Z 0, belly Z -0.20 flat out to |Y| 1.90, then the r 0.30 chine). Tyre bottoms 2.0 m
# under the belly. Each leg retracts with ONE 90 deg turn about its hinge's X axis (the fuselage axis), wheel end toward
# the centreline (the nose leg toward HF -Y). That turn lays the wheels flat under the belly: nothing goes above
# Z -0.20. Mains: tandem wheels on a bogie (side-by-side twins would stand on edge when folded and stick up into the
# hull), so their axle sockets are Axle_Fwd / Axle_Aft. Nose: twin wheels side by side (Axle_L / Axle_R).
GEAR_NOSE = (19.00, 0.0, -0.58)      # hinge, HF m: 1.5 m aft of the nose cone's base (X 20.5)
GEAR_MAIN = (9.00, 1.95, -0.38)      # left main (HF +Y = UE -Y = port); the right one is its mirror. X 9.0 = about 1 m
                                     # aft of a centre of mass near X 10: physics-netcode to confirm
GEAR_STOW = 90.0                     # deg about the hinge X, the wheel end toward the centreline
WHEEL_R = {'nose': 0.35, 'main': 0.45}


def _sock(asset, name):          # (the kit's sk() is defined after the post-build step runs)
    return dict(ASSETS[asset].sockets)[name]


def gear_mats(B, stowed=False):
    """(name, matrix) for the three legs and their wheels on the ship at B (HF frame), deployed or stowed."""
    out = []
    fold = R(-GEAR_STOW, 0, 0) if stowed else Matrix.Identity(4)
    MIR = Matrix.Diagonal((1, -1, 1, 1))
    N = B @ T(*GEAR_NOSE) @ fold
    out.append(('SM_ShipExt_GearNose', N))
    ws = Matrix.Diagonal((WHEEL_R['nose'] / 0.45, 1, WHEEL_R['nose'] / 0.45, 1))
    for sn in ('Axle_L', 'Axle_R'):
        out.append(('SM_ShipExt_GearWheel', N @ _sock('SM_ShipExt_GearNose', sn) @ ws))
    for side, Mx in (('L', Matrix.Identity(4)), ('R', MIR)):
        G = B @ Mx @ T(*GEAR_MAIN) @ fold
        out.append(('SM_ShipExt_GearMain', G))
        for sn in ('Axle_Fwd', 'Axle_Aft'):
            w = 'SM_ShipExt_GearWheel_Whitewall' if (side == 'L' and sn == 'Axle_Aft') else 'SM_ShipExt_GearWheel'
            out.append((w, G @ _sock('SM_ShipExt_GearMain', sn)))
    return out


def _gear():
    # the wheel: axle along Y, pivot at the hub centre, 0.90 m (main); the nose uses it scaled 0.778 in X and Z
    for nm, ww in (('SM_ShipExt_GearWheel', False), ('SM_ShipExt_GearWheel_Whitewall', True)):
        w = _e2(nm, 'Earth launch E2 (Review 1 M3): landing gear wheel, a 12-sided Ink tyre 0.90 m across and 0.25 wide '
                'with chamfered shoulders, a Hull Cream hub disc each side and an Ink hub nut. Axle along Y, pivot = the '
                'hub centre: spin about local Y. The nose wheels use it scaled (0.778, 1, 0.778) = 0.70 m. ' +
                ('The joke: a mismatched whitewall car tyre, a hair smaller (0.86 m), with a Hull Cream ring on each '
                 'sidewall: the left main\'s aft wheel, seen from the gate deck. ' if ww else '') + 'No collision '
                '(physics-netcode owns the wheel physics).', nocol=True)
        k = 0.955 if ww else 1.0
        AX = Matrix.Diagonal((k, 1, k, 1)) @ R(90, 0, 0)
        w.add(bm_cyl(0.45, 0.25, 12, bev=0.04, segs=1), 'Ink', mat=AX, smooth_angle=FLAT)
        for sy in (-1, 1):                               # flat hub discs and nuts, 2 and 7 mm proud of the sidewall
            F_ = Matrix.Diagonal((k, 1, k, 1)) @ R(-90 * sy, 0, 0)
            w.add(bm_flat_polys([ngon(0.20, 10)], 0.127), 'HullCream', mat=F_, smooth_angle=FLAT)
            w.add(bm_flat_polys([ngon(0.06, 6)], 0.132), 'Ink', mat=F_, smooth_angle=FLAT)
        if ww:
            for sy in (-1, 1):
                P0, P1 = ngon(0.30, 12), ngon(0.36, 12)
                ring = [[P0[i], P0[(i + 1) % 12], P1[(i + 1) % 12], P1[i]] for i in range(12)]
                w.add(bm_flat_polys(ring, 0.126), 'HullCream', mat=Matrix.Diagonal((k, 1, k, 1)) @ R(-90 * sy, 0, 0),
                      smooth_angle=FLAT)
    # nose leg
    hz = GEAR_NOSE[2]
    ax = -1.85 - hz                                      # the axle: tyre bottom at HF -2.20 (r 0.35)
    a = _e2('SM_ShipExt_GearNose', 'Earth launch E2 (Review 1 M3): nose landing gear, 1960s airliner style: a Panel Slate '
            'mount block up to the belly, a chrome hinge barrel, a chrome oleo (sleeve r 0.10, piston r 0.07), an Ink '
            'scissor link on the front, a chrome axle for twin wheels, two Panel Slate doors 0.9 x 0.4 hanging open fore '
            'and aft of the leg. Pivot = the top hinge (HF X 19.0, Y 0, Z -0.58: 1.5 m aft of the nose cone\'s base); '
            'the leg hangs down -Z. Retract: 90 deg about the hinge\'s X axis, the wheels swinging to HF -Y (UE +Y, '
            'starboard): they lie flat under the belly, all below it. Sockets Axle_L / Axle_R (the wheels, spinning '
            'about local Y). Steer the whole leg about its Z. No collision.', nocol=True)
    a.add(bm_box(0.30, 0.22, -hz - 0.21, 0.02, 1), 'PanelSlate', (0, 0, (-hz - 0.21) / 2))
    a.add(bm_cyl(0.07, 0.36, 8), 'ChromeTrim', mat=R(0, 90, 0))
    a.add(bm_cyl(0.10, 0.72, 8), 'ChromeTrim', (0, 0, -0.38))
    a.add(bm_cyl(0.07, ax * -1 - 0.70, 8), 'ChromeTrim', (0, 0, (-0.70 + ax) / 2))
    beam(a, (0.07, 0, -0.62), (0.20, 0, -0.88), 0.05, 0.04, 'Ink')
    beam(a, (0.20, 0, -0.88), (0.07, 0, ax + 0.14), 0.05, 0.04, 'Ink')
    a.add(bm_box(0.16, 0.18, 0.14), 'ChromeTrim', (0, 0, ax + 0.06))
    a.add(bm_cyl(0.045, 0.56, 8), 'ChromeTrim', mat=T(0, 0, ax) @ R(90, 0, 0))
    for sx in (-1, 1):
        a.add(bm_box(0.03, 0.40, 0.86), 'PanelSlate', (sx * 0.28, 0, -0.45))
        beam(a, (sx * 0.10, 0, -0.30), (sx * 0.265, 0, -0.30), 0.03, 0.03, 'ChromeTrim')
    a.socket('Axle_L', (0, 0.20, ax), (0, 0, 0))
    a.socket('Axle_R', (0, -0.20, ax), (0, 0, 0))
    # main leg (the left one; mirror Y for the right)
    hz = GEAR_MAIN[2]
    ax = -1.75 - hz                                      # tyre bottom at HF -2.20 (r 0.45)
    m = _e2('SM_ShipExt_GearMain', 'Earth launch E2 (Review 1 M3): main landing gear (the port leg; the starboard one is '
            'it mirrored, scale Y -1), sturdier than the nose: a Panel Slate mount block, a chrome hinge barrel, a chrome '
            'oleo (sleeve r 0.14, piston r 0.10), an Ink scissor link on the front, a chrome bogie beam with two wheels '
            'in tandem, one Panel Slate door 1.2 x 0.6 hanging open outboard. Pivot = the top hinge (HF X 9.0, Y +-1.95, '
            'Z -0.38; inside the thruster pods at +-3.1). Retract: 90 deg about the hinge\'s X axis, the wheels toward '
            'the centreline: they lie flat under the belly, the door closes under them. Sockets Axle_Fwd / Axle_Aft '
            '(spin about local Y). No collision.', nocol=True)
    m.add(bm_box(0.36, 0.24, -hz - 0.21, 0.02, 1), 'PanelSlate', (0, 0, (-hz - 0.21) / 2))
    m.add(bm_cyl(0.09, 0.46, 8), 'ChromeTrim', mat=R(0, 90, 0))
    m.add(bm_cyl(0.14, 0.70, 8), 'ChromeTrim', (0, 0, -0.37))
    m.add(bm_cyl(0.10, -ax - 0.68, 8), 'ChromeTrim', (0, 0, (-0.68 + ax) / 2))
    beam(m, (0.10, 0, -0.60), (0.26, 0, -0.85), 0.06, 0.05, 'Ink')
    beam(m, (0.26, 0, -0.85), (0.10, 0, ax + 0.16), 0.06, 0.05, 'Ink')
    m.add(bm_box(1.30, 0.12, 0.12, 0.02, 1), 'ChromeTrim', (0, 0, ax))
    for sx in (-1, 1):
        m.add(bm_cyl(0.05, 0.30, 8), 'ChromeTrim', mat=T(sx * 0.60, 0, ax) @ R(90, 0, 0))
    m.add(bm_box(0.60, 0.03, 1.20), 'PanelSlate', (0, 0.22, -0.64))
    beam(m, (0, 0.14, -0.30), (0, 0.205, -0.30), 0.03, 0.03, 'ChromeTrim')
    m.socket('Axle_Fwd', (0.60, 0, ax), (0, 0, 0))
    m.socket('Axle_Aft', (-0.60, 0, ax), (0, 0, 0))


def gear_check():
    """Prints the stowed gear's highest point against the belly (HF), and the deployed tyre bottoms."""
    B = Matrix.Identity(4)
    for stowed in (False, True):
        top, low, chine = -9.0, 9.0, 9.0
        for nm, Mx in gear_mats(B, stowed):
            for v in ASSETS[nm].obj.data.vertices:
                p = Mx @ v.co
                top = max(top, p.z); low = min(low, p.z)
                ay = abs(p.y)
                belly = -0.20 if ay <= 1.90 else (0.10 - math.sqrt(max(0.0, 0.09 - (ay - 1.90) ** 2)) if ay < 2.20 else 9)
                chine = min(chine, belly - p.z)
        print(f'E2 GEAR {"stowed" if stowed else "down"}: highest Z {top:.3f}, lowest Z {low:.3f} (HF; belly -0.20, '
              f'apron -2.20); smallest gap to the hull underside {chine:.3f} m')


def earthfield_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'EarthField'
    _deck()
    _canopy_can()
    _terminal()
    _pylon()
    _tower()
    _truck()
    _trees()
    _hills()
    _tarmac()
    _stopbar()
    _posts()
    _gear()
    SECTION = keep


def earthfield_post_build():
    gear_check()
    for nm, b in E2_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'E2 TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  UCX {len(a.ucx)}  bounds X {min(xs):.2f}..'
              f'{max(xs):.2f} Y {min(ys):.2f}..{max(ys):.2f} Z {min(zs):.2f}..{max(zs):.2f} m (Blender)')
        for sn, sm in a.sockets:
            e = sm.to_euler()
            print(f'E2 SOCKET {nm}.{sn}: UE loc {_ue2(sm.translation)}  UE rot (roll {math.degrees(e.x):.0f}, pitch '
                  f'{-math.degrees(e.y):.0f}, yaw {-math.degrees(e.z):.0f})')
    for nm in ('SM_ShipExt_Fin', 'SM_ShipExt_Hull', 'SM_ThrusterPod_Root', 'SM_ThrusterPod_Tip', 'SM_ShipExt_Wing'):
        if nm in ASSETS:
            vs = ASSETS[nm].obj.data.vertices
            print(f'E2 SHIP {nm}: X {min(v.co.x for v in vs):.2f}..{max(v.co.x for v in vs):.2f} '
                  f'Z {min(v.co.z for v in vs):.2f}..{max(v.co.z for v in vs):.2f} (own pivot)')


# ================================================================ previews (render-hidden) and the review sheets
def _grass_mat(name, hx):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    b.inputs['Base Color'].default_value = [srgb_to_lin(c) for c in hex_srgb(hx)] + [1.0]
    b.inputs['Roughness'].default_value = 1.0
    return m


def _line_path(pts, r):
    """Polyline corners rounded with radius r -> a dense list of (point, heading) samples every 0.5 m."""
    P = [Vector(p) for p in pts]
    out = []
    segs = []
    for i in range(1, len(P) - 1):
        a_, b_, c_ = P[i - 1], P[i], P[i + 1]
        d0, d1 = (b_ - a_).normalized(), (c_ - b_).normalized()
        segs.append((b_ - d0 * r, b_, b_ + d1 * r))
    cur = P[0]
    for i, (p0, pc, p1) in enumerate(segs):
        L = (p0 - cur).length
        for k in range(int(L / 0.5)):
            out.append(cur.lerp(p0, k * 0.5 / L))
        for k in range(24):                                             # a quadratic Bezier through the corner
            t = k / 24
            out.append((1 - t) ** 2 * p0 + 2 * (1 - t) * t * pc + t * t * p1)
        cur = p1
    L = (P[-1] - cur).length
    for k in range(int(L / 0.5) + 1):
        out.append(cur.lerp(P[-1], min(1.0, k * 0.5 / L)))
    return out


def _bent_line(name, path):
    """The TaxiLine tile laid along the path like a spline mesh: tile x -> arc length, tile y -> left of the heading."""
    cum = [0.0]
    for a_, b_ in zip(path, path[1:]):
        cum.append(cum[-1] + (b_ - a_).length)
    tot = cum[-1]

    def at(s):
        lo, hi = 0, len(cum) - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if cum[mid] <= s:
                lo = mid
            else:
                hi = mid
        t = (s - cum[lo]) / max(1e-6, cum[hi] - cum[lo])
        p = path[lo].lerp(path[hi], t)
        d = (path[hi] - path[lo]).normalized()
        return p, Vector((-d.y, d.x, 0))
    src = ASSETS['SM_Field_TaxiLine'].obj.data
    bm = bmesh.new()
    n = int(tot // 30)
    print(f'E2 TAXILINE {name}: {tot:.1f} m, {n} tiles, ends at {tuple(round(c_, 1) for c_ in path[-1])}, last diamond at '
          f'{tuple(round(c_, 1) for c_ in at(30 * n - 3)[0])}')
    for k in range(n):
        for poly in src.polygons:
            vs = []
            for vi in poly.vertices:
                c = src.vertices[vi].co
                p, nrm = at(30 * k + c.x)
                vs.append(bm.verts.new(p + nrm * c.y + Vector((0, 0, c.z))))
            bm.faces.new(vs)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    me.materials.append(MAT)
    uv = me.uv_layers.new()
    u, v = cell_uv('SignalBlue')
    for l in uv.data:
        l.uv = (u, v)
    o = bpy.data.objects.new(name, me); PREVIEW.objects.link(o)
    return o


def earthfield_previews():
    global E2_C
    E2_C = bpy.data.collections.new('PreviewEarthField')
    scene.collection.children.link(E2_C)
    E2_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X0 = FX0
    rnd = random.Random(7)
    # ground: a grass plane (preview colour #7FB069 from the Launch base row; no palette cell yet), 5 cm under the tarmac
    pv_mesh('pv_e2_grass', [(bm_flat_polys([rect(-7000, -7000, 7000, 7000)], 0.0), 'Grass', T(X0 + 300, 150, -0.2))])
    # the ship at Gate 3 (hold floor GD_H over the apron) and stand-in landing gear (not part of E2)
    B = T(X0, 0, GD_H)
    place_exterior(B)
    for nm, Mx in gear_mats(B):
        inst(nm, Mx)
    # Gate 3, its kit, the terminal and pylon
    DK = T(X0 - 0.12, 0, GD_H)
    inst('SM_Field_GateDeck', DK)
    inst('SM_Gate_DepartureBoard', DK @ sk('SM_Field_GateDeck', 'Board') @ R(0, 0, 90))
    inst('SM_Gate_BagDropMat', DK @ sk('SM_Field_GateDeck', 'BagDrop') @ R(0, 0, 90))
    for i in range(1, 5):
        P_ = DK @ sk('SM_Field_GateDeck', f'Pallet_{i}')
        inst('SM_Crate_Standard', P_)
        inst('SM_Crate_Standard', P_ @ T(0, 0, 0.62) @ R(0, 0, 12 * i))
    if 'SM_Gate_GibbyPoster' in ASSETS:
        inst('SM_Gate_GibbyPoster', DK @ sk('SM_Field_GateDeck', 'Poster') @ R(0, 0, 90))
    TMm = T(X0 - 0.12 - GD_L, -20.0, 0)
    inst('SM_Field_Terminal', TMm)
    inst('SM_Field_Pylon', TMm @ sk('SM_Field_Terminal', 'Pylon'))
    # tarmac: the apron from the terminal front, taxiway A (X xa) to runway 27 (Y yr)
    ax0 = X0 - 0.12 - GD_L
    inst('SM_Field_Apron', T(ax0 + 45.0, -20.0, 0))
    xa, y_apr = X0 + 60.0, 50.0
    yr = y_apr + 250.0 + RW_W / 2
    for k, (y0, sc) in enumerate(((y_apr, 1.0), (y_apr + 100, 1.0), (y_apr + 200, 0.5))):
        inst('SM_Field_Taxiway', T(xa, y0, 0) @ R(0, 0, 90) @ Matrix.Diagonal((sc, 1, 1, 1)))
    inst('SM_Field_Runway', T(xa - 120.0 + RW_L / 2, yr, 0))   # 27 and the keys 70-120 m behind the line-up
    yb = y_apr + 250.0 - 30.0
    inst('SM_Field_StopBar', T(xa, yb, 0) @ R(0, 0, 90))
    inst('SM_Field_StopBar_SignLamps', T(xa, yb, 0) @ R(0, 0, 90))
    E2['bar'] = (xa, yb)
    for k, y in enumerate(range(int(y_apr) + 15, int(yb) - 5, 25)):
        for sx in (-1, 1):
            down = (k == 3 and sx == 1) or (k == 6 and sx == -1)
            inst('SM_Field_EdgePost_Down' if down else 'SM_Field_EdgePost', T(xa + sx * (TW_W / 2 + 1.5), y, 0) @ R(0, 0, 90 * sx))
    # Review 1 N1: the line ends at a line-up diamond on the runway centreline just past the turn (the tiles are 30 m,
    # their diamond at 27): stretch the last leg so the total is a whole number of tiles
    def plen(e):
        pp = _line_path([(X0 + 3.0, 0, 0), (xa, 0, 0), (xa, yr, 0), (xa + e, yr, 0)], 25.0)
        return pp, sum((b_ - a_).length for a_, b_ in zip(pp, pp[1:]))
    _, L0 = plen(26.0)
    path, _ = plen(26.0 + (30.0 - L0 % 30.0) % 30.0 + 1.0)      # +1: the 0.5 m sampling can fall short of the end
    _bent_line('pv_e2_taxiline', path)
    # the fuel truck by the ship's tail, the tower
    inst('SM_Field_FuelTruck', T(X0 + 5.0, -9.0, 0) @ R(0, 0, 160))
    inst('SM_Field_Tower', T(X0 + 190.0, -150.0, 0))
    E2['spots'] = {'xa': xa, 'yr': yr, 'yb': yb, 'ax0': ax0}
    E2['rw0'] = Vector((xa - 120.0, yr, 0))
    # trees: a ring 300 m - 1.5 km round the field, clumps by the buildings, never on the runway line or the tarmac
    cx, cy = X0 + 400.0, 120.0
    trees = 0

    def free(x, y):
        if abs(y - yr) < 90 and xa - 200 < x < xa - 120 + RW_L + 120:
            return False
        if ax0 - 40 < x < ax0 + 130 and -110 < y < y_apr + 280:
            return False
        if X0 - 1150 < x < X0 - 250 and -1150 < y < -450:               # the asset studio
            return False
        return True
    for i in range(520):
        a_ = rnd.random() * 2 * math.pi
        r_ = 450 + rnd.random() * 1100
        x, y = cx + r_ * math.cos(a_), cy + r_ * math.sin(a_)
        if free(x, y):
            sc_ = 0.8 + rnd.random() * 0.9
            inst('SM_Tree_Fir' if rnd.random() < 0.45 else 'SM_Tree_Lollipop',
                 T(x, y, 0) @ R(0, 0, rnd.random() * 360) @ Matrix.Diagonal((sc_, sc_, sc_, 1)))
            trees += 1
    for ccx, ccy, n in ((ax0 - 60, -40, 40), (X0 + 230, -200, 30), (ax0 - 40, 60, 25)):
        for i in range(n):
            x, y = ccx + (rnd.random() - 0.5) * 70, ccy + (rnd.random() - 0.5) * 70
            inst('SM_Tree_Fir' if rnd.random() < 0.5 else 'SM_Tree_Lollipop',
                 T(x, y, 0) @ R(0, 0, rnd.random() * 360) @ Matrix.Diagonal(((0.8 + rnd.random() * 0.5),) * 3 + (1,)))
            trees += 1
    E2['trees'] = trees
    for i in range(18):
        a_ = i / 18 * 2 * math.pi + rnd.random() * 0.3
        r_ = 2600 + rnd.random() * 1800
        k = 1 + i % 4
        inst(f'SM_Field_Hill_{k:02d}', T(cx + r_ * math.cos(a_), cy + r_ * math.sin(a_), 0) @ R(0, 0, rnd.random() * 360)
             @ Matrix.Diagonal(((0.8 + rnd.random() * 0.6),) * 3 + (1,)))
    # the asset studio (on the grass, 60 m apart): each asset alone for the close-ups
    SX, SY = X0 - 1100.0, -800.0
    E2['studio'] = (SX, SY)
    order = [('SM_Field_GateDeck', 0), ('SM_Field_Terminal', 140), ('SM_Field_Tower', 260), ('SM_Field_FuelTruck', 330),
             ('SM_Tree_Fir', 380), ('SM_Tree_Lollipop', 400), ('SM_Field_Hill_01', 0), ('SM_Field_StopBar', 460),
             ('SM_Field_StopBar_Clear', 520), ('SM_Field_EdgePost', 580), ('SM_Field_EdgePost_Down', 584),
             ('SM_Field_Pylon', 620)]
    E2['st'] = {}
    for nm, dx in order:
        if nm == 'SM_Field_Hill_01':
            continue
        P_ = T(SX + dx, SY, GD_H if nm == 'SM_Field_GateDeck' else 0.0)
        inst(nm, P_)
        E2['st'][nm] = Vector((SX + dx, SY, 0))
    inst('SM_Field_StopBar_SignLamps', T(SX + 460, SY, 0))
    inst('SM_Field_Apron', T(SX + 300, SY, -0.0) @ Matrix.Diagonal((7.6, 1.0, 1, 1)))      # tarmac under the studio row
    hp = Vector((X0 - 400.0, -2600.0, 0))                                   # one hill alone
    inst('SM_Field_Hill_02', T(*hp))
    E2['hill'] = hp
    # the gear studio: the ship on its gear on the grass, and a second one 9 m up with the gear stowed
    G1, G2 = T(SX, SY - 200.0, GD_H), T(SX + 60.0, SY - 200.0, 9.0)
    place_exterior(G1)
    place_exterior(G2)
    for nm, Mx in gear_mats(G1):
        inst(nm, Mx)
    for nm, Mx in gear_mats(G2, stowed=True):
        inst(nm, Mx)
    E2['gear'] = (Vector((SX, SY - 200.0, GD_H)), Vector((SX + 60.0, SY - 200.0, 9.0)))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        E2_C.objects.link(o)


E2_SUN = float(os.environ.get('E2_SUN', 3.5))


def earthfield_renders():
    if os.environ.get('EARTHFIELD_NORENDER'):
        return
    E2_C.hide_render = False
    X0 = FX0
    keep = (sun.rotation_euler.copy(), sun_d.energy, bg_cam.inputs['Color'].default_value[:], bg_amb.inputs['Strength'].default_value,
            cam_d.clip_end, scene.render.resolution_x, scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(35), 0, math.radians(30)), 'XYZ')   # 55 deg up, from +X -Y (the apron side)
    sun_d.energy = E2_SUN
    bg_cam.inputs['Color'].default_value = lin('A9D6EC')                    # pale Earth Sky (no gradient in the preview)
    bg_amb.inputs['Strength'].default_value = 1.0
    cam_d.clip_end = 9000.0
    keep_cs = cam_d.clip_start
    cam_d.clip_start = 0.5
    ks = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if ks is not None:
        scene.eevee.taa_render_samples = 16
    tiles = []

    def ts(loc, target, lens_=35, pre='_e2a'):
        tiles.append(f'{pre}{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    S = E2['st']
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    d = S['SM_Field_GateDeck']
    ts(d + Vector((14, -22, 13)), d + Vector((-7, 0, 3.5)), 28)                      # gate deck three-quarter
    ts(d + Vector((-24, 24, 6)), d + Vector((-6, 2, 2)), 28)                         # stairs side, from the back
    t = S['SM_Field_Terminal']
    ts(t + Vector((55, -60, 10)), t + Vector((-6, -12, 6)), 28)                      # terminal three-quarter
    p = S['SM_Field_Pylon']
    ts(p + Vector((42, -10, 10)), p + Vector((0, -3.0, 13)), 35)                       # pylon
    w = S['SM_Field_Tower']
    ts(w + Vector((48, -42, 14)), w + Vector((0, 0, 20)), 35)                         # tower
    f = S['SM_Field_FuelTruck']
    ts(f + Vector((10, -9, 4)), f + Vector((0, 0, 1.6)), 35)                         # truck, cab end
    ts(f + Vector((-8, 5, 2.5)), f + Vector((-4.6, 0, 1.4)), 35)                     # truck, the pump cabinet
    tr = S['SM_Tree_Fir']
    ts(tr + Vector((10, -40, 8)), tr + Vector((10, 0, 7)), 35)                       # both trees
    rw = E2['rw0']
    ts(rw + Vector((-25, -40, 30)), rw + Vector((60, 0, 0)), 28)                     # runway 27's threshold
    b = S['SM_Field_StopBar']
    ts(b + Vector((-26, -6, 3.4)), b + Vector((0, 2, 0.5)), 28)                      # stop bar, red, from the cockpit's height
    c = S['SM_Field_StopBar_Clear']
    ts(c + Vector((-26, -6, 3.4)), c + Vector((0, 2, 0.5)), 28)                      # stop bar, cleared
    e = S['SM_Field_EdgePost']
    ts(e + Vector((-1.5, -4.5, 1.6)), e + Vector((1.2, 0, 0.5)), 35)                 # edge post up and knocked over
    contact_sheet(tiles, 4, '50_EarthField_Assets.png', '50_EarthField_Assets_Gray.png')
    tiles.clear()
    # the assembled field
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    sp = E2['spots']
    ts((X0 + 48, -42, 13), (X0 - 8, 2, 4), 26, '_e2l')                              # the apron view (the concept's angle)
    ts((X0 - 3.5, 3.0, GD_H + 1.6), (X0 + 4, 0, GD_H + 0.8), 18, '_e2l')             # a passenger on the deck at the door
    eye = (X0 + 26.2, 0.35, GD_H + 1.25)                                             # the pilot's eye at the gate (just
    ts(eye, (X0 + 70, 0.35, 0.0), 18, '_e2l')                                         # ahead of the nose: no cockpit here)
    ts((sp['xa'] + 0.35, sp['yb'] - 28.0, GD_H + 1.25), (sp['xa'] + 0.35, sp['yb'] + 40, 0.0), 18, '_e2l')   # hold short
    ts((sp['xa'] + 12, sp['yr'] + 0.35, GD_H + 1.25), (sp['xa'] + 600, sp['yr'] + 0.35, 0.0), 18, '_e2l')    # lined up on 27
    cam_d.clip_start = 5.0
    ts((X0 + 150, -330, 260), (X0 + 150, 160, 0), 24, '_e2l')                       # aerial
    cam_d.clip_start = 0.5
    contact_sheet(tiles, 2, '50_EarthField_Layout.png', '50_EarthField_Layout_Gray.png')
    tiles.clear()
    # the landing gear (Review 1 M3): down and stowed
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    g1, g2 = E2['gear']
    ts((X0 - 0.9, -8.0, GD_H + 1.7), (X0 + 12.0, 0.0, 0.8), 26, '_e2g')                   # from the gate deck's side rail
    ts(g1 + Vector((11.0, -32.0, -0.6)), g1 + Vector((11.0, 0, -0.9)), 35, '_e2g')        # broadside: three legs
    ts(g1 + Vector((21.2, -2.6, -1.2)), g1 + Vector((19.0, 0, -1.4)), 35, '_e2g')         # nose gear
    ts(g1 + Vector((6.2, 5.6, -1.4)), g1 + Vector((9.0, 1.95, -1.5)), 35, '_e2g')         # left main + the whitewall
    ts(g2 + Vector((15.0, -13.0, -6.0)), g2 + Vector((12.0, 0, 0)), 28, '_e2g')          # stowed, from below
    ts(g2 + Vector((14.0, -10.0, -1.1)), g2 + Vector((14.0, 0, -0.45)), 28, '_e2g')        # stowed, side on, just under the belly
    contact_sheet(tiles, 3, '51_EarthField_Gear.png', '51_EarthField_Gear_Gray.png')
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    bg_cam.inputs['Color'].default_value = keep[2]
    bg_amb.inputs['Strength'].default_value = keep[3]
    cam_d.clip_end = keep[4]
    cam_d.clip_start = keep_cs
    scene.render.resolution_x, scene.render.resolution_y = keep[5], keep[6]
    if ks is not None:
        scene.eevee.taa_render_samples = ks
    E2_C.hide_render = True
