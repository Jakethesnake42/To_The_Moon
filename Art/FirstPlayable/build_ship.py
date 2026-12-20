"""Ship layout redesign art (stages L1 and L3): the new shell (hold and cabin segments, three bulkheads, the cockpit with the
slanted windshield), the rebuilt glass, reticle, console (wider, with the pedestal), Hull Status Board drawing and roof
mount, hull dial icon, windshield overlays and junk, the exterior (hull, nose cone, wings, underwing pods, mast pivot,
rear door ring, pillbox cap, ceiling hatch), the tether reel wall mount, the rail network (preview) and the L3 copilot
seat, cockpit door leaf and DOORS & AIR panel. Spec: Docs/Art/ShipLayout_Brief.md, Docs/ShipLayout_Plan.md (section 17).

Not run on its own: build_first_playable.py exec's this file into its own globals after build_eva.py and calls
ship_meshes() before its build loop, ship_post_build() after it, ship_previews() before the FBX export and
ship_renders() at the end. `--only ShipLayout` exports this section (and the meshes rebuilt in place, flagged `also`).

Frames. The brief's HF is Unreal-handed (+X nose, +Y starboard, +Z up, cm). Blender is right-handed and the FBX import
flips Y, so HF (x, y, z) cm is built at Blender (x, -y, z) / 100 m (+Y = PORT), the EVA convention. hf() converts.
Deck frame (console): origin HF (2210, 0, 0), +X nose, +Y port = Blender axes, so deck = Blender (S - (22.10, 0, 0)).
"""

SHIPL = {}                                  # preview data shared by ship_previews / ship_renders
SLR = __import__('random').Random(58)       # own generator: rebuilds give the same cracks
SL_RET = {}                                 # rebuilt-in-place assets: name -> old section


def hf(x, y, z):
    """HF cm (Unreal-handed) -> ship frame S in Blender metres."""
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def lerp_tab(tab, x):
    """Piecewise-linear lookup in [(x, v...)]."""
    if x <= tab[0][0]:
        return tab[0][1:] if len(tab[0]) > 2 else tab[0][1]
    for a_, b_ in zip(tab, tab[1:]):
        if x <= b_[0]:
            t = (x - a_[0]) / (b_[0] - a_[0])
            vals = [va + (vb - va) * t for va, vb in zip(a_[1:], b_[1:])]
            return vals if len(vals) > 1 else vals[0]
    return tab[-1][1:] if len(tab[-1]) > 2 else tab[-1][1]


def rebuild(name, note, nocol=False):
    """A new Asset under an existing name (rebuilt in place): keeps the old export section, adds ShipLayout."""
    old = ASSETS.get(name)
    a = Asset(name, note, nocol=nocol)
    if old is not None:
        a.section = old.section
        a.also = tuple(sorted(set(getattr(old, 'also', ())) | {'ShipLayout'}))
        SL_RET[name] = old.section
        try:
            old.bm.free()
        except Exception:
            pass
    return a


def face(pts, want):
    """A polygon (3D points) wound so its normal points along want."""
    P = [Vector(p) for p in pts]
    n_ = (P[1] - P[0]).cross(P[2] - P[0])
    if len(P) > 3 and n_.length < 1e-9:
        n_ = (P[2] - P[0]).cross(P[3] - P[0])
    return P if n_.dot(Vector(want)) >= 0 else list(reversed(P))


def polys_add(a, polys, sw, mat=None, **kw):
    if polys:
        a.add(bm_tris(polys), sw, mat=mat if mat is not None else Matrix.Identity(4), **kw)


def grid_bm(rows, sw_fn, want_fn, closed=False, sw_k=None):
    """Welded quad grid (rows of 3D points, same length). sw_fn(centre) -> swatch, want_fn(centre) -> facing.
    Rows may repeat a point (degenerate quads become triangles)."""
    bm = bmesh.new()
    V = [[bm.verts.new(tuple(p)) for p in r] for r in rows]
    uvl = bm.loops.layers.uv.verify()
    n = len(rows[0])
    for i in range(len(rows) - 1):
        for k in range(n if closed else n - 1):
            k2 = (k + 1) % n
            q = [V[i][k], V[i][k2], V[i + 1][k2], V[i + 1][k]]
            uq = []
            for v in q:
                if all((v.co - u.co).length > 1e-7 for u in uq):
                    uq.append(v)
            if len(uq) < 3:
                continue
            c = sum((v.co for v in uq), Vector()) / len(uq)
            n_ = (uq[1].co - uq[0].co).cross(uq[2].co - uq[0].co)
            if n_.length < 1e-12:
                continue
            if n_.dot(want_fn(c)) < 0:
                uq = list(reversed(uq))
            try:
                f = bm.faces.new(uq)
            except ValueError:
                continue
            cu = cell_uv(sw_k(k) if sw_k else sw_fn(c))
            for l in f.loops:
                l[uvl].uv = cu
    bm.normal_update()
    return bm


def bool_cut_ht(base, cutters, drop_sw='Ink'):
    """bool_cut with the exact solver's hole-tolerant mode (open sheets), then the cutter's own faces (swatch drop_sw)
    removed: the base is a one-sided skin, so only its holes are wanted."""
    tmp = []

    def to_obj(b, nm):
        me = bpy.data.meshes.new(nm)
        b.to_mesh(me)
        b.free()
        o = bpy.data.objects.new(nm, me)
        scene.collection.objects.link(o)
        tmp.append(o)
        return o
    ob = to_obj(base, 'tmp_boolh')
    for c in cutters:
        md = ob.modifiers.new('cut', 'BOOLEAN')
        md.operation = 'DIFFERENCE'
        md.solver = 'EXACT' if 'EXACT' in BOOL_SOLVERS else BOOL_SOLVERS[0]
        try:
            md.use_hole_tolerant = True
        except AttributeError:
            pass
        md.object = to_obj(c, 'tmp_cuth')
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    out = bmesh.new()
    out.from_mesh(me)
    bpy.data.meshes.remove(me)
    for o in tmp:
        m_ = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.meshes.remove(m_)
    uvl = out.loops.layers.uv.verify()
    du = Vector(cell_uv(drop_sw))
    kill = [f for f in out.faces if (Vector(f.loops[0][uvl].uv) - du).length < 1e-4]
    if kill:
        bmesh.ops.delete(out, geom=kill, context='FACES')
    bmesh.ops.triangulate(out, faces=[f for f in out.faces if len(f.verts) > 3], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    return out


def holed_panel(x0, x1, z0, z1, xc, zc, r, n=48):
    """Rectangle (x0..x1, z0..z1) with a round hole (centre xc, zc, radius r) as quads in 2D, hole edge first."""
    th = [2 * math.pi * k / n for k in range(n)]
    for cx_, cz_ in ((x1, z1), (x0, z1), (x0, z0), (x1, z0)):
        th.append(math.atan2(cz_ - zc, cx_ - xc) % (2 * math.pi))
    th = sorted(set(round(t, 9) for t in th))
    ring, rect_ = [], []
    for t in th:
        c, s_ = math.cos(t), math.sin(t)
        ring.append((xc + r * c, zc + r * s_))
        tt = []
        if c > 1e-9:
            tt.append((x1 - xc) / c)
        if c < -1e-9:
            tt.append((x0 - xc) / c)
        if s_ > 1e-9:
            tt.append((z1 - zc) / s_)
        if s_ < -1e-9:
            tt.append((z0 - zc) / s_)
        t_ = min(tt)
        rect_.append((xc + t_ * c, zc + t_ * s_))
    m = len(th)
    return [[ring[k], ring[(k + 1) % m], rect_[(k + 1) % m], rect_[k]] for k in range(m)]


# ================================================================ shared profile and portholes
SH_WALL, SH_IR, SH_OR = 1.50, 2.00, 2.20       # straight wall top (call 1), inner and outer arc radius round (0, 1.50)
SH_TOP = SH_WALL + SH_IR                        # 3.50 inside
PH_Z, PH_R, PH_RO = 1.08, 0.32, 0.38            # porthole centre, glass / cut radius, ring outer radius


def sh_arc(r=SH_IR, n=12):
    """(y, z) points of the arc from port (+y) over the crown to starboard, n facets."""
    return [(r * math.cos(math.radians(180 * k / n)), SH_WALL + r * math.sin(math.radians(180 * k / n))) for k in range(n + 1)]


SH_REGION = [(-SH_IR, 0.0), (-SH_IR, SH_WALL)] + [(y, z) for y, z in reversed(sh_arc())][1:] + [(SH_IR, 0.0)]


def ph_frame(x, side, wall_y=SH_IR, z=PH_Z):
    """Porthole frame: origin on the wall face at the porthole centre, +Z into the room, +Y up, +X = the reader's right."""
    zd = Vector((0, -side, 0))
    yd = Vector((0, 0, 1))
    xd = yd.cross(zd)
    m = Matrix((xd, yd, zd)).transposed().to_4x4()
    m.translation = Vector((x, side * wall_y, z))
    return m


def porthole_in(a, x, side, depth=0.20, ring_n=32):
    """Inside porthole: chrome ring r 32-38 (3 proud, bevel 1) with 8 screws, a slate reveal through the 20 cm hull,
    glass r 32 on slot 1 six cm in (both faces; glints on the inside face, upper left)."""
    F = ph_frame(x, side)
    a.add(lathe_wind([(PH_RO, 0.0), (PH_RO, 0.02), (PH_RO - 0.01, 0.03), (PH_R + 0.01, 0.03), (PH_R, 0.02)], ring_n),
          'ChromeTrim', mat=F, smooth_angle=50)
    for k in range(8):
        g = 2 * math.pi * (k + 0.5) / 8
        a.add(rivet(0.01, 5), 'ChromeTrim', mat=F @ T(0.35 * math.cos(g), 0.35 * math.sin(g), 0.03))
    a.add(lathe_wind([(PH_R, 0.0), (PH_R, -depth)], ring_n), 'PanelSlate', mat=F, smooth_angle=50)
    a.add(bm_disc(PH_R, ring_n), None, mat=F @ T(0, 0, -0.06), mat_index=1)
    a.add(bm_disc(PH_R, ring_n), None, mat=F @ T(0, 0, -0.0605) @ R(180, 0, 0), mat_index=1)
    f0 = len(a.bm.faces)
    gl_ = [strip2d((-0.10, 0.12), 0.22, 0.04), strip2d((-0.155, 0.065), 0.14, 0.015)]
    a.add(bm_flat_polys(gl_, 0.0005), None, mat=F @ T(0, 0, -0.06), mat_index=1)
    glint_mark(a, f0)


def tube_inner(a, x0, x1, dado, cells, ribs=(), rib_w=0.08, rib_sw='PanelSlate', cap=False):
    """The inner skin from x0 to x1: dado (0-60) in `dado`, orange stripe 60-75, the wall band 75-150 as porthole cells
    [(cx0, cx1, xc or None)], the 12-facet arc; ribs (x centres) 12 proud. One-sided, facing the room."""
    polys = {}
    for side in (1, -1):
        y = side * SH_IR
        want = (0, -side, 0)
        for z0, z1, sw in ((0.0, 0.60, dado), (0.60, 0.75, 'ShuttleOrange')):
            polys.setdefault(sw, []).append(face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], want))
        for cx0, cx1, xc in cells:
            if xc is None:
                polys.setdefault('HullCream', []).append(face([(cx0, y, 0.75), (cx1, y, 0.75), (cx1, y, SH_WALL), (cx0, y, SH_WALL)], want))
            else:
                for q in holed_panel(cx0, cx1, 0.75, SH_WALL, xc, PH_Z, PH_R, 32):
                    polys.setdefault('HullCream', []).append(face([(px, y, pz) for px, pz in q], want))
    arc = sh_arc()
    for (y0, z0), (y1, z1) in zip(arc, arc[1:]):
        c = Vector((0, (y0 + y1) / 2, (z0 + z1) / 2))
        polys.setdefault('HullCream', []).append(face([(x0, y0, z0), (x1, y0, z0), (x1, y1, z1), (x0, y1, z1)],
                                                      (0, -c.y, SH_WALL - c.z)))
    for sw, P in polys.items():
        polys_add(a, P, sw)
    # ribs: a hexa ring along the profile, 12 proud, 1 out (as SM_Hold_Segment); cabin: cream with a 2 cm chrome cap
    prof = [(SH_IR, 0.0), (SH_IR, SH_WALL)] + arc[1:-1] + [(-SH_IR, SH_WALL), (-SH_IR, 0.0)]
    nrm = [Vector((0, 1, 0)), Vector((0, 1, 0))] + [Vector((0, y, z - SH_WALL)).normalized() for y, z in arc[1:-1]] + \
          [Vector((0, -1, 0)), Vector((0, -1, 0))]
    for xr in ribs:
        xa, xb = max(x0, xr - rib_w / 2), min(x1, xr + rib_w / 2)
        if xb - xa < 1e-4:
            continue
        for i in range(len(prof) - 1):
            p, q = Vector((0, *prof[i])), Vector((0, *prof[i + 1]))
            n0, n1 = nrm[i], nrm[i + 1]
            ip, iq = p - n0 * 0.12, q - n1 * 0.12
            op, oq = p + n0 * 0.01, q + n1 * 0.01
            v8 = [(xa, ip.y, ip.z), (xa, iq.y, iq.z), (xa, oq.y, oq.z), (xa, op.y, op.z),
                  (xb, ip.y, ip.z), (xb, iq.y, iq.z), (xb, oq.y, oq.z), (xb, op.y, op.z)]
            a.add(bm_hexa(v8), rib_sw)
            if cap:                         # chrome cap strip 2 cm on the rib's inner face
                cp_, cq_ = p - n0 * 0.1205, q - n1 * 0.1205
                xm = (xa + xb) / 2
                polys_add(a, [face([(xm - 0.01, cp_.y, cp_.z), (xm + 0.01, cp_.y, cp_.z), (xm + 0.01, cq_.y, cq_.z),
                                    (xm - 0.01, cq_.y, cq_.z)], -(n0 + n1))], 'ChromeTrim')


def tube_cols(a, x0, x1):
    """Collision as SM_Hold_Segment: floor slab 15 down, two wall boxes, the arc in four slabs."""
    L = x1 - x0
    a.col((L, 2 * SH_IR + 0.16, 0.15), ((x0 + x1) / 2, 0, -0.075))
    for side in (-1, 1):
        a.col((L, 0.1, SH_WALL), ((x0 + x1) / 2, side * (SH_IR + 0.05), SH_WALL / 2))
    for k in range(4):
        am = math.radians(180 - 45 * k - 22.5)
        chord = 2 * SH_IR * math.sin(math.radians(22.5))
        a.col((L, chord + 0.05, 0.1),
              mat=T((x0 + x1) / 2, (SH_IR + 0.05) * math.cos(am), SH_WALL + (SH_IR + 0.05) * math.sin(am)) @ R(math.degrees(am) - 90, 0, 0))


def dome_light(a, x, r=0.23):
    a.add(bm_cyl(r, 0.04, 16, bev=0.01), 'ChromeTrim', (x, 0, SH_TOP - 0.02))
    a.add(bm_sphere(r - 0.05, 16, 8), 'Starlight_Glow', mat=M((x, 0, SH_TOP - 0.03), scale=(1, 1, 0.55)))


# ================================================================ L1 1. hold segment
def _sl_hold_segment():
    a = Asset('SM_Ship_HoldSegment', 'Hold segment (ship layout, 4 m along +X, tiles end to end): SM_Hold_Segment with the new profile (walls straight to 150, the 12-facet arc r 200 round (0, 150) to the crown at 350), slate ribs at X 0 / 200 / 400 (12 proud), slate dado 0-60, orange stripe 60-75, the floor with its tie-down rails and Hi-Vis D-rings, two dome lights, and glass portholes at X 100 and 300 both walls (64 cm glass on MATERIAL SLOT 1 = M_Windshield_Glass, 6 cm into a 20 cm slate reveal, chrome ring r 32-38 with 8 screws, glints by vertex alpha). Pivot: floor centre of the -X end. Placed at HF X 0, 400, 800. UCX: floor slab, two walls, the arc in four slabs.')
    a.mats = [MAT, MAT_GLASS]
    HLs = 4.0
    tube_inner(a, 0, HLs, 'PanelSlate', [(0, 2, 1.0), (2, 4, 3.0)], ribs=(0.0, 2.0, 4.0), rib_w=0.15)
    a.add(bm_box(HLs, 2 * SH_IR + 0.16, 0.15), 'PanelSlate', (HLs / 2, 0, -0.075))
    for y in (-1.6, 1.6):
        a.add(bm_box(HLs, 0.06, 0.006), 'Starlight', (HLs / 2, y, 0.003))
    for x in (0.25, HLs - 0.25):
        a.add(bm_box(0.06, 3.2, 0.006), 'Starlight', (x, 0, 0.003))
    for y in (-0.8, 0.8):
        a.add(bm_box(HLs, 0.08, 0.03, 0.008), 'ChromeTrim', (HLs / 2, y, 0.015))
        for x in (0.5, 1.5, 2.5, 3.5):
            a.add(bm_torus(0.06, 0.016, 12, 6), 'HiVisYellow', (x, y, 0.085), (90, 0, 0))
            a.add(bm_box(0.05, 0.1, 0.03, 0.01), 'PanelSlate', (x, y, 0.035))
    for side in (1, -1):
        for x in (1.0, 3.0):
            porthole_in(a, x, side)
    for x in (1.0, 3.0):
        dome_light(a, x)
    tube_cols(a, 0, HLs)


# ================================================================ L1 2. aft bulkhead
def bulkhead_wall(a, region, depth, cutters, sw='HullCream', cols=True):
    wall = bm_xf(bm_prism(region, 0.0, depth), YZ_TO_XYZ)
    a.add(bool_cut(bm_uv(wall, sw), [bm_uv(c, 'PanelSlate') for c in cutters]), None, mat=Matrix.Identity(4), keep_uv=True)


def _sl_aft_bulkhead():
    a = Asset('SM_Ship_AftBulkhead', 'Aft bulkhead (ship layout): SM_Hold_Bulkhead with the new outline (walls straight to 150, arc r 200 to 350): the same 180 x 230 cargo door opening, slate jambs and header with the hazard stripes, slate dado and orange stripe on the hold face, the door button by the opening. The existing SM_Hold_DoorLeaf fits unchanged. Pivot at floor centre, wall X 0..0.15, the hold face at X 0 facing -X (as SM_Hold_Bulkhead). Placed at the aft end with the old aft bulkhead\'s transform (yaw 180: the wall spans HF X 0..15, the hold face looking forward). UCX: three boxes round the door.')
    DW, DH = DOOR_W, DOOR_H
    pieces = [clip(SH_REGION, 1, 0, -DW / 2), clip(SH_REGION, -1, 0, -DW / 2),
              clip(clip(clip(SH_REGION, -1, 0, DW / 2), 1, 0, DW / 2), 0, -1, -DH)]
    for pc in pieces:
        a.add(bm_prism(pc, 0.0, 0.15), 'HullCream', mat=YZ_TO_XYZ)
        ys = [p[0] for p in pc]; zs = [p[1] for p in pc]
        a.col((0.15, max(ys) - min(ys), max(zs) - min(zs)), (0.075, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))
    for side in (-1, 1):
        w_ = SH_IR - DW / 2 - 0.15
        yc = side * (DW / 2 + 0.15 + w_ / 2)
        a.add(bm_box(0.02, w_, 0.15), 'ShuttleOrange', (-0.01, yc, 0.675))
        a.add(bm_box(0.02, w_, 0.6), 'PanelSlate', (-0.01, yc, 0.3))
        a.add(bm_box(0.25, 0.15, DH + 0.15, 0.02), 'PanelSlate', (0.075, side * (DW / 2 + 0.075), (DH + 0.15) / 2))
    a.add(bm_box(0.25, DW + 0.3, 0.15, 0.02), 'PanelSlate', (0.075, 0, DH + 0.075))
    for i in range(10):
        a.add(bm_box(0.012, (DW + 0.3) / 10, 0.13), 'HiVisYellow' if i % 2 == 0 else 'Ink',
              (-0.056, -(DW + 0.3) / 2 + (DW + 0.3) / 10 * (i + 0.5), DH + 0.075))
    a.add(bm_box(0.06, 0.16, 0.26, 0.015), 'PanelSlate', (-0.03, -(DW / 2 + 0.4), 1.2))
    a.add(bm_cyl(0.045, 0.04, 16, bev=0.008), 'HiVisYellow', (-0.07, -(DW / 2 + 0.4), 1.24), (0, 90, 0))
    a.add(bm_cyl(0.02, 0.02, 12), 'GoGreen_Glow', (-0.065, -(DW / 2 + 0.4), 1.13), (0, 90, 0))


# ================================================================ L1 3. bulkhead A
BA_WIN = (1.21, 1.65)          # viewing window centre (Blender y = port +, z): HF Y -121


def _sl_bulkhead_a():
    a = Asset('SM_Ship_BulkheadA', 'Bulkhead A (ship layout, the pressure wall between hold and cabin): the tube outline 25 thick (X 0 hold face .. X 25 cabin face) in Hull Cream with the 100 x 200 stadium door cut (Z 5-205) on the centre line and a round viewing window (glass r 35 on MATERIAL SLOT 1, 4 cm from the cabin face, chrome rings r 35-42 both faces with 10 screws, slate reveal) at HF Y -121, Z 165; cabin face: walnut dado 0-60 and orange stripe 60-75, two slate reel mount plates 30 x 30 (HF Y -94 / -150, Z 95), the slate CYCLE twin pad 39 x 42 (HF Y +88, Z 133; widened for the 33 cm CYCLE panel); hold face: slate dado and orange stripe. Pivot: floor centre of the hold face, HF (1200, 0, 0), +X toward the cabin. Sockets InnerDoor (the rebuilt SM_Airlock_InnerDoor_Frame, turned so its old hold face looks at the cabin), Reel_1, Reel_2, CyclePanel, Stage9, ExpressLever (stage 9: the lever panel, HF Y +110, Z 238) (+X out of the cabin face), ViewWindow. UCX: boxes round the door, a thin box in the window.')
    a.mats = [MAT, MAT_GLASS]
    D = 0.25
    door = bm_xf(bm_prism([(-x, z) for x, z in DOOR_O], -0.1, D + 0.1), YZ_TO_XYZ)
    win = bm_xf(bm_prism(ngon(0.35, 32, *BA_WIN), -0.1, D + 0.1), YZ_TO_XYZ)
    bulkhead_wall(a, SH_REGION, D, [door, win])
    for xf_, sgn, dado in ((D, 1, 'WalnutVeneer'), (0.0, -1, 'PanelSlate')):     # cabin face, hold face
        for y0, y1 in ((-SH_IR, -0.65), (0.65, SH_IR)):
            a.add(bm_box(0.02, y1 - y0, 0.60), dado, (xf_ + sgn * 0.01, (y0 + y1) / 2, 0.30))
            a.add(bm_box(0.02, y1 - y0, 0.15), 'ShuttleOrange', (xf_ + sgn * 0.01, (y0 + y1) / 2, 0.675))
    WF = {1: T(D, BA_WIN[0], BA_WIN[1]) @ R(0, 90, 0) @ R(0, 0, 90), -1: T(0.0, BA_WIN[0], BA_WIN[1]) @ R(0, -90, 0) @ R(0, 0, -90)}
    for sgn, F in WF.items():
        a.add(lathe_wind([(0.42, 0.0), (0.42, 0.02), (0.41, 0.03), (0.36, 0.03), (0.35, 0.02)], 32), 'ChromeTrim', mat=F, smooth_angle=50)
        for k in range(10):
            g = 2 * math.pi * (k + 0.5) / 10
            a.add(rivet(0.01, 5), 'ChromeTrim', mat=F @ T(0.385 * math.cos(g), 0.385 * math.sin(g), 0.03))
    a.add(lathe_wind([(0.35, 0.0), (0.35, -D)], 32), 'PanelSlate', mat=WF[1], smooth_angle=50)
    a.add(bm_disc(0.35, 32), None, mat=WF[1] @ T(0, 0, -0.04), mat_index=1)
    a.add(bm_disc(0.35, 32), None, mat=WF[1] @ T(0, 0, -0.0405) @ R(180, 0, 0), mat_index=1)
    f0 = len(a.bm.faces)
    a.add(bm_flat_polys([strip2d((-0.11, 0.13), 0.24, 0.045), strip2d((-0.17, 0.07), 0.15, 0.016)], 0.0005), None,
          mat=WF[1] @ T(0, 0, -0.04), mat_index=1)
    glint_mark(a, f0)
    for y_ in (1.50, 0.94):                                          # reel mounts (HF Y -150 / -94)
        a.add(bm_box(0.02, 0.30, 0.30, 0.004, 1), 'PanelSlate', (D + 0.01, y_, 0.95))
    a.add(bm_box(0.01, 0.39, 0.42, 0.003, 1), 'PanelSlate', (D + 0.005, -0.88, 1.33))     # CYCLE twin pad (HF Y +88), 39 wide for the 33 panel
    a.socket('InnerDoor', mat=T(D, 0, 0) @ R(0, 0, 90))
    a.socket('Reel_1', (D + 0.02, 1.50, 0.95))
    a.socket('Reel_2', (D + 0.02, 0.94, 0.95))
    a.socket('CyclePanel', (D + 0.01, -0.88, 1.33))
    a.socket('Stage9', (D, -1.52, 0.0))
    a.socket('ExpressLever', (D, -1.10, 2.38))     # stage 9 (Brief_Stage9_Lever.md 2): the lever panel's back plate centre, HF (1225, +110, 238)
    a.socket('ViewWindow', (D - 0.04, BA_WIN[0], BA_WIN[1]))
    for pc in (clip(SH_REGION, 1, 0, -0.65), clip(SH_REGION, -1, 0, -0.65),
               clip(clip(clip(SH_REGION, -1, 0, 0.65), 1, 0, 0.65), 0, -1, -2.20)):
        ys = [p[0] for p in pc]; zs = [p[1] for p in pc]
        a.col((D, max(ys) - min(ys), max(zs) - min(zs)), (D / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))


# ================================================================ L1 4. cabin segments
def _sl_cabin_segment(twin):
    solid = twin == 'solid'                      # cabin refit (plan 19.2): bay 1900, the windowless service bay
    twin = twin is True
    nm = 'SM_Ship_CabinSegment' + ('_Twin' if twin else '_Solid' if solid else '')
    xs = (0.5, 1.5) if twin else () if solid else (1.0,)
    ports = ("two portholes each side at X 50 and 150 (seat rows at 1 m pitch, bay centre +-50)" if twin else
             "no portholes (cabin refit: bay 1900, the service bay: repair kit to port, galley and toilet to starboard; placed at HF 1800)" if solid else
             "one porthole each side at X 100 (the bay centre)")
    a = Asset(nm, f'Cabin segment (ship layout, 2 m, one bay): the tube profile in Hull Cream, cream ribs 8 wide / 12 proud with a 2 cm chrome cap strip at each end (4 wide halves: two tiles make one rib), walnut dado 0-60, orange stripe 60-75, slate floor with a Shuttle Orange aisle runner 100 wide (4 cm Cabin Teal edge stripes, 0.5 proud), {ports}{"" if solid else " (the shared spec: glass on MATERIAL SLOT 1)"}, dome lights r 20 on the crown at X 28 and 172 (the bay centre stays free for the pillbox hatch, r 50). Pivot: floor centre of the -X end. UCX: floor slab, walls, the arc in four slabs.')
    if solid:
        a.also = ('Refit',)
    else:
        a.mats = [MAT, MAT_GLASS]
    cells = [(0, 1, 0.5), (1, 2, 1.5)] if twin else [(0, 2, None)] if solid else [(0, 2, 1.0)]
    tube_inner(a, 0, 2.0, 'WalnutVeneer', cells, ribs=(0.0, 2.0), rib_w=0.08, rib_sw='HullCream', cap=True)
    a.add(bm_box(2.0, 2 * SH_IR + 0.16, 0.15), 'PanelSlate', (1.0, 0, -0.075))
    a.add(bm_box(2.0, 0.92, 0.005), 'ShuttleOrange', (1.0, 0, 0.0025))
    for sy in (-1, 1):
        a.add(bm_box(2.0, 0.04, 0.005), 'CabinTeal', (1.0, sy * 0.48, 0.0025))
    for side in (1, -1):
        for x in xs:
            porthole_in(a, x, side)
    for x in (0.28, 1.72):                 # clear of the pillbox hatch (r 50 at the bay centre) and the ribs
        dome_light(a, x, 0.20)
    tube_cols(a, 0, 2.0)


# ================================================================ L1 5. bulkhead B
BB_OPEN = [(0.5, 0.0), (0.5, 1.80)] + [(0.30 + 0.20 * math.cos(math.radians(g)), 1.80 + 0.20 * math.sin(math.radians(g))) for g in range(15, 90, 15)] + \
          [(0.30, 2.0), (-0.30, 2.0)] + [(-0.30 - 0.20 * math.sin(math.radians(g)), 1.80 + 0.20 * math.cos(math.radians(g))) for g in range(15, 90, 15)] + \
          [(-0.5, 1.80), (-0.5, 0.0)]


def _sl_bulkhead_b():
    a = Asset('SM_Ship_BulkheadB', 'Bulkhead B (ship layout, the cockpit door frame): the tube outline 15 thick (X 0 cabin face .. X 15) with a 100 x 200 opening (top corners r 20) on the centre line; cabin face: walnut dado 0-60, orange stripe 60-75, a chrome rounded ring 5 wide / 2 proud round the opening, the slate door track channel 12 tall from HF Y -55 to +165 (Z 200-212), the FLIGHT DECK / CREW ONLY. KNOCK, WE\'LL PRETEND WE DIDN\'T HEAR. sign above it; cockpit face plain cream with a slate kick band 0-20. Pivot: floor centre of the cabin face, HF (1800, 0, 0), +X toward the nose. Sockets DoorLeaf (the leaf\'s shut pose, 1 cm proud of the cabin face; it slides along -Y in Blender = HF +Y starboard), Fore_Extinguisher (HF Y -120, Z 100, +X out of the cabin face), CrewQuarters (cabin floor 80 aft of the opening, +X toward the nose). UCX: boxes round the opening.')
    Dp = 0.15
    hole = bm_xf(bm_prism(BB_OPEN, -0.1, Dp + 0.1), YZ_TO_XYZ)
    bulkhead_wall(a, SH_REGION, Dp, [hole])
    for y0, y1 in ((-SH_IR, -0.55), (0.55, SH_IR)):
        a.add(bm_box(0.02, y1 - y0, 0.60), 'WalnutVeneer', (-0.01, (y0 + y1) / 2, 0.30))
        a.add(bm_box(0.02, y1 - y0, 0.15), 'ShuttleOrange', (-0.01, (y0 + y1) / 2, 0.675))
        a.add(bm_box(0.01, y1 - y0, 0.20), 'PanelSlate', (Dp + 0.005, (y0 + y1) / 2, 0.10))
    ring_ = offset_poly(ccw(BB_OPEN), 0.025)
    for q in stroke(ring_, 0.05):
        a.add(bm_extrude(q, 0.0, 0.02, back=False), 'ChromeTrim', mat=YZ_CABIN)
    a.add(bm_box(0.06, 2.20, 0.12, 0.01, 1), 'PanelSlate', (-0.03, -0.55, 2.06))          # track: HF Y -55..+165
    SG = T(-0.004, 0, 2.22) @ FACE['-X']
    a.add(bm_extrude(rrect(0.64, 0.16, 0.02, 2), 0.0, 0.004, back=False), 'HullCream', mat=SG)
    a.add(bm_rim(rrect(0.66, 0.18, 0.025, 2), rrect(0.64, 0.16, 0.02, 2), -0.002, 0.005), 'PanelSlate', mat=SG)
    text(a, 'FLIGHT DECK', 0.06, 'Ink', SG, 0, 0.025, 0.0045, max_w=0.60, res=2)
    text(a, "CREW ONLY. KNOCK, WE'LL PRETEND WE DIDN'T HEAR.", 0.013, 'Ink', SG, 0, -0.05, 0.0045, max_w=0.60, res=2)
    a.socket('DoorLeaf', (-0.01, 0, 0))
    a.socket('Fore_Extinguisher', mat=T(0, 1.20, 1.00) @ R(0, 0, 180))
    a.socket('CrewQuarters', (-0.80, 0, 0))
    for pc in (clip(SH_REGION, 1, 0, -0.5), clip(SH_REGION, -1, 0, -0.5), clip(clip(clip(SH_REGION, -1, 0, 0.5), 1, 0, 0.5), 0, -1, -2.0)):
        ys = [p[0] for p in pc]; zs = [p[1] for p in pc]
        a.col((Dp, max(ys) - min(ys), max(zs) - min(zs)), (Dp / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))


# ================================================================ L1 6-7. the windshield frames (ship frame S, Blender metres)
WS_G0 = hf(2268, 0, 94)                         # SOCKET_Glass: the sill line on the glass plane (deck axes)
WS_A = math.radians(40)
WS_U = Vector((0, -1, 0))                       # pane u: the reader's right = starboard
WS_V = Vector((-math.cos(WS_A), 0, math.sin(WS_A)))     # up the slope (aft and up)
WS_N = WS_U.cross(WS_V)                         # toward the cabin (down and aft)
PF_S = Matrix((WS_U, WS_V, WS_N)).transposed().to_4x4()
PF_S.translation = WS_G0
WS_PANES = {'Pilot': rrect(0.90, 1.00, 0.12, 3, -0.50, 0.50), 'Copilot': rrect(0.90, 1.00, 0.12, 3, 0.50, 0.50)}
WS_HINGE_U = 1.01
SP_B0, SP_W, SP_H = 0.0, 0.50, 0.60             # side panes (brief): inner edge on the hinge line at +-101, 50 outboard x 60 up the slope
SP_A0 = 0.50                                     # side pane centre up the slope


def side_frame(s):
    """Side pane frame (s = +1 copilot / starboard, -1 pilot / port): origin at the pane centre, +Y up the slope, +Z toward
    the cabin; the plane is the front plane turned 45 deg about the hinge line (u = s * 1.01) so it faces out and up."""
    H = WS_G0 + WS_U * (s * WS_HINGE_U)
    w = math.cos(math.radians(45)) * WS_U * s + math.sin(math.radians(45)) * WS_N
    xd = w.normalized()
    zd = xd.cross(WS_V)
    cab = Vector((21.2, 0, 1.22)) - H
    if zd.dot(cab) < 0:
        xd = -xd
        zd = xd.cross(WS_V)
    m = Matrix((xd, WS_V, zd)).transposed().to_4x4()
    m.translation = H + w.normalized() * (SP_B0 + SP_W / 2) + WS_V * SP_A0
    return m, H, w.normalized(), zd


SF_S = {s: side_frame(s) for s in (1, -1)}
SP_OUT = rrect(SP_W, SP_H, 0.10, 3)


def pane_frames():
    """[(name, frame S, outline 2D)] for the four panes; front panes in PF_S, side panes in their own frames."""
    out = [(k, PF_S, v) for k, v in WS_PANES.items()]
    out += [('Side_Copilot', SF_S[1][0], SP_OUT), ('Side_Pilot', SF_S[-1][0], SP_OUT)]
    return out


def ws_planes(off):
    """Clamp planes (point, outward normal) for the glass planes moved off metres toward the cabin (negative: outside)."""
    P = [(WS_G0 + WS_N * off, -WS_N)]
    for s in (1, -1):
        m, H, w, zd = SF_S[s]
        P.append((H + zd * off, -zd))
    return P


def clamp_pt(p, c, planes):
    d = p - c
    t = 1.0
    for P, n_ in planes:
        if (p - P).dot(n_) > 0:
            dn = d.dot(n_)
            if dn > 1e-9:
                t = min(t, (P - c).dot(n_) / dn)
    return c + d * t


# ================================================================ L1 6. cockpit shell
CK_X0 = 18.15
CK_HW = [(1815, 2.0), (1950, 2.0), (2050, 1.98), (2120, 1.94), (2191, 1.86), (2250, 1.72), (2268, 1.68)]
CK_ROOF = [(1815, 3.50), (1950, 3.50), (2050, 2.88), (2120, 2.22), (2191, 1.80), (2268, 1.80)]
CK_XS = [1815, 1850, 1896, 1904, 1950] + list(range(1960, 2262, 10)) + [2262]
CK_ZC = 0.90
CK_BAND, CK_BAND_Z, CK_BAND_CONE = 0.15, 0.002, 0.005   # pane frame bands (dash-gap fix): width, outside the glass, cone clearance
CK_CULL_D = 0.25                                 # skin in front of a band or pane up to this far is dropped (the hinge-foot crumple)
CK_CULL_CONE = (0.0, 0.025, 1.40)   # ...where the band clears the cone by this past CK_BAND_CONE: 0 below Z 140 (the strut
#                                      feet), 2.5 cm above (at the hinge tops less opens space past the bands)
CK_CUT = (-0.06, 0.06)                           # pane hole cutters' depth about the glass planes (was +-0.30: cut across the creases)


def ck_section(X):
    """Inner base section at HF X (cm): port floor corner, port wall, the 24-facet roof, starboard; (y, z) Blender."""
    hw, roof = lerp_tab(CK_HW, X), lerp_tab(CK_ROOF, X)
    zs = SH_WALL if roof - SH_WALL >= 0.3 else roof - 0.3
    port = [(hw, 0.0), (hw, 0.60), (hw, 0.75), (hw, zs)]
    port += [(hw * math.cos(math.radians(7.5 * k)), zs + (roof - zs) * math.sin(math.radians(7.5 * k))) for k in range(1, 13)]
    star = [(-y, z) for y, z in reversed(port[:-1])]
    return port + star


def ck_rows():
    planes = ws_planes(0.02)
    rows = []
    for X in CK_XS:
        x = X / 100.0
        c = Vector((x, 0, CK_ZC))
        row = [clamp_pt(Vector((x, y, z)), c, planes) for y, z in ck_section(X)]
        if X >= 1850:                               # Review 1 fix 2: the lower walls taper to stay 5+ cm inside the cone
            for p in row:
                lim = cone_y_limit(X, p.z)
                if abs(p.y) > lim:
                    p.y = math.copysign(max(lim, 0.0), p.y)
        for k in (0, 1, 2, -1, -2, -3):             # Jake's folds: the lower band is one straight, fold-free panel
            row[k].y = math.copysign(min(abs(row[k].y), ck_lower_w(X, row[k].z)), row[k].y)
        if X >= 2150:                               # the windshield-post sliver: see ck_hinge_foot
            for k3, k2 in ((3, 2), (-4, -3)):
                ck_hinge_foot(X, row[k3], row[k2], planes)
        rows.append(row)
    return rows


def ck_hinge_foot(X, p3, p2, planes):
    """The windshield-post sliver (Jake): near the nose the radial clamp lays a row's wall-top point (p3) on the front
    glass plane just inboard of the hinge line, so the quad up from the rail point (p2) cut across the side window's
    lower corner, 6-23 cm inside the glass: the pane cutter trimmed it into the pale crumpled sliver at the foot of
    each outer hinge strut. Where p3 is on the front plane, it slides outward along it (same X and height) to the
    hinge line: as far as the glass planes (2 cm inside) and the cone limit allow. The quad from the rail then lies on
    the side pane's plane, where the pane cut opens it, and the skin above follows the front plane."""
    s = 1.0 if p3.y >= 0 else -1.0

    def ok(y):
        q = Vector((p3.x, s * y, p3.z))
        return all((q - P).dot(n_) <= 1e-6 for P, n_ in planes) and y <= cone_y_limit(X, p3.z)
    lo, hi = abs(p3.y), abs(p2.y)
    if hi <= lo + 0.01 or not ok(lo + 0.01):
        return
    for _ in range(24):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if ok(mid) else (lo, mid)
    p3.y = s * lo


CK_RAIL = 0.75                                   # top of the lower band (walnut dado 0-0.60, orange rail 0.60-0.75)
_CK_LW = []


def _ck_concave_fit(xs, f):
    """A non-increasing concave fit under the samples f: the running minimum of f, its concave hull, then wherever the
    hull overshoots a sample it is clipped (worst first) by the level or falling line through that sample that loses
    the least width. Each clip is a min with such a line, so the fit stays concave and never widens toward the nose."""
    f = [min(f[:i + 1]) for i in range(len(f))]
    hull = []
    for pt in zip(xs, f):
        while len(hull) >= 2 and ((hull[-1][0] - hull[-2][0]) * (pt[1] - hull[-2][1])
                                  - (hull[-1][1] - hull[-2][1]) * (pt[0] - hull[-2][0])) >= 0:
            hull.pop()
        hull.append(pt)
    g = [lerp_tab(hull, x) for x in xs]
    n = len(xs)
    for _ in range(n):
        i = max(range(n), key=lambda j: g[j] - f[j])
        if g[i] - f[i] <= 1e-6:
            break
        best = None
        for sl in [k_ * 0.0001 for k_ in range(-150, 1)]:
            gn = [min(gj, f[i] + sl * (x - xs[i])) for gj, x in zip(g, xs)]
            lost = sum(a_ - b_ for a_, b_ in zip(g, gn))
            if best is None or lost < best[0]:
                best = (lost, gn)
        g = best[1]
    return g


def ck_lower_w(X, z=0.0):
    """Half-width of the lower wall band (floor to the rail) at HF X (cm) and height z. Jake's folds fix: the band used
    to follow the cone at every height (cone_y_limit per point, then the 6 cm slide), so it creased wherever the nose
    cone's facets pinch in. Now the band is one straight panel per side from its foot A(X) (z 0) to the rail C(X)
    (z CK_RAIL). Per station, A is the tightest cone limit at the floor (z -0.02 and 0), C the cone limit at the rail,
    lowered until the straight line A..C clears the cone at every height (all 1.2 cm more than the 6 cm the slide
    wants; aft of the cone, X < 1850, the cabin's 2.00). Along the ship, from bulkhead B, A and C are each fitted
    concave and non-increasing (_ck_concave_fit): the wall runs flat, then only ever turns in toward the nose and
    never folds; across a pinch it is a flat panel inside the tightest point."""
    if X < 1815:
        return lerp_tab(CK_HW, X)
    if not _CK_LW:
        xs = list(range(1815, 2270, 5))
        zs = [k * 0.05 for k in range(int(CK_RAIL / 0.05) + 1)]
        A, C = [], []
        for x in xs:
            w = lerp_tab(CK_HW, x)
            lim = {zz: (cone_y_limit(x, zz) - 0.012 if x >= 1850 else w) for zz in zs + [-0.02]}
            a_ = min(w, lim[-0.02], lim[0.0])
            c_ = min(w, lim[zs[-1]])
            for zz in zs:                           # the straight foot-to-rail line must clear the cone everywhere
                t = zz / CK_RAIL
                if t > 0 and a_ + (c_ - a_) * t > lim[zz]:
                    c_ = a_ + (lim[zz] - a_) / t
            A.append(a_)
            C.append(min(c_, w))
        gA, gC = _ck_concave_fit(xs, A), _ck_concave_fit(xs, C)
        _CK_LW.extend(zip(xs, gA, gC))
        print('LAYOUT LOWERWALL half-width foot / rail (HF X: cm): ' + ', '.join(
            f'{x}: {ga * 100:.1f}/{gc * 100:.1f}' for x, ga, gc in list(zip(xs, gA, gC))[::6]))
    a_ = lerp_tab([(x, ga) for x, ga, gc in _CK_LW], X)
    c_ = lerp_tab([(x, gc) for x, ga, gc in _CK_LW], X)
    return a_ + (c_ - a_) * min(max(z, 0.0), CK_RAIL) / CK_RAIL


def ck_wall_y(X, z):
    """The shell's inner wall half-width at HF X (cm) and height z: the flat lower band up to the rail, then the
    straight run from the rail up to the wall top (cone-clamped), as the skin's quads are."""
    w = lerp_tab(CK_HW, X)
    if z <= CK_RAIL:
        return min(w, ck_lower_w(X, z))
    if X < 1850:
        return w
    lw = ck_lower_w(X, CK_RAIL)
    roof = lerp_tab(CK_ROOF, X)
    zt = SH_WALL if roof - SH_WALL >= 0.3 else roof - 0.3
    if z >= zt:
        return min(w, cone_y_limit(X, z))
    up = min(w, cone_y_limit(X, zt))
    return min(lw + (up - lw) * (z - CK_RAIL) / (zt - CK_RAIL), cone_y_limit(X, z))


def _sl_cockpit_shell():
    a = Asset('SM_Ship_CockpitShell', 'Cockpit shell (ship layout), one mesh from bulkhead B (HF X 1815) to the kick panel (X 2262): floor, walls and roof in the cabin finish (Hull Cream, walnut dado 0-60, orange stripe 60-75, a cream rib with a chrome cap at X 1900, a dome light at X 1880), the tube to X 1950 then the roof falling in one curve (24 facets round) into the plane of the windshield (40 deg above horizontal, 2 cm inside the glass), which it continues aft to about X 2100; the windshield: two front panes 90 W x 100 along the slope (corners r 12) either side of a 10 cm chrome centre post, two side panes 44 x 60 on the cheeks (the front plane turned 45 deg about the hinge lines at HF Y +-101), each with a slate reveal from the inside skin to the nose cone\'s skin (12 deep) and a chrome ring 6 wide / 2.5 proud on the inside, 16 chrome rivets on the front panes\' top frame; the slate kick panel X 2262-2268 from the floor to the sill; slate floor with the orange runner from the door to the seats. Pivot: HF (1815, 0, 0), HF axes. Sockets Glass (HF (2268, 0, 94), deck axes, no tilt: glass, reticle, overlays, junk), Console (HF (2210, 0, 0)), BoardMount (on the roof above the board, +Z into the cockpit, +X down the slope toward the nose), Pane_Pilot / Pane_Copilot (front pane centres on the glass plane, +Z toward the cabin, +X up the slope). UCX: floor slab, wall and roof slabs, one thin box at each pane\'s glass plane, the kick panel box.')
    L0 = T(-CK_X0, 0, 0)
    rows = ck_rows()
    swf = lambda c: 'WalnutVeneer' if c.z < 0.60 else ('ShuttleOrange' if c.z < 0.75 else 'HullCream')
    nk = len(rows[0]) - 1
    swk = lambda k: 'WalnutVeneer' if k in (0, nk - 1) else ('ShuttleOrange' if k in (1, nk - 2) else 'HullCream')
    # facing: toward the section's clamp centre (z CK_ZC), and on the glass planes the plane's cabin side (dash-gap fix:
    # the old rule aimed at z 1.4 and turned the skin faces under the windshield outward, so Unreal culled the skin
    # round the sill and the pane corners and showed space through the glass behind it)
    wpl = ws_planes(0.02)
    skin = grid_bm(rows, swf, lambda c: next((-n_ for P, n_ in wpl if abs((c - P).dot(n_)) < 0.03),
                                             Vector((0, -c.y, CK_ZC - c.z))), sw_k=swk)
    cut = []
    for nm, F, outl in pane_frames():
        c_ = bm_uv(bm_extrude(outl, *CK_CUT), 'Ink')
        cut.append(bm_xf(c_, F))
    a.bm.faces.ensure_lookup_table()
    sk0 = len(a.bm.faces)
    a.add(bool_cut_ht(skin, cut), None, mat=L0, keep_uv=True, smooth_angle=30)
    a.bm.faces.ensure_lookup_table()
    sk1 = len(a.bm.faces)                       # the skin's faces: a.bm.faces[sk0:sk1] (later parts append after them)
    # reveals (inside skin +0.02 -> the cone skin -0.10), chrome rings, the post, rivets
    for nm, F, outl in pane_frames():
        o = ccw(outl)
        ring = [(Vector((x, y, 0.02)), Vector((x, y, -0.10))) for x, y in o]
        quads = []
        for k in range(len(o)):
            (a0, b0), (a1, b1) = ring[k], ring[(k + 1) % len(o)]
            cen = Vector((0, 0, 0)) if nm in ('Side_Copilot', 'Side_Pilot') else Vector((-0.5 if nm == 'Pilot' else 0.5, 0.5, 0))
            mid = (a0 + a1) / 2
            quads.append(face([a0, a1, b1, b0], Vector((cen.x - mid.x, cen.y - mid.y, 0))))
        polys_add(a, quads, 'PanelSlate', mat=L0 @ F)
        a.add(bm_rim(offset_poly(o, 0.06), o, 0.02, 0.045), 'ChromeTrim', mat=L0 @ F)
    a.add(bm_box(0.10, 1.0, 0.02), 'ChromeTrim', mat=L0 @ PF_S @ T(0, 0.5, 0.03))
    for k in range(16):
        u_ = (-0.92 + 0.84 * (k % 8) / 7) * (1 if k < 8 else -1)
        a.add(rivet(0.01, 5), 'ChromeTrim', mat=L0 @ PF_S @ T(u_, 1.035, 0.02))
    # kick panel: the last row's section, a slate face looking aft, and the slab behind it
    last = rows[-1]
    cen = sum(last, Vector()) / len(last)
    kick = [face([cen, p, q], (-1, 0, 0)) for p, q in zip(last, last[1:])]
    polys_add(a, kick, 'PanelSlate', mat=L0)
    # floor: slate prism following the half-width, orange runner 100 wide from the door to the seats (X 2030)
    fl = [(X / 100.0, min(r_[0].y, ck_wall_y(X, -0.02))) for X, r_ in zip(CK_XS, rows)]
    fpoly = [(x, y) for x, y in fl] + [(x, -y) for x, y in reversed(fl)]
    a.add(bm_extrude(fpoly, -0.02, 0.0), 'PanelSlate', mat=L0)      # 2 thick: the belly rises under the kick panel
    # floor fillet (dash-gap fix, then Jake's folds): the floor's edge is the flat lower wall's foot; a 2 cm walnut
    # fillet at 45 deg laps the seam (2 cm onto the floor, 2 cm up the wall) so no ray slips between the two parts.
    cove = []
    for sy in (1, -1):
        for (X0, r0), (X1, r1) in zip(zip(CK_XS, rows), zip(CK_XS[1:], rows[1:])):
            w0 = r0[0] if sy > 0 else r0[-1]
            w1 = r1[0] if sy > 0 else r1[-1]
            f0 = Vector((w0.x, w0.y - sy * 0.02, 0.0005))
            f1 = Vector((w1.x, w1.y - sy * 0.02, 0.0005))
            u0 = Vector((w0.x, w0.y, w0.z + 0.02))
            u1 = Vector((w1.x, w1.y, w1.z + 0.02))
            cove.append(face([f0, f1, u1, u0], (0, -sy, 1)))
    polys_add(a, cove, 'WalnutVeneer', mat=L0)
    a.add(bm_box(2.15, 0.92, 0.005), 'ShuttleOrange', mat=L0 @ T(18.15 + 1.075, 0, 0.0025))
    for sy in (-1, 1):
        a.add(bm_box(2.15, 0.04, 0.005), 'CabinTeal', mat=L0 @ T(18.15 + 1.075, sy * 0.48, 0.0025))
    # rib at 1900 (cream, chrome cap), dome light at 1880
    rib_only(a, 19.00 - CK_X0)
    a.add(bm_cyl(0.23, 0.04, 16, bev=0.01), 'ChromeTrim', (18.80 - CK_X0, 0, SH_TOP - 0.02))
    a.add(bm_sphere(0.18, 16, 8), 'Starlight_Glow', mat=M((18.80 - CK_X0, 0, SH_TOP - 0.03), scale=(1, 1, 0.55)))
    # Review 1 fix 2: whatever is still within 6 cm of the cone's skin (the rib's foot at X 1900, the skin where the cone's
    # 32 facets chord across the windshield flats' creases) slides toward the section centre until it is 6 cm clear;
    # the pane reveals and frames (outside the glass planes) reach the cone by design and stay
    gp = ws_planes(0.0)
    for v in a.bm.verts:
        p = Vector(v.co) + Vector((CK_X0, 0, 0))
        if p.x < 18.50 or min((P - p).dot(nn) for P, nn in gp) < 0 or cone_clearance(p) >= 0.06:
            continue
        c = Vector((p.x, 0, CK_ZC))
        lo, hi = 0.0, 1.0
        for _ in range(20):
            mid = (lo + hi) / 2
            if cone_clearance(c.lerp(p, mid)) >= 0.06:
                lo = mid
            else:
                hi = mid
        v.co = c.lerp(p, lo) - Vector((CK_X0, 0, 0))
    # pane frame bands (dash-gap fix): the skin's window holes come from an open-sheet boolean, which tore the skin
    # between each front pane and its side pane and left ragged gaps to space at the hinge corners. A flat Hull Cream
    # band 15 cm wide round every pane, 2 mm outside the glass plane (2.2 cm behind the skin, like the reveals it
    # meets), backs the skin there: where the skin is whole it hides the band, where the boolean left a gap the band
    # reads as more cream skin. Each band runs 2 cm past its own hinge line so the bands of two planes overlap, and each
    # outer point is pulled in along the band toward the pane until it is 5 mm inside the cone (the cone's mullion at the
    # hinges is only 1 cm outside the glass planes). Built after the cone slide so it stays flat and faces the cabin.
    # band footprints (each pane's outline grown by CK_BAND, cut at its hinge as the band is), in each pane's frame
    def band_outline(nm, F, outl):
        ob = offset_poly(ccw(outl), CK_BAND)
        if nm in ('Side_Copilot', 'Side_Pilot'):
            hx = (F.inverted() @ (WS_G0 + WS_U * ((1 if nm == 'Side_Copilot' else -1) * WS_HINGE_U))).x
            y0 = min(y for x, y in outl)                       # the side pane's bottom; the band's bottom edge goes
            ys = -SP_A0 - CK_BAND                              # down to the sill line - CK_BAND, like the front band's
            return [((max(x, hx - 0.02) if hx < 0 else min(x, hx + 0.02)), ys if y < y0 else y) for x, y in ob]
        return [(max(-WS_HINGE_U - 0.02, min(WS_HINGE_U + 0.02, x)), y) for x, y in ob]

    def in_poly(x, y, P):
        c = False
        for i in range(len(P)):
            (x0, y0), (x1, y1) = P[i - 1], P[i]
            if (y0 > y) != (y1 > y) and x < x0 + (y - y0) * (x1 - x0) / (y1 - y0):
                c = not c
        return c
    band, fps = [], []
    for nm, F, outl in pane_frames():
        o = ccw(outl)
        ob = band_outline(nm, F, outl)
        pi = [F @ Vector((x, y, -CK_BAND_Z)) for x, y in o]
        po = []
        for P0, (x, y) in zip(pi, ob):
            P1 = F @ Vector((x, y, -CK_BAND_Z))
            lo, hi = 0.0, 1.0
            if cone_clearance(P1) < CK_BAND_CONE:
                for _ in range(16):
                    mid = (lo + hi) / 2
                    if cone_clearance(P0.lerp(P1, mid)) >= CK_BAND_CONE:
                        lo = mid
                    else:
                        hi = mid
                P1 = P0.lerp(P1, lo)
            po.append(P1)
        Fi_ = F.inverted()
        fps.append(((L0 @ F).inverted(), [tuple((Fi_ @ P)[:2]) for P in po], F,
                    0.06 if nm in ('Side_Copilot', 'Side_Pilot') else CK_CULL_D))
        zc = F.to_3x3() @ Vector((0, 0, 1))
        n = len(o)
        band += [face([po[k], po[(k + 1) % n], pi[(k + 1) % n], pi[k]], zc) for k in range(n)
                 if (po[k] - pi[k]).length > 0.002 or (po[(k + 1) % n] - pi[(k + 1) % n]).length > 0.002]
    polys_add(a, band, 'HullCream', mat=L0)
    # skin cull (Review: the crumpled patch at the hinge struts' feet): where the window frames fold from the front
    # plane into the side panes, the 6 cm cone slide crumples the skin, and with its faces now wound to the cabin the
    # crumple shows above the glare shield (big skin triangles from each front pane's outer bottom corner, 6-23 cm in
    # front of the glass, down to the wall at the sill corner; ck_hinge_foot removes the biggest of them at the source).
    # A skin face is dropped when its corners, edge midpoints and centre all lie in front of some pane's band or glass
    # (within CK_CULL_D of a front pane's plane, 6 cm of a side pane's, inside the band's outer edge as built) where that
    # band clears the cone by CK_BAND_CONE plus CK_CULL_CONE: behind it is the flat band or the window. At the hinge
    # tops the cone is too close for a band, so the skin stays. LAYOUT SEETHROUGH checks nothing opens.
    a.bm.faces.ensure_lookup_table()
    drop = []
    def on_band(co):
        for Fi, P, F, dmax in fps:
            q = Fi @ co
            if -0.01 <= q.z <= dmax and in_poly(q.x, q.y, P) and \
                    cone_clearance(F @ Vector((q.x, q.y, -CK_BAND_Z))) >= CK_BAND_CONE + \
                    CK_CULL_CONE[co.z >= CK_CULL_CONE[2]]:
                return True
        return False
    vok = {}
    for f in a.bm.faces[sk0:sk1]:
        for v in f.verts:
            if v not in vok:
                vok[v] = on_band(v.co)
        if all(vok[v] for v in f.verts) and on_band(f.calc_center_median()) and \
                all(on_band((e.verts[0].co + e.verts[1].co) / 2) for e in f.edges):
            drop.append(f)
    bmesh.ops.delete(a.bm, geom=drop, context='FACES_ONLY')
    print(f'LAYOUT SKINCULL SM_Ship_CockpitShell: {len(drop)} skin faces on the pane frame bands dropped (the bands show there)')
    # non-planar faces (the cone slide and the wall taper bend some quads) are split here, so LAYOUT SEETHROUGH, the
    # FBX and Unreal all see the same triangles (Unreal's own split of a bent quad can face the other way)
    a.bm.faces.ensure_lookup_table()
    bent = [f for f in a.bm.faces if len(f.verts) > 3 and
            max(abs((v.co - f.verts[0].co).dot(f.normal)) for v in f.verts) > 0.001]
    bmesh.ops.triangulate(a.bm, faces=bent, quad_method='BEAUTY', ngon_method='EAR_CLIP')
    print(f'LAYOUT BENT SM_Ship_CockpitShell: {len(bent)} non-planar faces triangulated before export')
    # sockets
    a.socket('Glass', tuple(WS_G0 - Vector((CK_X0, 0, 0))))
    a.socket('Console', (22.10 - CK_X0, 0, 0))
    a.socket('BoardMount', mat=L0 @ SHIPL['board_mount'])
    for nm, u_ in (('Pane_Pilot', -0.5), ('Pane_Copilot', 0.5)):
        a.socket(nm, mat=L0 @ PF_S @ T(u_, 0.5, 0) @ R(0, 0, 90))
    # collision: floor, wall and roof slabs (convex patches of the skin pushed 12 out), panes, kick panel
    a.col(((22.62 - CK_X0), 4.16, 0.15), ((22.62 - CK_X0) / 2, 0, -0.075))
    # Jake's folds: the lower band (floor to rail) gets its own slabs, 2 stations long aft of X 2120 and one station
    # (10 cm) long forward of it where the wall turns in (two bulge 12 cm), pushed out sideways, so each hull hugs the wall; the band and roof slabs above start at the rail, the nose chunk split in two
    # (one hull over the whole pinch bridged 30 cm into the cabin by the console's cheek).
    i_turn = next(i for i, X in enumerate(CK_XS) if X >= 2120)    # forward of here the wall turns in: one station each
    starts = list(range(0, i_turn, 2)) + list(range(i_turn, len(rows) - 1))
    for sy, ks in ((1, (0, 1, 2)), (-1, (-1, -2, -3))):
        for i0, i1 in zip(starts, starts[1:] + [len(rows) - 1]):
            pts = []
            for r_ in rows[i0:i1 + 1]:
                for k in ks:
                    p = r_[k] - Vector((CK_X0, 0, 0))
                    pts += [p + Vector((0, sy * 0.01, 0)), p + Vector((0, sy * 0.13, 0))]
            pts += [q - Vector((0, 0, 0.06)) for q in pts if q.z < 0.01]        # down into the floor slab
            a.col_hull([tuple(q) for q in pts])
    # wall and roof above the rail (cockpit walls review: the fixed sections sagged up to 28 cm into the cabin over the
    # curve and were not mirrored): each side's skin from the rail to the crown starts as a few patches; a patch whose
    # hull holds any point CK_UCX_FIT inside its own surface is split along its longer side, until each hull hugs it.
    # The starboard patches are the port ones mirrored (row index k <-> len - 1 - k).
    nk = len(rows[0])

    def pt(i, k):
        return rows[i][k] - Vector((CK_X0, 0, 0))

    def patch_pts(i0, i1, k0, k1):
        out_ = []
        for i in range(i0, i1 + 1):
            for k in range(k0, k1 + 1):
                p = rows[i][k]
                o_ = Vector((0, p.y, p.z - CK_ZC)).normalized()
                out_ += [pt(i, k) + o_ * 0.005, pt(i, k) + o_ * 0.13]
        return out_

    def patch_ok(i0, i1, k0, k1):
        P = hull_planes(patch_pts(i0, i1, k0, k1))
        for i in range(i0, i1):
            for k in range(k0, k1):
                q00, q10, q01, q11 = pt(i, k), pt(i + 1, k), pt(i, k + 1), pt(i + 1, k + 1)
                n_ = (q11 - q00).cross(q01 - q10)
                c_ = (q00 + q10 + q01 + q11) / 4
                ctr = Vector((c_.x, 0, CK_ZC))
                if n_.length < 1e-9:
                    continue
                n_.normalize()
                if n_.dot(ctr - c_) < 0:
                    n_ = -n_
                for s_ in (0.0, 0.5, 1.0):
                    for t_ in (0.0, 0.5, 1.0):
                        q = (q00 * (1 - s_) + q10 * s_) * (1 - t_) + (q01 * (1 - s_) + q11 * s_) * t_ + n_ * CK_UCX_FIT
                        if all((q - c).dot(m) < -0.001 for c, m in P):
                            return False
        return True

    def split(i0, i1, k0, k1, out_):
        if (i1 - i0 == 1 and k1 - k0 == 1) or patch_ok(i0, i1, k0, k1):
            out_.append((i0, i1, k0, k1))
            return
        li = (pt(i1, (k0 + k1) // 2) - pt(i0, (k0 + k1) // 2)).length
        lk = (pt((i0 + i1) // 2, k1) - pt((i0 + i1) // 2, k0)).length
        if (li >= lk and i1 - i0 > 1) or k1 - k0 == 1:
            m = (i0 + i1) // 2
            split(i0, m, k0, k1, out_); split(m, i1, k0, k1, out_)
        else:
            m = (k0 + k1) // 2
            split(i0, i1, k0, m, out_); split(i0, i1, m, k1, out_)
    patches = []
    kc = (nk - 1) // 2                                   # the crown
    for i0, i1 in ((0, 4), (4, 12), (12, 24), (24, len(rows) - 1)):
        for k0, k1 in ((2, 3), (3, 9), (9, kc)):
            split(i0, i1, k0, k1, patches)
    for i0, i1, k0, k1 in patches:
        for kk0, kk1 in ((k0, k1), (nk - 1 - k1, nk - 1 - k0)):
            a.col_hull([tuple(q) for q in patch_pts(i0, i1, kk0, kk1)])
    print(f'LAYOUT UCX SM_Ship_CockpitShell: {len(patches)} wall/roof patches a side above the rail')
    for nm, F, outl in pane_frames():
        xs_ = [p[0] for p in outl]; ys_ = [p[1] for p in outl]
        a.col((max(xs_) - min(xs_), max(ys_) - min(ys_), 0.02),
              mat=L0 @ F @ T((max(xs_) + min(xs_)) / 2, (max(ys_) + min(ys_)) / 2, -0.01))
    a.col((0.06, 2 * 1.68, 0.95), (22.65 - CK_X0, 0, 0.475))
    SHIPL['ck_rows'] = rows
    sl_ucx_wall_check(a)


def hull_planes(pts):
    """(point, outward normal) of each face of the convex hull of pts."""
    b = bmesh.new()
    vs = [b.verts.new(q) for q in pts]
    bmesh.ops.convex_hull(b, input=vs)
    for v in [v for v in b.verts if not v.link_faces]:
        b.verts.remove(v)
    g = sum((v.co for v in b.verts), Vector()) / max(len(b.verts), 1)
    P = []
    for f in b.faces:
        c, n_ = f.calc_center_median(), f.normal.copy()
        if n_.length < 1e-9:
            continue
        P.append((c, n_ if (c - g).dot(n_) >= 0 else -n_))     # outward: away from the hull's centroid
    b.free()
    return P


CK_UCX_FIT = float(os.environ.get('CK_UCX_FIT', '0.02'))    # m: a wall/roof patch hull may sag this far into the cabin
CK_UCX_MAX = 0.03                 # m: no shell hull may stand further than this in front of the visible wall or roof


def sl_ucx_wall_check(a):
    """LAYOUT UCXWALL (cockpit walls review): per side, rays go sideways from the centre line (HF X 1830-2260 every
    10, Z 5-235 every 10) to the shell's render mesh (rays through a window, or starting inside a hull, are skipped);
    from each hit the check steps back along the ray until no UCX hull contains the point, and scales that by the
    face's slope (the depth normal to the face). That is how far the collision stands in front of what the player sees (a hull sagging across a curved patch, or the wrong side's patch). Must be <= CK_UCX_MAX on each side."""
    from mathutils.bvhtree import BVHTree
    tree = BVHTree.FromBMesh(a.bm)
    hulls = []
    for pts in a.hulls:
        P = hull_planes(pts)
        lo = Vector([min(q[i] for q in pts) for i in range(3)])
        hi = Vector([max(q[i] for q in pts) for i in range(3)])
        hulls.append((lo, hi, P))
    for size, mat in a.cols:                                  # boxes too (floor, panes, kick panel)
        cs = [mat @ Vector((sx * size[0] / 2, sy * size[1] / 2, sz * size[2] / 2))
              for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        ctr = sum(cs, Vector()) / 8
        P = [(mat @ Vector(c * size[i] / 2 if i == j else 0 for j in range(3)),
              (mat.to_3x3() @ Vector(c if i == j else 0 for j in range(3))).normalized())
             for i in range(3) for c in (-1, 1)]
        hulls.append((Vector([min(q[i] for q in cs) for i in range(3)]), Vector([max(q[i] for q in cs) for i in range(3)]), P))

    def inside(q):
        for lo, hi, P in hulls:
            if all(lo[i] - 1e-4 <= q[i] <= hi[i] + 1e-4 for i in range(3)) and \
                    all((q - c).dot(n_) < -0.001 for c, n_ in P):
                return True
        return False
    panes = [((T(-CK_X0, 0, 0) @ F).inverted(), ccw(outl)) for nm_, F, outl in pane_frames()]

    def through_window(o, q):
        """True when o -> q crosses a pane's glass plane inside its outline (the hit is the reveal behind the glass)."""
        for Fi, ol in panes:
            a_, b_ = Fi @ o, Fi @ q
            if (a_.z > 0) != (b_.z > 0):
                t = a_.z / (a_.z - b_.z)
                c = a_.lerp(b_, t)
                n = len(ol)
                if all((ol[(i + 1) % n][0] - ol[i][0]) * (c.y - ol[i][1]) - (ol[(i + 1) % n][1] - ol[i][1]) * (c.x - ol[i][0]) >= 0
                       for i in range(n)):
                    return True
        return False
    res = {}
    for sy, nm in ((1, 'port'), (-1, 'starboard')):
        worst, where, n_bad = 0.0, None, 0
        for X in range(1830, 2261, 10):
            for zz in range(5, 236, 10):
                o = Vector((X / 100.0 - CK_X0, 0.0, zz / 100.0))
                loc, nrm, idx, dist = tree.ray_cast(o, Vector((0, sy, 0)), 3.0)
                if loc is None or nrm.y * sy > 0 or through_window(o, loc) or inside(o):    # back face: o is inside a part
                    continue
                back = lambda t: loc - Vector((0, sy, 0)) * t
                k, kmax = 0, min(80, int(dist / 0.005))
                while k < kmax and inside(back(0.005 * k + 0.001)):
                    k += 1
                if k == 0:
                    continue
                lo_, hi_ = 0.005 * (k - 1) + 0.001, 0.005 * k + 0.001        # refine the last step
                for _ in range(6):
                    mid = (lo_ + hi_) / 2
                    lo_, hi_ = (mid, hi_) if inside(back(mid)) else (lo_, mid)
                d = lo_ * abs(nrm.y)                               # back along the ray, as depth normal to the face
                if d > CK_UCX_MAX:
                    n_bad += 1
                if d > worst:
                    worst, where = d, (X, round(-loc.y * 100), round(loc.z * 100))
        res[nm] = worst
        print(f'LAYOUT UCXWALL SM_Ship_CockpitShell {nm}: the collision stands at most {worst * 100:.1f} cm in front of '
              f'the visible wall/roof (must be <= {CK_UCX_MAX * 100:.0f})' + (f' at HF {where}' if where else '') +
              (f'; {n_bad} samples over: FAIL' if n_bad else ': PASS'))
    return res


def rib_only(a, x_local):
    """One cream rib 8 wide with a chrome cap at local X (the tube part of the cockpit)."""
    arc = sh_arc()
    prof = [(SH_IR, 0.0), (SH_IR, SH_WALL)] + arc[1:-1] + [(-SH_IR, SH_WALL), (-SH_IR, 0.0)]
    nrm = [Vector((0, 1, 0)), Vector((0, 1, 0))] + [Vector((0, y, z - SH_WALL)).normalized() for y, z in arc[1:-1]] + \
          [Vector((0, -1, 0)), Vector((0, -1, 0))]
    xa, xb = x_local - 0.04, x_local + 0.04
    for i in range(len(prof) - 1):
        p, q = Vector((0, *prof[i])), Vector((0, *prof[i + 1]))
        n0, n1 = nrm[i], nrm[i + 1]
        ip, iq, op, oq = p - n0 * 0.12, q - n1 * 0.12, p + n0 * 0.01, q + n1 * 0.01
        a.add(bm_hexa([(xa, ip.y, ip.z), (xa, iq.y, iq.z), (xa, oq.y, oq.z), (xa, op.y, op.z),
                       (xb, ip.y, ip.z), (xb, iq.y, iq.z), (xb, oq.y, oq.z), (xb, op.y, op.z)]), 'HullCream')
        cp_, cq_ = p - n0 * 0.1205, q - n1 * 0.1205
        polys_add(a, [face([(x_local - 0.01, cp_.y, cp_.z), (x_local + 0.01, cp_.y, cp_.z), (x_local + 0.01, cq_.y, cq_.z),
                            (x_local - 0.01, cq_.y, cq_.z)], -(n0 + n1))], 'ChromeTrim')


# ================================================================ L1 7. glass and reticle (rebuild in place)
GL0 = T(*(-WS_G0))                               # S -> the Glass socket's local (deck axes)


def _sl_glass():
    global FD_GLINT0
    gl = rebuild('SM_FlightDeck_WindshieldGlass', 'Windshield glass (ship layout rebuild): four flat single-sided panes (normals toward the cabin) in the cockpit shell\'s frames: two front panes 90 W x 100 along the 40 deg slope (corners r 12, either side of the 10 cm centre post) and two side panes 44 x 60 on the cheeks; cartoon glint strips (5 and 2 wide, 35 and 25 long) in the upper outer corner of each front pane and the upper corner of each side pane, never inside the middle 60 cm of a front pane (vertex alpha 1; 0 elsewhere). Slot 0 = M_Windshield_Glass. Pivot at the cockpit shell\'s SOCKET_Glass (HF (2268, 0, 94), deck axes). No collision (the shell has a UCX at each pane).', nocol=True)
    gl.mats = [MAT_GLASS]
    for nm, F, outl in pane_frames():
        gl.add(bm_flat_polys([outl]), None, mat=GL0 @ F)
    FD_GLINT0 = len(gl.bm.faces)
    for nm, F, outl in pane_frames():
        if nm in ('Pilot', 'Copilot'):          # the outer 15 cm band of each front pane, upper half
            s = -1 if nm == 'Pilot' else 1
            strips = [strip2d((s * 0.875, 0.70), 0.35, 0.05, (0.0, 1.0)), strip2d((s * 0.825, 0.68), 0.25, 0.02, (0.0, 1.0))]
        else:
            strips = [strip2d((0.0, 0.12), 0.30, 0.05, (0.0, 1.0)), strip2d((0.08, 0.10), 0.20, 0.02, (0.0, 1.0))]
        clip_ = [clip_to(p, ccw(outl)) for p in strips]
        gl.add(bm_flat_polys([p for p in clip_ if p and len(p) >= 3], 0.0005), None, mat=GL0 @ F)


RT_C = (-0.58, 0.435)                            # the reticle point on the pilot pane (PF u, v): the level ray from PilotEye


def _sl_reticle():
    rt = rebuild('SM_FlightDeck_DockReticle', 'Docking reticle (ship layout rebuild, F7): painted on the pilot\'s front pane 3 mm in front of the glass\'s cabin face, centred where the level ray from PilotEye meets the glass (HF (2235, -58, 122), 43.5 up the slope): an orange ellipse 40 across by 62 along the slope (round from PilotEye: foreshortened by cos 50) with the hand-painted stroke (1.3-1.7), 0.4 Ink edges, ticks at 3 and 9 o\'clock 10 long and at 12 o\'clock 15 along the slope, no 6 o\'clock tick; the taped LINE UP HERE / (APPROX.) card below-left of the ring on the glass. Opaque MI_Palette, single-sided toward the cabin. Pivot at the cockpit shell\'s SOCKET_Glass, deck axes. Placed hidden until F7. No collision.', nocol=True)
    F = GL0 @ PF_S @ T(RT_C[0], RT_C[1], 0.003)
    sx, sy = 0.20, 0.31

    def ring(edge):
        out = []
        for k in range(32):
            q = []
            for kk, o_ in ((k, False), (k, True), (k + 1, True), (k + 1, False)):
                g = 2 * math.pi * kk / 32
                w_ = 0.015 + 0.002 * math.sin(3 * g + 1.0) + 0.0005 * math.sin(7 * g)
                d_ = (1 if o_ else -1) * (w_ / 2 + edge)
                q.append(((sx + d_) * math.cos(g), (sy + d_ * 1.0) * math.sin(g)))
            out.append(q)
        return out

    def ticks(edge):
        return [rect(sx + 0.012 - edge, -0.0075 - edge, sx + 0.112 + edge, 0.0075 + edge),
                rect(-sx - 0.112 - edge, -0.0075 - edge, -sx - 0.012 + edge, 0.0075 + edge),
                rect(-0.0075 - edge, sy + 0.012 - edge, 0.0075 + edge, sy + 0.162 + edge)]
    rt.add(bm_flat_polys(ring(0.004) + ticks(0.004), 0.0), 'Ink', mat=F)
    rt.add(bm_flat_polys(ring(0.0) + ticks(0.0), 0.0005), 'ShuttleOrange', mat=F)
    C = GL0 @ PF_S @ T(-0.86, 0.20, 0.003)
    rt.add(bm_flat_polys([rect(-0.065, -0.025, 0.065, 0.025)], 0.001), 'HullCream', mat=C)
    text(rt, 'LINE UP HERE', 0.012, 'Ink', C, 0, 0.008, 0.0015, max_w=0.12, res=2)
    text(rt, '(APPROX.)', 0.012, 'Ink', C, 0, -0.011, 0.0015, max_w=0.12, res=2)
    rt.add(bm_flat_polys([rot2(rect(-0.009, -0.02, 0.009, 0.02), -25, 0.06, 0.02)], 0.002), 'Regolith', mat=C)


# ================================================================ L1 8. console (rebuild in place, deck frame)
CN_HOOD = {'Dial_Speed': (0.89, 0.13), 'Dial_Fuel': (1.17, 0.12), 'Slot_Radar': (0.0, 0.14), 'Slot_HullDial': (-0.36, 0.13),
           'Slot_CopilotDial': (-0.72, 0.13)}
CN_BALL_Y = 0.58


def cn_hw(x):
    """Console plan half-width at deck x: 1.30 to x 0, then in to 0.95 at the front (x 0.40)."""
    return 1.30 if x <= 0 else 1.30 - 0.35 * x / 0.40


def _sl_console():
    cn = rebuild('SM_FlightDeck_Console', 'Flight-deck console widened for two (ship layout rebuild): 260 wide at the knee face (deck X -40), the full width to X 0, the outer ends angling in to 190 wide at the front (X +40); the F1 profile (walnut knee face with an orange stripe, walnut 22 deg main slope, slate hood face leaning back 11 deg with the instrument recesses and the course-ball well on the pilot\'s axis, slate lip with a flush chrome strip 3 deep on the shield\'s aft edge (Review 1: the round lip rod is gone)) with the glare shield sloping down 10 deg from the lip (Z 106) to the front edge (Z 96) and two slate wedges under the threat and crew bars; the centre pedestal between the seats (deck X -40 to -100, y +-12, top 72 front / 66 aft, walnut top inset, chrome edge strips) carrying the throttle and AUTO; the GOPHER SPACELINES plaque on the pedestal\'s aft face; the copilot\'s taped DUAL CONTROLS / OPTIONAL EXTRA. ASK AT THE DESK. card on the knee face. Pilot at -X, port (+Y). Pivot at floor centre (deck origin = HF (2210, 0, 0)) at the cockpit shell\'s SOCKET_Console; every control mounts on its sockets (sockets as ShipLayout_Brief section 8). UCX: knee block, slope wedge, hood block (2 cm under every panel), the pedestal.')
    body = bm_profile_y([(-0.40, 0.0), (0.40, 0.0), (0.40, 0.96), (-0.095, 1.06), (-0.095, 1.04), (-0.02, 1.04),
                         (-0.08, 0.74), (-0.40, 0.60)], -1.30, 1.30, tri=True)
    body = bm_uv(body, 'PanelSlate')
    cuts = [bm_xf(bm_uv(bm_cyl(r_, 0.05, 16), 'Ink'), fd_hood(y_) @ T(0, 0, 0.025 - FD_RECESS)) for y_, r_ in CN_HOOD.values()]
    cuts.append(bm_xf(bm_uv(bm_cyl(FD_BALL_HOLE, 0.36, 16), 'Ink'), fd_hood(CN_BALL_Y) @ T(0, 0, -0.16)))
    for sy in (-1, 1):                                       # the angled front ends
        wedge = [(0.0, sy * 1.30), (0.40, sy * 0.95), (0.60, sy * 0.95), (0.60, sy * 1.50), (0.0, sy * 1.50)]
        cuts.append(bm_uv(bm_extrude(ccw(wedge), -0.1, 1.3), 'PanelSlate'))
    for s_ in (1, -1):
        Fm = T(-22.10, 0, 0) @ SF_S[s_][0]
        cuts.append(bm_xf(bm_uv(bm_box(3.0, 3.0, 2.0), 'PanelSlate'), Fm @ T(0, 0, 0.07 - 1.0)))
    cn.add(bool_cut(body, cuts), None, mat=Matrix.Identity(4), keep_uv=True)
    cn.add(bm_box(0.01, 2.40, 0.44, 0.004, 1), 'WalnutVeneer', (-0.405, 0, 0.34))
    cn.add(bm_box(0.004, 2.40, 0.05), 'ShuttleOrange', (-0.412, 0, 0.525))
    cn.add(bm_box(0.32, 2.52, 0.01, 0.003, 1), 'WalnutVeneer', mat=fd_slope(FD_SMID, 0, 0.005))
    cn.add(bm_box(0.01, 2.56, 0.01), 'ChromeTrim', mat=fd_hood(0, 0.752, 0.005))
    # the glare lip trim (Review 1 fix 1; the old round rod floated over the hood row): a chrome strip 3 deep, 1 proud,
    # lying on the shield's slope at its aft edge; the 2 cm lip face stays slate (a cream face read as a bar over the dials)
    sa_ = math.degrees(math.atan2(0.10, 0.495))
    cn.add(bm_box(0.03, 2.40, 0.01), 'ChromeTrim', mat=T(-0.095, 0, 1.06) @ R(0, sa_, 0) @ T(0.015, 0, 0.005))
    gs = lambda x: 1.06 - (x + 0.095) * 0.10 / 0.495          # the glare shield's top
    for y_ in (0.12, -0.20):                                   # slate wedges: the bars sit level on the 10 deg shield
        w_ = 0.38 if y_ > 0 else 0.20
        cn.add(bm_profile_y([(-0.10, gs(-0.10) - 0.004), (0.02, gs(0.02) - 0.004), (0.02, 1.054), (-0.10, 1.054)],
                            y_ - w_ / 2, y_ + w_ / 2), 'PanelSlate')
    # pedestal
    ped = [(-1.00, 0.0), (-0.40, 0.0), (-0.40, 0.72), (-1.00, 0.66)]
    pb = bm_profile_y(ped, -0.12, 0.12, tri=False)
    bevel_sharp(pb, 0.015, 1)
    cn.add(pb, 'PanelSlate')
    PT = T(-0.70, 0, 0.69) @ R(0, -math.degrees(math.atan2(0.06, 0.60)), 0)
    cn.add(bm_box(0.54, 0.20, 0.006, 0.002, 1), 'WalnutVeneer', mat=PT @ T(0, 0, 0.003))
    for sy in (-1, 1):
        cn.add(bm_box(0.60, 0.012, 0.012), 'ChromeTrim', mat=PT @ T(0, sy * 0.114, 0.0))
    PLQ = T(-1.002, 0, 0.42) @ FACE['-X']
    cn.add(bm_box(0.21, 0.05, 0.004, 0.0015, 1), 'ChromeTrim', mat=PLQ @ T(0, 0, 0.002))
    text(cn, 'GOPHER SPACELINES', 0.016, 'Ink', PLQ, 0.0, 0, 0.0045, max_w=0.19, res=2)
    badge(cn, 0.03, PLQ @ T(0, 0.10, 0))
    # the copilot's card on the knee panel
    CC = T(-0.4105, -0.58, 0.35) @ FACE['-X'] @ R(0, 0, 3)
    cn.add(bm_flat_polys([rect(-0.11, -0.04, 0.11, 0.04)], 0.0), 'HullCream', mat=CC)
    text(cn, 'DUAL CONTROLS', 0.024, 'Ink', CC, 0, 0.012, 0.0005, max_w=0.20, res=2)
    text(cn, 'OPTIONAL EXTRA. ASK AT THE DESK.', 0.012, 'Ink', CC, 0, -0.022, 0.0005, max_w=0.20, res=2)
    for cx_, g in ((-0.11, 25), (0.11, -25)):
        cn.add(bm_flat_polys([rot2(rect(-0.008, -0.02, 0.008, 0.02), g, cx_, 0.03)], 0.001), 'Regolith', mat=CC)
    # Review 1 fix 2: the lower outer corners stay 2 cm inside the shell's tapered walls (so 5+ cm inside the cone)
    for v in cn.bm.verts:
        X = (v.co.x + 22.10) * 100.0
        lim = ck_wall_y(X, v.co.z) - 0.05              # 5 cm off the (flat, since Jake's folds) walls
        if v.co.z > 1.038 and v.co.x < -0.021:          # (the hood face itself is at X > -2.1 above Z 103.8)
            # Jake, 20 Dec 2026: the glare shield's overhang (the 2 cm lip and its chrome strip, aft of the hood face)
            # took the cone wall's width at its own X (127 at X 2200.5) while the hood face's top 7.5 cm forward stops
            # at 92 (the wall narrows fast there), so its ends stuck out as fins into the side panes. It now stops at
            # the hood face's top end: one flush end face from the shield top down the hood
            lim = min(lim, ck_wall_y((22.10 - 0.02) * 100.0, 1.04) - 0.05)
        if abs(v.co.y) > lim:
            v.co.y = math.copysign(lim, v.co.y)
    # sockets (deck frame)
    cn.socket('PilotSeat', (-1.08, 0.58, 0))
    cn.socket('CopilotSeat', (-1.08, -0.58, 0))
    cn.socket('YokePivot', (-0.55, 0.58, 0))
    cn.socket('CourseBall', (0.06, CN_BALL_Y, 0.89))
    for sk_, (y_, r_) in CN_HOOD.items():
        cn.socket(sk_, mat=fd_hood(y_) @ T(0, 0, -FD_RECESS))
    for sk_, s_, y_ in (('RadarKnob', FD_SMID, 0.0), ('LaunchKey', FD_SMID, 1.22), ('GyroToggle', FD_SMID + 0.08, 1.06),
                        ('SeatBeltPlate', FD_SMID - 0.06, 0.92), ('DoorAirPanel', FD_SMID, -0.72), ('Spare_1', FD_SMID, -0.40),
                        ('Spare_2', FD_SMID, -1.04)):
        cn.socket(sk_, mat=fd_slope(s_, y_, 0.01))
    PTr = R(0, -math.degrees(math.atan2(0.06, 0.60)), 0)
    pz = lambda x: 0.66 + (x + 1.00) * 0.06 / 0.60
    cn.socket('Throttle', mat=T(-0.62, 0.04, pz(-0.62)) @ PTr)
    cn.socket('Auto', mat=T(-0.88, 0.0, pz(-0.88)) @ PTr)
    cn.socket('ThreatBar', (-0.08, 0.12, 1.054))
    cn.socket('CrewBar', (-0.08, -0.20, 1.054))
    cn.socket('CopilotCard', mat=T(-0.4105, -0.58, 0.35) @ sock_xz(Vector(), (0, 0, 1), (-1, 0, 0)))
    # collision: knee block, slope wedge, hood block (plan-shaped), pedestal
    cn.col((0.78, 2.56, 0.58), (0.01, 0, 0.29))
    _ns = Vector((-(FD_S1 - FD_S0).normalized().y, (FD_S1 - FD_S0).normalized().x))
    _nh = Vector((-(FD_H1 - FD_H0).normalized().y, (FD_H1 - FD_H0).normalized().x))
    q0, q1 = FD_S0 - _ns * 0.02, FD_S1 - _ns * 0.02
    cn.col_hull([(x_, y_, z_) for x_, z_ in ((q0.x, q0.y), (q1.x, q1.y), (q1.x, 0.58), (q0.x, 0.58)) for y_ in (-1.28, 1.28)])
    h0, h1 = FD_H0 - _nh * 0.02, FD_H1 - _nh * 0.02
    pts = []
    for x_, z_ in ((h0.x, h0.y), (h1.x, h1.y), (h1.x, 1.04), (0.38, 0.94), (0.38, 0.58), (h0.x, 0.58)):
        for sy in (-1, 1):
            pts.append((x_, sy * (cn_hw(x_) - 0.02), z_))
    cn.col_hull(pts)
    cn.col((0.58, 0.22, 0.64), (-0.70, 0, 0.32))


# ================================================================ L1 9. board, roof mount, dial icon
BD_N = Vector((-math.cos(math.radians(30)), 0, -math.sin(math.radians(30))))    # face normal: aft and 30 deg down
BD_UP = Vector((-math.sin(math.radians(30)), 0, math.cos(math.radians(30))))    # up the board
BD_HALF = 0.175                                  # half the board's height (35)
EYE_S = hf(2120, -58, 122)                       # PilotEye (CopilotEye is its mirror: the same in X and Z)
GLASS_TOP = WS_G0 + WS_V * 1.0                   # the front panes' top edge (on the glass plane)


def roof_z(x):
    """The cockpit roof's inner skin over the board: the glass plane carried aft, 2 cm inside."""
    return WS_G0.z + (WS_G0.x - x) * math.tan(WS_A) - 0.02 / math.cos(WS_A)


def sight_z(x):
    return EYE_S.z + (x - EYE_S.x) * (GLASS_TOP.z - EYE_S.z) / (GLASS_TOP.x - EYE_S.x)


def board_fit(c):
    """(bottom clearance over the eye-to-glass-top sightline, top-back corner clearance under the roof) in metres."""
    bot = c - BD_UP * BD_HALF
    top_back = c + BD_UP * BD_HALF - BD_N * 0.08
    top_face = c + BD_UP * BD_HALF
    return bot.z - sight_z(bot.x), min(roof_z(top_back.x) - top_back.z, roof_z(top_face.x) - top_face.z)


def board_solve():
    """The brief's face centre is HF (2158, 0, 173); the roof there is lower than the brief assumed, so slide the board
    aft along the roof (keeping 10 cm over the sightline and 1 cm under the roof) until both rules hold."""
    best = None
    for k in range(0, 41):
        x = 21.58 - 0.005 * k
        for z in (1.73, 1.72, 1.74, 1.71, 1.75):
            c = Vector((x, 0, z))
            sb, rt = board_fit(c)
            if sb >= 0.10 and rt >= 0.01:
                return c
            if best is None or min(sb - 0.10, rt - 0.01) > best[0]:
                best = (min(sb - 0.10, rt - 0.01), c)
    return best[1]


BD_C = board_solve()                             # face centre (S)
def board_place():
    """The board's back-centre frame (S) and the roof-mount pivot (S): +Z into the cockpit, +X down the roof slope."""
    back = BD_C - BD_N * 0.08
    B = sock_xz(back, BD_UP, BD_N)
    P = WS_G0 + WS_N * 0.02
    q = back - WS_N * (back - P).dot(WS_N)
    BM = sock_xz(q, -WS_V, WS_N)
    return B, BM


SHIPL['board'], SHIPL['board_mount'] = board_place()

_og = [(0.075 * (1 - t ** 1.8), 0.05 + 0.079 * t) for t in (0.2, 0.4, 0.6, 0.8)]
HB2_FUSE = ([(0.075, -0.138), (0.075, 0.05)] + _og + arc_pts(0.0, 0.144 - 0.015, 0.015, 30, 150, 4)
            + [(-x, y) for x, y in reversed(_og)] + [(-0.075, 0.05), (-0.075, -0.138)])
HB2_WINGS = [[(s * 0.075, -0.02), (s * 0.30, -0.11), (s * 0.30, -0.135), (s * 0.075, -0.135)] for s in (-1, 1)]
HB2_PODS = [rrect(0.05, 0.09, 0.022, 2, s * 0.16, -0.10) for s in (-1, 1)]
HB2_ZONES = [('Nose', (0.0, 0.108)), ('CabinPort', (-0.065, 0.038)), ('CabinStarboard', (0.065, 0.038)),
             ('Hold', (-0.065, -0.042)), ('EngineBay', (0.0, -0.122)), ('ThrusterPort', (-0.16, -0.10)),
             ('ThrusterStarboard', (0.16, -0.10)), ('Antenna', (0.036, -0.048))]


def _sl_board():
    hb = rebuild('SM_HullBoard', 'Hull Status Board (ship layout rebuild): the 1960s mimic board, 1.20 x 0.35 x 0.07 slate housing, chrome bezel, Ink face, HULL / STATUS header with the G badge, OK / DENT / PATCH / HOLE / FIRE legend, PASSENGERS CAN SEE THIS / KEEP SMILING card (all as before), with the new shuttle drawn in a thin Regolith line (plan view, nose up, port on the left): a pointed fuselage with an ogive nose (u +-7.5, tail v -13.8 to the point at v +14.4), bulkhead lines at v -0.5 and +6.1, aft delta wings to u +-30, engine pods 5 x 9 at (+-16, -10) over the wings, the fin line, the mast and dish arc; a chrome lamp seat per zone with SOCKET_Zone_<Id> at the new (u, v) (ShipLayout_Brief section 9). Pivot at the back centre; mount at SM_HullBoard_RoofMount SOCKET_HullBoard (+Z out of the face, +X up, +Y = the pilot\'s left). One UCX box.')
    _bo, _bi = rrect(1.20, 0.35, 0.06, 4), rrect(1.15, 0.30, 0.035, 4)
    hb.add(bm_extrude(_bo, 0.0, 0.07, back=False), 'PanelSlate', mat=HB_F)
    hb.add(bm_band(_bo + _bo[:1], _bi + _bi[:1], 0.07, 0.08), 'ChromeTrim', mat=HB_F)
    hb.add(bm_flat_polys([rect(-0.575, -0.15, 0.575, 0.15)], HB_FACE), 'Ink', mat=HB_F)
    ol = (stroke(HB2_FUSE, 0.006, True) + [q for w_ in HB2_WINGS for q in stroke(w_, 0.006)]
          + [q for p_ in HB2_PODS for q in stroke(p_, 0.006, True)]
          + stroke([(0, -0.095), (0, -0.138)], 0.006)                                     # fin
          + stroke([(-0.075, -0.005), (0.075, -0.005)], 0.004) + stroke([(-0.075, 0.061), (0.075, 0.061)], 0.004)
          + stroke([(0, -0.088), (0.036, -0.048)], 0.006)                                 # mast
          + stroke(arc_pts(0.036, -0.048, 0.036, 120, 240, 6), 0.006))                    # dish, open to the right
    hb.add(bm_flat_polys(ol, HB_FACE + 0.002), 'Regolith', mat=HB_F)
    badge(hb, 0.035, HB_F @ T(-0.475, 0.085, HB_FACE))
    text(hb, 'HULL', 0.032, 'HullCream', HB_F, -0.475, 0.01, HB_FACE + 0.0005, max_w=0.17, res=2)
    text(hb, 'STATUS', 0.032, 'HullCream', HB_F, -0.475, -0.05, HB_FACE + 0.0005, max_w=0.17, res=2)
    _lg = 0.013 / 0.022
    for k_, (kind, word) in enumerate((('Ok', 'OK'), ('Dent', 'DENT'), ('Patch', 'PATCH'), ('Hole', 'HOLE'), ('Fire', 'FIRE'))):
        v_ = 0.11 - 0.055 * k_
        LF = HB_F @ T(0.43, v_, 0)
        hb.add(bm_flat_tri([lens_outline(kind, _lg)], HB_FACE + 0.0005), LENS_SW[kind].split('_')[0], mat=LF)
        if lens_marks(kind, _lg):
            hb.add(bm_flat_tri(lens_marks(kind, _lg), HB_FACE + 0.001), 'Ink', mat=LF)
        w_ = text_left(hb, word, 0.018, 'Regolith', HB_F, 0.465, v_, HB_FACE + 0.0005, res=2)
        if kind in ('Hole', 'Fire'):
            hb.add(bm_flat_polys([rot2(rect(0.0, -0.0007, 0.006, 0.0007), g, 0.465 + w_ + 0.004, v_)
                                  for g in (35, 0, -35)], HB_FACE + 0.0005), 'Regolith', mat=HB_F)
    for zid, (u_, v_) in HB2_ZONES:
        hb.add(bm_disc(0.0245, 16), 'PanelSlate', mat=HB_F @ T(u_, v_, HB_FACE + 0.0003))
        hb.add(bm_lathe_open([(0.024, 0.0), (0.0265, 0.006), (0.029, 0.0)], 16), 'ChromeTrim', mat=HB_F @ T(u_, v_, HB_FACE))
        hb.socket('Zone_' + zid, mat=T(*(HB_F @ Vector((u_, v_, HB_SEAT)))))
    RC = HB_F @ T(0.485, -0.168, 0.0815) @ R(0, 0, -3)
    hb.add(bm_flat_polys([rect(-0.09, -0.0325, 0.09, 0.0325)]), 'HullCream', mat=RC)
    for k_, line in enumerate(('PASSENGERS CAN', 'SEE THIS', 'KEEP SMILING')):
        text(hb, line, 0.014, 'Ink', RC, 0, 0.018 - 0.019 * k_, 0.0005, max_w=0.165, res=2)
    for cx_, g in ((-0.092, 35), (0.092, -35)):
        hb.add(bm_flat_polys([rot2(rect(-0.007, -0.016, 0.007, 0.016), g, cx_, 0.032)], 0.001), 'Regolith', mat=RC)
    hb.col((0.35, 1.20, 0.08), (0, 0, 0.04))
    # closest lamp pairs (the F3 7.8 cm rule)
    ds = sorted((math.hypot(a_[1][0] - b_[1][0], a_[1][1] - b_[1][1]), a_[0], b_[0]) for i, a_ in enumerate(HB2_ZONES) for b_ in HB2_ZONES[i + 1:])
    SHIPL['board_pairs'] = ds[:3]

    # roof mount: a slate wedge between the roof and the board's back, chrome drop straps at the ends
    B, BMm = SHIPL['board'], SHIPL['board_mount']
    inv = BMm.inverted()
    rm = Asset('SM_HullBoard_RoofMount', 'Hull Status Board roof mount (ship layout): a Panel Slate wedge 124 x 39 filling the angle between the cockpit roof (the windshield\'s 40 deg plane carried aft) and the board\'s back (30 deg from vertical, facing aft and down), two chrome drop straps 4 wide at the ends. Pivot = the cockpit shell\'s SOCKET_BoardMount (on the roof, +Z down into the cockpit, +X down the slope toward the nose). Socket HullBoard at the board\'s back centre (+Z out of the face, +X up the board, +Y = the pilot\'s left). One UCX box.')
    P = WS_G0 + WS_N * 0.02
    corners = [B @ Vector((x_, y_, 0.0)) for x_ in (-0.195, 0.195) for y_ in (-0.62, 0.62)]
    up_pts = [c - WS_N * (c - P).dot(WS_N) - WS_N * 0.01 for c in corners]
    wb = bmesh.new()
    bmesh.ops.convex_hull(wb, input=[wb.verts.new(tuple(inv @ p)) for p in corners + up_pts])
    rm.add(wb, 'PanelSlate', mat=Matrix.Identity(4), smooth_angle=20)
    for y_ in (-0.62, 0.62):
        c0 = B @ Vector((-0.195, y_, 0.0)); c1 = B @ Vector((0.195, y_, 0.0))
        pts_ = []
        for c in (c0, c1):
            for dy in (-0.02, 0.02):
                q = c + Vector((0, dy, 0))
                pts_ += [q - BD_N * 0.004, q - WS_N * (q - P).dot(WS_N) - WS_N * 0.005]
        sb = bmesh.new()
        bmesh.ops.convex_hull(sb, input=[sb.verts.new(tuple(inv @ (p + Vector((0, 0.0 if y_ < 0 else 0.0, 0))) + Vector((0, (0.002 if y_ > 0 else -0.002), 0)))) for p in pts_])
        rm.add(sb, 'ChromeTrim', mat=Matrix.Identity(4), smooth_angle=20)
    rm.socket('HullBoard', mat=inv @ B)
    xs_ = [(inv @ p) for p in corners + up_pts]
    lo = Vector([min(v[k] for v in xs_) for k in range(3)]); hi = Vector([max(v[k] for v in xs_) for k in range(3)])
    rm.col(tuple(hi - lo), tuple((hi + lo) / 2))

    # hull dial: the new outline as one solid dart (pointed nose, aft wings) plus the pods, nose up, 3.0 tall x 3.4 wide
    og = [(0.55 * (1 - t ** 1.6), 1.5 * t) for t in (0.0, 0.25, 0.5, 0.75)]
    HULL2 = ([(0.55, -1.5), (1.7, -1.5), (1.7, -1.3), (0.55, -0.4)] + og + [(0.0, 1.5)]
             + [(-x, y) for x, y in reversed(og)] + [(-0.55, -0.4), (-1.7, -1.3), (-1.7, -1.5), (-0.55, -1.5)])
    HULL2 = [(x * 0.01, y * 0.01) for x, y in HULL2]
    POD2 = [rrect(0.005, 0.010, 0.0022, 2, s * 0.0115, -0.011) for s in (-1, 1)]
    old = ASSETS['SM_FlightDeck_DialFace_Hull']
    hdf = dial_face('SM_FlightDeck_DialFace_Hull', old.note.replace("a solid Ink dart icon (the board's fuselage and delta wings as one polygon, nose up, 3.0 tall x 3.4 wide, 3.6 above the hub)",
                                                                    "a solid Ink icon of the ship layout outline (pointed ogive nose, aft delta wings, the two underwing pods drawn over them; nose up, 3.0 tall x 3.4 wide, 3.6 above the hub; ship layout rebuild)"),
                    [(0.0, 0.25, 'HazardRed', 'tri'), (0.85, 1.0, 'GoGreen', 'dot')], 'HULL', [])
    hdf.section = old.section
    hdf.also = tuple(sorted(set(getattr(old, 'also', ())) | {'ShipLayout'}))
    SL_RET['SM_FlightDeck_DialFace_Hull'] = old.section
    IF = T(0, 0, 0.0405) @ R(0, 0, -90) @ T(0, 0.036, 0)
    hdf.add(bm_flat_tri([HULL2]), 'Ink', mat=IF)
    hdf.add(bm_flat_tri(POD2, 0.0002), 'Ink', mat=IF)
    text(hdf, 'TOW', 0.018, 'Ink', T(0, 0, 0.0405) @ R(0, 0, -90), -0.014, -0.071, 0.0, max_w=0.05, res=2)


# ================================================================ L1 10. windshield overlays and junk (rebuild in place)
OV_F = GL0 @ PF_S                                # overlay drawing frame: u right (starboard), v up the slope, z to the cabin
OV_HOLE = (0.50, 0.55)                           # on the copilot pane: HF (2226, +50, 129)
OV_PANE = ccw(WS_PANES['Copilot'])


def sl_crack_path(p0, ang, L, n=3, kink=14):
    pts, a_ = [p0], ang
    for _ in range(n):
        a_ += SLR.uniform(-kink, kink)
        q = pts[-1]
        pts.append((q[0] + L / n * math.cos(math.radians(a_)), q[1] + L / n * math.sin(math.radians(a_))))
    return pts


def ov_cracks(a, paths, skip=None, outside=True):
    for edge, sw, z in ((0.006, 'Ink', 0.002), (0.0, 'Starlight', 0.0025)):
        out = []
        for path in paths:
            pts, w_ = path[0], path[1]
            for q in stroke(pts, w_ + edge, len(path) > 2 and path[2]):
                if skip and all(skip(p) for p in q):
                    continue
                c_ = clip_to(q, OV_PANE)
                if len(c_) >= 3 and poly_area(c_) > 1e-7:
                    out.append(c_)
        a.add(bm_flat_polys(out, z), sw, mat=OV_F)
        if outside:                              # the spacewalker's copy on the outer face, mirrored, 2 mm out
            a.add(bm_flat_polys(out, z), sw, mat=OV_F @ Matrix.Diagonal((1, 1, -1, 1)))


def _sl_overlays():
    ic = OV_HOLE
    cr = [(ngon(0.015, 8, *ic), 0.006, True)]
    for k_ in range(8):
        g = 22.5 + 45 * k_ + SLR.uniform(-12, 12)
        p0 = (ic[0] + 0.015 * math.cos(math.radians(g)), ic[1] + 0.015 * math.sin(math.radians(g)))
        path = sl_crack_path(p0, g, SLR.uniform(0.10, 0.28))
        cr.append((path, SLR.uniform(0.006, 0.010)))
        if k_ in (1, 5):
            cr.append((sl_crack_path(path[1], g + 35, 0.08, 2), 0.006))
    a = rebuild('SM_Zone_Windshield_Cracked', 'Windshield overlay, cracked (Nose Dented; ship layout rebuild): on the copilot\'s front pane round the future hole point (HF (2226, +50, 129), 55 up the slope, 45 outboard of the post), a chip ring r 1.5 and 8 zigzag Starlight cracks 10-28 with 0.3 Ink edges, two forking once; opaque MI_Palette 2 mm in front of the glass\'s cabin face on the 40 deg plane, plus the mirrored copy 2 mm outside the glass for the spacewalker. Nothing crosses the centre post. Pivot = the cockpit shell\'s SOCKET_Glass, deck axes. No collision.', nocol=True)
    ov_cracks(a, cr)
    sh = []
    for k_ in range(10):
        g = 18 + 36 * k_ + SLR.uniform(-8, 8)
        sh.append((sl_crack_path((ic[0] + 0.06 * math.cos(math.radians(g)), ic[1] + 0.06 * math.sin(math.radians(g))), g, 1.0, 4, 10),
                   SLR.uniform(0.006, 0.010)))
    for R_ in (0.12, 0.24, 0.38):
        ring_ = []
        for k_ in range(20):
            g = 18 * k_ + SLR.uniform(-4, 4)
            rr = R_ * SLR.uniform(0.9, 1.1)
            ring_.append((ic[0] + rr * math.cos(math.radians(g)), ic[1] + rr * math.sin(math.radians(g))))
        sh.append((ring_, 0.006, True))
    shards = []
    for k_ in range(9):
        g = 40 * k_ + SLR.uniform(-8, 8)
        shards.append([(ic[0] + 0.062 * math.cos(math.radians(g + s_)), ic[1] + 0.062 * math.sin(math.radians(g + s_))) for s_ in (-16, 16)]
                      + [(ic[0] + 0.02 * math.cos(math.radians(g + SLR.uniform(-6, 6))), ic[1] + 0.02 * math.sin(math.radians(g + SLR.uniform(-6, 6))))])
    seat = OV_F @ T(ic[0], ic[1], 0.003) @ R(0, 0, 4)

    def shattered2(a, skip=None, outside=True):
        ov_cracks(a, sh, skip, outside)
        if skip is None:
            a.add(bm_flat_polys([offset_poly(ccw(t_), 0.003) for t_ in shards], 0.002), 'Ink', mat=OV_F)
            a.add(bm_flat_polys(shards, 0.0025), 'Starlight', mat=OV_F)
        a.socket('Hole', mat=OV_F @ T(ic[0], ic[1], 0.003) @ OUTX)
        a.socket('PatchSeat', mat=seat @ OUTX)

    note_sh = 'at the hole point on the copilot\'s front pane (HF (2226, +50, 129)): a jagged opening r 6 ringed by 9 Starlight shard triangles pointing in, 10 radial cracks to the pane\'s frame and 3 jagged rings (r 12, 24, 38 on the glass), the web stopping at the centre post and the side mullion; mirrored copy of the cracks 2 mm outside the glass. SOCKET_Hole (+X toward the cabin), SOCKET_PatchSeat (the F5 plate\'s pose, turned 4 deg on the slanted plane).'
    b = rebuild('SM_Zone_Windshield_Shattered', 'Windshield overlay, shattered (Nose Holed; ship layout rebuild): ' + note_sh + ' Pivot = the cockpit shell\'s SOCKET_Glass, deck axes. No collision.', nocol=True)
    shattered2(b)

    def under_plate(p):
        q = rot2([(p[0] - ic[0], p[1] - ic[1])], -4)[0]
        return abs(q[0]) < 0.297 and abs(q[1]) < 0.297
    c = rebuild('SM_Zone_Windshield_Patched', 'Windshield overlay, patched from inside (ship layout rebuild): _Shattered (minus the cracks the plate hides) under the standard F5 patch plate (0.60 x 0.60 Panel Slate on four chrome pucks, chrome bead, TEMPORARY PATCH / WARRANTY VOID IF HIT) at SOCKET_PatchSeat on the copilot\'s pane: the copilot\'s pane is mostly blind until the EVA fix. The outside copy of the cracks stays whole. Pivot = SOCKET_Glass, deck axes. No collision.', nocol=True)
    ov_cracks(c, sh, under_plate, outside=False)
    for edge, sw, z in ((0.006, 'Ink', 0.002), (0.0, 'Starlight', 0.0025)):
        out = []
        for path in sh:
            for q in stroke(path[0], path[1] + edge, len(path) > 2 and path[2]):
                cq = clip_to(q, OV_PANE)
                if len(cq) >= 3 and poly_area(cq) > 1e-7:
                    out.append(cq)
        c.add(bm_flat_polys(out, z), sw, mat=OV_F @ Matrix.Diagonal((1, 1, -1, 1)))
    c.socket('Hole', mat=OV_F @ T(ic[0], ic[1], 0.003) @ OUTX)
    c.socket('PatchSeat', mat=seat @ OUTX)
    patch_plate(c, seat)
    d = rebuild('SM_Zone_Windshield_Taped', 'Windshield overlay, taped (Nose Holed, held with tape; ship layout rebuild): _Shattered plus five Regolith tape strips 5 wide and 20-28 long criss-crossed over the opening on the copilot\'s pane, 2 mm in front of the cracks (cabin side). The fifth strip stops at its loose end: SOCKET_Flap (+X along the strip, +Z toward the cabin) carries SM_Zone_TapeFlap. Sockets Hole, PatchSeat, Flap. Pivot = SOCKET_Glass, deck axes. No collision.', nocol=True)
    shattered2(d)
    for k_, (g, off, L) in enumerate(WT_STRIPS):
        d_ = Vector((math.cos(math.radians(g)), math.sin(math.radians(g))))
        c_ = Vector(ic) + Vector((-d_.y, d_.x)) * off
        z_ = 0.0045 + 0.0004 * k_
        if k_ == 4:
            c_ = c_ + d_ * (0.04 - L / 2)
            d.socket('Flap', mat=OV_F @ sock_xz(Vector((c_.x + d_.x * L / 2, c_.y + d_.y * L / 2, z_)), (d_.x, d_.y, 0), (0, 0, 1)))
        d.add(bm_flat_polys([strip2d(tuple(c_), L, 0.05, tuple(d_))], z_), 'Regolith', mat=OV_F)
    # junk: the F3 / F6b meshes re-posed from the old vertical glass onto the slanted panes (geometry unchanged)
    for nm, old_c, new_c in (('SM_Zone_Junk_Tray', (-0.05, 1.28), RT_C), ('SM_Zone_Junk_Tape', (0.05, 1.475), (0.0, 0.55)),
                             ('SM_Zone_Junk_Foil', (-0.62, 1.30), (0.50, 0.28))):
        j = ASSETS[nm]
        Mj = OV_F @ T(new_c[0], new_c[1], 0) @ T(-old_c[0], -old_c[1], 0) @ GL_F.inverted()
        bmesh.ops.transform(j.bm, matrix=Mj, verts=j.bm.verts)
        j.sockets = [(n_, Mj @ m_) for n_, m_ in j.sockets]
        j.also = tuple(sorted(set(getattr(j, 'also', ())) | {'ShipLayout'}))
        SL_RET[nm] = j.section
        j.note = j.note.replace('Pivot = bulkhead SOCKET_Glass', 'Pivot = the cockpit shell\'s SOCKET_Glass') + \
            ' Ship layout: re-posed onto the slanted panes (' + {'SM_Zone_Junk_Tray': 'on the pilot\'s pane over the reticle point', 'SM_Zone_Junk_Tape': 'looping across the centre post', 'SM_Zone_Junk_Foil': 'on the copilot\'s pane\'s lower half'}[nm] + '), geometry unchanged.'


# ================================================================ L1 11. exterior
def hull_sec():
    """Outside section (y, z) Blender, CCW seen from the nose: belly, chine r 30, wall y 2.20 Z 10-150, the arc r 220
    round (0, 150) in 7.5 deg steps, starboard."""
    pts = [(-1.90, -0.20), (1.90, -0.20)]
    pts += [(1.90 + 0.30 * math.cos(math.radians(g)), 0.10 + 0.30 * math.sin(math.radians(g))) for g in (-67.5, -45, -22.5)]
    pts += [(2.20, 0.10)]
    pts += [(SH_OR * math.cos(math.radians(7.5 * k)), SH_WALL + SH_OR * math.sin(math.radians(7.5 * k))) for k in range(25)]
    pts += [(-2.20, 0.10)]
    pts += [(-1.90 + 0.30 * math.cos(math.radians(g)), 0.10 + 0.30 * math.sin(math.radians(g))) for g in (202.5, 225, 247.5)]
    return pts


HULL_PH = [1.0, 3.0, 5.0, 7.0, 9.0, 11.0, 13.0, 14.5, 15.5, 16.5, 17.5]   # porthole X (both sides)
HULL_X0, HULL_X1 = -0.10, 20.50                    # cabin refit (plan 19.1): the tube runs 2 m further, to the cone at 2050
NOSE_DX = 2.00                                     # cabin refit: everything from bulkhead B forward sits 2 m further forward.
#   The cockpit shell, the nose cone and their parts keep their meshes (built in the old frame, cone joint at 1850) and
#   are placed 2 m forward; the rails and the checks that mix hull and nose points shift the nose part by NOSE_DX.


def wrap_arc_text(a, s, cap, xc, zc, side, sw='Ink', max_w=None):
    """Text on the hull arc (outer r 2.20 round (0, 1.50)) at X centre xc, cap line height zc, reading right on its side."""
    b = bm_text(s, cap, max_w, 1)
    for v in b.verts:
        u, w = v.co.x, v.co.y
        x = xc - side * u
        z = zc + w
        g = math.asin(max(-1.0, min(1.0, (z - SH_WALL) / (SH_OR + 0.004))))
        v.co = Vector((x, side * (SH_OR + 0.004) * math.cos(g), SH_WALL + (SH_OR + 0.004) * math.sin(g)))
    orient(b, lambda c: Vector((0, c.y, c.z - SH_WALL)))
    a.add(b, sw, mat=Matrix.Identity(4))


def _sl_hull():
    a = rebuild('SM_ShipExt_Hull', 'Exterior fuselage (ship layout rebuild, HF): the tube outside (Y +-220 straight from Z 10 to 150, a belly chine r 30 down to the flat belly at Z -20, the arc r 220 round (0, 150) to the crown at 370) from the tail lip (X -10) to X 2050 (cabin refit: was 1850), where SM_ShipExt_NoseCone joins it (the cone actor sits 200 forward of the hull since the refit); the aft face flat with the 180 x 230 cargo door opening and a slate frame; chrome porthole rings r 32-38 (2 proud) round open cuts at every bay both sides (hold X 100-1100, cabin 1300 and the twins 1450 / 1550 / 1650 / 1750: the inside glass is seen through the reveal); the service bay 1800-2000 has none (sockets Roundel_Port / Roundel_Stbd at HF (1900, +-220, 108) carry SM_ShipExt_Roundel); Ink panel seams (0.6, 2 mm proud) at every rib; the Shuttle Orange stripe Z 185-215 on both flanks; GOPHER SPACELINES (Ink, cap 22) over the hold, X 300-900, Z 235, reading right on both sides. Pivot = HF origin (actor ShipExt at world (0, -400, 35), yaw -90). Sockets Zone_Hold_Out, Zone_CabinPort_Out, Zone_CabinStarboard_Out (+Z out of the hull, +X toward the nose), Roundel_Port, Roundel_Stbd (+X out of the hull, +Z up). UCX: slabs in the 20 cm skin, the aft face round the door.')
    pts = hull_sec()
    n = len(pts)
    i_w0 = 5                                          # (2.20, 0.10) -> next (2.20, 1.50): the port wall
    i_w1 = n - 4 - 1                                  # (-2.20, 1.50) -> (-2.20, 0.10): the starboard wall
    axis = lambda c: Vector((0, c.y, c.z - SH_WALL)) if c.z > 0.0 else Vector((0, c.y * 0.3, -1))
    quads = []
    for i in range(n):
        j = (i + 1) % n
        if i in (i_w0, i_w1):
            continue
        (y0, z0), (y1, z1) = pts[i], pts[j]
        quads.append(face([(HULL_X0, y0, z0), (HULL_X1, y0, z0), (HULL_X1, y1, z1), (HULL_X0, y1, z1)],
                          axis(Vector((0, (y0 + y1) / 2, (z0 + z1) / 2)))))
    polys_add(a, quads, 'HullCream')
    cells = [(HULL_X0, 0.0, None)] + [(x - 1, x + 1, x) for x in HULL_PH[:7]] + [(14.0, 15.0, 14.5), (15.0, 16.0, 15.5),
                                                                                  (16.0, 17.0, 16.5), (17.0, 18.0, 17.5), (18.0, 20.0, None),
                                                                                  (20.0, HULL_X1, None)]
    wq = []
    for side in (1, -1):
        y = side * 2.20
        for cx0, cx1, xc in cells:
            if xc is None:
                wq.append(face([(cx0, y, 0.10), (cx1, y, 0.10), (cx1, y, SH_WALL), (cx0, y, SH_WALL)], (0, side, 0)))
            else:
                for q in holed_panel(cx0, cx1, 0.10, SH_WALL, xc, PH_Z, PH_R, 16):
                    wq.append(face([(px, y, pz) for px, pz in q], (0, side, 0)))
                F = ph_frame(xc, side, 2.20) @ R(180, 0, 0)          # +Z out of the hull
                a.add(lathe_wind([(PH_RO, 0.0), (PH_RO, 0.012), (PH_R + 0.012, 0.02), (PH_R, 0.012)], 16), 'ChromeTrim', mat=F,
                      smooth_angle=50)
                a.add(lathe_wind([(PH_R, 0.012), (PH_R, -0.0)], 16), 'PanelSlate', mat=F)
    polys_add(a, wq, 'HullCream')
    # aft face (faces -X): the section minus the door, slate frame
    dw = 0.90
    for pc in (clip(pts, -1, 0, -dw), clip(pts, 1, 0, -dw), clip(clip(clip(pts, 1, 0, dw), -1, 0, dw), 0, -1, -2.30),
               clip(clip(clip(pts, 1, 0, dw), -1, 0, dw), 0, 1, 0.0)):
        if len(pc) >= 3:
            a.add(bm_prism(pc, 0.0, 0.10), 'HullCream', mat=T(HULL_X0, 0, 0) @ YZ_TO_XYZ)
    for y_, w_, h_, zc in ((dw + 0.075, 0.15, 2.45, 1.225), (-dw - 0.075, 0.15, 2.45, 1.225), (0, 2 * dw + 0.30, 0.15, 2.375)):
        a.add(bm_box(0.03, w_, h_, 0.008, 1), 'PanelSlate', (HULL_X0 - 0.015, y_, zc))
    # seams at every rib (hold 0-1200 every 2 m, cabin 1200-2000)
    for xs in (0.0, 2.0, 4.0, 6.0, 8.0, 10.0, 12.0, 14.0, 16.0, 18.0, 20.0):
        rws = []
        for d in (-0.003, 0.003):
            row = []
            for i in range(n):
                p = Vector(pts[i])
                nn = sec_normal2(pts, i)
                row.append(Vector((xs + d, p.x + nn.x * 0.002, p.y + nn.y * 0.002)))
            rws.append(row)
        a.add(orient(bm_tris(qstrip(rws, True)), axis), 'Ink', mat=Matrix.Identity(4))
    # livery stripe Z 185-215 on both flanks
    g1, g2 = math.degrees(math.asin(0.35 / SH_OR)), math.degrees(math.asin(0.65 / SH_OR))
    for side in (1, -1):
        prof = [(side * (SH_OR + 0.002) * math.cos(math.radians(g)), SH_WALL + (SH_OR + 0.002) * math.sin(math.radians(g)))
                for g in (g1, (g1 + g2) / 2, g2)]
        rows = [[Vector((x, y, z)) for y, z in prof] for x in (0.0, HULL_X1)]
        a.add(orient(bm_tris(qstrip(rows)), axis), 'ShuttleOrange', mat=Matrix.Identity(4))
        wrap_arc_text(a, 'GOPHER SPACELINES', 0.22, 6.0, 2.35, side, max_w=5.8)
    ga = math.asin(0.50 / SH_OR)
    for nm, x_, side in (('Hold', 11.0, 1), ('CabinPort', 15.0, 1), ('CabinStarboard', 17.0, -1)):
        a.socket(f'Zone_{nm}_Out', mat=m_on((x_, side * SH_OR * math.cos(ga), SH_WALL + 0.50), (1, 0, 0), (0, side * math.cos(ga), math.sin(ga))))
    # cabin refit: the windowless service bay 1900 carries a Gibby roundel each side on the porthole line (+X out of the
    # hull, +Z up; port = Blender +Y)
    for nm, side in (('Roundel_Port', 1), ('Roundel_Stbd', -1)):
        a.socket(nm, mat=sock_xz(Vector((19.0, side * (SH_OR + 0.001), PH_Z)), (0, side, 0), (0, 0, 1)))
    # collision
    a.col((HULL_X1 - HULL_X0, 3.80, 0.20), ((HULL_X0 + HULL_X1) / 2, 0, -0.10))
    for side in (1, -1):
        a.col((HULL_X1 - HULL_X0, 0.20, 1.40), ((HULL_X0 + HULL_X1) / 2, side * 2.10, 0.80))
    ch = 2 * 2.10 * math.sin(math.radians(15)) + 0.05
    for k in range(6):
        gm = math.radians(30 * k + 15)
        a.col((HULL_X1 - HULL_X0, ch, 0.20), mat=T((HULL_X0 + HULL_X1) / 2, 2.10 * math.cos(gm), SH_WALL + 2.10 * math.sin(gm)) @ R(math.degrees(gm) - 90, 0, 0))
    for side in (1, -1):
        a.col((0.10, 2.20 - dw, 3.80), (HULL_X0 + 0.05, side * (2.20 + dw) / 2, 1.70))
    a.col((0.10, 2 * dw, 1.40), (HULL_X0 + 0.05, 0, 3.00))
    SHIPL['hull_sec'] = pts


def sec_normal2(pts, i):
    n = len(pts)
    a_, b_ = Vector(pts[(i - 1) % n]), Vector(pts[(i + 1) % n])
    t = (b_ - a_).normalized()
    nn = Vector((t.y, -t.x))
    c = Vector(pts[i]) - Vector((0, SH_WALL))
    return nn if nn.dot(c) > 0 else -nn


# ---- the nose cone: superellipse stations, the glass planes as flats, a rounded point
CONE_T = [(1850, 3.70, -0.20, 2.20), (1950, 3.62, -0.20, 2.20), (2050, 3.00, -0.20, 2.18), (2120, 2.41, -0.19, 2.14),
          (2191, 1.72, -0.16, 2.06), (2275, 1.00, -0.10, 1.90), (2350, 0.80, -0.04, 1.60), (2400, 0.71, 0.0, 1.25),
          (2450, 0.63, 0.05, 0.85), (2500, 0.56, 0.10, 0.45), (2520, 0.55, 0.05, 0.25)]
CONE_XS = [1850, 1875, 1900, 1925, 1950, 2000, 2050, 2085, 2120, 2155, 2191, 2210, 2230, 2250, 2268, 2275, 2290, 2310, 2330, 2350,
           2375, 2400, 2425, 2450, 2475, 2500, 2510, 2520, 2528, 2535, 2540, 2543, 2545]
CONE_NSEG = 32
CONE_PLANES = ws_planes(-0.10)


def ray_poly(poly, c, d):
    """Largest t where c + t d hits the closed polygon (2D)."""
    best = 0.0
    n = len(poly)
    for i in range(n):
        p, q = Vector(poly[i]), Vector(poly[(i + 1) % n])
        e = q - p
        den = d.x * e.y - d.y * e.x
        if abs(den) < 1e-12:
            continue
        w = p - c
        t = (w.x * e.y - w.y * e.x) / den
        s_ = (w.x * d.y - w.y * d.x) / den
        if t > 0 and -1e-9 <= s_ <= 1 + 1e-9:
            best = max(best, t)
    return best


def cone_free(X, phi):
    """The cone surface without the glass flats: (point S, centre S). X in HF cm, phi deg (0 = port, 90 = crown)."""
    if X >= 2520:
        r = math.sqrt(max(0.0, 0.25 ** 2 - ((X - 2520) / 100.0) ** 2))
        top, bot, hw, zc, e = 0.30 + r, 0.30 - r, r, 0.30, 2.0
    else:
        top, bot, hw = lerp_tab(CONE_T, X)
        zc = bot + 0.45 * (top - bot)
        e = 2.5 - 0.5 * max(0.0, min(1.0, (X - 1950) / 595.0))
    c_, s_ = math.cos(math.radians(phi)), math.sin(math.radians(phi))
    h = (top - zc) if s_ >= 0 else (zc - bot)
    if hw < 1e-6:
        r_ = 0.0
    else:
        r_ = 1.0 / (((abs(c_) / hw) ** e + (abs(s_) / max(h, 1e-6)) ** e) ** (1.0 / e))
    x = X / 100.0
    p = Vector((x, r_ * c_, zc + r_ * s_))
    if s_ < 0 and X < 2275:                        # Review 1 fix 2: the lower half keeps the hull's section (straight side,
        hp = ray_poly(SHIPL['hull_sec'], Vector((0, zc)), Vector((c_, s_)))     # chine, belly; scaled to the station's
        ph = Vector((x, hp * c_ * hw / 2.20, zc + hp * s_))                       # half-width) back to X 2120, then
        w = max(0.0, (X - 2120) / 155.0)                                          # blends into the superellipse by 2275
        p = ph.lerp(p, w * w * (3 - 2 * w))
    elif X < 1950:                                 # blend from the hull's own section at the join
        f = (X - 1850) / 100.0
        hp = ray_poly(SHIPL['hull_sec'], Vector((0, zc)), Vector((c_, s_)))
        ph = Vector((x, hp * c_, zc + hp * s_))
        p = ph.lerp(p, f)
    return p, Vector((x, 0, zc))


def cone_pt(X, phi):
    p, c = cone_free(X, phi)
    if X > 2350:
        return p
    pc = clamp_pt(p, c, CONE_PLANES)
    w = 1.0 if X <= 2275 else 1.0 - (X - 2275) / 75.0
    return p.lerp(pc, w)


def cone_norm(X, phi):
    p = cone_pt(X, phi)
    t1 = cone_pt(min(X + 1.0, 2545), phi) - cone_pt(max(X - 1.0, 1850), phi)
    t2 = cone_pt(X, phi + 1.0) - cone_pt(X, phi - 1.0)
    n_ = t1.cross(t2)
    c = cone_free(X, phi)[1]
    if n_.dot(p - c) < 0:
        n_ = -n_
    return n_.normalized()


def cone_at_z(X, z, side):
    """phi on the flank (side +1 port / -1 starboard) where the cone surface is at height z."""
    lo, hi = -80.0, 89.0
    for _ in range(40):
        mid = (lo + hi) / 2
        ph = mid if side > 0 else 180 - mid
        if cone_pt(X, ph).z < z:
            lo = mid
        else:
            hi = mid
    m_ = (lo + hi) / 2
    return m_ if side > 0 else 180 - m_


def cone_at_y(X, y):
    """phi on the top half where the cone surface is at Blender y."""
    lo, hi = 0.0, 180.0
    for _ in range(40):
        mid = (lo + hi) / 2
        if cone_pt(X, mid).y > y:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


_CONE_SEC, _CONE_LIM = {}, {}


def cone_section(X):
    """The cone's closed section at HF X (cm) as (y, z) points at the skin's own 32 angles (its facets: a chord cuts the
    lower chine well inside the round), windshield flats included."""
    k = round(X, 1)
    if k not in _CONE_SEC:
        st_ = lambda Xs: [cone_pt(Xs, -90 + 360 * j / CONE_NSEG) for j in range(CONE_NSEG)]
        Xa = max([x_ for x_ in CONE_XS if x_ <= X] or [CONE_XS[0]])
        Xb = min([x_ for x_ in CONE_XS if x_ >= X] or [CONE_XS[-1]])
        if Xa == Xb:
            _CONE_SEC[k] = [tuple(p_.yz) for p_ in st_(Xa)]
        else:                                     # the skin is linear between its stations, vertex to vertex
            t = (X - Xa) / (Xb - Xa)
            _CONE_SEC[k] = [tuple(pa.yz.lerp(pb.yz, t)) for pa, pb in zip(st_(Xa), st_(Xb))]
    return _CONE_SEC[k]


def sec_inside(poly, q):
    """Signed 2D distance from q to the closed polygon (positive inside)."""
    y, z = q
    d, inside = 9.0, False
    n = len(poly)
    for i in range(n):
        (ay, az), (by, bz) = poly[i], poly[(i + 1) % n]
        ey, ez = by - ay, bz - az
        t = max(0.0, min(1.0, ((y - ay) * ey + (z - az) * ez) / max(ey * ey + ez * ez, 1e-12)))
        d = min(d, math.hypot(ay + ey * t - y, az + ez * t - z))
        if (az > z) != (bz > z) and y < ay + (z - az) * ey / (bz - az):
            inside = not inside
    return d if inside else -d


_CONE_TREE = []


def cone_tree():
    """BVH of the cone's skin grid (its stations x 32, as _sl_cone builds it, before the pane cuts)."""
    if not _CONE_TREE:
        from mathutils.bvhtree import BVHTree
        phis = [-90 + 360 * k / CONE_NSEG for k in range(CONE_NSEG)]
        cvs = [cone_pt(X, ph) for X in CONE_XS for ph in phis]
        n = CONE_NSEG
        cfs = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k)
               for i in range(len(CONE_XS) - 1) for k in range(n)]
        _CONE_TREE.append(BVHTree.FromPolygons(cvs, cfs))
    return _CONE_TREE[0]


def cone_clearance(v):
    """3D distance from v (Blender metres, HF origin) to the cone skin, signed by the section test (negative: outside)."""
    dist = cone_tree().find_nearest(v)[3]
    return dist if sec_inside(cone_section(v.x * 100.0), (v.y, v.z)) > 0 else -dist


def cone_y_limit(X, z, margin=0.06):
    """Largest |Blender y| at (X, z) that keeps a point `margin` inside the cone skin (3D), 0 if none."""
    key = (round(X, 1), round(z, 3))
    if key not in _CONE_LIM:
        x = X / 100.0
        if cone_clearance(Vector((x, 0.0, z))) < margin:
            _CONE_LIM[key] = 0.0
        else:
            lo, hi = 0.0, 2.6
            for _ in range(26):
                mid = (lo + hi) / 2
                if cone_clearance(Vector((x, mid, z))) >= margin:
                    lo = mid
                else:
                    hi = mid
            _CONE_LIM[key] = lo
    return _CONE_LIM[key]


def _sl_cone():
    a = Asset('SM_ShipExt_NoseCone', 'Nose cone (ship layout; SM_ShipExt_Nose retires): HF X 1850 (joins SM_ShipExt_Hull seamlessly) to the rounded point at X 2545 (sphere r 25 round (2520, 0, 30): the tip droops near floor level so it stays under the pilot\'s 10 deg sightline). Stations: rounded superellipses through the brief\'s top / bottom / half-width (widest at 45 % of the height, exponent 2.5 to 2.0); below the widest line the hull\'s own section (straight side, r 30 chine, belly) carries on to X 2120 and blends into the superellipse by X 2275 (Review 1: the cockpit\'s lower walls stay inside), 32 segments round, 33 stations; the windshield planes (front 40 deg, sides turned 45 deg about the hinge lines) are flats 10 cm outside the glass (the inside skin + reveal close the gap), blended back into the round over X 2275-2350. Four pane openings with chrome frames 4 wide / 2 proud. A chrome trim ring 3 wide at the hull join. Livery: the orange stripe swoops from the flanks (Z 185-215) down each cheek under the side panes and narrows to a point at about (2500, +-40, 35); GS-112 (Ink, cap 26) on each cheek aft of the side pane, clear of the stripe and the rails. Pivot = HF origin. Sockets Dent (starboard shoulder by the windshield spur, +Z out), PlateSeat_Out, Hole_Out, JobPoint (over the copilot pane\'s hole point on the glass\'s outer face, +Z out along the pane\'s outer normal). UCX: a shell of thin convex slabs on the skin from X 1850 to 2350 (2 cm in from the skin, at most about 5 cm with the chord sag; nothing inside the cockpit), one hull for the tip 2350-2545.')
    phis = [-90 + 360 * k / CONE_NSEG for k in range(CONE_NSEG)]
    rows = [[cone_pt(X, ph) for ph in phis] for X in CONE_XS]
    out_fn = lambda c: Vector((0, c.y, c.z - 0.6)) if c.x < 24.0 else (c - Vector((25.20, 0, 0.30)))
    skin = grid_bm(rows, lambda c: 'HullCream', lambda c: out_fn(c), closed=True)
    cut = []
    for nm, F, outl in pane_frames():
        cut.append(bm_xf(bm_uv(bm_extrude(outl, -0.40, 0.30), 'Ink'), F))
    a.add(bool_cut_ht(skin, cut), None, mat=Matrix.Identity(4), keep_uv=True, smooth_angle=35)
    for nm, F, outl in pane_frames():                        # outside chrome frames, 4 wide, 2 proud, on the flats
        o = ccw(outl)
        a.add(bm_rim(offset_poly(o, 0.04), o, 0.10, 0.12), 'ChromeTrim', mat=F @ Matrix.Diagonal((1, 1, -1, 1)))
    ring = [[cone_pt(X, ph) + cone_norm(X, ph) * 0.003 for ph in phis] for X in (1850.5, 1853.5)]
    a.add(orient(bm_tris(qstrip(ring, True)), lambda c: Vector((0, c.y, c.z - 1.5))), 'ChromeTrim', mat=Matrix.Identity(4))
    # livery: the stripe swoop, sampled on the surface
    st = [(1850, 2.00, 0.150), (1950, 1.96, 0.150), (2030, 1.55, 0.140), (2110, 1.05, 0.120), (2190, 0.58, 0.100),
          (2260, 0.48, 0.085), (2330, 0.42, 0.070), (2400, 0.385, 0.055), (2460, 0.36, 0.035), (2500, 0.35, 0.0)]
    for side in (1, -1):
        rws = []
        for X in list(range(1850, 2500, 20)) + [2500]:
            zc_, hw_ = lerp_tab(st, X)
            row = []
            for z_ in (zc_ - hw_, zc_, zc_ + hw_):
                ph = cone_at_z(X, z_, side)
                row.append(cone_pt(X, ph) + cone_norm(X, ph) * 0.005)
            rws.append(row)
        a.add(orient(bm_tris(qstrip(rws)), lambda c: Vector((0, c.y, c.z - 0.6))), 'ShuttleOrange', mat=Matrix.Identity(4))
        b = bm_text('GS-112', 0.26, 0.95, 1)
        for v in b.verts:
            u, w = v.co.x, v.co.y
            X = 2060 - side * u * 100.0
            ph = cone_at_z(X, 0.80 + w, side)
            v.co = cone_pt(X, ph) + cone_norm(X, ph) * 0.004
        orient(b, lambda c: Vector((0, c.y, c.z - 0.6)))
        a.add(b, 'Ink', mat=Matrix.Identity(4))
    # sockets
    ph = cone_at_y(2060, -1.50)
    a.socket('Dent', mat=m_on(tuple(cone_pt(2060, ph)), (1, 0, 0), tuple(cone_norm(2060, ph))))
    # the outside nose job over the inside hole on the copilot pane's outer face (brief section 10; kept there after the
    # placement fix: an outside patch over the inside hole beats margin; the rule is 27 m of rail path)
    hole = PF_S @ Vector((OV_HOLE[0], OV_HOLE[1], -0.002))
    for nm in ('PlateSeat_Out', 'Hole_Out', 'JobPoint'):
        a.socket(nm, mat=m_on(tuple(hole), tuple(WS_V), tuple(-WS_N)))
    # collision (in-level fix: the three solid hulls filled the cockpit): a shell of thin convex slabs on the skin round
    # the cockpit (X 1850-2350): each slab is the skin and the skin 2 cm in along its normal over a run of stations and
    # of the 32 segments, merged while the inner chord sags 1.5 cm or less (so no slab reaches more than about 5 cm in;
    # the cockpit shell is 6+ cm inside the skin); the pane openings are covered (the shell has a box per pane too).
    # The tip forward of the glass (X 2350-2545) stays one hull. LAYOUT NOSECOL checks the cockpit's inside is clear.
    COL_T, SAG = 0.02, 0.015
    n_ = CONE_NSEG
    XS_ = [X for X in CONE_XS if X <= 2350]
    P_ = {X: [cone_pt(X, ph) for ph in phis] for X in XS_}
    I_ = {X: [P_[X][k] - cone_norm(X, phis[k]) * COL_T for k in range(n_)] for X in XS_}
    bands, i0 = [], 0
    while i0 < len(XS_) - 1:
        i1 = i0 + 1
        while i1 + 1 < len(XS_) and all(seg_dist(I_[XS_[m]][k], I_[XS_[i0]][k], I_[XS_[i1 + 1]][k]) <= SAG
                                        for m in range(i0 + 1, i1 + 1) for k in range(n_)):
            i1 += 1
        bands.append(XS_[i0:i1 + 1])
        i0 = i1
    nslab = 0
    for Xb in bands:
        k0 = 0
        while k0 < n_:
            k1 = k0 + 1
            while k1 < n_ and all(seg_dist(I_[X][m % n_], I_[X][k0 % n_], I_[X][(k1 + 1) % n_]) <= SAG
                                  for X in Xb for m in range(k0 + 1, k1 + 1)):
                k1 += 1
            ks = [k % n_ for k in range(k0, k1 + 1)]
            a.col_hull([tuple(v) for X in Xb for k in ks for v in (P_[X][k], I_[X][k])])
            nslab += 1
            k0 = k1
    a.col_hull([tuple(cone_pt(X, ph)) for X in CONE_XS if X >= 2350 for ph in phis[::2]])
    SHIPL['cone_slabs'] = (len(bands), nslab)
    SHIPL['cone_rows'] = rows


def _sl_wings():
    a = rebuild('SM_ShipExt_Wing', 'Both delta wings in one mesh (ship layout rebuild): rooted low on each flank, root X 40-790 at Z 42-64 (the top under the porthole rings), the leading edge swept back to a tip chord X 40-200 at HF Y +-450, the trailing edge straight across at X 40, 22 thick at the root, 8 at the tip, flat top, 6 deg dihedral; Shuttle Orange leading-edge nose and a 15 cm band on top, NO STEP (Ink, cap 6) near each tip. Pivot = HF origin. UCX: one convex hull per wing.')
    ORANGE_Q = (0, 1, 6, 7)
    dh = math.tan(math.radians(6))
    for side in (1, -1):
        Mm = Matrix.Diagonal((1, side, 1, 1))
        secs = []
        for yy, le, te, th in ((2.19, 7.90, 0.40, 0.22), (4.50, 2.00, 0.40, 0.08)):
            top = 0.64 + (yy - 2.19) * dh
            S_ = wing_section(le - te, th, top=top)
            secs.append([Vector((le - d, yy, z)) for d, z in S_])
        wb = bmesh.new()
        V = [[wb.verts.new(p) for p in s_] for s_ in secs]
        m_ = len(V[0])
        sw_ = {}
        for k in range(m_):
            f = wb.faces.new((V[0][k], V[0][(k + 1) % m_], V[1][(k + 1) % m_], V[1][k]))
            sw_[f] = 'ShuttleOrange' if k in ORANGE_Q else 'HullCream'
        for cap in (V[0], V[1]):
            sw_[wb.faces.new(cap)] = 'HullCream'
        bmesh.ops.recalc_face_normals(wb, faces=wb.faces)
        uvl = wb.loops.layers.uv.verify()
        for f, sw in sw_.items():
            for l in f.loops:
                l[uvl].uv = cell_uv(sw)
        bmesh.ops.triangulate(wb, faces=[f for f in wb.faces if len(f.verts) > 4], quad_method='BEAUTY', ngon_method='EAR_CLIP')
        a.add(wb, None, mat=Mm, keep_uv=True)
        t0, t1 = 0.64 + 0.0012, 0.64 + (4.50 - 2.19) * dh + 0.0012
        band = [(7.90 - 0.10, 2.19, t0), (2.00 - 0.10, 4.50, t1), (2.00 - 0.25, 4.50, t1), (7.90 - 0.25, 2.19, t0)]
        polys_add(a, [face(band, (0, 0, 1))], 'ShuttleOrange', mat=Mm)
        yN = 3.95
        F = T(1.15, side * yN, 0.64 + (yN - 2.19) * dh + 0.0015) @ R(-side * 6, 0, 0) @ (Matrix.Identity(4) if side > 0 else R(0, 0, 180))
        text(a, 'NO STEP', 0.06, 'Ink', F, 0, 0, 0, max_w=0.9, res=1)
        a.col_hull([tuple(Mm @ p) for s_ in secs for p in s_])


POD_Y, POD_Z, POD_R = 3.10, 0.04, 0.34
POD_DX = 0.83                                     # placement fix (plan section 18 and the in-level test): the pods moved 83
#                                                   forward so the nozzle mouth (X +3) is ahead of the aft face (X 0), clear of the dock
POD_PIV = (1.00 + POD_DX, 0.665)                  # pylon root inside the wing's underside (HF X 183, Z 66.5)
POD_KINK = 0.45
POD_X0, POD_X1 = -0.80 + POD_DX, 1.60 + POD_DX    # pod extents along HF X (nozzle mouth, nose tip)


def _sl_pods():
    rt = rebuild('SM_ThrusterPod_Root', 'Engine pod pylon, upper half (ship layout rebuild; placement fix: 83 forward, root raised into the wing): a slate streamlined strut 80 chord x 8 thick from the wing\'s underside down to the Kink (Z 45), its top in a slate fairing pad 90 x 14 x 4.5 sunk 3 into the wing\'s underside (the wing\'s underside there is Z 64-68). Port pod pivot at HF (183, -310, 66.5) [Blender y +3.10]; the starboard pod is the same pair placed with scale Y -1 (as built). +X forward, +Z up. Socket Kink (SM_ThrusterPod_Tip). UCX: one box.')
    strut = [(0.40, 0.0), (0.27, 0.03), (0.0, 0.04), (-0.27, 0.032), (-0.40, 0.0), (-0.27, -0.032), (0.0, -0.04), (0.27, -0.03)]
    kz = POD_KINK - POD_PIV[1]
    rt.add(bm_extrude(strut, kz, 0.0), 'PanelSlate', smooth_angle=50)
    rt.add(bm_extrude(rrect(0.90, 0.14, 0.05, 3), -0.015, 0.03, cham=0.006), 'PanelSlate')     # top sunk in the wing
    rt.socket('Kink', (0, 0, kz))
    rt.col((0.80, 0.08, -kz), (0, 0, kz / 2))
    tp = rebuild('SM_ThrusterPod_Tip', 'Engine pod (ship layout rebuild: the main engines, under each wing): the lower pylon (slate strut 80 chord, Z 45 down to the pod) and a bullet pod 240 long, r 34, axis at HF Y +-310, Z 4, from the nozzle mouth at X +3 to the nose at X 243 (placement fix: 83 forward of the first build; the mesh is unchanged about its Kink pivot): Hull Cream body with a boat-tail, a chrome intake ring r 28 round a Shuttle Orange nose cone, an orange band r 34.5 x 6 at mid-length, a flared chrome nozzle bell (r 26 at X -40 to the mouth r 32 at X -80, 16 segments) with an Ink throat. Pod bottom at Z -30. One mesh for both pods (SM_ThrusterPod_Letter_P / _S at socket Letter). Pivot = the Kink socket (it turns there: Broken = 25 deg). Sockets Dent (pod top, +Z out), Smoke and Exhaust (the nozzle mouth, +X aft), JobPoint (inboard side at X 40, facing inboard), Splint (the kink, +X along the pylon), Letter (outboard side, mid-length). UCX: one capsule hull.')
    K = Vector((POD_PIV[0] - POD_DX, 0, POD_KINK))  # the mesh is built at the first build's HF X; POD_DX moves the placement
    L = lambda x, z: (x - K.x, z - K.z)
    tp.add(bm_extrude(strut, POD_Z + POD_R - 0.02 - K.z, 0.0), 'PanelSlate', smooth_angle=50, mat=T(-0.0, 0, 0))
    PZ = T(*L(0, POD_Z)[:1], 0, L(0, POD_Z)[1]) @ R(0, 90, 0)          # lathe z = HF X
    PZ = T(-K.x, 0, POD_Z - K.z) @ R(0, 90, 0)
    # lathe (r, z) with z = HF X along the pod axis (R(0,90,0): local z -> +X)
    tp.add(lathe_wind([(0.27, -0.40), (0.32, -0.32), (POD_R, -0.20), (POD_R, 1.28)], 20), 'HullCream', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(POD_R + 0.005, 0.37), (POD_R + 0.005, 0.43)], 20), 'ShuttleOrange', mat=PZ)
    tp.add(lathe_wind([(POD_R, 1.28), (0.31, 1.33), (0.28, 1.34), (0.26, 1.32)], 20), 'ChromeTrim', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.27, 1.30), (0.22, 1.43), (0.13, 1.54), (0.0, 1.60)], 20), 'ShuttleOrange', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.27, -0.40), (0.265, -0.48), (0.275, -0.60), (0.30, -0.72), (0.32, -0.80), (0.31, -0.80)], 16), 'ChromeTrim', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.31, -0.80), (0.29, -0.70), (0.255, -0.55), (0.24, -0.45), (0.0, -0.45)], 16), 'Ink', mat=PZ, smooth_angle=50)
    tp.socket('Dent', (0.40 - K.x, 0, POD_Z + POD_R - K.z))
    for nm in ('Smoke', 'Exhaust'):
        tp.socket(nm, mat=m_on((-0.80 - K.x, 0, POD_Z - K.z), (-1, 0, 0), (0, 0, 1)))
    tp.socket('JobPoint', mat=m_on((0.40 - K.x, -(POD_R + 0.005), POD_Z - K.z), (0, -1, 0), (0, 0, 1)))
    tp.socket('Splint', mat=m_on((0, 0, 0), (0, 0, 1), (1, 0, 0)))
    tp.socket('Letter', mat=m_on((0.40 - K.x, POD_R + 0.012, POD_Z - K.z), (0, 1, 0), (0, 0, 1)))
    tp.col_hull([(x_ - K.x, POD_R * math.cos(2 * math.pi * k / 12), POD_Z - K.z + POD_R * math.sin(2 * math.pi * k / 12))
                 for x_ in (-0.70, 1.28) for k in range(12)] + [(1.60 - K.x, 0, POD_Z - K.z), (-0.80 - K.x, 0, POD_Z - K.z)])


def _sl_mast():
    old = ASSETS['SM_ShipExt_AntennaMast']
    ms = rebuild('SM_ShipExt_AntennaMast', 'Antenna mast (ship layout rebuild: geometry unchanged, pivot moved): slate base flange r 18, chrome pole r 5 x 100, chrome cup r 9 x 12 on top with a Shuttle Orange key notch on its fore side. Pivot at the base flange\'s centre on the hull, +Z up, +X toward the nose; placed on the crown at HF (450, 0, 370), 50 ahead of the fin\'s root. Sockets DishSeat (the cup floor centre, +Z up, +X forward), CablePoint (the cup\'s port side, +X out), JobPoint (= DishSeat). UCX: one box.')
    ms.add(bm_cyl(0.18, 0.04, 16, bev=0.01, segs=1), 'PanelSlate', (0, 0, 0.0))
    ms.add(bm_cyl(0.05, 1.00, 12), 'ChromeTrim', (0, 0, 0.52))
    ms.add(lathe_wind([(0.05, 0.0), (0.09, 0.02), (0.09, 0.12), (0.075, 0.12), (0.075, 0.04), (0.0, 0.04)], 16), 'ChromeTrim',
           mat=T(0, 0, 1.02), smooth_angle=50)
    ms.add(bm_box(0.012, 0.03, 0.06), 'ShuttleOrange', (0.088, 0, 1.11))
    ms.socket('DishSeat', (0, 0, 1.06))
    ms.socket('JobPoint', (0, 0, 1.06))
    ms.socket('CablePoint', mat=m_on((0, 0.092, 1.08), (0, 1, 0), (0, 0, 1)))
    ms.col((0.36, 0.36, 1.16), (0, 0, 0.58))


def _sl_door_ring():
    a = Asset('SM_ShipExt_RearDoorRing', 'Rear door ring (ship layout: the door is home), on the aft face (X -10) round the 180 x 230 cargo door: a Hi-Vis / Ink hazard band 12 wide round the sides and top (HF Y +-90..+-102, Z 230-242, 45 deg stripes 8 wide), a rough row of 22 chrome rivet domes r 1.5 just outside it (three crooked: the bolted-on airlock), AIRLOCK / CARGO (Ink, cap 14) above (Z 268-300), a slate tab for the built SM_Airlock_HomeLamp_Off / _On at Z 318, and a taped Shuttle Orange 12-point starburst r 24 port of the door at (Y -165, Z 150): NOW WITH (cap 4) / AIRLOCK! (cap 8), two Regolith tabs, one corner lifting 4 deg. Pivot = HF origin. Sockets HomeLamp, DoorPlane (the door opening\'s centre on the aft face, +X aft). No collision.', nocol=True)
    XF = HULL_X0
    F = T(XF, 0, 0) @ FACE['-X']                 # drawing: x = reader's right (Blender +Y = HF port... seen from behind: right = +Y)
    # FACE['-X']: drawing x -> -Y; seen from aft (looking +X) the reader's right is -Y (starboard). Good.
    for x0, x1 in ((-1.02, -0.90), (0.90, 1.02)):
        hazard(a, F, x0, 0.0, x1, 2.30, w=0.08, z=0.002)
    hazard(a, F, -1.02, 2.30, 1.02, 2.42, w=0.08, z=0.002)
    pts = []
    for k in range(22):
        t = k / 21
        L = 2 * 2.36 + 2.10
        s_ = t * L
        if s_ < 2.36:
            p = (-1.08, s_)
        elif s_ < 2.36 + 2.10:
            p = (-1.08 + (s_ - 2.36), 2.48)
        else:
            p = (1.08, 2.48 - (s_ - 2.36 - 2.10))
        if k in (4, 11, 17):
            p = (p[0] + (0.01 if p[1] < 2.4 else 0.0), p[1] + (0.0 if p[1] < 2.4 else 0.01))
        pts.append(p)
    for x_, y_ in pts:
        a.add(rivet(0.015, 6), 'ChromeTrim', mat=F @ T(x_, y_, 0.0))
    text(a, 'AIRLOCK', 0.14, 'Ink', F, 0, 2.93, 0.002, max_w=1.6, res=1)
    text(a, 'CARGO', 0.14, 'Ink', F, 0, 2.75, 0.002, max_w=1.6, res=1)
    a.add(bm_extrude(rrect(0.16, 0.12, 0.02, 2), 0.0, 0.02, cham=0.004, back=False), 'PanelSlate', mat=F @ T(0, 3.18, 0))
    SB = F @ T(-1.65, 1.50, 0.004) @ R(0, 0, -6)
    star = [((0.24 if k % 2 == 0 else 0.17) * math.cos(math.pi * k / 12), (0.24 if k % 2 == 0 else 0.17) * math.sin(math.pi * k / 12)) for k in range(24)]
    a.add(bm_flat_tri([star], 0.0), 'ShuttleOrange', mat=SB)
    text(a, 'NOW WITH', 0.04, 'Ink', SB, 0, 0.05, 0.0006, max_w=0.28, res=1)
    text(a, 'AIRLOCK!', 0.08, 'Ink', SB, 0, -0.04, 0.0006, max_w=0.30, res=1)
    for cx_, cy_, g in ((-0.20, 0.16, 30), (0.20, -0.16, 30)):
        a.add(bm_flat_polys([rot2(rect(-0.012, -0.03, 0.012, 0.03), g, cx_, cy_)], 0.0012), 'Regolith', mat=SB)
    a.socket('HomeLamp', mat=m_on((XF - 0.02, 0, 3.18), (-1, 0, 0), (0, 0, 1)))
    a.socket('DoorPlane', mat=m_on((XF, 0, 1.15), (-1, 0, 0), (0, 0, 1)))


def _sl_cap_hatch():
    cp = Asset('SM_ShipExt_PillboxCap', 'Pillbox roof cap (ship layout, capped now; the blaster is milestone 5): a shallow Hull Cream domed plate r 80, 8 high, a chrome rim r 80-84 with 16 bolt heads, a Panel Slate band r 60-70 carrying FUTURE OPTION (Hull Cream, cap 7) round its front half and SOLD SEPARATELY (cap 4) round its back half. On the crown at HF (1500, 0, 370); pivot at its centre on the hull, +Z out, +X toward the nose. UCX: one 12-sided convex hull.')
    cp.add(bm_dome_cap(0.80, 0.08, 16, 3), 'HullCream')
    cp.add(lathe_wind([(0.84, -0.01), (0.84, 0.012), (0.80, 0.02)], 16), 'ChromeTrim', smooth_angle=50)
    for k in range(16):
        g = 2 * math.pi * (k + 0.5) / 16
        cp.add(rivet(0.014, 4), 'ChromeTrim', (0.82 * math.cos(g), 0.82 * math.sin(g), 0.018))
    zb = lambda r: 0.08 * (1 - (r / 0.80) ** 2)
    band = [[Vector((r_ * math.cos(2 * math.pi * k / 24), r_ * math.sin(2 * math.pi * k / 24), zb(r_) + 0.002)) for k in range(24)] for r_ in (0.70, 0.60)]
    cp.add(orient(bm_tris(qstrip(band, True)), lambda c: Vector((0, 0, 1))), 'PanelSlate', mat=Matrix.Identity(4))
    for s_, cap, ang in (('FUTURE OPTION', 0.07, 0.0), ('SOLD SEPARATELY', 0.04, 180.0)):
        b = bm_text(s_, cap, 1.6, 1)
        for v in b.verts:
            r_ = 0.65 + v.co.y * (1 if ang == 0 else 1)
            g = math.radians(ang) - v.co.x / 0.65 if ang == 0 else math.radians(ang) - v.co.x / 0.65
            r_ = 0.65 - v.co.y if ang == 0 else 0.65 + v.co.y
            g = math.radians(ang) + (v.co.x / 0.65 if ang == 0 else -v.co.x / 0.65)
            g = math.radians(ang) - v.co.x / 0.65 if ang == 0 else math.radians(ang) + v.co.x / 0.65
            v.co = Vector((r_ * math.cos(g), r_ * math.sin(g), zb(r_) + 0.004))
        orient(b, lambda c: Vector((0, 0, 1)))
        cp.add(b, 'HullCream', mat=Matrix.Identity(4))
    cp.col_hull([(0.84 * math.cos(2 * math.pi * k / 12), 0.84 * math.sin(2 * math.pi * k / 12), z_) for k in range(12) for z_ in (-0.02, 0.025)] + [(0, 0, 0.08)])
    ht = Asset('SM_Cabin_CeilingHatch', 'Pillbox ceiling hatch (ship layout, capped now): a round slate hatch r 45 in a chrome ring r 45-50, four slate dogs, and a taped Hull Cream card 22 x 8 across it: ROCK-BUSTER TURRET (Ink, cap 2) / NOT YET. SEE SALES. (cap 1.6). On the cabin crown at HF (1500, 0, 342) (the crown vertex is at 350; its two top facets fall to 343 at r 50); pivot at its centre, +Z down (into the cabin), +X toward the nose. No collision (above head height).', nocol=True)
    ht.add(bm_disc(0.45, 20), 'PanelSlate', mat=T(0, 0, 0.012))
    ht.add(lathe_wind([(0.50, 0.0), (0.50, 0.015), (0.47, 0.025), (0.45, 0.02)], 20), 'ChromeTrim', smooth_angle=50)
    for k in range(4):
        g = math.pi / 4 + math.pi / 2 * k
        ht.add(bm_box(0.10, 0.04, 0.02), 'PanelSlate', mat=T(0.40 * math.cos(g), 0.40 * math.sin(g), 0.022) @ R(0, 0, math.degrees(g)))
    HC = T(0, 0, 0.0125) @ R(0, 0, 4)
    ht.add(bm_flat_polys([rect(-0.11, -0.04, 0.11, 0.04)]), 'HullCream', mat=HC)
    text(ht, 'ROCK-BUSTER TURRET', 0.02, 'Ink', HC, 0, 0.012, 0.0005, max_w=0.20, res=1)
    text(ht, 'NOT YET. SEE SALES.', 0.016, 'Ink', HC, 0, -0.018, 0.0005, max_w=0.20, res=1)
    for cx_, g in ((-0.11, 25), (0.11, -25)):
        ht.add(bm_flat_polys([rot2(rect(-0.008, -0.02, 0.008, 0.02), g, cx_, 0.0)], 0.001), 'Regolith', mat=HC)


def bm_dome_cap(r, h, nu=24, nv=4):
    """Shallow dome z = h (1 - (rho / r)^2), facing up."""
    rows = [[Vector((rho * math.cos(2 * math.pi * k / nu), rho * math.sin(2 * math.pi * k / nu), h * (1 - (rho / r) ** 2)))
             for k in range(nu)] for rho in [r * (1 - j / nv) for j in range(nv)]]
    q = qstrip(rows, True)
    inner = rows[-1]
    q += [[inner[k], inner[(k + 1) % nu], Vector((0, 0, h))] for k in range(nu)]
    return orient(bm_tris(q), lambda c: Vector((0, 0, 1)))


def _sl_reel_mount():
    a = Asset('SM_TetherReel_WallMount', 'Tether reel wall mount (ship layout: the reels leave the locker ends): a Panel Slate plate 30 x 30 x 2 with four chrome screws and a slate standoff boss r 8 x 4, so the built reel body (its Reel_* pose: +X along the axle, away from the mount) sits on a wall as it sat on the locker\'s end. Pivot = the plate\'s back centre on the wall, +X out of the wall, +Z up. Socket Reel (the boss face centre, +X out). No collision.', nocol=True)
    a.add(bm_extrude(rrect(0.30, 0.30, 0.02, 1), 0.0, 0.02, back=False), 'PanelSlate', mat=FACE['+X'])
    for sy in (-1, 1):
        for sz in (-1, 1):
            a.add(rivet(0.008, 4), 'ChromeTrim', mat=T(0.02, sy * 0.12, sz * 0.12) @ R(0, 90, 0))
    a.add(lathe_wind([(0.08, -0.02), (0.08, 0.02), (0.0, 0.02)], 6), 'PanelSlate', mat=T(0.04, 0, 0) @ R(0, 90, 0))
    a.socket('Reel', (0.06, 0, 0))


# ================================================================ L1 the inner door frame without the arc cheeks
def _sl_inner_door():
    global SECTION
    SECTION = 'EVA'
    _eva_inner_door(cheeks=False)
    ASSETS['SM_Airlock_InnerDoor_Frame'].also = ('ShipLayout',)
    SL_RET['SM_Airlock_InnerDoor_Frame'] = 'EVA'
    SECTION = 'ShipLayout'


# ================================================================ L3 copilot seat, door leaf, door and air panel
def sl_seat(ps, cushion, arms, card):
    """The F1 chair (pilot geometry) with the cushion colour carried round the back (Review 1 fix 4): a band 6 tall across
    the top of the shell back and the headrest's rear pad in the cushion swatch, the G badge on the pad, the taped card
    20 x 9 on the shell back below it. arms = ((side, x centre), ...); card = (line 1, line 2)."""
    PB = PS_BACK
    ps.add(bm_cyl(0.30, 0.03, 16, bev=0.008, segs=1), 'PanelSlate', (0.03, 0, 0.015))
    ps.add(bm_cyl(0.09, 0.34, 12), 'ChromeTrim', (0.03, 0, 0.20))
    ps.add(bm_box(0.62, 0.66, 0.08, 0.035, 2), 'HullCream', (0.04, 0, 0.40))
    for sy in (-1, 1):
        ps.add(bm_box(0.50, 0.05, 0.12, 0.02, 2), 'HullCream', (0.07, sy * 0.305, 0.48))
    ps.add(bm_box(0.37, 0.54, 0.03, 0.012, 2), cushion, (0.125, 0, 0.455))
    ps.add(bm_box(0.08, 0.66, 0.62, 0.035, 2), 'HullCream', mat=PB @ T(0.04, 0, 0.31))
    ps.add(bm_box(0.08, 0.72, 0.30, 0.035, 2), 'HullCream', mat=PB @ T(0.04, 0, 0.75))
    for sy in (-1, 1):
        ps.add(bm_box(0.15, 0.04, 0.30, 0.018, 2), 'HullCream', mat=PB @ T(0.105, sy * 0.34, 0.75) @ R(0, 0, -sy * 15))
    ps.add(bm_box(0.03, 0.58, 0.74, 0.012, 2), cushion, mat=PB @ T(0.095, 0, 0.45))
    for z_ in (0.36, 0.58):
        ps.add(bm_box(0.004, 0.56, 0.006), 'Ink', mat=PB @ T(0.111, 0, z_))
    for sy, xc in arms:
        ps.add(bm_box(0.26, 0.07, 0.05, 0.015, 2), 'PanelSlate', (xc, sy * 0.37, 0.65))
        ps.add(bm_cyl(0.012, 0.19, 8), 'ChromeTrim', (xc, sy * 0.37, 0.53))
        ps.add(bm_box(0.04, 0.05, 0.02, 0.005, 1), 'ChromeTrim', (xc, sy * 0.345, 0.45))
    ps.add(bm_box(0.015, 0.66, 0.02), 'ChromeTrim', (0.355, 0, 0.43))
    # the back: cushion band over the top edge, the rear pad, the badge on it, the card below
    ps.add(bm_box(0.10, 0.74, 0.06, 0.02, 2), cushion, mat=PB @ T(0.04, 0, 0.87))
    ps.add(bm_box(0.008, 0.46, 0.17, 0.003, 1), cushion, mat=PB @ T(-0.004, 0, 0.735))
    badge(ps, 0.06, PB @ T(-0.008, 0, 0.735) @ FACE['-X'])
    badge(ps, 0.04, PB @ T(0.08, 0, 0.86) @ FACE['+X'])
    CC = PB @ T(0, 0, 0.53) @ FACE['-X']
    ps.add(bm_flat_polys([rect(-0.10, -0.045, 0.10, 0.045)], 0.001), 'HullCream', mat=CC)
    text(ps, card[0], 0.022, 'Ink', CC, 0, 0.016, 0.0015, max_w=0.18, res=2)
    text(ps, card[1], 0.015, 'Ink', CC, 0, -0.020, 0.0015, max_w=0.18, res=2)
    for cx_, g in ((-0.10, 20), (0.10, -20)):
        ps.add(bm_flat_polys([rot2(rect(-0.009, -0.025, 0.009, 0.025), g, cx_, 0.0)], 0.002), 'Regolith', mat=CC)
    ps.col((0.72, 0.74, 0.47), (0, 0, 0.235))
    ps.col((0.10, 0.66, 0.90), mat=PB @ T(0.05, 0, 0.45))


def _sl_pilot_seat():
    ps = rebuild('SM_FlightDeck_PilotSeat', "Captain's chair (ship layout rebuild, Review 1 fix 4; geometry and sockets unchanged): orange-cushioned cream bucket seat with egg-chair head wings on a chrome pedestal, 0.72 x 0.74 x 1.28 m, pan top 0.47; the Shuttle Orange carried round the back so the captain's chair is found from the door: a band 6 tall across the top of the shell back and the headrest's rear pad (46 x 17) under the G badge; the taped CAPTAIN / OR WHOEVER card 20 x 9 below it; the split taped across the cushion's front edge. Pilot faces +X. Pivot at floor centre; place at the console's SOCKET_PilotSeat. Sockets SitPoint, PilotEye (18, 0, 122), ExitPoint (the pilot's left, outboard). UCX: 2.")
    sl_seat(ps, 'ShuttleOrange', ((1, 0.22), (-1, 0.12)), ('CAPTAIN', 'OR WHOEVER'))
    TP = T(0.27, 0.12, 0.47)
    ps.add(bm_flat_polys([rect(-0.004, -0.04, 0.004, 0.04)], 0.0005), 'Ink', mat=TP)
    for g in (35, -35):
        ps.add(bm_flat_polys([rot2(rect(-0.06, -0.015, 0.06, 0.015), g)], 0.001 if g > 0 else 0.0015), 'Regolith', mat=TP)
    ps.socket('SitPoint', (0.05, 0, 0.47))
    ps.socket('PilotEye', (0.18, 0, 1.22))
    ps.socket('ExitPoint', (0, 0.80, 0))


def _sl_copilot_seat():
    ps = Asset('SM_FlightDeck_CopilotSeat', "Copilot's chair (ship layout L3, Review 1 fix 4): SM_FlightDeck_PilotSeat's geometry mirrored (the short armrest on the left, toward the pedestal) with Cabin Teal cushions and tuck seams; the Cabin Teal carried round the back: a band 6 tall across the top of the shell back and the headrest's rear pad under the G badge; the taped Hull Cream card 20 x 9 on the shell back below it, centre: CO-PILOT (Ink, cap 2.2) / ALSO WHOEVER (cap 1.5), two Regolith tabs; no tape on the cushion. Copilot faces +X. Pivot at floor centre; place at the console's SOCKET_CopilotSeat. Sockets SitPoint (5, 0, 47), CopilotEye (18, 0, 122), ExitPoint (the copilot's right, outboard). UCX: 2 as the pilot seat.")
    sl_seat(ps, 'CabinTeal', ((1, 0.12), (-1, 0.22)), ('CO-PILOT', 'ALSO WHOEVER'))
    ps.socket('SitPoint', (0.05, 0, 0.47))
    ps.socket('CopilotEye', (0.18, 0, 1.22))
    ps.socket('ExitPoint', (0, -0.80, 0))


DL_W, DL_H, DL_T = 1.04, 2.04, 0.05


def _sl_door_leaf():
    a = Asset('SM_CockpitDoor_Leaf', 'Cockpit door leaf (ship layout L3): a plain crew door, rounded rectangle 104 W x 204 H x 5 (top corners r 22, bevel 1), Hull Cream both faces with a slate kick plate 0-30 and a 4 cm orange band at Z 120-124 on both faces, a round porthole at Z 155 (glass r 15 on MATERIAL SLOT 1, chrome ring r 15-20 both faces: passengers peek in), a recessed pull on both faces at the leading edge (HF Y -42: a Hi-Vis bar r 2 x 22 in a slate pocket), a Hull Cream PLEASE KNOCK plate 24 x 7 on the cabin face under the porthole. Pivot = the leaf\'s bottom centre on its cabin face (-X), at bulkhead B\'s SOCKET_DoorLeaf; slides along Blender -Y = HF +Y (starboard) 105 cm in 0.6 s, kinematic. Sockets UsePoint_Cabin, UsePoint_Cockpit (the pulls, +X out of each face), Knock (Z 140 on the cabin face, +X toward the cabin). One UCX box 104 x 5 x 204.')
    a.mats = [MAT, MAT_GLASS]
    out = [(DL_W / 2, 0.0), (DL_W / 2, DL_H - 0.22)] + \
          [(DL_W / 2 - 0.22 + 0.22 * math.cos(math.radians(g)), DL_H - 0.22 + 0.22 * math.sin(math.radians(g))) for g in range(15, 90, 15)] + \
          [(DL_W / 2 - 0.22, DL_H), (-DL_W / 2 + 0.22, DL_H)] + \
          [(-DL_W / 2 + 0.22 - 0.22 * math.sin(math.radians(g)), DL_H - 0.22 + 0.22 * math.cos(math.radians(g))) for g in range(15, 90, 15)] + \
          [(-DL_W / 2, DL_H - 0.22), (-DL_W / 2, 0.0)]
    body = bm_uv(bm_xf(bm_prism(out, 0.0, DL_T), YZ_TO_XYZ), 'HullCream')
    hole = bm_uv(bm_xf(bm_cyl(0.15, 0.2, 20), T(DL_T / 2, 0, 1.55) @ R(0, 90, 0)), 'HullCream')
    pk = [bm_uv(bm_xf(bm_box(0.03, 0.08, 0.30), T(x_, 0.42, 1.00)), 'PanelSlate') for x_ in (0.0, DL_T)]
    a.add(bool_cut(body, [hole] + pk), None, mat=Matrix.Identity(4), keep_uv=True)
    for xf_, Fc in ((-0.001, FACE['-X']), (DL_T + 0.001, FACE['+X'])):
        F = T(xf_, 0, 0) @ Fc
        a.add(bm_flat_polys([rect(-DL_W / 2 + 0.01, 0.0, DL_W / 2 - 0.01, 0.30)], 0.0), 'PanelSlate', mat=F)
        a.add(bm_flat_polys([rect(-DL_W / 2 + 0.01, 1.20, DL_W / 2 - 0.01, 1.24)], 0.0), 'ShuttleOrange', mat=F)
        a.add(lathe_wind([(0.20, 0.0), (0.20, 0.012), (0.17, 0.02), (0.15, 0.012)], 20), 'ChromeTrim', mat=F @ T(0, 1.55, 0), smooth_angle=50)
    for x_ in (0.015, DL_T - 0.015):
        a.add(bm_cyl(0.02, 0.22, 8), 'HiVisYellow', (x_, 0.42, 1.00))
    a.add(bm_disc(0.15, 20), None, mat=T(DL_T / 2 - 0.0005, 0, 1.55) @ R(0, -90, 0), mat_index=1)
    a.add(bm_disc(0.15, 20), None, mat=T(DL_T / 2 + 0.0005, 0, 1.55) @ R(0, 90, 0), mat_index=1)
    EVA_GLASS.setdefault(a.name, [])
    PK = T(-0.0015, 0, 1.28) @ FACE['-X']
    a.add(bm_flat_polys([rect(-0.12, -0.035, 0.12, 0.035)], 0.0), 'HullCream', mat=PK)
    text(a, 'PLEASE KNOCK', 0.03, 'Ink', PK, 0, 0, 0.0005, max_w=0.22, res=2)
    a.socket('UsePoint_Cabin', mat=m_on((-0.02, 0.42, 1.00), (-1, 0, 0), (0, 0, 1)))
    a.socket('UsePoint_Cockpit', mat=m_on((DL_T + 0.02, 0.42, 1.00), (1, 0, 0), (0, 0, 1)))
    a.socket('Knock', mat=m_on((-0.002, 0, 1.40), (-1, 0, 0), (0, 0, 1)))
    a.col((DL_T, DL_W, DL_H), (DL_T / 2, 0, DL_H / 2))


def _sl_door_air_panel():
    a = Asset('SM_FlightDeck_DoorAirPanel', 'DOORS & AIR panel (ship layout L3, Should): the hold-as-airlock read from the front, on the copilot\'s half of the console slope (SOCKET_DoorAirPanel). The CYCLE panel family: a Panel Slate back plate 34 W x 26 H x 2 (corner r 3, chrome lip), a Hull Cream header strip DOORS & AIR (Ink, cap 2), an Ink face 30 x 17 with four rows, each a lens seat at the left and its legend (Hull Cream, cap 1.5): REAR DOOR, INNER DOOR, HOLD, LOOSE CARGO. Lenses: the built airlock set (SM_Airlock_Lens_Green / _Orange / _Red, _Off on MI_Palette, _On on MI_Palette_Lamp), all steady; a row\'s lenses share its seat (show one). Pivot: the back plate\'s centre, panel frame (+Z out of the panel, +X up the slope, +Y = the pilot\'s left). Sockets Lamp_Rear, Lamp_Inner, Lamp_Hold, Lamp_Loose (+Z out, +X up). No collision.', nocol=True)
    D = HB_F
    a.add(bm_extrude(rrect(0.34, 0.26, 0.03, 3), 0.0, 0.02, cham=0.004, back=False), 'PanelSlate', mat=D)
    a.add(bm_rim(rrect(0.34, 0.26, 0.03, 3), rrect(0.32, 0.24, 0.02, 3), 0.016, 0.0215), 'ChromeTrim', mat=D)
    a.add(bm_flat_polys([rect(-0.15, -0.115, 0.15, 0.055)], 0.0205), 'Ink', mat=D)
    a.add(bm_flat_polys([rect(-0.15, 0.065, 0.15, 0.105)], 0.0205), 'HullCream', mat=D)
    text(a, 'DOORS & AIR', 0.02, 'Ink', D, 0, 0.085, 0.021, max_w=0.28, res=2)
    for k, (sk_, lbl) in enumerate((('Lamp_Rear', 'REAR DOOR'), ('Lamp_Inner', 'INNER DOOR'), ('Lamp_Hold', 'HOLD'), ('Lamp_Loose', 'LOOSE CARGO'))):
        v_ = 0.034 - 0.042 * k
        a.add(bm_disc(0.026, 16), 'PanelSlate', mat=D @ T(-0.11, v_, 0.021))
        a.socket(sk_, mat=T(*(D @ Vector((-0.11, v_, 0.0215)))))
        text_left(a, lbl, 0.015, 'HullCream', D, -0.07, v_, 0.021, max_w=0.21, res=2)


# ================================================================ meshes
def ship_meshes():
    global SECTION
    SECTION = 'ShipLayout'
    _sl_hold_segment()
    _sl_aft_bulkhead()
    _sl_bulkhead_a()
    _sl_cabin_segment(False)
    _sl_cabin_segment(True)
    _sl_cabin_segment('solid')
    _sl_bulkhead_b()
    _sl_inner_door()
    _sl_hull()                     # first: the cone surface (the shell and console clamp to it) blends from its section
    _sl_cockpit_shell()
    _sl_glass()
    _sl_reticle()
    _sl_console()
    _sl_board()
    _sl_overlays()
    _sl_cone()
    _sl_wings()
    _sl_pods()
    _sl_mast()
    _sl_door_ring()
    _sl_cap_hatch()
    _sl_reel_mount()
    _sl_pilot_seat()
    _sl_copilot_seat()
    _sl_door_leaf()
    _sl_door_air_panel()
    fp = ASSETS['SM_ZoneOut_Plate_Intact_Flat']          # engine bay Scorched: the wall scorch decal (scale 0.8) on the plate
    fp.socket('Scorch', mat=m_on((-0.25, 0, 0.016), (0, 0, 1), (1, 0, 0)))
    fp.note += ' Ship layout: socket Scorch (EngineBay Scorched: SM_Decal_Scorch_Wall at scale 0.8; +X out of the plate, +Z up the aft face; the plume\'s bottom 25 under the plate centre).'
    fp.also = tuple(sorted(set(getattr(fp, 'also', ())) | {'ShipLayout'}))
    SL_RET[fp.name] = fp.section
    SECTION = 'Kit'


# ================================================================ post build: budgets and the static checks
SL_BUDGET = {'SM_Ship_HoldSegment': 7000, 'SM_Ship_AftBulkhead': 1500, 'SM_Ship_BulkheadA': 2000, 'SM_Ship_CabinSegment': 3800,
             'SM_Ship_CabinSegment_Twin': 4600, 'SM_Ship_CabinSegment_Solid': 3000, 'SM_Ship_BulkheadB': 1500, 'SM_Ship_CockpitShell': 6000,
             'SM_FlightDeck_WindshieldGlass': 300, 'SM_FlightDeck_DockReticle': 400, 'SM_FlightDeck_Console': 3500,
             'SM_HullBoard_RoofMount': 200, 'SM_Zone_Windshield_Cracked': 300, 'SM_Zone_Windshield_Shattered': 800,
             'SM_Zone_Windshield_Patched': 1300, 'SM_Zone_Windshield_Taped': 600, 'SM_ShipExt_Hull': 6000,
             'SM_ShipExt_NoseCone': 3000, 'SM_ShipExt_Wing': 1200, 'SM_ThrusterPod_Root': 300, 'SM_ThrusterPod_Tip': 1400,
             'SM_ShipExt_RearDoorRing': 1200, 'SM_ShipExt_PillboxCap': 600, 'SM_Cabin_CeilingHatch': 500,
             'SM_TetherReel_WallMount': 80, 'SM_FlightDeck_CopilotSeat': 2500, 'SM_CockpitDoor_Leaf': 700,
             'SM_FlightDeck_DoorAirPanel': 900, 'SM_FlightDeck_PilotSeat': 2500}


def ship_post_build():
    for nm, a in ASSETS.items():
        if a.section != 'ShipLayout' and nm not in SL_RET:
            continue
        b = SL_BUDGET.get(nm)
        flag = '' if b is None or a.tris <= b else '  OVER'
        print(f'LAYOUT TRIS {nm}: {a.tris}' + (f' / {b}{flag}' if b else ' (no budget line)'))
    inside = [('SM_Ship_HoldSegment', 3), ('SM_Ship_AftBulkhead', 1), ('SM_Ship_BulkheadA', 1), ('SM_Ship_CabinSegment', 1),
              ('SM_Ship_CabinSegment_Twin', 2), ('SM_Ship_CabinSegment_Solid', 1), ('SM_Ship_BulkheadB', 1), ('SM_Ship_CockpitShell', 1), ('SM_FlightDeck_Console', 1),
              ('SM_FlightDeck_PilotSeat', 1), ('SM_FlightDeck_CopilotSeat', 1), ('SM_HullBoard', 1), ('SM_HullBoard_RoofMount', 1),
              ('SM_FlightDeck_WindshieldGlass', 1), ('SM_CockpitDoor_Leaf', 1), ('SM_Airlock_InnerDoor_Frame', 1),
              ('SM_Airlock_InnerDoor_Leaf', 1)]
    outside = [('SM_ShipExt_Hull', 1), ('SM_ShipExt_NoseCone', 1), ('SM_ShipExt_Wing', 1), ('SM_ThrusterPod_Root', 2),
               ('SM_ThrusterPod_Tip', 2), ('SM_ShipExt_Fin', 1), ('SM_ShipExt_AntennaMast', 1), ('SM_Antenna_Dish', 1),
               ('SM_ShipExt_RearDoorRing', 1), ('SM_ShipExt_PillboxCap', 1), ('SM_ZoneOut_Plate_Intact', 3),
               ('SM_ZoneOut_Plate_Intact_Flat', 1)]
    tot_in = sum(ASSETS[n].tris * k for n, k in inside if n in ASSETS)
    tot_out = sum(ASSETS[n].tris * k for n, k in outside if n in ASSETS)
    print(f'LAYOUT TRIS interior shell set (3 hold, 3 cabin, 3 bulkheads, cockpit, console, seats, board, doors): {tot_in} / 52000 (controls not counted)')
    print(f'LAYOUT TRIS exterior set: {tot_out} / 17000 (rails separate)')
    sb, rt = board_fit(BD_C)
    print(f'LAYOUT BOARD face centre HF ({BD_C.x * 100:.0f}, 0, {BD_C.z * 100:.0f}) (brief about 2158 / 173): bottom {sb * 100:.1f} cm over the '
          f'eye-to-glass-top sightline (>= 10), top {rt * 100:.1f} cm under the roof (>= 1)')
    for d_, a_, b_ in SHIPL['board_pairs']:
        print(f'LAYOUT BOARD closest lamps {a_}-{b_}: {d_ * 100:.1f} cm (>= 7.8)')
    # console against the cockpit skin
    cn = ASSETS['SM_FlightDeck_Console'].obj.data
    worst, wp = 9.0, None
    planes = ws_planes(0.02)
    for v in cn.vertices:
        p = Vector(v.co) + Vector((22.10, 0, 0))
        d = min((P - p).dot(n_) for P, n_ in planes)
        if p.z > 0.05:
            d = min(d, ck_wall_y(p.x * 100, p.z) - abs(p.y))
        if d < worst:
            worst, wp = d, p
    print(f'LAYOUT CONSOLE clearance to the cockpit skin: {worst * 100:.1f} cm (>= 5) at deck ({(wp.x - 22.10) * 100:.0f}, {wp.y * 100:.0f}, {wp.z * 100:.0f})')
    # LAYOUT NOSECOL: no nose cone collision hull may hold a point of the cockpit's inside (samples from each shell row's
    # centre out to 97 % of the way to the panelling, every row of the shell)
    planes = []
    ctrl = [tuple(cone_pt(X, -90 + 360 * k / CONE_NSEG)) for X in CONE_XS if 1850 <= X <= 2191 for k in range(0, CONE_NSEG, 2)]
    for pts in ASSETS['SM_ShipExt_NoseCone'].hulls + [ctrl]:
        hb = bmesh.new()
        for q in pts:
            hb.verts.new(q)
        bmesh.ops.convex_hull(hb, input=hb.verts)
        hb.normal_update()                            # convex_hull leaves the face normals unset
        cen = sum((v.co for v in hb.verts), Vector()) / len(hb.verts)
        pl = []
        for f in hb.faces:
            nn = f.normal.copy()
            if nn.length < 0.5:
                continue
            if nn.dot(f.calc_center_median() - cen) < 0:
                nn = -nn
            pl.append((f.calc_center_median(), nn))
        planes.append(pl)
        hb.free()
    ctrl_pl = planes.pop()                          # control: the first build's solid shoulder hull must catch samples
    chits = 0
    hits, ns, worst = 0, 0, None
    for X, row in zip(CK_XS, ck_rows()):
        c = Vector((X / 100.0, 0, CK_ZC))
        for q in row + [Vector((X / 100.0, 0, 0.0))]:
            for t in (0.0, 0.25, 0.5, 0.75, 0.9, 0.97):
                v = c.lerp(q, t)
                ns += 1
                chits += all((v - P).dot(nn) < -0.001 for P, nn in ctrl_pl)
                if any(all((v - P).dot(nn) < -0.001 for P, nn in pl) for pl in planes):
                    hits += 1
                    worst = worst or v
    nb, nsl = SHIPL['cone_slabs']
    print(f'LAYOUT NOSECOL {len(planes)} nose cone hulls ({nsl} skin slabs in {nb} bands + the tip): {hits} of {ns} cockpit-inside samples '
          f'inside a hull (must be 0; control: the first build\'s solid shoulder hull holds {chits})' + (f'; first at HF ({worst.x * 100:.0f}, {-worst.y * 100:.0f}, {worst.z * 100:.0f})' if worst else ''))
    gp = ws_planes(0.0)
    for nm, off in (('SM_Ship_CockpitShell', CK_X0), ('SM_FlightDeck_Console', 22.10)):
        w_, wp_, n_, offs = 9.0, None, 0, set()
        for v in ASSETS[nm].obj.data.vertices:
            p = Vector(v.co) + Vector((off, 0, 0))
            if p.x < 18.50:
                continue
            if min((P - p).dot(nn) for P, nn in gp) < 0:      # the pane reveals and frames reach the cone by design
                continue
            d = cone_clearance(p)
            n_ += d < 0.05
            if d < 0.05:
                offs.add((round(p.x * 100, -1), round(p.z * 100)))
            if d < w_:
                w_, wp_ = d, p
        print(f'LAYOUT SKIN {nm}: {n_} vertices within 5 cm of the nose cone skin or outside it (must be 0); closest '
              f'{w_ * 100:.1f} cm at HF ({wp_.x * 100:.0f}, {-wp_.y * 100:.0f}, {wp_.z * 100:.0f})' + (f'; at (X, Z) {sorted(offs)[:12]}' if offs else ''))
    # side pane coverage from PilotEye
    m, H, w, zd = SF_S[-1]
    az, el = [], []
    for x, y in SP_OUT:
        d = m @ Vector((x, y, 0)) - EYE_S
        az.append(math.degrees(math.atan2(d.y, d.x)))
        el.append(math.degrees(math.atan2(d.z, math.hypot(d.x, d.y))))
    print(f'LAYOUT SIDEPANE port pane from PilotEye: {min(az):.0f} to {max(az):.0f} deg left, {min(el):.0f} to {max(el):.0f} deg elevation '
          f'(brief about 40-75 left, -10 to +15); its outward normal HF ({-zd.x:.2f}, {zd.y:.2f}, {-zd.z:.2f})')
    # reticle roundness from PilotEye
    E = EYE_S
    c = PF_S @ Vector((RT_C[0], RT_C[1], 0))
    f = (c - E).normalized()
    l_ = Vector((0, 0, 1)).cross(f).normalized()
    u_ = f.cross(l_)
    hs, vs = [], []
    for k in range(64):
        g = 2 * math.pi * k / 64
        d = (PF_S @ Vector((RT_C[0] + 0.20 * math.cos(g), RT_C[1] + 0.31 * math.sin(g), 0)) - E).normalized()
        hs.append(math.atan2(d.dot(l_), d.dot(f)))
        vs.append(math.atan2(d.dot(u_), d.dot(f)))
    rh, rv = max(hs) - min(hs), max(vs) - min(vs)
    lowp = (PF_S @ Vector((RT_C[0], RT_C[1] - 0.31, 0)) - E).normalized()
    print(f'LAYOUT RETICLE from PilotEye: {math.degrees(rh):.1f} x {math.degrees(rv):.1f} deg, round within {abs(rh / rv - 1) * 100:.1f} % (<= 5); '
          f'centre {math.degrees(math.asin(f.z)):.1f} deg, lowest point {math.degrees(math.asin(lowp.z)):.1f} deg (the glare shield hides below -10.7)')


# ================================================================ previews (own collection, render-hidden outside ship_renders)
SLX = 9000.0
HATCH_Z = 3.42                                 # under the crown's two top facets at the hatch's rim (r 50)
SLM = T(SLX, 0, 0)
SLC = None
SLV = {}                                       # render toggles
SL_EYES = {}


def place_reel_at(B, side, line=0.0, lock=False, num=None):
    nm = 'SM_TetherReel_Body' if side == 'Fore' else 'SM_TetherReel_Body_Aft'
    inst(nm, B)
    inst('SM_TetherReel_Drum', B @ R(360 * line * 2500 / 107, 0, 0))
    inst('SM_TetherReel_Crank', B @ esk(nm, 'Crank') @ R(-60 * line * 23, 0, 0))
    inst('SM_TetherReel_Lever', B @ esk(nm, 'Lever') @ R(0, 40 if lock else -40, 0))
    inst('SM_TetherReel_Needle', B @ esk(nm, 'Needle') @ R(0, 0, dial_angle(1.0 - line)))
    inst('SM_TetherReel_Number_' + (str(num) if num else ('2' if side == 'Fore' else '1')), B @ esk(nm, 'Number'))


def sl_deck(CN):
    """The two-seat deck from the console's new sockets (the way editor-operator places it)."""
    S = lambda n: CN @ sk('SM_FlightDeck_Console', n)
    inst('SM_FlightDeck_Console', CN)
    inst('SM_FlightDeck_PilotSeat', S('PilotSeat'))
    inst('SM_FlightDeck_CopilotSeat', S('CopilotSeat'))
    fd_yoke(S('YokePivot'), 0.0, 0.0)
    fd_ball(S('CourseBall'))
    fd_dial(S('Dial_Speed'), 'SM_FlightDeck_DialFace_Speed', 0.45)
    fd_dial(S('Dial_Fuel'), 'SM_FlightDeck_DialFace_Fuel', 0.7)
    fd_dial(S('Slot_HullDial'), 'SM_FlightDeck_DialFace_Hull', 0.62)
    inst('SM_FlightDeck_BlankPlate', S('Slot_CopilotDial'))
    o = inst('SM_FlightDeck_RadarScope', S('Slot_Radar'))
    if len(o.material_slots) > 1:
        o.material_slots[1].link = 'OBJECT'
        o.material_slots[1].material = MAT_SCOPE_INTACT
    inst('SM_FlightDeck_RadarKnobPlate', S('RadarKnob'))
    inst('SM_FlightDeck_RadarKnob', S('RadarKnob') @ KNS['Knob'] @ R(0, 0, 35))
    fd_auto(S('Auto'), False)
    fd_throttle(S('Throttle'), 0.0)
    m = S('LaunchKey')
    inst('SM_Ctrl_LaunchKey_Base', m); inst('SM_Ctrl_LaunchKey', m @ T(0, 0, 0.03) @ R(0, 0, -45))
    m = S('GyroToggle')
    inst('SM_Ctrl_Toggle_Base', m); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.025) @ R(0, 25, 0))
    m = S('SeatBeltPlate')
    inst('SM_Ctrl_SeatBeltPlate', m)
    inst('SM_Ctrl_Toggle_Base', m @ T(0, 0, 0.006)); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.006 + 0.025) @ R(0, -25, 0))
    inst('SM_Ctrl_IndicatorLens_Off', m @ T(*LENS_AT))
    inst('SM_FlightDeck_ThreatBar', S('ThreatBar'))
    inst('SM_FlightDeck_CrewBar', S('CrewBar'))
    P = S('DoorAirPanel')
    inst('SM_FlightDeck_DoorAirPanel', P)
    for sk_, nm, on in (('Lamp_Rear', 'Red', True), ('Lamp_Inner', 'Green', True), ('Lamp_Hold', 'Orange', False), ('Lamp_Loose', 'Orange', True)):
        ev_lens('SM_Airlock_Lens_' + nm, P @ sk('SM_FlightDeck_DoorAirPanel', sk_), on)
    E = S('PilotSeat') @ sk('SM_FlightDeck_PilotSeat', 'PilotEye')
    C = S('CopilotSeat') @ sk('SM_FlightDeck_CopilotSeat', 'CopilotEye')
    return E, C


BOARD_STATES = {'Nose': 'Hole', 'CabinPort': 'Dent', 'CabinStarboard': 'Ok', 'Hold': 'Patch', 'EngineBay': 'Ok',
                'ThrusterPort': 'Fire', 'ThrusterStarboard': 'Ok', 'Antenna': 'Dent'}


def place_interior(B):
    for x in (0.0, 4.0, 8.0):
        inst('SM_Ship_HoldSegment', B @ T(x, 0, 0))
    inst('SM_Ship_AftBulkhead', B @ T(0.15, 0, 0) @ R(0, 0, 180))
    inst('SM_Hold_DoorLeaf', B @ T(0.075, 0, 0))
    BA = B @ T(12.0, 0, 0)
    inst('SM_Ship_BulkheadA', BA)
    AF = BA @ sk('SM_Ship_BulkheadA', 'InnerDoor')
    place_door(AF, 0.0, 0, True)
    for k, side in ((1, 'Fore'), (2, 'Fore')):          # cabin refit (plan 19.4): both reels in the same pose, dial to the cabin
        WM = BA @ sk('SM_Ship_BulkheadA', f'Reel_{k}')
        inst('SM_TetherReel_WallMount', WM)
        place_reel_at(WM @ sk('SM_TetherReel_WallMount', 'Reel'), side, num=k)
        SHIPL[f'reel_{k}'] = WM @ sk('SM_TetherReel_WallMount', 'Reel')
    CP = BA @ sk('SM_Ship_BulkheadA', 'CyclePanel')
    place_panel(CP, 'Lamp_Sealed')
    ev_lens('SM_Airlock_Lens_Orange', CP @ esk('SM_Airlock_CyclePanel', 'Lamp_Loose'), True)
    inst('SM_Ship_CabinSegment', B @ T(12.0, 0, 0))
    inst('SM_Ship_CabinSegment_Twin', B @ T(14.0, 0, 0))
    inst('SM_Ship_CabinSegment_Twin', B @ T(16.0, 0, 0))
    inst('SM_Ship_CabinSegment_Solid', B @ T(18.0, 0, 0))          # cabin refit: the service bay
    BB = B @ T(18.0 + NOSE_DX, 0, 0)
    SHIPL['bulkhead_b'] = BB
    inst('SM_Ship_BulkheadB', BB)
    SLV['door_open'] = inst('SM_CockpitDoor_Leaf', BB @ sk('SM_Ship_BulkheadB', 'DoorLeaf') @ T(0, -1.05, 0))
    inst('SM_Cabin_CeilingHatch', B @ T(15.0, 0, HATCH_Z) @ R(180, 0, 0))
    CK = B @ T(CK_X0 + NOSE_DX, 0, 0)
    inst('SM_Ship_CockpitShell', CK)
    E, C = sl_deck(CK @ sk('SM_Ship_CockpitShell', 'Console'))
    RM = CK @ sk('SM_Ship_CockpitShell', 'BoardMount')
    inst('SM_HullBoard_RoofMount', RM)
    HBm = RM @ sk('SM_HullBoard_RoofMount', 'HullBoard')
    inst('SM_HullBoard', HBm)
    for zid, st in BOARD_STATES.items():
        (inst if st == 'Ok' else inst_lamp)('SM_HullBoard_Lens_' + st, HBm @ sk('SM_HullBoard', 'Zone_' + zid))
    G = CK @ sk('SM_Ship_CockpitShell', 'Glass')
    inst('SM_FlightDeck_WindshieldGlass', G)
    SLV['reticle'] = [inst('SM_FlightDeck_DockReticle', G)]
    for nm in ('Cracked', 'Shattered', 'Patched', 'Taped'):
        SLV[nm] = [inst('SM_Zone_Windshield_' + nm, G)]
    SLV['Taped'].append(inst('SM_Zone_TapeFlap', G @ sk('SM_Zone_Windshield_Taped', 'Flap')))
    SLV['Junk'] = [inst(n_, G) for n_ in ('SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil')]
    for k_ in ('reticle', 'Cracked', 'Shattered', 'Patched', 'Taped', 'Junk'):
        for o in SLV[k_]:
            o.hide_render = True
    # wall zones, 10 cm higher (call 1): Hold port 1100 Holed, CabinPort 1500 Dented, CabinStarboard 1700 Patched
    for x_, side, st in ((11.0, 1, 'Holed'), (15.0, 1, 'Dented'), (17.0, -1, 'Patched')):
        W = B @ T(x_, side * SH_IR, 0.0) @ (R(0, 0, 180) if side > 0 else Matrix.Identity(4))
        inst('SM_Zone_WallPanel_' + st, W @ T(0, 0, 0.10))
        if x_ > 12:
            inst('SM_Zone_DadoVent', W)
    return E, C, G, HBm


def place_exterior(B):
    for nm in ('SM_ShipExt_Hull', 'SM_ShipExt_Wing', 'SM_ShipExt_RearDoorRing'):
        inst(nm, B)
    inst('SM_ShipExt_NoseCone', B @ T(NOSE_DX, 0, 0))             # cabin refit: the cone actor 200 forward
    if 'SM_ShipExt_Roundel' in ASSETS:
        for sk_ in ('Roundel_Port', 'Roundel_Stbd'):
            inst('SM_ShipExt_Roundel', B @ sk('SM_ShipExt_Hull', sk_))
    inst('SM_ShipExt_Fin', B @ T(0, 0, 0.10))
    MS = B @ T(4.50, 0, SH_WALL + SH_OR)
    inst('SM_ShipExt_AntennaMast', MS)
    inst('SM_Antenna_Dish', MS @ sk('SM_ShipExt_AntennaMast', 'DishSeat'))
    inst('SM_ShipExt_PillboxCap', B @ T(15.0, 0, SH_WALL + SH_OR))
    for sd, L_ in ((1, 'P'), (-1, 'S')):
        P = B @ T(POD_PIV[0], sd * POD_Y, POD_PIV[1]) @ Matrix.Diagonal((1, sd, 1, 1))
        inst('SM_ThrusterPod_Root', P)
        K = P @ sk('SM_ThrusterPod_Root', 'Kink')
        inst('SM_ThrusterPod_Tip', K)
        inst(f'SM_ThrusterPod_Letter_{L_}', K @ sk('SM_ThrusterPod_Tip', 'Letter') @ Matrix.Diagonal((1, sd, 1, 1)))
    for zid in ('Hold', 'CabinPort', 'CabinStarboard'):
        inst('SM_ZoneOut_Plate_Intact', B @ sk('SM_ShipExt_Hull', f'Zone_{zid}_Out'))
    inst('SM_ZoneOut_Plate_Intact_Flat', B @ m_on((HULL_X0, -1.58, 1.20), (0, 0, 1), (-1, 0, 0)))
    ev_lens('SM_Airlock_HomeLamp', B @ sk('SM_ShipExt_RearDoorRing', 'HomeLamp'), True)


# ---- the rail network (EVA kit pieces, drawn by build_eva's rail_run with SHIP at the preview)
def arcS(x, a, r=SH_OR):
    c, s_ = math.cos(math.radians(a)), math.sin(math.radians(a))
    return (Vector((x, r * c, SH_WALL + r * s_)), Vector((0, c, s_)))


def ax_pts(pts):
    Q = []
    for e in pts:
        p, n_ = Vector(e[0]), Vector(e[1]).normalized()
        q = p if len(e) > 2 and e[2] else p + n_ * RAIL_Z
        if Q and (q - Q[-1]).length < 1e-4:
            continue
        Q.append(q)
    return Q


SL_AX = {}
DRINGS = {'port D-ring': Vector((0.30, 0.88, 1.10)), 'starboard D-ring': Vector((0.30, -0.88, 1.10))}


SL_PTS = {}                                    # run name -> [(surface point, up normal, axis flag)] (Blender metres, HF origin)


def sl_run(name, pts, **kw):
    SL_AX[name] = ax_pts(pts)
    SL_PTS[name] = [(Vector(e[0]), Vector(e[1]).normalized(), bool(len(e) > 2 and e[2])) for e in pts]
    return rail_run('SL ' + name, pts, **kw)


def sl_write_rails():
    """ShipLayout_Rails.csv in the output folder: every rail run's spline points in HF cm (Unreal axes: +Y starboard) with
    the hull normal as the point's up vector, for the AGrabRail splines. 'axis' = 1: the point is already on the tube axis
    (a corner wrap), else it is on the hull and the axis sits RAIL_Z out along the normal."""
    path = os.path.join(OUT, 'ShipLayout_Rails.csv')
    with open(path, 'w', newline='') as f:
        f.write('run,index,hf_x,hf_y,hf_z,up_x,up_y,up_z,axis\n')
        for nm, P in SL_PTS.items():
            for i, (p, n_, ax) in enumerate(P):
                f.write(f'{nm},{i},{p.x * 100:.1f},{-p.y * 100:.1f},{p.z * 100:.1f},{n_.x:.4f},{-n_.y:.4f},{n_.z:.4f},{int(ax)}\n')
    print(f'LAYOUT RAIL points written: {path} ({sum(len(P) for P in SL_PTS.values())} points, {len(SL_PTS)} runs)')


def cone_surf(X, y):
    if X <= 18.50 + NOSE_DX:
        a = math.degrees(math.acos(max(-1.0, min(1.0, y / SH_OR))))
        return arcS(X, a)
    Xc = X - NOSE_DX                               # the cone is built in the old frame and placed NOSE_DX forward
    ph = cone_at_y(Xc * 100, y)
    return (cone_pt(Xc * 100, ph) + Vector((NOSE_DX, 0, 0)), cone_norm(Xc * 100, ph))


SL_REACH = 29.0                                   # the rail path rule, m (plan 19.7: TetherLengthCm 3200; was 27)
SL_TX, SL_XS = 21.80 + NOSE_DX, 18.40 + NOSE_DX   # windshield top rail X; where the spurs leave the flanks (the cone ring)


def surf_proj(q):
    """(point, normal) on the hull or cone straight out from the section centre through q (Blender metres, HF origin):
    a chord projected this way is close to the shortest line over the skin."""
    X = (q.x - NOSE_DX) * 100.0
    if q.x <= 18.50 + NOSE_DX:
        return arcS(q.x, math.degrees(math.atan2(q.z - SH_WALL, q.y)))
    zc = cone_free(X, 0.0)[1].z
    tgt = math.degrees(math.atan2(q.z - zc, q.y))
    ph = tgt
    for _ in range(8):
        v = cone_pt(X, ph)
        ph += tgt - math.degrees(math.atan2(v.z - zc, v.y))
    return (cone_pt(X, ph) + Vector((NOSE_DX, 0, 0)), cone_norm(X, ph))


def sl_rails():
    NX = Vector((-1, 0, 0))
    XA = HULL_X0
    TOPZ = 2.565
    a_top = math.degrees(math.asin((TOPZ - SH_WALL) / 2.13))
    loop = []
    for sd in (1, -1):
        # the edge drops run forward along the lower flank to X 120 (placement fix: the pods moved 78 forward)
        side = [(Vector((1.20, sd * 2.20, 0.20)), Vector((0, sd, 0))), (Vector((0.60, sd * 2.20, 0.20)), Vector((0, sd, 0))),
                (Vector((0.0, sd * 2.20, 0.20)), Vector((0, sd, 0)))]
        side += wrap_edge(Vector((XA, sd * 2.20, 0.22)), Vector((0, sd, 0)), NX)
        side += [(Vector((XA, sd * 2.13, 0.30)), NX), (Vector((XA, sd * 2.13, SH_WALL)), NX)]
        side += [(Vector((XA, sd * 2.13 * math.cos(math.radians(g)), SH_WALL + 2.13 * math.sin(math.radians(g)))), NX)
                 for g in [a_top * k / 4 for k in range(1, 5)]]
        loop.append(side)
    sl_run('door arch and edge drops', loop[0] + list(reversed(loop[1])), hoop_end=True, hoop_start=True,
           start_dir=Vector((1, 0, 0)))
    # the arch legs lean out along the line from the door's centre to the arch's top corners (placement fix: the nose
    # path; vertical legs at Y 118 made the walk up the leg and along the arch 63 cm longer)
    LY0, LY1 = 1.24, 1.75
    for sd in (1, -1):
        top_, bot_ = Vector((XA, sd * LY1, TOPZ)), Vector((XA, sd * LY0, 1.15 + (TOPZ - 1.15) * LY0 / LY1))
        sl_run(f'arch leg {"port" if sd > 0 else "starboard"}', [(top_, NX), (bot_, NX)], hoop_end=True)
        tjunction(top_, NX, Vector((0, 1, 0)), bot_ - top_)
    XC = 18.40 + NOSE_DX                         # cabin refit: the flank lines run 2 m further to the moved cone ring
    for a_, nm in ((30, 'flank port'), (150, 'flank starboard')):
        e_, n0 = arcS(XA, a_)
        sl_run(nm, [(Vector((XA, e_.y * 2.13 / SH_OR, e_.z - (SH_OR - 2.13) * n0.z)), NX)]
               + wrap_edge(e_, NX, n0) + [arcS(x, a_) for x in (0.10, 2.0, 4.20, 6.0, 8.0, 10.0, 12.0, 14.0, 16.0, 18.0, XC)])
        tjunction(Vector((XA, e_.y * 2.13 / SH_OR, e_.z - (SH_OR - 2.13) * n0.z)), NX, Vector((0, -n0.z, n0.y)), Vector((0, n0.y, n0.z)))
    XO = 4.20
    sl_run('cross-over', [arcS(XO, a_) for a_ in range(30, 151, 10)])
    for a_ in (30, 150):
        p_, n_ = arcS(XO, a_)
        tjunction(p_, n_, Vector((1, 0, 0)), arcS(XO, 90)[0] - p_)
    p_, n_ = arcS(XO, 100)
    tjunction(p_, n_, arcS(XO, 90)[0] - arcS(XO, 110)[0], Vector((1, 0, 0)))
    sl_run('spine', [arcS(x, 100) for x in (XO, 6.0, 8.0, 10.0, 12.0, 13.90)], hoop_end=True)
    sl_run('cone ring', [arcS(XC, a_) for a_ in range(30, 151, 10)])
    for a_ in (30, 150):
        p_, n_ = arcS(XC, a_)
        tjunction(p_, n_, arcS(XC, 90)[0] - p_, Vector((-1, 0, 0)))
    # the spurs meet the windshield top rail over the middle of each front pane (Y +-50, placement fix: the nose path),
    # not at its ends; the top rail still runs Y +-110 with hoops at the ends
    TX, TY, SY, XS = SL_TX, 1.10, 0.50, SL_XS
    y0 = arcS(XC, 30)[0].y
    for sd, nm in ((1, 'spur port'), (-1, 'spur starboard')):    # from the flank at XS, the chord over the shoulder, on the skin
        A_, B_ = arcS(XS, 30 if sd > 0 else 150)[0], cone_surf(TX, sd * SY)[0]
        sl_run(nm, [arcS(XS, 30 if sd > 0 else 150)] + [surf_proj(A_.lerp(B_, k / 18)) for k in range(1, 18)] + [cone_surf(TX, sd * SY)])
        p_, n_ = arcS(XS, 30 if sd > 0 else 150)
        tjunction(p_, n_, Vector((1, 0, 0)), SL_PTS[nm][1][0] - p_)
    sl_run('windshield top', [cone_surf(TX, TY - 2 * TY * k / 22) for k in range(23)], hoop_end=True, hoop_start=True)
    for sd in (1, -1):
        p_, n_ = cone_surf(TX, sd * SY)
        tjunction(p_, n_, Vector((0, 1, 0)), SL_PTS['spur port' if sd > 0 else 'spur starboard'][-2][0] - p_)


def seg_dist(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.dot(ab), 1e-12)))
    return (a + ab * t - p).length


def sl_rail_checks():
    """LAYOUT RAIL (Dijkstra over the rail axes from each D-ring, via the arch legs) and LAYOUT REACH (80 cm: ShipLayout Review 1; was 60)."""
    import heapq
    nodes, adj = [], {}

    def link(i, j, d):
        adj.setdefault(i, []).append((j, d)); adj.setdefault(j, []).append((i, d))
    first = {}
    for nm, Q in SL_AX.items():
        first[nm] = len(nodes)
        nodes += [(nm, q) for q in Q]
        for i in range(len(Q) - 1):
            link(first[nm] + i, first[nm] + i + 1, (Q[i + 1] - Q[i]).length)
    for i, (nm, q) in enumerate(nodes):          # junctions: a run's point within 30 cm of another run's axis
        for nm2, Q in SL_AX.items():
            if nm2 == nm:
                continue
            for k in range(len(Q) - 1):
                if seg_dist(q, Q[k], Q[k + 1]) < 0.30:
                    link(i, first[nm2] + k, (q - Q[k]).length)
                    link(i, first[nm2] + k + 1, (q - Q[k + 1]).length)

    def dijkstra(src):
        dist, h = {}, []
        for i, (nm, q) in enumerate(nodes):
            if nm.startswith('arch leg'):
                heapq.heappush(h, ((q - src).length, i))
        while h:
            d, i = heapq.heappop(h)
            if i in dist:
                continue
            dist[i] = d
            for j, w in adj.get(i, []):
                if j not in dist:
                    heapq.heappush(h, (d + w, j))
        return dist
    cs = {k_: T(NOSE_DX, 0, 0) @ m_ for k_, m_ in ASSETS['SM_ShipExt_NoseCone'].sockets}     # the cone placed NOSE_DX forward
    jobs = {'EngineBay plate': hf(-10, 158, 120), 'Pod port JobPoint': Vector((0.40 + POD_DX, POD_Y - POD_R - 0.005, POD_Z)),
            'Pod starboard JobPoint': Vector((0.40 + POD_DX, -(POD_Y - POD_R - 0.005), POD_Z)),
            'Pod port Dent': Vector((0.40 + POD_DX, POD_Y, POD_Z + POD_R)),
            'Hold plate': Vector((11.0, 2.142, 2.0)), 'CabinPort plate': Vector((15.0, 2.142, 2.0)),
            'CabinStarboard plate': Vector((17.0, -2.142, 2.0)), 'Mast base': Vector((4.50, 0, SH_WALL + SH_OR + 0.04)),
            'Mast DishSeat': Vector((4.50, 0, SH_WALL + SH_OR + 1.06)), 'Nose Dent': cs['Dent'].translation,
            'Nose JobPoint / PlateSeat_Out (copilot pane hole)': cs['JobPoint'].translation,
            'Pilot pane middle (junk tray)': PF_S @ Vector((-0.50, 0.50, -0.002)) + Vector((NOSE_DX, 0, 0)),
            'Copilot pane middle': PF_S @ Vector((0.50, 0.50, -0.002)) + Vector((NOSE_DX, 0, 0))}
    hole_ = cs['JobPoint'].translation                # LAYOUT NOSEJOB: a 60 x 60 plate on the seat must clear the rails
    cl = min(seg_dist(hole_ + WS_U * a_ * 0.30 + WS_V * b_ * 0.30 - WS_N * 0.02, Q[k], Q[k + 1])     # hole_: already moved
             for a_ in (-1, 0, 1) for b_ in (-1, 0, 1) for Q in SL_AX.values() for k in range(len(Q) - 1))
    print(f'LAYOUT NOSEJOB seat on the copilot pane HF ({hole_.x * 100:.0f}, {-hole_.y * 100:.0f}, {hole_.z * 100:.0f}): a 60 x 60 plate on it clears every rail by {cl * 100:.0f} cm (>= 8)')
    dists = {k: dijkstra(v) for k, v in DRINGS.items()}
    for jn, p in jobs.items():
        best = min((seg_dist(p, Q[k], Q[k + 1]), nm) for nm, Q in SL_AX.items() for k in range(len(Q) - 1))
        ni = min(range(len(nodes)), key=lambda i: (nodes[i][1] - p).length)
        pl = sorted((dd.get(ni, 999.0), dn) for dn, dd in dists.items())
        print(f'LAYOUT REACH {jn}: {best[0] * 100:.0f} cm from the rail ({best[1]}) {"ok" if best[0] <= 0.80 else "FAR"}; '
              f'LAYOUT RAIL path {pl[0][0]:.1f} m from the {pl[0][1]} ({pl[1][0]:.1f} m from the other) {"ok" if pl[0][0] <= SL_REACH else "OVER"}')
    # LAYOUT PATH: Tools/Tests/eva/eva_reach.py's metric (the level check): D-ring -> the rear door's DoorPlane centre ->
    # any rail sample within 2 m -> along the rails (samples every 10 cm, hops under 35 cm between runs) to the rail
    # sample nearest the job, + the straight reach from there. Rule SL_REACH (29 m since the cabin refit, plan 19.7: the
    # 32 m line; it was 27 m on the 30 m line).
    dp = Vector((HULL_X0, 0, 1.15))                # SM_ShipExt_RearDoorRing DoorPlane
    smp, sadj, runs_ = [], {}, []
    for nm, Q in SL_AX.items():
        ids = []
        for k in range(len(Q) - 1):
            n_ = max(1, int((Q[k + 1] - Q[k]).length / 0.10 + 0.999))
            for j in range(n_ + (1 if k == len(Q) - 2 else 0)):
                smp.append(Q[k].lerp(Q[k + 1], j / n_))
                ids.append(len(smp) - 1)
        for a_, b_ in zip(ids, ids[1:]):
            w = (smp[a_] - smp[b_]).length
            sadj.setdefault(a_, []).append((b_, w)); sadj.setdefault(b_, []).append((a_, w))
        runs_.append(ids)
    for i_, ia in enumerate(runs_):
        for ib in runs_[i_ + 1:]:
            for a_ in ia:
                for b_ in ib:
                    w = (smp[a_] - smp[b_]).length
                    if w < 0.35:
                        sadj.setdefault(a_, []).append((b_, w)); sadj.setdefault(b_, []).append((a_, w))
    base = min((dp - v).length for v in DRINGS.values())
    sd_, h = {}, [(base + (dp - q).length, i) for i, q in enumerate(smp) if (dp - q).length < 2.0]
    heapq.heapify(h)
    while h:
        d, i = heapq.heappop(h)
        if i in sd_:
            continue
        sd_[i] = d
        for j, w in sadj.get(i, []):
            if j not in sd_:
                heapq.heappush(h, (d + w, j))
    worst = (0, '')
    for jn, p in jobs.items():
        i = min(sd_, key=lambda i: (smp[i] - p).length)
        r_ = (smp[i] - p).length
        worst = max(worst, (sd_[i] + r_, jn))
        print(f'LAYOUT PATH {jn}: {sd_[i] + r_:.2f} m (last reach {r_ * 100:.0f} cm) {"ok" if sd_[i] + r_ <= SL_REACH else f"OVER {SL_REACH:.0f}"}')
    print(f'LAYOUT PATH worst {worst[0]:.2f} m ({worst[1]}); D-ring -> DoorPlane {base * 100:.0f} cm')
    tot = 0.0
    for nm, Q in SL_AX.items():
        L = sum((Q[k + 1] - Q[k]).length for k in range(len(Q) - 1))
        tot += L
        print(f'LAYOUT RAIL run {nm}: {L:.2f} m')
    print(f'LAYOUT RAIL total {tot:.1f} m (brief about 78)')


def through_front(E, p):
    """True when the segment eye -> p crosses the glass plane inside a front pane's outline."""
    inv = PF_S.inverted()
    a, b = inv @ E, inv @ p
    if (a.z > 0) == (b.z > 0):
        return False
    q = a.lerp(b, a.z / (a.z - b.z))
    for outl in WS_PANES.values():
        o = ccw(outl)
        n = len(o)
        if all((o[(i + 1) % n][0] - o[i][0]) * (q.y - o[i][1]) - (o[(i + 1) % n][1] - o[i][1]) * (q.x - o[i][0]) >= 0 for i in range(n)):
            return True
    return False


def sl_eye_checks():
    for en, E in (('PILOTEYE', hf(2120, -58, 122)), ('COPILOTEYE', hf(2120, 58, 122))):
        bad_cone, worst, bad_x = 0, -90.0, []
        for row in SHIPL['cone_rows']:
            for p in row:
                if p.x > 22.80 and abs(p.y - E.y) <= 0.30:
                    el = math.degrees(math.atan2(p.z - E.z, (p - E).xy.length))
                    worst = max(worst, el)
                    if el > -10.0:
                        bad_cone += 1
                        bad_x.append(round(p.x * 100))
        rails = sum(through_front(E, Q[k].lerp(Q[k + 1], t) - Vector((NOSE_DX, 0, 0))) for Q in SL_AX.values() for k in range(len(Q) - 1)
                    for t in (0.0, 0.25, 0.5, 0.75))           # the rails back into the cockpit's own (old) frame
        B = SHIPL['board']
        brd = sum(through_front(E, B @ Vector((x, y, 0.08))) for x in (-0.175, 0.0, 0.175) for y in (-0.6, 0.0, 0.6))
        print(f'LAYOUT {en}: {bad_cone} cone samples forward of the outer sill frame in the middle zone above -10 deg (highest {worst:.1f} deg); '
              f'{rails} rail samples and {brd} board samples seen through the front panes (all must be 0)'
              + (f'; the cone samples are at HF X {sorted(set(bad_x))} (forward of the outer sill frame, X 2280+)' if bad_x else ''))


def sl_hood_check():
    """LAYOUT HOOD: rays from each eye to the top half of every hood dial's bezel; none may hit the console."""
    from mathutils.bvhtree import BVHTree
    CN = SL_EYES['console']
    me = ASSETS['SM_FlightDeck_Console'].obj.data
    tree = BVHTree.FromPolygons([CN @ v.co for v in me.vertices], [tuple(p_.vertices) for p_ in me.polygons])
    for en in ('pilot', 'copilot'):
        e = SL_EYES[en].translation
        bad, tot = [], 0
        for sk_, (y_, r_) in CN_HOOD.items():
            S = CN @ sk('SM_FlightDeck_Console', sk_)
            for a_ in (-60, -30, 0, 30, 60):
                P = S @ Vector(((r_ - 0.005) * math.cos(math.radians(a_)), (r_ - 0.005) * math.sin(math.radians(a_)), FD_RECESS + 0.005))
                d = P - e
                tot += 1
                if tree.ray_cast(e, d.normalized(), d.length - 0.004)[0] is not None:
                    bad.append(sk_)
        print(f'LAYOUT HOOD {en} eye: {len(bad)} of {tot} bezel-top rays hit the console (must be 0)'
              + (f': {sorted(set(bad))}' if bad else ''))


SEE_NUDGE = ((0.02, 0), (-0.02, 0), (0, 0.02), (0, -0.02))   # deg: a leak must survive one of these to count
SEE_EYES = {'pilot': None, 'copilot': None, 'standing': (1990, 0, 165), 'standing_pilot': (2040, -50, 160),
            'standing_copilot': (2040, 50, 160)}


def sl_seethrough_check(verbose=True):
    """LAYOUT SEETHROUGH (dash-gap fix): Unreal draws one side of every face, so a gap anywhere in the cockpit shows
    space. From the pilot's, copilot's and three standing eyes, rays fan over the cockpit ahead (azimuth -80..+80,
    elevation -60..+20, every 2 deg) and, finer, over the dash (azimuth -60..+60, elevation -40..+5, every 0.5 deg).
    Each ray walks through back faces (invisible in Unreal) until it meets a front face (solid: fine) or the windshield
    glass (a window: fine, unless the ray crossed a back face first); a ray that meets nothing, or the glass behind a
    back face, shows space where a wall should be (FAIL), unless none of four rays 0.02 deg off it leaks too (it hit a
    shared edge exactly; Unreal's raster is watertight there). Rays whose first hit is a back face (they
    look through a wall at something behind it) are counted too, for information. Uses the placed ship layout (SLC),
    preview cards excluded. Returns {eye: leaks}."""
    from mathutils.bvhtree import BVHTree
    dg = bpy.context.evaluated_depsgraph_get()
    C0 = SLM @ (hf(2150, 0, 100) + Vector((NOSE_DX, 0, 0)))
    verts, polys, owner = [], [], []
    for o in SLC.all_objects:
        if o.type != 'MESH' or o.name.startswith('pv_'):
            continue
        bb = [o.matrix_world @ Vector(c) for c in o.bound_box]
        lo = Vector([min(b[i] for b in bb) for i in range(3)])
        hi = Vector([max(b[i] for b in bb) for i in range(3)])
        if any(lo[i] > C0[i] + 6.0 or hi[i] < C0[i] - 6.0 for i in range(3)):
            continue
        oe = o.evaluated_get(dg)
        me = oe.to_mesh()
        base = len(verts)
        verts += [o.matrix_world @ v.co for v in me.vertices]
        for p_ in me.polygons:
            polys.append([base + i for i in p_.vertices])
            sl = o.material_slots[p_.material_index].material if p_.material_index < len(o.material_slots) else None
            owner.append((o.data.name, bool(sl and 'Glass' in sl.name) or 'WindshieldGlass' in o.data.name))
        oe.to_mesh_clear()
    tree = BVHTree.FromPolygons(verts, polys)
    fans = [(range(-80, 81, 2), range(-60, 21, 2), 1.0), (range(-120, 121), range(-80, 11), 0.5)]
    res = {}
    E = None

    def walk(az, el):
        """(leaks, first back face crossed, the face it ends on) for one ray from E."""
        a_, e_ = math.radians(az), math.radians(el)
        d = Vector((math.cos(e_) * math.cos(a_), math.sin(a_) * math.cos(e_), math.sin(e_)))   # +Y port
        p0, first_back = E.copy(), None
        for _ in range(12):
            loc, nrm, idx, dist = tree.ray_cast(p0, d, 12.0)
            if idx is None:
                return True, first_back, None
            nm, gl = owner[idx]
            if gl and first_back:                       # through a culled face, then out of a window
                return True, first_back, nm
            if gl or nrm.dot(d) < 0:
                return False, first_back, nm
            if first_back is None:
                q = loc - SLM.translation
                first_back = (nm, round(q.x * 100), round(-q.y * 100), round(q.z * 100))
            p0 = loc + d * 0.0005
        return False, first_back, None
    for en, hfp in SEE_EYES.items():
        E = SL_EYES[en].translation if hfp is None else SLM @ (hf(*hfp) + Vector((NOSE_DX, 0, 0)))
        leaks, thru, n = [], {}, 0
        for azs, els, st in fans:
            for az_ in azs:
                for el_ in els:
                    az, el = az_ * st, el_ * st
                    n += 1
                    leak, first_back, nm = walk(az, el)
                    if leak and not any(walk(az + da, el + de)[0] for da, de in SEE_NUDGE):
                        leak = False                            # an exact hit on a shared edge, not a gap
                    if leak:
                        leaks.append((az, el, first_back))
                    elif first_back:
                        thru[first_back[0]] = thru.get(first_back[0], 0) + 1
                        if os.environ.get('SEE_DBG'):
                            print('SEE_THRU', en, az, el, first_back, nm)
        res[en] = len(leaks)
        msg = f'LAYOUT SEETHROUGH {en}: {len(leaks)} of {n} rays reach space (must be 0)'
        if leaks and verbose:
            by = {}
            for az, el, fb in leaks:
                by.setdefault(fb[0] if fb else '<open>', []).append((az, el, fb[1:] if fb else None))
            msg += '; first back face crossed (HF cm, Unreal Y): ' + '; '.join(
                f'{k} x{len(v)} e.g. az/el {v[0][0]}/{v[0][1]} at {v[0][2]}' for k, v in sorted(by.items(), key=lambda kv: -len(kv[1])))
        msg += '; through a back face to a solid face behind (info): ' + (', '.join(f'{k} {c}' for k, c in sorted(thru.items(), key=lambda kv: -kv[1])) or 'none')
        print(msg)
    return res


def ship_previews():
    global SLC, SHIP
    SLC = bpy.data.collections.new('PreviewShipLayout')
    scene.collection.children.link(SLC)
    SLC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    E, C, G, HBm = place_interior(SLM)
    SL_EYES.update({'pilot': E, 'copilot': C, 'glass': G, 'board': HBm,
                    'console': SLM @ T(CK_X0 + NOSE_DX, 0, 0) @ sk('SM_Ship_CockpitShell', 'Console')})
    place_exterior(SLM)
    keep = SHIP
    SHIP = SLM
    sl_rails()
    sl_write_rails()
    SHIP = keep
    for sd, (nm, p) in zip((1, -1), DRINGS.items()):      # D-rings inside the door jambs (L2 places them; here for the check)
        inst('SM_Airlock_DRing', SLM @ T(*p) @ R(0, 0, -90 * sd))
    # the view ahead: a Deep Space card with stars, a planet and the depot's hull
    o = pv_mesh('pv_sl_space', [(bm_box(0.1, 60, 40), 'HullCream', T(SLX + 80, 0, 4))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS['DeepSpace']
    rng = __import__('random').Random(7)
    pv_mesh('pv_sl_stars', [(bm_box(0.02, 0.12, 0.12), 'Starlight', T(SLX + 79.9, rng.uniform(-30, 30), rng.uniform(-10, 24)))
                            for _ in range(160)])
    o = pv_mesh('pv_sl_planet', [(bm_sphere(7.0, 32, 16), 'HullCream', T(SLX + 70, 14, 9))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS['EarthSky']
    pv_mesh('pv_sl_depot', [(bm_box(0.2, 14.0, 6.0), 'StationPanel', T(SLX + 45, -16, 3.0)),
                            (bm_box(0.3, 3.0, 2.6), 'Ink', T(SLX + 44.9, -13, 2.0))])
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        SLC.objects.link(o)
    sl_rail_checks()
    sl_eye_checks()
    sl_hood_check()
    sl_seethrough_check()


# ================================================================ renders 30-33
def ship_renders():
    if os.environ.get('SHIP_NORENDER'):
        return
    SLC.hide_render = False
    lights = []

    def lamp(loc, e=260):
        pl = bpy.data.lights.new(f'SLLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = tuple(SLM @ Vector(loc))
        lights.append(po)
    for x in (2.0, 6.0, 10.0):
        lamp((x, 0, 2.7), 150)
    for x in (13.0, 16.0):
        lamp((x, 0, 2.6), 110)
    lamp((19.0, 0, 2.6), 110)                    # cabin refit: the service bay
    lamp((18.8 + NOSE_DX, 0, 2.7), 70)
    lamp((20.4 + NOSE_DX, 0.0, 1.9), 25)
    W = lambda v: tuple(SLM @ Vector(v))

    def view(fname, E, fwd, hfov=90.0, pitch=0.0):
        cam_d.sensor_fit = 'HORIZONTAL'
        q = Vector(fwd).normalized().to_track_quat('-Z', 'Y').to_matrix().to_4x4()
        cam.location = tuple(E)
        cam.rotation_euler = (q @ Matrix.Rotation(math.radians(pitch), 4, 'X')).to_euler()
        cam_d.angle = math.radians(hfov)
        scene.render.filepath = os.path.join(OUT, 'Renders', fname)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        print('rendered', fname)

    tiles = []

    def ts(loc, target, lens_=30):
        tiles.append(f'_sl{len(tiles):02d}.png')
        shot(tiles[-1], W(loc), W(target), lens_)

    def tv(E, fwd, hfov=90.0, pitch=0.0):
        tiles.append(f'_sl{len(tiles):02d}.png')
        view(tiles[-1], E, fwd, hfov, pitch)

    def show(keys, on):
        for k_ in keys:
            for o in SLV[k_]:
                o.hide_render = not on

    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    depot = bpy.data.objects.get('pv_sl_depot')
    if depot:
        depot.hide_render = True                           # the seat-eye views' depot card: kept out of the exterior tiles
    # ---- 30: exterior
    ts((34.0, 14.0, 7.0), (13.0, 0, 1.2), 30)              # front three-quarter, port
    ts((10.0, 32.0, 2.0), (10.0, 0, 1.4), 24)               # port side
    ts((-9.0, -9.0, 3.5), (2.0, 0, 1.4), 26)                # rear three-quarter: the door ring and the arch
    ts((10.5, 0.01, 48.0), (10.5, 0, 0), 30)                # top down: the rails
    ts((27.0 + NOSE_DX, -3.0, 2.2), (22.0 + NOSE_DX, 0, 1.4), 30)   # the nose and the windshield
    ts((-1.9, 6.2, 0.6), (1.0, 3.0, 0.1), 28)               # the port pod (78 forward) and the edge drop
    contact_sheet(tiles, 3, '30_ShipExterior.png', '30_ShipExterior_Gray.png')
    tiles.clear()
    if depot:
        depot.hide_render = False
    # ---- 31: interior
    ts((0.6, -0.4, 1.65), (11.0, 0.3, 1.2), 18)             # the hold from the rear door
    ts((15.2, -0.9, 1.65), (12.2, 0.9, 1.3), 18)            # bulkhead A from the cabin: the EVA corner
    ts((12.6, -0.6, 1.65), (20.0, 0.2, 1.3), 18)            # the cabin forward to bulkhead B
    ts((17.3 + NOSE_DX, 0.0, 1.62), (21.8 + NOSE_DX, 0.0, 1.3), 18)   # the cockpit from the door
    ts((15.0, -0.35, 1.7), (15.0, 0.0, 3.5), 30)            # the pillbox ceiling hatch, from below
    ts((20.4 + NOSE_DX, -0.95, 1.55), (21.4 + NOSE_DX, -0.62, 0.95), 26)   # the copilot's side: seat, card, DOORS & AIR
    contact_sheet(tiles, 3, '31_ShipInterior.png', '31_ShipInterior_Gray.png')
    tiles.clear()
    # ---- 32: seat eyes (90 deg horizontal FOV, 16:9), level and at -8
    E, C = SL_EYES['pilot'].translation, SL_EYES['copilot'].translation
    fwd = Vector((1, 0, 0))
    show(['reticle'], True)
    tv(E, fwd, 90.0, 0.0)
    tv(E, fwd, 90.0, -8.0)
    tv(C, fwd, 90.0, 0.0)
    tv(C, fwd, 90.0, -8.0)
    tv(E, (SLM @ (PF_S @ Vector((RT_C[0], RT_C[1], 0)))) - E, 40.0)     # the reticle, close
    show(['reticle'], False)
    bd = SL_EYES['board'].translation
    tv(E, bd - E, 60.0)                                                  # the board from the pilot
    contact_sheet(tiles, 2, '32_SeatEyes.png', '32_SeatEyes_Gray.png')
    tiles.clear()
    # ---- 33: zones (the copilot's pane states from CopilotEye, the outside copies and junk, the board, wall zones)
    hole = SLM @ (PF_S @ Vector((OV_HOLE[0], OV_HOLE[1], 0)))
    for st in ('Cracked', 'Shattered', 'Patched', 'Taped'):
        show([st], True)
        tv(C, hole - C, 60.0)
        show([st], False)
    show(['Shattered', 'Junk'], True)
    ts((24.2 + NOSE_DX, -1.6, 2.9), (22.1 + NOSE_DX, -0.1, 1.3), 30)   # outside: the shattered copy and the junk
    show(['Shattered', 'Junk'], False)
    tv(C, bd - C, 50.0)                                       # the board, lamps lit, from the copilot
    ts((11.0, -0.6, 1.5), (11.0, 2.0, 1.6), 22)               # Hold panel (port 1100), Holed
    ts((17.0, 0.6, 1.5), (17.0, -2.0, 1.6), 22)               # CabinStarboard (1700), Patched
    contact_sheet(tiles, 4, '33_ShipZones.png', '33_ShipZones_Gray.png')
    tiles.clear()
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    SLC.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
    dash_culled_sheet()


DASH_SHEET = []


def dash_culled_sheet():
    """36_DashCulled: the dash and the windshield frame from the seats and standing, rendered with backface culling on
    every material, as Unreal draws them, so a gap to space or a face wound the wrong way shows (the other sheets draw
    both sides and hid the dash gaps Jake found). Once per run: a full build calls it from ship_renders, which already
    has the F6d console; `--only F6d` calls it from f6d_renders."""
    if DASH_SHEET or os.environ.get('SHIP_NORENDER'):
        return
    DASH_SHEET.append(1)
    SLC.hide_render = False
    mats = {}
    for o in SLC.all_objects:
        for sl in getattr(o, 'material_slots', []):
            if sl.material and sl.material not in mats:
                mats[sl.material] = sl.material.use_backface_culling
                sl.material.use_backface_culling = True
    lights = []
    for x, e in ((13.0, 110), (16.0, 110), (18.8 + NOSE_DX, 70), (20.4 + NOSE_DX, 25)):
        pl = bpy.data.lights.new(f'DCLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po)
        po.location = tuple(SLM @ Vector((x, 0, 1.9 if x > 20 + NOSE_DX else 2.6)))
        lights.append(po)
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tiles = []

    def tv(E, az, el, hfov):
        tiles.append(f'_dc{len(tiles):02d}.png')
        d = Vector((math.cos(math.radians(el)) * math.cos(math.radians(az)), math.sin(math.radians(az)) * math.cos(math.radians(el)),
                    math.sin(math.radians(el))))
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.location = tuple(E)
        cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(hfov)
        scene.render.filepath = os.path.join(OUT, 'Renders', tiles[-1])
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'
        print('rendered', tiles[-1])
    E, C = SL_EYES['pilot'].translation, SL_EYES['copilot'].translation
    tv(E, 0, -12, 90)                                   # the pilot's dash (Jake's view)
    tv(C, 0, -12, 90)                                   # the copilot's dash
    tv(E, -40, 4, 70)                                   # the pilot across to the copilot's hinge corner and side pane
    ND_ = Vector((NOSE_DX, 0, 0))
    tv(SLM @ (hf(*SEE_EYES['standing']) + ND_), 0, -14, 70)     # standing behind the seats
    tv(SLM @ (hf(*SEE_EYES['standing_pilot']) + ND_), 70, -40, 80)   # the floor edge by the pilot's seat
    tv(SLM @ (hf(*SEE_EYES['standing_copilot']) + ND_), 25, -14, 60)  # the sill corner, copilot side
    contact_sheet(tiles, 2, '36_DashCulled.png', '36_DashCulled_Gray.png')
    for m, v in mats.items():
        m.use_backface_culling = v
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    SLC.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
