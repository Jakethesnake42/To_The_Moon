# ================================================================ DOME TERMINAL T2: the art kit
# Brief: Docs/Art/EarthLaunch_DomeTerminal_Brief.md (Part C); spec: Docs/DomeTerminal_Plan.md (stage T2); layout:
# editor-operator's T1 gray box, Tools/Tests/dome/t1_place.py (dome centre world (0, 3200, 35), r 15 m, 12.75 m high;
# the vault over the berth deck Y -185..605, half width 410, 520 high; GATE 1 = X -200..200 in the far rail; a glass
# tube Y 605..dome, half width 240, 330 high). exec'd by build_first_playable.py after build_earthsky.py, so every kit
# helper (Asset, merge, bm_*, text, M, T, R, FACE, inst, inst_lamp, pv_mesh, shot, contact_sheet, place_exterior,
# glint_mark, EVA_GLASS, MAT_GLASS, bool_cut, tube3d, lathe_wind ...) is in scope.
# Rebuild: blender -b --factory-startup --python build_first_playable.py -- <out> --only Dome
#   (DOME_NORENDER=1 skips the two sheets 53_Dome_Assets and 54_Dome_Layout).
# Frames: Blender metres, +Z up. HF = the ship's hull frame (+X nose, +Y port, Z 0 = the hold floor = the deck top);
# HF assets go at the ship exterior transform, world (0, -400, 35) yaw -90. Dome assets are built in the dome frame:
# the HF axes moved to the dome's floor centre, HF (-36, 0, 0) = world (0, 3200, 35); place them there at yaw -90.
# UE = (x, -y, z) * 100 in either frame.
import random

DM = {}                              # shared numbers for the checks, previews and renders
DM_C = None
DM_Y0 = 20000.0                      # the preview studio's origin (Blender Y, m): far from every other studio
DOME_C = Vector((-36.0, 0.0, 0.0))   # HF m: world (0, 3200, 35)
DOME_R, DOME_H = 15.0, 12.75
V_HW, V_HH = 4.10, 5.20              # vault: semi-ellipse over the deck
V_HOOPS = (-2.15, -5.65, -8.65, -10.05)    # world Y -185, 165, 465, 605 (T1)
T_HW, T_HH = 2.40, 3.30              # tube
T_HOOPS = (-10.05, -13.05, -16.05, -19.05)  # world Y 605, 905, 1205, 1505; the last bay ends on the dome's door faces
RAIL_X = -10.05                      # the far rail's centre line (world Y 605)
PN = 12                              # facets in a half profile (vault and tube)
LOUNGE_K = 3                         # vault bay 1, port side: no glass below profile vertex 3 (z 3.68), the lounge's
                                     # archway (world Y -195..155) and its blade sign sit there
G1_HW, G1_AP = 2.00, 3.00            # GATE 1 arch: inner half width at the floor, inner apex (T1's posts at X +-200)
AR_HW, AR_AP = 1.90, 3.00            # the dome's arches (fit the type-A bottom triangles: base 6.16, height 4.03)
BAND, BAND_D = 0.25, 0.30            # arch band width and depth
LAMP_HANG = 7.60                     # sputnik lamps hang from this height (drop rods in SM_Dome_Ribs from the nodes)
ARCH_AZ = {'Gate': 0.0, 'Lounge': 72.0, 'Concourse': -144.0, 'Cargo': -72.0}   # dome-frame azimuth, deg (0 = +X = GATE 1)
PANE14_AZ = 150.0
CHAIR_AZ = (27, 45, 99, 117, 153, 189, 243, 261, 315, 333)
CHAIR_R = 11.0
DM_BUDGET = {'SM_Dome_Glass': 2000, 'SM_Dome_Ribs': 6000, 'SM_Dome_Cupola': 600, 'SM_Dome_Floor': 1500,
             'SM_Dome_InfoPylon': 4000, 'SM_Dome_EggChair_Orange': 500, 'SM_Dome_EggChair_Teal': 500,
             'SM_Dome_Arch': 400, 'SM_Dome_Shutter_OpeningSoon': 400, 'SM_Dome_Shutter_Customs': 400,
             'SM_Dome_ArchBack_Lounge': 400, 'SM_Dome_ArchSign_Gate': 400, 'SM_Dome_ArchSign_Lounge': 400,
             'SM_Dome_ArchSign_Concourse': 400, 'SM_Dome_ArchSign_Cargo': 400, 'SM_Dome_SputnikLamp': 300,
             'SM_Dome_Pane14': 20, 'SM_Gangway_Vault': 2500, 'SM_Gangway_Tube': 2500, 'SM_Gangway_Gate1': 800,
             'SM_Dock_Backboard': 50, 'SM_Depot_FarModel': 4000}
DM_LIT = ('SM_Dome_Cupola', 'SM_Dome_SputnikLamp', 'SM_Depot_FarModel')    # MI_Palette_Lamp (only glow cells glow)


def _dm(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    a.section = 'Dome'
    return a


def _ued(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def _fr(o, x, y, z):
    """4x4 from an origin and three column axes."""
    m = Matrix.Identity(4)
    for r_ in range(3):
        m[r_][0], m[r_][1], m[r_][2], m[r_][3] = x[r_], y[r_], z[r_], o[r_]
    return m


def _face3(pts, out):
    """One flat face through 3D points, turned to face along out."""
    P = [Vector(p) for p in pts]
    n = (P[1] - P[0]).cross(P[2] - P[0])
    if n.dot(Vector(out)) < 0:
        P = P[::-1]
    bm = bmesh.new()
    bm.faces.new([bm.verts.new(p) for p in P])
    bm.normal_update()
    return bm


def _nrm(pts, out):
    P = [Vector(p) for p in pts]
    n = (P[1] - P[0]).cross(P[2] - P[0]).normalized()
    return n if n.dot(Vector(out)) >= 0 else -n


def _pane(a, pts, out, mi=0, off=0.006, hull=True):
    """A glass pane as two single-sided faces 2 x off apart (one each way), and a thin convex UCX."""
    n = _nrm(pts, out)
    a.add(_face3([Vector(p) + n * off for p in pts], n), None, mat=Matrix.Identity(4), mat_index=mi)
    a.add(_face3([Vector(p) - n * off for p in pts], -n), None, mat=Matrix.Identity(4), mat_index=mi)
    if hull:
        a.col_hull([Vector(p) + n * d for p in pts for d in (-0.03, 0.03)])
    return n


def _glint_strips(a, A, B, C, n, side, mi=0, scale=1.0):
    """Two cartoon glint strips by edge AB of a pane (toward C), on its outer (side 1) or inner (-1) face."""
    A, B, C = Vector(A), Vector(B), Vector(C)
    u = (B - A); L = u.length; u.normalize()
    w = (C - A) - u * (C - A).dot(u); hgt = w.length; w.normalize()
    f0 = len(a.bm.faces)
    for t0, t1, d0, d1 in ((0.20, 0.50, 0.10, 0.16), (0.26, 0.40, 0.22, 0.25)):
        q = [A + u * (L * t) + w * (hgt * d * scale) for t, d in ((t0, d0), (t1, d0), (t1, d1), (t0, d1))]
        q = [p + n * (0.009 * side) for p in q]
        a.add(_face3(q, n * side), None, mat=Matrix.Identity(4), mat_index=mi)
    glint_mark(a, f0)


def _parab(hw, ap, n=12):
    """Parabolic arch line from (+hw, 0) over (0, ap) to (-hw, 0)."""
    return [(hw * (1 - 2 * k / n), ap * (1 - (1 - 2 * k / n) ** 2)) for k in range(n + 1)]


def _ell(hw, hh, n=PN):
    """Semi-ellipse from (+hw, 0) (port, HF +Y) over (0, hh) to (-hw, 0); (y, z)."""
    return [(hw * math.cos(math.pi * k / n), hh * math.sin(math.pi * k / n)) for k in range(n + 1)]


def _extrude(pts, z0, z1, cham=0.0, back=True):
    """bm_extrude with the caps triangulated AFTER a normal update. bm_extrude ear-clips its caps while the new faces
    still have zero normals, so a concave cap (a U-shaped arch band, the tube floor's bitten end) comes out wrong:
    the arch bands rendered as filled parabolas (Docs/Gotchas.md)."""
    pts = ccw(pts)
    n = len(pts)
    bm = bmesh.new()
    lo = [bm.verts.new((x, y, z0)) for x, y in pts]
    hi = [bm.verts.new((x, y, z1 - cham)) for x, y in pts]
    caps = [bm.faces.new(list(reversed(lo)))] if back else []
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    if cham > 0:
        top = [bm.verts.new((x, y, z1)) for x, y in offset_poly(pts, -cham)]
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((hi[i], hi[j], top[j], top[i]))
        caps.append(bm.faces.new(top))
    else:
        caps.append(bm.faces.new(hi))
    bm.normal_update()
    bmesh.ops.triangulate(bm, faces=caps, quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bm.normal_update()
    return bm


def _strip(o_, i_):
    """Flat quads between two matching polylines (z 0, facing +Z): chrome edge strips."""
    return bm_flat_polys([[o_[k], o_[k + 1], i_[k + 1], i_[k]] for k in range(len(o_) - 1)], 0.0)


def _rod(a, p0, p1, r, sw, n=6):
    """An open n-sided rod (no caps: the ends hide in nodes or the floor)."""
    m, L = along(p0, p1)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=False, cap_tris=False, segments=n, radius1=r, radius2=r, depth=L)
    a.add(bm, sw, mat=m, smooth_angle=70)


def _ray_tri(o, d, A, B, C):
    e1, e2 = B - A, C - A
    p = d.cross(e2)
    det = e1.dot(p)
    if abs(det) < 1e-12:
        return None
    s = o - A
    u = s.dot(p) / det
    q = s.cross(e1)
    v = d.dot(q) / det
    if u < -1e-6 or v < -1e-6 or u + v > 1 + 1e-6:
        return None
    t = e2.dot(q) / det
    return t if t > 0 else None


# ---------------------------------------------------------------- the geodesic (dome frame)
def _dome_geo():
    """3-frequency icosphere, pole up, cut below the equator at its second ring (105 triangles), the boundary snapped
    flat to the floor; r 15 at the floor, 12.75 high; turned so a symmetric bottom triangle faces +X (GATE 1)."""
    V = [Vector((0, 0, 1))]
    zr, rr = 1 / math.sqrt(5), 2 / math.sqrt(5)
    V += [Vector((rr * math.cos(2 * math.pi * k / 5), rr * math.sin(2 * math.pi * k / 5), zr)) for k in range(5)]
    V += [Vector((rr * math.cos(2 * math.pi * (k + .5) / 5), rr * math.sin(2 * math.pi * (k + .5) / 5), -zr)) for k in range(5)]
    V.append(Vector((0, 0, -1)))
    F = []
    for k in range(5):
        a_, b_, c_, d_ = 1 + k, 1 + (k + 1) % 5, 6 + k, 6 + (k + 1) % 5
        F += [(0, a_, b_), (a_, c_, b_), (b_, c_, d_), (c_, 11, d_)]
    N = 3
    pts = []

    def P(f, i, j):
        A, B, C = (V[x] for x in f)
        p = ((A * (N - i - j) + B * i + C * j) / N).normalized()
        for idx, q in enumerate(pts):
            if (q - p).length < 1e-6:
                return idx
        pts.append(p)
        return len(pts) - 1
    faces = []
    for f in F:
        for i in range(N):
            for j in range(N - i):
                faces.append((P(f, i, j), P(f, i + 1, j), P(f, i, j + 1)))
                if i + j < N - 1:
                    faces.append((P(f, i + 1, j), P(f, i + 1, j + 1), P(f, i, j + 1)))
    zb = min(p.z for p in pts if p.z > -0.2)
    faces = [f for f in faces if min(pts[i].z for i in f) >= zb - 1e-4]
    cnt = {}
    for f in faces:
        for e in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            k_ = tuple(sorted(e))
            cnt[k_] = cnt.get(k_, 0) + 1
    bnd = {i for e, c in cnt.items() if c == 1 for i in e}
    used = sorted({i for f in faces for i in f})
    remap = {old: new for new, old in enumerate(used)}
    sh = DOME_R / math.sqrt(1 - zb * zb)
    VD = []
    for old in used:
        p = pts[old]
        z = zb if old in bnd else p.z
        VD.append(Vector((p.x * sh, p.y * sh, (z - zb) / (1 - zb) * DOME_H)))
    FD = [tuple(remap[i] for i in f) for f in faces]
    base = {remap[i] for i in bnd}
    # turn: a type-A (shorter base) bottom triangle to azimuth 0
    ups = []
    for f in FD:
        b = [i for i in f if i in base]
        if len(b) == 2:
            mid = (VD[b[0]] + VD[b[1]]) / 2
            ups.append(((VD[b[0]] - VD[b[1]]).length, math.atan2(mid.y, mid.x)))
    lmin = min(l_ for l_, _ in ups)
    turn = min((g for l_, g in ups if l_ < lmin + 0.01), key=lambda g: abs(g - math.radians(36)))
    Rz = Matrix.Rotation(-turn, 4, 'Z')
    VD = [Rz @ v for v in VD]
    for v in VD:
        if abs(v.z) < 1e-9:
            v.z = 0.0
    out = []
    for f in FD:
        c = (VD[f[0]] + VD[f[1]] + VD[f[2]]) / 3
        n = (VD[f[1]] - VD[f[0]]).cross(VD[f[2]] - VD[f[0]])
        out.append(f if n.dot(c - Vector((0, 0, 0.3 * DOME_H))) > 0 else (f[0], f[2], f[1]))
    return VD, out, base


def _az(v):
    return math.degrees(math.atan2(v.y, v.x))


def _adiff(a_, b_):
    return abs((a_ - b_ + 180) % 360 - 180)


def _dome_setup():
    VD, FD, base = _dome_geo()
    DM['V'], DM['F'], DM['base'] = VD, FD, base
    up = {}
    for fi, f in enumerate(FD):
        b = [i for i in f if i in base]
        if len(b) == 2:
            up[fi] = (b, [i for i in f if i not in b][0])
    arch = {}
    for nm, az in ARCH_AZ.items():
        fi = min(up, key=lambda k: _adiff(_az((VD[up[k][0][0]] + VD[up[k][0][1]]) / 2), az))
        arch[nm] = fi
    g = arch['Gate']
    gb, gap = up[g]
    side = [fi for fi, f in enumerate(FD) if fi != g and gap in f and (gb[0] in f or gb[1] in f)]
    door = [g] + side
    near = {i for fi in door + list(arch.values()) for i in FD[fi]}
    cands = []
    for fi, f in enumerate(FD):
        c = sum((VD[i] for i in f), Vector()) / 3
        if fi in door or fi in arch.values() or near & set(f) or not 4.2 < c.z < 7.4:
            continue
        cands.append((_adiff(_az(c), PANE14_AZ), fi))
    p14 = min(cands)[1]
    # each arch's frame: origin = the base edge's middle, X = into the dome (the face's inward normal), Y along the
    # base, Z up the face (it leans out a few degrees)
    afr = {}
    for nm, fi in arch.items():
        (i0, i1), ia = up[fi]
        P0, P1, U = VD[i0], VD[i1], VD[ia]
        mb = (P0 + P1) / 2
        Y = (P1 - P0).normalized()
        Zt = (U - mb) - Y * (U - mb).dot(Y)
        Z = Zt.normalized()
        X = Y.cross(Z)
        if X.dot(-Vector((mb.x, mb.y, 0))) < 0:
            Y = -Y
            X = Y.cross(Z)
        afr[nm] = (_fr(mb, X, Y, Z), (P1 - P0).length / 2, Zt.length, U)
    lamps = [i for i, v in enumerate(VD) if 9.0 < v.z < 11.2]
    lamps.sort(key=lambda i: math.atan2(VD[i].y, VD[i].x) % (2 * math.pi))
    DM.update(up=up, arch=arch, door=door, p14=p14, afr=afr, lamps=lamps)
    # the door group in HF, for the tube's end
    DM['door_hf'] = [[VD[i] + DOME_C for i in FD[fi]] for fi in door]


def _door_x(y, z):
    """HF X where a ray along -X at (y, z) meets the dome's door faces (the tube's end)."""
    o = Vector((0.0, y, max(z, 0.002)))
    d = Vector((-1.0, 0.0, 0.0))
    best = None
    for A, B, C in DM['door_hf']:
        t = _ray_tri(o, d, A, B, C)
        if t is not None and (best is None or t < best):
            best = t
    if best is None:                                   # outside the group: the gate triangle's plane
        A, B, C = DM['door_hf'][0]
        n = (B - A).cross(C - A)
        best = (A - o).dot(n) / d.dot(n)
    return -best


# ---------------------------------------------------------------- 1. the dome: glass, ribs (+ door infill), cupola
def _glass():
    a = _dm('SM_Dome_Glass', 'Dome glass (brief Part C; plan "Under the dome"): the 3-frequency geodesic hemisphere, r 15 m at the floor, 12.75 m high (0.85), 105 triangles less the GATE 1 door group (3), the three arches (3) and PANE 14 (1): 98 panes, each two single-sided faces 12 mm apart (one seen from inside, one from outside), and the GATE 1 door group as glass round the tube\'s mouth (hw 2.4, 3.3 high). One slot: M_Windshield_Glass (unlit; glints by vertex alpha AND UV0 U 0.75, panes alpha 0 / U 0.25; import with vertex colours Replace). Pivot = the dome floor centre (dome frame: place at world (0, 3200, 35), yaw -90). Translucency sort priority 0 (the gangway is 1). UCX: one thin convex hull per pane.')
    a.mats = [MAT_GLASS]
    EVA_GLASS.setdefault(a.name, [])
    VD, FD = DM['V'], DM['F']
    skip = set(DM['door']) | set(DM['arch'].values()) | {DM['p14']}
    n_pane = n_g = 0
    for fi, f in enumerate(FD):
        if fi in skip:
            continue
        P = [VD[i] for i in f]
        c = sum(P, Vector()) / 3
        n = _pane(a, P, c - Vector((0, 0, 0.3 * DOME_H)))
        n_pane += 1
        e = max(((0, 1, 2), (1, 2, 0), (2, 0, 1)), key=lambda t: (P[t[0]].z + P[t[1]].z))    # the upper edge
        if fi % 3 == 0:
            _glint_strips(a, P[e[0]], P[e[1]], P[e[2]], n, -1)
            n_g += 1
        if fi % 4 == 1:
            _glint_strips(a, P[e[1]], P[e[0]], P[e[2]], n, 1)
            n_g += 1
    # the GATE 1 door group: glass round the tube's mouth (a 12 mm slab, so seen from both sides like the panes)
    hole = [(-T_HW, -0.6), (T_HW, -0.6)] + [(T_HW * math.cos(math.pi * k / 16), T_HH * math.sin(math.pi * k / 16)) for k in range(17)]
    for fi in DM['door']:
        P = [VD[i] for i in FD[fi]]
        n = _nrm(P, sum(P, Vector()) / 3 - Vector((0, 0, 0.3 * DOME_H)))
        cut = _extrude(hole, 11.0, 19.0)
        bmesh.ops.transform(cut, matrix=FACE['+X'], verts=cut.verts)
        a.add(bool_cut(_infill_slab(P, n, 0.006), [cut]), None, mat=Matrix.Identity(4))
    DM['panes'] = (n_pane, n_g)


def _infill_slab(P, n, t=0.04):
    """Closed prism over a triangle, t each side of its plane."""
    bm = bmesh.new()
    lo = [bm.verts.new(p - n * t) for p in P]
    hi = [bm.verts.new(p + n * t) for p in P]
    bm.faces.new(lo); bm.faces.new(hi)
    for i in range(3):
        j = (i + 1) % 3
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def _ribs():
    a = _dm('SM_Dome_Ribs', 'Dome ribs (brief Part C): a Chrome Trim tube r 7.5 cm (6 sides, open ends) on every edge of the geodesic, Panel Slate nodes r 20 cm at the 61 vertices; the floor ring stops at the GATE 1 doorway and the two edges that cross the tube\'s mouth are cut back to it. Panel Slate infill (8 cm) in the three arch triangles (round a parabolic opening 3.85 wide x 3.13 high, under SM_Dome_Arch\'s band). Ten chrome drop rods from the nodes at 9.8 and 10.6 m down to Z 7.6, where the sputnik lamps hang (sockets Lamp_1..10). Pivot = the dome floor centre (dome frame). No collision (SM_Dome_Glass carries the shell\'s hulls, SM_Dome_Arch / the shutters the openings).', nocol=True)
    VD, FD = DM['V'], DM['F']
    door = set(DM['door'])
    edges = {}
    for fi, f in enumerate(FD):
        for e in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            edges.setdefault(tuple(sorted(e)), set()).add(fi)

    def in_mouth(p):
        return p.x > 12.0 and p.z > -0.01 and (p.y / (T_HW + 0.12)) ** 2 + (p.z / (T_HH + 0.12)) ** 2 < 1.0
    n_rod = 0
    for (i, j), fs in edges.items():
        A, B = VD[i], VD[j]
        if fs & door:
            S = 40
            keep, run = [], None
            for s in range(S + 1):
                p = A.lerp(B, s / S)
                if not in_mouth(p):
                    run = (run[0], s) if run else (s, s)
                elif run:
                    keep.append(run); run = None
            if run:
                keep.append(run)
            segs = [(A.lerp(B, s0 / S), A.lerp(B, s1 / S)) for s0, s1 in keep if (s1 - s0) / S * (B - A).length > 0.15]
        else:
            segs = [(A, B)]
        for p0, p1 in segs:
            _rod(a, p0, p1, 0.075, 'ChromeTrim')
            n_rod += 1
    for v in VD:
        a.add(bm_sphere(0.20, 6, 3), 'PanelSlate', mat=T(*v))
    # slate infill round the arch openings (the GATE 1 door group's infill is glass, in SM_Dome_Glass)
    hw_m, ap_m = AR_HW + BAND / 2, AR_AP + BAND / 2
    ahole = [(-hw_m, -0.6), (hw_m, -0.6)] + _parab(hw_m, ap_m, 16)
    for nm in ('Lounge', 'Concourse', 'Cargo'):
        fi = DM['arch'][nm]
        P = [VD[i] for i in FD[fi]]
        n = _nrm(P, sum(P, Vector()) / 3 - Vector((0, 0, 0.3 * DOME_H)))
        cut = _extrude(ahole, -0.5, 0.5)
        bmesh.ops.transform(cut, matrix=DM['afr'][nm][0] @ FACE['+X'], verts=cut.verts)
        a.add(bool_cut(_infill_slab(P, n), [cut]), 'PanelSlate', mat=Matrix.Identity(4))
    for k, i in enumerate(DM['lamps']):
        v = VD[i]
        _rod(a, v - Vector((0, 0, 0.15)), Vector((v.x, v.y, LAMP_HANG)), 0.02, 'ChromeTrim', n=5)
        a.socket(f'Lamp_{k + 1}', mat=T(v.x, v.y, LAMP_HANG) @ R(0, 0, math.degrees(math.atan2(-v.y, -v.x))))
    DM['rods'] = n_rod


def _cupola():
    a = _dm('SM_Dome_Cupola', 'Dome cupola (brief Part C): a Panel Slate ten-sided drum r 1.7 m on the dome\'s crown (Z 12.4-13.35) with a chrome band, a slate cone cap to Z 14.0, the Shuttle Orange spire (four-sided, 9 m, to Z 23.0) and the Starlight starburst (a Starlight_Glow ball r 0.5 and fourteen glow spikes, the station\'s beacon on the approach) at Z 23.6. Slot 0 on MI_Palette_Lamp (only the starburst is a glow cell). Pivot = the dome floor centre (dome frame). Socket Beacon (the starburst centre). No collision.', nocol=True)
    a.add(bm_cyl(1.7, 0.95, 10), 'PanelSlate', mat=T(0, 0, 12.875))
    a.add(bm_cyl(1.76, 0.10, 10), 'ChromeTrim', mat=T(0, 0, 13.40))
    a.add(bm_cyl(1.76, 0.55, 10, r2=0.45), 'PanelSlate', mat=T(0, 0, 13.725))
    a.add(bm_cyl(0.45, 9.0, 4, r2=0.08), 'ShuttleOrange', mat=T(0, 0, 18.5) @ R(0, 0, 45))
    SB = T(0, 0, 23.6)
    a.add(bm_sphere(0.5, 12, 6), 'Starlight_Glow', mat=SB)
    dirs = [Vector(d) for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))]
    dirs += [Vector((sx, sy, sz)).normalized() for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    for k, d in enumerate(dirs):
        L = 1.7 if k < 6 else 1.1
        if k == 5:
            continue                                   # not down into the spire
        m, _ = along(d * 0.35, d * (0.35 + L))
        a.add(bm_cyl(0.13, L, 4, r2=0.01), 'Starlight_Glow', mat=T(0, 0, 23.6) @ m)
    a.socket('Beacon', mat=SB)


def _floor():
    a = _dm('SM_Dome_Floor', 'Dome floor (brief Part C): a 30 cm slab r 15 m (48 sides), top at Z 0 = the deck: Hull Cream terrazzo (Station Panel, Regolith, Walnut and a few orange chips), the Cabin Teal ring r 6-8.5 m with eight Shuttle Orange boomerangs on it, a Station Panel rim r 14.3-15. Pivot = the dome floor centre (dome frame). Sockets: Chair_1..10 (egg chairs, +X = the way the sitter faces: out to the view), Arch_Gate / Arch_Lounge / Arch_Concourse / Arch_Cargo (the arch kit, +X into the dome, Z up the face), Look_Board (the pylon\'s N board, facing it), Look_Pane14 (facing PANE 14). UCX: one convex hull (the slab).')
    n = 48
    for r0, r1, sw in ((15.0, 14.3, 'StationPanel'), (14.3, 8.5, 'HullCream'), (8.5, 6.0, 'CabinTeal'), (6.0, 0.0, 'HullCream')):
        a.add(lathe_wind([(r0, 0.0), (r1, 0.0)], n), sw)
    a.add(lathe_wind([(15.0, -0.30), (15.0, 0.0)], n), 'StationPanel', smooth_angle=30)
    a.add(lathe_wind([(0.0, -0.30), (15.0, -0.30)], n), 'PanelSlate')
    boom = [(-0.85, -0.05), (-0.10, 0.30), (0.0, 0.34), (0.10, 0.30), (0.85, -0.05), (0.72, -0.16), (0.0, 0.12), (-0.72, -0.16)]
    for k in range(8):
        g = 2 * math.pi * (k + 0.5) / 8
        a.add(bm_flat_tri([boom], 0.003), 'ShuttleOrange',
              mat=T(7.25 * math.cos(g), 7.25 * math.sin(g), 0) @ R(0, 0, math.degrees(g) + 90 + 34))
    rnd = random.Random(14)
    chips = 0
    while chips < 140:
        r_ = math.sqrt(rnd.uniform(1.3 ** 2, 14.2 ** 2))
        if 5.9 < r_ < 8.6:
            continue
        g = rnd.uniform(0, 2 * math.pi)
        s = rnd.uniform(0.05, 0.10)
        tri = [(s * math.cos(t + rnd.uniform(-0.3, 0.3)), s * math.sin(t + rnd.uniform(-0.3, 0.3))) for t in (0, 2.1, 4.2)]
        sw = rnd.choice(('StationPanel', 'StationPanel', 'Regolith', 'Regolith', 'WalnutVeneer', 'ShuttleOrange'))
        a.add(bm_flat_tri([tri], 0.002), sw, mat=T(r_ * math.cos(g), r_ * math.sin(g), 0) @ R(0, 0, rnd.uniform(0, 360)))
        chips += 1
    a.col_hull([Vector((15.0 * math.cos(2 * math.pi * k / 24), 15.0 * math.sin(2 * math.pi * k / 24), z)) for k in range(24)
                for z in (-0.30, 0.0)])
    for k, az in enumerate(CHAIR_AZ):
        g = math.radians(az)
        a.socket(f'Chair_{k + 1}', mat=T(CHAIR_R * math.cos(g), CHAIR_R * math.sin(g), 0) @ R(0, 0, az))
    for nm, (F, _, _, _) in DM['afr'].items():
        a.socket(f'Arch_{nm}', mat=F)
    a.socket('Look_Board', mat=T(4.5, 0, 0) @ R(0, 0, 180))
    c = sum((DM['V'][i] for i in DM['F'][DM['p14']]), Vector()) / 3
    g = math.atan2(c.y, c.x)
    a.socket('Look_Pane14', mat=T(9.0 * math.cos(g), 9.0 * math.sin(g), 0) @ R(0, 0, math.degrees(g)))


def _pane14():
    a = _dm('SM_Dome_Pane14', 'PANE 14 ON BACKORDER (brief Part C, the one gag): the dome triangle nearest azimuth 150 deg (port, far side) in the second row, plywood instead of glass. Inside: painted night (Deep Space Glass) with Starlight stars and a too-cheerful Sunset Haze planet (orange ring, an Ink smile), two strips of Hull Cream tape, a chrome plaque PANE 14 ON BACKORDER / THANK YOU FOR YOUR PATIENCE on the lower edge. Outside: bare plywood (Walnut Veneer) with a tape X. Pivot = the dome floor centre (dome frame). UCX: one hull. Over the brief\'s 20 tris: the stars, planet and the plaque text are geometry (no texture).')
    VD, FD = DM['V'], DM['F']
    P = [VD[i] for i in FD[DM['p14']]]
    c = sum(P, Vector()) / 3
    n = _nrm(P, c - Vector((0, 0, 0.3 * DOME_H)))                 # outward
    Pi = [p + (c - p).normalized() * 0.07 for p in P]          # inset inside the ribs
    a.add(_infill_slab(Pi, n, 0.012), 'WalnutVeneer', mat=Matrix.Identity(4))
    up = Vector((0, 0, 1)) - n * n.z
    up.normalize()
    rt = up.cross(-n)                                          # the reader inside faces +n: right = up x (toward reader)
    F = _fr(c - n * 0.0125, rt, up, -n)                        # drawing frame on the painted face, z toward the room
    Fi = F.inverted()
    tri2 = [(Fi @ p).to_2d() for p in Pi]
    a.add(bm_flat_tri([[tuple(t) for t in tri2]], 0.0005), 'DeepSpaceGlass', mat=F)

    def inside(x, y, m=0.25):
        for i in range(3):
            A, B = tri2[i], tri2[(i + 1) % 3]
            C = tri2[(i + 2) % 3]
            e = B - A
            s = e.x * (y - A.y) - e.y * (x - A.x)
            sc = e.x * (C.y - A.y) - e.y * (C.x - A.x)
            if s * sc < 0 or abs(s) / e.length < m:
                return False
        return True
    ymin = min(t.y for t in tri2)
    ys_ = sorted(t.y for t in tri2)
    down = ys_[2] - ys_[1] < ys_[1] - ys_[0]            # a flat edge on top, the apex at the bottom
    la, lb, lc = ((tri2[1] - tri2[2]).length, (tri2[2] - tri2[0]).length, (tri2[0] - tri2[1]).length)
    inc = (tri2[0] * la + tri2[1] * lb + tri2[2] * lc) / (la + lb + lc)     # the incentre: the planet's spot
    plaque_y = (ys_[2] - 0.45) if down else (ymin + 0.45)                  # the plaque by the triangle's flat edge
    pcx, pcy = inc.x, inc.y + (-0.25 if down else 0.25)
    rnd = random.Random(1414)
    stars = 0
    while stars < 16:
        x, y = rnd.uniform(-3.2, 3.2), rnd.uniform(ymin, 2.6)
        if not inside(x, y, 0.3) or (x - pcx) ** 2 + (y - pcy) ** 2 < 1.4 ** 2 or \
                (abs(x) < 1.5 and abs(y - plaque_y) < 0.4):
            continue
        s = rnd.uniform(0.06, 0.12)
        star = [((s if k % 2 == 0 else s * 0.35) * math.cos(math.pi * k / 4), (s if k % 2 == 0 else s * 0.35) * math.sin(math.pi * k / 4)) for k in range(8)]
        a.add(bm_flat_tri([star], 0.001), 'Starlight', mat=F @ T(x, y, 0))
        stars += 1
    PL = F @ T(pcx, pcy, 0)
    a.add(bm_disc(0.80, 16), 'SunsetHaze', mat=PL @ T(0, 0, 0.0015))
    ring_o = [(1.25 * math.cos(math.pi * k / 10), 0.30 * math.sin(math.pi * k / 10)) for k in range(11)]
    ring_i = [(1.02 * math.cos(math.pi * k / 10), 0.20 * math.sin(math.pi * k / 10)) for k in range(11)]
    a.add(bm_band([(-x, -y) for x, y in ring_o], [(-x, -y) for x, y in ring_i], 0.0020, 0.0025), 'ShuttleOrange', mat=PL @ R(0, 0, 14))
    for ex in (-0.25, 0.25):
        a.add(bm_disc(0.07, 8), 'Ink', mat=PL @ T(ex, 0.22, 0.0025))
    sm_o = [(0.42 * math.cos(math.radians(a_)), 0.42 * math.sin(math.radians(a_))) for a_ in range(200, 341, 20)]
    sm_i = [(0.34 * math.cos(math.radians(a_)), 0.34 * math.sin(math.radians(a_))) for a_ in range(200, 341, 20)]
    a.add(bm_band(sm_o, sm_i, 0.0020, 0.0025), 'Ink', mat=PL)
    # tape: a strip across each sloping seam, as if the plywood were taped in
    for i in range(3):
        A, B = tri2[i], tri2[(i + 1) % 3]
        if abs(A.y - B.y) < 0.5:
            continue
        m_ = (A + B) / 2
        m_ = m_ + (inc - m_).normalized() * 0.12
        ang = math.degrees(math.atan2(B.y - A.y, B.x - A.x)) + 90
        a.add(bm_flat_polys([rect(-0.28, -0.05, 0.28, 0.05)], 0.003), 'HullCream', mat=F @ T(m_.x, m_.y, 0) @ R(0, 0, ang))
    PQ = F @ T(0.0, plaque_y, 0)
    a.add(_extrude(rrect(2.70, 0.50, 0.05, 2), 0.0, 0.012, cham=0.004), 'ChromeTrim', mat=PQ)
    text(a, 'PANE 14 ON BACKORDER', 0.13, 'Ink', PQ, 0, 0.09, 0.016, max_w=2.5, res=1)
    text(a, 'THANK YOU FOR YOUR PATIENCE', 0.075, 'Ink', PQ, 0, -0.13, 0.016, max_w=2.5, res=1)
    # outside: a tape X on the plywood
    Fo = _fr(c + n * 0.0125, -rt, up, n)
    for d in (-1, 1):
        a.add(bm_flat_polys([rot2(rect(-1.1, -0.06, 1.1, 0.06), 40 * d)], 0.002), 'HullCream', mat=Fo)
    a.col_hull([p + n * d for p in Pi for d in (-0.03, 0.03)])
    DM['p14c'] = c


# ---------------------------------------------------------------- 2. the info pylon
BOARD_HALF, BOARD_Z, BOARD_H = 0.95, 2.70, 0.70


def _pylon():
    a = _dm('SM_Dome_InfoPylon', 'Info pylon (brief Part C): a Walnut Veneer octagon plinth r 1.2 (Z 0-0.95, slate kick, chrome band), a chrome column r 0.2 to Z 5.85, the four-faced flip board 1.9 x 1.9 x 0.7 (Z 2.35-3.05, Panel Slate box, chrome rims): on each face 3 rows x 26 Ink flap cards (6 cm pitch, 10 cm tall, row pitch 11 cm = AFlipBoard\'s defaults) with a slate hinge line, a Hull Cream header band (Z +0.19..+0.34 over the middle row) with GOPHER SPACELINES in Ink 9.5 cm caps, read from GATE 1, and an orange foot stripe; four chrome PA horns under the board; the atom on top (Shuttle Orange nucleus r 0.42 at Z 6.25, three chrome orbits 2.7 x 1.1 m, three chrome electrons). Never lit. Pivot = the dome floor centre (dome frame; it stands at the dome centre). Sockets Board_N / _E / _S / _W (UE +X / +Y / -X / -Y: the middle row\'s centre on the card fronts, +X out of the face, +Z up) and Board_<F>_Row1..3 (top to bottom), Horn (under the board, +X = N). UCX: the plinth (hull), the column, the board box.')
    a.add(bm_cyl(1.24, 0.08, 8), 'PanelSlate', mat=T(0, 0, 0.04) @ R(0, 0, 22.5))
    a.add(bm_cyl(1.20, 0.87, 8), 'WalnutVeneer', mat=T(0, 0, 0.08 + 0.435) @ R(0, 0, 22.5))
    a.add(bm_cyl(1.225, 0.05, 8), 'ChromeTrim', mat=T(0, 0, 0.975) @ R(0, 0, 22.5))
    a.add(bm_cyl(0.20, 4.85, 8), 'ChromeTrim', mat=T(0, 0, 1.0 + 2.425))
    zb0, zb1 = BOARD_Z - BOARD_H / 2, BOARD_Z + BOARD_H / 2
    a.add(bm_box(2 * BOARD_HALF, 2 * BOARD_HALF, BOARD_H), 'PanelSlate', mat=T(0, 0, BOARD_Z))
    for z in (zb0 - 0.02, zb1 + 0.02):
        a.add(bm_box(2 * BOARD_HALF + 0.06, 2 * BOARD_HALF + 0.06, 0.04), 'ChromeTrim', mat=T(0, 0, z))
    a.add(bm_cyl(0.75, 0.25, 8, r2=0.22), 'PanelSlate', mat=T(0, 0, zb1 + 0.165) @ R(0, 0, 22.5))
    faces = (('N', Vector((1, 0, 0))), ('E', Vector((0, -1, 0))), ('S', Vector((-1, 0, 0))), ('W', Vector((0, 1, 0))))
    Z = Vector((0, 0, 1))
    for nm, d in faces:
        o = d * BOARD_HALF + Z * BOARD_Z
        F = _fr(o, Z.cross(d), Z, d)                           # drawing: x = the reader's right, y up, z out
        cards = []
        for row in range(3):
            y = 0.11 * (1 - row)
            for col in range(26):
                x = -0.78 + 0.06 * (col + 0.5)
                cards.append(rect(x - 0.027, y - 0.05, x + 0.027, y + 0.05))
        a.add(bm_flat_polys(cards, 0.004), 'Ink', mat=F)
        for row in range(3):
            y = 0.11 * (1 - row)
            a.add(bm_flat_polys([rect(-0.78, y - 0.003, 0.78, y + 0.003)], 0.0045), 'PanelSlate', mat=F)
        # Review 6 option: a cream header band over the rows, read from GATE 1 at 15 m (the rows' sockets don't move)
        a.add(bm_flat_polys([rect(-0.90, 0.185, 0.90, 0.335)], 0.003), 'HullCream', mat=F)
        text(a, 'GOPHER SPACELINES', 0.095, 'Ink', F, 0, 0.26, 0.006, max_w=1.72, res=1, bold=0.002)
        a.add(bm_flat_polys([rect(-0.92, -0.31, 0.92, -0.28)], 0.003), 'ShuttleOrange', mat=F)
        S_ = _fr(o + d * 0.004, d, Z.cross(d), Z)
        a.socket(f'Board_{nm}', mat=S_)
        for row in range(3):
            a.socket(f'Board_{nm}_Row{row + 1}', mat=T(0, 0, 0.11 * (1 - row)) @ S_)
    for k in range(4):
        g = math.radians(45 + 90 * k)
        dv = Vector((math.cos(g), math.sin(g), -0.30)).normalized()
        base = Vector((0.25 * math.cos(g), 0.25 * math.sin(g), zb0 - 0.18))
        _rod(a, Vector((0.15 * math.cos(g), 0.15 * math.sin(g), zb0 - 0.02)), base, 0.02, 'ChromeTrim', n=4)
        m, _ = along(base, base + dv * 0.34)
        a.add(bm_cyl(0.035, 0.34, 8, r2=0.13), 'ChromeTrim', mat=m)
    a.socket('Horn', mat=T(0, 0, zb0 - 0.2))
    AT = T(0, 0, 6.25)
    a.add(bm_sphere(0.42, 12, 6), 'ShuttleOrange', mat=AT)
    for k in range(3):
        O = AT @ R(0, 0, 60 * k) @ R(68, 0, 0) @ M(scale=(1.0, 0.40, 1.0))
        a.add(bm_torus(1.35, 0.045, 28, 5), 'ChromeTrim', mat=O)
        e = O @ Vector((1.35 * math.cos(math.radians(40 + 110 * k)), 1.35 * math.sin(math.radians(40 + 110 * k)), 0))
        a.add(bm_sphere(0.09, 8, 4), 'ChromeTrim', mat=T(*e))
    a.col_hull([Vector((1.24 * math.cos(math.radians(22.5 + 45 * k)), 1.24 * math.sin(math.radians(22.5 + 45 * k)), z))
                for k in range(8) for z in (0.0, 1.0)])
    a.col((0.4, 0.4, 4.85), (0, 0, 3.425))
    a.col((2 * BOARD_HALF, 2 * BOARD_HALF, BOARD_H + 0.08), (0, 0, BOARD_Z))


# ---------------------------------------------------------------- 3. egg chairs, sputnik lamp
def _egg(sw):
    a = _dm(f'SM_Dome_EggChair_{sw.replace("ShuttleOrange", "Orange").replace("CabinTeal", "Teal")}',
            f'Egg chair (brief Part C): a {sw} egg shell (0.62 x 0.62 x 0.80, centre Z 0.95) open to +X from the seat up, Hull Cream lining and a rolled rim, a Hull Cream seat cushion (Z 0.45-0.55), a chrome stem and a domed chrome foot r 0.38. Pivot = the floor under the stem, +X = the way the sitter faces (out to the view). Socket Sit (the cushion top, +X forward). UCX: the seat block and the back of the shell (two boxes); the opening is free.')
    U, Vn = 12, 8
    C = Vector((0, 0, 0.95))
    RX, RZ = 0.62, 0.80

    def pt(i, j, s=1.0):                      # i ring (0 = bottom pole .. Vn = top pole), j segment
        th = math.pi * i / Vn - math.pi / 2
        ph = 2 * math.pi * j / U
        return C + Vector((RX * s * math.cos(th) * math.cos(ph), RX * s * math.cos(th) * math.sin(ph), RZ * s * math.sin(th)))

    def kept(i, j):
        th = math.pi * (i + 0.5) / Vn - math.pi / 2
        ph = 2 * math.pi * (j + 0.5) / U
        dx, dz = math.cos(th) * math.cos(ph), math.sin(th)
        return not (dx > 0.28 and -0.45 < dz < 0.93)
    outer, inner = bmesh.new(), bmesh.new()
    for bm_, s, flip in ((outer, 1.0, False), (inner, 0.93, True)):
        vc = {}

        def vtx(i, j, s=s, bm_=bm_, vc=vc):
            k_ = (i, 0) if i in (0, Vn) else (i, j % U)
            if k_ not in vc:
                vc[k_] = bm_.verts.new(pt(i, j, s))
            return vc[k_]
        for i in range(Vn):
            for j in range(U):
                if not kept(i, j):
                    continue
                q = [vtx(i, j), vtx(i, j + 1), vtx(i + 1, j + 1), vtx(i + 1, j)]
                if i == 0:
                    q = [q[0], q[2], q[3]]
                elif i == Vn - 1:
                    q = q[:3]
                bm_.faces.new(q[::-1] if flip else q)
    a.add(outer, sw, mat=Matrix.Identity(4), smooth_angle=50)
    a.add(inner, 'HullCream', mat=Matrix.Identity(4), smooth_angle=50)
    rim = bmesh.new()                         # close the cut edge between the two skins
    for i in range(Vn):
        for j in range(U):
            if not kept(i, j):
                continue
            for (di, dj), (p_a, p_b) in (((0, 1), ((i, j + 1), (i + 1, j + 1))), ((0, -1), ((i + 1, j), (i, j))),
                                         ((1, 0), ((i + 1, j + 1), (i + 1, j))), ((-1, 0), ((i, j), (i, j + 1)))):
                ni, nj = i + di, (j + dj) % U
                if 0 <= ni < Vn and not kept(ni, nj):
                    A, B = pt(*p_a), pt(*p_b)
                    if (A - B).length < 1e-6:
                        continue
                    A2, B2 = pt(p_a[0], p_a[1], 0.93), pt(p_b[0], p_b[1], 0.93)
                    rim.faces.new([rim.verts.new(p) for p in (A, B, B2, A2)])
    rim.normal_update()
    oc = C + Vector((0.55, 0, 0.25))                 # the opening's middle: the rim faces it
    for f in rim.faces:
        if f.normal.dot(oc - f.calc_center_median()) < 0:
            f.normal_flip()
    rim.normal_update()
    a.add(rim, 'HullCream', mat=Matrix.Identity(4))
    a.add(bm_cyl(0.44, 0.10, 12), 'HullCream', mat=T(0.02, 0, 0.50))
    a.add(bm_cyl(0.05, 0.16, 6), 'ChromeTrim', mat=T(0, 0, 0.11))
    a.add(lathe_wind([(0.38, 0.0), (0.38, 0.012), (0.10, 0.035), (0.0, 0.04)], 12), 'ChromeTrim', smooth_angle=50)
    a.socket('Sit', mat=T(0.08, 0, 0.55))
    a.col((0.95, 0.95, 0.55), (0.0, 0, 0.275))
    a.col((0.30, 1.10, 1.10), (-0.42, 0, 1.0))


def _lamp():
    a = _dm('SM_Dome_SputnikLamp', 'Sputnik pendant lamp (brief Part C): a chrome canopy and a 0.9 m drop rod (the rest of the drop is a rod in SM_Dome_Ribs, from the rib node to Z 7.6), a Starlight_Glow globe r 0.24 and eight chrome spikes 0.55 m with glow tips. Slot 0 on MI_Palette_Lamp. Pivot = the hang point (SM_Dome_Ribs sockets Lamp_1..10). Socket Light (the globe centre) for the warm point light. No collision.', nocol=True)
    a.add(bm_cyl(0.10, 0.07, 8, r2=0.03), 'ChromeTrim', mat=T(0, 0, -0.035))
    _rod(a, Vector((0, 0, -0.05)), Vector((0, 0, -0.95)), 0.016, 'ChromeTrim', n=6)
    G = T(0, 0, -1.15)
    a.add(bm_sphere(0.24, 10, 6), 'Starlight_Glow', mat=G)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                d = Vector((sx, sy, sz * 0.8)).normalized()
                m, _ = along(d * 0.2, d * 0.75)
                a.add(bm_cyl(0.012, 0.55, 4), 'ChromeTrim', mat=G @ m)
                a.add(bm_octa(0.035, 0.035, 0.035), 'Starlight_Glow', mat=G @ T(*(d * 0.77)))
    a.socket('Light', mat=G)


# ---------------------------------------------------------------- 4. the arch kit (frame: SM_Dome_Floor's Arch_* sockets)
DRAW = FACE['+X']                    # arch frame drawing: x = along the base (Y), y = up the face (Z), z = into the dome (X)


def _arch():
    a = _dm('SM_Dome_Arch', f'Dome arch (brief Part C): a Shuttle Orange parabolic band (inner {2 * AR_HW:.1f} m wide at the floor, apex {AR_AP:.2f}; band {BAND * 100:.0f} cm wide, {BAND_D * 100:.0f} deep, 5 cm proud outside the face and 25 inside) with chrome edge strips on its inner face, in one of the dome\'s symmetric bottom triangles (the slate infill round it is in SM_Dome_Ribs). Pivot = the base edge\'s middle on the floor (SM_Dome_Floor sockets Arch_Lounge / Arch_Concourse / Arch_Cargo; +X into the dome, Z up the face, which leans out about 5 deg). UCX: the two legs.')
    outer = _parab(AR_HW + BAND, AR_AP + BAND, 12)
    inner = _parab(AR_HW, AR_AP, 12)
    poly = outer + inner[::-1]
    a.add(_extrude(poly, -0.05, BAND_D - 0.05, cham=0.02), 'ShuttleOrange', mat=DRAW, smooth_angle=35)
    for o_, i_ in ((outer, _parab(AR_HW + BAND - 0.03, AR_AP + BAND - 0.03, 12)), (_parab(AR_HW + 0.03, AR_AP + 0.03, 12), inner)):
        a.add(_strip(o_, i_), 'ChromeTrim', mat=DRAW @ T(0, 0, BAND_D - 0.048))
    for s in (-1, 1):
        a.col((BAND_D, BAND, 1.6), (BAND_D / 2 - 0.05, s * (AR_HW + BAND / 2), 0.8))


def _arch_sign(nm, lines, zc=3.43):
    a = _dm(f'SM_Dome_ArchSign_{nm}', f'Arch sign plate ({nm}): a Hull Cream plate 2.4 x 0.5 with a Shuttle Orange border on two chrome brackets over the arch\'s apex, 30 cm into the dome, Ink letters: {" / ".join(lines)}; Panel Slate back. Pivot = the arch\'s (SM_Dome_Floor socket Arch_{nm}). No collision.', nocol=True)
    PF = DRAW @ T(0, zc, 0.30)
    a.add(_extrude(rrect(2.48, 0.58, 0.08, 2), -0.05, -0.01), 'ShuttleOrange', mat=PF)
    a.add(_extrude(rrect(2.40, 0.50, 0.06, 2), -0.04, 0.0), 'HullCream', mat=PF)
    a.add(bm_flat_polys([rrect(2.46, 0.56, 0.08, 2)], 0.0), 'PanelSlate', mat=PF @ T(0, 0, -0.0505) @ R(0, 180, 0))
    for s in (-0.8, 0.8):
        a.add(bm_box(0.06, 0.06, 0.32), 'ChromeTrim', mat=DRAW @ T(s, zc - 0.20, 0.15))
    if len(lines) == 1:
        text(a, lines[0], 0.20, 'Ink', PF, 0, 0, 0.002, max_w=2.2, res=1)
    else:
        text(a, lines[0], 0.15, 'Ink', PF, 0, 0.10, 0.002, max_w=2.2, res=1)
        text(a, lines[1], 0.15, 'Ink', PF, 0, -0.12, 0.002, max_w=2.2, res=1)


def _shutter(nm, note, deco):
    a = _dm(f'SM_Dome_Shutter_{nm}' if nm != 'Lounge' else 'SM_Dome_ArchBack_Lounge', note)
    base = _parab(AR_HW + 0.05, AR_AP + 0.05, 16)
    if nm == 'Lounge':
        a.add(_extrude(base, 0.0, 0.05), 'PanelSlate', mat=DRAW)
    else:
        a.add(_extrude(base, 0.0, 0.05), 'StationPanel', mat=DRAW)
        for k in range(1, 14):
            y = 0.22 * k
            if y > AR_AP - 0.15:
                break
            hw = (AR_HW + 0.05) * math.sqrt(max(0.0, 1 - y / (AR_AP + 0.05))) - 0.04
            a.add(bm_flat_polys([rect(-hw, y - 0.012, hw, y + 0.012)], 0.0505), 'PanelSlate', mat=DRAW)
        a.add(bm_box(2 * AR_HW + 0.06, 0.08, 0.10), 'ChromeTrim', mat=DRAW @ T(0, 0.05, 0.06))
        a.add(bm_box(0.30, 0.05, 0.05), 'Ink', mat=DRAW @ T(0, 0.14, 0.11))
    deco(a)
    a.col((0.12, 2 * AR_HW, AR_AP * 0.8), (0.04, 0, AR_AP * 0.4))


def _deco_soon(a):
    F = DRAW @ T(0, 1.55, 0.052)
    a.add(bm_flat_polys([rrect(2.6, 0.95, 0.10, 2)], 0.0), 'HullCream', mat=F)
    a.add(bm_flat_polys([rect(-1.25, -0.46, 1.25, -0.40)], 0.003), 'ShuttleOrange', mat=F)
    text(a, 'OPENING', 0.30, 'ShuttleOrange', F, 0, 0.17, 0.003, max_w=2.3, res=1, bold=0.006)
    text(a, 'SOON!', 0.30, 'Ink', F, 0, -0.20, 0.003, max_w=2.3, res=1, bold=0.006)


def _deco_customs(a):
    F = DRAW @ T(0, 1.45, 0.052)
    a.add(bm_flat_polys([rrect(1.9, 1.0, 0.04, 1)], 0.0), 'StationPanel', mat=F @ R(0, 0, -4))
    a.add(bm_flat_polys([rrect(1.82, 0.92, 0.04, 1)], 0.003), 'HullCream', mat=F @ R(0, 0, -4))
    text(a, 'CARGO & CUSTOMS', 0.13, 'Ink', F @ R(0, 0, -4), 0, 0.30, 0.006, max_w=1.7, res=1)
    text(a, 'ALL FREIGHT VIA', 0.08, 'Ink', F @ R(0, 0, -4), 0, 0.10, 0.006, max_w=1.7, res=1)
    text(a, 'YOUR OWN CARGO DOOR', 0.08, 'Ink', F @ R(0, 0, -4), 0, -0.04, 0.006, max_w=1.7, res=1)
    S = F @ T(0.05, -0.36, 0.009) @ R(0, 0, 12)
    o_, i_ = rrect(1.30, 0.42, 0.06, 2), rrect(1.18, 0.30, 0.03, 2)
    a.add(bm_band(o_ + o_[:1], i_ + i_[:1], 0.0, 0.0005), 'ShuttleOrange', mat=S)          # Review 6 D1: company
    text(a, 'CLOSED', 0.20, 'ShuttleOrange', S, 0, 0, 0.0005, max_w=1.1, res=1, bold=0.004)  # orange, not red


def _deco_lounge(a):
    F = DRAW @ T(0, 1.35, 0.052)
    g = math.radians(ARCH_AZ['Lounge'])
    F_, _, _, _ = DM['afr']['Lounge']
    to_gate = (F_.inverted() @ Vector((15.0, 0, 1.5))).y        # the gate along the arch's Y (reader's right = +Y)
    s = 1 if to_gate > 0 else -1
    arrow = [(-0.85, -0.14), (0.35, -0.14), (0.35, -0.34), (0.85, 0.0), (0.35, 0.34), (0.35, 0.14), (-0.85, 0.14)]
    a.add(bm_flat_tri([[(s * x, y) for x, y in arrow]], 0.0), 'HullCream', mat=F @ T(0, 0.45, 0))
    text(a, "GIBBY'S STARVIEW LOUNGE", 0.11, 'Starlight', F, 0, -0.05, 0.001, max_w=2.6, res=1)
    text(a, 'BACK THROUGH GATE 1, THEN LEFT', 0.075, 'Starlight', F, 0, -0.24, 0.001, max_w=2.4, res=1)
    a.add(bm_flat_polys([rect(-1.2, 0.95, 1.2, 1.0)], 0.0), 'ShuttleOrange', mat=F)


# ---------------------------------------------------------------- 5. the gangway (HF)
def _vault():
    a = _dm('SM_Gangway_Vault', 'Gangway vault (brief Part C; T1 layout): a glass semi-ellipse half width 4.10, 5.20 high over the berth deck from world Y -185 (just behind the gantry) to the far rail (Y 605), chrome hoops (r 8 cm) at Y -185 / 165 / 465 / 605, Panel Slate mullions along every facet joint (12 facets a side), and the end wall at the far rail: glass between the vault and the tube\'s mouth. The lounge bay (Y -185..165, port) has no glass below Z 3.68 (the lounge\'s archway and blade sign stand there): a slate apron from the glass edge down to the lounge\'s roof edge instead, and its first hoop stops at that edge. Slot 0 MI_Palette, slot 1 M_Windshield_Glass (two faces per pane; glints by vertex alpha and UV0). HF build, pivot = the HF origin (the ship exterior transform). Translucency sort priority 1. UCX: one thin hull per pane.')
    a.mats = [MAT, MAT_GLASS]
    EVA_GLASS.setdefault(a.name, [])
    prof = _ell(V_HW, V_HH)
    bays = list(zip(V_HOOPS, V_HOOPS[1:]))
    for b, (x0, x1) in enumerate(bays):
        for k in range(PN):
            if b == 0 and k < LOUNGE_K:
                continue
            (ya, za), (yb, zb) = prof[k], prof[k + 1]
            q = [Vector((x0, ya, za)), Vector((x1, ya, za)), Vector((x1, yb, zb)), Vector((x0, yb, zb))]
            out = Vector((0, (ya + yb) / 2, (za + zb) / 2))
            n = _pane(a, q, out, mi=1, off=0.005)
            if k in (4, 8) and b > 0:
                _glint_strips(a, q[0] + (q[3] - q[0]) * 0.25, q[1] + (q[2] - q[1]) * 0.25, q[3], n, -1, mi=1, scale=1.6)
            if k in (5, 9):
                _glint_strips(a, q[0] + (q[3] - q[0]) * 0.2, q[1] + (q[2] - q[1]) * 0.2, q[3], n, 1, mi=1, scale=1.6)
    # the end wall at the far rail: glass between the vault and the tube's mouth
    tp = _ell(T_HW, T_HH)
    for k in range(PN):
        q = [Vector((RAIL_X, *prof[k])), Vector((RAIL_X, *prof[k + 1])), Vector((RAIL_X, *tp[k + 1])), Vector((RAIL_X, *tp[k]))]
        _pane(a, q, Vector((1, 0, 0)), mi=1, off=0.005)
    # mullions along the facet joints
    for b, (x0, x1) in enumerate(bays):
        for k in range(PN + 1):
            if b == 0 and k < LOUNGE_K:
                continue
            y, z = prof[k]
            t = Vector((0, -math.sin(math.pi * k / PN) * V_HW, math.cos(math.pi * k / PN) * V_HH)).normalized()
            nn = Vector((0, y / V_HW ** 2, z / V_HH ** 2)).normalized()
            m = _fr(Vector((0.5 * (x0 + x1), y, max(z, 0.04))), Vector((1, 0, 0)), t, nn)
            a.add(bm_box(abs(x1 - x0), 0.09, 0.07), 'PanelSlate', mat=m)
    # hoops (the first stops at the lounge cut) and their feet
    for h, x in enumerate(V_HOOPS):
        ks = range(LOUNGE_K, PN + 1) if h == 0 else range(PN + 1)
        a.add(tube3d([Vector((x, *prof[k])) for k in ks], 0.08, 8), 'ChromeTrim', smooth_angle=50)
        for k in (0, PN):
            if h == 0 and k == 0:
                continue
            a.add(bm_box(0.30, 0.30, 0.04), 'PanelSlate', mat=T(x, prof[k][0] * 0.98, 0.02))
    # the lounge apron (Panel Slate, 6 cm): from the glass edge (z 3.62) down to the lounge roof's edge (z 3.33, y 4.25)
    ye, ze = prof[LOUNGE_K]
    apron = [(ye, ze - 0.06), (4.25, 3.33), (4.25, 3.27), (ye, ze - 0.12)]
    a.add(_extrude(apron, V_HOOPS[1], V_HOOPS[0]), 'PanelSlate', mat=FACE['+X'])
    DM['apron'] = (ye, ze)


def _tube():
    a = _dm('SM_Gangway_Tube', 'Gangway tube (T1 layout: the dome slid back to world Y 3200, a straight glass tube from GATE 1 into it): a glass semi-ellipse half width 2.40, 3.30 high from the far rail (world Y 605) to the dome\'s GATE 1 door faces (each facet ends on them), chrome hoops at Y 605 / 905 / 1205 / 1505, a Shuttle Orange gasket ring where it meets the dome; the floor: a 10 cm Station Panel slab 4.0 wide (world X -200..200) from the rail to the dome floor\'s edge (r 15, so the two never overlap), a Cabin Teal runner with three orange chevrons toward the dome; chrome handrails at Z 1.0 on posts. Slot 0 MI_Palette, slot 1 M_Windshield_Glass. HF build, pivot = the HF origin. Translucency sort priority 1. UCX: the floor (hull), one thin hull per pane.')
    a.mats = [MAT, MAT_GLASS]
    EVA_GLASS.setdefault(a.name, [])
    prof = _ell(T_HW, T_HH)
    ends = [_door_x(y, z) for y, z in prof]
    DM['tube_end'] = ends
    xs = list(T_HOOPS)
    for b in range(len(xs)):
        for k in range(PN):
            (ya, za), (yb, zb) = prof[k], prof[k + 1]
            x0 = xs[b]
            xa1 = xs[b + 1] if b + 1 < len(xs) else ends[k]
            xb1 = xs[b + 1] if b + 1 < len(xs) else ends[k + 1]
            q = [Vector((x0, ya, za)), Vector((xa1, ya, za)), Vector((xb1, yb, zb)), Vector((x0, yb, zb))]
            n = _pane(a, q, Vector((0, (ya + yb) / 2, (za + zb) / 2)), mi=1, off=0.005)
            if k in (4, 8) and b in (0, 2):
                _glint_strips(a, q[0] + (q[3] - q[0]) * 0.25, q[1] + (q[2] - q[1]) * 0.25, q[3], n, -1, mi=1, scale=1.4)
            if k == 6 and b in (1, 3):
                _glint_strips(a, q[0] + (q[3] - q[0]) * 0.2, q[1] + (q[2] - q[1]) * 0.2, q[3], n, 1, mi=1, scale=1.4)
    for x in xs:
        a.add(tube3d([Vector((x, *p)) for p in prof], 0.07, 8), 'ChromeTrim', smooth_angle=50)
    # gasket on the dome's door faces
    po = _ell(T_HW + 0.22, T_HH + 0.22)
    E = [Vector((ends[k], *prof[k])) for k in range(PN + 1)]
    O = [Vector((_door_x(*po[k]), *po[k])) for k in range(PN + 1)]
    gk = bmesh.new()
    rings = [[gk.verts.new(p) for p in (E[k] + Vector((-0.06, 0, 0)), E[k] + Vector((0.06, 0, 0)),
                                        O[k] + Vector((0.06, 0, 0)), O[k] + Vector((-0.06, 0, 0)))] for k in range(PN + 1)]
    for k in range(PN):
        A_, B_ = rings[k], rings[k + 1]
        for j in range(4):
            gk.faces.new((A_[j], A_[(j + 1) % 4], B_[(j + 1) % 4], B_[j]))
    gk.faces.new(rings[0]); gk.faces.new(rings[-1][::-1])
    bmesh.ops.recalc_face_normals(gk, faces=gk.faces)
    a.add(gk, 'ShuttleOrange', mat=Matrix.Identity(4), smooth_angle=60)
    # floor: from the rail's far face to the dome floor's edge
    x_start = RAIL_X - 0.05
    arc = [(DOME_C.x + math.sqrt(DOME_R ** 2 - y * y), y) for y in [2.0 - 4.0 * k / 8 for k in range(9)]]
    poly = [(x_start, -2.0), (x_start, 2.0)] + [(x, y) for x, y in arc]
    a.add(_extrude(poly, -0.10, 0.0), 'StationPanel', smooth_angle=30)
    arc_r = [(DOME_C.x + math.sqrt(DOME_R ** 2 - y * y) - 0.06, y) for y in [1.3 - 2.6 * k / 6 for k in range(7)]]
    a.add(bm_flat_tri([[(x_start - 0.15, -1.3), (x_start - 0.15, 1.3)] + arc_r], 0.002), 'CabinTeal')
    chev = [(0.0, 0.0), (0.45, 0.55), (0.30, 0.55), (-0.15, 0.0), (0.30, -0.55), (0.45, -0.55)]
    for x in (-13.0, -16.0, -19.0):
        a.add(bm_flat_tri([chev], 0.003), 'ShuttleOrange', mat=T(x, 0, 0))
    x_end = DOME_C.x + math.sqrt(DOME_R ** 2 - 4.0) - 0.15
    for s in (-1, 1):
        y = s * 2.02
        a.add(tube3d([Vector((x_start - 0.05, y, 1.0)), Vector((x_end, y, 1.0))], 0.025, 6), 'ChromeTrim')
        nposts = 8
        for i in range(nposts):
            x = x_start - 0.15 + (x_end - x_start + 0.15) * i / (nposts - 1)
            a.add(bm_cyl(0.018, 1.0, 6), 'ChromeTrim', mat=T(x, y, 0.5))
    a.col_hull([Vector((x, y, z)) for x, y in poly for z in (-0.10, 0.0)])


def _gate1():
    a = _dm('SM_Gangway_Gate1', f'GATE 1 (brief Part C; T1: the far rail\'s middle 4 m): a Shuttle Orange parabolic arch in the far rail (world Y 605), inner {2 * G1_HW:.1f} m wide at the deck (between T1\'s rail ends at X +-200), apex {G1_AP:.2f}, band 25 x 30 deep, chrome edge strips on both faces; the GATE 1 plate (Hull Cream, orange border, Ink letters, both faces) standing on the apex (Z 3.24-3.56, under the raised AR_Sign_Board); a chrome threshold plate with two Ink stripes across the deck. HF build, pivot = the HF origin. UCX: the two legs.')
    D = T(RAIL_X, 0, 0) @ DRAW
    outer = _parab(G1_HW + BAND, G1_AP + BAND, 12)
    inner = _parab(G1_HW, G1_AP, 12)
    a.add(_extrude(outer + inner[::-1], -0.15, 0.15, cham=0.02), 'ShuttleOrange', mat=D, smooth_angle=35)
    for Fz in (D @ T(0, 0, 0.152), D @ T(0, 0, -0.152) @ M(scale=(1, 1, -1))):
        for o_, i_ in ((outer, _parab(G1_HW + BAND - 0.03, G1_AP + BAND - 0.03, 12)), (_parab(G1_HW + 0.03, G1_AP + 0.03, 12), inner)):
            a.add(_strip(o_, i_), 'ChromeTrim', mat=Fz)
    zc = G1_AP + BAND + 0.16
    for Fc in (T(RAIL_X, 0, zc) @ FACE['+X'], T(RAIL_X, 0, zc) @ FACE['-X']):
        a.add(_extrude(rrect(1.36, 0.36, 0.06, 2), 0.0, 0.04, back=False), 'ShuttleOrange', mat=Fc)
        a.add(_extrude(rrect(1.26, 0.27, 0.05, 2), 0.04, 0.046, back=False), 'HullCream', mat=Fc)
        text(a, 'GATE 1', 0.18, 'Ink', Fc, 0, 0, 0.048, max_w=1.1, res=1)
    a.add(bm_box(0.26, 2 * G1_HW, 0.006), 'ChromeTrim', mat=T(RAIL_X, 0, 0.003))
    for s in (-1, 1):
        a.add(bm_box(0.04, 2 * G1_HW, 0.002), 'Ink', mat=T(RAIL_X + s * 0.08, 0, 0.007))
        a.col((0.30, BAND, 2.0), (RAIL_X, s * (G1_HW + BAND / 2), 1.0))


def _backboard():
    tz = (DOCK_CAM_Z if 'DOCK_CAM_Z' in globals() else 342.0) / 100
    bx = (BOARD_X if 'BOARD_X' in globals() else -172.0) / 100 - 1.0
    a = _dm('SM_Dock_Backboard', f'DOCK camera backboard (plan "The DOCK camera rule"; brief Part C): a Panel Slate disc r 1.2 (12 sides, 5 cm) 1 m behind the standoff target board (front face HF X {bx * 100:.0f}, world Y {-bx * 100 - 400:.0f}; centre on the camera axis, Z {tz * 100:.0f}), on two slate struts to the gantry beam, so the target always has a dark field. HF build, pivot = the HF origin: place it with the berth (it moves with DK_Depot_Berth in the Destination layer). No collision.', nocol=True)
    a.add(bm_cyl(1.2, 0.05, 12), 'PanelSlate', mat=T(bx - 0.025, 0, tz) @ R(0, 90, 0) @ R(0, 0, 15))
    for s in (-0.3, 0.3):
        p0, p1 = Vector((bx, s, tz + 1.10)), Vector(((GANTRY_X if 'GANTRY_X' in globals() else -190.0) / 100 - 0.12, s, tz + 1.10))
        m, L = along(p0, p1)
        a.add(bm_box(0.05, 0.05, L), 'PanelSlate', mat=m)
    DM['bb'] = (bx, tz)


def _farmodel():
    a = _dm('SM_Depot_FarModel', 'Gibby\'s Orbital Depot, the station body under the dome terminal (brief Part C "SM_Depot_FarModel update"; it replaces SM_Depot_Station, whose saucer sat where the tube now runs): the Googie saucer the dome stands on (centre under the dome, HF (-36, 0); rim r 15.6 just under the dome floor slab: Station Panel deck ring, chrome rim band, Panel Slate underside to Z -5.4 with 30 Signal Blue lit windows below the rim), a slate stalk to a Hull Cream lower pod (r 2.8, orange band, three orange fins), the pier truss from the berth\'s pier stub (HF (-280, 0, -155) cm) under the deck and the tube to the saucer, and the tilted chrome sign pylon on the starboard rim with the GIBBY\'S / ORBITAL DEPOT boomerang facing the approach and the ship (both sides). With the dome kit (Destination copies) it is the approach model; the spire\'s starburst is SM_Dome_Cupola\'s. Slot 0 on MI_Palette_Lamp (only the windows are glow cells). HF build, pivot = the HF origin (Destination layer, no collision).', nocol=True)
    C = DOME_C
    RS = 15.6
    a.add(lathe_wind([(RS, -0.32), (14.8, -0.32)], 48), 'StationPanel', mat=T(*C))
    a.add(lathe_wind([(RS + 0.05, -0.80), (RS + 0.05, -0.32)], 48), 'ChromeTrim', mat=T(*C), smooth_angle=30)
    und = lathe_wind([(RS + 0.05, -0.80), (12.5, -2.5), (6.0, -4.7), (2.2, -5.4), (0.0, -5.45)], 48)
    bm_outward(und, (0, 0, 0.0))
    a.add(und, 'PanelSlate', mat=T(*C), smooth_angle=25)
    for k in range(30):
        g = 2 * math.pi * (k + 0.5) / 30
        rr, zf = RS + 0.05 - 0.15 * 3.15, -0.80 - 0.15 * 1.7          # 15 % down the underside's first slope
        nn = Vector((math.cos(g) * 0.475, math.sin(g) * 0.475, -0.88)).normalized()
        tg = Vector((-math.sin(g), math.cos(g), 0))
        Fw = _fr(C + Vector((rr * math.cos(g), rr * math.sin(g), zf)) + nn * 0.01, tg, nn.cross(tg), nn)
        a.add(_extrude(rrect(0.70, 0.26, 0.09, 2), 0.0, 0.05, back=False), 'SignalBlue_Glow', mat=Fw)
    a.add(bm_cyl(2.0, 3.8, 12, r2=1.4), 'PanelSlate', mat=T(C.x, C.y, -5.3 - 1.9))
    a.add(bm_sphere(2.8, 16, 8), 'HullCream', mat=T(C.x, C.y, -10.9))
    a.add(lathe_wind([(2.83, -0.25), (2.83, 0.25)], 16), 'ShuttleOrange', mat=T(C.x, C.y, -10.9))
    for k in range(3):
        g = 90 + 120 * k
        a.add(bm_prism([(2.2, 0.0), (4.4, -1.8), (4.4, -2.8), (2.2, -1.6)], -0.08, 0.08), 'ShuttleOrange',
              mat=T(C.x, C.y, -9.8) @ R(0, 0, g) @ R(90, 0, 0))
    # the pier truss: berth stub -> saucer rim, under the deck and the tube
    p0, p1 = Vector((-2.80, 0, -1.55)), Vector((C.x + RS - 0.6, 0, -1.3))
    d = p1 - p0
    rails = [p0 + Vector((0, sy * 0.55, sz * 0.40)) for sy in (-1, 1) for sz in (-1, 1)]
    for rp in rails:
        a.add(tube3d([rp, rp + d], 0.07, 6), 'PanelSlate')
    nb = 9
    for i in range(nb + 1):
        x = p0 + d * (i / nb)
        for (y0, z0), (y1, z1) in (((-0.55, -0.4), (0.55, -0.4)), ((-0.55, 0.4), (0.55, 0.4)), ((-0.55, -0.4), (-0.55, 0.4)), ((0.55, -0.4), (0.55, 0.4))):
            a.add(tube3d([x + Vector((0, y0, z0)), x + Vector((0, y1, z1))], 0.04, 4), 'ChromeTrim')
        if i < nb:
            x2 = p0 + d * ((i + 1) / nb)
            for sy in (-0.55, 0.55):
                a.add(tube3d([x + Vector((0, sy, -0.4)), x2 + Vector((0, sy, 0.4))], 0.035, 4), 'ChromeTrim')
    # sign pylon on the starboard rim, tilted out 8 deg, the boomerang facing +X (the approach) and -X
    g = math.radians(-40)
    base = C + Vector(((RS - 0.5) * math.cos(g), (RS - 0.5) * math.sin(g), -0.32))
    tilt = Vector((math.cos(g) * math.sin(math.radians(8)), math.sin(g) * math.sin(math.radians(8)), math.cos(math.radians(8))))
    top = base + tilt * 14.0
    a.add(tube3d([base, top], 0.28, 8), 'ChromeTrim')
    a.add(bm_cyl(0.6, 0.3, 8), 'PanelSlate', mat=T(*(base + Vector((0, 0, 0.15)))))
    SG = T(*(base + tilt * 11.0))
    sign_out = [(-3.2, 0.9), (2.6, 1.45), (3.4, 0.3), (2.6, -1.0), (-3.2, -0.6), (-2.6, 0.15)]
    sign_in = offset_poly(ccw(sign_out), -0.16)
    a.add(_extrude(ccw(sign_out), -0.12, 0.12, cham=0.03), 'ShuttleOrange', mat=SG @ FACE['+X'])
    for sd, Fc in ((1, FACE['+X']), (-1, FACE['-X'])):
        Fs = SG @ T(sd * 0.125, 0, 0) @ Fc
        a.add(bm_flat_polys([sign_in if sd > 0 else [(-x, y) for x, y in sign_in]]), 'HullCream', mat=SG @ T(sd * 0.121, 0, 0) @ Fc)
        text(a, "GIBBY'S", 0.70, 'Ink', Fs, -0.15 * sd, 0.62, 0.002, max_w=4.6, res=2)
        text(a, 'ORBITAL DEPOT', 0.50, 'Ink', Fs, -0.10 * sd, -0.30, 0.002, max_w=5.0, res=2)
    DM['sign'] = top


def dome_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Dome'
    _dome_setup()
    _glass()
    _ribs()
    _cupola()
    _floor()
    _pane14()
    _pylon()
    _egg('ShuttleOrange')
    _egg('CabinTeal')
    _lamp()
    _arch()
    _arch_sign('Gate', ['GATE 1', 'TO YOUR SHIP'], 3.62)
    _arch_sign('Lounge', ["GIBBY'S", 'STARVIEW LOUNGE'])
    _arch_sign('Concourse', ['CONCOURSE B', 'ATTRACTIONS'])
    _arch_sign('Cargo', ['CARGO & CUSTOMS'])
    _shutter('OpeningSoon', 'Roll-down shutter, CONCOURSE B (brief Part C): a Station Panel shutter filling the arch\'s opening (5 cm into the dome from the face) with slate slat lines every 22 cm, a chrome bottom bar and an Ink handle, and a Hull Cream banner OPENING (orange) / SOON! (Ink). Pivot = the arch\'s (socket Arch_Concourse). UCX: one box over the opening.', _deco_soon)
    _shutter('Customs', 'Roll-down shutter, CARGO & CUSTOMS (brief Part C: a shutter and a stamped sign): the same shutter with a cream notice CARGO & CUSTOMS / ALL FREIGHT VIA / YOUR OWN CARGO DOOR and a crooked Shuttle Orange CLOSED stamp under it (art Review 6 D1: red is danger only). Pivot = the arch\'s (socket Arch_Cargo). UCX: one box over the opening.', _deco_customs)
    _shutter('Lounge', 'The STARVIEW LOUNGE arch\'s back panel (brief Part C: a signpost pointing back to the lounge, which is off the gangway): a Panel Slate panel filling the opening with a Hull Cream arrow toward GATE 1, GIBBY\'S STARVIEW LOUNGE / BACK THROUGH GATE 1, THEN LEFT in Starlight, an orange stripe. Pivot = the arch\'s (socket Arch_Lounge). UCX: one box over the opening.', _deco_lounge)
    _vault()
    _tube()
    _gate1()
    _backboard()
    _farmodel()
    SECTION = keep


def dome_post_build():
    for nm, b in DM_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'DOME TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  UCX {len(a.ucx)}  bounds X {min(xs):.2f}..'
              f'{max(xs):.2f} Y {min(ys):.2f}..{max(ys):.2f} Z {min(zs):.2f}..{max(zs):.2f} m (Blender, own pivot)')
        for sn, sm in a.sockets:
            e = sm.to_euler()
            print(f'DOME SOCKET {nm}.{sn}: UE loc {_ued(sm.translation)}  UE rot (roll {math.degrees(e.x):.0f}, pitch '
                  f'{-math.degrees(e.y):.0f}, yaw {-math.degrees(e.z):.0f})')
    VD, FD = DM['V'], DM['F']
    print(f'DOME GEO: {len(FD)} faces, {len(VD)} vertices, {len(DM["base"])} on the floor; panes {DM["panes"][0]} '
          f'(glint sets {DM["panes"][1]}); rib rods {DM["rods"]}; lamps {len(DM["lamps"])} at Z '
          f'{sorted({round(VD[i].z, 2) for i in DM["lamps"]})}; PANE 14 face {DM["p14"]} centroid {tuple(round(c, 2) for c in DM["p14c"])}')
    for nm, (F, hb, h, U) in DM['afr'].items():
        Fi = F.inverted()
        worst = 9.0
        for s in range(1, 40):
            z = (AR_AP + BAND) * s / 40
            w_band = (AR_HW + BAND) * math.sqrt(max(0, 1 - z / (AR_AP + BAND)))
            w_tri = hb * (1 - z / h)
            worst = min(worst, w_tri - w_band)
        az = math.degrees(math.atan2(F.translation.y, F.translation.x))
        print(f'DOME ARCH {nm}: azimuth {az:.1f}, base {2 * hb:.2f} m, height up the face {h:.2f}, lean '
              f'{math.degrees(math.acos(max(-1, min(1, F.col[2].z)))):.1f} deg; band clears the triangle by {worst * 100:.0f} cm'
              + (' (the tube mouth, not the band, at the gate)' if nm == 'Gate' else ''))
    e = DM['tube_end']
    print(f'DOME TUBE end on the door faces: HF X {min(e):.2f}..{max(e):.2f} (world Y {-max(e) * 100 - 400:.0f}..'
          f'{-min(e) * 100 - 400:.0f}); T1 TUBE_END world Y 1714')
    ye, ze = DM['apron']
    print(f'DOME LOUNGE cut: vault bay 1 port glass from y {ye:.2f} z {ze:.2f} up; the lounge blade sign (y 3.0-4.1, '
          f'z >= 3.6) and archway lintel (z 3.22) stay outside the glass')
    print(f'DOME BACKBOARD front face HF X {DM["bb"][0]:.2f} (world Y {-DM["bb"][0] * 100 - 400:.0f}), centre Z {DM["bb"][1]:.2f}')


# ================================================================ previews (render-hidden) and the review sheets
def dome_previews():
    global DM_C
    DM_C = bpy.data.collections.new('PreviewDome')
    scene.collection.children.link(DM_C)
    DM_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, DM_Y0, 0)
    D = B @ T(*DOME_C)
    DM['B'], DM['D'] = B, D
    place_exterior(B)
    for nm in ('SM_Depot_Berth', 'SM_Lounge_Shell_Exterior', 'SM_Lounge_Archway', 'SM_Lounge_Corridor'):
        if nm in ASSETS:
            (inst_lamp if nm == 'SM_Lounge_Archway' else inst)(nm, B)
    # the berth deck (8 x 10 m, top Z 0) and its rails (stand-ins: the level's AR_Berth_Deck and AR_Rail_*)
    parts = [(bm_box(10.0, 8.0, 0.4), 'StationPanel', B @ T(-5.0, 0, -0.2))]
    for x0, x1, y in ((-0.0, -10.0, -3.95), (-1.9, -0.0, 3.95), (-5.55, -10.0, 3.95)):
        parts.append((bm_box(abs(x1 - x0), 0.1, 1.0), 'ShuttleOrange', B @ T((x0 + x1) / 2, y, 0.5)))
    for y0, y1 in ((-4.0, -2.25), (2.25, 4.0)):
        parts.append((bm_box(0.1, y1 - y0, 1.0), 'ShuttleOrange', B @ T(RAIL_X, (y0 + y1) / 2, 0.5)))
    pv_mesh('pv_dm_deck', parts)
    for nm in ('SM_Gangway_Vault', 'SM_Gangway_Tube', 'SM_Gangway_Gate1', 'SM_Dock_Backboard'):
        inst(nm, B)
    inst_lamp('SM_Depot_FarModel', B)
    for nm in ('SM_Dome_Glass', 'SM_Dome_Ribs', 'SM_Dome_Floor', 'SM_Dome_Pane14', 'SM_Dome_InfoPylon'):
        inst(nm, D)
    inst_lamp('SM_Dome_Cupola', D)
    for k in range(len(CHAIR_AZ)):
        inst('SM_Dome_EggChair_Orange' if k % 2 == 0 else 'SM_Dome_EggChair_Teal', D @ sk('SM_Dome_Floor', f'Chair_{k + 1}'))
    for nm, extra in (('Gate', None), ('Lounge', 'SM_Dome_ArchBack_Lounge'), ('Concourse', 'SM_Dome_Shutter_OpeningSoon'),
                      ('Cargo', 'SM_Dome_Shutter_Customs')):
        S_ = D @ sk('SM_Dome_Floor', f'Arch_{nm}')
        if nm != 'Gate':
            inst('SM_Dome_Arch', S_)
            inst(extra, S_)
        inst(f'SM_Dome_ArchSign_{nm}', S_)
    lamps = []
    for k in range(len(DM['lamps'])):
        S_ = D @ sk('SM_Dome_Ribs', f'Lamp_{k + 1}')
        inst_lamp('SM_Dome_SputnikLamp', S_)
        lamps.append(S_ @ sk('SM_Dome_SputnikLamp', 'Light'))
    if 'SM_Origin_Earth' in ASSETS:               # T1's Depot backdrop: world (9000, 14200, -2300), scale 6
        o = inst('SM_Origin_Earth', B @ T(-(14200 + 400) / 100, -90.0, (-2300 - 35) / 100) @ M(scale=(6, 6, 6)))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        DM_C.objects.link(o)
    for i, L_ in enumerate(lamps):
        ld = bpy.data.lights.new(f'DomeLamp{i}', 'POINT'); ld.energy = 600; ld.color = (1.0, 0.70, 0.36); ld.shadow_soft_size = 0.3
        lo = bpy.data.objects.new(ld.name, ld); DM_C.objects.link(lo); lo.location = L_.translation


def dome_renders():
    if os.environ.get('DOME_NORENDER'):
        return
    DM_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(40), 0, math.radians(150)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end = 3000.0
    cam_d.clip_start = 0.1
    ks = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if ks is not None:
        scene.eevee.taa_render_samples = 16
    B, D = DM['B'], DM['D']
    b = B.translation
    c = D.translation
    tiles = []

    def ts(loc, target, lens_=35, pre='_dma'):
        tiles.append(f'{pre}{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    ts(c + Vector((5.2, 1.6, 2.4)), c + Vector((0, 0, 2.75)), 35)                         # the pylon's N board
    ts(c + Vector((11, -5, 3.0)), c + Vector((0, 0, 4.0)), 30)                            # pylon and atom
    S1 = (D @ sk('SM_Dome_Floor', 'Chair_1')).translation
    S2 = (D @ sk('SM_Dome_Floor', 'Chair_2')).translation
    mid = (S1 + S2) / 2
    dm_ = Vector((mid.x - c.x, mid.y - c.y, 0)).normalized()
    ts(c + dm_ * 14.2 + Vector((0, 0, 3.2)), mid + Vector((0, 0, 0.5)), 20)               # two egg chairs, from the glass
    for nm in ('Concourse', 'Cargo', 'Lounge'):
        F = D @ sk('SM_Dome_Floor', f'Arch_{nm}')
        p = F.translation
        ts(p + F.col[0].to_3d() * 7.5 + Vector((0, 0, 1.6)), p + Vector((0, 0, 2.0)), 35)  # the arches
    ts(c + Vector((6.5, 2.5, 1.7)), c + Vector((14.8, 0, 2.0)), 30)                        # GATE 1's door from inside
    lp = (D @ sk('SM_Dome_Floor', 'Look_Pane14'))
    ts(lp.translation + Vector((0, 0, 1.7)), D @ (DM['p14c'] - Vector((0, 0, 0.9))), 30)   # PANE 14
    L1 = (D @ sk('SM_Dome_Ribs', 'Lamp_1')).translation
    ts(L1 + (c - L1).normalized() * 3.0 + Vector((0, 0, -1.6)), L1 + Vector((0, 0, -1.1)), 35)   # a sputnik lamp
    ts(c + Vector((22, -18, 20)), c + Vector((0, 0, 17.5)), 35)                            # cupola and spire
    ts(b + Vector((-4.5, 1.4, 1.7)), b + Vector((RAIL_X, 0, 1.9)), 30)                    # GATE 1 from the deck
    ts(b + Vector((-0.2, 1.7, DM['bb'][1] + 0.5)), b + Vector((-2.4, 0, DM['bb'][1])), 18)   # target board + backboard
    contact_sheet(tiles, 4, '53_Dome_Assets.png', '53_Dome_Assets_Gray.png')
    tiles.clear()
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    ts(b + Vector((30, -52, 30)), c + Vector((14, 0, 2)), 28, '_dml')                     # the exterior (concept angle)
    ts(b + Vector((-0.8, 0.6, 1.7)), b + Vector((-14, 0, 1.6)), 22, '_dml')                # from the rear door down the gangway
    ts(b + Vector((RAIL_X + 0.4, 0, 1.7)), c + Vector((0, 0, 2.6)), 22, '_dml')            # from GATE 1 into the dome
    ts(c + Vector((10.5, -3.5, 1.7)), c + Vector((-8, 6, 5.0)), 20, '_dml')                # inside: across to PANE 14
    ts(b + Vector((140, 25, 30)), c + Vector((0, 0, 6)), 40, '_dml')                       # the approach
    ts(b + Vector((-10, -70, 60)), c + Vector((6, 0, 0)), 28, '_dml')                      # aerial
    contact_sheet(tiles, 2, '54_Dome_Layout.png', '54_Dome_Layout_Gray.png')
    tiles.clear()
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    DM_C.hide_render = True
