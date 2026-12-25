"""F6a EVA art (milestone 4F, stage F6): the airlock room, inner door, outer hatch, CYCLE panels and lenses, plate rack
and hull plate, suit locker and tether reels, D-ring, tether and hook, the suit attach parts, the grab rail kit, the
exterior hull set (hull, nose, wings, fin, blister, nozzle, mast, dish and cable, pods, outer zone plates) and the
CREW OUT / ADRIFT console bar. Spec: Docs/Art/EVA_Brief.md (F6a), Docs/EVA_Plan.md "Art brief calls",
Docs/ArtStyle.md "EVA (F6)".

Not run on its own: build_first_playable.py exec's this file into its own globals (so every helper there is in scope)
and calls eva_meshes() before its build loop, eva_previews() before the FBX export and eva_renders() at the end.
`--only EVA` exports and renders this section only.

Frames. The brief's frames are Unreal-handed (+X nose, +Y starboard, +Z up). Blender is right-handed and the FBX
import flips Y, so every brief coordinate (x, y, z) cm is built here at Blender (x, -y, z) / 100 m: +X nose, +Y PORT.
After import the meshes come out exactly as the brief draws them. Placement (README "EVA"):
  HF (hull frame) origin = world (0, -400, 35), yaw -90;  AF (airlock frame) origin = HF (90, -200, 0) = world
  (-200, -490, 35), yaw -90. B-AF below = the airlock frame in Blender metres (+Y = outboard, toward space).
"""

EVA = {}                                    # preview data shared by eva_previews / eva_renders


def slot_mat(name):
    """F6d (EVA_Brief section 22): a named material slot for the per-player colours. The Blender material name is the
    Unreal slot name (the code sets the instance by slot name). It renders as the palette (the faces' swatch UVs show
    the default orange suit in the previews); import_to_unreal.py gives it MI_Suit_ShuttleOrange / MI_SuitTrim_*."""
    m = MAT.copy()
    m.name = name
    return m


MAT_PC, MAT_PT, MAT_TP = slot_mat('PlayerColour'), slot_mat('PlayerTrim'), slot_mat('TetherPair')
EVA_GLASS = {}                              # asset name -> list of (first face, last face) glint ranges (vertex alpha 1)
EVA_RADIUS = []                             # grabbable props: bounding radius printed for the README


def eva_meshes():
    global SECTION
    SECTION = 'EVA'
    _eva_room()
    _eva_inner_door()
    _eva_hatch()
    _eva_panel_and_lenses()
    _eva_rack_and_plate()
    _eva_suit_parts()
    _eva_locker_and_reels()
    _eva_dring_tether()
    _eva_rails()
    _eva_hull()
    _eva_blister()
    _eva_nose()
    _eva_wings_fin_pods()
    _eva_nozzle_mast_dish()
    _eva_outer_plates()
    _eva_crew_bar()
    _eva_hold_airlock_segment()
    evj_meshes()                            # F6b (section EVAJobs), below


# ---------------------------------------------------------------- small helpers

def orient(bm, fn):
    """Flip every face so its normal points along fn(face centre)."""
    bm.normal_update()
    for f in bm.faces:
        if f.normal.dot(fn(f.calc_center_median())) < 0:
            f.normal_flip()
    bm.normal_update()
    return bm


def qstrip(rows, closed=False):
    """Quads between consecutive rows of points (each row a list of 3D points, same length). Returns point lists."""
    out = []
    for A, B_ in zip(rows, rows[1:]):
        n = len(A)
        for k in range(n if closed else n - 1):
            k2 = (k + 1) % n
            out.append([A[k], A[k2], B_[k2], B_[k]])
    return out


def stadium(w, h, cx=0.0, cy=0.0, n=8):
    """Vertical stadium (x across, y up), width w, height h, both ends round (radius w / 2), CCW from the right."""
    r = w / 2
    yt, yb = cy + h / 2 - r, cy - h / 2 + r
    pts = [(cx + r * math.cos(math.radians(180 * k / n)), yt + r * math.sin(math.radians(180 * k / n))) for k in range(n + 1)]
    pts += [(cx + r * math.cos(math.radians(180 + 180 * k / n)), yb + r * math.sin(math.radians(180 + 180 * k / n))) for k in range(n + 1)]
    return pts


def flat1(polys, side=0):
    """One-sided flat polygons in XY: side 0 faces +Z, side 1 faces -Z."""
    bm = bmesh.new()
    for p in polys:
        p = ccw(p)
        bm.faces.new([bm.verts.new((x, y, 0)) for x, y in (reversed(p) if side else p)])
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bm.normal_update()
    return bm


def hazard(a, frame, x0, y0, x1, y1, w=0.08, z=0.0012):
    """Hazard stripe (Hi-Vis and Ink, 45 deg, w wide along x) on a face frame, clipped to the rectangle."""
    a.add(bm_flat_polys([rect(x0, y0, x1, y1)], z), 'HiVisYellow', mat=frame)
    box = rect(x0, y0, x1, y1)
    polys = []
    h = y1 - y0
    xs = x0 - h - 2 * w
    while xs < x1 + w:
        p = [(xs, y0), (xs + w, y0), (xs + w + h, y1), (xs + h, y1)]
        q = clip_to(p, box)
        if len(q) >= 3:
            polys.append(q)
        xs += 2 * w
    if polys:
        a.add(bm_flat_polys(polys, z + 0.0004), 'Ink', mat=frame)


def rivet(r=0.015, n=5):
    return lathe_wind([(r, 0.0), (0.7 * r, 0.5 * r), (0.0, 0.7 * r)], n)


def glint_mark(a, f0):
    EVA_GLASS.setdefault(a.name, []).append((f0, len(a.bm.faces)))


def m_on(base, xd, zd):
    """sock_xz with tuples."""
    return sock_xz(Vector(base), Vector(xd), Vector(zd))


def lens_set(prefix, shape, off_sw, on_sw, note, mark=None, mark_sw=('Ink', 'Ink'), thick=(-0.007, 0.003)):
    """An _Off / _On sibling pair at the seat centre (+Z out, +X up); mark = polygons (drawing frame HB_F) 2 mm proud."""
    for st, sw, msw in (('Off', off_sw, mark_sw[0]), ('On', on_sw, mark_sw[1])):
        a = Asset(f'{prefix}_{st}', f'{note} {"Lit: " + on_sw + " on MI_Palette_Lamp." if st == "On" else "Off: " + off_sw + "."} Pivot = the seat centre, +Z out of the face, +X up. No collision.', nocol=True)
        a.add(bm_extrude(shape, thick[0], thick[1], cham=0.003, back=False), sw)
        for p in mark or []:
            a.add(bm_extrude(p, thick[1] - 0.0005, thick[1] + 0.002), msw, mat=HB_F)


# ================================================================ 1. the airlock room (B-AF, pivot = AF origin)
RX0, RX1, RY0, RY1, RZ1, RWT = -0.85, 1.25, 0.25, 2.75, 2.50, 0.15
HATCH_C = Vector((0.20, 2.75, 1.25))                    # hatch centre on the outboard wall's room face (B-AF)
HATCH_R = 1.00


def _ray_rect(cx, cz, ang, x0, x1, z0, z1):
    c, s = math.cos(ang), math.sin(ang)
    ts = []
    if abs(c) > 1e-9:
        ts += [t for t in ((x1 - cx) / c, (x0 - cx) / c) if t > 0]
    if abs(s) > 1e-9:
        ts += [t for t in ((z1 - cz) / s, (z0 - cz) / s) if t > 0]
    t = min(ts)
    return (cx + c * t, cz + s * t)


def _eva_room():
    a = Asset('SM_Airlock_Room', 'Airlock room interior shell (AF frame): cream walls and ceiling with 45 deg coves, slate ribs, slate floor grating with Ink slots, hazard-stripe sill band at the hatch, hold-style dome light, two chrome vent grilles, slate tether conduit to the D-rings, AIRLOCK 1 stencil and the CLIP ON card by the D-rings. Inner wall room face (Y -25) with a 100 x 200 stadium cut at X 0; outboard wall with the r 100 hatch hole at (X 20, Z 125). Pivot = AF origin (inner door axis, hold wall inner face, floor); +X nose, +Y (Blender) outboard. Sockets Vent_1, Vent_2 (+X down into the room), Stage9 (aft wall floor centre of the reserved area, +X into the room), Interior (room centre). UCX: floor (15 deep), ceiling, aft and fore walls, inner wall in 3 boxes round the door, outboard wall as 8 convex wedges round the open hatch circle.')
    X0, X1, Y0, Y1, Z1, W = RX0, RX1, RY0, RY1, RZ1, RWT
    # walls (boxes; the room faces are what shows)
    a.add(bm_box(W, Y1 - Y0 + W, Z1), 'HullCream', ((X0 - W / 2), (Y0 + Y1 + W) / 2, Z1 / 2))          # aft
    a.add(bm_box(W, Y1 - Y0 + W, Z1), 'HullCream', ((X1 + W / 2), (Y0 + Y1 + W) / 2, Z1 / 2))          # fore
    a.add(bm_box(X1 - X0 + 2 * W, Y1 - Y0 + 2 * W, W), 'HullCream', ((X0 + X1) / 2, (Y0 + Y1) / 2, Z1 + W / 2))   # ceiling
    ob = bm_uv(bm_box(X1 - X0, W, Z1), 'HullCream')
    bm_xf(ob, T((X0 + X1) / 2, Y1 + W / 2, Z1 / 2))
    cut = bm_uv(bm_cyl(HATCH_R, 0.5, 32), 'HullCream')
    bm_xf(cut, T(HATCH_C.x, Y1 + W / 2, HATCH_C.z) @ R(90, 0, 0))
    a.add(bool_cut(ob, [cut]), None, mat=Matrix.Identity(4), keep_uv=True)
    iw = bm_uv(bm_box(X1 - X0, W, Z1), 'HullCream')
    bm_xf(iw, T((X0 + X1) / 2, Y0 - W / 2, Z1 / 2))
    sc = bm_uv(bm_extrude(stadium(1.02, 2.02, 0.0, 1.05, 8), -0.5, 0.5), 'HullCream')
    bm_xf(sc, T(0, Y0 - W / 2, 0) @ R(90, 0, 0))
    a.add(bool_cut(iw, [sc]), None, mat=Matrix.Identity(4), keep_uv=True)
    # coves: one 45 deg facet, 15 cm, round the ceiling
    cv = 0.15
    for L, m in ((Y1 - Y0, T(X0, Y1, Z1) @ R(0, 0, -90)), (Y1 - Y0, T(X1, Y0, Z1) @ R(0, 0, 90)),
                 (X1 - X0, T(X0, Y0, Z1)), (X1 - X0, T(X1, Y1, Z1) @ R(0, 0, 180))):
        # local x along the wall, local y into the room: one facet from the wall (z -cv) to the ceiling (y cv)
        a.add(orient(bm_tris([[Vector((0, 0, -cv)), Vector((0, cv, 0)), Vector((L, cv, 0)), Vector((L, 0, -cv))]]),
                     lambda c: Vector((0, 1, -1))), 'HullCream', mat=m)
    # floor: slate slab, Ink slots, hazard sill band
    a.add(bm_box(X1 - X0, Y1 - Y0, 0.15), 'PanelSlate', ((X0 + X1) / 2, (Y0 + Y1) / 2, -0.075))
    a.add(bm_flat_polys([rect(-0.73 + 0.165 * k - 0.015, 0.95, -0.73 + 0.165 * k + 0.015, 1.75) for k in range(12)], 0.0008),
          'Ink')
    hazard(a, Matrix.Identity(4), X0, Y1 - 0.20, X1, Y1)
    # ribs on the aft and fore walls at Y -150
    a.add(bm_box(0.06, 0.08, Z1 - cv), 'PanelSlate', (X0 + 0.03, 1.50, (Z1 - cv) / 2))
    a.add(bm_box(0.06, 0.08, Z1 - cv), 'PanelSlate', (X1 - 0.03, 1.50, (Z1 - cv) / 2))
    # dome light (the hold's)
    a.add(bm_cyl(0.23, 0.04, 16, bev=0.01), 'ChromeTrim', (0.20, 1.50, Z1 - 0.02))
    a.add(bm_sphere(0.18, 12, 6), 'Starlight_Glow', mat=M((0.20, 1.50, Z1 - 0.03), scale=(1, 1, 0.55)))
    # vent grilles (chrome bezel 30 x 18, five Ink slots), facing down
    for nm, (vx, vy) in (('Vent_1', (-0.40, 1.00)), ('Vent_2', (0.80, 2.00))):
        F = T(vx, vy, Z1) @ R(180, 0, 0)
        a.add(bm_extrude(rrect(0.30, 0.18, 0.04, 2), 0.0, 0.012, cham=0.004, back=False), 'ChromeTrim', mat=F)
        a.add(bm_flat_polys([rect(-0.11 + 0.055 * k - 0.012, -0.06, -0.11 + 0.055 * k + 0.012, 0.06) for k in range(5)], 0.0125),
              'Ink', mat=F)
        a.socket(nm, mat=m_on((vx, vy, Z1 - 0.012), (0, 0, -1), (1, 0, 0)))
    # tether conduit: along the fore wall at Z 215 from the inner wall to Y -250, then down to the D-ring gland at Z 160
    a.add(bm_box(0.06, 2.28, 0.06), 'PanelSlate', (X1 - 0.03, (0.25 + 2.53) / 2, 2.15))
    a.add(bm_box(0.06, 0.06, 0.58), 'PanelSlate', (X1 - 0.03, 2.50, 1.89))
    # stencil: aft wall, Y -60..-200, Z 228 (reader faces -X: right = +Y)
    SF = T(X0 + 0.001, 1.30, 0) @ FACE['+X']
    text(a, 'AIRLOCK 1', 0.09, 'Ink', SF, 0, 2.28, 0, max_w=1.38, res=1)
    text(a, 'HOLD YOUR BREATH? NOT NECESSARY. PROBABLY.', 0.022, 'Ink', SF, 0, 2.185, 0, max_w=1.38, res=1)
    # the CLIP ON card for both D-rings (fore wall, reader faces +X: right = -Y), left of the rings
    CF = T(X1 - 0.001, 2.20, 1.175) @ FACE['-X']
    a.add(bm_flat_polys([rect(-0.15, -0.045, 0.15, 0.045)], 0.0), 'HullCream', mat=CF)
    text(a, 'CLIP ON', 0.035, 'Ink', CF, 0, 0.012, 0.0005, max_w=0.27, res=1)
    text(a, 'THE TETHER IS NOT OPTIONAL.', 0.010, 'Ink', CF, 0, -0.025, 0.0005, max_w=0.27, res=1)
    a.socket('Stage9', (X0, 1.30, 0.0))
    a.socket('Interior', (0.20, 1.50, 1.25))
    # collision
    a.col((X1 - X0 + 2 * W, Y1 - Y0 + 2 * W, 0.15), ((X0 + X1) / 2, (Y0 + Y1) / 2, -0.075))
    a.col((X1 - X0 + 2 * W, Y1 - Y0 + 2 * W, W), ((X0 + X1) / 2, (Y0 + Y1) / 2, Z1 + W / 2))
    a.col((W, Y1 - Y0 + 2 * W, Z1), (X0 - W / 2, (Y0 + Y1) / 2, Z1 / 2))
    a.col((W, Y1 - Y0 + 2 * W, Z1), (X1 + W / 2, (Y0 + Y1) / 2, Z1 / 2))
    a.col((-0.50 - X0, W, Z1), ((X0 - 0.50) / 2, Y0 - W / 2, Z1 / 2))
    a.col((X1 - 0.50, W, Z1), ((X1 + 0.50) / 2, Y0 - W / 2, Z1 / 2))
    a.col((1.00, W, Z1 - 2.05), (0.0, Y0 - W / 2, (Z1 + 2.05) / 2))
    for s in range(8):
        a0, a1 = math.radians(45 * s), math.radians(45 * (s + 1))
        arc = [(HATCH_C.x + HATCH_R * math.cos(a0 + (a1 - a0) * k / 4), HATCH_C.z + HATCH_R * math.sin(a0 + (a1 - a0) * k / 4))
               for k in range(5)]
        outer = [_ray_rect(HATCH_C.x, HATCH_C.z, aa, X0, X1, 0.0, Z1) for aa in (a0, a1)]
        for cxz in ((X1, Z1), (X0, Z1), (X0, 0.0), (X1, 0.0)):
            ang = math.atan2(cxz[1] - HATCH_C.z, cxz[0] - HATCH_C.x) % (2 * math.pi)
            if a0 < ang < a1:
                outer.append(cxz)
        a.col_hull([(x, y, z) for x, z in arc + outer for y in (Y1, Y1 + W)])


# ================================================================ 2. the inner door (B-AF)
DOOR_O = stadium(1.00, 2.00, 0.0, 1.05, 8)              # the opening, Z 5..205
DOOR_S = stadium(1.30, 2.30, 0.0, 1.05, 8)              # the surround's outer edge (15 wide)
DOOR_HINGE = Vector((-0.58, -0.085, 0.0))               # the leaf's hinge axis (proud of the hold face)


def arc_y(z):
    """The hold wall's inner face (B-AF y) at height z: 0 up to 1.4, then the r 2 arc curving into the hold."""
    if z <= ARC_C:
        return 0.0
    return -2.0 + math.sqrt(max(0.0, 4.0 - (z - ARC_C) ** 2))


DOOR_CHEEKS = True       # False (ship layout): the frame stands on a flat bulkhead, no arc cheeks, flat sign


def door_front(z):
    if not DOOR_CHEEKS:
        return -0.08
    return min(-0.08, arc_y(z) - 0.04)


def _eva_inner_door(cheeks=True):
    global DOOR_CHEEKS
    DOOR_CHEEKS = cheeks
    fr = Asset('SM_Airlock_InnerDoor_Frame', 'Inner wheel door frame (AF frame): slate stadium surround 15 wide round the 100 x 200 opening, 8 proud on the hold side (its face follows the hold wall\'s arc above Z 140, 4 cm proud of it: the cheeks), 3 on the room side, slate jamb lining the opening, chrome 1.5 cm lip both faces, hazard-striped sill Z 0-5, two chrome barrel hinges on the aft side, slate seal-lamp housings on the surround\'s top (both faces), the AIRLOCK / WIPE YOUR FEET sign on the hold wall\'s arc facet. Pivot = AF origin. Sockets: Lamp_Safe_Hold, Lamp_Vacuum_Hold, Lamp_Safe_Room, Lamp_Vacuum_Room (+Z out of the face, +X up); Hinge (the leaf pivot); Wheel_Hold, Wheel_Room, UsePoint_Hold, UsePoint_Room (the wheel centres, leaf shut, +X out of the leaf). UCX: two jambs, the head, the sill.')
    if not cheeks:
        fr.note = fr.note.replace("(its face follows the hold wall\'s arc above Z 140, 4 cm proud of it: the cheeks)", "(flat: ship layout rebuild, no arc cheeks)").replace("on the hold wall\'s arc facet", "flat on the wall above the door (Z 236, 1.2 cm proud)").replace("(AF frame)", "(AF frame; ship layout: at bulkhead A SOCKET_InnerDoor, its old hold face now looks into the cabin)")
    Op, Sp = [Vector((x, 0, z)) for x, z in DOOR_O], [Vector((x, 0, z)) for x, z in DOOR_S]
    yf = lambda p: door_front(p.z)
    front_O = [Vector((p.x, yf(p), p.z)) for p in Op]
    front_S = [Vector((p.x, yf(p), p.z)) for p in Sp]
    YR = 0.28
    room_O = [Vector((p.x, YR, p.z)) for p in Op]
    room_S = [Vector((p.x, YR, p.z)) for p in Sp]
    axis = lambda c: Vector((c.x, 0, c.z)) - Vector((0, 0, 1.05))
    # hold face ring (faces -Y), outer wall back into the wall, jamb, room face ring
    fr.add(orient(bm_tris(qstrip([front_O, front_S], True)), lambda c: Vector((0, -1, 0))), 'PanelSlate', mat=Matrix.Identity(4))
    fr.add(orient(bm_tris(qstrip([front_S, [Vector((p.x, 0.10, p.z)) for p in Sp]], True)), axis), 'PanelSlate',
           mat=Matrix.Identity(4))
    fr.add(orient(bm_tris(qstrip([front_O, room_O], True)), lambda c: -axis(c)), 'PanelSlate', mat=Matrix.Identity(4))
    fr.add(orient(bm_tris(qstrip([room_O, room_S], True)), lambda c: Vector((0, 1, 0))), 'PanelSlate', mat=Matrix.Identity(4))
    fr.add(orient(bm_tris(qstrip([room_S, [Vector((p.x, 0.25, p.z)) for p in Sp]], True)), axis), 'PanelSlate',
           mat=Matrix.Identity(4))
    # chrome lips (1.5 cm round the opening, both faces)
    Ol = [Vector((x, 0, z)) for x, z in stadium(1.03, 2.03, 0.0, 1.05, 8)]
    fr.add(orient(bm_tris(qstrip([[Vector((p.x, yf(p) - 0.003, p.z)) for p in Op],
                                 [Vector((p.x, yf(p) - 0.003, p.z)) for p in Ol]], True)), lambda c: Vector((0, -1, 0))),
           'ChromeTrim', mat=Matrix.Identity(4))
    fr.add(orient(bm_tris(qstrip([[Vector((p.x, YR + 0.003, p.z)) for p in Op],
                                 [Vector((p.x, YR + 0.003, p.z)) for p in Ol]], True)), lambda c: Vector((0, 1, 0))),
           'ChromeTrim', mat=Matrix.Identity(4))
    # sill Z 0..5, hazard on both faces
    fr.add(bm_box(1.30, 0.36, 0.05), 'PanelSlate', (0, 0.10, 0.025))
    hazard(fr, T(0, -0.0801, 0) @ FACE['-Y'], -0.65, 0.0, 0.65, 0.05, w=0.06)
    hazard(fr, T(0, YR + 0.0001, 0) @ FACE['+Y'], -0.65, 0.0, 0.65, 0.05, w=0.06)
    # barrel hinges (aft side)
    for z_ in (0.40, 1.70):
        fr.add(bm_cyl(0.035, 0.14, 12, bev=0.006, segs=1), 'ChromeTrim', (DOOR_HINGE.x, DOOR_HINGE.y, z_))
    # seal lamp housings, both faces
    hz = 2.13
    yfh = door_front(hz)
    fr.add(bm_box(0.26, 0.06, 0.10, 0.01, 1), 'PanelSlate', (0, yfh - 0.03, hz))
    fr.add(bm_box(0.26, 0.06, 0.10, 0.01, 1), 'PanelSlate', (0, YR + 0.03, hz))
    for nm, sx in (('Lamp_Safe', -1), ('Lamp_Vacuum', 1)):          # hold face: right = +X; room face: right = -X
        fr.socket(nm + '_Hold', mat=m_on((sx * 0.045, yfh - 0.06, hz), (0, 0, 1), (0, -1, 0)))
        fr.socket(nm + '_Room', mat=m_on((-sx * 0.045, YR + 0.06, hz), (0, 0, 1), (0, 1, 0)))
    # the AIRLOCK sign on the hold wall's arc facet (Z 225..247), tangent at Z 236
    zs = 2.36
    ca, sa = math.sqrt(4.0 - (zs - ARC_C) ** 2) / 2.0, (zs - ARC_C) / 2.0
    ay = arc_y(zs)
    if not cheeks:                               # ship layout: flat on bulkhead A, 1.2 cm proud
        ca, sa, ay = 1.0, 0.0, 0.0
    SN = Matrix(((1, 0, 0, 0), (0, -sa, -ca, ay - 0.012 * ca), (0, ca, -sa, zs - 0.012 * sa), (0, 0, 0, 1)))
    fr.add(bm_extrude(rrect(0.60, 0.22, 0.02, 2), 0.0, 0.008, back=False), 'HullCream', mat=SN)
    fr.add(bm_rim(rrect(0.63, 0.25, 0.03, 2), rrect(0.60, 0.22, 0.02, 2), -0.004, 0.009), 'PanelSlate', mat=SN)
    if cheeks:
        text(fr, 'AIRLOCK', 0.075, 'Ink', SN, 0, 0.03, 0.0085, max_w=0.54, res=1)
        text(fr, 'WIPE YOUR FEET (ON THE WAY BACK IN)', 0.016, 'Ink', SN, 0, -0.06, 0.0085, max_w=0.54, res=1)
    else:                    # ship layout Review 1 fix 3: Ink cap 8, 3 mm proud, strokes grown 4 mm a side (about 1.6 cm: the
        #                      built-in font's 8 mm strokes blurred into the lit plate from the cabin)
        text(fr, 'AIRLOCK', 0.08, 'Ink', SN, 0, 0.03, 0.011, max_w=0.54, res=2, bold=0.004)
        text(fr, 'WIPE YOUR FEET (ON THE WAY BACK IN)', 0.016, 'Ink', SN, 0, -0.065, 0.011, max_w=0.54, res=2, bold=0.0008)
    fr.socket('Hinge', tuple(DOOR_HINGE))
    for nm, y_, sy in (('Hold', -0.08, -1), ('Room', 0.0, 1)):
        fr.socket('Wheel_' + nm, mat=m_on((0, y_, 1.05), (0, sy, 0), (0, 0, 1)))
        fr.socket('UsePoint_' + nm, mat=m_on((0, y_ + sy * 0.06, 1.05), (0, sy, 0), (0, 0, 1)))
    fr.col((0.15, 0.36, 2.20), (-0.575, 0.10, 1.10))
    fr.col((0.15, 0.36, 2.20), (0.575, 0.10, 1.10))
    fr.col((1.00, 0.36, 0.15), (0.0, 0.10, 2.125))
    fr.col((1.00, 0.36, 0.05), (0.0, 0.10, 0.025))

    # ---- leaf: pivot on the hinge axis at floor level
    HLm = T(*(-DOOR_HINGE))
    lf = Asset('SM_Airlock_InnerDoor_Leaf', 'Inner door leaf: Hull Cream stadium 98 x 198 x 8 with a 3 cm slate rim both faces, slate disc r 28 under the wheel both faces, chrome porthole ring r 18 / 13 both faces round a glass disc r 13 on MATERIAL SLOT 1 (M_Windshield_Glass, both faces). Pivot on the hinge axis at floor level (frame socket Hinge = AF (-58, +8.5, 0) in the brief\'s axes), +X across toward the free edge, +Z up; opens into the hold, 0 to 100 deg about +Z (toward the hold). Sockets Wheel_Hold, Wheel_Room (the wheel centres, +X out of the leaf), Frost (the glass centre on the room side, +X toward the room: the three frost meshes). One UCX box 98 x 8 x 198.')
    lf.mats = [MAT, MAT_GLASS]
    LS = stadium(0.98, 1.98, 0.0, 1.05, 10)
    body = bm_uv(bm_extrude(LS, 0.0, 0.08), 'HullCream')
    bm_xf(body, R(90, 0, 0))                     # drawing z 0..0.08 -> y 0..-0.08
    hole = bm_uv(bm_cyl(0.13, 0.30, 16), 'HullCream')
    bm_xf(hole, T(0, -0.04, 1.60) @ R(90, 0, 0))
    lf.add(bool_cut(body, [hole]), None, mat=HLm, keep_uv=True)
    LSi = stadium(0.92, 1.92, 0.0, 1.05, 10)
    for F in (HLm @ T(0, -0.08, 0) @ FACE['-Y'], HLm @ FACE['+Y']):
        lf.add(bm_rim(LS, LSi, -0.001, 0.002), 'PanelSlate', mat=F)
        lf.add(bm_flat_polys([ngon(0.28, 20)], 0.0015), 'PanelSlate', mat=F @ T(0, 1.05, 0))
        lf.add(lathe_wind([(0.13, -0.005), (0.13, 0.012), (0.17, 0.014), (0.18, 0.006), (0.18, 0.0)], 16), 'ChromeTrim',
               mat=F @ T(0, 1.60, 0), smooth_angle=50)
    f0 = len(lf.bm.faces)
    lf.add(bm_disc(0.13, 16), None, mat=HLm @ T(0, -0.0395, 1.60) @ FACE['+Y'], mat_index=1)
    lf.add(bm_disc(0.13, 16), None, mat=HLm @ T(0, -0.0405, 1.60) @ FACE['-Y'], mat_index=1)
    EVA_GLASS.setdefault(lf.name, [])          # no glints on the door glass (vertex alpha 0)
    for nm, y_, sy in (('Hold', -0.08, -1), ('Room', 0.0, 1)):
        lf.socket('Wheel_' + nm, mat=HLm @ m_on((0, y_, 1.05), (0, sy, 0), (0, 0, 1)))
    lf.socket('Frost', mat=HLm @ m_on((0, -0.0385, 1.60), (0, 1, 0), (0, 0, 1)))
    lf.col((0.98, 0.08, 1.98), mat=HLm @ T(0, -0.04, 1.05))

    wh = Asset('SM_Airlock_InnerDoor_Wheel', 'Inner door wheel: Hi-Vis rim r 22 (tube r 2.2), six Hi-Vis spokes, chrome hub r 5. Pivot at the boss centre on the leaf face, +X out of the leaf, spins about +X (2 s, three turns). One mesh, placed twice (leaf sockets Wheel_Hold and Wheel_Room). No collision.', nocol=True)
    wh.add(bm_torus(0.22, 0.022, 16, 6), 'HiVisYellow', mat=T(0.06, 0, 0) @ R(0, 90, 0))
    for k in range(6):
        g = 60 * k + 30
        p0 = Vector((0.035, 0.04 * math.cos(math.radians(g)), 0.04 * math.sin(math.radians(g))))
        p1 = Vector((0.06, 0.205 * math.cos(math.radians(g)), 0.205 * math.sin(math.radians(g))))
        m, L = along(p0, p1)
        wh.add(bm_cyl(0.012, L, 6), 'HiVisYellow', mat=m)
    wh.add(lathe_wind([(0.05, 0.0), (0.05, 0.04), (0.035, 0.05), (0.0, 0.05)], 12), 'ChromeTrim', mat=R(0, 90, 0), smooth_angle=50)

    # ---- frost on the room side of the porthole glass (Review 1 fix 3: separate crystals round a round clear middle).
    # Every piece is two one-sided copies: the film's at 0.2 mm (room side) / 0, the flakes' at 0.7 mm / -0.5 mm, so from
    # either side the flakes lie over the film and nothing is coplanar. Glass r 13.
    GR = 0.13

    def pol(r, g):
        return (r * math.cos(math.radians(g)), r * math.sin(math.radians(g)))

    def star(r, g):                      # six-point flake, inner radius 0.41 r (r 2.2 / 0.9)
        cx, cy = pol(g[0], g[1])
        return [(cx + (r if k % 2 == 0 else 0.41 * r) * math.cos(math.radians(30 * k + 90)),
                 cy + (r if k % 2 == 0 else 0.41 * r) * math.sin(math.radians(30 * k + 90))) for k in range(12)]

    def hexagram(r, g):                  # small flakes: two crossed triangles (2 tris a side)
        cx, cy = pol(g[0], g[1])
        return [[(cx + r * math.cos(math.radians(a0 + 120 * k)), cy + r * math.sin(math.radians(a0 + 120 * k))) for k in range(3)]
                for a0 in (90, 270)]

    def frond(g):                        # triangle, base 2.0 on the rim, 3.5 long, pointing at the centre
        hb = math.degrees(0.010 / GR)
        return [pol(GR, g - hb), pol(GR, g + hb), pol(GR - 0.035, g)]

    def film(r_in_tip, r_in_valley, teeth=12):
        """Annulus from the rim in, as 12 simple sectors; inner edge a sawtooth (tips r_in_tip) or round (tip = valley)."""
        out = []
        for k in range(teeth):
            a0, a1 = 360 * k / teeth, 360 * (k + 1) / teeth
            out.append([pol(GR, a0), pol(GR, a1), pol(r_in_valley, a1), pol(r_in_tip, (a0 + a1) / 2), pol(r_in_valley, a0)])
        return out

    def layer(fz, polys, sw, front, back):
        for p in polys:
            fz.add(flat1([p], 0), sw, mat=T(front, 0, 0) @ FACE['+X'])
            fz.add(flat1([p], 1), sw, mat=T(back, 0, 0) @ FACE['+X'])

    rim6 = [(0.105, 60 * k) for k in range(6)]
    specs = {
        1: dict(film=[frond(60 * k + 30) for k in range(6)], stars=[star(0.022, g) for g in rim6], small=[]),
        2: dict(film=film(0.075, 0.095), stars=[star(0.022, g) for g in rim6],
                small=[h for k in range(6) for h in hexagram(0.015, (0.070, 60 * k + 15))]),
        3: dict(film=film(0.040, 0.040), teeth=[[pol(0.060, 30 * k + 15 - 7), pol(0.060, 30 * k + 15 + 7), pol(0.040, 30 * k + 15)]
                                                for k in range(12)],
                stars=[star(0.022, g) for g in rim6] + [star(0.022, (0.070, 60 * k + 30)) for k in range(6)],
                small=[h for k in range(6) for h in hexagram(0.012, (0.050, 60 * k))])}
    notes = {1: 'six Starlight six-point flakes (r 2.2) at r 10.5 every 60 deg with six Earth Sky fronds between them (base 2 on the rim, 3.5 long)',
             2: 'an Earth Sky film from the rim to r 7.5 with a 12-tooth sawtooth inner edge (2 deep), the six rim flakes on it and six small flakes (r 1.5) at r 7 on the teeth',
             3: 'the Earth Sky film to a round clear middle r 4 (twelve Starlight teeth along its inner edge, tips at r 4), twelve flakes r 2.2 at r 10.5 and r 7, six small flakes r 1.2 at r 5'}
    for i, sp in specs.items():
        fz = Asset(f'SM_Airlock_Porthole_Frost_{i}', f'Porthole frost step {i} of 3 (covers about {(25, 55, 90)[i - 1]} %): {notes[i]}. Separate crystals with glass between them; the flakes sit 0.5 mm in front of the film, both sides one-sided copies (seen from the room and through the glass from the hold). Pivot = the glass centre, 1 mm in front of it on the room side (leaf socket Frost), +X toward the room. Shown at 30 / 60 / 90 % of the 5 s cycle out. No collision.', nocol=True)
        layer(fz, sp['film'], 'EarthSky', 0.0002, 0.0)
        layer(fz, sp.get('teeth', []), 'Starlight', 0.0007, -0.0005)
        layer(fz, sp['stars'], 'Starlight', 0.0007, -0.0005)
        layer(fz, sp['small'], 'Starlight', 0.0007, -0.0005)


# ================================================================ 3. the outer hatch (hatch frame: +X out, +Z up, +Y aft)
HINGE_H = Vector((0.24, -1.16, 0.0))


def _eva_hatch():
    hf = Asset('SM_Airlock_OuterHatch_Frame', 'Outer hatch frame: room-side chrome ring r 100-105 (6 proud) with a 3 cm hazard band, eight slate locking dogs (turned 30 deg, baked), outside ring on the blister face r 100-114 (local X 15-20: the blister skin is 15 out from the room face) with an 8 cm hazard band and 16 chrome rivets, chrome hinge knuckles on the fore side (-Y here = toward the nose). Pivot = the hatch centre on the outboard wall\'s room face (AF (20, -275, 125)), +X out toward space, +Z up. Sockets Hinge (the leaf pivot), Sill (bottom of the opening, +X out), HatchPlane (the hatch centre on the outer face, +X out), HomeLamp (outside, upper aft of the ring, +X out), RailStart (outside, upper fore of the ring, +X out). No collision (the room\'s 8 wedges).', nocol=True)
    RZ = R(0, -90, 0)                    # lathe Z -> -X (into the room)
    hf.add(bm_lathe([(1.00, 0.0), (1.05, 0.0), (1.05, 0.05), (1.04, 0.06), (1.01, 0.06), (1.00, 0.05)], 24), 'ChromeTrim',
           mat=RZ, smooth_angle=50)
    band = []
    for k in range(24):
        g0, g1 = 360 * k / 24, 360 * (k + 1) / 24
        band.append([(1.012 * math.cos(math.radians(g)), 1.012 * math.sin(math.radians(g))) for g in (g0, g1)]
                    + [(1.038 * math.cos(math.radians(g + 4)), 1.038 * math.sin(math.radians(g + 4))) for g in (g1, g0)])
    FR = T(-0.0605, 0, 0) @ R(0, -90, 0) @ R(0, 0, 90)      # face frame on the room ring: z -> -X
    hf.add(bm_flat_polys(band[0::2], 0.0), 'HiVisYellow', mat=FR)
    hf.add(bm_flat_polys(band[1::2], 0.0), 'Ink', mat=FR)
    for k in range(8):                   # locking dogs on the wall face outside the ring, turned 30 deg
        g = math.radians(22.5 + 45 * k)
        hf.add(bm_box(0.04, 0.08, 0.05, 0.006, 1), 'PanelSlate',
               mat=T(-0.02, -1.09 * math.cos(g), 1.09 * math.sin(g)) @ R(math.degrees(g) + 30, 0, 0))
    RO = R(0, 90, 0)                     # lathe Z -> +X (outside)
    hf.add(bm_lathe([(1.00, 0.15), (1.14, 0.15), (1.14, 0.19), (1.13, 0.20), (1.00, 0.20)], 24), 'ChromeTrim', mat=RO,
           smooth_angle=50)
    band = []
    for k in range(24):
        g0, g1 = 360 * k / 24, 360 * (k + 1) / 24
        band.append([(1.02 * math.cos(math.radians(g)), 1.02 * math.sin(math.radians(g))) for g in (g0, g1)]
                    + [(1.10 * math.cos(math.radians(g + 6)), 1.10 * math.sin(math.radians(g + 6))) for g in (g1, g0)])
    FO = T(0.2005, 0, 0) @ R(0, 90, 0)
    hf.add(bm_flat_polys(band[0::2], 0.0), 'HiVisYellow', mat=FO)
    hf.add(bm_flat_polys(band[1::2], 0.0), 'Ink', mat=FO)
    for k in range(16):
        g = math.radians(360 * k / 16 + 11.25)
        hf.add(rivet(0.015, 4), 'ChromeTrim', mat=T(0.20, 1.12 * math.cos(g), 1.12 * math.sin(g)) @ RO)
    for z_ in (0.24, -0.24):             # frame knuckles, fore side
        hf.add(bm_cyl(0.04, 0.10, 10), 'ChromeTrim', (HINGE_H.x, HINGE_H.y, z_))
        hf.add(bm_box(0.09, 0.06, 0.08, 0.01, 1), 'ChromeTrim', (0.19, HINGE_H.y + 0.03, z_))
    hf.socket('Hinge', tuple(HINGE_H))
    hf.socket('Sill', (0.075, 0, -HATCH_R))
    hf.socket('HatchPlane', (0.15, 0, 0))
    hf.socket('HomeLamp', (0.152, 0.89, 0.89))
    hf.socket('RailStart', (0.152, -0.60, 1.03))

    HL_ = T(*(-HINGE_H))
    lf = Asset('SM_Airlock_OuterHatch_Leaf', 'Outer hatch leaf: a dished disc r 99 x 12 (the 60s bank-vault door): Hull Cream outside with a Shuttle Orange ring stripe r 80-88 and the G badge r 14 at the crown, Panel Slate room side with a chrome boss r 12, two chrome hinge arms to the knuckle. Pivot on the hinge axis (frame socket Hinge, the fore side), +X out (toward space when shut), +Z up; opens outward 0 to 110 deg about +Z. UCX: a 12-sided convex disc.')
    RX_ = R(0, 90, 0)
    lf.add(lathe_wind([(0.99, 0.02), (0.99, 0.08), (0.88, 0.102)], 32), 'HullCream', mat=HL_ @ RX_, smooth_angle=50)
    lf.add(lathe_wind([(0.88, 0.102), (0.80, 0.11)], 32), 'ShuttleOrange', mat=HL_ @ RX_, smooth_angle=50)
    lf.add(lathe_wind([(0.80, 0.11), (0.55, 0.128), (0.25, 0.137), (0.0, 0.14)], 32), 'HullCream', mat=HL_ @ RX_, smooth_angle=50)
    lf.add(bm_disc(0.99, 32), 'PanelSlate', mat=HL_ @ T(0.02, 0, 0) @ R(0, -90, 0))
    lf.add(lathe_wind([(0.12, 0.0), (0.12, 0.02), (0.10, 0.03), (0.0, 0.035)], 16), 'ChromeTrim',
           mat=HL_ @ T(0.02, 0, 0) @ R(0, -90, 0), smooth_angle=50)
    badge(lf, 0.14, HL_ @ T(0.1405, 0, 0) @ FACE['+X'])
    for z_ in (0.15, -0.15):
        beam(lf, tuple(HL_ @ Vector((0.10, -0.70, z_))), tuple(HL_ @ Vector((HINGE_H.x, HINGE_H.y + 0.02, z_))), 0.06, 0.025,
             'ChromeTrim', 0.006)
        lf.add(bm_cyl(0.035, 0.12, 12, bev=0.005, segs=1), 'ChromeTrim', mat=HL_ @ T(HINGE_H.x, HINGE_H.y, z_))
    lf.col_hull([tuple(HL_ @ Vector((x_, 0.99 * math.cos(math.radians(30 * k)), 0.99 * math.sin(math.radians(30 * k)))))
                 for k in range(12) for x_ in (0.02, 0.08)] + [tuple(HL_ @ Vector((0.14, 0, 0)))])

    for st, sw in (('Off', 'PanelSlate'), ('On', 'SignalBlue_Glow')):
        hl = Asset(f'SM_Airlock_HomeLamp_{st}', f'HOME lamp (Should), {"lit: Signal Blue glow on MI_Palette_Lamp, steady while the hatch is open: the waypoint home" if st == "On" else "off: Panel Slate"}. A diamond lens side 12, 1.2 thick, on a slate tab. Pivot at the hatch frame socket HomeLamp, +X out of the hull, +Z up. No collision.', nocol=True)
        hl.add(bm_extrude(rot2(rect(-0.06, -0.06, 0.06, 0.06), 45), 0.004, 0.016, cham=0.003, back=False), sw, mat=FACE['+X'])
        hl.add(bm_box(0.004, 0.13, 0.13), 'PanelSlate', (0.002, 0, 0), (45, 0, 0))


# ================================================================ 4. CYCLE panel, button, lenses
def _eva_panel_and_lenses():
    P = FACE['+X']                       # drawing (u right, v up, out) -> panel (+Y, +Z, +X)
    cp = Asset('SM_Airlock_CyclePanel', 'CYCLE panel (placed twice: room aft wall by the hatch, hold side by the inner door): slate back plate 33 x 36 x 3 with a chrome lip (ship layout: widened from 24 for the fourth lamp), Ink face 24.5 x 16 with the SEALED / CYCLING / OPEN lamp ladder and Hull Cream legends, and the LOOSE CARGO lamp seat in the OPEN row right of its legend (legend LOOSE / CARGO, cap 1.0, right of the seat; no room under OPEN: the button collar), chrome button collar r 7, Hull Cream CYCLE strip, taped PRESS ONCE. PATIENCE IS FREE. card on the top edge. Pivot = the back plate centre on the wall, +X out of the wall, +Z up (+Y = the reader\'s right). Sockets Lamp_Sealed, Lamp_Cycling, Lamp_Open, Lamp_Loose (+Z out of the face, +X up), Button (the collar centre, +X out). One UCX box.')
    cp.add(bm_extrude(rrect(0.33, 0.36, 0.03, 3), 0.0, 0.03, cham=0.008, back=False), 'PanelSlate', mat=P)
    cp.add(bm_rim(rrect(0.33, 0.36, 0.03, 3), rrect(0.31, 0.34, 0.02, 3), 0.024, 0.0315), 'ChromeTrim', mat=P)
    cp.add(bm_flat_polys([rect(-0.10, 0.02, 0.145, 0.18)], 0.031), 'Ink', mat=P)
    # ship layout: the LOOSE CARGO lamp (amber box lens, steady) in the OPEN row, right of the OPEN legend
    cp.socket('Lamp_Loose', mat=P @ T(0.07, 0.05, 0.031) @ R(0, 0, 90))
    text_left(cp, 'LOOSE', 0.010, 'HullCream', P, 0.098, 0.057, 0.0313, max_w=0.045, res=1)
    text_left(cp, 'CARGO', 0.010, 'HullCream', P, 0.098, 0.043, 0.0313, max_w=0.045, res=1)
    for nm, lbl, v in (('Lamp_Sealed', 'SEALED', 0.15), ('Lamp_Cycling', 'CYCLING', 0.10), ('Lamp_Open', 'OPEN', 0.05)):
        cp.socket(nm, mat=P @ T(-0.06, v, 0.031) @ R(0, 0, 90))
        text_left(cp, lbl, 0.016, 'HullCream', P, -0.01, v, 0.0313, max_w=0.095, res=1)
    cp.add(lathe_wind([(0.07, 0.0), (0.07, 0.015), (0.066, 0.02), (0.061, 0.02)], 16), 'ChromeTrim',
           mat=P @ T(0, -0.055, 0.03), smooth_angle=50)
    cp.add(bm_flat_polys([rect(-0.10, -0.168, 0.10, -0.132)], 0.031), 'HullCream', mat=P)
    text(cp, 'CYCLE', 0.024, 'Ink', P, 0, -0.15, 0.0313, max_w=0.18, res=1)
    CC = P @ T(0, 0.185, 0.034) @ R(0, 0, 3)
    cp.add(bm_flat_polys([rect(-0.07, -0.02, 0.07, 0.02)], 0.0), 'HullCream', mat=CC)
    text(cp, 'PRESS ONCE. PATIENCE IS FREE.', 0.009, 'Ink', CC, 0, 0, 0.0005, max_w=0.13, res=1)
    for cx_, g in ((-0.07, 25), (0.07, -25)):
        cp.add(bm_flat_polys([rot2(rect(-0.007, -0.018, 0.007, 0.018), g, cx_, 0.0)], 0.001), 'Regolith', mat=CC)
    cp.socket('Button', (0.03, 0, -0.055))
    cp.col((0.035, 0.33, 0.36), (0.0175, 0, 0))

    bt = Asset('SM_Airlock_CycleButton', 'CYCLE button: Hi-Vis mushroom cap r 6, 4 tall, on a short stem, Ink ring at its base. Pivot at the collar centre (panel socket Button), +X out; sinks 1.5 cm along -X on press for 0.15 s. No collision.', nocol=True)
    bt.add(lathe_wind([(0.06, 0.012), (0.06, 0.028), (0.05, 0.038), (0.03, 0.044), (0.0, 0.046)], 16), 'HiVisYellow',
           mat=R(0, 90, 0), smooth_angle=50)
    bt.add(lathe_wind([(0.03, 0.0), (0.03, 0.012)], 12), 'Ink', mat=R(0, 90, 0))

    EX = [[(x * 0.008, y * 0.008) for x, y in p] for p in EXCL_CM]
    lens_set('SM_Airlock_Lens_Green', ngon(0.022, 16), 'PanelSlate', 'GoGreen_Lamp',
             'Airlock lamp, Go Green circle r 2.2, 1.0 thick, chamfer 0.3: SEALED (ready) on the CYCLE ladder; Lamp_Safe on the door\'s seal lamps.')
    lens_set('SM_Airlock_Lens_Orange', rrect(0.030, 0.044, 0.006, 2), 'PanelSlate', 'ShuttleOrange_Glow',
             'Airlock lamp, Shuttle Orange rounded box 4.4 W x 3.0 H, corner r 0.6: CYCLING (caution, steady).')
    lens_set('SM_Airlock_Lens_Red', rtri(0.046, 0.004, 3), 'PanelSlate', 'HazardRed_Glow',
             'Airlock lamp, Hazard Red rounded triangle side 4.6 pointing up with an Ink "!" 2 mm proud: OPEN (vacuum) on the ladder; Lamp_Vacuum on the seal lamps.', mark=EX)


# ================================================================ 5. plate rack and the hull plate
def hull_plate(a, F, plate=True, holes=True, stencil=True, pucks=True, handles=True, sil=False):
    """The 100 x 100 hull plate in its seat frame F (drawing: x = the reader's right, y = up, z = out of the front;
    z 0 = the pucks' contact plane). Shared by SM_Tool_HullPlate and (F6b) SM_ZoneOut_RivetedPlate."""
    kw = {'sil': 'plate'} if sil else {}
    if plate:
        a.add(bm_extrude(rrect(1.0, 1.0, 0.06, 2), 0.010, 0.025, cham=0.004), 'PanelSlate', mat=F, **kw)
    if holes:
        for sx, sy in ((-1, 1), (1, 1), (1, -1), (-1, -1)):
            a.add(bm_rim(ngon(0.032, 6, sx * 0.42, sy * 0.42), ngon(0.016, 6, sx * 0.42, sy * 0.42), 0.0245, 0.0262), 'ChromeTrim', mat=F)
            a.add(bm_flat_polys([ngon(0.016, 6, sx * 0.42, sy * 0.42)], 0.0255), 'Ink', mat=F)
    if stencil:
        text(a, 'REPLACEMENT HULL PLATE', 0.05, 'HullCream', F, 0, 0.07, 0.0253, max_w=0.76, res=1)
        text(a, 'FITS MOST SHIPS. MOSTLY.', 0.02, 'HullCream', F, 0, -0.03, 0.0253, max_w=0.60, res=1)
    if pucks:
        for sx, sy in ((-1, 1), (1, 1), (1, -1), (-1, -1)):
            a.add(bm_cyl(0.04, 0.010, 6), 'ChromeTrim', mat=F @ T(sx * 0.30, sy * 0.30, 0.005), **kw)
    if handles:
        for sx in (-1, 1):
            a.add(bm_cyl(0.02, 0.18, 6), 'HiVisYellow', mat=F @ T(sx * 0.30, 0, 0.085) @ R(90, 0, 0), **({'sil': 'handle'} if sil else {}))
            for sy in (-1, 1):
                a.add(bm_cyl(0.012, 0.045, 5), 'HiVisYellow', mat=F @ T(sx * 0.30, sy * 0.07, 0.0475))


def _eva_rack_and_plate():
    P = FACE['+X']
    rk = Asset('SM_Airlock_PlateRack', 'Hull plate rack (room fore wall, floor level): slate floor tray 110 W x 46 D x 8 H (deepened from 22: a plate with its handles is 10.5 cm deep, so four need 11 cm slots), chrome divider rods between the four slots, Hull Cream back panel 110 x 100 (1 off the wall), HULL PLATES / ONE SIZE FITS MOST stencil on the tray front. Pivot = floor centre against the wall, +X out of the wall, +Z up. Sockets Home_Plate_1..4 (front to back; 1 is taken first): the plate\'s seat-point pose, upright, 1 cm clear of the tray and the next plate. UCX: tray down to the floor, back panel.')
    rk.add(bm_box(0.46, 1.10, 0.08, 0.006, 1), 'PanelSlate', (0.25, 0, 0.04))
    rk.add(bm_box(0.01, 1.10, 1.00), 'HullCream', (0.015, 0, 0.60))
    for x_ in (0.09, 0.20, 0.31, 0.42, 0.47):
        for y_ in (-0.50, 0.50):
            rk.add(bm_cyl(0.008, 0.10, 4), 'ChromeTrim', (x_, y_, 0.13))
    TF = T(0.4805, 0, 0) @ P
    text(rk, 'HULL PLATES', 0.03, 'HullCream', TF, 0, 0.055, 0, max_w=0.9, res=1)
    text(rk, 'ONE SIZE FITS MOST', 0.014, 'HullCream', TF, 0, 0.02, 0, max_w=0.9, res=1)
    for k, x_ in enumerate((0.365, 0.255, 0.145, 0.035)):
        rk.socket(f'Home_Plate_{k + 1}', (x_, 0, 0.59))
    rk.col((0.46, 1.10, 0.08), (0.25, 0, 0.04))
    rk.col((0.02, 1.10, 1.00), (0.015, 0, 0.60))

    hp = Tool('SM_Tool_HullPlate', 'Replacement hull plate (6 kg): slate 100 x 100 x 1.5 (X 1.0-2.5, r 6, 0.4 chamfer), four chrome countersunk rivet holes r 3.2 with Ink centres at (y, z +-42), Hull Cream stencil REPLACEMENT HULL PLATE / FITS MOST SHIPS. MOSTLY., four chrome mag pucks r 4 x 1 on the back (X 0-1) at +-30, two upright Hi-Vis bar handles (r 2, 18 long, posts 4 proud) at y +-30. Built by hull_plate(), shared with F6b SM_ZoneOut_RivetedPlate. Pivot = the seat point (back centre, the pucks\' contact plane), +X out of the front, +Z up the plate, +Y across. Sockets Grip_L, Grip_R (handle bars), Rivet_1..4 (hole centres on the front face, +X out: top-left, top-right, bottom-right, bottom-left from the front). One UCX box 100 x 100 x 2.5. Mass 6 kg, CCD on.')
    hull_plate(hp, P, sil=True)
    for nm, sx in (('Grip_L', -1), ('Grip_R', 1)):
        hp.socket(nm, tuple(P @ Vector((sx * 0.30, 0, 0.085))))
    for k, (sx, sy) in enumerate(((-1, 1), (1, 1), (1, -1), (-1, -1))):
        hp.socket(f'Rivet_{k + 1}', tuple(P @ Vector((sx * 0.42, sy * 0.42, 0.025))))
    hp.col((0.025, 1.0, 1.0), (0.0125, 0, 0))
    EVA_RADIUS.append(('SM_Tool_HullPlate', 6))


# ================================================================ 8. the suit parts (part frame: +X forward, +Z up)
HELMET_EGG = (0.21, 0.20, 0.23)          # half extents: 42 D x 40 W x 46 H


def build_helmet(a, F, glints=True, player=False):
    gx, gy, gz = HELMET_EGG
    a.add(bm_sphere(1.0, 24, 12), None, mat=F @ Matrix.Diagonal((gx, gy, gz, 1.0)), mat_index=1, sil='helmet')
    if glints:                           # two curved strips, upper left as seen from the front (-Y)
        f0 = len(a.bm.faces)
        for th0, th1, ph0, ph1 in ((28, 36, -70, -18), (44, 49, -62, -34)):
            rows = []
            for th in (th0, th1):
                row = []
                for k in range(7):
                    ph = math.radians(ph0 + (ph1 - ph0) * k / 6)
                    t_ = math.radians(th)
                    row.append(Vector((1.006 * gx * math.sin(t_) * math.cos(ph), 1.006 * gy * math.sin(t_) * math.sin(ph),
                                       1.006 * gz * math.cos(t_))))
                rows.append(row)
            a.add(orient(bm_tris(qstrip(rows)), lambda c: c), None, mat=F, mat_index=1)
        glint_mark(a, f0)
    a.add(bm_lathe([(0.15, -0.265), (0.21, -0.265), (0.21, -0.215), (0.195, -0.20), (0.15, -0.20)], 24), 'HullCream', mat=F,
          sil='helmet', smooth_angle=50)
    for sy in (-1, 1):
        a.add(bm_cyl(0.07, 0.03, 16), 'HullCream', mat=F @ T(0, sy * (gy + 0.01), 0) @ R(90, 0, 0), sil='helmet')
        a.add(lathe_wind([(0.072, -0.016), (0.072, 0.016)], 16), 'ChromeTrim', mat=F @ T(0, sy * (gy + 0.01), 0) @ R(90, 0, 0))
        a.add(bm_cyl(0.006, 0.08, 6), 'ChromeTrim', mat=F @ T(0, sy * (gy + 0.01), 0.10), sil='helmet')
    # the crest: F6a 3 wide in Cabin Teal (the locker's suit); F6d (player=True, SM_Suit_Helmet) 5 wide, 1.5 proud, the
    # middle 3 on slot PlayerColour and a 1 cm edge each side on slot PlayerTrim (EVA_Brief section 22)
    hw = 0.025 if player else 0.015
    bands = ((-hw, -0.015, 3), (-0.015, 0.015, 2), (0.015, hw, 3)) if player else ((-hw, hw, 0),)
    for y0, y1, mi in bands:
        crest = []
        for k in range(11):              # front-top to back-top over the crown
            t_ = math.radians(-60 + 12 * k)
            p = Vector((gx * math.sin(t_), 0, gz * math.cos(t_)))
            nrm = Vector((math.sin(t_) / gx, 0, math.cos(t_) / gz)).normalized()
            q0, q1 = p + Vector((0, y0, 0)), p + Vector((0, y1, 0))
            row = []
            if y0 == -hw:
                row.append(q0)
            row += [q0 + nrm * 0.015, q1 + nrm * 0.015]
            if y1 == hw:
                row.append(q1)
            crest.append(row)
        sw = ('ShuttleOrange' if mi == 2 else 'CabinTeal') if player else 'CabinTeal'
        a.add(orient(bm_tris(qstrip([[r[i] for r in crest] for i in range(len(crest[0]))])), lambda c: Vector(c)), sw,
              mat=F, mat_index=mi)


# ---------------------------------------------------------------- F6e-3: the Gibby Jets backpack
# Brief Docs/Art/Brief_F6e_GibbyJets.md section 1. The mesh frame is today's: pivot = the frame's FRONT face centre (on
# the wearer's back), +X FORWARD (toward the wearer's front), +Y = the wearer's LEFT (Blender; UE Y = -Blender Y, so
# in UE the left nozzles have negative Y), +Z up. The brief's table is in cm from the frame's back-face centre with
# +X backward: here X = -0.08 - x_brief. Each nozzle: (name, mouth centre, gas direction).
GJ_A, GJ_B, GJ_X0 = 0.24, 0.21, -0.08         # the cowl: superellipse (power 4) behind the frame, a back, b across
GJ_Z0, GJ_Z1 = -0.225, -0.005                 # the cowl's bottom and top (22 tall: the Number disc sits above it)
GJ_STUB, GJ_BELL = 0.015, 0.04


def gj_cowl_x(y):
    t = max(0.0, 1.0 - (abs(y) / GJ_B) ** 4) ** 0.25
    return GJ_X0 - GJ_A * t


def gj_nozzles():
    """(socket, base on the pack, unit gas direction, socket +Z); the mouth = base + dir * (stub + bell)."""
    s2 = 1 / math.sqrt(2)
    c10, s10 = math.cos(math.radians(10)), math.sin(math.radians(10))
    c30, s30 = math.cos(math.radians(30)), math.sin(math.radians(30))
    out = []
    for L, sy in (('L', 1), ('R', -1)):
        ya = 0.17 * sy
        fd = Vector((c10 * c30, sy * c10 * s30, -s10))        # Review 1 J4: 30 deg out, 10 deg down (was 45 out, level)
        fu = (Vector((0, 0, 1)) - fd * fd.z).normalized()     # socket +Z: up, square to the gas direction
        out += [(f'Jet_Aft_{L}', Vector((gj_cowl_x(ya) + 0.004, ya, -0.15)), Vector((-s2, sy * s2, 0)), Vector((0, 0, 1))),
                (f'Jet_Fwd_{L}', Vector((-0.045, 0.27 * sy, 0.17)), fd, fu),
                (f'Jet_Up_{L}', Vector((-0.10, 0.185 * sy, 0.262)), Vector((0, 0, 1)), Vector((-1, 0, 0))),
                (f'Jet_Down_{L}', Vector((-0.17, 0.10 * sy, -0.236)), Vector((0, 0, -1)), Vector((-1, 0, 0)))]
    return out


def gj_mouth(base, d):
    return base + d * (GJ_STUB + GJ_BELL)


def _gj_decal(a, F):
    """The GIBBY JETS oval and the TETHERED USE ONLY plate on the cowl's back (frames x = the reader's right, y up)."""
    OV = F @ T(gj_cowl_x(0.0), 0, -0.07) @ FACE['-X']
    oval = [(0.09 * math.cos(math.radians(22.5 * k)), 0.055 * math.sin(math.radians(22.5 * k))) for k in range(16)]
    a.add(bm_flat_polys([oval], 0.002), 'HullCream', mat=OV)
    R_ = OV @ T(-0.008, 0.024, 0.003) @ R(0, 0, 20)                 # the rocket, flying up and right
    body = [(-0.050, -0.010), (0.030, -0.010), (0.050, 0.0), (0.030, 0.010), (-0.050, 0.010)]
    a.add(bm_flat_tri([offset_poly(ccw(body), 0.0025)], 0.0), 'Ink', mat=R_)
    a.add(bm_flat_tri([body], 0.001), 'HullCream', mat=R_)
    a.add(bm_flat_tri([[(0.030, -0.010), (0.050, 0.0), (0.030, 0.010)]], 0.002), 'ShuttleOrange', mat=R_)
    for sy in (1, -1):
        a.add(bm_flat_tri([[(-0.050, 0.010 * sy), (-0.030, 0.010 * sy), (-0.058, 0.022 * sy)]], 0.0), 'ShuttleOrange', mat=R_)
    a.add(bm_flat_tri([[(-0.010, 0.012), (-0.034, 0.030), (-0.040, 0.022), (-0.016, 0.010)]], 0.001), 'CabinTeal', mat=R_)
    badge_lite(a, 0.017, R_ @ T(0.0, 0.020, 0.002))                # the G badge astride it, the teal scarf behind
    for k in range(3):                                               # speed lines behind
        a.add(bm_flat_polys([rect(-0.088 + 0.006 * k, -0.004 + 0.008 * k, -0.068 + 0.006 * k, -0.002 + 0.008 * k)], 0.0),
              'Ink', mat=R_)
    text(a, 'GIBBY JETS', 0.024, 'Ink', OV, 0, -0.020, 0.004, max_w=0.15, res=1)
    text(a, 'Go Further, Faster, Free-er!', 0.012, 'Ink', OV, 0, -0.041, 0.004, max_w=0.13, res=1)
    PL = F @ T(gj_cowl_x(0.08), 0, -0.152) @ FACE['-X']     # Review 1 J5: plate 16 x 3.6, stencil cap 1.8 bold
    a.add(bm_flat_polys([rect(-0.08, -0.018, 0.08, 0.018)], 0.002), 'Starlight', mat=PL)
    tri = [(-0.068 + 0.011 * math.cos(math.radians(90 + 120 * k)), -0.002 + 0.011 * math.sin(math.radians(90 + 120 * k)))
           for k in range(3)]
    a.add(bm_flat_polys([tri], 0.004), 'HazardRed', mat=PL)
    # one line at a true 1.8 cap is ~20 cm wide: condense it across (stencil letters) instead of shrinking the cap
    tw = 0.132
    nat = bm_text('TETHERED USE ONLY', 0.018, res=1, bold=0.0006)
    w_ = max(v.co.x for v in nat.verts) - min(v.co.x for v in nat.verts)
    nat.free()
    k_ = min(1.0, tw / w_)
    text(a, 'TETHERED USE ONLY', 0.018, 'Ink', PL @ T(0.011, 0, 0) @ Matrix.Diagonal((k_, 1, 1, 1)), 0, 0, 0.004, res=1,
         bold=0.0006)
    print(f'GJ STENCIL TETHERED USE ONLY: cap 1.8 cm, natural width {w_ * 100:.1f} cm, condensed x{k_:.2f} to {w_ * k_ * 100:.1f}')


def build_backpack(a, F, player=False, stowed=False):
    """The Gibby Jets (F6e-3): chrome rocket bottles with orange fins, an orange scooter cowl over the lower half with a
    teal lip, the GIBBY JETS decal and TETHERED USE ONLY plate, eight chrome nozzle bells (four corners, two shoulder
    outriggers, two bottle tails); the frame, player stripes, rescue handle, number strap and beacon saddle as before.
    stowed (the locker suit): no shoulder outriggers or forward nozzles (they fold away), so it fits its bay."""
    a.add(bm_box(0.08, 0.38, 0.52, 0.012, 1), 'PanelSlate', mat=F @ T(-0.04, 0, 0), sil='pack')
    for sy in (-1, 1):                   # the player stripe (F6d: slot PlayerColour on SM_Suit_Backpack)
        a.add(bm_box(0.06, 0.004, 0.48), 'ShuttleOrange' if player else 'CabinTeal', mat=F @ T(-0.04, sy * 0.1915, 0),
              mat_index=1 if player else 0)
        a.add(bm_capsule(0.09, 0.48, 16), 'ChromeTrim', mat=F @ T(-0.17, sy * 0.10, 0), sil='pack', smooth_angle=50)
        for az in ((90, 210, 330) if sy > 0 else (270, 150, 30)):  # three swept fins at each bottle's foot
            c, s_ = math.cos(math.radians(az)), math.sin(math.radians(az))
            fin = [(0.062, -0.195), (0.064, -0.255), (0.115, -0.300), (0.115, -0.262)]
            bm = bm_extrude(ccw(fin), -0.004, 0.004)
            a.add(bm, 'ShuttleOrange', mat=F @ T(-0.17, sy * 0.10, 0) @ R(0, 0, az) @ R(90, 0, 0), sil='pack')
    # the cowl: the back half of a power-4 superellipse behind the frame, Z -22.5..-0.5, a teal lip 3 tall at its foot
    half = [(gj_cowl_x(GJ_B * math.cos(math.radians(g))), GJ_B * math.cos(math.radians(g))) for g in range(0, 181, 10)]
    a.add(bm_extrude(ccw(half), GJ_Z0 + 0.028, GJ_Z1, cham=0.008), 'ShuttleOrange', mat=F, sil='pack', smooth_angle=40)
    lip = [(GJ_X0 - (GJ_X0 - x) * 1.02, y * 1.02) for x, y in half]
    a.add(bm_extrude(ccw(lip), GJ_Z0, GJ_Z0 + 0.030), 'CabinTeal', mat=F, sil='pack', smooth_angle=40)
    _gj_decal(a, F)
    # the nozzles: a slate stub and a chrome bell (throat r 1.6, r 2.5 at the lip, flared to 2.8) along the gas direction
    for nm, base, d, up in gj_nozzles():
        if stowed and nm.startswith('Jet_Fwd'):
            continue
        mb = F @ sock_xz(base, up.cross(d) if abs(up.dot(d)) < 0.9 else Vector((0, 1, 0)), d)
        a.add(lathe_wind([(0.015, -0.004), (0.015, GJ_STUB)], 6), 'PanelSlate', mat=mb)        # open stub (its root
        a.add(lathe_wind([(0.016, GJ_STUB), (0.025, GJ_STUB + 0.034), (0.028, GJ_STUB + GJ_BELL)], 8), 'ChromeTrim',
              mat=mb, smooth_angle=50)                                                          # sinks in the pack)
    for sy in (-1, 1):                   # the shoulder outriggers, 15 deg down, to the forward nozzles
        tip = Vector((-0.045, 0.27 * sy, 0.17))
        m, L_ = along(Vector((-0.04, 0.175 * sy, 0.195)), tip)
        if not stowed:
            a.add(lathe_wind([(0.015, -L_ / 2), (0.015, L_ / 2)], 6), 'PanelSlate', mat=F @ m)
        a.add(bm_box(0.03, 0.02, 0.02), 'PanelSlate', mat=F @ T(-0.09, 0.185 * sy, 0.252))      # the up nozzle's mount
    a.add(bm_cyl(0.02, 0.22, 8), 'HiVisYellow', mat=F @ T(-0.04, 0, 0.31) @ R(90, 0, 0), sil='pack')
    for sy in (-1, 1):
        a.add(bm_cyl(0.012, 0.05, 6), 'HiVisYellow', mat=F @ T(-0.04, sy * 0.09, 0.285))
    a.add(bm_box(0.012, 0.26, 0.18), 'PanelSlate', mat=F @ T(-0.268, 0, 0.08))           # number strap across the bottles
    a.add(bm_disc(0.085, 16), 'HullCream', mat=F @ T(-0.2745, 0, 0.08) @ R(0, -90, 0))
    a.add(bm_box(0.08, 0.12, 0.014), 'PanelSlate', mat=F @ T(-0.17, 0, 0.243))           # beacon saddle on the bottle tops


def _eva_suit_parts():
    he = Tool('SM_Suit_Helmet', 'Bubble helmet: egg 40 W x 46 H x 42 D (24 x 12) on MATERIAL SLOT 1 (M_Windshield_Glass: body vertex alpha 0, two curved glint strips upper left at vertex alpha 1), Hull Cream neck ring r 21 x 6 at the base, Hull Cream radio ear discs r 7 x 3 with chrome rims and antenna stubs; the crest ridge over the top (F6d rebuild, EVA_Brief section 22) 5 wide x 1.5 proud: the middle 3 on MATERIAL SLOT PlayerColour (slot 2), a 1 cm edge each side on SLOT PlayerTrim (slot 3). Pivot = the egg centre (attach at the mannequin\'s HelmetSocket on `head`), +X forward, +Z up. Sockets Number_L, Number_R (ear disc faces, +X out: SM_Suit_EarNumber_1 / _2). No collision; owner-no-see.', nocol=True)
    he.mats = [MAT, MAT_GLASS, MAT_PC, MAT_PT]
    he.also = ('F6d',)
    build_helmet(he, Matrix.Identity(4), player=True)
    for nm, sy in (('Number_L', 1), ('Number_R', -1)):
        he.socket(nm, mat=m_on((0, sy * (HELMET_EGG[1] + 0.0255), 0), (0, sy, 0), (0, 0, 1)))
    bp = Tool('SM_Suit_Backpack', 'The Gibby Jets backpack (F6e-3, Docs/Art/Brief_F6e_GibbyJets.md; it replaced the twin-tank pack, same name, pivot and sockets): slate back frame 38 W x 52 H x 8 with the player stripe side edges, two chrome rocket bottles r 9 x 48 with three orange swept fins each at the foot, an orange scooter cowl (40 W x 22 H, 6 past the bottles) over the lower half with a Cabin Teal lip, the GIBBY JETS decal (cream oval, a cream rocket ridden by the G badge, GIBBY JETS / Go Further, Faster, Free-er!) and the TETHERED USE ONLY plate on its back, eight chrome nozzle bells on slate stubs (two at the cowl\'s lower back corners canted 45 deg out, two on shoulder outriggers pointing forward canted 45 deg out, two up at the frame\'s top outer corners, two down at the bottle tails), the Hi-Vis rescue handle across the top, slate strap with a cream number disc across the bottles, slate beacon saddle on the bottle tops. The frame\'s side edges (the player stripe) on MATERIAL SLOT PlayerColour (slot 1). Pivot = the frame\'s front face centre (attach at BackpackSocket on spine_05, on the back), +X forward, +Z up. Sockets TetherPoint (between the bottles at the top, +X backward), Beacon, Puff (under the cowl between the bottle tails, +X backward), Grab (rescue handle), Number (the strap disc, +X backward: SM_Suit_Number_1 / _2), Jet_Aft_L/R, Jet_Fwd_L/R, Jet_Up_L/R, Jet_Down_L/R (each nozzle\'s mouth centre, +X = the way the gas leaves; L = the wearer\'s left = UE -Y). No collision; owner-no-see.', nocol=True)
    bp.mats = [MAT, MAT_PC]
    bp.also = ('F6d', 'F6e')
    build_backpack(bp, Matrix.Identity(4), player=True)
    bp.socket('TetherPoint', mat=m_on((-0.17, 0, 0.17), (-1, 0, 0), (0, 0, 1)))
    bp.socket('Beacon', (-0.17, 0, 0.25))
    bp.socket('Puff', mat=m_on((-0.17, 0, -0.30), (-1, 0, 0), (0, 0, 1)))
    bp.socket('Grab', (-0.04, 0, 0.31))
    bp.socket('Number', mat=m_on((-0.2755, 0, 0.08), (-1, 0, 0), (0, 0, 1)))
    for nm, base, d, up in gj_nozzles():              # F6e-3: +X = the gas direction, on the bell's mouth centre
        bp.socket(nm, mat=sock_xz(gj_mouth(base, d), d, up))
    for st, sw in (('Off', 'Ink'), ('On', 'HazardRed_Glow')):
        bc = Asset(f'SM_Suit_Beacon_{st}', f'Suit beacon, {"lit: Hazard Red glow on MI_Palette_Lamp (1 Hz 0.7 / 0.3 while adrift)" if st == "On" else "off: Ink (a dead bulb)"}: triangular prism lens side 7, 5 deep, pointing up, on a slate base. Pivot at the backpack socket Beacon, +X forward, +Z up. No collision.', nocol=True)
        bc.add(bm_box(0.06, 0.08, 0.012), 'PanelSlate', (0, 0, 0.006))
        bc.add(bm_profile_y([(-0.035, 0.012), (0.035, 0.012), (0.0, 0.0726)], -0.025, 0.025), sw, mat=R(0, 0, 90))
    cb = Asset('SM_Suit_ChestBox', 'Chest control box: Hull Cream box 24 W x 16 H x 9 D, bevel 2, tilted 20 deg so its top faces the wearer, the edge band (player stripe) on MATERIAL SLOT PlayerColour (slot 1, F6d), two big chrome knobs r 2.5 on the front, the lamp seat on top. Pivot = the back face centre (attach at ChestSocket on spine_05, front), +X forward, +Z up. Socket Lamp (top centre, +X out of the top). No collision; owner-no-see.', nocol=True)
    cb.mats = [MAT, MAT_PC]
    cb.also = ('F6d',)
    TB_ = R(0, -20, 0)
    cb.add(bm_box(0.09, 0.24, 0.16, 0.02, 2), 'HullCream', mat=TB_ @ T(0.045, 0, 0))
    cb.add(bm_wall(rrect(0.164, 0.244, 0.022, 2), -0.012, 0.012), 'ShuttleOrange', mat=TB_ @ T(0.045, 0, 0) @ R(0, 90, 0),
           mat_index=1)
    for sy in (-1, 1):
        cb.add(lathe_wind([(0.025, 0.0), (0.025, 0.015), (0.018, 0.022), (0.0, 0.022)], 12), 'ChromeTrim',
               mat=TB_ @ T(0.09, sy * 0.06, -0.02) @ R(0, 90, 0), smooth_angle=50)
    cb.socket('Lamp', mat=TB_ @ m_on((0.045, 0, 0.08), (0, 0, 1), (-1, 0, 0)))
    for st, sw in (('Off', 'PanelSlate'), ('On', 'Starlight_Glow')):
        cl = Asset(f'SM_Suit_ChestLamp_{st}', f'Chest lamp, {"lit: Starlight glow on MI_Palette_Lamp (steady whenever suited)" if st == "On" else "off: Panel Slate"}: round lens r 3.5 in a chrome bezel r 4.5. Pivot at the chest box socket Lamp, +X out. No collision.', nocol=True)
        cl.add(lathe_wind([(0.045, 0.0), (0.045, 0.006), (0.035, 0.009)], 12), 'ChromeTrim', mat=R(0, 90, 0), smooth_angle=50)
        cl.add(lathe_wind([(0.035, 0.009), (0.0, 0.012)], 12), sw, mat=R(0, 90, 0))
    bl = Asset('SM_Suit_Belt', 'Utility belt: Cabin Teal band 6 tall round the waist (r 19 side to side, 17 front to back, 16 segments), chrome buckle 8 x 6 with a G badge r 2.2, three chrome clip loops (r 2) at the left hip, right hip and back. Pivot = the belt centre (attach at BeltSocket on pelvis), +X forward, +Z up. Sockets Clip_L, Clip_R, Clip_Back (the loops, +X down: the lanyard ends). No collision; owner-no-see.', nocol=True)
    out_ = [(0.17 * math.cos(math.radians(22.5 * k)), 0.19 * math.sin(math.radians(22.5 * k))) for k in range(16)]
    in_ = [(0.16 * math.cos(math.radians(22.5 * k)), 0.18 * math.sin(math.radians(22.5 * k))) for k in range(16)]
    bl.add(bm_rim(out_, in_, -0.03, 0.03), 'CabinTeal')
    bl.add(bm_box(0.012, 0.08, 0.06, 0.004, 1), 'ChromeTrim', (0.176, 0, 0))
    badge_lite(bl, 0.022, T(0.1825, 0, 0) @ FACE['+X'])
    for nm, pos, nrm in (('Clip_L', (0, 0.205, -0.035), (0, 1, 0)), ('Clip_R', (0, -0.205, -0.035), (0, -1, 0)),
                         ('Clip_Back', (-0.185, 0, -0.035), (-1, 0, 0))):
        tang = Vector(nrm).cross(Vector((0, 0, 1)))
        bl.add(bm_torus(0.02, 0.005, 10, 4), 'ChromeTrim', mat=m_on(Vector(pos) + Vector(nrm) * 0.0, tang, (0, 0, 1)) @ R(90, 0, 0))
        bl.socket(nm, mat=m_on(Vector(pos) + Vector((0, 0, -0.02)), (0, 0, -1), nrm))
    for k in (1, 2):
        nm_ = Asset(f'SM_Suit_Number_{k}', f'Suit number {k} for the backpack strap disc: Ink digit cap 14, flat, facing +X. Pivot = its centre (backpack socket Number). No collision.', nocol=True)
        text(nm_, str(k), 0.14, 'Ink', FACE['+X'], 0, 0, 0.0005, res=1)
        en = Asset(f'SM_Suit_EarNumber_{k}', f'Suit number {k} for the helmet ear discs: Ink digit cap 5, flat, facing +X. Pivot = its centre (helmet sockets Number_L / Number_R). No collision.', nocol=True)
        text(en, str(k), 0.05, 'Ink', FACE['+X'], 0, 0, 0.0005, res=1)


# ================================================================ 6. suit locker and tether reels
LK_BAY = 0.2675                          # bay centres at X -+26.75 (1 aft, 2 fore)
LK_HOME_Z = 0.64


def suit_on_hook_frames():
    """Home pose (locker suit frame = Home_Suit socket, locker axes: front = -Y): helmet facing out, backpack hung with
    its tanks out."""
    return T(0, -0.24, 0.24) @ R(0, 0, -90), T(0, -0.02, -0.29) @ R(0, 0, 90)


REEL_DIAL_TILT = 40.0                     # the dial face's elevation above horizontal (the plate is 90 - this from horizontal)
REEL_DIAL_PC = Vector((0.15, 0.0, 0.33))  # the dial plate's centre (mid-thickness) in the reel body frame


def _reel_dial(a, F):
    """The reel LINE dial (Review 2) on frame F (z out of the face, x = 12 o'clock): a chrome bezel r 10.5 sunk 0.6 into
    the plate, a cream face r 9, the green (0-20 % line out) and red (88-100 %) bands 2.0 deep with their Ink dot /
    triangle, five Ink ticks 0.8 x 2.5 at quarters, LINE cap 2.0 under the hub. No numerals. Returns the needle frame."""
    rb_, rf = 0.105, 0.09
    a.add(lathe_wind([(rb_, -0.006), (rb_, 0.010), (rf, 0.010), (rf, 0.008)], 20), 'ChromeTrim', mat=F, sil='dial', smooth_angle=50)
    a.add(bm_disc(rf, 20), 'HullCream', mat=F @ T(0, 0, 0.008))
    r0, r1 = 0.066, 0.086                                      # the bands, 2.0 deep
    for v0, v1, sw, shape in ((0.8, 1.0, 'GoGreen', 'dot'), (0.0, 0.12, 'HazardRed', 'tri')):
        a.add(bm_flat_tri([flat_sector(r0, r1, dial_angle(v0), dial_angle(v1), max(2, int(round(14 * (v1 - v0)))))], 0.0083), sw, mat=F)
        am = math.radians(dial_angle((v0 + v1) / 2))
        poly = ngon(0.0055, 8) if shape == 'dot' else ngon(0.008, 3, rot=math.degrees(am))
        a.add(bm_flat_polys([poly]), 'Ink', mat=F @ T(0.076 * math.cos(am), 0.076 * math.sin(am), 0.0088))
    a.add(bm_flat_polys([rot2(rect(0.0385, -0.004, 0.0635, 0.004), dial_angle(k / 4)) for k in range(5)], 0.0084), 'Ink', mat=F)
    text(a, 'LINE', 0.020, 'Ink', F @ T(0, 0, 0.0084) @ R(0, 0, -90), 0, -0.058, 0.0, max_w=0.075, res=1)
    return F @ T(0, 0, 0.0095)


def _eva_locker_and_reels():
    hs = Tool('SM_SuitLocker_Suit', 'A suit at home in its bay: the real SM_Suit_Helmet (glass on MATERIAL SLOT 1, glints) facing out on a chrome hook, above the real SM_Suit_Backpack (F6e-3: the Gibby Jets, stowed: the shoulder outriggers and forward nozzles folded away, so it fits its bay) hung with its bottles out (merged). Pivot at the bay\'s Home_Suit_n socket (locker axes). Shown while the suit is in the locker, hidden while worn. No collision.', nocol=True)
    hs.mats = [MAT, MAT_GLASS]
    hs.also = ('F6e',)                   # F6e-3: it carries the Gibby Jets backpack
    FH, FB = suit_on_hook_frames()
    build_helmet(hs, FH)
    build_backpack(hs, FB, stowed=True)
    hs.add(bm_cyl(0.012, 0.24, 8), 'ChromeTrim', mat=T(0, -0.13, 0.03) @ R(90, 0, 0))
    hs.add(bm_cyl(0.012, 0.05, 8), 'ChromeTrim', (0, -0.245, 0.045))

    lk = Asset('SM_SuitLocker', 'Suit locker (bay -700, port, floor-standing): a 60s display cabinet 110 W x 45 D x 135 H, walnut sides and top (front corners r 8, 2 cm chamfer) and plinth, slate back and divider, two open bays with filled Hull Cream halos of the helmet-over-backpack home pose (1.2 cm bigger), bay numbers 1 (aft) / 2 (fore) on cream discs, Hi-Vis pull bars across each bay front at Z 70, cream header SPACE SUITS / ONE SIZE FITS ALL ALIENS.*, *MOST small print on the fore side, taped WINDOW BEHIND LOCKER. card on the top against the wall, slate reel mounts 30 x 30 on both end faces (Z 90), chrome line conduits from both reels along the top into the wall at AF X +130, Z 160. Pivot = floor level on the wall face at the cabinet centre (AF X +210), +X toward the nose, front toward the hold (-Y here), +Z up. Sockets Home_Suit_1, Home_Suit_2 (bay back centres: SM_SuitLocker_Suit), UsePoint_1, UsePoint_2 (pull bars, +X toward the hold), Reel_Aft, Reel_Fore (mount faces, +X along the reel axle away from the cabinet). One UCX box.')
    lk.also = ('F6e',)                   # F6e-3: its bay halos follow the Gibby Jets backpack's outline
    FY = R(90, 0, 0)                     # drawing (x, y) -> (X, Z), drawing z -> -Y
    lk.add(bm_box(1.04, 0.015, 1.27), 'PanelSlate', (0, -0.0075, 0.635))     # inside the walnut (no shared faces: Review 1 item 7)
    # walnut sides and top as three convex pieces (one concave U cap triangulates across the opening)
    TOP = [(-0.55, 1.27)] + arc_pts(-0.47, 1.27, 0.08, 180, 90, 3)[1:] + arc_pts(0.47, 1.27, 0.08, 90, 0, 3)
    for poly in (rect(-0.55, 0.0, -0.52, 1.27), rect(0.52, 0.0, 0.55, 1.27), TOP):
        lk.add(bm_extrude(poly, 0.0, 0.45, cham=0.006, back=False), 'WalnutVeneer', mat=FY, smooth_angle=50)
    lk.add(bm_box(1.04, 0.43, 0.06), 'WalnutVeneer', (0, -0.235, 0.03))
    lk.add(bm_box(0.03, 0.425, 1.21), 'PanelSlate', (0, -0.2275, 0.665))
    # halos from the suit-on-hook silhouette, seen from the front
    sil = [hull2d([(p.x, p.z) for p in pts]) for g, pts in hs.groups.items()]
    for sx in (-1, 1):
        cx = sx * LK_BAY
        halo(lk, [[(x + cx, z + LK_HOME_Z) for x, z in p] for p in sil], 0.016, frame=FY, grow=0.012,
             clip_rect=rect(cx - 0.235, 0.065, cx + 0.235, 1.265))
    for k, sx in ((1, -1), (2, 1)):
        F = T(sx * LK_BAY, -0.0165, 1.18) @ FACE['-Y']
        lk.add(bm_flat_polys([ngon(0.08, 16)], 0.0), 'HullCream', mat=F)
        text(lk, str(k), 0.14, 'Ink', F, 0, 0, 0.0005, res=1)
    for sx in (-1, 1):
        lk.add(bm_cyl(0.02, 0.30, 8), 'HiVisYellow', mat=T(sx * LK_BAY, -0.47, 0.70) @ R(0, 90, 0))
        for px in (-0.14, 0.14):
            lk.add(bm_box(0.012, 0.03, 0.03), 'PanelSlate', (sx * LK_BAY + px, -0.455, 0.70))
    HF_ = T(0, -0.4505, 1.42) @ FACE['-Y']
    lk.add(bm_box(1.00, 0.01, 0.14), 'HullCream', (0, -0.445, 1.42))
    text(lk, 'SPACE SUITS', 0.06, 'Ink', HF_, 0, 0.025, 0, max_w=0.9, res=1)
    text(lk, 'ONE SIZE FITS ALL ALIENS.*', 0.014, 'Ink', HF_, 0, -0.035, 0, max_w=0.9, res=1)
    text(lk, '*MOST', 0.010, 'Ink', T(0.5505, -0.40, 0.08) @ FACE['+X'], 0, 0, 0, res=1)
    CF = T(0, -0.012, 1.405) @ R(-10, 0, 0) @ FACE['-Y']
    lk.add(bm_flat_polys([rect(-0.11, -0.045, 0.11, 0.045)], 0.0), 'HullCream', mat=CF)
    text(lk, 'WINDOW BEHIND LOCKER.', 0.012, 'Ink', CF, 0, 0.012, 0.0005, max_w=0.20, res=1)
    text(lk, 'VIEW AVAILABLE ON REQUEST.', 0.012, 'Ink', CF, 0, -0.014, 0.0005, max_w=0.20, res=1)
    for cx_, g in ((-0.105, 20), (0.105, -20)):
        lk.add(bm_flat_polys([rot2(rect(-0.008, -0.02, 0.008, 0.02), g, cx_, 0.0)], 0.001), 'Regolith', mat=CF)
    for sx in (-1, 1):
        lk.add(bm_box(0.02, 0.30, 0.30, 0.005, 1), 'PanelSlate', (sx * 0.56, -0.225, 0.90))
    for sx in (1, -1):                   # conduits: from each reel's fairlead up, along the top back, into the wall
        fx = sx * 0.69
        pts = [(fx, -0.105, 1.14), (fx, -0.105, 1.40), (sx * 0.50, -0.06 + 0.02 * sx, 1.375), (-0.60, -0.06 + 0.02 * sx, 1.375),
               (-0.76, -0.03, 1.52), (-0.80, 0.0, 1.60)]
        lk.add(tube3d(pts, 0.015, 6), 'ChromeTrim', smooth_angle=60)
    for k, sx in ((1, -1), (2, 1)):
        lk.socket(f'Home_Suit_{k}', (sx * LK_BAY, -0.015, LK_HOME_Z))
        lk.socket(f'UsePoint_{k}', mat=m_on((sx * LK_BAY, -0.47, 0.70), (0, -1, 0), (0, 0, 1)))
    lk.socket('Reel_Aft', (-0.57, -0.225, 0.90), (0, 0, 180))
    lk.socket('Reel_Fore', (0.57, -0.225, 0.90))
    lk.col((1.14, 0.45, 1.35), (0, -0.225, 0.675))
    EVA['suit_hook'] = hs

    # ---- reels: two bodies (the dial, lever and labels face the hold from both ends; a mirrored placement would mirror
    # their text), one drum, crank, lever, needle and number plate set
    for nm, Hs, rk in (('SM_TetherReel_Body', -1, 2), ('SM_TetherReel_Body_Aft', 1, 1)):
        rb = Tool(nm, f'Tether reel body ({"fore end of the locker: reel 2" if rk == 2 else "aft end of the locker: reel 1"}; the two bodies are mirror twins so the dial, lever and labels face the hold from both ends): slate mount bracket, slate axle housing, two chrome flanges r 22 x 1.5 at X 2 and X 22, slate bridge over the top with the dial plate 32 W x 24 H x 1.2 tilted toward the operator (+X): 50 deg up from horizontal, top edge toward the wall (at least 6.8 off it), face pointing 40 deg above horizontal (cabin refit Review 2; was a 30 deg sideways lean). LINE dial r 9 / chrome bezel r 10.5 (no numerals: a fraction gauge): green 0-20 % line out with an Ink dot, red 88-100 % with an Ink triangle, both 2.0 deep, five Ink ticks 0.8 x 2.5 at quarters, LINE cap 2.0; a cream REEL label with the number plate seat on the reader\'s left of the dial; a chrome fairlead ring r 3 at the top back, out at Y +-20 on a slate arm so the line clears the plate, the LOCK lever block with its FREE (top) / LOCK (bottom) plate. Pivot = the axle centre at the mount face (locker socket {"Reel_Fore" if rk == 2 else "Reel_Aft"}), +X along the axle away from the locker, +Z up. Sockets Needle (+Z out of the dial, +X = 12 o\'clock), Crank (the hub, +X along the axle), Lever (the lever pivot: lever +X at rest, pitch +40 = FREE, -40 = LOCK), LineExit (the fairlead, +X up the line), UsePoint_Crank, UsePoint_Lever, Number (SM_TetherReel_Number_{rk}). The drum attaches at the pivot. One UCX box round the flanges.')
        rb.add(bm_box(0.015, 0.24, 0.39, 0.004, 1), 'PanelSlate', (0.0075, 0, 0.075))
        rb.add(bm_cyl(0.04, 0.22, 12), 'PanelSlate', mat=T(0.125, 0, 0) @ R(0, 90, 0))
        for x_ in (0.0275, 0.2125):
            rb.add(bm_cyl(0.22, 0.015, 20), 'ChromeTrim', mat=T(x_, 0, 0) @ R(0, 90, 0))
        rb.add(bm_box(0.24, 0.10, 0.03, 0.005, 1), 'PanelSlate', (0.12, 0, 0.25))
        # Review 2: the plate leans toward the operator standing out along +X (eye 165, 70 out; the dial centre Z +33
        # over the axle, about 15 out): 50 deg up from horizontal, the face 40 deg above horizontal, straight at the eye
        tl = math.radians(REEL_DIAL_TILT)
        nz = Vector((math.cos(tl), 0, math.sin(tl)))   # out of the face: toward +X and up
        xd = Vector((-math.sin(tl), 0, math.cos(tl)))  # up the plate (12 o'clock), its top edge toward the wall
        yd = nz.cross(xd)                              # = -Y: the reader's left
        pc = REEL_DIAL_PC
        PL = sock_xz(pc, xd, nz)
        rb.add(bm_box(0.24, 0.32, 0.012, 0.003, 1), 'PanelSlate', mat=PL)          # 24 up the plate x 32 across
        rb.add(bm_box(0.03, 0.06, 0.07), 'PanelSlate', (pc.x, 0, 0.295))          # the stem from the bridge
        Fd = sock_xz(pc + nz * 0.006 - yd * 0.04, xd, nz)
        ndl = _reel_dial(rb, Fd)
        rb.socket('Needle', mat=ndl)
        TXT = Matrix((-yd, xd, nz)).transposed().to_4x4()        # reader's right, up the face, out
        TXT.translation = pc + nz * 0.0065 + yd * 0.115
        rb.add(bm_flat_polys([rect(-0.03, -0.055, 0.03, 0.035)], 0.0), 'HullCream', mat=TXT)
        text(rb, 'REEL', 0.015, 'Ink', TXT, 0, 0.018, 0.0005, max_w=0.05, res=1)
        rb.socket('Number', mat=sock_xz(TXT @ Vector((0, -0.022, 0.0012)), nz, xd))
        rb.add(bm_torus(0.03, 0.006, 12, 4), 'ChromeTrim', (0.12, -Hs * 0.20, 0.24))      # out past the plate's edge (Y 16)
        rb.add(bm_box(0.03, 0.13, 0.02, 0.003, 1), 'PanelSlate', (0.12, -Hs * 0.115, 0.25))   # its arm from the bridge
        rb.socket('LineExit', mat=m_on((0.12, -Hs * 0.20, 0.245), (0, 0, 1), (0, -Hs, 0)))
        rb.add(bm_box(0.10, 0.04, 0.065), 'PanelSlate', (0.12, Hs * 0.07, 0.2025))
        LF = T(0.12, Hs * 0.0905, 0.205) @ (FACE['-Y'] if Hs < 0 else FACE['+Y'])
        rb.add(bm_flat_polys([rect(-0.048, -0.03, 0.016, 0.03)], 0.0), 'HullCream', mat=LF)
        text(rb, 'FREE', 0.014, 'Ink', LF, -0.016, 0.014, 0.0005, max_w=0.058, res=1)
        text(rb, 'LOCK', 0.014, 'Ink', LF, -0.016, -0.014, 0.0005, max_w=0.058, res=1)
        lx = 0.12 + (0.033 if Hs < 0 else -0.033)   # the lever beside its plate, on the reader's right
        rb.add(bm_cyl(0.016, 0.006, 10), 'PanelSlate', mat=T(lx, Hs * 0.093, 0.205) @ R(90, 0, 0))
        rb.socket('Lever', mat=m_on((lx, Hs * 0.096, 0.205), (0, Hs, 0), (0, 0, 1)))
        rb.socket('UsePoint_Lever', mat=m_on((lx, Hs * 0.256, 0.205), (0, Hs, 0), (0, 0, 1)))
        rb.socket('Crank', (0.24, 0, 0))
        rb.socket('UsePoint_Crank', (0.305, 0, -0.22))
        rb.col((0.25, 0.44, 0.53), (0.125, 0, 0.045))

    dr = Asset('SM_TetherReel_Drum', 'Tether reel drum: the wound line r 17 x 18 between the flanges as six twisted Shuttle Orange / Hull Cream bands (so turning reads), an Ink hub r 5 on the outer end. Pivot = the reel body pivot (attach at the same transform), spins about +X: one turn per 107 cm of line. No collision.', nocol=True)
    rings = []
    for i, x_ in enumerate((0.035, 0.125, 0.205)):
        tw = math.radians(30 * i)
        rings.append([Vector((x_, 0.17 * math.cos(2 * math.pi * k / 24 + tw), 0.17 * math.sin(2 * math.pi * k / 24 + tw))) for k in range(24)])
    for k in range(24):
        q = [[rings[i][k], rings[i][(k + 1) % 24], rings[i + 1][(k + 1) % 24], rings[i + 1][k]] for i in range(2)]
        dr.add(orient(bm_tris(q), lambda c: Vector((0, c.y, c.z))), 'ShuttleOrange' if (k // 4) % 2 == 0 else 'HullCream',
               mat=Matrix.Identity(4))
    dr.add(bm_disc(0.05, 12), 'Ink', mat=T(0.2215, 0, 0) @ R(0, 90, 0))
    ck = Asset('SM_TetherReel_Crank', 'Reel crank: slate arm 22 long from the hub (resting down), Hi-Vis knob r 2.5 x 9 along +X at its end (1.5x). Pivot = the hub (body socket Crank), spins about +X while cranked (one turn per 0.7 s). No collision.', nocol=True)
    ck.add(bm_cyl(0.022, 0.02, 10), 'PanelSlate', mat=T(0.01, 0, 0) @ R(0, 90, 0))
    ck.add(bm_box(0.015, 0.03, 0.235, 0.004, 1), 'PanelSlate', (0.0125, 0, -0.105))
    ck.add(bm_capsule(0.025, 0.10, 10), 'HiVisYellow', mat=T(0.065, 0, -0.22) @ R(0, 90, 0))
    lv = Asset('SM_TetherReel_Lever', 'Reel LOCK lever: slate arm 16 long along +X, Hi-Vis ball grip r 3, slate pivot boss. Pivot = the lever base (body socket Lever); pitch about its +Y: +40 deg = FREE (up), -40 deg = LOCK (down), 0.15 s throw. No collision.', nocol=True)
    lv.add(bm_cyl(0.008, 0.16, 6), 'PanelSlate', mat=T(0.08, 0, 0) @ R(0, 90, 0))
    lv.add(bm_cyl(0.013, 0.02, 10), 'PanelSlate', mat=R(90, 0, 0))
    lv.add(bm_sphere(0.03, 8, 6), 'HiVisYellow', (0.16, 0, 0))
    nd = Asset('SM_TetherReel_Needle', 'Reel LINE dial needle (cabin refit Review 2): tapered Ink blade 7 cm along local +X (12 o\'clock at rotation 0), a Chrome hub cap r 1.2. Pivot at the hub (the body\'s Needle socket); angle = 135 - 270 x value, value = 1 - line out / line length (UE yaw -135 + 270 x value: green at home, red at the end of the line; the tether reels and the LIFE RING reel). No collision.', nocol=True)
    nd.add(bm_prism([(0.0, -0.0035), (0.07, -0.0009), (0.07, 0.0009), (0.0, 0.0035)], 0.0, 0.0015), 'Ink')
    nd.add(bm_outward(bm_lathe_open([(0.012, 0.0), (0.012, 0.0025), (0.006, 0.0038), (0.0, 0.004)], 10), (0, 0, 0.0005)), 'ChromeTrim')
    for k in (1, 2):
        np_ = Asset(f'SM_TetherReel_Number_{k}', f'Number plate {k} (Ink on cream, cap 4): reels and D-rings. Pivot = the plate centre, +X out of the face, +Z up. No collision.', nocol=True)
        np_.add(bm_flat_polys([rect(-0.025, -0.03, 0.025, 0.03)], 0.0), 'HullCream', mat=FACE['+X'])
        text(np_, str(k), 0.04, 'Ink', FACE['+X'], 0, 0, 0.0006, res=1)


# ================================================================ 7. D-ring, tether segment, hook
def _eva_dring_tether():
    dg = Asset('SM_Airlock_DRing', 'Tether D-ring (two on the room fore wall by the hatch): chrome base plate r 8 x 1.5 with four Ink screws, chrome gland ring r 3 above it where the line comes out of the wall, Hi-Vis D-ring (rod r 1.6, 14 wide, 12 tall) hinged at the plate and hanging down. The CLIP ON / THE TETHER IS NOT OPTIONAL. card is baked into SM_Airlock_Room beside the pair. Pivot = the base plate centre on the wall, +X out of the wall, +Z up. Sockets Ring (the D\'s bottom bar, +X down: SM_Tether_Hook), UsePoint, Number (beside the plate, +X out: SM_TetherReel_Number_n). No collision.', nocol=True)
    dg.add(lathe_wind([(0.08, 0.0), (0.08, 0.01), (0.07, 0.015), (0.0, 0.015)], 10), 'ChromeTrim', mat=R(0, 90, 0), smooth_angle=50)
    for sy in (-1, 1):
        for sz in (-1, 1):
            dg.add(bm_disc(0.006, 6), 'Ink', mat=T(0.0155, sy * 0.05, sz * 0.05) @ R(0, 90, 0))
    dg.add(bm_torus(0.03, 0.008, 8, 3), 'ChromeTrim', mat=T(0.02, 0, 0.05) @ R(0, 90, 0))
    pts = [(0.025, -0.07, -0.01), (0.025, 0.07, -0.01)] + [(0.025, 0.07 * math.cos(math.radians(a_)), -0.01 - 0.12 * math.sin(math.radians(a_)))
                                                          for a_ in (20, 50, 90, 130, 160)] + [(0.025, -0.07, -0.01)]
    dg.add(tube3d(pts, 0.016, 6), 'HiVisYellow', smooth_angle=60)
    for sy in (-1, 1):
        dg.add(bm_box(0.02, 0.025, 0.02), 'ChromeTrim', (0.018, sy * 0.05, -0.01))
    dg.socket('Ring', mat=m_on((0.025, 0, -0.13), (0, 0, -1), (1, 0, 0)))
    dg.socket('UsePoint', (0.04, 0, -0.07))
    dg.socket('Number', (0.0155, 0.115, -0.04))
    ts = Asset('SM_Tether_Segment', 'Tether segment: one metre along +X, 10-sided tube r 2.0 (1.5x, reads at 15 m), the two-tone twist as stepped halves turning 72 deg every 25 cm (a smooth spiral needs about ten times the 80-tri budget; it reads as the same dashed line). F6d: the colour halves on MATERIAL SLOT PlayerColour (slot 0), the pair halves on SLOT TetherPair (slot 1): Shuttle Orange / Hull Cream as built by default. Pivot at the start (UHoseTetherComponent, EHoseMeshAxis::X). Open ends. No collision.', nocol=True)
    ts.mats = [MAT_PC, MAT_TP]
    ts.also = ('F6d',)
    for i in range(4):
        rows = [[Vector((x_, 0.02 * math.cos(2 * math.pi * k / 10), 0.02 * math.sin(2 * math.pi * k / 10))) for k in range(10)]
                for x_ in (0.25 * i, 0.25 * (i + 1))]
        for k in range(10):
            q = [rows[0][k], rows[0][(k + 1) % 10], rows[1][(k + 1) % 10], rows[1][k]]
            pc_ = (k + 2 * i) % 10 < 5
            ts.add(orient(bm_tris([q]), lambda c: Vector((0, c.y, c.z))),
                   'ShuttleOrange' if pc_ else 'HullCream', mat=Matrix.Identity(4), smooth_angle=60, mat_index=0 if pc_ else 1)
    hk = Asset('SM_Tether_Hook', 'Tether snap hook (carabiner): chrome oval 12 long with an Ink gate, an orange-and-cream boot where it meets the line. Pivot at the hook\'s eye (where the line attaches), +X along the hook. At the D-ring\'s Ring socket while clipped and at the backpack\'s TetherPoint. No collision.', nocol=True)
    hk.add(bm_cyl(0.012, 0.015, 6), 'ShuttleOrange', mat=T(-0.0225, 0, 0) @ R(0, 90, 0))
    hk.add(bm_cyl(0.012, 0.015, 6), 'HullCream', mat=T(-0.0075, 0, 0) @ R(0, 90, 0))
    ov = [(0.0, 0.0, 0.0), (0.02, 0, 0.018), (0.06, 0, 0.025), (0.10, 0, 0.02), (0.12, 0, 0.0), (0.105, 0, -0.018),
          (0.06, 0, -0.022), (0.03, 0, -0.016)]
    hk.add(tube3d(ov, 0.006, 5), 'ChromeTrim', smooth_angle=60)
    beam(hk, (0.03, 0, -0.016), (0.0, 0, 0.0), 0.008, 0.008, 'Ink')


# ================================================================ 9. grab rails (+X along the rail, +Z out of the hull)
RAIL_Z, RAIL_R = 0.125, 0.025


RAIL_SIDES, RAIL_TRACK_W, RAIL_BAND, RAIL_PITCH = 8, 0.16, 0.06, 0.25     # Review 1: 8 sides, track 16, bands every 25


def band_sections(L, phase=0.0):
    """Split 0..L into (x0, x1, is_band) with a 6 cm Cabin Teal band starting every 25 cm (at phase + 25 k)."""
    cuts, k = [], 0
    while phase + RAIL_PITCH * k < L - 1e-6:
        b0 = phase + RAIL_PITCH * k
        cuts.append((max(0.0, b0), min(L, b0 + RAIL_BAND), True))
        k += 1
    out, x = [], 0.0
    for b0, b1, _ in cuts:
        if b0 > x + 1e-6:
            out.append((x, b0, False))
        if b1 > b0 + 1e-6:
            out.append((b0, b1, True))
        x = b1
    if x < L - 1e-6:
        out.append((x, L, False))
    return out


def tube_path(a, pts, phase=0.0):
    """Hi-Vis 8-sided tube r 2.5 along a 3D polyline (asset coords), Cabin Teal bands every 25 cm of length."""
    P = [Vector(p) for p in pts]
    acc = [0.0]
    for p0, p1 in zip(P, P[1:]):
        acc.append(acc[-1] + (p1 - p0).length)

    def at(s_):
        for i in range(len(P) - 1):
            if s_ <= acc[i + 1] + 1e-9:
                t = (s_ - acc[i]) / max(acc[i + 1] - acc[i], 1e-9)
                return P[i].lerp(P[i + 1], t)
        return P[-1]
    for s0, s1, band in band_sections(acc[-1], phase):
        inner = [P[i] for i in range(len(P)) if s0 + 1e-6 < acc[i] < s1 - 1e-6]
        bm = tube3d([at(s0)] + inner + [at(s1)], RAIL_R, RAIL_SIDES)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if len(f.verts) == RAIL_SIDES], context='FACES_ONLY')   # no end caps
        a.add(bm, 'CabinTeal' if band else 'HiVisYellow', mat=Matrix.Identity(4), smooth_angle=60)


def rail_tube(a, L, standoffs=()):
    """Hi-Vis tube r 2.5 (8 sides, open ends) from X 0 to L at Z 12.5, Cabin Teal bands 6 wide every 25 cm (X 0-6,
    25-31, 50-56, 75-81: the 25 cm rhythm across joins, phased so a 1 m piece is 8 sections), the slate track 16 wide
    under it (one flat strip 2 mm proud), standoffs at the given X."""
    for x0, x1, band in band_sections(L):
        a.add(lathe_wind([(RAIL_R, x0), (RAIL_R, x1)], RAIL_SIDES), 'CabinTeal' if band else 'HiVisYellow',
              mat=T(0, 0, RAIL_Z) @ R(0, 90, 0), smooth_angle=60)
    a.add(bm_flat_polys([rect(0, -RAIL_TRACK_W / 2, L, RAIL_TRACK_W / 2)], 0.002), 'PanelSlate')
    for x_ in standoffs:
        standoff(a, x_)


def standoff(a, x_, y_=0.0, rz=0.0):
    # 28 tris (brief 90): one every 100 cm along every run (Review 1)
    a.add(bm_cyl(0.04, 0.008, 6), 'ChromeTrim', mat=T(x_, y_, 0.006) @ R(0, 0, rz))
    a.add(lathe_wind([(0.015, 0.010), (0.015, RAIL_Z)], 4), 'PanelSlate', mat=T(x_, y_, 0) @ R(0, 0, rz))


def _eva_rails():
    st = Asset('SM_GrabRail_Straight', 'Grab rail, straight 100: Hi-Vis tube r 2.5 (8 sides) X 0-100 at Z 12.5, Cabin Teal bands 6 wide every 25 cm (X 0-6, 25-31, 50-56, 75-81), one slate standoff on a chrome foot at X 0 (every 100 cm), slate track 16 wide 2 mm proud of the hull. Pivot on the hull under the rail axis at the start, +X along the rail, +Z out of the hull. No collision.', nocol=True)
    rail_tube(st, 1.0, (0.0,))
    tb = Asset('SM_GrabRail_Tube', 'Grab rail spline piece: the straight\'s tube, bands and track without standoffs, 1 m along +X (AGrabRail bends it as a spline mesh; SM_GrabRail_Standoff every 100 cm along the spline). Pivot as the straight. No collision.', nocol=True)
    rail_tube(tb, 1.0)
    so = Asset('SM_GrabRail_Standoff', 'Grab rail standoff (28 tris): slate four-sided post r 1.5 from the foot into the tube axis (Z 1-12.5) on a six-sided chrome foot r 4 x 0.8 (no saddle: the post meets the tube). Pivot on the hull under the rail axis, +X along the rail, +Z out. No collision; no LOD (max draw distance 2,500 cm, Review 1).', nocol=True)
    standoff(so, 0.0)
    c9 = Asset('SM_GrabRail_Corner90', 'Grab rail 90 deg corner in the hull plane: Hi-Vis 8-sided tube bent at r 25 (tube axis) from +X round to +Y, Cabin Teal bands every 25 cm of arc, one standoff at the middle of the bend, the 16 cm track following it. Pivot at the start (on the hull under the rail axis), +X along the rail at the start, +Z out; the other hand = scale Y -1 (no text). No collision.', nocol=True)
    arc = [Vector((0.25 * math.sin(math.radians(g)), 0.25 - 0.25 * math.cos(math.radians(g)), RAIL_Z)) for g in range(0, 91, 15)]
    tube_path(c9, [Vector((-0.02, 0, RAIL_Z))] + arc + [Vector((0.25, 0.27, RAIL_Z))])
    tw = RAIL_TRACK_W / 2
    tr = ([(-0.02, -tw)] + [((0.25 + tw) * math.sin(math.radians(g)), 0.25 - (0.25 + tw) * math.cos(math.radians(g))) for g in range(0, 91, 15)]
          + [(0.25 + tw, 0.27), (0.25 - tw, 0.27)]
          + [((0.25 - tw) * math.sin(math.radians(g)), 0.25 - (0.25 - tw) * math.cos(math.radians(g))) for g in range(90, -1, -15)]
          + [(-0.02, tw)])
    c9.add(bm_flat_tri([tr], 0.002), 'PanelSlate')
    mid = Vector((0.25 * math.sin(math.radians(45)), 0.25 - 0.25 * math.cos(math.radians(45)), 0))
    standoff(c9, mid.x, mid.y, 45)
    tj = Asset('SM_GrabRail_TJunction', 'Grab rail T junction: a straight 60 (X -30..+30) with a branch 30 long along +Y from its middle (8-sided tubes, Cabin Teal bands every 25 cm), joined by a chrome ball r 4.5 (the "choose here" read), a standoff under the ball, the 16 cm tracks. Pivot on the hull under the ball, +X along the through rail, +Z out. No collision.', nocol=True)
    tube_path(tj, [Vector((-0.30, 0, RAIL_Z)), Vector((0.30, 0, RAIL_Z))], phase=0.05)
    tube_path(tj, [Vector((0, 0.0, RAIL_Z)), Vector((0, 0.30, RAIL_Z))], phase=0.20)
    tj.add(bm_sphere(0.045, 10, 6), 'ChromeTrim', (0, 0, RAIL_Z))
    tj.add(bm_flat_polys([rect(-0.30, -tw, 0.30, tw), rect(-tw, tw, tw, 0.30)], 0.002), 'PanelSlate')
    standoff(tj, 0.0)
    eh = Asset('SM_GrabRail_EndHoop', 'Grab rail end hoop: a short Hi-Vis stub then a closed hoop r 12 standing up off the hull at the end of a spur (8-sided, Cabin Teal bands every 25 cm round it), a slate end plate 16 x 6 on the track reading END (Hull Cream). Every bare run end gets one (Review 1). Pivot on the hull under the rail axis at the start, +X along the rail, +Z out. No collision.', nocol=True)
    hoop = [Vector((0.10 + 0.12 * math.sin(math.radians(g)), 0, RAIL_Z + 0.12 - 0.12 * math.cos(math.radians(g)))) for g in range(0, 361, 45)]
    tube_path(eh, [Vector((0.0, 0, RAIL_Z))] + hoop, phase=0.05)
    eh.add(bm_flat_polys([rect(0.0, -tw, 0.13, tw)], 0.002), 'PanelSlate')
    eh.add(bm_box(0.06, RAIL_TRACK_W, 0.008), 'PanelSlate', (0.16, 0, 0.004))
    text(eh, 'END', 0.03, 'HullCream', T(0.16, 0, 0.0085) @ R(0, 0, 90), 0, 0, 0, max_w=0.14, res=1)


# ================================================================ 10. the exterior hull (HF in Blender: +X nose, +Y port)
HR = 2.20                                # hull outer radius round (0, 1.40)
HZA = math.degrees(math.asin((3.00 - ARC_C) / HR))      # arc angle where the blister's top meets the hull (Z 300)
HX0, HX1 = -0.10, 11.90


def hull_section():
    """Closed hull section (y, z), CCW seen from the nose: belly, port chine, port side, the arc over the top, starboard.
    Returns the points and the index range of the port part the blister replaces."""
    pts = [(-1.90, -0.20), (1.90, -0.20)]
    pts += [(1.90 + 0.30 * math.cos(math.radians(g)), 0.10 + 0.30 * math.sin(math.radians(g))) for g in (-67.5, -45, -22.5)]
    pts += [(2.20, 0.10)]
    arc = sorted(set([7.5 * k for k in range(25)] + [round(HZA, 4)]))
    pts += [(HR * math.cos(math.radians(g)), ARC_C + HR * math.sin(math.radians(g))) for g in arc]
    pts += [(-2.20, 0.10)]
    pts += [(-1.90 + 0.30 * math.cos(math.radians(g)), 0.10 + 0.30 * math.sin(math.radians(g))) for g in (202.5, 225, 247.5)]
    i_top = 6 + arc.index(round(HZA, 4))
    return pts, 1, i_top                  # the port part: from pts[1] (belly's port end) to pts[i_top] (Z 300)


def sec_normal(pts, i, closed=True):
    n = len(pts)
    a_, b_ = Vector(pts[(i - 1) % n]), Vector(pts[(i + 1) % n])
    t = (b_ - a_).normalized()
    nn = Vector((t.y, -t.x))
    c = Vector(pts[i]) - Vector((0, ARC_C))
    return nn if nn.dot(c) > 0 else -nn


def _eva_hull():
    a = Asset('SM_ShipExt_Hull', 'Exterior fuselage round the hold tunnel (HF): sides Y +-220 from a belly at Z -20 (30 cm chine radius) to Z 140, the r 220 arc round (0, 140) to the crown at Z 360, from the tail lip (X -10) to X 1,190; the port flank under the airlock blister (X -10 to 230, belly to Z 300) left open (the blister covers it and the inner door passes there). Aft face: a flat bulkhead with the 180 x 230 cargo door opening and a slate frame. Chrome porthole rings r 30 round Deep Space Glass discs at every bay (X 300-1,100, Z 110, both sides; starboard also X 100). Ink panel seams at every rib (X 0-1,000). Livery: Shuttle Orange stripe Z 175-205 on both flanks, GOPHER SPACELINES (plain-text placeholder, cap 22) at X 850-1,150 Z 225, GS-112 (cap 26) under the stripe at X 1,100. Pivot = HF origin (actor ShipExt at world (0, -400, 35), yaw -90). UCX: thin shell slabs inside the 20 cm skin (never a fill of the interior) and the aft face round the door.')
    pts, ip0, ip1 = hull_section()
    n = len(pts)
    axis = lambda c: Vector((0, c.y, c.z - ARC_C)) if c.z > -0.15 else Vector((0, 0, -1))
    rows = lambda x_, P: [Vector((x_, y, z)) for y, z in P]
    full = rows(2.30, pts)
    a.add(orient(bm_tris(qstrip([rows(2.30, pts), rows(HX1, pts)], True)), axis), 'HullCream', mat=Matrix.Identity(4))
    open_ = pts[ip1:] + pts[:ip0 + 1]
    a.add(orient(bm_tris(qstrip([rows(HX0, open_), rows(2.30, open_)], False)), axis), 'HullCream', mat=Matrix.Identity(4))
    # aft face (faces -X): the section minus the door, three convex pieces and a sill strip
    door_w = 0.90
    pieces = [clip(pts, -1, 0, -door_w), clip(pts, 1, 0, -door_w),
              clip(clip(clip(pts, 1, 0, door_w), -1, 0, door_w), 0, -1, -2.30),
              clip(clip(clip(pts, 1, 0, door_w), -1, 0, door_w), 0, 1, 0.0)]
    for pc in pieces:
        if len(pc) >= 3:
            a.add(bm_prism(pc, 0.0, 0.10), 'HullCream', mat=T(HX0, 0, 0) @ YZ_TO_XYZ)
    for y_, w_, h_, zc in ((door_w + 0.075, 0.15, 2.45, 1.225), (-door_w - 0.075, 0.15, 2.45, 1.225), (0, 2 * door_w + 0.30, 0.15, 2.375)):
        a.add(bm_box(0.03, w_, h_, 0.008, 1), 'PanelSlate', (HX0 - 0.015, y_, zc))
    # seams at every rib, 0.6 wide, 2 mm proud
    for xs in (0.0, 2.0, 4.0, 6.0, 8.0, 10.0):
        P = pts if xs > 2.30 else open_
        rws = [[Vector((xs + d, y + nn.x * 0.002, z + nn.y * 0.002)) for (y, z), nn in
                zip(P, [sec_normal(pts, pts.index(p)) for p in P])] for d in (-0.003, 0.003)]
        a.add(orient(bm_tris(qstrip(rws, xs > 2.30)), axis), 'Ink', mat=Matrix.Identity(4))
    # livery stripe Z 175-205 on both flanks
    g1, g2 = math.degrees(math.asin(0.35 / HR)), math.degrees(math.asin(0.65 / HR))
    for side, x0 in ((1, 2.30), (-1, 0.0)):
        prof = [(side * (HR + 0.002) * math.cos(math.radians(g)), ARC_C + (HR + 0.002) * math.sin(math.radians(g)))
                for g in (g1, (g1 + g2) / 2, g2)]
        a.add(orient(bm_tris(qstrip([rows(x0, prof), rows(HX1, prof)])), axis), 'ShuttleOrange', mat=Matrix.Identity(4))
    # portholes
    for side in (1, -1):
        for xp in ([3.0, 5.0, 7.0, 9.0, 11.0] + ([1.0] if side < 0 else [])):
            F = T(xp, side * HR, 1.10) @ R(-90 * side, 0, 0)
            a.add(lathe_wind([(0.30, 0.0), (0.30, 0.012), (0.27, 0.025), (0.245, 0.02), (0.24, 0.0)], 12), 'ChromeTrim', mat=F,
                  smooth_angle=50)
            a.add(bm_disc(0.24, 12), 'DeepSpaceGlass', mat=F @ T(0, 0, 0.001))
    # wordmark and fleet number, tangent to the arc
    for side in (1, -1):
        for s_, cap, xc, zc, mw in (('GOPHER SPACELINES', 0.22, 10.0, 2.25, 2.95), ('GS-112', 0.26, 11.05, 1.57, 1.2)):
            ga = math.asin((zc - ARC_C) / HR)
            yz = Vector((side * HR * math.cos(ga), zc))
            nrm = Vector((0, side * math.cos(ga), math.sin(ga)))
            up = Vector((0, -side * math.sin(ga), math.cos(ga)))
            rt = up.cross(nrm)
            F = Matrix((rt, up, nrm)).transposed().to_4x4()
            F.translation = Vector((xc, yz.x, yz.y)) + nrm * 0.004
            text(a, s_, cap, 'Ink', F, 0, 0, 0, max_w=mw, res=1)
    # collision: shell slabs (20 cm skin), port wall split at the blister, aft face round the door
    a.col((HX1 - HX0, 3.80, 0.20), ((HX0 + HX1) / 2, 0, -0.10))
    for side in (1, -1):
        x0 = 2.30 if side > 0 else HX0
        a.col((HX1 - x0, 0.20, 1.30), ((x0 + HX1) / 2, side * 2.10, 0.75))
    ch = 2 * 2.10 * math.sin(math.radians(15)) + 0.05
    for k in range(6):                  # the arc in six slabs, 30 deg each; the port ones under Z 300 start at X 230
        gm = math.radians(30 * k + 15)
        xx0 = 2.30 if 30 * k < HZA else HX0
        a.col((HX1 - xx0, ch, 0.20), mat=T((xx0 + HX1) / 2, 2.10 * math.cos(gm), ARC_C + 2.10 * math.sin(gm)) @ R(math.degrees(gm) - 90, 0, 0))
    for side in (1, -1):                # the aft face round the door
        a.col((0.10, 2.20 - door_w, 3.80), (HX0 + 0.05, side * (2.20 + door_w) / 2, 1.70))
    a.col((0.10, 2 * door_w, 1.30), (HX0 + 0.05, 0, 2.95))
    EVA['hull_section'] = pts


# ---------------------------------------------------------------- the airlock blister
BL_X0, BL_X1, BL_YO, BL_ZB, BL_ZT = -0.104, 2.30, 4.90, -0.20, 3.00
BL_RX_FACE, BL_RX = 0.06, 0.30          # end rounding along X: on the outboard face, elsewhere
HATCH_HF = Vector((1.10, BL_YO, 1.25))  # hatch centre in HF-B, on the blister's outer face plane
RING_R = 1.14


def _eva_blister():
    a = Asset('SM_ShipExt_AirlockBlister', 'The airlock\'s outside: a rounded box over the room, HF X -10 to 230, out to Y -490, Z -20 to 300 (raised from 265 so the AIRLOCK (NEW!) / PLEASE KNOCK stencil fits above the ring), its inboard edges following the hull; corner radius 35 at the top, 25 at the bottom, its fore and aft ends rounded 30 except along the outboard face (6, so the 200 cm hatch and its r 114 ring fit the 240 long face); the r 100 hatch hole (the frame\'s outside ring sits on it); 24 chrome rivet heads where it meets the hull; the stencil. Pivot = HF origin. UCX: top, bottom and end slabs (the room\'s walls cover the hatch face).')
    # contour (y, z) from the bottom-inboard end to the top-inboard end, with each vertex's inward normal and X radius
    C = []
    C.append(((1.90, BL_ZB), (0, 1), 0.005))          # inboard ends: no rounding where it meets the hull
    C.append(((BL_YO - 0.25, BL_ZB), (0, 1), BL_RX))
    for g in (-67.5, -45, -22.5):
        c_ = Vector((BL_YO - 0.25, BL_ZB + 0.25))
        d = Vector((math.cos(math.radians(g)), math.sin(math.radians(g))))
        t = (g + 90) / 90
        C.append((tuple(c_ + d * 0.25), tuple(-d), BL_RX + (BL_RX_FACE - BL_RX) * t))
    zst = [0.05 + (2.65 - 0.05) * k / 12 for k in range(13)]
    j0 = len(C)
    for z_ in zst:
        C.append(((BL_YO, z_), (-1, 0), BL_RX_FACE))
    j1 = len(C) - 1
    for g in (22.5, 45, 67.5):
        c_ = Vector((BL_YO - 0.35, BL_ZT - 0.35))
        d = Vector((math.cos(math.radians(g)), math.sin(math.radians(g))))
        t = g / 90
        C.append((tuple(c_ + d * 0.35), tuple(-d), BL_RX_FACE + (BL_RX - BL_RX_FACE) * t))
    C.append(((BL_YO - 0.35, BL_ZT), (0, -1), BL_RX))
    C.append(((math.sqrt(HR ** 2 - (BL_ZT - ARC_C) ** 2) - 0.02, BL_ZT), (0, -1), 0.005))
    NT = 14
    ts = [k / NT for k in range(NT + 1)]

    def px(i, t, th=0.0, end=None):
        (y, z), (ny, nz), r = C[i]
        ins = r * (1 - math.cos(math.radians(th)))
        if end is None:
            x_ = BL_X0 + r + t * (BL_X1 - BL_X0 - 2 * r)
        elif end == 0:
            x_ = BL_X0 + r - r * math.sin(math.radians(th))
        else:
            x_ = BL_X1 - r + r * math.sin(math.radians(th))
        return Vector((x_, y + ny * ins, z + nz * ins))
    out_fn = lambda c: Vector((0, c.y - 1.6, c.z - 1.4)) if c.y > 2.0 else Vector((0, 0, 1 if c.z > 1.4 else -1))
    ctr = Vector((1.10, 3.30, 1.40))
    away = lambda c: c - ctr
    skin = []
    for i in range(len(C) - 1):
        if j0 <= i < j1:
            continue                       # the outboard face: the ring below
        rws = [[px(i, t), px(i + 1, t)] for t in ts]
        for r0, r1 in zip(rws, rws[1:]):
            skin.append([r0[0], r0[1], r1[1], r1[0]])
    a.add(orient(bm_tris(skin), away), 'HullCream', mat=Matrix.Identity(4))
    # end roundings and caps
    ths = (0, 30, 60, 90)
    for end in (0, 1):
        rr = []
        for i in range(len(C) - 1):
            for th0, th1 in zip(ths, ths[1:]):
                rr.append([px(i, 0, th0, end), px(i + 1, 0, th0, end), px(i + 1, 0, th1, end), px(i, 0, th1, end)])
        a.add(orient(bm_tris(rr), away), 'HullCream', mat=Matrix.Identity(4))
        cap = [px(i, 0, 90, end) for i in range(len(C))]
        bm_ = bm_flat_tri([[(p.y, p.z) for p in cap]], 0.0)
        a.add(orient(bm_, lambda c, e=end: Vector((0, 0, 1 if e else -1))), 'HullCream',
              mat=T(cap[0].x, 0, 0) @ YZ_TO_XYZ)
    # the outboard face with the hatch hole: rect boundary (x stations x z stations) to the circle
    xa, xb = BL_X0 + BL_RX_FACE, BL_X1 - BL_RX_FACE
    xs_ = [xa + t * (xb - xa) for t in ts]
    bnd = [(x_, zst[0]) for x_ in xs_] + [(xb, z_) for z_ in zst[1:]] + [(x_, zst[-1]) for x_ in reversed(xs_[:-1])] + \
          [(xa, z_) for z_ in reversed(zst[1:-1])]
    cx, cz = HATCH_HF.x, HATCH_HF.z
    ring = []
    circ = []
    for bx, bz in bnd:
        g = math.atan2(bz - cz, bx - cx)
        circ.append((cx + HATCH_R * math.cos(g), cz + HATCH_R * math.sin(g)))
    face = []
    nb = len(bnd)
    for k in range(nb):
        k2 = (k + 1) % nb
        face.append([Vector((bnd[k][0], BL_YO, bnd[k][1])), Vector((bnd[k2][0], BL_YO, bnd[k2][1])),
                     Vector((circ[k2][0], BL_YO, circ[k2][1])), Vector((circ[k][0], BL_YO, circ[k][1]))])
    a.add(orient(bm_tris(face), lambda c: Vector((0, 1, 0))), 'HullCream', mat=Matrix.Identity(4))
    # rivets where it meets the hull: top seam, fore seam, bottom seam (24)
    for k in range(9):
        a.add(rivet(0.015, 5), 'ChromeTrim', (0.20 + 0.20 * k, 1.60, BL_ZT))
    hp = EVA['hull_section']
    for k in range(9):
        z_ = 0.05 + 2.80 * k / 8
        y_ = math.sqrt(max(0.0, HR ** 2 - (z_ - ARC_C) ** 2)) if z_ > ARC_C else 2.20
        a.add(rivet(0.015, 5), 'ChromeTrim', mat=T(BL_X1, y_ + 0.07, z_) @ R(0, 90, 0))
    for k in range(6):
        a.add(rivet(0.015, 5), 'ChromeTrim', mat=T(0.25 + 0.35 * k, 2.02, BL_ZB) @ R(180, 0, 0))
    SF = T(HATCH_HF.x, BL_YO + 0.002, 0) @ FACE['+Y']
    text(a, 'AIRLOCK (NEW!)', 0.12, 'Ink', SF, 0, 2.56, 0, max_w=1.9, res=1)
    text(a, 'PLEASE KNOCK', 0.035, 'Ink', SF, 0, 2.44, 0, max_w=1.0, res=1)
    a.col((BL_X1 - BL_X0, BL_YO - 1.55, 0.15), ((BL_X0 + BL_X1) / 2, (BL_YO + 1.55) / 2, BL_ZT - 0.075))
    a.col((BL_X1 - BL_X0, BL_YO - 1.90, 0.15), ((BL_X0 + BL_X1) / 2, (BL_YO + 1.90) / 2, BL_ZB + 0.075))
    for x_ in (BL_X0 + 0.075, BL_X1 - 0.075):
        a.col((0.15, BL_YO - 2.20, BL_ZT - BL_ZB), (x_, (BL_YO + 2.20) / 2, (BL_ZT + BL_ZB) / 2))
    a.col((BL_X1 - BL_X0, 0.15, 0.30), ((BL_X0 + BL_X1) / 2, BL_YO - 0.075, 2.80))
    a.col((BL_X1 - BL_X0, 0.15, 0.20), ((BL_X0 + BL_X1) / 2, BL_YO - 0.075, -0.10))


# ---------------------------------------------------------------- the nose (cab face round the windshield, chin bullet)
EYE_HF = Vector((10.60, 0.0, 1.22))     # PilotEye: deck (-0.90, 0, 1.22), deck origin = HF X 11.50
GLASS_X = 12.10                         # the glass plane (NoseBulkhead socket Glass, deck x 0.60)
WIN = rrect(2.40, 1.00, 0.20, 4, 0.0, 1.48)     # windshield opening (y, z) at the glass plane


def cone_at(poly, x_, grow=0.0):
    """The windshield outline (y, z) carried along the PilotEye view cone to plane x (grow: margin at the glass)."""
    k = (x_ - EYE_HF.x) / (GLASS_X - EYE_HF.x)
    P = offset_poly(ccw(poly), grow) if grow else poly
    return [(y * k, EYE_HF.z + (z - EYE_HF.z) * k) for y, z in P]


NOSE_R = 0.60                           # Review 1 fix 4: the fillet where the cab face meets the hull, all round
NOSE_FACE_X = HX1 + NOSE_R              # the flat cab face (X 1,250)
SILL_Z, CHIN_Z0, CHIN_ZT, CHIN_TIP_X, CHIN_W = 0.62, 0.80, 0.40, 13.72, 1.75   # sill rail Z; the bullet leaves the face at Z 80 and
# rounds to its tip at X 1,372, Z 40; its half-width


def sec_inset(y, z):
    """Distance in from the hull section's outline (belly, chines, sides, the arc over the top)."""
    ay = abs(y)
    if ay > 1.90 and z < 0.10:
        return 0.30 - math.hypot(ay - 1.90, z - 0.10)
    side = 2.20 - ay if z <= ARC_C else HR - math.hypot(y, z - ARC_C)
    return min(z + 0.20, side)


def nose_x(y, z):
    """The nose as a height field over the hull section: the r 60 fillet (h) lifted by the chin bullet below the sill,
    which blends out of the face with zero slope at Z 68 and rounds to the tip at X 1,372."""
    d = max(0.0, sec_inset(y, z))
    h = math.sqrt(max(0.0, 1 - (1 - d / NOSE_R) ** 2)) if d < NOSE_R else 1.0
    if z >= CHIN_Z0:
        S = 0.0
    elif z <= CHIN_ZT:
        S = 1.0
    else:
        t = (z - CHIN_ZT) / (CHIN_Z0 - CHIN_ZT)
        S = 0.5 * (1 + math.cos(math.pi * t ** 1.3))
    B = (CHIN_TIP_X - NOSE_FACE_X) * max(0.0, 1 - (y / CHIN_W) ** 2) ** 1.2 * S      # convex in plan (no beak)
    return HX1 + h * (NOSE_R + B)


def nose_pt(y, z, off=0.0):
    """(point, outward normal) on the nose surface at section (y, z), lifted off by off."""
    e = 0.004
    x_ = nose_x(y, z)
    gy = (nose_x(y + e, z) - nose_x(y - e, z)) / (2 * e)
    gz = (nose_x(y, z + e) - nose_x(y, z - e)) / (2 * e)
    n_ = Vector((1.0, -gy, -gz)).normalized()
    return Vector((x_, y, z)) + n_ * off, n_


NOSE_C = (0.0, 1.0)                     # the rays' centre for the nose rings


def nose_ring(d, phis):
    """The section's inset contour at d, sampled on rays from NOSE_C at the angles phis (deg)."""
    out = []
    for ph in phis:
        u = (math.cos(math.radians(ph)), math.sin(math.radians(ph)))
        lo, hi = 0.0, 4.0
        for _ in range(40):
            mid = (lo + hi) / 2
            if sec_inset(NOSE_C[0] + u[0] * mid, NOSE_C[1] + u[1] * mid) >= d:
                lo = mid
            else:
                hi = mid
        out.append((NOSE_C[0] + u[0] * lo, NOSE_C[1] + u[1] * lo))
    return out


def nose_phis():
    lower = [-174 + 6 * k for k in range(29)]                       # dense under the window: the chin and the sill (-174..-6)
    upper = [6 + 12 * k for k in range(15)]                         # 6..174
    return lower + upper


def _eva_nose():
    a = Asset('SM_ShipExt_Nose', 'The nose (HF), rounded per Review 1: the hull\'s section closes from the chrome ring at X 1,190 in an r 60 fillet (all round: top, sides and belly) to a flat cab face at X 1,250 round the windshield, with a window tunnel that flares along the PilotEye view cone (nothing in it seen from the seat, checked in the build). Below the sill (Z 68) the face blends with no step into one rounded lower nose, the chin bullet, out to its tip at X 1,372, Z 40 (about 25 round in side view); the sill rail (Z 62) rides on its top and back under to the belly. Chrome trim ring at X 1,190, chrome window frame following the surface. Pivot = HF origin. Sockets Dent (the chin\'s top-left, +Z out), PlateSeat_Out (over the right pane on the face plane, +Z out of the glass, +X up). UCX: one convex hull (face and chin, from X 1,216 forward, clear of the cabin).')
    pts, _, _ = hull_section()
    n = len(pts)
    phis = nose_phis()
    NP = len(phis)
    ds = [0.0, 0.03, 0.10, 0.20, 0.33, 0.46, 0.60, 0.70, 0.80, 0.90, 1.00]     # past 0.60 for the chin (to Z 80)
    rings = [[Vector((nose_x(y, z), y, z)) for y, z in nose_ring(d, phis)] for d in ds]
    rings[0] = [Vector((HX1, p.y, p.z)) for p in rings[0]]
    solid = bmesh.new()
    V = [[solid.verts.new(p) for p in r] for r in rings]
    for A, B_ in zip(V, V[1:]):
        for k in range(NP):
            solid.faces.new((A[k], A[(k + 1) % NP], B_[(k + 1) % NP], B_[k]))
    solid.faces.new(V[-1])                                        # the flat face's middle
    back = [solid.verts.new((HX1 - 0.05, p.y, p.z)) for p in rings[0]]
    for k in range(NP):
        solid.faces.new((V[0][k], V[0][(k + 1) % NP], back[(k + 1) % NP], back[k]))
    solid.faces.new(back)
    bmesh.ops.triangulate(solid, faces=[f for f in solid.faces if len(f.verts) > 4], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bmesh.ops.recalc_face_normals(solid, faces=solid.faces)
    bm_uv(solid, 'HullCream')
    # cutters: the window tunnel along the view cone, and a pocket behind X 1,216 so nothing fills the cabin
    cut = bmesh.new()
    c0, c1 = cone_at(WIN, 12.12, 0.03), cone_at(WIN, 12.80, 0.03)
    A = [cut.verts.new((12.12, y, z)) for y, z in c0]
    B_ = [cut.verts.new((12.80, y, z)) for y, z in c1]
    for k in range(len(A)):
        cut.faces.new((A[k], A[(k + 1) % len(A)], B_[(k + 1) % len(A)], B_[k]))
    cut.faces.new(A)
    cut.faces.new(list(reversed(B_)))
    bmesh.ops.recalc_face_normals(cut, faces=cut.faces)
    bm_uv(cut, 'PanelSlate')
    pk = bmesh.new()
    pr = nose_ring(0.08, phis[::2])
    A = [pk.verts.new((11.70, y, z)) for y, z in pr]
    B_ = [pk.verts.new((12.16, y, z)) for y, z in pr]
    for k in range(len(A)):
        pk.faces.new((A[k], A[(k + 1) % len(A)], B_[(k + 1) % len(A)], B_[k]))
    pk.faces.new(A)
    pk.faces.new(list(reversed(B_)))
    bmesh.ops.recalc_face_normals(pk, faces=pk.faces)
    bm_uv(pk, 'HullCream')
    a.add(bool_cut(solid, [cut, pk]), None, mat=Matrix.Identity(4), keep_uv=True, smooth_angle=35)
    # chrome trim ring at X 1,190 (3 mm proud, 6 wide)
    axis = lambda c: Vector((0, c.y, c.z - 1.2))
    nrm = [sec_normal(pts, i) for i in range(n)]
    r0 = [Vector((HX1 - 0.03, y + nn.x * 0.003, z + nn.y * 0.003)) for (y, z), nn in zip(pts, nrm)]
    r1 = [Vector((HX1 + 0.03, y + nn.x * 0.003, z + nn.y * 0.003)) for (y, z), nn in zip(pts, nrm)]
    a.add(orient(bm_tris(qstrip([r0, r1], True)), axis), 'ChromeTrim', mat=Matrix.Identity(4))
    # the window frame: 6 wide round the tunnel's mouth, 3 mm off the surface (it wraps onto the fillet at the top corners)
    w0 = ccw(cone_at(WIN, NOSE_FACE_X, 0.03))
    w1 = offset_poly(w0, 0.06)

    def on_surf(poly):
        out = []
        for y, z in poly:
            p_, _ = nose_pt(y, z)
            k = (p_.x - EYE_HF.x) / (NOSE_FACE_X - EYE_HF.x)        # the tunnel mouth where the surface actually is
            y2, z2 = y * k, EYE_HF.z + (z - EYE_HF.z) * k
            out.append(nose_pt(y2, z2, 0.003)[0])
        return out
    in_ = on_surf(w0)
    out_ = [nose_pt(y, z, 0.003)[0] for y, z in w1]
    a.add(orient(bm_tris(qstrip([in_, out_], True)), lambda c: nose_pt(c.y, c.z)[1]), 'ChromeTrim', mat=Matrix.Identity(4))
    # sockets: Dent on the chin's top-left (where X = 1,292 at Y +80), PlateSeat_Out on the face plane over the right pane
    lo, hi = CHIN_ZT, CHIN_Z0
    for _ in range(40):
        mid = (lo + hi) / 2
        if nose_x(0.80, mid) > 12.92:
            lo = mid
        else:
            hi = mid
    dp, dn = nose_pt(0.80, lo)
    a.socket('Dent', mat=m_on(tuple(dp), (1, 0, 0), tuple(dn)))
    a.socket('PlateSeat_Out', mat=m_on((NOSE_FACE_X + 0.003, -0.90, 1.50), (0, 0, 1), (1, 0, 0)))
    hp_ = [tuple(p) for r in rings for p in r if p.x >= 12.16] + [(12.16, y, z) for y, z in nose_ring(0.06, phis[::3])]
    a.col_hull(hp_)
    EVA['nose_rings'] = rings


def pilot_eye_check():
    """Every nose vertex and face centre forward of the glass, projected from PilotEye onto the glass plane: none may fall
    inside the windshield opening. Returns (count inside, count tested)."""
    me = ASSETS['SM_ShipExt_Nose'].obj.data
    win = ccw(offset_poly(ccw(WIN), -0.002))
    inside = tested = 0
    samples = [v.co for v in me.vertices] + [p.center for p in me.polygons]
    for co in samples:
        if co.x <= GLASS_X + 1e-4:
            continue
        tested += 1
        t = (GLASS_X - EYE_HF.x) / (co.x - EYE_HF.x)
        y, z = EYE_HF.y + (co.y - EYE_HF.y) * t, EYE_HF.z + (co.z - EYE_HF.z) * t
        ok = True
        for k in range(len(win)):
            P0, P1 = win[k], win[(k + 1) % len(win)]
            if (P1[0] - P0[0]) * (z - P0[1]) - (P1[1] - P0[1]) * (y - P0[0]) < 0:
                ok = False
                break
        inside += ok
    return inside, tested


# ---------------------------------------------------------------- wings, fin, pods
def wing_section(c, th, n_le=(0.0, 0.03, 0.08), top=0.40):
    """(d along the chord from the LE, z) for a chord c and thickness th: flat top, round-ish LE, thin TE."""
    bot = top - th
    return [(0.0, top - 0.55 * th), (0.03, top - 0.08 * th), (0.10, top), (c, top), (c, top - 0.10 * th),
            (0.35 * c, bot), (0.10, top - 0.85 * th), (0.03, top - 0.95 * th)]


def _eva_wings_fin_pods():
    a = Asset('SM_ShipExt_Wing', 'Both delta wings in one mesh (so NO STEP reads right on both; not one wing mirrored): root along the belly chine X 300-900 at Z 20-40, leading edge swept back to a tip chord X 650-800 at Y -+430, 20 thick at the root, 8 at the tip, flat top at Z 40 (the pods\' pylons stand on it), Shuttle Orange leading-edge nose and a 15 cm band on top, NO STEP stencils (cap 6) near each tip. Pivot = HF origin. UCX: one convex hull per wing.')
    ORANGE_Q = (0, 1, 6, 7)                 # the leading-edge nose quads of wing_section's ring
    for side in (1, -1):
        Mm = Matrix.Diagonal((1, side, 1, 1))
        secs = []
        for yy, le, te, th in ((2.15, 9.0, 3.0, 0.20), (4.30, 8.0, 6.5, 0.08)):
            S = wing_section(le - te, th)
            secs.append([Vector((le - d, yy, z)) for d, z in S])
        wb = bmesh.new()
        V = [[wb.verts.new(p) for p in s_] for s_ in secs]
        m_ = len(V[0])
        sw_ = {}
        for k in range(m_):
            f = wb.faces.new((V[0][k], V[0][(k + 1) % m_], V[1][(k + 1) % m_], V[1][k]))
            sw_[f] = 'ShuttleOrange' if k in ORANGE_Q else 'HullCream'
        for cap in (V[0], V[1]):
            f = wb.faces.new(cap)
            sw_[f] = 'HullCream'
        bmesh.ops.recalc_face_normals(wb, faces=wb.faces)
        uvl = wb.loops.layers.uv.verify()
        for f, sw in sw_.items():
            for l in f.loops:
                l[uvl].uv = cell_uv(sw)
        bmesh.ops.triangulate(wb, faces=[f for f in wb.faces if len(f.verts) > 4], quad_method='BEAUTY', ngon_method='EAR_CLIP')
        a.add(wb, None, mat=Mm, keep_uv=True)
        band = [(9.0 - 0.10, 2.15), (8.0 - 0.10, 4.30), (8.0 - 0.25, 4.30), (9.0 - 0.25, 2.15)]
        a.add(bm_flat_polys([band], 0.4012), 'ShuttleOrange', mat=Mm)
        F = T(7.15, side * 3.55, 0.4015) @ (Matrix.Identity(4) if side > 0 else R(0, 0, 180))
        text(a, 'NO STEP', 0.06, 'Ink', F, 0, 0, 0, max_w=0.9, res=1)
        a.col_hull([tuple(Mm @ p) for s_ in secs for p in s_])
    fn = Asset('SM_ShipExt_Fin', 'Swept tail fin on the crown: root X 0-400, a 120-long tip chord at Z 580, 14 thick, bevel 3; the G badge r 40 and GS-112 (cap 18) on both sides; a Shuttle Orange livery band up the leading edge. Pivot = HF origin. UCX: one convex hull.')
    out = [(0.0, 3.55), (4.0, 3.55), (1.40, 5.80), (0.20, 5.80)]
    body = bm_profile_y(out, -0.07, 0.07)
    bevel_sharp(body, 0.03, 1)
    fn.add(body, 'HullCream', mat=Matrix.Identity(4))
    le0, le1 = Vector(out[1]), Vector(out[2])
    dn = (le1 - le0).normalized()
    inw = Vector((-dn.y, dn.x))                 # into the fin from the leading edge
    if inw.dot(Vector((1.4, 4.6)) - le0) < 0:
        inw = -inw
    band = [le0 + dn * 0.10 + inw * 0.03, le1 - dn * 0.05 + inw * 0.03, le1 - dn * 0.05 + inw * 0.18, le0 + dn * 0.10 + inw * 0.18]
    for side, Fc in ((1, FACE['+Y']), (-1, FACE['-Y'])):
        fn.add(orient(bm_tris([[Vector((p.x, side * 0.0712, p.y)) for p in band]]), lambda c, s_=side: Vector((0, s_, 0))),
               'ShuttleOrange', mat=Matrix.Identity(4))
        F = T(1.45, side * 0.0712, 4.62) @ Fc
        badge(fn, 0.40, F)
        text(fn, 'GS-112', 0.18, 'Ink', T(1.45, side * 0.0712, 0) @ Fc, 0, 4.02, 0.0, max_w=1.1, res=1)
    fn.col_hull([(x, y, z) for x, z in out for y in (-0.08, 0.08)])

    rt = Asset('SM_ThrusterPod_Root', 'Thruster pod pylon, lower half: a slate streamlined strut 16 tall x 30 chord x 6 thick up from the wingtip, on a slate fairing pad. Port pod at HF (725, -430, 40) [Blender y +4.30]; the starboard pod is the same pair placed with scale Y -1. Pivot = the pylon root on the wingtip, +X forward, +Z up. Socket Kink (Z 16: SM_ThrusterPod_Tip). UCX: one box.')
    strut = [(0.15, 0.0), (0.10, 0.022), (0.0, 0.03), (-0.10, 0.024), (-0.15, 0.0), (-0.10, -0.024), (0.0, -0.03), (0.10, -0.022)]
    rt.add(bm_extrude(strut, 0.0, 0.16), 'PanelSlate', smooth_angle=50)
    rt.add(bm_extrude(rrect(0.40, 0.12, 0.05, 3), 0.0, 0.02, cham=0.008, back=False), 'PanelSlate')
    rt.socket('Kink', (0, 0, 0.16))
    rt.col((0.30, 0.06, 0.16), (0, 0, 0.08))
    tp = Asset('SM_ThrusterPod_Tip', 'Thruster pod, upper pylon and pod: slate strut 16 tall, a bullet pod 110 long x r 22 along X centred at (25, 0, 38) from the kink: chrome intake ring r 18 at the nose round a Shuttle Orange nose cone, Hull Cream body, chrome nozzle ring r 16 at the back with an Ink mouth. One mesh for both pods (the letter is SM_ThrusterPod_Letter_P / _S on socket Letter). Pivot = the Kink socket (it turns there: Broken = 25 deg). Sockets Dent (pod top, +Z out), Smoke (nozzle mouth, +X aft), JobPoint (inboard side at mid-length, facing the spur), Splint (the kink, +X up the pylon), Letter (outboard side, +X out). UCX: one capsule hull.')
    tp.add(bm_extrude(strut, 0.0, 0.17), 'PanelSlate', smooth_angle=50)
    PZ = T(0.25, 0, 0.38) @ R(0, 90, 0)
    tp.add(lathe_wind([(0.18, -0.52), (0.205, -0.47), (0.22, -0.40), (0.22, 0.25), (0.215, 0.30)], 20), 'HullCream', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.215, 0.30), (0.20, 0.36), (0.18, 0.37), (0.165, 0.35)], 20), 'ChromeTrim', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.17, 0.32), (0.14, 0.41), (0.08, 0.49), (0.0, 0.53)], 20), 'ShuttleOrange', mat=PZ, smooth_angle=50)
    tp.add(lathe_wind([(0.16, -0.55), (0.185, -0.55), (0.185, -0.52), (0.18, -0.52)], 20), 'ChromeTrim', mat=PZ, smooth_angle=50)
    tp.add(bm_disc(0.16, 20), 'Ink', mat=PZ @ T(0, 0, -0.545) @ R(180, 0, 0))
    tp.socket('Dent', (0.25, 0, 0.60))
    tp.socket('Smoke', mat=m_on((-0.30, 0, 0.38), (-1, 0, 0), (0, 0, 1)))
    tp.socket('JobPoint', mat=m_on((0.25, -0.225, 0.38), (0, -1, 0), (0, 0, 1)))
    tp.socket('Splint', mat=m_on((0, 0, 0), (0, 0, 1), (1, 0, 0)))
    tp.socket('Letter', mat=m_on((0.25, 0.232, 0.38), (0, 1, 0), (0, 0, 1)))
    tp.col_hull([(x_, 0.22 * math.cos(2 * math.pi * k / 12), 0.38 + 0.22 * math.sin(2 * math.pi * k / 12))
                 for x_ in (-0.25, 0.55) for k in range(12)] + [(0.78, 0, 0.38), (-0.30, 0, 0.38)])
    for L_ in ('P', 'S'):
        lp = Asset(f'SM_ThrusterPod_Letter_{L_}', f'Pod letter plate {L_} ({"port" if L_ == "P" else "starboard"}): Ink cap 14 on a cream plate. Pivot = the plate centre, +X out of the face, +Z up (pod socket Letter; on the starboard pod, placed with scale Y -1, attach it with relative scale Y -1 so it reads right). No collision.', nocol=True)
        lp.add(bm_flat_polys([rrect(0.14, 0.18, 0.02, 2)], 0.0), 'HullCream', mat=FACE['+X'])
        text(lp, L_, 0.14, 'Ink', FACE['+X'], 0, 0, 0.0006, res=1)


# ---------------------------------------------------------------- nozzle, antenna mast, dish and its cable
NZ_C = Vector((HX0, 0.0, 3.05))


def _eva_nozzle_mast_dish():
    nz = Asset('SM_ShipExt_Nozzle', 'Engine bell on the aft face above the cargo door: slate collar r 30 on the face at Z 305, chrome bell from a throat r 24 flaring to a mouth r 50 at HF X -70 (16 segments), Ink inside down to the throat. Pivot = HF origin. Sockets Dent (the bell\'s top, +Z out), Smoke (the mouth, +X aft), JobPoint (the bell\'s top, +Z out). UCX: one convex hull.')
    NZ = T(0, 0, NZ_C.z) @ R(0, -90, 0)            # lathe z = -X
    nz.add(lathe_wind([(0.30, 0.10), (0.30, 0.16), (0.24, 0.16)], 16), 'PanelSlate', mat=NZ)
    nz.add(lathe_wind([(0.24, 0.16), (0.26, 0.30), (0.31, 0.45), (0.39, 0.58), (0.50, 0.70), (0.48, 0.70)], 16), 'ChromeTrim',
           mat=NZ, smooth_angle=50)
    nz.add(lathe_wind([(0.48, 0.70), (0.38, 0.585), (0.30, 0.455), (0.25, 0.305), (0.21, 0.20), (0.0, 0.20)], 16), 'Ink',
           mat=NZ, smooth_angle=50)
    nz.socket('Dent', (-0.45, 0, NZ_C.z + 0.315))
    nz.socket('JobPoint', (-0.45, 0, NZ_C.z + 0.315))
    nz.socket('Smoke', mat=m_on((-0.70, 0, NZ_C.z), (-1, 0, 0), (0, 0, 1)))
    nz.col_hull([(-zz, r_ * math.cos(2 * math.pi * k / 12), NZ_C.z + r_ * math.sin(2 * math.pi * k / 12))
                 for r_, zz in ((0.30, 0.10), (0.50, 0.70)) for k in range(12)])
    ms = Asset('SM_ShipExt_AntennaMast', 'Antenna mast on the spine at HF X 1,050 (over the flight deck): slate base flange r 18 on the crown, chrome pole r 5 x 100, chrome cup r 9 x 12 on top with a Shuttle Orange key notch 3 wide on its fore side (match orange to orange with the dish). Pivot = HF origin. Sockets DishSeat (the cup floor centre, +Z up, +X forward), CablePoint (the cup\'s port side, +X out), JobPoint (= DishSeat). UCX: one box.')
    MX_, MZ = 10.50, 3.60
    ms.add(bm_cyl(0.18, 0.04, 16, bev=0.01, segs=1), 'PanelSlate', (MX_, 0, MZ))
    ms.add(bm_cyl(0.05, 1.00, 12), 'ChromeTrim', (MX_, 0, MZ + 0.52))
    ms.add(lathe_wind([(0.05, 0.0), (0.09, 0.02), (0.09, 0.12), (0.075, 0.12), (0.075, 0.04), (0.0, 0.04)], 16), 'ChromeTrim',
           mat=T(MX_, 0, MZ + 1.02), smooth_angle=50)
    ms.add(bm_box(0.012, 0.03, 0.06), 'ShuttleOrange', (MX_ + 0.088, 0, MZ + 1.11))
    ms.socket('DishSeat', (MX_, 0, MZ + 1.06))
    ms.socket('JobPoint', (MX_, 0, MZ + 1.06))
    ms.socket('CablePoint', mat=m_on((MX_, 0.092, MZ + 1.08), (0, 1, 0), (0, 0, 1)))
    ms.col((0.36, 0.36, 1.16), (MX_, 0, MZ + 0.58))
    EVA['dish_seat'] = Vector((MX_, 0, MZ + 1.06))

    ds = Tool('SM_Antenna_Dish', 'The 60s radar dish (10 kg; seated on the mast, a grabbable prop when Broken), per Review 1: chrome spigot r 5 x 14 with a Shuttle Orange key tab 3 x 3 on its fore side, a slate yoke, a smooth parabolic bowl r 40 x 20 deep (Hull Cream inside, chrome back with six slate ribs, a chrome rolled rim r 1.5) facing +X tilted 20 deg up, its back centre at Z 24; a chrome feed rod r 1.5 on three chrome struts r 0.8 to a feed horn (cone r 5 x 8, Ink mouth) 30 in front of the bowl; a G badge r 4 at the feed\'s base; a Hi-Vis U handle on the bowl back (bar r 2 x 24, posts 6 proud) with a Hull Cream plate 40 x 8 above it reading GIBBY-VISION (Ink, cap 5; 40 wide so the cap-5 word fits). Pivot = the seat point (the spigot\'s bottom on the mast\'s DishSeat), +Z up the spigot, +X the dish\'s facing (before the tilt). Sockets Grab (the handle), CablePoint (the spigot\'s side), Dent (the bowl\'s back below its centre, +Z out), Bolt_1, Bolt_2 (the spigot collar). UCX: a convex hull of the bowl, a box round the spigot. Mass 10 kg.')
    ds.add(bm_cyl(0.05, 0.14, 12), 'ChromeTrim', (0, 0, 0.07), sil='dish')
    ds.add(bm_box(0.03, 0.03, 0.03), 'ShuttleOrange', (0.055, 0, 0.10))
    DK, DR, DT, TILT = 0.20, 0.40, 0.02, 20.0                   # depth, radius, shell thickness, tilt up
    ca, sa = math.cos(math.radians(TILT)), math.sin(math.radians(TILT))
    Zb, Ub, Xb = Vector((ca, 0, sa)), Vector((-sa, 0, ca)), Vector((0, 1, 0))
    BACK = Vector((0.03, 0, 0.24))                              # the back centre (outside of the shell)
    VTX = BACK + Zb * DT                                        # the inside vertex
    DF = Matrix((Xb, Ub, Zb)).transposed().to_4x4()
    DF.translation = VTX                                        # bowl frame: x across (+Y), y up the bowl, z = its axis
    ds.add(bm_box(0.05, 0.10, 0.10, 0.008, 1), 'PanelSlate', (0.0, 0, 0.17), sil='dish')
    beam(ds, (0.0, 0, 0.20), tuple(BACK - Zb * 0.002), 0.05, 0.08, 'PanelSlate')
    zin = lambda r_: DK * (r_ / DR) ** 2
    rs_ = [0.0, 0.10, 0.20, 0.30, 0.40]
    ds.add(lathe_wind([(r_, zin(r_)) for r_ in reversed(rs_)], 16), 'HullCream', mat=DF, sil='dish', smooth_angle=70)
    ds.add(lathe_wind([(r_, zin(r_) - DT) for r_ in rs_] + [(DR, zin(DR))], 16), 'ChromeTrim', mat=DF, smooth_angle=70)
    ds.add(bm_torus(DR + 0.004, 0.015, 16, 4), 'ChromeTrim', mat=DF @ T(0, 0, DK - 0.004), smooth_angle=70)

    def back_pt(x_, y_, off=0.0):
        """A point on the bowl's back (bowl frame x, y), off along the outward normal; and that normal (dish space)."""
        r2 = x_ * x_ + y_ * y_
        k = DK / DR ** 2
        n_ = Vector((2 * k * x_, 2 * k * y_, -1.0)).normalized()
        p_ = Vector((x_, y_, k * r2 - DT)) + n_ * off
        return DF @ p_, (DF.to_3x3() @ n_).normalized()
    for k in range(6):                                          # six slate ribs on the back
        g = math.radians(60 * k + 30)
        c_, s_ = math.cos(g), math.sin(g)
        rp = [back_pt(r_ * c_, r_ * s_, 0.015)[0] for r_ in (0.07, 0.22, 0.37)]     # two pieces: a chord cuts the bowl
        for p0, p1 in zip(rp, rp[1:]):
            beam(ds, tuple(p0), tuple(p1), 0.014, 0.014, 'PanelSlate')
    # feed: rod on the axis, three chrome struts from the rim, the horn with its Ink mouth facing the bowl
    horn = DF @ Vector((0, 0, 0.30))
    ds.add(bm_cyl(0.015, 0.24, 8), 'ChromeTrim', mat=DF @ T(0, 0, 0.14))
    ds.add(lathe_wind([(0.042, 0.26), (0.05, 0.26), (0.015, 0.34)], 12), 'ChromeTrim', mat=DF, smooth_angle=50)
    ds.add(bm_disc(0.042, 12), 'Ink', mat=DF @ T(0, 0, 0.262) @ R(180, 0, 0))
    for k in range(3):
        g = math.radians(120 * k + 90)
        p0 = DF @ Vector((0.36 * math.cos(g), 0.36 * math.sin(g), zin(0.36) + 0.004))
        cord(ds, [tuple(p0), tuple(DF @ Vector((0, 0, 0.31)))], 0.008, 'ChromeTrim', 5)
    badge_lite(ds, 0.04, DF @ T(0, 0, 0.003))
    # the U handle on the back, above the centre, and the GIBBY-VISION plate above it
    hy = 0.13
    for sx in (-1, 1):
        p0, n0 = back_pt(sx * 0.12, hy)
        cord(ds, [tuple(p0), tuple(p0 + n0 * 0.06)], 0.012, 'HiVisYellow', 6)
    pb, nb = back_pt(0.0, hy)
    bar_c = (back_pt(0.12, hy)[0] + back_pt(-0.12, hy)[0]) / 2 + nb * 0.06
    m_, L_ = along(bar_c - DF.to_3x3() @ Vector((0.13, 0, 0)), bar_c + DF.to_3x3() @ Vector((0.13, 0, 0)))
    ds.add(bm_cyl(0.02, L_, 8), 'HiVisYellow', mat=m_, sil='dish')
    py0 = 0.27
    grid = [[back_pt(-0.20 + 0.40 / 3 * i, py0 - 0.04 + 0.04 * j, 0.004)[0] for i in range(4)] for j in range(3)]
    quads_ = [[grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]] for j in range(2) for i in range(3)]
    ds.add(orient(bm_tris(quads_), lambda c: -(DF.to_3x3() @ Vector((0, 0, 1)))), 'HullCream', mat=Matrix.Identity(4))
    tb = bm_text('GIBBY-VISION', 0.05, 0.37, 1)                 # read from behind: text x runs along -x of the bowl frame
    for v in tb.verts:
        v.co = back_pt(-v.co.x, py0 + v.co.y, 0.0065)[0]
    ds.add(orient(tb, lambda c: -(DF.to_3x3() @ Vector((0, 0, 1)))), 'Ink', mat=Matrix.Identity(4))
    ds.socket('Grab', tuple(bar_c))
    ds.socket('CablePoint', mat=m_on((0, 0.052, 0.07), (0, 1, 0), (0, 0, 1)))
    dp, dn = back_pt(0.0, -0.16)
    ds.socket('Dent', mat=m_on(tuple(dp), tuple(Ub), tuple(dn)))
    ds.socket('Bolt_1', mat=m_on((0, 0.052, 0.03), (0, 1, 0), (0, 0, 1)))
    ds.socket('Bolt_2', mat=m_on((0, -0.052, 0.03), (0, -1, 0), (0, 0, 1)))
    ds.col_hull([tuple(DF @ Vector((r_ * math.cos(2 * math.pi * k / 12), r_ * math.sin(2 * math.pi * k / 12), z_)))
                 for r_, z_ in ((DR + 0.015, DK), (0.12, zin(0.12) - DT)) for k in range(12)] + [tuple(BACK)])
    ds.col((0.10, 0.10, 0.14), (0, 0, 0.07))
    EVA_RADIUS.append(('SM_Antenna_Dish', 10))
    cs = Asset('SM_Antenna_CableSegment', 'Antenna cable segment: one metre along +X, slate 8-sided tube r 1.2 with two Regolith bands 4 wide at X 25 and 75 (slightly proud rings). Pivot at the start (the hose rule, from the mast\'s CablePoint to the dish\'s CablePoint, 3 m, drawn only when Broken). Open ends. No collision.', nocol=True)
    cs.add(lathe_wind([(0.012, 0.0), (0.012, 1.0)], 8), 'PanelSlate', mat=R(0, 90, 0))
    for c in (0.25, 0.75):
        cs.add(lathe_wind([(0.0128, c - 0.02), (0.0128, c + 0.02)], 8), 'Regolith', mat=R(0, 90, 0))


# ---------------------------------------------------------------- the outer zone plates
def zone_plate(a, bend):
    """Outer access plate 120 (X) x 100 (Y) x 1.5 on the hull (z 0 = the hull surface): rows across Y so it bends round
    the arc (bend = radius, None = flat), Shuttle Orange stripe across Y -15..+15, Ink seam, 8 chrome screws."""
    ys = [-0.50, -0.46, -0.30, -0.15, 0.15, 0.30, 0.46, 0.50]

    def bendp(x, y, z):
        if not bend:
            return Vector((x, y, z))
        ph = y / bend
        return Vector((x, (bend + z) * math.sin(ph), (bend + z) * math.cos(ph) - bend))

    def xr(y):
        return 0.56 if abs(y) > 0.465 else 0.60
    top = []
    for y0, y1 in zip(ys, ys[1:]):
        q = [bendp(-xr(y0), y0, 0.015), bendp(xr(y0), y0, 0.015), bendp(xr(y1), y1, 0.015), bendp(-xr(y1), y1, 0.015)]
        a.add(orient(bm_tris([q]), lambda c: bendp(0, 0, 1) - bendp(0, 0, 0) if not bend else Vector((0, c.y, c.z + bend))),
              'ShuttleOrange' if y0 == -0.15 else 'HullCream', mat=Matrix.Identity(4))
    outline = []
    for y in ys:
        outline.append((xr(y), y))
    outline = [(0.60, -0.46), (0.60, 0.46), (0.56, 0.50), (-0.56, 0.50), (-0.60, 0.46), (-0.60, -0.46), (-0.56, -0.50), (0.56, -0.50)]
    full = []
    for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]):
        for t in (0.0, 0.5) if abs(y1 - y0) > 0.3 else (0.0,):
            full.append((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t))
    walls, seam = [], []
    for k in range(len(full)):
        (x0, y0), (x1, y1) = full[k], full[(k + 1) % len(full)]
        walls.append([bendp(x0, y0, 0.0), bendp(x1, y1, 0.0), bendp(x1, y1, 0.015), bendp(x0, y0, 0.015)])
        e = Vector((x1 - x0, y1 - y0)).normalized()
        o = Vector((e.y, -e.x)) * 0.01
        seam.append([bendp(x0, y0, 0.002), bendp(x1, y1, 0.002), bendp(x1 + o.x, y1 + o.y, 0.002), bendp(x0 + o.x, y0 + o.y, 0.002)])
    up = lambda c: Vector((0, c.y, c.z + bend)) if bend else Vector((0, 0, 1))
    a.add(orient(bm_tris(walls), lambda c: Vector((c.x, c.y, 0))), 'HullCream', mat=Matrix.Identity(4))
    a.add(orient(bm_tris(seam), up), 'Ink', mat=Matrix.Identity(4))
    for sx, sy in ((-0.52, -0.42), (0.0, -0.44), (0.52, -0.42), (-0.52, 0.42), (0.0, 0.44), (0.52, 0.42), (-0.55, 0.0), (0.55, 0.0)):
        p = bendp(sx, sy, 0.015)
        nrm = up(p).normalized()
        a.add(rivet(0.012, 5), 'ChromeTrim', mat=sock_xz(p, Vector((1, 0, 0)), nrm))


def _eva_outer_plates():
    for nm, bend, where in (('SM_ZoneOut_Plate_Intact', HR, 'the wall zones (CabinPort, CabinStarboard, Hold), bent to the hull\'s r 220 arc'),
                            ('SM_ZoneOut_Plate_Intact_Flat', None, 'the engine bay (flat on the aft face)')):
        a = Asset(nm, f'Outer zone access plate, intact, for {where}: Hull Cream 120 (along +X) x 100, 1.5 proud, corner chamfers, a 1 cm Ink seam round it, eight chrome screws, its piece of the Shuttle Orange livery stripe across the middle 30 (Z 175-205 when centred at Z 190). Pivot = its centre on the hull surface, +Z out of the hull, +X along the ship. Sockets PlateSeat_Out (centre, +Z out: the hull plate\'s pivot goes here, turned 0 deg), Hole_Out (the 50 x 30 hole\'s centre, +Z out), JobPoint (= PlateSeat_Out). One UCX box.')
        zone_plate(a, bend)
        for s_ in ('PlateSeat_Out', 'Hole_Out', 'JobPoint'):
            a.socket(s_, (0, 0, 0.015))
        a.col((1.20, 1.00, 0.03), (0, 0, 0.0))
    ga = math.asin(0.50 / HR)
    EVA['plates'] = {'CabinPort': m_on((7.00, HR * math.cos(ga), ARC_C + 0.50), (1, 0, 0), (0, math.cos(ga), math.sin(ga))),
                     'CabinStarboard': m_on((7.00, -HR * math.cos(ga), ARC_C + 0.50), (1, 0, 0), (0, -math.cos(ga), math.sin(ga))),
                     'Hold': m_on((3.00, HR * math.cos(ga), ARC_C + 0.50), (1, 0, 0), (0, math.cos(ga), math.sin(ga))),
                     'EngineBay': m_on((HX0, -1.58, 1.20), (0, 0, 1), (-1, 0, 0))}


# ================================================================ 11. the CREW OUTSIDE bar and its lenses (deck axes)
def _eva_crew_bar():
    cb = Asset('SM_FlightDeck_CrewBar', 'CREW OUTSIDE bar (the threat bar\'s mirror on the glare shield): Panel Slate housing 18 long, 6 deep, 6.4 tall, its face leaning back 40 deg, chrome bezel 0.7 round an Ink face 16 x 7, Hull Cream legends CREW OUT and ADRIFT (cap 1.0) under the lenses. Sockets on the face plane (+Z out of the face, +X up): Lamp_CrewOutside (u -3.5, v +0.45), Lamp_Adrift (u +4.5, v 0); u = cm to the pilot\'s right. Pivot at the front bottom edge centre, deck axes; mount at console SOCKET_CrewBar. One UCX box.')
    p = bm_prism([(0.0, 0.0), (0.06, 0.0), (0.06, 0.064), (0.054, 0.064)], -0.09, 0.09)
    bevel_sharp(p, 0.005, 1)
    cb.add(p, 'PanelSlate', mat=R(90, 0, 0))
    o_, i_ = rrect(0.174, 0.084, 0.004, 2), rrect(0.16, 0.07, 0.0015, 2)
    cb.add(bm_band(o_ + o_[:1], i_ + i_[:1], 0.0, 0.003), 'ChromeTrim', mat=TB_D)
    cb.add(bm_flat_polys([rect(-0.08, -0.035, 0.08, 0.035)], 0.0005), 'Ink', mat=TB_D)
    text(cb, 'CREW OUT', 0.010, 'HullCream', TB_D, -0.035, -0.028, 0.0008, max_w=0.075, res=1)
    text(cb, 'ADRIFT', 0.010, 'HullCream', TB_D, 0.045, -0.028, 0.0008, max_w=0.06, res=1)
    cb.socket('Lamp_CrewOutside', mat=TB_F @ T(0.0045, 0.035, 0.0005))
    cb.socket('Lamp_Adrift', mat=TB_F @ T(0.0, -0.045, 0.0005))
    cb.col((0.06, 0.18, 0.064), (0.03, 0, 0.032))
    DIAM = [(0.0269, 0.0), (0.0, 0.0269), (-0.0269, 0.0), (0.0, -0.0269)]
    ICON = [[(x, y + 0.0062) for x, y in ngon(0.006, 8, 0, 0, 0.85)], ngon(0.0068, 8, 0, -0.0042)]
    lens_set('SM_FlightDeck_CrewLamp', DIAM, 'PanelSlate', 'SignalBlue_Glow',
             'CREW OUT lens: a diamond side 3.8 (the brief\'s 5 does not fit above its legend in the 7 cm face), 1.2 thick, chamfer 0.3, with a suited-figure icon (egg helmet, round body, 2.3 tall) 2 mm proud: Hull Cream icon off, Ink icon lit. Steady while anyone is past the hatch.',
             mark=ICON, mark_sw=('HullCream', 'Ink'), thick=(-0.009, 0.003))
    lens_set('SM_FlightDeck_AdriftLamp', rtri(0.06, 0.004, 3), 'Ink', 'HazardRed_Glow',
             'ADRIFT lens: rounded triangle side 6 pointing up with a "!" 2 mm proud (as the COLLISION lamp): Panel Slate "!" off, Ink "!" lit. Blinks 1 Hz (0.7 / 0.3) with SFX_AdriftBuzzer while anyone is adrift.',
             mark=[[(x * 0.0105, y * 0.0105) for x, y in p] for p in EXCL_CM], mark_sw=('PanelSlate', 'Ink'), thick=(-0.009, 0.003))


# ================================================================ the hold segment with the inner door cut (port wall)
def _eva_hold_airlock_segment():
    a = Asset('SM_Hold_Segment_Airlock', 'SM_Hold_Segment with the airlock\'s inner door: the port wall (+Y here) cut for the 100 x 200 stadium opening (+1 cm) at local X 0.90 (HF X 90, world y -490), Z 5-205, the port porthole at X 1.0 left out (the door has its own). Everything else as SM_Hold_Segment. Replaces the hold segment spanning world y -400..-800 (location (0, -400, 35), yaw -90, like the others). UCX as SM_Hold_Segment with the port wall and its first arc slab split round the door.')
    pts, cols = hold_path()
    cut_x0, cut_x1 = 0.30, 1.50
    port_cut = {i for i in range(len(pts) - 1) if pts[i][0][0] > 1.5 and pts[i + 1][0][0] > 1.5}   # the port wall and arc above it

    def strip(i, x0, x1, off_in, off_out):
        (p, n_), (q, m_) = pts[i], pts[i + 1]
        ip = (p[0] - n_[0] * off_in, p[1] - n_[1] * off_in); iq = (q[0] - m_[0] * off_in, q[1] - m_[1] * off_in)
        op = (p[0] + n_[0] * off_out, p[1] + n_[1] * off_out); oq = (q[0] + m_[0] * off_out, q[1] + m_[1] * off_out)
        return bm_hexa([(x0, ip[0], ip[1]), (x0, iq[0], iq[1]), (x0, oq[0], oq[1]), (x0, op[0], op[1]),
                        (x1, ip[0], ip[1]), (x1, iq[0], iq[1]), (x1, oq[0], oq[1]), (x1, op[0], op[1])])
    for i in range(len(pts) - 1):
        if i in port_cut:
            for x0, x1 in ((0, cut_x0), (cut_x1, HL)):
                a.add(strip(i, x0, x1, 0.0, 0.08), cols[i])
            cutter = bm_uv(bm_extrude(stadium(1.02, 2.02, 0.0, 1.05, 8), -0.6, 0.6), cols[i])
            bm_xf(cutter, T(0.90, 2.0, 0) @ R(90, 0, 0))
            piece = bm_uv(strip(i, cut_x0, cut_x1, 0.0, 0.08), cols[i])
            bmesh.ops.recalc_face_normals(piece, faces=piece.faces)
            a.add(bool_cut(piece, [cutter]), None, mat=Matrix.Identity(4), keep_uv=True)
        else:
            a.add(strip(i, 0, HL, 0.0, 0.08), cols[i])
    for xa, xb in ((0, 0.075), (HL / 2 - 0.075, HL / 2 + 0.075), (HL - 0.075, HL)):
        shell_strips(a, xa, xb, 0.12, 0.01, 'PanelSlate')
    a.add(bm_box(HL, HW + 0.16, 0.15), 'PanelSlate', (HL / 2, 0, -0.075))
    for y in (-1.6, 1.6):
        a.add(bm_box(HL, 0.06, 0.006), 'Starlight', (HL / 2, y, 0.003))
    for x in (0.25, HL - 0.25):
        a.add(bm_box(0.06, 3.2, 0.006), 'Starlight', (x, 0, 0.003))
    for y in (-0.8, 0.8):
        a.add(bm_box(HL, 0.08, 0.03, 0.008), 'ChromeTrim', (HL / 2, y, 0.015))
        for x in (0.5, 1.5, 2.5, 3.5):
            a.add(bm_torus(0.06, 0.016, 16, 8), 'HiVisYellow', (x, y, 0.085), (90, 0, 0))
            a.add(bm_box(0.05, 0.1, 0.03, 0.01), 'PanelSlate', (x, y, 0.035))
    for side in (-1, 1):
        for x in (1.0, 3.0):
            if side > 0 and x == 1.0:
                continue
            a.add(bm_torus(0.23, 0.045, 16, 8), 'ChromeTrim', (x, side * 1.975, 1.1), (90, 0, 0))
            a.add(bm_cyl(0.215, 0.02, 16), 'DeepSpaceGlass', (x, side * 1.99, 1.1), (90, 0, 0))
    for x in (1.0, 3.0):
        a.add(bm_cyl(0.23, 0.04, 16, bev=0.01), 'ChromeTrim', (x, 0, HOLD_TOP - 0.02))
        a.add(bm_sphere(0.18, 16, 8), 'Starlight_Glow', mat=M((x, 0, HOLD_TOP - 0.03), scale=(1, 1, 0.55)))
    a.col((HL, HW + 0.16, 0.15), (HL / 2, 0, -0.075))
    a.col((HL, 0.1, WALL_H), (HL / 2, -(HW / 2 + 0.05), WALL_H / 2))
    a.col((0.40, 0.1, WALL_H), (0.20, HW / 2 + 0.05, WALL_H / 2))
    a.col((HL - 1.40, 0.1, WALL_H), ((1.40 + HL) / 2, HW / 2 + 0.05, WALL_H / 2))
    for k in range(4):
        a0, a1 = 180 - 45 * k, 180 - 45 * (k + 1)
        am = math.radians((a0 + a1) / 2)
        chord = 2 * ARC_R * math.sin(math.radians(22.5))
        rot = R(math.degrees(am) - 90, 0, 0)
        if k == 3:                      # the port slab: split round the door, plus a short slab above it
            for x0, x1 in ((0.0, 0.40), (1.40, HL)):
                a.col((x1 - x0, chord + 0.05, 0.1), mat=T((x0 + x1) / 2, (ARC_R + 0.05) * math.cos(am), ARC_C + (ARC_R + 0.05) * math.sin(am)) @ rot)
            am2 = math.radians(33.75)
            a.col((1.0, chord / 2 + 0.05, 0.1), mat=T(0.90, (ARC_R + 0.05) * math.cos(am2), ARC_C + (ARC_R + 0.05) * math.sin(am2)) @ R(math.degrees(am2) - 90, 0, 0))
        else:
            a.col((HL, chord + 0.05, 0.1), mat=T(HL / 2, (ARC_R + 0.05) * math.cos(am), ARC_C + (ARC_R + 0.05) * math.sin(am)) @ rot)


# ================================================================ after the build loop: glass vertex alpha, checks
def eva_post_build():
    for name, ranges in EVA_GLASS.items():
        me = ASSETS[name].obj.data
        ca = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
        for p in me.polygons:
            g = any(f0 <= p.index < f1 for f0, f1 in ranges)
            for li in p.loop_indices:
                ca.data[li].color = (1.0, 1.0, 1.0, 1.0 if g else 0.0)
        me.color_attributes.active_color = ca
    ins, tested = pilot_eye_check()
    print(f'EVA PILOTEYE nose: {ins} of {tested} samples forward of the glass fall inside the windshield seen from PilotEye')
    gb = math.degrees(math.atan2(EYE_HF.z - 0.98, GLASS_X - EYE_HF.x))
    cbx = 11.50 - 0.08 + 0.054
    ct = math.degrees(math.atan2(EYE_HF.z - (1.06 + 0.064), cbx - EYE_HF.x))
    print(f'EVA CREWBAR sightline: glass bottom edge {gb:.2f} deg below PilotEye level, crew bar top {ct:.2f} deg: hides {gb - ct:.2f} deg of the glass bottom')
    for nm, kg in EVA_RADIUS:
        me = ASSETS[nm].obj.data
        c_ = Vector([(max(v.co[k] for v in me.vertices) + min(v.co[k] for v in me.vertices)) / 2 for k in range(3)])
        print(f'EVA RADIUS {nm}: {max((v.co - c_).length for v in me.vertices) * 100:.1f} cm, {kg} kg')
    evj_post_build()


# ================================================================ previews (own collection, render-hidden outside eva_renders)
EVX = 6000.0                                  # the EVA preview area: x 6000+ (clear of every other section's previews: they end by x 4,700)
SHIP = T(EVX, 0, 0)                           # the ship assembly (HF at the origin of this matrix)
AFM = Matrix.Translation((0.90, 2.00, 0.0))   # HF -> AF
EVC = None
RAIL_RUNS = {}


def esk(asset, name):
    return dict(ASSETS[asset].sockets)[name]


def arcp(x, a):
    """(point on the hull arc at X x, angle a deg from +Y (port) over the top, outward normal)."""
    c, s_ = math.cos(math.radians(a)), math.sin(math.radians(a))
    return (Vector((x, HR * c, ARC_C + HR * s_)), Vector((0, c, s_)))


def ev_lens(name, m, on):
    return inst_lamp(name + '_On', m) if on else inst(name + '_Off', m)


def place_door(AF, open_deg=0.0, frost=0, safe=True):
    inst('SM_Airlock_InnerDoor_Frame', AF)
    L = AF @ esk('SM_Airlock_InnerDoor_Frame', 'Hinge') @ R(0, 0, -open_deg)
    inst('SM_Airlock_InnerDoor_Leaf', L)
    for s_ in ('Wheel_Hold', 'Wheel_Room'):
        inst('SM_Airlock_InnerDoor_Wheel', L @ esk('SM_Airlock_InnerDoor_Leaf', s_) @ R(20 * open_deg / 100, 0, 0))
    if frost:
        inst(f'SM_Airlock_Porthole_Frost_{frost}', L @ esk('SM_Airlock_InnerDoor_Leaf', 'Frost'))
    for side in ('Hold', 'Room'):
        ev_lens('SM_Airlock_Lens_Green', AF @ esk('SM_Airlock_InnerDoor_Frame', 'Lamp_Safe_' + side), safe)
        ev_lens('SM_Airlock_Lens_Red', AF @ esk('SM_Airlock_InnerDoor_Frame', 'Lamp_Vacuum_' + side), not safe)


def place_hatch(AF, open_deg=0.0, home=False):
    H = AF @ T(HATCH_C.x, HATCH_C.y, HATCH_C.z) @ R(0, 0, 90)
    inst('SM_Airlock_OuterHatch_Frame', H)
    inst('SM_Airlock_OuterHatch_Leaf', H @ esk('SM_Airlock_OuterHatch_Frame', 'Hinge') @ R(0, 0, -open_deg))
    ev_lens('SM_Airlock_HomeLamp', H @ esk('SM_Airlock_OuterHatch_Frame', 'HomeLamp'), home)
    return H


def place_panel(m, lit):
    inst('SM_Airlock_CyclePanel', m)
    inst('SM_Airlock_CycleButton', m @ esk('SM_Airlock_CyclePanel', 'Button'))
    for s_, nm in (('Lamp_Sealed', 'Green'), ('Lamp_Cycling', 'Orange'), ('Lamp_Open', 'Red')):
        ev_lens('SM_Airlock_Lens_' + nm, m @ esk('SM_Airlock_CyclePanel', s_), s_ == lit)


def place_reel(LK, side, line=0.0, lock=False):
    """side 'Fore' / 'Aft'; line = fraction of the 25 m out."""
    nm = 'SM_TetherReel_Body' if side == 'Fore' else 'SM_TetherReel_Body_Aft'
    B = LK @ esk('SM_SuitLocker', 'Reel_' + side)
    inst(nm, B)
    inst('SM_TetherReel_Drum', B @ R(360 * line * 2500 / 107, 0, 0))
    inst('SM_TetherReel_Crank', B @ esk(nm, 'Crank') @ R(-60 * line * 23, 0, 0))
    inst('SM_TetherReel_Lever', B @ esk(nm, 'Lever') @ R(0, 40 if lock else -40, 0))
    inst('SM_TetherReel_Needle', B @ esk(nm, 'Needle') @ R(0, 0, dial_angle(1.0 - line)))
    inst('SM_TetherReel_Number_' + ('2' if side == 'Fore' else '1'), B @ esk(nm, 'Number'))


def place_locker(LK, suits=(1, 2), reels=((0.0, False), (0.0, False))):
    inst('SM_SuitLocker', LK)
    for k in suits:
        inst('SM_SuitLocker_Suit', LK @ esk('SM_SuitLocker', f'Home_Suit_{k}'))
    place_reel(LK, 'Aft', *reels[0])
    place_reel(LK, 'Fore', *reels[1])


def place_airlock(AF, door=0.0, hatch=0.0, frost=0, safe=True, lit='Lamp_Sealed', suits=(1, 2), plates=4, reels=None):
    inst('SM_Airlock_Room', AF)
    place_door(AF, door, frost, safe)
    place_hatch(AF, hatch, home=hatch > 0)
    place_panel(AF @ T(RX0, 2.45, 1.38), lit)                                 # room: aft wall by the hatch
    place_panel(AF @ T(0.85, 0.0, 1.38) @ R(0, 0, -90), lit)                  # hold side, fore of the door
    RK = AF @ T(RX1, 0.95, 0) @ R(0, 0, 180)
    inst('SM_Airlock_PlateRack', RK)
    for k in range(plates):
        inst('SM_Tool_HullPlate', RK @ esk('SM_Airlock_PlateRack', f'Home_Plate_{k + 1}'))
    for k, z_ in ((1, 1.35), (2, 1.00)):
        D = AF @ T(RX1, 2.50, z_) @ R(0, 0, 180)
        inst('SM_Airlock_DRing', D)
        inst(f'SM_TetherReel_Number_{k}', D @ esk('SM_Airlock_DRing', 'Number'))
    place_locker(AF @ T(2.10, 0, 0), suits, reels or ((0.0, False), (0.0, False)))


def suited(base, beacon=False, number=1, sil=False):
    """A crude crew stand-in (preview only; the real body is the UE mannequin) wearing the suit parts."""
    body = pv_mesh(f'pv_ev_body{len(EVA.setdefault("bodies", []))}',
                   [(bm_cyl(0.17, 1.02, 16, r2=0.15), 'ShuttleOrange', base @ T(0, 0, 0.51)),
                    (bm_cyl(0.16, 0.46, 16, r2=0.13), 'ShuttleOrange', base @ T(0, 0, 1.24)),
                    (bm_sphere(0.11, 14, 8), 'StationPanel', base @ T(0, 0, 1.62))])
    EVA['bodies'].append(body)
    os_ = [body]
    os_.append(inst('SM_Suit_Helmet', base @ T(0, 0, 1.62)))
    BP = base @ T(-0.16, 0, 1.30)
    os_.append(inst('SM_Suit_Backpack', BP))
    os_.append(ev_lens('SM_Suit_Beacon', BP @ esk('SM_Suit_Backpack', 'Beacon'), beacon))
    os_.append(inst(f'SM_Suit_Number_{number}', BP @ esk('SM_Suit_Backpack', 'Number')))
    CB = base @ T(0.15, 0, 1.28)
    os_.append(inst('SM_Suit_ChestBox', CB))
    os_.append(ev_lens('SM_Suit_ChestLamp', CB @ esk('SM_Suit_ChestBox', 'Lamp'), True))
    os_.append(inst('SM_Suit_Belt', base @ T(0, 0, 0.98)))
    for s_ in ('Number_L', 'Number_R'):
        os_.append(inst(f'SM_Suit_EarNumber_{number}', base @ T(0, 0, 1.62) @ esk('SM_Suit_Helmet', s_)))
    os_.append(inst('SM_Tether_Hook', BP @ esk('SM_Suit_Backpack', 'TetherPoint')))
    if sil:
        for o in os_:
            for slot in o.material_slots:
                slot.link = 'OBJECT'
                slot.material = MAT_SIL
    return os_


RAIL_DEV = []                           # (run, piece, deg between the piece's +Z and the surface normal under it)


def rail_run(name, pts, hoop_end=False, hoop_start=False, start_dir=None, track_off=0.002):
    """pts: (hull point, outward normal) pairs, or (rail axis point, normal, True) for corner roundings that the axis
    follows. Drawn as AGrabRail draws it: SM_GrabRail_Tube bent along the run (here one preview mesh per run with the
    tube's 8 sides, its Cabin Teal band every 25 cm of length and the 16 cm slate track 2 mm off the hull under it, the
    track's +Z = the surface normal at every point); standoffs every 100 cm where the surface is smooth (not on the corner
    roundings); an end hoop at a bare start or end (start_dir: the hoop's direction at the start). Returns the length."""
    Q = []
    for e in pts:
        p, n_ = Vector(e[0]), Vector(e[1]).normalized()
        q = p if len(e) > 2 and e[2] else p + n_ * RAIL_Z
        if Q and (q - Q[-1][0]).length < 1e-4:
            continue
        Q.append((q, n_))
    acc = [0.0]
    for (q0, _), (q1, _) in zip(Q, Q[1:]):
        acc.append(acc[-1] + (q1 - q0).length)
    L_tot = acc[-1]
    # the tube, banded by length
    tb = bmesh.new()
    rail = []

    def at(s_):
        for i in range(len(Q) - 1):
            if s_ <= acc[i + 1] + 1e-9:
                t = (s_ - acc[i]) / max(acc[i + 1] - acc[i], 1e-9)
                return Q[i][0].lerp(Q[i + 1][0], t)
        return Q[-1][0]
    for s0, s1, band in band_sections(L_tot):
        inner = [Q[i][0] for i in range(len(Q)) if s0 + 1e-6 < acc[i] < s1 - 1e-6]
        bm = tube3d([at(s0)] + inner + [at(s1)], RAIL_R, RAIL_SIDES)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if len(f.verts) == RAIL_SIDES], context='FACES_ONLY')
        rail.append((bm, 'CabinTeal' if band else 'HiVisYellow', SHIP))
    # the track: a strip 16 wide under the axis, 2 mm off the surface, square to the normal
    trk = bmesh.new()
    rows = []
    for i, (q, n_) in enumerate(Q):
        t = (Q[min(i + 1, len(Q) - 1)][0] - Q[max(i - 1, 0)][0]).normalized()
        nn = (n_ - t * n_.dot(t)).normalized()
        side = nn.cross(t).normalized() * (RAIL_TRACK_W / 2)
        f_ = q - n_ * (RAIL_Z - track_off)
        rows.append((trk.verts.new(f_ - side), trk.verts.new(f_ + side)))
    for (a0, a1), (b0, b1) in zip(rows, rows[1:]):
        trk.faces.new((a0, a1, b1, b0))
    trk.normal_update()
    for k_, f in enumerate(trk.faces):
        if f.normal.dot(Q[k_][1] + Q[k_ + 1][1]) < 0:
            f.normal_flip()
    rail.append((trk, 'PanelSlate', SHIP))
    for (q0, n0), (q1, n1) in zip(Q, Q[1:]):
        d = (q1 - q0).normalized()
        nn = n0.lerp(n1, 0.5).normalized()
        RAIL_DEV.append((name, 0, math.degrees(math.asin(min(1.0, abs(nn.dot(d)))))))
    pv_mesh('pv_ev_rail_' + name.replace(' ', '_'), rail)
    # standoffs every 100 cm along the smooth stretches
    next_so = 0.0
    for i, ((q0, n0), (q1, n1)) in enumerate(zip(Q, Q[1:])):
        L = acc[i + 1] - acc[i]
        d = q1 - q0
        while next_so <= acc[i + 1] + 1e-6:
            if n0.dot(n1) <= 0.97:
                next_so = acc[i + 1] + 0.25            # no standoff on a rounding: the next one just after it
                break
            t = (next_so - acc[i]) / L
            nn = n0.lerp(n1, t).normalized()
            inst('SM_GrabRail_Standoff', SHIP @ frame(q0.lerp(q1, t) - nn * RAIL_Z, d, nn))
            next_so += 1.0
    if hoop_end:
        (qa, _), (qb, nb) = Q[-2], Q[-1]
        inst('SM_GrabRail_EndHoop', SHIP @ frame(qb - nb * RAIL_Z, qb - qa, nb))
    if hoop_start:
        (qa, na), (qb, _) = Q[0], Q[1]
        inst('SM_GrabRail_EndHoop', SHIP @ frame(qa - na * RAIL_Z, start_dir if start_dir is not None else qa - qb, na))
    RAIL_RUNS[name] = L_tot
    return L_tot


def round_corner(A, u_in, u_out, n_in, n_out, r=0.15, steps=3):
    """Rail axis points rounding a corner of the axis path at A (incoming along u_in, leaving along u_out), radius r,
    normals blended from n_in to n_out: for concave corners (a face meeting the hull, the hull meeting a wing)."""
    u_in, u_out = Vector(u_in).normalized(), Vector(u_out).normalized()
    P0, P1 = A - u_in * r, A + u_out * r
    out = []
    for k in range(steps + 1):
        t = k / steps
        # quadratic Bezier through the corner: tangent to both legs
        p = P0 * (1 - t) ** 2 + A * 2 * t * (1 - t) + P1 * t * t
        out.append((p, Vector(n_in).lerp(Vector(n_out), t).normalized(), True))
    return out


def wrap_edge(E, n_a, n_b, steps=3):
    """Rail axis points wrapping a convex edge at hull point E from the face with normal n_a to the one with n_b (the
    axis keeps 12.5 cm off the edge)."""
    out = []
    for k in range(steps + 1):
        n_ = Vector(n_a).lerp(Vector(n_b), k / steps).normalized()
        out.append((E + n_ * RAIL_Z, n_, True))
    return out


def nose_fillet_pts(sd, z_=SILL_Z):
    """Hull points round the nose fillet at height z_ (side sd = +1 port / -1 starboard), hull end to the flat face."""
    out = []
    for th in range(0, 91, 5):
        y_ = sd * (2.20 - NOSE_R * (1 - math.cos(math.radians(th))))
        p_, n_ = nose_pt(y_, z_)
        out.append((p_, n_))
    return out


def sill_pts():
    """The windshield sill rail's hull points: across the chin's top at Z 62 (where it is convex), from the port fillet to the starboard one."""
    return [nose_pt(y_, SILL_Z) for y_ in [(2.20 - NOSE_R) * (1 - 2 * k / 20) for k in range(21)]]


def tjunction(p, n_, through, branch):
    """SM_GrabRail_TJunction at hull point p: through-tube along through, the branch toward branch."""
    X = Vector(through) - n_ * Vector(through).dot(n_)
    if n_.cross(X.normalized()).dot(Vector(branch)) < 0:
        X = -X
    inst('SM_GrabRail_TJunction', SHIP @ frame(p, X, n_))


def eva_rails():
    RAIL_DEV.clear()
    # hatch rail: RailStart (end hoop pointing aft over the ring's top), forward along the outboard face, round its r 6
    # fore edge, inboard and up the fore face, round the concave corner onto the hull at 30 deg, where the port flank starts
    RS = Vector((1.70, BL_YO, 2.28))
    Ah = arcp(2.425, 30)[0] + Vector((0, math.cos(math.radians(30)), math.sin(math.radians(30)))) * RAIL_Z   # corner on the axis
    nh = Vector((0, math.cos(math.radians(30)), math.sin(math.radians(30))))
    hatch = [(RS, Vector((0, 1, 0))), (Vector((BL_X1 - BL_RX_FACE, BL_YO, 2.28)), Vector((0, 1, 0)))]
    for th in (30, 60):
        s_, c_ = math.sin(math.radians(th)), math.cos(math.radians(th))
        hatch.append((Vector((BL_X1 - BL_RX_FACE + BL_RX_FACE * s_, BL_YO - BL_RX_FACE + BL_RX_FACE * c_, 2.28)), Vector((s_, c_, 0))))
    hatch.append((Vector((BL_X1, BL_YO - BL_RX_FACE, 2.28)), Vector((1, 0, 0))))
    hatch += round_corner(Ah, Ah - (Vector((BL_X1, BL_YO - BL_RX_FACE, 2.28)) + Vector((RAIL_Z, 0, 0))), (1, 0, 0),
                          (1, 0, 0), nh, r=0.15)
    flank_x0 = Ah.x + 0.15
    rail_run('Hatch rail', hatch, hoop_start=True, start_dir=Vector((-1, 0, 1)))     # hoop aft and up, clear of the ring
    rail_run('Port flank', [arcp(x, 30) for x in (flank_x0, 11.80)])
    # starboard flank to the aft edge, wrapping onto the aft face for the engine bay spur
    rail_run('Starboard flank', [arcp(x, 150) for x in (0.10, 11.80)])
    A75 = [30 + 7.5 * k for k in range(17)]                 # the hull's own facet angles (its arc is cut every 7.5 deg)
    rail_run('Cross-over hoop', [arcp(4.30, a) for a in A75])
    rail_run('Spine', [arcp(x, 100) for x in (0.10, 10.30)], hoop_end=True)
    rail_run('Nose ring', [arcp(11.80, a) for a in A75])
    # nose drops: down the side from the ring, a small bend forward at the sill height, round the nose fillet onto the
    # flat cab face; the sill rail runs across the face between them
    for sd in (1, -1):
        drop = [arcp(11.80, a) for a in ((30, 22.5, 15, 7.5, 0) if sd > 0 else (150, 157.5, 165, 172.5, 180))]
        drop += round_corner(Vector((11.80, sd * (2.20 + RAIL_Z), SILL_Z)), (0, 0, -1), (1, 0, 0), (0, sd, 0), (0, sd, 0), r=0.10)
        drop += nose_fillet_pts(sd)[1:]
        rail_run('Nose drop ' + ('port' if sd > 0 else 'starboard'), drop)
    rail_run('Windshield sill', sill_pts(), track_off=0.010)     # the chin's top is concave here: the track 1 cm proud
    # pod spurs: from the flank at X 775 down the side, round the concave corner onto the wing's top, out to an end hoop
    for sd in (1, -1):
        a_ = (30, 22.5, 15, 7.5, 0) if sd > 0 else (150, 157.5, 165, 172.5, 180)
        Aw = Vector((7.75, sd * (2.20 + RAIL_Z), 0.40 + RAIL_Z))
        spur = [arcp(7.75, a) for a in a_] + round_corner(Aw, (0, 0, -1), (0, sd, 0), (0, sd, 0), (0, 0, 1), r=0.15)
        spur += [(Vector((7.75, sd * 3.90, 0.40)), Vector((0, 0, 1)))]
        rail_run('Pod spur ' + ('port' if sd > 0 else 'starboard'), spur, hoop_end=True)
    # aft spurs: wrap the hull's aft edge onto the aft face (normal -X), down to end hoops
    p_, n_ = arcp(HX0, 100)
    rail_run('Nozzle spur', [arcp(0.10, 100)] + wrap_edge(p_, n_, (-1, 0, 0)) +
             [(Vector((HX0, -0.70, 3.30)), Vector((-1, 0, 0))), (Vector((HX0, -0.70, 3.10)), Vector((-1, 0, 0)))], hoop_end=True)
    p_, n_ = arcp(HX0, 150)
    rail_run('Engine bay spur', [arcp(0.10, 150)] + wrap_edge(p_, n_, (-1, 0, 0)) +
             [(Vector((HX0, -2.00, 2.10)), Vector((-1, 0, 0))), (Vector((HX0, -2.00, 1.30)), Vector((-1, 0, 0)))], hoop_end=True)
    # junctions
    tang = lambda a, s_: Vector((0, -math.sin(math.radians(a)), math.cos(math.radians(a)))) * s_   # along increasing a
    for a_, br in ((30, 1), (150, -1)):                                           # hoop meets the flanks
        p, n_ = arcp(4.30, a_)
        tjunction(p, n_, (1, 0, 0), tang(a_, br))
    p, n_ = arcp(4.30, 100)                                                        # hoop crosses the spine
    tjunction(p, n_, (1, 0, 0), tang(100, 1))
    for a_ in (30, 150):                                                           # flanks meet the nose ring and drops
        p, n_ = arcp(11.80, a_)
        tjunction(p, n_, tang(a_, 1), (-1, 0, 0))
    for a_, br in ((30, -1), (150, 1)):                                           # pod spurs leave the flanks
        p, n_ = arcp(7.75, a_)
        tjunction(p, n_, (1, 0, 0), tang(a_, br))


def place_ship(base):
    for nm in ('SM_ShipExt_Hull', 'SM_ShipExt_Nose', 'SM_ShipExt_AirlockBlister', 'SM_ShipExt_Wing', 'SM_ShipExt_Fin',
               'SM_ShipExt_Nozzle', 'SM_ShipExt_AntennaMast'):
        inst(nm, base)
    inst('SM_Antenna_Dish', base @ esk('SM_ShipExt_AntennaMast', 'DishSeat'))
    for sd, L_ in ((1, 'P'), (-1, 'S')):
        P = base @ T(7.25, sd * 4.30, 0.40) @ Matrix.Diagonal((1, sd, 1, 1))
        inst('SM_ThrusterPod_Root', P)
        K = P @ esk('SM_ThrusterPod_Root', 'Kink')
        inst('SM_ThrusterPod_Tip', K)
        inst(f'SM_ThrusterPod_Letter_{L_}', K @ esk('SM_ThrusterPod_Tip', 'Letter') @ Matrix.Diagonal((1, sd, 1, 1)))
    for k, m_ in EVA['plates'].items():
        inst('SM_ZoneOut_Plate_Intact_Flat' if k == 'EngineBay' else 'SM_ZoneOut_Plate_Intact', base @ m_)


def eva_previews():
    global EVC
    EVC = bpy.data.collections.new('PreviewEVA')
    scene.collection.children.link(EVC)
    EVC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    # ---- the ship (HF at SHIP): exterior, the airlock and the hold
    place_ship(SHIP)
    inst('SM_Hold_Segment_Airlock', SHIP)
    inst('SM_Hold_Segment', SHIP @ T(4, 0, 0))
    inst('SM_Hold_Segment', SHIP @ T(8, 0, 0))
    place_airlock(SHIP @ AFM, door=0.0, hatch=0.0, lit='Lamp_Sealed')
    eva_rails()
    # ---- the hull at the flight deck preview, for the PilotEye view (deck origin = HF X 11.50)
    FH = T(FDX, 0, 0) @ T(-11.50, 0, 0)
    for nm in ('SM_ShipExt_Hull', 'SM_ShipExt_Nose'):
        inst(nm, FH)
    CBm = T(FDX, 0, 0) @ esk('SM_FlightDeck_Console', 'CrewBar')
    inst('SM_FlightDeck_CrewBar', CBm)
    ev_lens('SM_FlightDeck_CrewLamp', CBm @ esk('SM_FlightDeck_CrewBar', 'Lamp_CrewOutside'), True)
    ev_lens('SM_FlightDeck_AdriftLamp', CBm @ esk('SM_FlightDeck_CrewBar', 'Lamp_Adrift'), True)
    # the windshield sill rail seen from the seat (the ship's own run, again)
    sp = sill_pts()
    for (p0, n0), (p1, n1) in zip(sp, sp[1:]):
        F = frame(p0, p1 - p0, (n0 + n1).normalized())
        inst('SM_GrabRail_Tube', FH @ F @ Matrix.Diagonal(((p1 - p0).length, 1, 1, 1)))
    # ---- row 1 (y 40): door states from the hold: shut, open 100, frost 1 / 2 / 3 (shut, vacuum)
    for k, (op, fr, safe) in enumerate(((0, 0, True), (100, 0, True), (0, 1, False), (0, 2, False), (0, 3, False))):
        B = T(EVX + 20 * k, 40, 0)
        inst('SM_Hold_Segment_Airlock', B)
        AF = B @ AFM
        inst('SM_Airlock_Room', AF)
        place_door(AF, op, fr, safe)
        if fr:                                   # a lit Hull Cream card in the room behind the glass (what the hold sees)
            Fm = AF @ esk('SM_Airlock_InnerDoor_Frame', 'Hinge') @ esk('SM_Airlock_InnerDoor_Leaf', 'Frost')
            pv_mesh(f'pv_ev_frostcard{k}', [(bm_box(0.02, 0.9, 0.9), 'HullCream', Fm @ T(0.6, 0, 0))])
    # ---- row 2 (y 80): hatch shut / open with the blister and room
    for k, op in enumerate((0, 110)):
        B = T(EVX + 20 * k, 80, 0)
        inst('SM_ShipExt_AirlockBlister', B)
        inst('SM_ShipExt_Hull', B)
        AF = B @ AFM
        inst('SM_Airlock_Room', AF)
        place_hatch(AF, op, home=op > 0)
        place_panel(AF @ T(RX0, 2.45, 1.38), 'Lamp_Open' if op else 'Lamp_Sealed')
        for kk, z_ in ((1, 1.35), (2, 1.00)):
            inst('SM_Airlock_DRing', AF @ T(RX1, 2.50, z_) @ R(0, 0, 180))
    # ---- row 3 (y 120): CYCLE panels, all off and each lamp lit, on a cream wall; the seal lamp pairs
    pv_mesh('pv_ev_wall3', [(bm_box(6.0, 0.1, 3.0), 'HullCream', T(EVX + 2.0, 120.05, 1.2))])
    for k, lit in enumerate((None, 'Lamp_Sealed', 'Lamp_Cycling', 'Lamp_Open')):
        place_panel(T(EVX + 0.35 * k, 120, 1.2) @ R(0, 0, -90), lit)
    for k, safe in enumerate((True, False)):
        AF = T(EVX + 2.2 + 1.6 * k, 120, -0.9)
        place_door(AF, 0, 0, safe)
    # ---- row 4 (y 160): lockers full / suit 1 out / empty, reels home FREE and end of line LOCK
    pv_mesh('pv_ev_wall4', [(bm_box(8.0, 0.1, 3.0), 'StationPanel', T(EVX + 3.0, 160.05, 1.5)),
                            (bm_box(8.0, 3.0, 0.1), 'PanelSlate', T(EVX + 3.0, 158.5, -0.05))])
    for k, (suits, reels) in enumerate((((1, 2), ((0.0, False), (0.0, False))), ((2,), ((0.48, False), (0.0, False))),
                                        ((), ((0.0, False), (1.0, True))))):
        place_locker(T(EVX + 1.6 + 1.9 * k, 160, 0), suits, reels)
    # ---- row 5 (y 200): the suit, front / side / back (beacon lit) / back (off), on Deep Space; row 6 (y 230) on cream
    for yy, card in ((200, 'DeepSpace'), (230, 'HullCream')):
        o = pv_mesh(f'pv_ev_card{yy}', [(bm_box(14.0, 0.1, 6.0), 'HullCream', T(EVX + 2.0, yy + 1.2, 1.5))])
        o.material_slots[0].link = 'OBJECT'
        o.material_slots[0].material = MAT_CARDS[card]
        for k, (rz, bcn) in enumerate(((-90, False), (180, False), (90, True), (90, False))):
            suited(T(EVX + 0.9 * k, yy, 0) @ R(0, 0, rz), beacon=bcn, number=1 + k % 2)
    # ---- row 7 (y 260): silhouettes, solid Ink on cream: suited front / side / back, a bubble-helmet passenger
    o = pv_mesh('pv_ev_silcard', [(bm_box(8.0, 0.1, 4.0), 'HullCream', T(EVX + 1.6, 261.2, 1.2))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS['HullCream']
    for k, rz in enumerate((-90, 180, 90)):
        suited(T(EVX + 0.9 * k, 260, 0) @ R(0, 0, rz), sil=True)
    px = pv_mesh('pv_ev_pax', [(bm_cyl(0.19, 1.05, 14, r2=0.15), 'Regolith', T(EVX + 2.9, 260, 0.525)),
                               (bm_cyl(0.16, 0.42, 14, r2=0.13), 'Regolith', T(EVX + 2.9, 260, 1.26)),
                               (bm_sphere(0.11, 14, 8), 'Regolith', T(EVX + 2.9, 260, 1.62)),
                               (bm_sphere(0.19, 16, 8), 'Regolith', T(EVX + 2.9, 260, 1.64)),
                               (bm_cyl(0.17, 0.05, 16), 'Regolith', T(EVX + 2.9, 260, 1.46))])
    px.material_slots[0].link = 'OBJECT'
    px.material_slots[0].material = MAT_SIL
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        EVC.objects.link(o)
    for k_, v_ in RAIL_RUNS.items():
        print(f'EVA RAIL {k_}: {v_:.2f} m')
    devs = sorted((d_ for _, _, d_ in RAIL_DEV), reverse=True)
    for nm_, _, d_ in sorted(RAIL_DEV, key=lambda e: -e[2])[:8]:
        print(f'EVA RAIL frame check: {nm_} {d_:.1f} deg')
    print(f'EVA RAIL frames: {len(devs)} segments, the surface normal within 1 deg of square to the rail on {sum(d_ < 1 for d_ in devs)}, '
          f'worst {devs[0]:.1f} deg (where the surface bends under a segment: corners, the chin flank)')
    evj_previews()                           # F6b previews (own collection)


def overlay_helmet(tile, xhair=True, wrist=True):
    """Composite T_UI_HelmetFrame (scaled to the tile), the crosshair and a wrist strip mock-up over a rendered tile."""
    import numpy as np
    p = os.path.join(OUT, 'Renders', tile)
    img = bpy.data.images.load(p)
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)
    fr = bpy.data.images.load(os.path.join(OUT, 'Textures', 'Icons', 'T_UI_HelmetFrame.png'))
    fr.scale(w, h)
    b = np.empty(w * h * 4, dtype=np.float32)
    fr.pixels.foreach_get(b)
    b = b.reshape(h, w, 4)
    a[..., :3] = a[..., :3] * (1 - b[..., 3:4]) + b[..., :3] * b[..., 3:4]

    def col(hx):
        return np.array([int(hx[i:i + 2], 16) / 255 for i in (0, 2, 4)], dtype=np.float32)
    PALC = {r['Name']: r['Hex'].lstrip('#') for r in csv.DictReader(open(os.path.join(OUT, 'Textures', 'Palette.csv')))}

    def box(x0, y0, x1, y1, c):              # y from the top
        a[h - int(y1):h - int(y0), int(x0):int(x1), :3] = col(PALC[c])
    if xhair:
        cx, cy = w / 2, h / 2
        box(cx - 9, cy - 2, cx + 9, cy + 2, 'Ink'); box(cx - 2, cy - 9, cx + 2, cy + 9, 'Ink')
        box(cx - 7, cy - 1, cx + 7, cy + 1, 'Starlight'); box(cx - 1, cy - 7, cx + 1, cy + 7, 'Starlight')
    if wrist:                                # where the HUD draws it (ToTheMoonHUD.cpp: centred, top at 0.80 x height)
        x0, y0 = 0.5 * w - 0.12 * w, 0.80 * h
        x1, y1 = x0 + 0.24 * w, y0 + 0.075 * h
        box(x0 - 2, y0 - 2, x1 + 2, y1 + 2, 'ChromeTrim')
        box(x0, y0, x1, y1, 'Ink')
        bx0, bx1, by0, by1 = x0 + 0.30 * (x1 - x0), x1 - 0.06 * (x1 - x0), y0 + 0.22 * (y1 - y0), y0 + 0.42 * (y1 - y0)
        box(bx0, by0, bx1, by1, 'PanelSlate')
        box(bx0, by0, bx0 + 0.48 * (bx1 - bx0), by1, 'HullCream')
        box(bx1 - 0.12 * (bx1 - bx0), by0, bx1, by1, 'HazardRed')
        box(x0 + 0.05 * (x1 - x0), by0, x0 + 0.25 * (x1 - x0), by1, 'Starlight')        # "TETHER" block
        for k in range(6):                                                              # PUFF pips
            px_ = x0 + 0.30 * (x1 - x0) + k * 0.07 * (x1 - x0)
            box(px_, y0 + 0.62 * (y1 - y0), px_ + 0.035 * (x1 - x0), y0 + 0.86 * (y1 - y0), 'Starlight' if k < 4 else 'PanelSlate')
    img.pixels.foreach_set(a.ravel())
    img.filepath_raw = p
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)
    bpy.data.images.remove(fr)


def eva_renders():
    if os.environ.get('EVA_NORENDER'):         # dev switch: build, export and check without the renders
        return
    EVC.hide_render = False
    keep = [(o, o.hide_render) for o in (FD_RETICLE, FD_DEPOT)]
    FD_RETICLE.hide_render = FD_DEPOT.hide_render = True

    def lamp(name, loc, e=260):
        pl = bpy.data.lights.new(name, 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc

    for k in range(5):                                          # hold and room lamps: the ship and the door row
        for x_ in (1.0, 3.0, 5.0, 7.0):
            if k == 0:
                lamp(f'EVHold{x_}', tuple(SHIP @ Vector((x_, 0, HOLD_TOP - 0.4))))
        B = T(EVX + 20 * k, 40, 0)
        lamp(f'EVDoorRow{k}', tuple(B @ Vector((1.0, -0.6, HOLD_TOP - 0.4))))
        lamp(f'EVDoorRoom{k}', tuple(B @ AFM @ Vector((0.2, 1.5, 2.1))), 120 if k < 2 else 220)
    lamp('EVRoom', tuple(SHIP @ AFM @ Vector((0.2, 1.5, 2.1))), 140)
    for k in range(2):
        lamp(f'EVHatchRoom{k}', tuple(T(EVX + 20 * k, 80, 0) @ AFM @ Vector((0.2, 1.5, 2.1))), 140)
    lamp('EVPanels', (EVX + 1.5, 117.5, 2.4), 120)
    lamp('EVLockers', (EVX + 3.5, 157.0, 2.6), 260)
    if ONLY:
        for x_, z_, e_ in ((FDX - 1.5, 3.0, 260), (FDX - 5.5, 3.0, 260), (FDX - 0.7, 2.6, 90)):
            lamp(f'DeckLamp{x_}', (x_, 0, z_), e_)

    def view_shot(fname, loc, fwd, hfov):
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.location = loc
        cam.rotation_euler = Vector(fwd).to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(hfov)
        scene.render.filepath = os.path.join(OUT, 'Renders', fname)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'

    tiles = []

    def es(loc, target, lens_=30, ortho=None):
        tiles.append(f'_ev{len(tiles):02d}.png')
        if ortho:
            cam_d.type = 'ORTHO'
            cam_d.ortho_scale = ortho
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
        cam_d.type = 'PERSP'

    W = lambda m, v: tuple(m @ Vector(v))
    AF = SHIP @ AFM
    # ---- 20: the airlock
    scene.render.resolution_x, scene.render.resolution_y = 800, 500
    es(W(AF, (0.0, 0.55, 1.55)), W(AF, (0.25, 2.75, 1.15)), 16)                 # the room from the inner door
    es(W(AF, (0.35, 2.55, 1.60)), W(AF, (0.10, 0.2, 1.05)), 16)                 # the room from the hatch
    es(W(AF, (0.9, -3.2, 1.65)), W(AF, (1.0, 0.0, 1.0)), 18)                    # the hold side: door, panel, EVA station
    for k in range(5):                                                         # door shut, open; frost 1-3 from the hold
        B = T(EVX + 20 * k, 40, 0) @ AFM
        if k < 2:
            es(W(B, (0.5, -2.4, 1.5)), W(B, (0.0, 0.0, 1.05)), 22)
        else:
            es(W(B, (0.15, -1.1, 1.62)), W(B, (0.0, 0.0, 1.60)), 30)
    for k in range(2):                                                         # hatch shut / open: inside, outside
        B = T(EVX + 20 * k, 80, 0) @ AFM
        es(W(B, (-0.2, 0.6, 1.5)), W(B, (0.2, 2.75, 1.25)), 18)
        es(W(B, (2.2, 7.6, 2.0)), W(B, (0.2, 2.9, 1.3)), 24)
    es((EVX + 0.52, 118.4, 1.25), (EVX + 0.52, 120, 1.2), 40)                  # CYCLE panels: off, SEALED, CYCLING, OPEN
    es((EVX + 3.0, 118.3, 1.30), (EVX + 3.0, 119.8, 1.15), 22)                  # seal lamps: safe / vacuum
    es((EVX + 3.5, 154.6, 1.2), (EVX + 3.5, 160, 0.7), 26)                     # lockers: full, suit 1 out, empty
    es((EVX + 1.6 - 0.9, 159.2, 1.25), (EVX + 1.6 - 0.68, 159.8, 1.0), 32)     # reel 1 at home, FREE
    es((EVX + 5.4 + 0.9, 159.2, 1.25), (EVX + 5.4 + 0.68, 159.8, 1.0), 32)     # reel 2 at the end of the line, LOCK
    contact_sheet(tiles, 4, '20_EVA_Airlock.png', '20_EVA_Airlock_Gray.png')
    # ---- 21: the suit
    tiles = []
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    for yy in (200, 230):
        es((EVX + 1.35, yy - 4.2, 1.15), (EVX + 1.35, yy, 1.0), 35)            # 1-ish m per figure, the four views
        es((EVX + 1.35, yy - 15.0, 1.15), (EVX + 1.35, yy, 1.0), 35)           # at 15 m
    es((EVX + 0.9, 255.0, 1.0), (EVX + 1.35, 260, 1.0), 35, ortho=4.2)        # silhouettes
    tiles.append(f'_ev{len(tiles):02d}.png')                                   # the helmet frame over the hold
    view_shot(tiles[-1], W(SHIP, (5.2, -1.2, 1.62)), (-4.3, 2.6, -0.35), 90)       # in the hold, looking aft-port at the EVA station
    overlay_helmet(tiles[-1])
    contact_sheet(tiles, 2, '21_EVA_Suit.png', '21_EVA_Suit_Gray.png')
    # ---- 22: the exterior
    tiles = []
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    es(W(SHIP, (6.0, 0.0, 40.0)), W(SHIP, (6.0, 0.0, 0.0)), 35, ortho=17)      # from above
    es(W(SHIP, (6.0, 25.0, 1.6)), W(SHIP, (6.0, 0.0, 1.6)), 35, ortho=17)      # port side
    es(W(SHIP, (19.0, 9.5, 6.0)), W(SHIP, (6.0, 0.0, 1.4)), 30)               # 3/4 front
    es(W(SHIP, (0.7, 6.3, 3.3)), W(SHIP, (6.5, 2.6, 2.0)), 22)               # from the hatch, forward along the port flank
    es(W(SHIP, (7.0, 2.30, 1.10)), W(SHIP, (7.4, 4.3, 0.3)), 18)              # from a cabin porthole down at the wing and pod
    es(W(SHIP, (2.0, 24.0, 6.0)), W(SHIP, (6.0, 0.0, 1.5)), 40)               # 20 m out
    # the F4 deck as built (scope, threat bar with its lenses off, the knob, the hull dial) instead of the ON ORDER plates
    f4_on = [o for k_ in ('scope', 'bar', 'bar_off', 'knob') for o in AF_FD[k_]] + DZ_FD['dial']
    f4_off = DZ_FD['blank'] + AF_RADAR_BLANK
    afc_keep = [(o, o.hide_render) for o in AFC.all_objects]
    f4_keep = [(o, o.hide_render) for o in f4_on + f4_off] + [(AFC, AFC.hide_render)]
    for o in AFC.all_objects:
        o.hide_render = True
    AFC.hide_render = False
    for o in f4_on:
        o.hide_render = False
    for o in f4_off:
        o.hide_render = True
    tiles.append(f'_ev{len(tiles):02d}.png')                                   # PilotEye, 90 deg, 8 deg down
    E = T(FDX, 0, 0) @ esk('SM_FlightDeck_Console', 'PilotSeat') @ esk('SM_FlightDeck_PilotSeat', 'PilotEye')
    view_shot(tiles[-1], E.translation, (math.cos(math.radians(-8)), 0, math.sin(math.radians(-8))), 90)
    tiles.append(f'_ev{len(tiles):02d}.png')                                   # the crew bar's sightline, close
    CB = T(FDX, 0, 0) @ esk('SM_FlightDeck_Console', 'CrewBar')
    view_shot(tiles[-1], E.translation, CB.translation + Vector((0.03, 0, 0.03)) - E.translation, 40)
    for o, h_ in afc_keep + f4_keep:
        o.hide_render = h_
    es(W(SHIP, (7.0, 4.6, 2.2)), W(SHIP, (7.0, 2.0, 1.9)), 30)                # outer plate (intact) and the port flank rail
    es(W(SHIP, (9.0, 5.6, 1.6)), W(SHIP, (7.4, 4.3, 0.8)), 30)                # pod intact, the spur's end hoop
    es(W(SHIP, (11.9, 1.9, 4.75)), W(SHIP, (10.62, 0.0, 4.98)), 30)            # mast and dish, seated: 3/4 front at bowl height
    es(W(SHIP, (-3.4, -1.8, 3.6)), W(SHIP, (-0.3, -0.6, 2.6)), 28)            # nozzle, the aft face spurs
    es(W(SHIP, (2.75, 6.3, 3.05)), W(SHIP, (1.95, 4.9, 2.33)), 30)            # RailStart close: end hoop, the r 6 edge, fore face
    es(W(SHIP, (16.2, 5.2, 2.2)), W(SHIP, (12.6, 0.0, 1.0)), 30)              # the nose 3/4: fillet, chin, sill rail
    es(W(SHIP, (8.7, -1.3, 5.25)), W(SHIP, (10.6, 0.0, 4.95)), 30)             # the dish from the spine rail (standing eye)
    contact_sheet(tiles, 4, '22_EVA_Exterior.png', '22_EVA_Exterior_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
    for o, h_ in keep:
        o.hide_render = h_
    EVC.hide_render = True


# ################################################################################################################
# F6b: the outside jobs (Docs/Art/EVA_Brief.md sections 13-15, 19, 20). Section 'EVAJobs': `--only EVAJobs` exports
# and renders only these (plus the three F3 junk meshes, which get their F6b sockets here). evj_meshes() runs at the
# end of eva_meshes(), evj_previews() at the end of eva_previews(), evj_post_build() at the end of eva_post_build(),
# evj_renders() from the main script. Scope (producer, 17 Dec 2026, after the ship redesign call): the four outside
# tools, the lanyard coil, the tool board as a stand-alone mesh (no placement in the level yet), the rivet, the
# riveted-plate and banged-out decals, the junk sockets and the FX shard colours. Not built here: the thruster pod
# states and the nose's riveted gasket (both change with the new nose and thrusters), the outer damage states.
# Tool frames: Blender = Unreal here (the FBX flip only turns +Y over; every tool is drawn about its XZ plane).
# ################################################################################################################
EVJ = {}                                  # preview data shared by evj_previews / evj_renders
EVJ_BUDGET = {'SM_Tool_Mallet': 600, 'SM_Tool_RivetGun': 1400, 'SM_Tool_Scraper': 500, 'SM_Tool_PryBar': 400,
              'SM_Tool_LanyardCoil': 96, 'SM_Airlock_ToolBoard': 2000, 'SM_ZoneOut_Rivet': 40,
              'SM_ZoneOut_RivetedPlate': 650, 'SM_ZoneOut_BangedOut': 200, 'SM_ZoneOut_BangedOut_Flat': 200}
LX = R(0, 90, 0)                          # lathe z -> +X (tools whose handle runs along +X)


def evj_fr(pos, X, Zh=(0, 0, 1)):
    """Orthonormal matrix at pos with +X along X and +Z as near Zh as it can be (frame() is defined after the meshes)."""
    X = Vector(X).normalized()
    Z = Vector(Zh) - X * Vector(Zh).dot(X)
    return sock_xz(Vector(pos), X, Z)


def evj_wrap(a, s, cap, sw, r, a_deg, z, M, max_w=None):
    """Baked text (res 1) wrapped round a Z cylinder r in frame M, centred on angle a_deg (0 = +X), cap line on z."""
    b = bm_text(s, cap, max_w, 1)
    for v in b.verts:
        g = math.radians(a_deg) + v.co.x / r
        v.co = Vector((r * math.cos(g), r * math.sin(g), z + v.co.y))
    b.normal_update()
    a.add(b, sw, mat=M)


def evj_seg_groups(a, pts, r, prefix):
    """Silhouette groups for a bent bar: one box of points round each segment (keeps a hook's hull a hook)."""
    offs = [Vector((0, sy * r, sz * r)) for sy in (-1, 1) for sz in (-1, 1)] + [Vector((0, 0, 0))]
    for k, (p0, p1) in enumerate(zip(pts, pts[1:])):
        d = (Vector(p1) - Vector(p0)).normalized()
        n = Vector((-d.z, 0, d.x))
        a.groups[f'{prefix}{k}'] = [Vector(p) + n * s * r + Vector((0, sy * r, 0)) for p in (p0, p1) for s in (-1, 1) for sy in (-1, 1)]


def evj_meshes():
    global SECTION
    SECTION = 'EVAJobs'
    _evj_mallet()
    _evj_rivet_gun()
    _evj_scraper()
    _evj_pry_bar()
    _evj_lanyard()
    _evj_board()
    _evj_rivet_decals()
    _evj_junk_sockets()
    _evj_fx_shards()


# ---------------------------------------------------------------- 14. the mallet "The Persuader" (2 kg)
MA_HEAD = 0.43                            # head centre on X (the brief's +30, moved with the pivot: see the note)


def _evj_mallet():
    a = Tool('SM_Tool_Mallet', 'The Persuader: a giant 60s carpenter\'s mallet, 2 kg. Walnut handle r 2.2 with a Hi-Vis grip sleeve r 2.6 (X -9.5..+9), a walnut barrel head r 7.7 x 18 across the handle\'s end (along Z, centre X +43, 12 segments, slightly barrelled) with chrome striking faces r 7.3 x 2 on both ends, THE PERSUADER burned in (Ink cap 1.6) on the head\'s +Y side. Pivot = the Hi-Vis grip\'s centre (the hand): +X along the handle to the head, +Z = the striking direction (the +Z face). The brief draws the sleeve at X -22..-4 with the pivot at 0 (13 cm off the sleeve); every brief X here is +13 so the hand holds the sleeve. Sockets Grip, Face (the +Z face centre, +Z out: the clang), Lanyard (the butt, +X out of it). UCX: handle box, 12-sided head hull. Mass 2 kg, CCD on.')
    a.add(lathe_wind([(0.0, -0.095), (0.020, -0.095), (0.026, -0.088), (0.026, 0.085), (0.022, 0.09)], 10), 'HiVisYellow',
          mat=LX, sil='handle', smooth_angle=50)
    a.add(lathe_wind([(0.022, 0.09), (0.022, MA_HEAD - 0.06)], 10), 'WalnutVeneer', mat=LX, sil='handle', smooth_angle=50)
    HC = T(MA_HEAD, 0, 0)
    a.add(lathe_wind([(0.072, -0.09), (0.077, -0.03), (0.077, 0.03), (0.072, 0.09)], 12), 'WalnutVeneer', mat=HC,
          sil='head', smooth_angle=35)
    for Rm in (Matrix.Identity(4), R(180, 0, 0)):
        a.add(lathe_wind([(0.073, 0.09), (0.073, 0.104), (0.066, 0.11), (0.0, 0.11)], 12), 'ChromeTrim', mat=HC @ Rm,
              sil='head', smooth_angle=50)
    text(a, 'THE PERSUADER', 0.016, 'Ink', sock_xz(Vector((MA_HEAD, 0.0778, 0.0)), (0, 0, 1), (0, 1, 0)), 0, 0, 0,
         max_w=0.175, res=1)
    a.socket('Grip')
    a.socket('Face', (MA_HEAD, 0, 0.11))
    a.socket('Lanyard', mat=m_on((-0.095, 0, 0), (-1, 0, 0), (0, 0, 1)))
    a.col((MA_HEAD - 0.06 + 0.095, 0.052, 0.052), ((MA_HEAD - 0.06 - 0.095) / 2, 0, 0))
    a.col_hull([(MA_HEAD + 0.077 * math.cos(2 * math.pi * k / 12), 0.077 * math.sin(2 * math.pi * k / 12), z_)
                for z_ in (-0.11, 0.11) for k in range(12)])
    EVA_RADIUS.append(('SM_Tool_Mallet', 2))


# ---------------------------------------------------------------- 14. the rivet gun "Pop-Pop Riveteer" (3 kg)
RG_Z = 0.11                               # body / barrel axis height above the grip centre
RG_BODY = [(0.0, -0.08), (0.032, -0.074), (0.052, -0.058), (0.066, -0.032), (0.070, 0.0), (0.066, 0.04), (0.055, 0.085),
           (0.040, 0.13), (0.026, 0.165), (0.020, 0.182)]          # (r, x): the teardrop, fat at the back
RG_BARREL = [(0.020, 0.178), (0.020, 0.192), (0.032, 0.192), (0.032, 0.205), (0.020, 0.205), (0.020, 0.222), (0.029, 0.222),
             (0.029, 0.234), (0.020, 0.234), (0.020, 0.250), (0.026, 0.250), (0.026, 0.261), (0.020, 0.261), (0.020, 0.284),
             (0.035, 0.300), (0.031, 0.303)]
RG_MUZZLE = 0.303
RG_FIN = [(-0.025, 0.040), (-0.075, 0.040), (-0.118, 0.112), (-0.092, 0.112)]   # (x, radial): swept back
RG_BAT_X = 0.095


def _evj_rivet_gun():
    a = Tool('SM_Tool_RivetGun', 'Pop-Pop Riveteer: a 60s toy ray gun that rivets, 3 kg. Hi-Vis grip r 2.6 x 14 raked back 15 deg; Shuttle Orange teardrop body 26 long (X -8..+18, r 7 at the back third, 16 segments) with three swept chrome fins at the back (upper left, upper right, under: a tail skid); chrome barrel r 2.0 (X +18..+30) with three chrome rings r 3.2 / 2.9 / 2.6 stepped down and a flared muzzle r 3.5 with an Ink bore; an Ink magazine tube r 2.5 x 16 along the top with six chrome rivet heads; an Ink battery r 4 x 11 under the body ahead of the grip with a Hull Cream band BATTERY NOT INCLUDED. / THIS ONE WAS. (Ink cap 0.9, on the +Y side); Ink trigger. Pivot = the grip centre: +X along the barrel, +Z up. Sockets Grip, Muzzle (the bore mouth, +X out: the rivet sparks), Lanyard (the grip\'s butt, +X out of it). UCX: body + battery + grip hull, barrel box. Mass 3 kg, CCD on.')
    a.add(lathe_wind([(0.0, -0.07), (0.021, -0.07), (0.026, -0.062), (0.026, 0.07)], 10), 'HiVisYellow', mat=R(0, 15, 0),
          sil='grip', smooth_angle=50)
    BA = T(0, 0, RG_Z) @ LX
    a.add(lathe_wind([(r_, x_) for r_, x_ in RG_BODY], 16), 'ShuttleOrange', mat=BA, sil='body', smooth_angle=50)
    a.add(lathe_wind(RG_BARREL, 10), 'ChromeTrim', mat=BA, sil='barrel', smooth_angle=50)
    a.add(lathe_wind([(0.031, 0.303), (0.012, 0.296), (0.0, 0.296)], 10), 'Ink', mat=BA, smooth_angle=50)
    for ang in (60, 180, 300):
        a.add(bm_extrude(RG_FIN, -0.003, 0.003), 'ChromeTrim', mat=T(0, 0, RG_Z) @ R(90 - ang, 0, 0), sil=f'fin{ang}', **FLAT)
    p0, p1 = Vector((-0.03, 0, RG_Z + 0.083)), Vector((0.13, 0, RG_Z + 0.053))
    m_, L_ = along(p0, p1)
    a.add(lathe_wind([(0.0, -L_ / 2), (0.025, -L_ / 2), (0.025, L_ / 2), (0.0, L_ / 2)], 8), 'Ink', mat=m_, sil='mag')
    d = (p1 - p0).normalized()
    n = Vector((-d.z, 0, d.x))
    for k in range(6):
        p = p0 + (p1 - p0) * ((k + 0.5) / 6) + n * 0.021
        a.add(rivet(0.011, 6), 'ChromeTrim', mat=sock_xz(p, d, n))
    BT = T(RG_BAT_X, 0, 0)
    a.add(lathe_wind([(0.0, -0.025), (0.036, -0.025), (0.040, -0.021), (0.040, 0.0)], 12), 'Ink', mat=BT, sil='battery', smooth_angle=50)
    a.add(lathe_wind([(0.040, 0.0), (0.040, 0.046)], 12), 'HullCream', mat=BT, sil='battery', smooth_angle=50)
    a.add(lathe_wind([(0.040, 0.046), (0.040, 0.085)], 12), 'Ink', mat=BT, sil='battery', smooth_angle=50)
    evj_wrap(a, 'BATTERY NOT INCLUDED.', 0.009, 'Ink', 0.0406, 90, 0.031, BT, max_w=0.15)
    evj_wrap(a, 'THIS ONE WAS.', 0.009, 'Ink', 0.0406, 90, 0.015, BT, max_w=0.15)
    a.add(bm_box(0.010, 0.008, 0.032, 0.003, 1), 'Ink', (0.042, 0, 0.034), (0, 20, 0))
    a.socket('Grip')
    a.socket('Muzzle', (RG_MUZZLE, 0, RG_Z))
    s15, c15 = math.sin(math.radians(15)), math.cos(math.radians(15))
    a.socket('Lanyard', mat=evj_fr((-0.07 * s15, 0, -0.07 * c15), (-s15, 0, -c15), (1, 0, 0)))
    hull = []
    for x_, r_ in ((-0.07, 0.045), (0.0, 0.07), (0.10, 0.047), (0.18, 0.02)):
        hull += [(x_, r_ * math.cos(2 * math.pi * k / 8), RG_Z + r_ * math.sin(2 * math.pi * k / 8)) for k in range(8)]
    hull += [(RG_BAT_X + sx * 0.04, sy * 0.04, -0.025) for sx in (-1, 1) for sy in (-1, 1)]
    hull += [(-0.07 * s15 + sx * 0.026, sy * 0.026, -0.07 * c15) for sx in (-1, 1) for sy in (-1, 1)]
    a.col_hull(hull)
    a.col((0.125, 0.07, 0.07), (0.24, 0, RG_Z))
    EVA_RADIUS.append(('SM_Tool_RivetGun', 3))


# ---------------------------------------------------------------- 14. the scraper (1 kg, long handle)
SC_HEAD = [(0.95, -0.020), (1.04, -0.012), (1.04, 0.012), (0.95, 0.020)]   # (x, z): the wedge, thinning to the blade


def _evj_scraper():
    a = Tool('SM_Tool_Scraper', 'JUNK-B-GONE: a 60s long-handled windshield squeegee, 1 kg. Hi-Vis grip sleeve r 2.2 x 16 (X -8..+8), chrome tube handle r 1.6 to X +95, a Cabin Teal wedge head 36 wide (Y) x 9 (X 95-104), 4 thick at the back thinning to 2.4, an Ink rubber blade 36 x 1.2, 3 proud of the head\'s front edge (X 104-107), JUNK-B-GONE (Hull Cream, cap 1.6) on the head\'s back (-Z: the side you see while the blade is on the glass). Pivot = the grip\'s centre: +X along the handle to the blade, +Z = the blade\'s working face normal. Sockets Grip, Blade (the blade\'s middle on its working face, +Z out: the scrape contact), Lanyard (the grip\'s butt, +X out of it). UCX: handle box, head box. Mass 1 kg, CCD on.')
    a.add(lathe_wind([(0.0, -0.08), (0.017, -0.08), (0.022, -0.074), (0.022, 0.078), (0.017, 0.082)], 8), 'HiVisYellow',
          mat=LX, sil='handle', smooth_angle=50)
    a.add(lathe_wind([(0.016, 0.075), (0.016, 0.955)], 8), 'ChromeTrim', mat=LX, sil='handle', smooth_angle=50)
    a.add(bm_extrude(SC_HEAD, -0.18, 0.18), 'CabinTeal', mat=R(90, 0, 0), sil='head', **FLAT)
    a.add(bm_box(0.035, 0.36, 0.012, 0.003, 1), 'Ink', (1.0525, 0, 0), sil='head')
    up = Vector((0.09, 0, 0.008)).normalized()                             # along the back face toward the blade
    out = Vector((0, 1, 0)).cross(up)                                       # = right x up: out of the -Z face
    text(a, 'JUNK-B-GONE', 0.016, 'HullCream', sock_xz(Vector((0.995, 0, -0.016)) + out * 0.0006, (0, 1, 0), out),
         0, 0, 0, max_w=0.30, res=1)
    a.socket('Grip')
    a.socket('Blade', (1.06, 0, 0.006))
    a.socket('Lanyard', mat=m_on((-0.08, 0, 0), (-1, 0, 0), (0, 0, 1)))
    a.col((1.035, 0.044, 0.044), ((0.955 - 0.08) / 2, 0, 0))
    a.col((0.12, 0.36, 0.04), (1.01, 0, 0))
    EVA_RADIUS.append(('SM_Tool_Scraper', 1))


# ---------------------------------------------------------------- 14. the pry bar (3 kg)
PB_C, PB_R, PB_HEX = Vector((0.49, 0, 0.07)), 0.07, 0.0175


def pb_arc(th):
    return PB_C + Vector((math.cos(math.radians(th)), 0, math.sin(math.radians(th)))) * PB_R


def _evj_pry_bar():
    a = Tool('SM_Tool_PryBar', 'A classic crowbar, 3 kg: Ink hex shank 3.5 across (X -11.5..+49), Hi-Vis grip sleeve 5 across (X -10.5..+11.5), the +X end curling 160 deg up (+Z) round a 7 cm bend into a split chrome claw (two prongs) pointing back at the holder, the -X end a flat chrome chisel 4.5 long bent 15 deg up; a chrome split ring round the shank at X -10 with a Hull Cream tag 6 x 3.5 hanging under it: PRY HERE / (NOT HERE) (Ink cap 0.9, on the -Y side). Pivot = the Hi-Vis grip\'s centre (the brief\'s X are +19 so the hand holds the sleeve): +X toward the claw, +Z = the claw\'s curl. Sockets Grip, Claw (the claw tip, +X along the tip\'s direction = the pull, +Z out of the curl), Lanyard (the split ring, +X out of the chisel end). UCX: shank box, claw hull. Mass 3 kg, CCD on.')
    a.add(tube3d([(-0.105, 0, 0), (0.115, 0, 0)], 0.025, 6), 'HiVisYellow', sil='grip', smooth_angle=40)
    path = [Vector((-0.115, 0, 0)), Vector((0.49, 0, 0))] + [pb_arc(t) for t in (-67.5, -45, -22.5, 0, 22.5)]
    a.add(tube3d(path, PB_HEX, 6), 'Ink', smooth_angle=40)
    claw = [pb_arc(t) for t in (22.5, 41, 55)]
    a.add(tube3d(claw, PB_HEX, 6), 'ChromeTrim', smooth_angle=40)
    for sy in (-1, 1):
        a.add(tube3d([pb_arc(50) + Vector((0, sy * 0.008, 0)), pb_arc(72) + Vector((0, sy * 0.010, 0))], 0.0075, 4),
              'ChromeTrim', **FLAT)
    evj_seg_groups(a, path[1:] + claw[1:] + [pb_arc(72)], PB_HEX + 0.002, 'claw')
    c15, s15 = math.cos(math.radians(15)), math.sin(math.radians(15))
    B, cdir, tdir = Vector((-0.115, 0, 0)), Vector((-c15, 0, s15)), Vector((s15, 0, c15))
    cp = [B + cdir * s_ + Vector((0, sy * hy, 0)) + tdir * st * ht for s_, hy, ht in ((0.0, 0.0175, 0.0152), (0.045, 0.014, 0.002))
          for sy in (-1, 1) for st in (-1, 1)]
    cb = bmesh.new()
    bmesh.ops.convex_hull(cb, input=[cb.verts.new(p) for p in cp])
    bmesh.ops.recalc_face_normals(cb, faces=cb.faces)
    a.add(cb, 'ChromeTrim', sil='chisel', **FLAT)
    a.add(bm_torus(0.021, 0.0015, 6, 3), 'ChromeTrim', mat=T(-0.10, 0, 0) @ LX)   # 6 x 3: the 400 budget
    a.add(bm_torus(0.005, 0.0012, 4, 3), 'ChromeTrim', mat=T(-0.10, 0, -0.026) @ R(90, 0, 0))
    a.add(bm_box(0.06, 0.003, 0.035), 'HullCream', (-0.10, 0, -0.049), sil='tag')
    TG = sock_xz(Vector((-0.10, -0.0016, -0.049)), (1, 0, 0), (0, -1, 0))
    text(a, 'PRY HERE', 0.009, 'Ink', TG, 0, 0.0065, 0, max_w=0.057, res=1)
    text(a, '(NOT HERE)', 0.009, 'Ink', TG, 0, -0.0075, 0, max_w=0.057, res=1)
    a.socket('Grip')
    tip = pb_arc(72)
    g = math.radians(72)
    a.socket('Claw', mat=sock_xz(tip, (-math.sin(g), 0, math.cos(g)), (math.cos(g), 0, math.sin(g))))
    a.socket('Lanyard', mat=m_on((-0.10, 0, 0), (-1, 0, 0), (0, 0, 1)))
    a.col((0.65, 0.035, 0.035), (0.165, 0, 0))
    a.col_hull([tuple(PB_C + Vector((math.cos(math.radians(t)), 0, math.sin(math.radians(t)))) * (PB_R + s * PB_HEX)
                      + Vector((0, sy * PB_HEX, 0))) for t in range(-90, 73, 27) for s in (-1, 1) for sy in (-1, 1)])
    EVA_RADIUS.append(('SM_Tool_PryBar', 3))


# ---------------------------------------------------------------- 14. the lanyard coil
def _evj_lanyard():
    a = Asset('SM_Tool_LanyardCoil', 'Lanyard segment: a coiled phone cord 10 cm along +X: Cabin Teal wire r 0.4 (three-sided) in a helix r 1.4, 4 turns, both ends on the axis (plain tube) so segments chain end to end. Pivot at the start. Drawn like the hose rule: a 60 cm tether of these from a tool\'s Lanyard socket to the belt clip, each segment stretched along X to its span (the coil opens up: good). No collision.', nocol=True)
    pts = [Vector((0, 0, 0))]
    for k in range(15):                         # 14 helix segments over 4 turns + 2 end runs = 16 x 6 = 96 tris
        g = math.radians(45 + 1440 * k / 14)
        pts.append(Vector((0.01 + 0.08 * k / 14, 0.014 * math.cos(g), 0.014 * math.sin(g))))
    pts.append(Vector((0.10, 0, 0)))
    tb = tube3d(pts, 0.004, 3)
    caps = [f for f in tb.faces if len(f.verts) == 3]        # the two end caps (the sides are quads)
    bmesh.ops.delete(tb, geom=caps, context='FACES')          # open ends (the next segment starts there)
    a.add(tb, 'CabinTeal', smooth_angle=70)


# ---------------------------------------------------------------- 13. the outside tool board (stand-alone)
# EVA_Brief Review 1 (F6d): 104 wide (was 120) so its chrome edge is about 9 cm clear of the hold's porthole rings each
# side. The 115 cm scraper cannot fit inside 104 x 90 at any angle (head 36 wide), so it hangs head-down on the right:
# its handle up the board's right edge, the head 25-37 cm below the board (where there is no porthole ring). The other
# four fit inside 80 tall, so the height stays 80.
BRD_W, BRD_H = 1.04, 0.80
BF = FACE['+X']                           # board drawing frame: u = reader's right (+Y), v = up (+Z), z = out (+X)
BRD_IN = rect(-BRD_W / 2 + 0.015, 0.015, BRD_W / 2 - 0.015, BRD_H - 0.015)
_c12, _s12 = math.cos(math.radians(12)), math.sin(math.radians(12))
SCR_U, SCR_V = 0.44, 0.69                 # the scraper's grip centre (head down)
EVJ_HOME = {                              # each tool's pivot in its home pose (board local: x out, y = u, z = v)
    'Scraper': ('SM_Tool_Scraper', sock_xz(Vector((0.073, SCR_U, SCR_V)), (0, 0, -1), (-1, 0, 0))),
    'Mallet': ('SM_Tool_Mallet', sock_xz(Vector((0.13, -0.395, 0.265)), (0, 0, 1), (0, 1, 0))),
    'RivetGun': ('SM_Tool_RivetGun', sock_xz(Vector((0.15, 0.063, 0.523)), (0, -1, 0), (0, 0, 1))),
    'PryBar': ('SM_Tool_PryBar', sock_xz(Vector((0.078, -0.30, 0.11)), (0, _c12, _s12), (0, -_s12, _c12))),
    'Wrench': ('SM_Tool_Wrench', sock_xz(Vector((0.068, 0.33, 0.28)), (0, 0, 1), (1, 0, 0))),
}
EVJ_LPEG = {'Mallet': (-0.33, 0.20), 'Scraper': (0.36, 0.74), 'RivetGun': (0.253, 0.683), 'PryBar': (-0.15, 0.04),
            'Wrench': (0.24, 0.05)}


def evj_tool_polys(key):
    """The tool's halo outlines in board (u, v) at its home pose."""
    nm, H = EVJ_HOME[key]
    if nm == 'SM_Tool_Wrench':
        return [hull2d([((H @ Vector((x, y, 0))).y, (H @ Vector((x, y, 0))).z) for x, y in p]) for p in WR_SIL]
    return [hull2d([((H @ p).y, (H @ p).z) for p in pts]) for pts in ASSETS[nm].groups.values()]


def evj_poly_gap(A, B):
    """Clearance between two convex polygons (negative when they overlap)."""
    def inside(p, P):
        P = ccw(P)
        return all((P[(i + 1) % len(P)][0] - P[i][0]) * (p[1] - P[i][1]) - (P[(i + 1) % len(P)][1] - P[i][1]) * (p[0] - P[i][0]) >= 0
                   for i in range(len(P)))

    def seg_d(p, a_, b_):
        p, a_, b_ = Vector(p), Vector(a_), Vector(b_)
        ab = b_ - a_
        t = max(0.0, min(1.0, (p - a_).dot(ab) / max(ab.length_squared, 1e-12)))
        return (p - (a_ + ab * t)).length
    if any(inside(p, B) for p in A) or any(inside(p, A) for p in B):
        return -1.0
    return min(min(seg_d(p, Q[i], Q[(i + 1) % len(Q)]) for p in P for i in range(len(Q))) for P, Q in ((A, B), (B, A)))


def evj_peg(a, u, v, x_end, up=0.022, r=0.009):
    """A chrome J-peg: a rod out of the board's face at (u, v) to x_end, with an upturned tip."""
    a.add(bm_cyl(r, x_end - 0.04, 6), 'ChromeTrim', mat=T((0.04 + x_end) / 2, u, v) @ LX)
    a.add(bm_cyl(r, up, 6), 'ChromeTrim', (x_end - r, u, v + up / 2))


def _evj_board():
    a = Asset('SM_Airlock_ToolBoard', 'Outside tool board (the F5 shadow board\'s sibling), stand-alone: Panel Slate board 104 W x 80 H x 3 (1 off the wall; Review 1 F6d: 104 wide, about 9 cm clear of the hold\'s porthole rings each side), chrome edge strip round it; a Hull Cream header plate 90 x 14 above it (v 82-96, centred) with the G badge r 5, OUTSIDE TOOLS (Ink cap 6) and HOLD ON TO TOOLS. AND SHIP. (Ink cap 1.5); Hull Cream halos 1.2 cm larger than each tool in its home pose, 1 mm proud; chrome J-pegs under every tool; a chrome lanyard peg beside each. Layout seen from the room: the mallet (head up) at the left, the rivet gun (barrel left) top middle, the pry bar along the bottom (rising diagonal, claw up at the right), the second wrench (jaw up, on a peg through its ring) right of the pry bar, and the scraper head-down up the right edge (grip at the top on two pegs; the 115 cm scraper cannot fit inside the board at any angle, so its head hangs 25 to 37 cm below the board\'s bottom right, where the porthole rings are not; leave 40 cm of clear wall under the board\'s right half). Pivot = the board\'s bottom centre on the wall: +X out of the wall, +Z up, +Y = the reader\'s right. Sockets Home_Mallet, Home_RivetGun, Home_Scraper, Home_PryBar, Home_Wrench (each tool\'s pivot in its home pose), LanyardPeg_<Tool> (the peg tips, +X out). One UCX box round the board slab; every tool at home is 1 cm or more clear of it.')
    a.add(bm_extrude(rrect(BRD_W, BRD_H, 0.06, 3, 0, BRD_H / 2), 0.01, 0.04, back=False), 'PanelSlate', mat=BF)
    a.add(bm_rim(rrect(BRD_W + 0.004, BRD_H + 0.004, 0.062, 3, 0, BRD_H / 2), rrect(BRD_W - 0.03, BRD_H - 0.03, 0.045, 3, 0, BRD_H / 2), 0.01, 0.0415),
          'ChromeTrim', mat=BF)
    HDX = 0.0                             # centred: nothing hangs over the top any more (was -0.10)
    a.add(bm_extrude(rrect(0.90, 0.14, 0.02, 2, HDX, 0.89), 0.01, 0.02, cham=0.003, back=False), 'HullCream', mat=BF)
    badge(a, 0.05, BF @ T(HDX - 0.39, 0.89, 0.0205))
    text(a, 'OUTSIDE TOOLS', 0.06, 'Ink', BF, HDX + 0.055, 0.905, 0.0205, max_w=0.72)
    text(a, 'HOLD ON TO TOOLS. AND SHIP.', 0.015, 'Ink', BF, HDX + 0.055, 0.845, 0.0205, max_w=0.72, res=1)
    polys = {k: evj_tool_polys(k) for k in EVJ_HOME}
    halo(a, [p for ps in polys.values() for p in ps], 0.041, frame=BF, clip_rect=BRD_IN)
    EVJ['board_polys'] = polys
    # pegs under the tools (u, v of the rod's centre, rod end x)
    sv = SCR_V - 0.08 - 0.012                                               # under the grip sleeve's lower end
    pegs = [(SCR_U - 0.028, sv, 0.105), (SCR_U + 0.028, sv, 0.105),          # scraper: either side of the tube
            (-0.455, 0.609, 0.22), (-0.335, 0.609, 0.22),                   # mallet: under the head, either side of the handle
            (-0.177, 0.604, 0.19), (-0.032, 0.489, 0.215),                  # rivet gun: under the barrel, under the battery
            (0.33, 0.139, 0.095)]                                           # wrench: through its ring
    for x_, off in ((0.02, 0.034), (0.33, 0.0265)):                          # pry bar: under the grip, under the shank
        pegs.append((-0.30 + x_ * _c12 + _s12 * off, 0.11 + x_ * _s12 - _c12 * off, 0.123))
    for u_, v_, xe in pegs:
        evj_peg(a, u_, v_, xe, up=0.03 if xe > 0.15 else 0.022)
    for k, (u_, v_) in EVJ_LPEG.items():                                    # lanyard pegs: a rod with a knob
        a.add(bm_cyl(0.007, 0.035, 6), 'ChromeTrim', mat=T(0.0575, u_, v_) @ LX)
        a.add(bm_cyl(0.012, 0.006, 8), 'ChromeTrim', mat=T(0.075, u_, v_) @ LX)
        a.socket(f'LanyardPeg_{k}', (0.078, u_, v_))
    for k, (nm, H) in EVJ_HOME.items():
        a.socket(f'Home_{k}', mat=H)
    a.col((0.03, BRD_W, BRD_H), (0.025, 0, BRD_H / 2))


# ---------------------------------------------------------------- 15. rivets and the decal set
def evj_plate_pt(x, y, z, bend):
    """A point z above the outer zone plate's real top (zone_plate's flat row facets, not the arc), relative to the
    plate's Hole_Out / PlateSeat_Out point (0, 0, 0.015). bend None = the flat engine bay plate."""
    if not bend:
        return Vector((x, y, z))
    ys = [-0.50, -0.46, -0.30, -0.15, 0.15, 0.30, 0.46, 0.50]

    def bp(yy):
        ph = yy / bend
        return Vector((0, (bend + 0.015) * math.sin(ph), (bend + 0.015) * math.cos(ph) - bend))
    i = max([0] + [k for k in range(len(ys) - 1) if ys[k] <= y])
    i = min(i, len(ys) - 2)
    A, B = bp(ys[i]), bp(ys[i + 1])
    t = (y - ys[i]) / (ys[i + 1] - ys[i])
    P = A + (B - A) * t
    d = (B - A).normalized()
    n = Vector((0, -d.z, d.y))
    if n.z < 0:
        n = -n
    return Vector((x, P.y, P.z)) + n * z - Vector((0, 0, 0.015))


def evj_on_plate(a, bm, sw, bend, **kw):
    for v in bm.verts:
        v.co = evj_plate_pt(v.co.x, v.co.y, v.co.z, bend)
    bm.normal_update()
    a.add(bm, sw, mat=Matrix.Identity(4), **kw)


def _evj_rivet_decals():
    rv = Asset('SM_ZoneOut_Rivet', 'Rivet head: a chrome dome r 2.5 x 1.4 (12 segments). Pivot = its base centre, +X out (the kit\'s socket convention, so it attaches to SM_Tool_HullPlate\'s Rivet_1..4 sockets with no rotation; the brief\'s "+Z out" would need a turn). One per rivet while the plate is being riveted. No collision.', nocol=True)
    rv.add(lathe_wind([(0.025, 0.0), (0.017, 0.011), (0.0, 0.014)], 12), 'ChromeTrim', mat=LX, smooth_angle=50)
    rp = Asset('SM_ZoneOut_RivetedPlate', 'Riveted outer plate (zone Fixed by the rivet gun): the hull plate from the same hull_plate() as SM_Tool_HullPlate (slate 100 x 100, chrome rivet holes, stencil, mag pucks) with no handles (and without the rivet holes and the mag pucks: the rivets cover the holes, the pucks are hidden against the hull; 650 budget), four chrome rivet heads (10 segments) where the holes were, a crooked Ink INSPECTED stamp (outline 16 x 5, turned -6 deg, cap 2.4) at the lower right and a Go Green done sticker r 6 with an Ink check at the lower left. Pivot = the seat point, the same as the plate prop\'s: +X out of the front, +Z up the plate. Shown with the zone\'s _Intact plate at the pose the prop had when seated. One UCX box 100 x 100 x 2.5.')
    P = FACE['+X']
    hull_plate(rp, P, holes=False, pucks=False, handles=False)   # holes under the rivets, pucks hidden on the hull (650 budget)
    for sx, sy in ((-1, 1), (1, 1), (1, -1), (-1, -1)):
        rp.add(lathe_wind([(0.025, 0.0), (0.017, 0.011), (0.0, 0.014)], 10), 'ChromeTrim',
               mat=T(*(P @ Vector((sx * 0.42, sy * 0.42, 0.025)))) @ LX, smooth_angle=50)
    ST = P @ T(0.21, -0.30, 0.0255) @ R(0, 0, -6)
    rp.add(bm_flat_polys(stroke(rrect(0.16, 0.05, 0.008, 2), 0.003, True), 0.0004), 'Ink', mat=ST)
    text(rp, 'INSPECTED', 0.024, 'Ink', ST, 0, 0, 0.0004, max_w=0.145, res=1)
    SK = P @ T(-0.30, -0.30, 0.0255)
    rp.add(bm_disc(0.06, 14), 'GoGreen', mat=SK @ T(0, 0, 0.0003))
    rp.add(bm_flat_polys(stroke([(-0.028, 0.002), (-0.008, -0.020), (0.030, 0.024)], 0.012), 0.0007), 'Ink', mat=SK)
    rp.col((0.025, 1.0, 1.0), (0.0125, 0, 0))
    rng = __import__('random').Random(61)
    ol = [(0.20 * rng.uniform(0.9, 1.05) * math.cos(math.radians(36 * k + 8)), 0.14 * rng.uniform(0.9, 1.05) * math.sin(math.radians(36 * k + 8)))
          for k in range(10)]
    cc = (0.015, -0.01)
    facets = [[cc, ol[2 * k], ol[2 * k + 1], ol[(2 * k + 2) % 10]] for k in range(5)]
    ring = [(0.25 * (0.96 + 0.10 * t) * math.cos(math.radians(30 + 345 * t)) + 0.006 * math.sin(9 * t),
             0.19 * (0.96 + 0.10 * t) * math.sin(math.radians(30 + 345 * t))) for t in [i / 26 for i in range(27)]]
    tick = [(0.405, -0.005), (0.420, -0.025), (0.455, 0.030)]       # on the orange stripe (chalk on cream is too faint)
    for nm, bend, where in (('SM_ZoneOut_BangedOut', HR, 'the wall zones (bent to the r 220 hull)'),
                            ('SM_ZoneOut_BangedOut_Flat', None, 'the engine bay (flat)')):
        a = Asset(nm, f'Banged-out dent (zone Fixed by the mallet), for {where}: five flat, slightly irregular Station Panel facets 1 mm proud in a 40 x 28 patch round Hole_Out with 3 mm seams between them (the planished look, no depth), a Regolith chalk loop round them (25 x 19, 1.2 wide, drawn past its start so it does not close) and a chalk OK and a tick (cap 6) beside it. Follows the plate\'s top facets exactly. Pivot = the plate\'s Hole_Out: +Z out, +X along the ship; the chalk reads with +Y up (on port-side plates, whose Hole_Out +Y points down, attach with relative yaw 180 about +Z). Shown with the zone\'s _Intact plate. No collision.', nocol=True)
        for k, f in enumerate(facets):
            evj_on_plate(a, bm_flat_tri([offset_poly(ccw(f), -0.0015)], 0.0008 + 0.0002 * k), 'StationPanel', bend)
        evj_on_plate(a, bm_flat_polys(stroke(ring, 0.012), 0.0016), 'Regolith', bend)
        tb = bm_text('OK', 0.06, None, 1)
        for v in tb.verts:
            v.co = Vector((v.co.x + 0.345, v.co.y, 0.0016))
        evj_on_plate(a, tb, 'Regolith', bend)
        evj_on_plate(a, bm_flat_polys(stroke(tick, 0.012), 0.0016), 'Regolith', bend)


# ---------------------------------------------------------------- 19. the junk pieces' F6b sockets (F3 meshes, geometry unchanged)
def _evj_junk_sockets():
    """PeelEdge: on the hinge edge, +X into the piece (in the glass plane), +Z out of the glass (deck +X), +Y along the
    edge. A stroke lifts the piece about PeelEdge's +Y, its +X turning toward +Z. ScrapePoint: the piece's centre on
    its outer face, +Z out of the glass, +X up."""
    tr = ASSETS['SM_Zone_Junk_Tray']
    tr.socket('PeelEdge', mat=JT @ sock_xz(Vector((0, -0.15, -0.022)), (0, 1, 0), (0, 0, -1)))
    tr.socket('ScrapePoint', mat=sock_xz(JT @ Vector((0, 0, -0.022)), (0, 0, 1), (1, 0, 0)))
    tp = ASSETS['SM_Zone_Junk_Tape']
    rib = [v.co.copy() for v in tp.bm.verts if v.co.x < 0.0049 and v.co.x > 0.0039]   # the out-facing ribbon (x 4 mm)
    if not rib:
        rib = [v.co.copy() for v in tp.bm.verts]
    low = min(rib, key=lambda p: p.z)
    tp.socket('PeelEdge', mat=sock_xz(Vector((low.x + 0.0005, low.y, low.z + 0.015)), (0, 0, 1), (1, 0, 0)))
    c = sum(rib, Vector()) / len(rib)
    tp.socket('ScrapePoint', mat=sock_xz(Vector((max(p.x for p in rib) + 0.0005, c.y, c.z)), (0, 0, 1), (1, 0, 0)))
    fo = ASSETS['SM_Zone_Junk_Foil']
    vs = [v.co.copy() for v in fo.bm.verts]
    ymax = max(p.y for p in vs)
    edge = [p for p in vs if p.y > ymax - 0.03]
    e = sum(edge, Vector()) / len(edge)
    fo.socket('PeelEdge', mat=sock_xz(e, (0, -1, 0), (1, 0, 0)))
    c = sum(vs, Vector()) / len(vs)
    mid = [p for p in vs if abs(p.y - c.y) < 0.12 and abs(p.z - c.z) < 0.12] or vs
    fo.socket('ScrapePoint', mat=sock_xz(Vector((max(p.x for p in mid), c.y, c.z)), (0, 0, 1), (1, 0, 0)))
    for a in (tr, tp, fo):
        a.also = ('EVAJobs',)                      # export filter: `--only EVAJobs` writes these three FBX too
        a.note += ' F6b sockets: PeelEdge (the hinge edge, +X into the piece, +Z out of the glass, +Y along the edge: a stroke turns the piece about it, +X toward +Z, 10 deg) and ScrapePoint (the centre on the outer face, +Z out, +X up).'


# ---------------------------------------------------------------- 20. FX shard colours (Niagara mesh particles)
def _evj_fx_shards():
    for nm, sw, use in (('SM_FX_Shard_Slate', 'PanelSlate', 'NS_MalletClang Chips (bare metal), NS_PryCreak'),
                        ('SM_FX_Shard_Teal', 'CabinTeal', 'NS_JunkPeel Flakes for the tray'),
                        ('SM_FX_Shard_Walnut', 'WalnutVeneer', 'NS_JunkPeel Flakes for the tape'),
                        ('SM_FX_Shard_Regolith', 'Regolith', 'NS_JunkPeel Flakes for the foil')):
        a = Asset(nm, f'Paint chip, {sw}: SM_FX_Shard\'s shape (a thin triangle 4 cm a side, 0.5 cm thick, MI_Palette), for {use}. Niagara mesh particle, no collision.', nocol=True)
        a.add(bm_prism(ngon(0.023, 3), -0.0025, 0.0025), sw, **FLAT)


def evj_post_build():
    for nm, b in EVJ_BUDGET.items():
        print(f'EVJ TRIS {nm}: {ASSETS[nm].tris} (budget {b})')
    keys = list(EVJ['board_polys'])
    worst = []
    for i, k1 in enumerate(keys):
        for k2 in keys[i + 1:]:
            g = min(evj_poly_gap(p, q) for p in EVJ['board_polys'][k1] for q in EVJ['board_polys'][k2])
            worst.append((g, k1, k2))
    for g, k1, k2 in sorted(worst)[:4]:
        print(f'EVJ BOARD gap {k1} / {k2}: {g * 100:.1f} cm')
    for k, ps in EVJ['board_polys'].items():
        us = [p[0] for q in ps for p in q]
        vs_ = [p[1] for q in ps for p in q]
        print(f'EVJ BOARD {k}: u {min(us):.3f}..{max(us):.3f}, v {min(vs_):.3f}..{max(vs_):.3f} (board inner u +-{BRD_W / 2 - 0.015:.3f}, v 0.015..{BRD_H - 0.015:.3f})')
    for k, (u_, v_) in EVJ_LPEG.items():           # the lanyard pegs (knob r 1.2) clear of every tool, inside the board
        sq = [(u_ - 0.012, v_ - 0.012), (u_ + 0.012, v_ - 0.012), (u_ + 0.012, v_ + 0.012), (u_ - 0.012, v_ + 0.012)]
        g = min((evj_poly_gap(sq, q), k2) for k2, ps in EVJ['board_polys'].items() for q in ps)
        inb = abs(u_) + 0.012 <= BRD_W / 2 - 0.015 and 0.015 <= v_ - 0.012 and v_ + 0.012 <= BRD_H - 0.015
        print(f'EVJ BOARD lanyard peg {k} at ({u_ * 100:.1f}, {v_ * 100:.1f}): {g[0] * 100:.1f} cm from {g[1]}, '
              f'{"on" if inb else "OFF"} the board')
    for k, (nm, H) in EVJ_HOME.items():            # every tool 1 cm clear of the board's front (x 0.04)
        me = ASSETS[nm].obj.data
        print(f'EVJ BOARD {k}: back {min((H @ v.co).x for v in me.vertices) * 100:.1f} cm from the wall (board front 4.0)')


# ================================================================ F6b previews (own collection, render-hidden outside evj_renders)
EJC = None
EY = 320.0                                    # rows at y 320+ (the F6a rows end at y 260)


def evj_take(start):
    out = [o for o in PREVIEW.objects if o.name not in start]
    for o in out:
        PREVIEW.objects.unlink(o)
        EJC.objects.link(o)
    return out


def evj_card(name, size, loc, card):
    o = pv_mesh(name, [(bm_box(*size), 'HullCream', T(*loc))])
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_CARDS[card]
    return o


def evj_sil(o):
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_SIL
    return o


def evj_board_set(B, tools=True):
    inst('SM_Airlock_ToolBoard', B)
    if not tools:
        return
    for k, (nm, H) in EVJ_HOME.items():
        inst(nm, B @ H)
    for k, (u_, v_) in EVJ_LPEG.items():
        inst('SM_Tool_LanyardCoil', B @ T(0.078, u_, v_) @ R(0, 90, 0))


EVJ_BENCH = [('SM_Tool_Mallet', 0.0, 0.12, ((0, 0, 1), (1, 0, 0))), ('SM_Tool_RivetGun', 0.55, 0.075, ((-1, 0, 0), (0, 0, 1))),
             ('SM_Tool_Scraper', 1.05, 0.09, ((0, 0, 1), (0, 1, 0))), ('SM_Tool_PryBar', 1.45, 0.17, ((0, 0, 1), (-1, 0, 0))),
             ('SM_Tool_Wrench', 1.85, 0.19, ((0, 0, 1), (0, -1, 0)))]


def evj_fx_sets(B, cam, rng):
    """Frozen F6b effects in a row along +X at B (the surface facing -Y): rivet sparks + pop, rivet done, mallet clang,
    junk peel."""
    n = Vector((0, -1, 0))
    # 1. NS_RivetSparks: a plate with a rivet; 10 sparks in a 90 deg cone round the normal, no gravity, the pop
    P = B @ T(0, 0, 0) @ R(0, 0, -90)                     # plate +X -> -Y
    inst('SM_Tool_HullPlate', P)
    h = P @ esk('SM_Tool_HullPlate', 'Rivet_2')
    inst('SM_ZoneOut_Rivet', h)
    o = h.translation
    for k in range(10):
        th, ph = math.radians(rng.uniform(5, 45)), rng.uniform(0, 2 * math.pi)
        d = h.to_3x3() @ Vector((math.cos(th), math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph)))
        t = rng.uniform(0.03, 0.4)
        inst_lamp('SM_FX_Spark' if k % 2 else 'SM_FX_Spark_Orange', toward(o + d * rng.uniform(1.2, 2.6) * t, cam) @ scl(1.2 * (1 - t / 0.4) + 0.15))
    inst_lamp('SM_FX_Spark', toward(o + n * 0.02, cam) @ scl(3))
    for k in range(2):
        inst('SM_FX_Puff', T(*(o + n * 0.05 + Vector((rng.uniform(-0.04, 0.04), 0, rng.uniform(-0.04, 0.04))))) @ scl(0.4))
    # 2. NS_RivetDone: a riveted plate, 10 light puffs thrown out round its edge, 8 sparks
    P2 = B @ T(1.4, 0, 0) @ R(0, 0, -90)
    inst('SM_ZoneOut_RivetedPlate', P2)
    c2 = P2.translation + n * 0.03
    for k in range(10):
        g = 2 * math.pi * k / 10 + rng.uniform(-0.1, 0.1)
        e = Vector((math.cos(g), 0, math.sin(g)))
        inst('SM_FX_Puff_Light', T(*(c2 + e * rng.uniform(0.55, 0.68))) @ scl(rng.uniform(0.9, 1.3)))
    for k in range(8):
        g = 2 * math.pi * (k + 0.5) / 8
        inst_lamp('SM_FX_Spark', toward(c2 + Vector((math.cos(g), 0, math.sin(g))) * rng.uniform(0.45, 0.7) + n * 0.1, cam) @ scl(0.9))
    # 3. NS_MalletClang: an intact flat plate, 6 chips (3 cream, 3 slate) in a 120 deg cone, the ring, the star
    P3 = B @ T(2.8, 0, 0) @ R(90, 0, 0)                   # plate +Z -> -Y
    inst('SM_ZoneOut_Plate_Intact_Flat', P3)
    o3 = (P3 @ T(0, 0, 0.015)).translation
    for k in range(6):
        th, ph = math.radians(rng.uniform(15, 60)), rng.uniform(0, 2 * math.pi)
        d = Vector((math.sin(th) * math.cos(ph), -math.cos(th), math.sin(th) * math.sin(ph)))
        inst('SM_FX_Shard' if k % 2 else 'SM_FX_Shard_Slate', T(*(o3 + d * rng.uniform(0.10, 0.30)))
             @ R(rng.uniform(0, 360), rng.uniform(0, 360), rng.uniform(0, 360)) @ scl(1.4))
    for k in range(4):
        g = math.pi / 4 + math.pi / 2 * k
        inst('SM_FX_Puff_Light', T(*(o3 + Vector((math.cos(g) * 0.12, -0.03, math.sin(g) * 0.12)))) @ Matrix.Diagonal((0.6, 0.25, 0.6, 1)))
    inst_lamp('SM_FX_Spark', toward(o3 + n * 0.03, cam) @ scl(2.5))
    # 4. NS_JunkPeel: the tray tumbling away from a glass stand-in, 6 teal flakes
    P4 = B @ T(4.2, 0, 0)
    pv_mesh(f'pv_ej_glass{B.translation.y:.0f}', [(bm_box(0.8, 0.01, 0.6), 'DeepSpaceGlass', P4 @ T(0, 0.02, 0))])
    JC = JT @ T(0, 0, -0.011)
    inst('SM_Zone_Junk_Tray', P4 @ T(0.05, -0.32, 0.08) @ R(25, 15, 30) @ R(0, 0, -90) @ JC.inverted())
    for k in range(6):
        inst('SM_FX_Shard_Teal', P4 @ T(rng.uniform(-0.2, 0.25), rng.uniform(-0.25, -0.05), rng.uniform(-0.2, 0.2))
             @ R(rng.uniform(0, 360), rng.uniform(0, 360), 0) @ scl(1.2))


def evj_previews():
    global EJC
    EJC = bpy.data.collections.new('PreviewEVAJobs')
    scene.collection.children.link(EJC)
    EJC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    # ---- row 1 (y EY): the board full / empty on a cream wall (board +X -> -Y, reader's right -> +X)
    for k, full in enumerate((True, False)):
        B = T(EVX + 3.0 * k, EY, 1.05) @ R(0, 0, -90)
        evj_card(f'pv_ej_wall{k}', (2.9, 0.1, 2.2), (EVX + 3.0 * k, EY + 0.05, 1.5), 'HullCream')
        evj_board_set(B, full)
        # preview only: the hold's two porthole rings either side (r 35 outer, centre 40 up; 9 cm clear of the board)
        for sd in (-1, 1):
            rg = bm_rim(ngon(0.35, 32), ngon(0.30, 32), 0.0, 0.03)
            pv_mesh(f'pv_ej_ring{k}{sd}', [(rg, 'ChromeTrim', B @ T(0.0, sd * (BRD_W / 2 + 0.09 + 0.35), 0.40) @ BF),
                                           (bm_disc(0.30, 32), 'DeepSpaceGlass', B @ T(0.002, sd * (BRD_W / 2 + 0.44), 0.40) @ BF)])
    # ---- rows 2-3 (y EY + 6 / + 9): the tools on a bench, 3/4 and side-on; row 4 (y EY + 12): silhouettes
    for y_, turn in ((EY + 6, -35), (EY + 9, 0)):
        pv_floor(f'pv_ej_bench{y_}', 4, 3, (EVX + 1.0, y_))
        evj_card(f'pv_ej_back{y_}', (4.0, 0.1, 2.0), (EVX + 1.0, y_ + 1.0, 1.0), 'HullCream')
        for nm, x_, z_, (X, Z) in EVJ_BENCH:
            inst(nm, T(EVX + x_, y_, z_) @ R(0, 0, turn) @ sock_xz(Vector(), X, Z))
        inst('SM_Tool_LanyardCoil', T(EVX + 2.15, y_, 0.45) @ R(0, 0, turn) @ scl(1.5))
        inst('SM_Tool_LanyardCoil', T(EVX + 2.30, y_, 0.45) @ R(0, 0, turn) @ scl(1.5))
    evj_card('pv_ej_silcard', (5.0, 0.1, 3.0), (EVX + 1.35, EY + 13.0, 1.15), 'HullCream')
    for i_, (nm, x_, z_, _) in enumerate(EVJ_BENCH):                           # a row per tool: side / top / end-on
        vs = [v.co for v in ASSETS[nm].obj.data.vertices]
        c = Vector([(max(v[k] for v in vs) + min(v[k] for v in vs)) / 2 for k in range(3)])
        for x_col, Xv, Zv in ((0.55, (1, 0, 0), (0, 0, 1)), (1.95, (1, 0, 0), (0, -1, 0)), (3.0, (0, -1, 0), (0, 0, 1))):
            evj_sil(inst(nm, T(EVX + x_col, EY + 12, 2.05 - 0.45 * i_) @ sock_xz(Vector(), Xv, Zv) @ T(*(-c))))
    # ---- row 5 (y EY + 16 / + 19): frozen effects on cream and on space
    rng = __import__('random').Random(77)
    for y_, card in ((EY + 16, 'HullCream'), (EY + 19, 'DeepSpace')):
        evj_card(f'pv_ej_fx{card}', (7.0, 0.1, 2.4), (EVX + 2.1, y_ + 0.4, 1.2), card)
        evj_fx_sets(T(EVX, y_, 1.2), (EVX + 2.1, y_ - 6.0, 1.2), rng)
    # ---- row 6 (y EY + 24): the decal set on outer plates (plate +Z -> -Y: +Y up, as on a starboard plate)
    PL = R(90, 0, 0)
    inst('SM_ZoneOut_Plate_Intact', T(EVX, EY + 24, 1.2) @ PL)
    inst('SM_ZoneOut_RivetedPlate', T(EVX, EY + 24, 1.2) @ PL @ T(0, 0, 0.015) @ sock_xz(Vector(), (0, 0, 1), (0, 1, 0)))
    inst('SM_ZoneOut_Plate_Intact', T(EVX + 2.0, EY + 24, 1.2) @ PL)
    inst('SM_ZoneOut_BangedOut', T(EVX + 2.0, EY + 24, 1.2) @ PL @ T(0, 0, 0.015))
    inst('SM_ZoneOut_Plate_Intact_Flat', T(EVX + 4.0, EY + 24, 1.2) @ PL)
    inst('SM_ZoneOut_BangedOut_Flat', T(EVX + 4.0, EY + 24, 1.2) @ PL @ T(0, 0, 0.015))
    HPm = T(EVX + 6.0, EY + 24, 1.2) @ PL @ T(0, 0, 0.015) @ sock_xz(Vector(), (0, 0, 1), (0, 1, 0))
    inst('SM_ZoneOut_Plate_Intact', T(EVX + 6.0, EY + 24, 1.2) @ PL)
    inst('SM_Tool_HullPlate', HPm)
    for r_ in (1, 2):
        inst('SM_ZoneOut_Rivet', HPm @ esk('SM_Tool_HullPlate', f'Rivet_{r_}'))
    # ---- row 7 (y EY + 28): the junk at rest and lifted 30 deg about PeelEdge (three strokes), outside view
    for k, lift in enumerate((0, 30)):
        G = T(EVX + 2.8 * k, EY + 28, 0) @ R(0, 0, -90)             # deck +X (out of the glass) -> -Y (the camera)
        pv_mesh(f'pv_ej_pane{k}', [(bm_box(0.004, 2.4, 1.0), 'DeepSpaceGlass', G @ T(-0.002, 0, 1.48))])
        for nm in ('SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil'):
            PE = esk(nm, 'PeelEdge')
            inst(nm, G @ PE @ R(0, -lift, 0) @ PE.inverted())
            if lift:
                o = pv_mesh(f'pv_ej_pe{nm}', [(bm_cyl(0.004, 0.25, 6), 'HazardRed', G @ PE @ R(90, 0, 0))])
    evj_take(start)
    # ---- the in-hand views at the ship's CabinPort plate (SHIP, F6a preview): a seated hull plate with two rivets
    start = {o.name for o in PREVIEW.objects}
    SM = SHIP @ EVA['plates']['CabinPort']
    nrm = SM.to_3x3().col[2].normalized()
    seat = SM.translation
    HPw = evj_fr(seat, nrm, (0, 0, 1))
    inst('SM_Tool_HullPlate', HPw)
    for r_ in (1, 2):
        inst('SM_ZoneOut_Rivet', HPw @ esk('SM_Tool_HullPlate', f'Rivet_{r_}'))
    hole3 = (HPw @ esk('SM_Tool_HullPlate', 'Rivet_3')).translation
    JTW = SHIP @ T(GLASS_X, 0, 0)
    for nm in ('SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil', 'SM_FlightDeck_WindshieldGlass'):
        inst(nm, JTW)
    evj_card('pv_ej_cabmask', (0.02, 2.8, 1.4), tuple(JTW @ Vector((-0.40, 0, 1.48))), 'DeepSpace')   # no flight deck at SHIP
    EVJ['scene'] = evj_take(start)
    E1 = seat + nrm * 0.85 + Vector((0, 0, 0.12))
    E3 = hole3 + nrm * 0.80 + Vector((0, 0, 0.10))
    tray = (JTW @ JT @ Vector((0, 0, -0.022)))
    E2 = SHIP @ Vector((13.45, -0.30, 1.95))
    EVJ['views'] = {'mallet': view_frame(E1, seat), 'gun': view_frame(E3, hole3), 'scraper': view_frame(E2, tray),
                    'prybar': view_frame(E1, seat)}
    EVJ['hand'] = {}
    V = EVJ['views']['mallet']
    inst('SM_Tool_Mallet', V @ evj_fr((0.40, -0.24, -0.40), (0.3, 0.1, 1.0), (0.3, 1.0, 0.0)))
    EVJ['hand']['mallet'] = evj_take(start | {o.name for o in EJC.objects})
    V = EVJ['views']['gun']
    d = Vector((1, -math.tan(math.radians(8)), -math.tan(math.radians(8)))).normalized()
    G = Vector((0.30, -0.17, -0.27))                       # the grip, bottom right
    aim = d * 0.80                                         # the muzzle's target on the 8 deg ray, at the plate
    Xg = (aim - G - Vector((0, 0, RG_Z))).normalized()      # barrel axis through the target (the axis is RG_Z above the grip)
    inst('SM_Tool_RivetGun', V @ evj_fr(G, Xg, (0, 0, 1)))
    rng = __import__('random').Random(78)
    cam = V.translation
    for k in range(10):
        th, ph = math.radians(rng.uniform(5, 45)), rng.uniform(0, 2 * math.pi)
        dd = HPw.to_3x3() @ Vector((math.cos(th), math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph)))
        t = rng.uniform(0.03, 0.4)
        inst_lamp('SM_FX_Spark' if k % 2 else 'SM_FX_Spark_Orange', toward(hole3 + dd * rng.uniform(1.2, 2.6) * t, cam) @ scl(1.2 * (1 - t / 0.4) + 0.15))
    EVJ['hand']['gun'] = evj_take(start | {o.name for o in EJC.objects})
    V = EVJ['views']['scraper']
    Gs, Bs = Vector((0.18, -0.26, -0.42)), Vector((1.05, 0.0, -0.22))
    inst('SM_Tool_Scraper', V @ evj_fr(Gs, Bs - Gs, (1, 0, 0.4)))
    EVJ['hand']['scraper'] = evj_take(start | {o.name for o in EJC.objects})
    V = EVJ['views']['prybar']
    inst('SM_Tool_PryBar', V @ evj_fr((0.33, -0.25, -0.17), (1.0, 0.30, 0.10), (0, 0, -1)))
    EVJ['hand']['prybar'] = evj_take(start | {o.name for o in EJC.objects})
    for objs in list(EVJ['hand'].values()) + [EVJ['scene']]:
        for o in objs:
            o.hide_render = True


def evj_renders():
    if os.environ.get('EVA_NORENDER'):
        return
    EJC.hide_render = False

    def lamp(name, loc, e=200):
        pl = bpy.data.lights.new(name, 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.4
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc

    for k in range(2):
        lamp(f'EJBoard{k}', (EVX + 3.0 * k - 0.6, EY - 1.6, 2.2), 160)
    for y_ in (EY + 6, EY + 9):
        for x_ in (0.0, 2.0):
            lamp(f'EJBench{y_}_{x_}', (EVX + x_, y_ - 1.6, 2.2), 90)
    lamp('EJFxCream', (EVX + 2.1, EY + 16 - 2.0, 2.4), 260)
    lamp('EJFxSpace', (EVX + 2.1, EY + 19 - 1.2, 2.4), 200)
    lamp('EJDecals', (EVX + 2.4, EY + 24 - 2.5, 2.6), 300)
    lamp('EJJunk', (EVX + 1.4, EY + 28 - 2.0, 2.4), 200)

    def vshot(fname, loc, fwd, hfov):
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.location = loc
        cam.rotation_euler = Vector(fwd).to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(hfov)
        scene.render.filepath = os.path.join(OUT, 'Renders', fname)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'

    tiles = []

    def es(loc, target, lens_=30, ortho=None):
        tiles.append(f'_ej{len(tiles):02d}.png')
        if ortho:
            cam_d.type = 'ORTHO'
            cam_d.ortho_scale = ortho
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
        cam_d.type = 'PERSP'

    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    # ---- 23: the tools
    for k in range(2):                                                          # board full, board empty
        es((EVX + 3.0 * k, EY - 3.1, 1.36), (EVX + 3.0 * k, EY, 1.30), 40)   # the scraper's head hangs to Z 0.67
    es((EVX + 0.45, EY - 1.1, 1.35), (EVX + 0.2, EY, 1.45), 28)                # board close: the halos round the tools
    es((EVX + 1.0, EY + 6 - 2.9, 1.0), (EVX + 1.0, EY + 6, 0.48), 30)          # bench, 3/4
    es((EVX + 1.0, EY + 9 - 1.4, 0.6), (EVX + 1.0, EY + 9, 0.6), 35, ortho=2.9)   # side-on, one scale
    es((EVX + 1.75, EY + 12 - 1.4, 1.15), (EVX + 1.75, EY + 12, 1.15), 35, ortho=4.0)   # silhouettes: side / top / end
    EVC.hide_render = False
    for k_, V in EVJ['views'].items():                                         # a helmet lamp per view (preview only)
        lamp(f'EJHelmet_{k_}', tuple(V @ Vector((0.0, 0.25, 0.30))), 60)
    for k_, objs in list(EVJ['hand'].items()):
        for o in objs + EVJ['scene']:
            o.hide_render = False
        tiles.append(f'_ej{len(tiles):02d}.png')
        V = EVJ['views'][k_]
        vshot(tiles[-1], V.translation, V.to_3x3().col[0], 90)
        overlay_helmet(tiles[-1])
        for o in objs + EVJ['scene']:
            o.hide_render = True
    EVC.hide_render = True
    for y_ in (EY + 16, EY + 19):                                               # effects on cream, on space
        for xc in (0.7, 3.5):
            es((EVX + xc, y_ - 1.4, 1.2), (EVX + xc, y_, 1.2), 35, ortho=2.9)
    contact_sheet(tiles, 3, '23_EVA_Tools.png', '23_EVA_Tools_Gray.png')
    # ---- 24: the decal set and the junk sockets
    tiles = []
    es((EVX + 0.6, EY + 24 - 2.0, 1.55), (EVX, EY + 24, 1.2), 35)              # riveted plate on the intact plate
    for x_ in (2.0, 4.0):                                                       # banged out (bent, flat)
        es((EVX + x_ + 0.45, EY + 24 - 1.9, 1.6), (EVX + x_, EY + 24, 1.2), 35)
    es((EVX + 6.5, EY + 24 - 1.6, 1.5), (EVX + 6.0, EY + 24, 1.2), 32)          # the hull plate seated, two rivets
    for k in range(2):                                                          # junk at rest / lifted 30 (3 strokes)
        es((EVX + 2.8 * k - 0.15, EY + 28 - 2.6, 1.55), (EVX + 2.8 * k - 0.15, EY + 28, 1.42), 32)
    contact_sheet(tiles, 3, '24_EVA_JobDecals.png', '24_EVA_JobDecals_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
    EJC.hide_render = True
