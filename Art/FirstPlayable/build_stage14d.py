# ================================================================ MIXED RUNS 14d: oversize luggage
# Brief: Docs/Art/Brief_Stage14d_Oversize.md. exec'd by build_first_playable.py after build_stage14c.py, so every kit
# helper (Asset, merge, bm_text, bm_extrude, rrect, M, T, R, inst, pv_mesh, shot, contact_sheet, orient, tube3d,
# _ring_flat, badge_lite...) is in scope.
#   SM_Oversize_Tuba / _Clock / _Canoe (+ _Damaged each: same pivot, sockets and UCX), SM_Decal_OversizeTag.
# All: pivot at the bottom centre of the bounding box, +X along the length, +Z up, one MI_Palette slot.
# Rebuild: blender -b --factory-startup --python build_first_playable.py -- <out> --only Stage14d
#   (STAGE14D_NORENDER=1 skips 49_Stage14d_Items.png and 49_Stage14d_Tag.png).
import random

SX14D = -830.0                                  # the 14d studio (Blender X, m), clear of 14c's at -760
S14D = {}
S14D_C = None
S14D_BUDGET = {'SM_Oversize_Tuba': 1200, 'SM_Oversize_Tuba_Damaged': 1400,
               'SM_Oversize_Clock': 1600, 'SM_Oversize_Clock_Damaged': 1800,
               'SM_Oversize_Canoe': 1400, 'SM_Oversize_Canoe_Damaged': 1600,
               'SM_Decal_OversizeTag': 1500}
FLAT14 = 1                                      # smooth_angle for the crumples: every facet flat-shaded


def _s14d_asset(name, note, nocol=False):
    a = Asset(name, note, nocol=nocol)
    a.section = 'Stage14d'
    return a


def _shell(rings, closed=True):
    """Faces between consecutive rings (lists of points; a one-point ring is a pole). closed: the rings wrap."""
    bm = bmesh.new()
    RV = [[bm.verts.new(tuple(p)) for p in ring] for ring in rings]
    for A_, B_ in zip(RV, RV[1:]):
        if len(A_) == 1 and len(B_) == 1:
            continue
        n = max(len(A_), len(B_))
        ks = range(n) if closed else range(n - 1)
        for k in ks:
            k1 = (k + 1) % n
            if len(A_) == 1:
                bm.faces.new((A_[0], B_[k], B_[k1]))
            elif len(B_) == 1:
                bm.faces.new((A_[k], A_[k1], B_[0]))
            else:
                bm.faces.new((A_[k], A_[k1], B_[k1], B_[k]))
    return bm


def _split(bm, verts):
    """Move every face touching verts into a new bmesh (the flat-shaded crumple), remove them from bm."""
    bm.faces.index_update()
    idx = {f.index for f in bm.faces if any(v in verts for v in f.verts)}
    b2 = bm.copy()
    b2.faces.index_update()
    bmesh.ops.delete(b2, geom=[f for f in b2.faces if f.index not in idx], context='FACES')
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index in idx], context='FACES')
    return b2


def _dent(bm, centre, radius, depth, direction, seed, only=None):
    """Push verts within radius of centre along direction by up to depth (jittered), return the moved verts."""
    rnd = random.Random(seed)
    c, d = Vector(centre), Vector(direction).normalized()
    moved = set()
    for v in bm.verts:
        if only is not None and not only(v.co):
            continue
        r = (v.co - c).length
        if r < radius:
            k = 1.0 - r / radius
            v.co += d * depth * min(1.0, 1.4 * k) * (0.7 + 0.3 * rnd.random())
            moved.add(v)
    return moved


def _crater(bm, centre, radius, depth, inward, seed, keep=None, n_mid=7):
    """Cut the faces of bm whose centres lie within radius of centre (keep(face) -> True spares one) and fill the hole
    with a faceted pit: a centre vertex pushed in by depth along inward, n_mid crease verts about halfway out and in by
    35 to 65 % of depth, fanned to the hole's rim. Big flat facets that read from across the hold. Returns
    (patch bmesh, faces cut, patch tris); the patch shares the rim's positions, so the seam is closed."""
    rnd = random.Random(seed)
    c, d = Vector(centre), Vector(inward).normalized()
    hole = [f for f in bm.faces if (f.calc_center_median() - c).length < radius and not (keep and keep(f))]
    hs = set(hole)
    nbr = {}
    for f in hole:
        for e in f.edges:
            inside = sum(1 for lf in e.link_faces if lf in hs)
            if inside == 1:
                if len(e.link_faces) != 2:
                    raise RuntimeError('S14D crater touches an open edge of the shell')
                v0, v1 = e.verts
                nbr.setdefault(v0, []).append(v1)
                nbr.setdefault(v1, []).append(v0)
    if any(len(n) != 2 for n in nbr.values()):
        raise RuntimeError('S14D crater hole is not one simple loop')
    start = next(iter(nbr))
    loop, prev = [start], None
    while True:
        nx = [v for v in nbr[loop[-1]] if v is not prev][0]
        if nx is start:
            break
        prev = loop[-1]
        loop.append(nx)
    B = [v.co.copy() for v in loop]
    bmesh.ops.delete(bm, geom=hole, context='FACES')
    nb = len(B)
    P0 = c + d * depth
    js = [round(i * nb / n_mid) % nb for i in range(n_mid)]
    mids = [c.lerp(B[j], 0.5) + d * depth * (0.35 + 0.30 * rnd.random()) for j in js]
    pb = bmesh.new()
    vB = [pb.verts.new(p) for p in B]
    vM = [pb.verts.new(p) for p in mids]
    v0 = pb.verts.new(P0)
    for i in range(n_mid):
        i1 = (i + 1) % n_mid
        pb.faces.new((v0, vM[i], vM[i1]))
        k, k_end = js[i], js[i1] if i1 else nb
        while k < k_end:
            pb.faces.new((vM[i], vB[k % nb], vB[(k + 1) % nb]))
            k += 1
        pb.faces.new((vM[i], vB[k_end % nb], vM[i1]))
    return pb, len(hole), len(pb.faces)


def _add_dented(a, bm, sw, moved, **kw):
    """Add bm to the asset with the dented faces split off and flat-shaded."""
    flat = _split(bm, moved)
    nf = len(flat.faces)
    a.add(bm, sw, mat=Matrix.Identity(4), **kw)
    a.add(flat, sw, mat=Matrix.Identity(4), smooth_angle=FLAT14)
    return nf


def _text14(a, s, cap, sw, F, u, v, z, align='left', bold=0.0, res=2):
    """Text on frame F, baseline at v, left-aligned at u (or centred). Logs S14D LABEL."""
    b = bm_text(s, cap, None, res, bold)
    for q in b.verts:
        q.co.y += cap / 2
    xs = [q.co.x for q in b.verts]
    x0 = min(xs) if align == 'left' else (max(xs) + min(xs)) / 2
    tr = sum(len(f.verts) - 2 for f in b.faces)
    a.add(b, sw, mat=F @ T(u, v, z) @ T(-x0, 0, 0))
    S14D.setdefault('labels', []).append((a.name, s, cap, (max(xs) - min(xs)), tr))


def _ue(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


# ---------------------------------------------------------------- 1a. the tuba case (1.2 x 0.6 x 0.7)
TB_N = 16


def _tb_axis(x):
    """(H, W, zc) of the full section at x: the bell part X <= -0.05, a straight taper to the mouth (X +0.55)."""
    if x <= -0.05:
        return 0.35, 0.30, 0.35
    u = min(1.0, (x + 0.05) / 0.60)
    H, W = 0.35 - 0.22 * u, 0.30 - 0.19 * u
    return H, W, H + 0.03 * u


def _tb_stations():
    st = []
    for th in (0, 35, 60, 80):                                          # the bell end rounding, r 0.13 along X
        st.append((-0.47 - 0.13 * math.cos(math.radians(th)), math.sin(math.radians(th))))
    for x in (-0.47, -0.39, -0.31, -0.23, -0.15, -0.05, 0.25, 0.55):   # dense in the bell part (the belly crumple)
        st.append((x, 1.0))
    for ph in (60, 30, 0):                                              # the mouth cap, r 0.05
        st.append((0.55 + 0.05 * math.cos(math.radians(ph)), math.sin(math.radians(ph))))
    return st


def _tb_ring(x, s, n, k0, k1, phase=0.0):
    H, W, zc = _tb_axis(min(max(x, -0.47), 0.55))
    if s < 1e-6:
        return [Vector((x, 0.0, zc))]
    return [Vector((x, W * s * math.cos(phase + 2 * math.pi * k / n), zc + H * s * math.sin(phase + 2 * math.pi * k / n)))
            for k in range(k0, k1 + 1)]


def _tb_out(c):
    xc = min(max(c.x, -0.47), 0.55)
    return c - Vector((xc, 0.0, _tb_axis(xc)[2]))


def _tb_lift(x):
    """_Damaged: how far the lid springs up at x (0 from X -0.15, the full 6 cm from X -0.45 to the bell end)."""
    return 0.06 * min(1.0, max(0.0, (-0.15 - x) / 0.30))


def _tb_surf(x, phi):
    """A point on the full case section at x, angle phi (deg; 270 = the bottom, 180 = the -Y seam)."""
    H, W, zc = _tb_axis(x)
    return Vector((x, W * math.cos(math.radians(phi)), zc + H * math.sin(math.radians(phi))))


def _tb_build(damaged):
    nm = 'SM_Oversize_Tuba' + ('_Damaged' if damaged else '')
    a = _s14d_asset(nm, 'Mixed runs 14d (Brief_Stage14d_Oversize.md 1a): Mrs. Kowalski\'s tuba case, a black leatherette pear '
                    'on its side, 1.2 x 0.6 x 0.7 m, bell end at -X, Hull Cream seam piping, three chrome clasps on the -Y '
                    '(front) seam, a Hi-Vis handle on top at X -0.15. No feet: it rolls. Pivot = bottom centre, +X to the '
                    'mouthpiece end. One convex UCX (10 sides round). 25 kg, centre of mass 0.15 m toward the bell (physics).'
                    + (' DAMAGED (Review 1 fix A, reads at 4 m): a faceted belly crater about 40 cm across and 7 cm deep on '
                       'each side, the bell-end clasp sprung, the lid gapping 6 cm at the bell end over the chrome bell '
                       'rim, the handle bent 15 deg.' if damaged else ''))
    st = _tb_stations()
    up = [_tb_ring(x, s, TB_N, 0, TB_N // 2) for x, s in st]           # the lid: phi 0..180 (+Y over the top to -Y)
    lo = [_tb_ring(x, s, TB_N, TB_N // 2, TB_N) for x, s in st]        # the base: phi 180..360
    if damaged:                                                         # the lid springs up at the bell end
        for ring in up:
            for p in ring:
                p.z += _tb_lift(p.x)
    bu, bl = _shell(up, closed=False), _shell(lo, closed=False)
    orient(bu, _tb_out)
    orient(bl, _tb_out)
    if damaged:     # a crater on each upper flank of the bell (~40 cm, in 7 cm): up-facing facets catch the hold lights
        seam = lambda f: any(v.co.z - _tb_lift(v.co.x) < 0.36 for v in f.verts)   # spare the seam faces (open edge)
        info = []
        for x_, phi, seed in ((-0.27, 148.0, 14), (-0.25, 34.0, 15)):    # the front (-Y) and the back (+Y)
            cc = _tb_surf(x_, phi) + Vector((0, 0, _tb_lift(x_)))
            pb, cut, tr = _crater(bu, cc, 0.19, 0.07, -_tb_out(cc - Vector((0, 0, _tb_lift(x_)))), seed, keep=seam)
            orient(pb, lambda c: _tb_out(c - Vector((0, 0, _tb_lift(c.x)))))
            a.add(pb, 'Ink', mat=Matrix.Identity(4), smooth_angle=FLAT14)
            info.append((cut, tr))
        S14D['tuba_dent'] = info
    a.add(bu, 'Ink', mat=Matrix.Identity(4))
    a.add(bl, 'Ink', mat=Matrix.Identity(4))
    # seam piping: a 2 cm Hull Cream band round the seam, 5 mm proud, end to end
    side_r = [(x, s) for x, s in st]
    path = []
    for x, s in side_r:
        H, W, zc = _tb_axis(min(max(x, -0.47), 0.55))
        path.append(Vector((x, W * s, zc)))
    path = path + [Vector((p.x, -p.y, p.z)) for p in reversed(path[1:-1])]
    q = []
    m = len(path)
    for i in range(m):
        p0, p1 = path[i], path[(i + 1) % m]
        o0 = _tb_out(p0); o0.z = 0; o0 = o0.normalized() * 0.005
        o1 = _tb_out(p1); o1.z = 0; o1 = o1.normalized() * 0.005
        q.append([p0 + o0 + Vector((0, 0, -0.01)), p1 + o1 + Vector((0, 0, -0.01)),
                  p1 + o1 + Vector((0, 0, 0.01)), p0 + o0 + Vector((0, 0, 0.01))])
    pb = bm_tris(q)
    orient(pb, _tb_out)
    a.add(pb, 'HullCream', mat=Matrix.Identity(4))
    # three chunky clasps (6 x 4 cm) on the front (-Y) seam: a base plate under the seam, a hasp over it
    for i, x in enumerate((-0.42, -0.15, 0.18)):
        H, W, zc = _tb_axis(x)
        yaw = 0.0 if x <= -0.05 else math.degrees(math.atan(0.19 / 0.60))
        F = T(x, -(W + 0.007), zc) @ R(0, 0, yaw)
        a.add(bm_box(0.06, 0.016, 0.02), 'ChromeTrim', mat=F @ T(0, 0, -0.01))
        hasp = F @ T(0, 0, 0.002)
        if damaged and i == 0:
            hasp = T(0, 0, _tb_lift(x)) @ hasp @ R(70, 0, 0)                    # sprung: flipped out
        a.add(bm_box(0.05, 0.014, 0.022), 'ChromeTrim', mat=hasp @ T(0, 0, 0.011))
        a.add(bm_box(0.014, 0.018, 0.006), 'Ink', mat=hasp @ T(0, -0.001, 0.016))       # the catch slot
    # the handle: an arch 0.22 wide, 0.07 up, grip r 0.024, on chrome feet at X -0.26 and -0.04
    up_ = (lambda x: _tb_lift(x)) if damaged else (lambda x: 0.0)      # _Damaged: the handle rides up with the lid
    for x in (-0.26, -0.04):
        a.add(bm_box(0.04, 0.035, 0.03), 'ChromeTrim', (x, 0, 0.705 + up_(x)))
    arch = [(-0.26, 0, 0.71), (-0.255, 0, 0.745), (-0.232, 0, 0.768), (-0.15, 0, 0.775), (-0.068, 0, 0.768),
            (-0.045, 0, 0.745), (-0.04, 0, 0.71)]
    arch = [(x, y, z + up_(x)) for x, y, z in arch]
    bend = T(0, 0, 0.71) @ R(15 if damaged else 0, 0, 0) @ T(0, 0, -0.71)   # _Damaged: bent 15 deg toward the front
    a.add(tube3d(arch, 0.024, 8), 'HiVisYellow', mat=bend, smooth_angle=50)
    if damaged:
        lift = _tb_lift
        cap = [Vector((x, _tb_axis(min(max(x, -0.47), 0.55))[1] * s, 0.35)) for x, s in st if x <= -0.14]
        ring = cap + [Vector((p.x, -p.y, p.z)) for p in reversed(cap[1:])]
        cb = bm_tris([ring])
        orient(cb, lambda c: Vector((0, 0, 1)))
        a.add(cb, 'Ink', mat=T(0, 0, -0.0005))                          # the base's inside, seen in the gap
        cu = bm_tris([[Vector((p.x, p.y, p.z + lift(p.x))) for p in ring]])
        orient(cu, lambda c: Vector((0, 0, -1)))
        a.add(cu, 'Ink', mat=T(0, 0, 0.0005))                           # the lid's inside
        a.add(bm_torus(0.22, 0.015, 20, 4), 'ChromeTrim', mat=T(-0.36, 0, 0.375) @ R(0, 5, 0))   # the bell rim, up into the gap
    # sockets and collision (identical on both)
    a.socket('Grip', (-0.15, 0, 0.775))
    a.socket('Tag', (-0.15, -0.322, 0.33))      # under the middle clasp: a tag hung from the handle's foot would sink into the lid
    pts = []
    for x, s in st:
        pts += _tb_ring(x, s, 10, 0, 9, phase=-math.pi / 2)
    a.col_hull([tuple(p) for p in pts])
    return a


# ---------------------------------------------------------------- 1b. the grandfather clock (0.5 x 0.4 x 2.0)
def _ck_hands(a, F, hour, minute, z):
    for ang, ln, w in ((hour, 0.09, 0.016), (minute, 0.135, 0.011)):
        r_ = math.radians(90 - ang)
        d = Vector((math.cos(r_), math.sin(r_)))
        nrm = Vector((-d.y, d.x))
        p = [-d * 0.02 + nrm * w / 2, d * ln + nrm * w * 0.15, d * ln - nrm * w * 0.15, -d * 0.02 - nrm * w / 2]
        a.add(bm_flat_polys([[(v.x, v.y) for v in p]]), 'Ink', mat=F @ T(0, 0, z))
    a.add(bm_disc(0.012, 8), 'Ink', mat=F @ T(0, 0, z + 0.0003))


def _ck_build(damaged):
    nm = 'SM_Oversize_Clock' + ('_Damaged' if damaged else '')
    a = _s14d_asset(nm, 'Mixed runs 14d (Brief_Stage14d_Oversize.md 1b): Mrs. Kowalski\'s grandfather clock, a walnut tower '
                    '0.5 x 0.4 x 2.0 m: plinth, trunk with a round-topped pendulum window, a wider arched hood with a Hull '
                    'Cream face (no numerals) at 10:10, a chrome finial, Hi-Vis strap loops bolted on each side. The face '
                    'looks -Y (UE +Y). Pivot = bottom centre. Two UCX boxes (plinth + trunk, hood). 70 kg, centre of mass '
                    'Z 1.25 (physics).' + (' DAMAGED: a cracked face at 6:30, the pendulum door open 30 deg, the disc stuck '
                                            'to one side, a crumpled hood corner.' if damaged else ''))
    a.add(bm_extrude(rect(-0.22, -0.18, 0.22, 0.18), 0.0, 0.22, cham=0.02), 'WalnutVeneer')          # plinth
    a.add(bm_box(0.36, 0.30, 1.23), 'WalnutVeneer', (0, 0, 0.22 + 1.23 / 2))                         # trunk
    # the hood: 0.50 x 0.40, Z 1.45 to 1.80 square, a segmental arch to 1.95
    prof = [(-0.25, 1.45), (0.25, 1.45), (0.25, 1.80)]
    rr = (0.25 ** 2 + 0.15 ** 2) / (2 * 0.15)                                                         # the arch radius
    for k in range(1, 8):
        xx = 0.25 - 0.5 * k / 8
        prof.append((xx, 1.95 - rr + math.sqrt(rr * rr - xx * xx)))
    prof.append((-0.25, 1.80))
    hood = bm_extrude(prof, -0.20, 0.20)
    bmesh.ops.transform(hood, matrix=R(90, 0, 0), verts=hood.verts)
    if damaged:                                                         # one crumpled hood corner (front top right)
        bmesh.ops.triangulate(hood, faces=hood.faces[:], quad_method='BEAUTY', ngon_method='BEAUTY')
        bmesh.ops.subdivide_edges(hood, edges=[e for e in hood.edges
                                               if any((v.co - Vector((0.25, -0.20, 1.80))).length < 0.30 for v in e.verts)],
                                  cuts=2, use_grid_fill=True)
        bmesh.ops.triangulate(hood, faces=hood.faces[:], quad_method='BEAUTY', ngon_method='BEAUTY')
        moved = _dent(hood, (0.25, -0.20, 1.84), 0.13, 0.045, (-1, 1, -0.4), 21)
        S14D['clock_dent'] = (len(moved), _add_dented(a, hood, 'WalnutVeneer', moved))
    else:
        a.add(hood, 'WalnutVeneer', mat=Matrix.Identity(4))
    a.add(bm_sphere(0.04, 8, 5), 'ChromeTrim', (0, 0, 1.96), smooth_angle=60)                         # finial
    # the face: Hull Cream disc r 0.17 at Z 1.68, a chrome bezel 1.5 wide, 12 Ink ticks, hands (no numerals)
    FF = M((0, -0.20, 1.68), (90, 0, 0))                                                             # +Z out of the front
    a.add(bm_disc(0.17, 24), 'HullCream', mat=FF @ T(0, 0, 0.002))
    a.add(_ring_flat(ngon(0.185, 24), ngon(0.17, 24)), 'ChromeTrim', mat=FF @ T(0, 0, 0.004))
    for i in range(12):
        big = i % 3 == 0
        ln, w = (0.035, 0.013) if big else (0.022, 0.008)
        a.add(bm_flat_polys([rect(-w / 2, 0.155 - ln, w / 2, 0.155)]), 'Ink', mat=FF @ R(0, 0, -30 * i) @ T(0, 0, 0.0025))
    if damaged:
        _ck_hands(a, FF, 195, 180, 0.003)                               # dropped to 6:30
        zz = [(-0.16, 0.05), (-0.10, 0.02), (-0.06, 0.07), (0.0, 0.0), (0.05, 0.04), (0.10, -0.03), (0.16, 0.01)]
        a.add(bm_flat_polys([poly_beam(zz[i], zz[i + 1], 0.005) for i in range(6)]), 'Ink', mat=FF @ T(0, 0, 0.0034))
    else:
        _ck_hands(a, FF, 305, 60, 0.003)                                # 10:10
    # the pendulum window on the trunk front: round-topped 0.18 x 0.60 at Z 0.85, Ink back, chrome door frame
    FT = M((0, -0.15, 0), (90, 0, 0))
    def win(w, z0, z1):
        r_ = w / 2
        pts = [(-r_, z0), (r_, z0)]
        for k in range(0, 9):
            an = math.radians(180 * k / 8)
            pts.append((r_ * math.cos(an), z1 - r_ + r_ * math.sin(an)))
        pts.append((-r_, z0))
        return pts[:-1]
    inner = win(0.18, 0.55, 1.15)
    outer = win(0.21, 0.535, 1.165)
    a.add(bm_flat_polys([inner]), 'Ink', mat=FT @ T(0, 0, 0.0005))
    door = FT @ T(0, 0, 0.012)
    if damaged:                                                         # hanging open 30 deg on its left hinge
        door = T(-0.105, -0.15, 0) @ R(0, 0, -30) @ T(0.105, 0.15, 0) @ door
    a.add(_ring_flat(outer, inner), 'ChromeTrim', mat=door)
    piv = Vector((0, -0.158, 1.12))
    sw_ = T(*piv) @ R(0, 6 if damaged else 0, 0) @ T(*(-piv))          # stuck to one side
    a.add(bm_box(0.012, 0.006, 0.47), 'ChromeTrim', mat=sw_ @ T(0, -0.158, 0.885))
    a.add(bm_cyl(0.08, 0.008, 14), 'ChromeTrim', mat=sw_ @ T(0, -0.162, 0.65) @ R(90, 0, 0))
    # side grips: a Slate strap plate 0.18 x 0.06 on each side at Z 1.05, a Hi-Vis webbing loop 0.16 long, 0.05 off
    for sx in (-1, 1):
        a.add(bm_box(0.006, 0.18, 0.06), 'PanelSlate', (sx * 0.183, 0, 1.05))
        loop = [(sx * 0.186, -0.08, 1.05), (sx * 0.214, -0.072, 1.05), (sx * 0.234, -0.045, 1.05),
                (sx * 0.236, 0.0, 1.05), (sx * 0.234, 0.045, 1.05), (sx * 0.214, 0.072, 1.05), (sx * 0.186, 0.08, 1.05)]
        a.add(tube3d(loop, 0.011, 6), 'HiVisYellow', mat=Matrix.Identity(4), smooth_angle=50)
    a.socket('Grip_L', (-0.236, 0, 1.05), (0, 0, -90))                  # UE +Y out of the -X side
    a.socket('Grip_R', (0.236, 0, 1.05), (0, 0, 90))                    # UE +Y out of the +X side (the reader's right)
    a.socket('Tag', (0.236, 0, 1.061), (0, 0, 90))                      # the right loop's top; the tag hangs along the side
    a.col((0.44, 0.36, 1.45), (0, 0, 0.725))
    a.col((0.50, 0.40, 0.55), (0, 0, 1.725))
    return a


# ---------------------------------------------------------------- 1c. the canoe (3.0 x 0.8 x 0.4)
CN_L, CN_SEC, CN_ST = 1.5, 12, 14


def _cn_bw(x):
    u = min(1.0, abs(x) / CN_L)
    return 0.40 * max(0.0, 1.0 - u ** 2.2) ** 0.55


def _cn_sheer(x):
    return 0.32 + 0.08 * (abs(x) / CN_L) ** 3


def _cn_keel(x):
    return 0.05 * (abs(x) / CN_L) ** 4


def _cn_pt(x, t, inset=0.0):
    a_ = t * math.pi / 2
    bw = max(0.0, _cn_bw(x) - inset)
    k, s = _cn_keel(x) + inset, _cn_sheer(x)
    return Vector((x, bw * math.sin(a_), k + (s - k) * (1 - math.cos(a_)) ** 0.85))


def _cn_t_at_z(x, z):
    lo_, hi_ = 0.0, 1.0
    for _ in range(30):
        mid = (lo_ + hi_) / 2
        if _cn_pt(x, mid).z < z:
            lo_ = mid
        else:
            hi_ = mid
    return lo_


def _cn_build(damaged):
    nm = 'SM_Oversize_Canoe' + ('_Damaged' if damaged else '')
    a = _s14d_asset(nm, 'Mixed runs 14d (Brief_Stage14d_Oversize.md 1c): Mrs. Kowalski\'s 60s aluminium canoe, 3.0 x 0.8 x '
                    '0.4 m: a matte Regolith rounded-V hull with Ink rivet dots, a Cabin Teal stripe each side, walnut '
                    'gunwales, three thwarts and two seats, Hi-Vis T-bar toggles at both tips. Pivot = bottom centre, +X '
                    'to the bow. Three convex UCX hulls (stern, middle, bow thirds). 35 kg, centre of mass mid.'
                    + (' DAMAGED: a flat-shaded crumple 40 cm long in the -Y side biting the stripe, the bow kinked 10 deg.'
                       if damaged else ''))
    xs = sorted([-CN_L + 2 * CN_L * i / CN_ST for i in range(CN_ST + 1)] + [-0.107, 0.107])   # 2 more mid-length (the crumple)
    ts = [-1 + 2 * k / CN_SEC for k in range(CN_SEC + 1)]
    outer = _shell([[_cn_pt(x, t) for t in ts] for x in xs], closed=False)
    inner = _shell([[_cn_pt(x, t, 0.012) for t in ts] for x in xs], closed=False)
    for b in (outer, inner):
        bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-5)
        bmesh.ops.dissolve_degenerate(b, edges=b.edges, dist=1e-6)
    orient(outer, lambda c: Vector((0, c.y, -(c.z - 0.45))))
    orient(inner, lambda c: Vector((0, -c.y, 0.45 - c.z)))
    dent_c, dent_d = (0.0, -0.37, 0.22), (0, 1, -0.15)
    if damaged:
        mo = _dent(outer, dent_c, 0.21, 0.06, dent_d, 31)                # Review 1 (optional): 6 cm, breaks the stripe
        mi = _dent(inner, dent_c, 0.23, 0.06, dent_d, 31)
        S14D['canoe_dent'] = (len(mo), _add_dented(a, outer, 'Regolith', mo))
        _add_dented(a, inner, 'Regolith', mi)
    else:
        a.add(outer, 'Regolith', mat=Matrix.Identity(4), smooth_angle=50)
        a.add(inner, 'Regolith', mat=Matrix.Identity(4), smooth_angle=50)
    # the Cabin Teal stripe: 6 cm, 5 cm under the gunwale, 3 mm proud, tapering off into each end
    for side in (-1, 1):
        q = []
        sx_ = [x for x in xs[1:-1]]
        rows = []
        for x in sx_:
            h = 0.06 * min(1.0, (CN_L - abs(x)) / 0.5)
            s = _cn_sheer(x)
            t0, t1 = _cn_t_at_z(x, s - 0.05 - h), _cn_t_at_z(x, s - 0.05)
            p0, p1 = _cn_pt(x, side * t0), _cn_pt(x, side * t1)
            rows.append((p0 + Vector((0, side * 0.003, 0)), p1 + Vector((0, side * 0.003, 0))))
        for i in range(len(rows) - 1):
            if damaged and side == -1 and abs(sx_[i] + sx_[i + 1]) / 2 < 0.2:
                continue                                                # the crumple took a bite out of it
            q.append([rows[i][0], rows[i + 1][0], rows[i + 1][1], rows[i][1]])
        for end, r_ in ((-1, rows[0]), (1, rows[-1])):
            tip = _cn_pt(end * 1.40, side * _cn_t_at_z(end * 1.40, _cn_sheer(1.40) - 0.06)) + Vector((0, side * 0.004, 0))
            q.append([r_[0], r_[1], tip] if end == -1 else [r_[1], r_[0], tip])
        sb = bm_tris(q)
        orient(sb, lambda c, s_=side: Vector((0, s_, 0)))
        a.add(sb, 'CabinTeal', mat=Matrix.Identity(4), smooth_angle=50)
    # Ink rivet dots: the keel line and two rib lines each side (painted, flat)
    dots = []
    for x in xs[2:-2]:                                                  # the keel line: a row each side of the keel
        for side in (-1, 1):
            p = _cn_pt(x, side * 0.07)
            dots.append((p + Vector((0, side * 0.0006, -0.0012)), Vector((0, side * 0.35, -1)).normalized()))
    for x in (-0.45, 0.45):
        for side in (-1, 1):
            for t in (0.25, 0.42, 0.58, 0.74, 0.88):
                p = _cn_pt(x, side * t)
                pn = _cn_pt(x, side * (t + 0.01))
                tg = (pn - p).normalized()
                nrm = Vector((1, 0, 0)).cross(tg) * (1 if side > 0 else -1)
                if nrm.y * side < 0:
                    nrm = -nrm
                dots.append((p + nrm * 0.0015, nrm))
    for p, nrm in dots:
        Q = nrm.to_track_quat('Z', 'X').to_matrix().to_4x4()
        Q.translation = p
        a.add(bm_flat_polys([rect(-0.006, -0.006, 0.006, 0.006)]), 'Ink', mat=Q)
    # gunwales (4 x 3 cm walnut rails), three thwarts, two seats
    for side in (-1, 1):
        rail = [Vector((x, side * max(0.0, _cn_bw(x) - 0.006), _cn_sheer(x) - 0.006)) for x in xs[1:-1]]
        a.add(tube3d([tuple(p) for p in rail], 0.02, 4), 'WalnutVeneer', mat=Matrix.Identity(4), smooth_angle=50)
    for x in (-0.9, 0.0, 0.9):
        w = 2 * (_cn_bw(x) - 0.02)
        a.add(bm_box(0.05, w, 0.02), 'WalnutVeneer', (x, 0, _cn_sheer(x) - 0.035))
    for x in (-0.55, 0.55):
        zs = _cn_sheer(x) - 0.11
        w = 2 * (_cn_pt(x, _cn_t_at_z(x, zs)).y - 0.016)
        a.add(bm_box(0.20, w, 0.02), 'WalnutVeneer', (x, 0, zs))
    # the bow tip kinked 10 deg sideways (past X 1.15) on _Damaged. The toggles go on after it and stay put, so the
    # T-bar sits on Grip_Bow and the tag's Tag socket on both meshes; only the bow cord's stem end follows the kink.
    K = T(1.15, 0, 0) @ R(0, 0, 10) @ T(-1.15, 0, 0)
    if damaged:
        for v in a.bm.verts:
            if v.co.x > 1.15:
                v.co = K @ v.co
    # carry toggles: a Hi-Vis T-bar 0.18 wide on a short cord down to each stem
    for end in (-1, 1):
        x = end * 1.45
        zt = _cn_sheer(x) + 0.016
        stem = Vector((end * 1.475, 0, _cn_sheer(x) - 0.03))
        if damaged and end == 1:
            stem = K @ stem
        a.add(bm_cyl(0.015, 0.18, 8), 'HiVisYellow', (x, 0, zt), (90, 0, 0), smooth_angle=50)
        a.add(tube3d([(x, 0, zt - 0.01), tuple(stem)], 0.004, 4), 'Ink', mat=Matrix.Identity(4))
    a.socket('Grip_Bow', (1.45, 0, _cn_sheer(1.45) + 0.016))
    a.socket('Grip_Stern', (-1.45, 0, _cn_sheer(-1.45) + 0.016))
    # Review 1 fix B: no yaw, so the card hangs plumb parallel to the hull's -Y side, text level, running forward past
    # the bow tip. 2 cm ahead of and 2.5 cm outboard of the toggle's -Y end: the hull flares to 12 cm half-beam at
    # X 1.42, so this is the closest pivot that keeps the whole card at least 1.2 cm clear of the hull.
    a.socket('Tag', (1.47, -0.115, _cn_sheer(1.45) + 0.016))
    for x0, x1 in ((-CN_L, -0.5), (-0.5, 0.5), (0.5, CN_L)):
        pts = []
        for x in [x0, (x0 + x1) / 2, x1] + [x for x in xs if x0 < x < x1]:
            pts += [tuple(_cn_pt(x, t)) for t in ts[::2]]
        a.col_hull(pts)
    return a


# ---------------------------------------------------------------- 2. the OVERSIZE hang tag
TG_X0, TG_TOP, TG_W, TG_H = -0.03, -0.06, 0.32, 0.18   # card left edge, top (below the 6 cm cord), size


def _tag_build():
    a = _s14d_asset('SM_Decal_OversizeTag', 'Mixed runs 14d (Brief_Stage14d_Oversize.md section 2): the OVERSIZE hang tag, a '
                    '32 x 18 x 0.3 cm Starlight card on a 6 cm Ink cord, printed the same on both faces: a Cabin Teal header '
                    '(G badge, GOPHER SPACELINES), a Shuttle Orange band (OVERSIZE, cap 3.8), PROPERTY OF / MRS. KOWALSKI '
                    '(cap 1.8), an Ink rule, a chrome eyelet at the left end. Pivot = the cord loop\'s top; the card hangs '
                    'straight down in the XZ plane (faces +-Y) and runs +X from the eyelet. Attach to an item\'s Tag socket '
                    'at the identity. No collision.', nocol=True)
    c = 0.002                                                           # chamfer the eyelet end's corners 2.5 cm
    L, Rt, Tp, Bt = TG_X0, TG_X0 + TG_W, TG_TOP, TG_TOP - TG_H
    outline = [(Rt, Tp), (L + 0.025, Tp), (L, Tp - 0.025), (L, Bt + 0.025), (L + 0.025, Bt), (Rt, Bt)]
    a.add(bm_extrude(outline, -0.0015, 0.0015), 'Starlight', mat=R(90, 0, 0))
    ins = 0.004
    inner = [(Rt - ins, Tp - ins), (L + 0.025 + ins * 0.4, Tp - ins), (L + ins, Tp - 0.025 - ins * 0.4),
             (L + ins, Bt + 0.025 + ins * 0.4), (L + 0.025 + ins * 0.4, Bt + ins), (Rt - ins, Bt + ins)]
    Fc = T(TG_X0 + TG_W / 2, 0, 0) @ R(0, 0, 180) @ T(-(TG_X0 + TG_W / 2), 0, 0)
    for face, Fr in (('front', M((0, -0.0015, 0), (90, 0, 0))), ('back', Fc @ M((0, -0.0015, 0), (90, 0, 0)))):
        U = lambda u, v: Fr @ T(L + u, Tp + v, 0)
        a.add(bm_flat_polys([[(L + 0.025, Tp), (Rt, Tp), (Rt, Tp - 0.045), (L, Tp - 0.045), (L, Tp - 0.025)]]),
              'CabinTeal', mat=Fr @ T(0, 0, 0.0003))
        a.add(bm_flat_polys([rect(L, Tp - 0.115, Rt, Tp - 0.045)]), 'ShuttleOrange', mat=Fr @ T(0, 0, 0.0003))
        a.add(_ring_flat(ccw(outline), ccw(inner)), 'Ink', mat=Fr @ T(0, 0, 0.0006))
        badge_lite(a, 0.016, U(0.062, -0.0225) @ T(0, 0, 0.0003), n=12)
        _text14(a, 'GOPHER SPACELINES', 0.012, 'Starlight', Fr, L + 0.088, Tp - 0.0285, 0.0006, bold=0.0002, res=1)
        _text14(a, 'OVERSIZE', 0.038, 'Ink', Fr, L + 0.050, Tp - 0.099, 0.0006, bold=0.0008, res=2)
        _text14(a, 'PROPERTY OF', 0.018, 'Ink', Fr, L + 0.040, Tp - 0.137, 0.0006, bold=0.0004, res=2)   # res 2: round O's
        _text14(a, 'MRS. KOWALSKI', 0.018, 'Ink', Fr, L + 0.040, Tp - 0.168, 0.0006, bold=0.0005, res=2)
        a.add(_ring_flat(ngon(0.012, 10, 0.0, Tp - 0.09), ngon(0.0055, 10, 0.0, Tp - 0.09)), 'ChromeTrim',
              mat=Fr @ T(0, 0, 0.0009))
        a.add(bm_flat_polys([ngon(0.0055, 10, 0.0, Tp - 0.09)]), 'Ink', mat=Fr @ T(0, 0, 0.0007))
    for sy in (-1, 1):                                                  # the cord loop: a strand down each face
        a.add(tube3d([(0, sy * 0.0035, 0.0), (0, sy * 0.0035, Tp - 0.09)], 0.002, 4), 'Ink', mat=Matrix.Identity(4))
    return a


def stage14d_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Stage14d'
    for dmg in (False, True):
        _tb_build(dmg)
        _ck_build(dmg)
        _cn_build(dmg)
    _tag_build()
    SECTION = keep


def stage14d_post_build():
    for nm, b in S14D_BUDGET.items():
        a = ASSETS[nm]
        xs = [v.co.x for v in a.obj.data.vertices]; ys = [v.co.y for v in a.obj.data.vertices]
        zs = [v.co.z for v in a.obj.data.vertices]
        print(f'S14D TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  UCX {len(a.ucx)}  '
              f'bounds X {min(xs) * 100:.1f}..{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} '
              f'Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)')
        for sn, sm in a.sockets:
            e = sm.to_euler()
            print(f'S14D SOCKET {nm}.{sn}: UE loc {_ue(sm.translation)}  Blender rot '
                  f'({math.degrees(e.x):.0f}, {math.degrees(e.y):.0f}, {math.degrees(e.z):.0f})')
    for k in ('tuba_dent', 'clock_dent', 'canoe_dent'):
        print(f'S14D DENT {k}: verts moved, flat faces = {S14D.get(k)}')
    for nm, s, cap, w, tr in S14D.get('labels', []):
        print(f'S14D LABEL {nm} {s!r}: cap {cap * 100:.1f} cm, width {w * 100:.1f} cm, {tr} tris')


# ================================================================ previews (render-hidden) and the review sheets
def _black(o):
    for sl in o.material_slots:
        sl.link = 'OBJECT'
        sl.material = S14D['blk']


def stage14d_previews():
    global S14D_C
    S14D_C = bpy.data.collections.new('PreviewStage14d')
    scene.collection.children.link(S14D_C)
    S14D_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X0 = SX14D
    blk = bpy.data.materials.new('S14D_SolidBlack')
    blk.use_nodes = True
    bsdf = next(n for n in blk.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1.0)
    bsdf.inputs['Roughness'].default_value = 1.0
    S14D['blk'] = blk
    S14D['black'] = []
    pv_floor('pv_s14d_floor', 60, 70, (X0 + 14, 22))
    S14D['spots'] = {}
    for i, nm in enumerate(('Tuba', 'Clock', 'Canoe')):
        y = 20.0 * i                                                    # rows far apart: nothing else in frame
        for j, sfx in enumerate(('', '_Damaged')):
            inst('SM_Oversize_' + nm + sfx, T(X0 + 6.0 * j, y, 0))
        S14D['spots'][nm] = y
        # silhouette: the item with a Standard crate and a carry-on, all solid black
        b0 = T(X0 + 14.0, y, 0)
        pv_mesh(f'pv_s14d_silwall{i}', [(bm_box(8.0, 0.1, 4.0), 'HullCream', T(X0 + 14.0, y + 1.4, 2.0))])
        S14D['black'] += [inst('SM_Oversize_' + nm, b0),
                          inst('SM_Crate_Standard', b0 @ T(-1.4 if nm != 'Canoe' else -2.4, 0, 0)),
                          inst('SM_Bag_CarryOn', b0 @ T(1.2 if nm != 'Canoe' else 2.2, 0, 0))]
        # with its OVERSIZE tag on Tag
        Ti = T(X0 + 20.0, y, 0)
        inst('SM_Oversize_' + nm, Ti)
        inst('SM_Decal_OversizeTag', Ti @ sk('SM_Oversize_' + nm, 'Tag'))
    # the tag alone, hanging at 1.5 m in front of a cream wall
    S14D['tagspot'] = (X0 + 26.0, -8.0)
    inst('SM_Decal_OversizeTag', T(X0 + 26.0, -8.0, 1.5))
    pv_mesh('pv_s14d_tagwall', [(bm_box(3.0, 0.1, 3.0), 'HullCream', T(X0 + 26.0, -7.6, 1.5))])
    # the hold stand-in: a cream wall with a slate dado, the three items, a Standard crate and a bag; seen from 10 m
    HX, HY = X0 + 34.0, 20.0
    pv_mesh('pv_s14d_hold', [(bm_box(9.0, 0.1, 3.0), 'HullCream', T(HX, HY + 1.6, 1.5)),
                             (bm_box(9.0, 0.11, 0.6), 'PanelSlate', T(HX, HY + 1.6, 0.3)),
                             (bm_box(9.0, 14.0, 0.1), 'StationPanel', T(HX, HY - 5.3, -0.04)),
                             (bm_box(0.1, 14.0, 3.0), 'HullCream', T(HX - 4.5, HY - 5.3, 1.5)),
                             (bm_box(0.1, 14.0, 3.0), 'HullCream', T(HX + 4.5, HY - 5.3, 1.5))])
    inst('SM_Oversize_Canoe', T(HX - 2.2, HY + 0.6, 0) @ R(0, 0, 8))
    inst('SM_Oversize_Tuba', T(HX + 0.8, HY - 0.2, 0) @ R(0, 0, -25))
    inst('SM_Oversize_Clock', T(HX + 2.4, HY + 0.9, 0))
    inst('SM_Crate_Standard', T(HX - 0.6, HY + 0.9, 0))
    inst('SM_Bag_CarryOn', T(HX + 1.6, HY - 0.6, 0) @ R(0, 0, 20))
    S14D['hold'] = (HX, HY)
    # Review 1 fixes: the tag on the damaged canoe (its bow kinked away from the card)
    inst('SM_Oversize_Canoe_Damaged', T(X0 + 26.0, 40.0, 0))
    inst('SM_Decal_OversizeTag', T(X0 + 26.0, 40.0, 0) @ sk('SM_Oversize_Canoe_Damaged', 'Tag'))
    for o in S14D['black']:
        _black(o)
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        S14D_C.objects.link(o)


S14D_LAMP = float(os.environ.get('S14D_LAMP', 40))


def stage14d_renders():
    if os.environ.get('STAGE14D_NORENDER'):
        return
    S14D_C.hide_render = False
    X0 = SX14D
    lights = []

    def lamp(loc, e):
        pl = bpy.data.lights.new(f'S14DLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = 0.5
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
    for y in (0.0, 20.0, 40.0):
        for x in (0.0, 6.0, 14.0, 20.0):
            lamp((X0 + x - 1.5, y - 3.0, 2.6), S14D_LAMP)
    lamp((X0 + 26.0, -10.0, 2.2), S14D_LAMP)
    lamp((S14D['hold'][0], S14D['hold'][1] - 4.0, 2.8), S14D_LAMP * 3)
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    tiles = []

    def ts(loc, target, lens_=35, pre='_s14d'):
        tiles.append(f'{pre}{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    VIEW = {'Tuba': (2.4, 0.38), 'Clock': (3.4, 1.0), 'Canoe': (4.0, 0.22)}
    for nm in ('Tuba', 'Clock', 'Canoe'):
        y = S14D['spots'][nm]
        d, zc = VIEW[nm]
        for j in (0, 1):
            x = X0 + 6.0 * j
            ts((x, y - d, zc + 0.5), (x, y, zc))                                       # front (-Y)
            ts((x + (d if nm != 'Canoe' else 2.6), y, zc + 0.5), (x, y, zc))         # side (+X end)
            ts((x + d * 0.65, y - d * 0.75, zc + 0.9), (x, y, zc))                     # three-quarter
        ts((X0 + 14.0, y - d * 1.5, 0.6), (X0 + 14.0, y, 0.45 if nm != 'Clock' else 0.9))   # silhouette
    contact_sheet(tiles, 7, '49_Stage14d_Items.png', '49_Stage14d_Items_Gray.png')
    tiles.clear()
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tx, ty = S14D['tagspot']
    cz = 1.5 + TG_TOP - TG_H / 2
    cx = tx + TG_X0 + TG_W / 2
    ts((cx, ty - 0.8, cz), (cx, ty, cz), 35, '_s14t')                                  # the tag at 0.8 m
    ts((cx, ty - 2.0, cz), (cx, ty, cz), 35, '_s14t')                                  # and at 2 m
    for nm in ('Tuba', 'Clock', 'Canoe'):                                             # hanging on each item
        y = S14D['spots'][nm]
        tg = sk('SM_Oversize_' + nm, 'Tag').translation
        p = Vector((X0 + 20.0, y, 0)) + tg
        off = {'Tuba': (0.25, -1.2, 0.2), 'Clock': (1.3, -0.9, 0.3), 'Canoe': (0.05, -1.3, 0.25)}[nm]
        aim = {'Tuba': (0.05, 0, -0.1), 'Clock': (0.05, 0, -0.1), 'Canoe': (-0.02, 0, -0.12)}[nm]
        ts(p + Vector(off), p + Vector(aim), 35, '_s14t')
    HX, HY = S14D['hold']
    ts((HX, HY - 10.0, 1.6), (HX, HY + 0.4, 0.7), 35, '_s14t')                              # the hold from 10 m
    contact_sheet(tiles, 3, '49_Stage14d_Tag.png', '49_Stage14d_Tag_Gray.png')
    tiles.clear()
    # Review 1 fixes: the tuba from 4 m at eye height (1.6 m), intact then damaged, from six sides; the damaged canoe's tag
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    lamp((X0 + 7.5, 3.0, 2.6), S14D_LAMP * 2.5)                                    # light the back (+Y) side too
    lamp((X0 + 26.0 - 1.5, 37.0, 2.6), S14D_LAMP)
    xi, xd, zc = X0, X0 + 6.0, 0.38
    for x_, (dx, dy) in ((xi, (0.55, -0.83)), (xd, (0.55, -0.83)), (xd, (0.0, -1.0)), (xd, (-0.55, 0.83)),
                         (xd, (1.0, 0.0)), (xd, (-1.0, 0.0))):
        ts((x_ + 4.0 * dx, 4.0 * dy, 1.6), (x_, 0.0, zc))
    tg = Vector((X0 + 26.0, 40.0, 0)) + sk('SM_Oversize_Canoe_Damaged', 'Tag').translation
    ts(tg + Vector((0.05, -1.3, 0.25)), tg + Vector((-0.02, 0, -0.12)))
    ts(tg + Vector((0.9, -0.9, 0.6)), tg + Vector((-0.1, 0, -0.15)))
    ts(tg + Vector((1.2, 0.0, 0.1)), tg + Vector((0.0, 0.0, -0.15)))
    contact_sheet(tiles, 3, '49_Stage14d_Fixes.png', '49_Stage14d_Fixes_Gray.png')
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    S14D_C.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
