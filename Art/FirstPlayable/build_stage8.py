"""Passenger stage 8 art: the ticket check and one stowaway (Docs/Art/Brief_Stage8_Stowaway.md; style Docs/ArtStyle.md).

  SM_Cabin_PurserHooks, _OnOrder                 the purser's hook board on drop rods (2) and its ON ORDER card
  SM_Tool_TicketPunch (+ _Body, _Lever)          the conductor's punch (3): complete, or body + the 12 degree lever
  SM_Pax_BoardingPass, _Punched                  the pass prop the passenger holds out (4b)
  SM_Stowaway_CoatSkirt, _Collar, _Shades,
  SM_Pax_Hat_SnapBrim                            the stowaway's props on the passenger mannequin (5)
  SM_Stowaway_Newspaper                          the newspaper with eyeholes (5, Should)
  SM_Stowaway_Case, _Case_Open                   the suitcase with legs and what it sheds (6)

The HUD textures, the tick and the doodles are build_stage8_textures.py (Pillow); the sounds Tools/Audio/synth_sfx.py;
the mannequin sockets (CoatSocket, CollarSocket, ShadesSocket, PassHand) add_stage8_sockets.py (in the editor).

Not run on its own: build_first_playable.py exec's this file after build_refit.py and calls stage8_meshes() before
its build loop, stage8_post_build() after it, stage8_previews() before the FBX export and stage8_renders() at the end.
`--only Stage8` exports this section and renders 46_Stage8.png (+ _Gray). STAGE8_NORENDER=1 skips the renders.

Frames. Every mesh is built in Blender with +X its front and +Z up; the FBX import flips Blender Y, so a brief's UE-local
+Y is Blender -Y (the board's door side, UE +Y, is Blender -Y here).

Previews use the real passenger mannequin if <out>/Source/Manny_Simple.fbx exists (export it with
export_manny_fbx.py, a read-only commandlet; the FBX is Epic template content: keep it out of git). Its reference pose
puts every attach socket where the game will; without it the previews fall back to the grey stand-in.
"""

S8 = {}
S8C = None
S8_BUDGET = {'SM_Cabin_PurserHooks': 700, 'SM_Cabin_PurserHooks_OnOrder': 80, 'SM_Tool_TicketPunch': 900,
             'SM_Tool_TicketPunch_Body': 900, 'SM_Tool_TicketPunch_Lever': 250, 'SM_Pax_BoardingPass': 60,
             'SM_Pax_BoardingPass_Punched': 120, 'SM_Stowaway_CoatSkirt': 400, 'SM_Stowaway_Collar': 220,
             'SM_Pax_Hat_SnapBrim': 350, 'SM_Stowaway_Shades': 200, 'SM_Stowaway_Newspaper': 150,
             'SM_Stowaway_Case': 1100, 'SM_Stowaway_Case_Open': 900}
SX8 = -640.0                                   # the stage 8 studio (Blender X, m): near the origin, clear of the refit studio

# ---- the passenger mannequin's attach points (UE component space of SKM_Manny_Simple, cm; reference pose read headless).
# Component space: +Y is the mannequin's front, +X its left, +Z up. Each socket's frame: +X forward, +Y right, +Z up
# (UE rotator yaw 90 in component space), so the props are built +X forward, +Z up.
MANNY_BONES = {   # bone: (location, X axis, Y axis, Z axis), component space
    'pelvis': ((0.0, 2.28, 95.90), (0.0, -0.063, 0.998), (0.0, 0.998, 0.063), (-1.0, 0.0, 0.0)),
    'neck_01': ((0.0, -1.57, 152.80), (0.0, 0.238, 0.971), (0.0, 0.971, -0.238), (-1.0, 0.0, 0.0)),
    'head': ((0.0, 0.66, 162.58), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0), (-1.0, 0.0, 0.0)),
    'hand_r': ((-47.77, 15.70, 104.47), (0.458, -0.622, 0.635), (0.646, -0.258, -0.719), (0.611, 0.739, 0.284)),
}
S8_SOCKETS = {   # name: (bone, component-space location cm) for the upright sockets
    'CoatSocket': ('pelvis', (0.0, 2.5, 104.0)),     # the coat's waist centre at its belt top (the torso narrows here)
    'CollarSocket': ('neck_01', (0.0, -0.5, 154.0)),  # the collar's base ring centre, on the shoulders
    'ShadesSocket': ('head', (0.0, 15.0, 166.5)),     # the frame's back, 1 cm in front of the face (face front y 14)
}
PASSHAND_REL = ((-14.0, 2.0, 0.0), 180.0)       # on hand_r: in the fingers (bone -X runs to the fingertips), yaw 180
HAT_REL = ((12.0, -1.3, -0.3), (-4.2, 76.7, -91.0))   # BP_PassengerCharacter's HatMesh on `head`: loc, (pitch, yaw, roll)


def _s8_asset(name, note, nocol=False, tool=False):
    a = (Tool if tool else Asset)(name, note, nocol=nocol)
    a.section = 'Stage8'
    return a


def _s8_label(a, s, cap, sw, F, u, v, z, room, kmin=0.75, res=1):
    """Text centred at (u, v) on frame F, cap kept, condensed sideways down to kmin to fit room; below that shrunk
    evenly. Logs S8 LABEL."""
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
    S8.setdefault('labels', []).append((a.name, s, cap * f, k))


def _s8_sheet(outer, holes, z0, z1):
    """A closed plate between z0 and z1 from an outline with holes (caps filled by scanfill, walls round every loop)."""
    bm = bmesh.new()
    loops = [ccw(outer)] + [list(reversed(ccw(h))) for h in holes]
    rings = []
    for lp in loops:
        lo = [bm.verts.new((x, y, z0)) for x, y in lp]
        hi = [bm.verts.new((x, y, z1)) for x, y in lp]
        rings.append((lo, hi))
        n = len(lp)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    for idx in (0, 1):
        edges = []
        for r_ in rings:
            vs = r_[idx]
            for i in range(len(vs)):
                e = bm.edges.get((vs[i], vs[(i + 1) % len(vs)])) or bm.edges.new((vs[i], vs[(i + 1) % len(vs)]))
                edges.append(e)
        bmesh.ops.triangle_fill(bm, use_beauty=True, use_dissolve=False, edges=edges)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def _s8_ell(rx, ry, n, a0=0.0, cx=0.0, cy=0.0):
    return [(cx + rx * math.cos(math.radians(a0 + 360 * k / n)), cy + ry * math.sin(math.radians(a0 + 360 * k / n)))
            for k in range(n)]


# ================================================================ 2. the purser's hook board
PB_F = FACE['+X']                              # face frame: x = u (reader's right = Blender +Y), y = v (up), z = w (out, +X)
PB_HOOKS = {'A': (-0.10, 0.48), 'B': (0.10, 0.48), 'C': (0.0, 0.22)}   # UE (Y +10, Z 48) = u -0.10 (UE +Y is the door side)
PB_FRONT = 0.02
PB_LOOP_IN = 0.016 - 0.0035                    # the punch's hang loop: inner radius (it rests on the rod's top)


def _pb_hang(key):
    """A hook's hang point (the punch loop's / card cord's centre resting on the rod), board local, +X out, +Z up."""
    u, v = PB_HOOKS[key]
    return T(*(PB_F @ Vector((u, v + 0.006 - PB_LOOP_IN, 0.060))))


def _pb_hook(a, key):
    u, v = PB_HOOKS[key]
    a.add(bm_extrude(ngon(0.015, 8, u, v, rot=22.5), PB_FRONT - 0.001, PB_FRONT + 0.003, back=False), 'ChromeTrim', mat=PB_F)
    a.add(tube3d([PB_F @ Vector(p) for p in ((u, v, PB_FRONT + 0.002), (u, v, 0.068), (u, v + 0.016, 0.073))], 0.006, 6),
          'ChromeTrim')


def _pb_card_cord(a, u, v_top, half_w, key):
    hu, hv = PB_HOOKS[key]
    apex = (hu, hv + 0.006, 0.050)
    cord(a, [tuple(PB_F @ Vector(p)) for p in ((u - half_w, v_top - 0.004, 0.0245), apex, (u + half_w, v_top - 0.004, 0.0245))],
         0.003, 'ChromeTrim', 4)


def _s8_board(punch):
    a = _s8_asset('SM_Cabin_PurserHooks', "The purser's hook board: Panel Slate 40 x 60 board, chrome rim and screws, "
                  'PURSER (Hull Cream), three chrome hooks (A punch, B ticket book, C card), the punch\'s Hull Cream halo, '
                  'the TICKET CHECK card on hook C; hung 10 cm off bulkhead B on two drop rods with L-brackets. Pivot: '
                  'the board\'s back face, bottom centre; +X out (aft), UE +Y the door side (port), +Z up. Sockets '
                  'Home_Punch (the punch\'s own pivot pose on hook A: its Hang meets the hook), Home_TicketBook, Card (the hang points of hooks B, C). One box collision (the board).')
    a.add(bm_extrude(rrect(0.40, 0.60, 0.03, 3, 0.0, 0.30), 0.0, PB_FRONT, cham=0.005), 'PanelSlate', mat=PB_F)
    a.add(bm_rim(rrect(0.395, 0.595, 0.0275, 3, 0.0, 0.30), rrect(0.375, 0.575, 0.0175, 3, 0.0, 0.30),
                 PB_FRONT - 0.0005, PB_FRONT + 0.0025), 'ChromeTrim', mat=PB_F)
    for su in (-1, 1):
        for sv in (0.03, 0.57):
            a.add(bm_extrude(ngon(0.008, 6, su * 0.17, sv), PB_FRONT - 0.001, PB_FRONT + 0.003, cham=0.0015, back=False),
                  'ChromeTrim', mat=PB_F)
    _s8_label(a, 'PURSER', 0.04, 'HullCream', PB_F, 0.0, 0.54, PB_FRONT + 0.0006, 0.30)
    for key in 'ABC':
        _pb_hook(a, key)
    # the punch halo: the punch hanging from hook A (Hang on Home_Punch), its part hulls grown 1.2 cm, 1 mm proud
    H = _pb_hang('A') @ dict(punch.sockets)['Hang'].inverted()
    S8['punch_home'] = H
    polys = []
    for g, pts in punch.groups.items():
        polys.append(hull2d([((H @ p).y, (H @ p).z) for p in pts]))
    halo(a, polys, PB_FRONT + 0.001, frame=PB_F, grow=0.012)
    S8['halo_polys'] = len(polys)
    # TICKET CHECK card on hook C: 20 x 15 x 0.3, bottom at 4
    a.add(bm_box(0.20, 0.15, 0.003), 'Starlight', mat=PB_F @ T(0.0, 0.115, 0.0235))
    _pb_card_cord(a, 0.0, 0.19, 0.085, 'C')
    CZ = 0.0252
    _s8_label(a, 'TICKET CHECK', 0.022, 'Ink', PB_F, 0.0, 0.166, CZ, 0.18)
    _s8_label(a, '1. PUNCH EVERY TICKET', 0.016, 'Ink', PB_F, 0.0, 0.136, CZ, 0.18)
    _s8_label(a, '2. SMILE', 0.016, 'Ink', PB_F, 0.0, 0.113, CZ, 0.18)
    _s8_label(a, '3. COUNT THE HEADS', 0.016, 'Ink', PB_F, 0.0, 0.090, CZ, 0.18)
    _s8_label(a, '(HEADS MAY VARY)', 0.014, 'Ink', PB_F, 0.0, 0.063, CZ, 0.17)
    # drop rods r 1 at u +-15, w 1, from the top edge up 41 to L-brackets reaching 11 back to the bulkhead
    for su in (-1, 1):
        a.add(bm_cyl(0.01, 0.42, 6), 'ChromeTrim', mat=PB_F @ T(su * 0.15, 0.80, 0.01) @ R(90, 0, 0))
        a.add(bm_box(0.022, 0.022, 0.12), 'ChromeTrim', mat=PB_F @ T(su * 0.15, 1.01, -0.045))
        a.add(bm_box(0.05, 0.07, 0.005), 'ChromeTrim', mat=PB_F @ T(su * 0.15, 1.00, -0.0975))
    # Home_Punch is the punch's own pose on its hook (its pivot, as ARepairToolHome puts the tool actor on the socket):
    # the punch's Hang socket then meets hook A's hang point. Home_TicketBook and Card are the hang points of hooks B, C
    a.socket('Home_Punch', mat=H)
    for key, nm in (('B', 'Home_TicketBook'), ('C', 'Card')):
        a.socket(nm, mat=_pb_hang(key))
    a.col((PB_FRONT, 0.40, 0.60), (PB_FRONT / 2, 0.0, 0.30))

    o = _s8_asset('SM_Cabin_PurserHooks_OnOrder', 'TICKET BOOK / ON ORDER: a Starlight card 12 x 8 on hook B (stage 9 hides '
                  'it). Same pivot as SM_Cabin_PurserHooks: place it at the board\'s transform. No collision.', nocol=True)
    u, v = PB_HOOKS['B']
    o.add(bm_box(0.12, 0.08, 0.003), 'Starlight', mat=PB_F @ T(u, 0.39, 0.0235))
    _pb_card_cord(o, u, 0.43, 0.05, 'B')
    _s8_label(o, 'TICKET BOOK', 0.016, 'Ink', PB_F, u, 0.405, CZ, 0.108)
    _s8_label(o, 'ON ORDER', 0.020, 'Ink', PB_F, u, 0.372, CZ, 0.108)


# ================================================================ 3. the ticket punch
# Punch frame: pivot = the boss centre; +X along the handles (jaw at -X); +Z the throat side; thickness along Y.
TP_L = ((0.0, -0.004), (0.150, -0.025))        # the upper handle (the hang loop's): (X, Z) boss end -> free end
TP_R = ((0.0, 0.004), (0.150, 0.025))          # the lower handle (5 apart at the ends)


def _tp_beam(a, p0, p1, w_y, w_plane, sw, bev, sil):
    m, L = along((p0[0], 0.0, p0[1]), (p1[0], 0.0, p1[1]))
    a.add(bm_box(w_y, w_plane, L, bev, 1), sw, mat=m, sil=sil)


def _tp_loop_centre():
    (x0, z0), (x1, z1) = TP_L
    d = Vector((x1 - x0, z1 - z0)).normalized()
    return Vector((x1, z1)) + d * (PB_LOOP_IN + 0.001)


def _s8_punch(name, part):
    """part: 'all' (the complete punch), 'body' (without the lever), 'lever' (the upper handle with its jaw)."""
    lever = part in ('all', 'lever')
    body = part in ('all', 'body')
    notes = {'all': "The conductor's ticket punch (0.3 kg, 1.5x real, 22 cm): chrome pliers, Hi-Vis grip sleeves, a "
                    'C-jaw with a 1.2 cm throat and a die pin, the Shuttle Orange chad cup, a hang loop on the upper '
                    'handle. Pivot: the boss centre; +X along the handles, jaw at -X; +Z the throat side; thickness '
                    'along Y. Sockets Grip, Hang, Die. Two box UCX.',
             'body': 'SM_Tool_TicketPunch without the lever (the upper handle, its sleeve and loop, the upper jaw and '
                     'die pin): use with SM_Tool_TicketPunch_Lever on the Lever socket. Same pivot, sockets and UCX.',
             'lever': 'The punch lever: the upper handle with its grip sleeve, hang loop, upper jaw and die pin. Pivot '
                      'on the boss (attach at the body\'s Lever socket); closing is UE pitch +12 (relative). No UCX.'}
    a = _s8_asset(name, notes[part], nocol=(part == 'lever'), tool=True)
    if body:
        a.add(bm_cyl(0.016, 0.030, 12), 'ChromeTrim', mat=R(90, 0, 0), sil='boss')
        for sy in (-1, 1):
            a.add(bm_box(0.022, 0.0012, 0.0035), 'Ink', mat=T(0, sy * 0.0151, 0) @ R(0, 30, 0))
        _tp_beam(a, TP_R[0], TP_R[1], 0.020, 0.016, 'ChromeTrim', 0.004, 'hR')
        (x0, z0), (x1, z1) = TP_R
        _tp_beam(a, (x0 + (x1 - x0) / 3, z0 + (z1 - z0) / 3), TP_R[1], 0.028, 0.024, 'HiVisYellow', 0.006, 'hR')
        # the leaf spring between the handles, 3 from the boss: a shallow V of thin strip
        for (xa, za), (xb, zb) in (((0.040, -0.0095), (0.058, 0.0)), ((0.058, 0.0), (0.040, 0.0095))):
            m, L = along((xa, 0, za), (xb, 0, zb))
            a.add(bm_box(0.012, 0.003, L + 0.003), 'ChromeTrim', mat=m, sil='spring')
        a.add(bm_box(0.080, 0.024, 0.016, 0.002, 1), 'ChromeTrim', (-0.036, 0, -0.006), sil='spine')        # jaw spine
        a.add(bm_box(0.018, 0.024, 0.060, 0.002, 1), 'ChromeTrim', (-0.043, 0, 0.016), sil='jawL')           # lower jaw
        a.add(bm_cyl(0.022, 0.026, 12, bev=0.006, segs=1), 'ShuttleOrange', mat=T(-0.064, 0, 0.032) @ R(90, 0, 0),
              sil='cup')                                                                                     # chad cup
    if lever:
        _tp_beam(a, TP_L[0], TP_L[1], 0.020, 0.016, 'ChromeTrim', 0.004, 'hL')
        (x0, z0), (x1, z1) = TP_L
        _tp_beam(a, (x0 + (x1 - x0) / 3, z0 + (z1 - z0) / 3), TP_L[1], 0.028, 0.024, 'HiVisYellow', 0.006, 'hL')
        lc = _tp_loop_centre()
        a.add(bm_torus(0.016, 0.0035, 10, 4), 'ChromeTrim', mat=T(lc.x, 0, lc.y) @ R(90, 0, 0), sil='loop')
        a.add(bm_box(0.018, 0.024, 0.058, 0.002, 1), 'ChromeTrim', (-0.013, 0, 0.015), sil='jawU')          # upper jaw
        a.add(bm_cyl(0.006, 0.010, 8), 'ChromeTrim', mat=T(-0.026, 0, 0.034) @ R(0, 90, 0), sil='jawU')    # die pin
    if part != 'lever':
        lc = _tp_loop_centre()
        a.socket('Grip', (0.09, 0, 0))
        a.socket('Hang', mat=sock_xz((lc.x, 0.0, lc.y), (0, 1, 0), (lc.x, 0.0, lc.y)))
        a.socket('Die', mat=sock_xz((-0.028, 0.0, 0.034), (-1, 0, 0), (0, 0, 1)))
        if part == 'body':
            a.socket('Lever')
        a.col((0.150, 0.026, 0.060), (0.075, 0, 0))
        a.col((0.070, 0.026, 0.080), (-0.050, 0, 0.018))
    return a


# ================================================================ 4b. the pass prop
BP_W, BP_H, BP_T = 0.20, 0.09, 0.004
BP_HOLE = (0.17, -0.022)


def _bp_outline(x0, x1, ch=0.006, left=True, right=True):
    h = BP_H / 2
    pts = []
    pts += [(x1 - ch, -h), (x1, -h + ch), (x1, h - ch), (x1 - ch, h)] if right else [(x1, -h), (x1, h)]
    pts += [(x0 + ch, h), (x0, h - ch), (x0, -h + ch), (x0 + ch, -h)] if left else [(x0, h), (x0, -h)]
    return pts


def _s8_pass(name, punched):
    a = _s8_asset(name, ('The passenger\'s boarding pass, ' + ('punched' if punched else 'plain') +
                         ': 20 x 9 x 0.4 (1.3x real), Hull Cream, Cabin Teal header band on both faces, Ink faux type, '
                         'a perforated stub at +X with the seat block and the target ' +
                         ('turned into a hole r 1.2 with an Ink ring r 1.5' if punched else 'ring r 1.3') +
                         '. Pivot Grip at the body end; +X along the card to the stub, faces +-Y. Sockets Grip, Hole. '
                         'One box UCX.'))
    FN = R(90, 0, 0)                                                    # 2D (x, y) = (X, Z), z out of the -Y face
    FP = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # 2D (x, y) = (X, Z), z out of the +Y face
    t = BP_T / 2
    if punched:
        a.add(_s8_sheet(_bp_outline(0.0, BP_W), [ngon(0.012, 8, *BP_HOLE, rot=22.5)], -t, t), 'HullCream', mat=FN)
    else:
        a.add(_s8_sheet(_bp_outline(0.0, BP_W), [], -t, t), 'HullCream', mat=FN)
    h = BP_H / 2
    for F in (FN, FP):
        hdr = [(0.0, 0.023), (BP_W, 0.023), (BP_W, h - 0.006), (BP_W - 0.006, h), (0.006, h), (0.0, h - 0.006)]
        a.add(bm_flat_tri([hdr], t + 0.0005), 'CabinTeal', mat=F)
        bars = [rect(0.012, y - 0.002, 0.012 + L, y + 0.002) for y, L in ((0.012, 0.09), (0.0, 0.07), (-0.012, 0.08))]
        stub = [rect(0.162, -0.0035, 0.178, 0.0185)]                    # the seat block 1.6 x 2.2
        dots = [ngon(0.0017, 3, 0.140, -0.040 + 0.0085 * k, rot=90) for k in range(8)]
        ring = _annulus(0.015, 0.012, 8, math.pi / 8) if punched else _annulus(0.014, 0.012, 8, math.pi / 8)
        ring = [[(x + BP_HOLE[0], y + BP_HOLE[1]) for x, y in q] for q in ring]
        a.add(bm_flat_tri(bars + stub + dots + ring, t + 0.0002), 'Ink', mat=F)
    a.socket('Grip')
    a.socket('Hole', mat=sock_xz((BP_HOLE[0], 0.0, BP_HOLE[1]), (0, 1, 0), (0, 0, 1)))
    a.col((BP_W, BP_T, BP_H), (BP_W / 2, 0, 0))


# ================================================================ 5. the stowaway's props
def _s8_coat():
    a = _s8_asset('SM_Stowaway_CoatSkirt', 'The stowaway\'s trench skirt (Rock Dust, Rock Shadow lining): a 12-sided tube '
                  'from the waist (r 21 wide, 16.8 deep) to the hem (r 25 / 20) 52 below, front and back vents 8 wide in '
                  'the lower half, a 5 cm Rock Shadow belt with a chrome buckle and two tie ends. Pivot: the waist centre '
                  'at the belt top; +X forward, +Z up. Mount: CoatSocket (pelvis). No collision.', nocol=True)
    N, D = 12, 0.8                                       # sides; depth (X) = 0.8 x the width radius (Y)
    rows = ((0.0, 0.21), (-0.26, 0.23), (-0.52, 0.25))
    VENT = 0.04                                          # half width of the vents at the hem

    def ring(z, r, inset, split):
        out = []
        for k in range(N):
            th = 2 * math.pi * k / N
            if split and k in (0, N // 2):
                dth = VENT / r
                for s_ in ((-1, 1) if k == 0 else (-1, 1)):
                    t2 = th + s_ * dth
                    out.append(((D * r - inset) * math.cos(t2), (r - inset) * math.sin(t2), z, k, s_))
            else:
                out.append(((D * r - inset) * math.cos(th), (r - inset) * math.sin(th), z, k, 0))
        return out

    def shell(inset, flip):
        bm = bmesh.new()
        R0 = [bm.verts.new(p[:3]) for p in ring(*rows[0], inset, False)]
        R1 = [bm.verts.new(p[:3]) for p in ring(*rows[1], inset, False)]
        hem = ring(*rows[2], inset, True)
        R2v = [bm.verts.new(p[:3]) for p in hem]
        # per segment k -> k+1 the hem vertex on each side: the split vertices pick the side facing the segment
        def hv(k, side):                                 # side +1: the vertex used by segment k (start), -1 by k-1 (end)
            k %= N
            for i, p in enumerate(hem):
                if p[3] == k and (p[4] == 0 or p[4] == side):
                    return R2v[i]

        def face(vs):
            bm.faces.new(list(reversed(vs)) if flip else vs)
        for k in range(N):
            j = (k + 1) % N
            face((R0[k], R0[j], R1[j], R1[k]))
            face((R1[k], R1[j], hv(j, -1), hv(k, 1)))
        return bm, R2v, hem

    out_bm, _, _ = shell(0.0, False)
    bmesh.ops.recalc_face_normals(out_bm, faces=out_bm.faces)
    out_bm.normal_update()
    for f in out_bm.faces:                               # outward (from the tube's axis)
        c = f.calc_center_median()
        if f.normal.dot(Vector((c.x, c.y, 0))) < 0:
            f.normal_flip()
    a.add(out_bm, 'RockDust')
    in_bm, _, _ = shell(0.008, True)
    for f in in_bm.faces:                                # inward (the lining)
        c = f.calc_center_median()
        if f.normal.dot(Vector((c.x, c.y, 0))) > 0:
            f.normal_flip()
    a.add(in_bm, 'RockShadow')
    # the hem lip and the vent edges: quads from the outer to the inner surface
    lip = bmesh.new()
    ho = ring(*rows[2], 0.0, True)
    hi = ring(*rows[2], 0.008, True)
    mo = ring(*rows[1], 0.0, False)
    mi = ring(*rows[1], 0.008, False)
    n2 = len(ho)
    for i in range(n2):
        j = (i + 1) % n2
        if ho[i][3] == ho[j][3]:                          # the vent gap: no lip across it
            continue
        lip.faces.new([lip.verts.new(p[:3]) for p in (ho[i], ho[j], hi[j], hi[i])])
    for k in (0, N // 2):
        for s_ in (-1, 1):
            po = next(p for p in ho if p[3] == k and p[4] == s_)
            pi_ = next(p for p in hi if p[3] == k and p[4] == s_)
            lip.faces.new([lip.verts.new(p[:3]) for p in (po, mo[k], mi[k], pi_)])
    lip.normal_update()
    for f in lip.faces:                                  # face down and out of the gaps (seen from below / the vent)
        c = f.calc_center_median()
        if abs(f.normal.z) > 0.5:
            if f.normal.z > 0:
                f.normal_flip()
        elif f.normal.y * c.y > 0:                       # the vent edges face into the gap (toward y = 0)
            f.normal_flip()
    a.add(lip, 'RockDust')
    # the belt (5 cm, its top closes the gap to the body) and the buckle, the two tie ends
    belt = _s8_ell(D * 0.216, 0.216, N)
    a.add(bm_rim(belt, _s8_ell(0.115, 0.15, N), -0.05, 0.002), 'RockShadow')
    a.add(bm_box(0.008, 0.06, 0.05, 0.004, 1), 'ChromeTrim', (D * 0.216 + 0.002, 0, -0.025))
    a.add(bm_box(0.006, 0.036, 0.03), 'RockShadow', (D * 0.216 + 0.004, 0, -0.025))
    for sy, rx in ((-1, 6), (1, -5)):
        a.add(bm_box(0.005, 0.03, 0.15), 'RockShadow', mat=T(D * 0.222 + 0.004, sy * 0.022, -0.105) @ R(rx, -4, 0))


def _s8_collar():
    a = _s8_asset('SM_Stowaway_Collar', 'The stowaway\'s turned-up collar: an open ring of 10 segments (70 deg gap at '
                  'the front), r 10 at the base to r 14 at the top, 14 tall, 1.5 thick, rounded tips; Rock Dust outside, '
                  'Rock Shadow inside. Pivot: the base ring centre; +X forward, +Z up. Mount: CollarSocket (neck_01). '
                  'No collision.', nocol=True)
    NS, GAP, TH = 10, 70.0, 0.015
    angs = [math.radians(GAP / 2 + (360 - GAP) * k / NS) for k in range(NS + 1)]
    prof = [(0.0, 0.10), (0.075, 0.122), (0.14, 0.14)]                       # (z, r): a slight outward curve
    def top_z(k):                                                            # the rounded tips: the last columns drop
        return {0: 0.112, 1: 0.133, NS - 1: 0.133, NS: 0.112}.get(k, 0.14)

    def col(k, inset):
        t = angs[k]
        out = []
        for z, r in prof:
            z_ = z if z < 0.1 else top_z(k)
            out.append(((r - inset) * math.cos(t), (r - inset) * math.sin(t), z_))
        return out
    o, i_ = bmesh.new(), bmesh.new()
    CO = [[o.verts.new(p) for p in col(k, 0.0)] for k in range(NS + 1)]
    CI = [[i_.verts.new(p) for p in col(k, TH)] for k in range(NS + 1)]
    CIo = [[o.verts.new(p) for p in col(k, TH)] for k in range(NS + 1)]     # inner copies for the top rim / caps (outer swatch)
    COi = [[i_.verts.new(p) for p in col(k, 0.0)] for k in range(NS + 1)]   # outer copies for the bottom rim (inner swatch)
    for k in range(NS):
        for r in range(len(prof) - 1):
            o.faces.new((CO[k][r], CO[k + 1][r], CO[k + 1][r + 1], CO[k][r + 1]))
            i_.faces.new((CI[k][r], CI[k][r + 1], CI[k + 1][r + 1], CI[k + 1][r]))
        o.faces.new((CO[k][-1], CO[k + 1][-1], CIo[k + 1][-1], CIo[k][-1]))      # top rim
        i_.faces.new((COi[k][0], CI[k][0], CI[k + 1][0], COi[k + 1][0]))         # bottom rim
    for k, s_ in ((0, 1), (NS, -1)):                                              # the end caps (the tips)
        for r in range(len(prof) - 1):
            q = (CO[k][r], CO[k][r + 1], CIo[k][r + 1], CIo[k][r])
            o.faces.new(q if s_ > 0 else tuple(reversed(q)))
    for bm_, outward in ((o, True), (i_, False)):
        bm_.normal_update()
        for f in bm_.faces:
            c = f.calc_center_median()
            radial = Vector((c.x, c.y, 0)).normalized()
            if abs(f.normal.z) > 0.7:                      # rims: top up, bottom down
                if (f.normal.z > 0) != (c.z > 0.05):
                    f.normal_flip()
            elif abs(f.normal.dot(radial)) > 0.5:          # walls: outer out, inner in
                if (f.normal.dot(radial) > 0) != outward:
                    f.normal_flip()
            elif f.normal.dot(Vector((1, 0, 0))) < 0:      # the tip caps face the front gap
                f.normal_flip()
    a.add(o, 'RockDust')
    a.add(i_, 'RockShadow')


def _s8_hat():
    a = _s8_asset('SM_Pax_Hat_SnapBrim', 'The stowaway\'s snap-brim: the fedora recipe in Ink (crown 10 sides r 10.5 -> 9, '
                  '12 tall, front pinch), a Panel Slate band 2.8, brim r 19 (0.9 wide) snapped down 3 cm at the front '
                  'and up 1 at the back; the 12 degree forward tilt is built in. Pivot at the inner rim centre, front +X '
                  '(the passenger HatMesh transform on `head`, like every SM_Pax_Hat_*). No collision.', nocol=True)
    TILT = R(0, 12, 0)                                    # front down
    NB = 20
    radii = (0.104, 0.15, 0.19)

    def bz(r, th):
        t = (r - radii[0]) / (radii[-1] - radii[0])
        return t * (-0.01 - 0.02 * math.cos(th))
    b = bmesh.new()
    top = [[b.verts.new((r * math.cos(2 * math.pi * k / NB), 0.9 * r * math.sin(2 * math.pi * k / NB),
                         bz(r, 2 * math.pi * k / NB) + 0.012)) for k in range(NB)] for r in radii]
    bot = [[b.verts.new((r * math.cos(2 * math.pi * k / NB), 0.9 * r * math.sin(2 * math.pi * k / NB),
                         bz(r, 2 * math.pi * k / NB))) for k in range(NB)] for r in radii]
    for k in range(NB):
        j = (k + 1) % NB
        for q in range(len(radii) - 1):
            b.faces.new((top[q][k], top[q + 1][k], top[q + 1][j], top[q][j]))
            b.faces.new((bot[q][k], bot[q][j], bot[q + 1][j], bot[q + 1][k]))
        b.faces.new((top[-1][k], bot[-1][k], bot[-1][j], top[-1][j]))
        b.faces.new((top[0][k], top[0][j], bot[0][j], bot[0][k]))
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    a.add(b, 'Ink', mat=TILT)
    crown = bm_cyl(0.105, 0.12, 10, r2=0.09)
    for v in crown.verts:
        if v.co.z > 0 and v.co.x > 0:
            v.co.z -= 0.02 * v.co.x / 0.09              # the front pinch
    bmesh.ops.triangulate(crown, faces=[f for f in crown.faces if len(f.verts) > 4])
    a.add(crown, 'Ink', mat=TILT @ T(0, 0, 0.06))
    a.add(bm_cyl(0.108, 0.028, 10, r2=0.1045), 'PanelSlate', mat=TILT @ T(0, 0, 0.026))


def _s8_shades():
    a = _s8_asset('SM_Stowaway_Shades', 'Chunky 60s wayfarers at 1.5x: an Ink frame front 16 W x 5.5 H x 1.2, trapezoid '
                  'Deep Space Glass lenses 6.5 x 4.5 with a Starlight glint sliver, Ink arms 12 back into the head. '
                  'Pivot: the frame\'s back centre; +X forward (out of the face), +Z up. Mount: ShadesSocket (head). '
                  'No collision.', nocol=True)
    F = FACE['+X']                                        # u = Blender +Y (the viewer's right), v = up, w = out (+X)
    fr = [(-0.080, 0.0275), (0.080, 0.0275), (0.077, -0.010), (0.060, -0.0275), (0.016, -0.022), (0.008, -0.010),
          (-0.008, -0.010), (-0.016, -0.022), (-0.060, -0.0275), (-0.077, -0.010)]
    a.add(bm_extrude(fr, 0.0, 0.012, cham=0.002), 'Ink', mat=F)
    for su in (-1, 1):
        lens = [(su * x, y) for x, y in ((0.0085, 0.020), (0.0735, 0.020), (0.068, -0.016), (0.052, -0.025),
                                         (0.020, -0.022))]
        a.add(bm_extrude(lens, 0.011, 0.0135, back=False), 'DeepSpaceGlass', mat=F)
        gx = su * 0.041
        glint = [(gx - 0.012, -0.012), (gx - 0.008, -0.012), (gx + 0.016, 0.016), (gx + 0.012, 0.016)]
        a.add(bm_flat_tri([glint], 0.0137), 'Starlight', mat=F)
        a.add(bm_box(0.12, 0.006, 0.009), 'Ink', (-0.058, su * 0.077, 0.019))


def _s8_newspaper():
    a = _s8_asset('SM_Stowaway_Newspaper', 'THE DAILY CRATER held open: two 20 x 30 Station Panel halves with a 20 deg '
                  'centre fold, the masthead and STOWAWAYS: A GROWING PROBLEM in Ink, faux type, two eyeholes r 2 '
                  '(8 sides) 7 apart in the upper middle. Pivot: the fold\'s centre; +X toward the reader (the masthead '
                  'side), +Z up; the halves angle back 10 deg each. No collision.', nocol=True)
    T_ = 0.002
    for side in (-1, 1):                                  # -1: the reader's left half (Blender -Y), +1: the right
        Hm = R(0, 0, 10 * side) @ FACE['+X']              # u = Blender +Y, v = up, w = out
        u0, u1 = (0.0, 0.20) if side > 0 else (-0.20, 0.0)
        hole = ngon(0.02, 8, side * 0.035, 0.06, rot=22.5)
        a.add(_s8_sheet(rect(u0, -0.15, u1, 0.15), [hole], -T_ / 2, T_ / 2), 'StationPanel', mat=Hm)
        uc = side * 0.10
        W = T_ / 2 + 0.0003
        if side < 0:
            _s8_label(a, 'THE DAILY', 0.035, 'Ink', Hm, uc - 0.004, 0.118, W, 0.185)
            _s8_label(a, 'STOWAWAYS:', 0.020, 'Ink', Hm, uc - 0.004, 0.018, W, 0.185)
        else:
            _s8_label(a, 'CRATER', 0.035, 'Ink', Hm, uc + 0.004, 0.118, W, 0.185)
            _s8_label(a, 'A GROWING', 0.020, 'Ink', Hm, uc + 0.004, 0.018, W, 0.185)
            _s8_label(a, 'PROBLEM', 0.020, 'Ink', Hm, uc + 0.004, -0.012, W, 0.185)
        rules = [rect(u0 + 0.008, 0.091, u1 - 0.008, 0.095)]
        cols = []
        for c_ in range(2):
            cu0 = u0 + 0.012 + c_ * 0.092
            for r_ in range(5):
                y = (-0.045 if side < 0 else -0.040) - 0.020 * r_
                cols.append(rect(cu0, y - 0.003, cu0 + (0.080 if r_ % 3 else 0.064), y + 0.003))
        a.add(bm_flat_tri(rules + cols, W), 'Ink', mat=Hm)


# ================================================================ 6. the suitcase with legs and the open case
def _s8_case():
    a = _s8_asset('SM_Stowaway_Case', 'The suitcase with legs (the rack hiding spot): SM_Bag_Suitcase\'s look stood on '
                  'end, 55 W x 32 D x 80 H from Z 22, Hull Cream seam band, chrome bumpers, Hi-Vis top handle, chrome '
                  'latches; Rock Dust legs with a 10 deg knee kink and Ink shoes; a scrawled MINE tag on a cord. Pivot: '
                  'the floor centre between the shoes; +X the front (to the aisle), +Z up. No collision (the '
                  'stowaway\'s capsule is sized to the case).', nocol=True)
    Wd, Ww, Hh, Z0 = 0.32, 0.55, 0.80, 0.22
    a.add(bm_box(Wd, Ww, Hh, 0.03, 2), 'CabinTeal', (0, 0, Z0 + Hh / 2))
    a.add(bm_prism(rrect(Ww + 0.006, Hh + 0.006, 0.033, 3), -0.015, 0.015), 'HullCream', mat=T(0, 0, Z0 + Hh / 2) @ FACE['+X'])
    for sx in (-1, 1):
        for sy in (-1, 1):
            a.add(bm_cyl(0.024, Hh - 0.06, 8), 'ChromeTrim', (sx * (Wd / 2 - 0.022), sy * (Ww / 2 - 0.022), Z0 + Hh / 2))
    top = Z0 + Hh
    for py in (-0.09, 0.09):                                                       # the handle: 1.5x, on two posts
        a.add(bm_box(0.03, 0.03, 0.05, 0.006, 1), 'HiVisYellow', (0, py, top + 0.022))
    a.add(bm_cyl(0.02, 0.21, 12), 'HiVisYellow', (0, 0, top + 0.055), (90, 0, 0))
    for py in (-0.18, 0.18):                                                       # the latches over the seam
        a.add(bm_box(0.05, 0.04, 0.012, 0.004, 1), 'ChromeTrim', (0, py, top + 0.004))
    for sy in (-1, 1):                                                             # the legs and shoes
        a.add(tube3d([(0.0, sy * 0.08, Z0 + 0.015), (0.017, sy * 0.08, 0.14), (0.0, sy * 0.08, 0.045)], 0.045, 8), 'RockDust')
        a.add(bm_box(0.14, 0.08, 0.06, 0.022, 2), 'Ink', (0.035, sy * 0.08, 0.03))
    # the MINE tag: the bags' tag card hung down the front face from the handle, tilted 10 deg, scrawled MINE
    F = FACE['+X']
    tc = Vector((0.07, 0.93))                                                      # (u, v) on the front face
    TF = T(Wd / 2 + 0.0015, 0, 0) @ F @ T(tc.x, tc.y, 0) @ R(0, 0, -10)
    a.add(bm_box(0.15, 0.08, 0.004, 0.002, 1), 'Starlight', mat=TF @ T(0, 0, 0.002))
    a.add(bm_cyl(0.007, 0.002, 8), 'Ink', mat=TF @ T(-0.058, 0.0, 0.0042))
    hole = TF @ Vector((-0.058, 0.0, 0.004))
    cord(a, [(0.0, 0.02, top + 0.06), (0.06, 0.03, top + 0.05), (Wd / 2 + 0.006, hole.y, top + 0.004),
             (Wd / 2 + 0.005, hole.y, top - 0.03), tuple(hole + Vector((0.001, 0, 0.0)))], 0.004, 'ChromeTrim', 6)
    _s8_label(a, 'MINE', 0.045, 'Ink', TF, 0.012, 0.0, 0.0045, 0.11, kmin=0.8)


def _s8_case_open():
    a = _s8_asset('SM_Stowaway_Case_Open', 'What the suitcase sheds: the case lying open like a clam, both halves flat, '
                  '110 (Y) x 80 (X) x 16; Panel Slate lining, a HOME SWEET HOME card taped in the lid, a pillow in the '
                  'base. Pivot: the floor, centre of its +X edge (the case\'s back bottom edge: spawn it at pitch -90 '
                  'and tip it to 0); +Z up. Two flat box UCX (one per half).')
    Lx, Ly, H = 0.80, 0.55, 0.16
    outer, inner = rrect(Lx, Ly, 0.03, 2), rrect(Lx - 0.05, Ly - 0.05, 0.012, 2)
    for sy in (-1, 1):
        m = T(-Lx / 2, sy * (Ly / 2 + 0.002), 0)
        a.add(bm_extrude(outer, 0.0, 0.025), 'CabinTeal', mat=m)
        a.add(bm_wall(outer, 0.025, H - 0.015), 'CabinTeal', mat=m)
        a.add(bm_rim(outer, inner, H - 0.015, H), 'HullCream', mat=m)
        w = bm_wall(inner, 0.024, H)
        bmesh.ops.reverse_faces(w, faces=w.faces)
        a.add(w, 'PanelSlate', mat=m)
        a.add(bm_flat_polys([inner], 0.0255), 'PanelSlate', mat=m)
        for ey in (-1, 1):
            a.add(bm_cyl(0.018, Lx - 0.08, 8), 'ChromeTrim', mat=m @ T(0, ey * (Ly / 2 - 0.012), 0.022) @ R(0, 90, 0))
        a.col((Lx, Ly, H), (-Lx / 2, sy * (Ly / 2 + 0.002), H / 2))
    # the lid (+Y half): the card taped to the lining, reading across the half (text up = -X)
    CF = T(-Lx / 2 - 0.05, Ly / 2 + 0.002, 0.0265) @ R(0, 0, 90)
    a.add(bm_box(0.46, 0.075, 0.003), 'Starlight', mat=CF @ T(0, 0, 0.0015))
    for su in (-1, 1):
        a.add(bm_box(0.05, 0.022, 0.001), 'HullCream', mat=CF @ T(su * 0.225, 0.03, 0.0035) @ R(0, 0, su * 25))
    _s8_label(a, 'HOME SWEET HOME', 0.030, 'Ink', CF, 0.0, 0.0, 0.0032, 0.44)
    # the base (-Y half): a little pillow at the far end
    a.add(bm_box(0.17, 0.30, 0.055, 0.022, 2), 'Starlight', mat=T(-Lx + 0.14, -(Ly / 2 + 0.002), 0.052) @ R(0, -8, 0))


def stage8_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Stage8'
    punch = _s8_punch('SM_Tool_TicketPunch', 'all')
    _s8_punch('SM_Tool_TicketPunch_Body', 'body')
    _s8_punch('SM_Tool_TicketPunch_Lever', 'lever')
    _s8_board(punch)
    _s8_pass('SM_Pax_BoardingPass', False)
    _s8_pass('SM_Pax_BoardingPass_Punched', True)
    _s8_coat()
    _s8_collar()
    _s8_hat()
    _s8_shades()
    _s8_newspaper()
    _s8_case()
    _s8_case_open()
    SECTION = keep


# ================================================================ the mannequin frames
def _ue_rot_axes(p, y, r):
    """UE FRotator (pitch, yaw, roll) degrees -> its X, Y, Z axes in the parent frame (FRotationMatrix)."""
    SP, CP = math.sin(math.radians(p)), math.cos(math.radians(p))
    SY, CY = math.sin(math.radians(y)), math.cos(math.radians(y))
    SR, CR = math.sin(math.radians(r)), math.cos(math.radians(r))
    X = Vector((CP * CY, CP * SY, SP))
    Y = Vector((SR * SP * CY - CR * SY, SR * SP * SY + CR * CY, -SR * CP))
    Z = Vector((-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP))
    return X, Y, Z


def _bone(name):
    L, X, Y, Z = MANNY_BONES[name]
    return Vector(L), Vector(X), Vector(Y), Vector(Z)


def _comp_frame_rel(bone, loc, rot):
    """A transform relative to a bone (UE loc cm, rotator) -> component-space (location, X, Y, Z)."""
    L, bX, bY, bZ = _bone(bone)
    ax = _ue_rot_axes(*rot)
    to_c = lambda v: bX * v[0] + bY * v[1] + bZ * v[2]
    return L + to_c(loc), to_c(ax[0]), to_c(ax[1]), to_c(ax[2])


def _comp_to_char(L, X, Y, Z):
    """Component-space frame -> Blender character-local matrix (character faces Blender +X), for a mesh built in
    Blender and imported with Y flipped. map(v) = (v.y, v.x, v.z); columns map(X), map(-Y), map(Z)."""
    mp = lambda v: Vector((v.y, v.x, v.z))
    cx, cy, cz = mp(X), mp(-Y), mp(Z)
    m = Matrix(((cx.x, cy.x, cz.x, 0), (cx.y, cy.y, cz.y, 0), (cx.z, cy.z, cz.z, 0), (0, 0, 0, 1)))
    m.translation = mp(L) / 100.0
    return m


def s8_attach(name):
    """Blender character-local matrix of an attach point (CoatSocket, CollarSocket, ShadesSocket, PassHand, Hat)."""
    if name in S8_SOCKETS:
        _, L = S8_SOCKETS[name]
        return _comp_to_char(Vector(L), Vector((0, 1, 0)), Vector((-1, 0, 0)), Vector((0, 0, 1)))
    if name == 'PassHand':
        return _comp_to_char(*_comp_frame_rel('hand_r', PASSHAND_REL[0], (0.0, PASSHAND_REL[1], 0.0)))
    if name == 'Hat':
        return _comp_to_char(*_comp_frame_rel('head', HAT_REL[0], HAT_REL[1]))
    raise KeyError(name)


def _s8_socket_rel(name):
    """The socket relative to its bone (UE: location cm, rotator degrees) for the report (the editor script recomputes it)."""
    bone, L = S8_SOCKETS[name]
    bL, bX, bY, bZ = _bone(bone)
    d = Vector(L) - bL
    rel_loc = (d.dot(bX), d.dot(bY), d.dot(bZ))
    sx, sy, sz = Vector((0, 1, 0)), Vector((-1, 0, 0)), Vector((0, 0, 1))
    # relative axes in the bone frame -> rotator (UE): pitch = asin(X.z), yaw = atan2(X.y, X.x), roll from Y, Z
    X = Vector((sx.dot(bX), sx.dot(bY), sx.dot(bZ)))
    Y = Vector((sy.dot(bX), sy.dot(bY), sy.dot(bZ)))
    Z = Vector((sz.dot(bX), sz.dot(bY), sz.dot(bZ)))
    pitch = math.degrees(math.asin(max(-1, min(1, X.z))))
    yaw = math.degrees(math.atan2(X.y, X.x))
    pitch = math.degrees(math.atan2(X.z, math.hypot(X.x, X.y)))
    SY = _ue_rot_axes(pitch, yaw, 0.0)[1]                 # FMatrix::Rotator: roll from the Y and Z axes
    roll = math.degrees(math.atan2(Z.dot(SY), Y.dot(SY)))
    return bone, rel_loc, (pitch, yaw, roll)


# ================================================================ checks
def stage8_post_build():
    tot = 0
    for nm, b in S8_BUDGET.items():
        a = ASSETS[nm]
        over = '  OVER' if a.tris > b else ''
        print(f'S8 TRIS {nm}: {a.tris} / {b}{over}  sockets {[n for n, _ in a.sockets]}  UCX {len(a.ucx)}')
        if nm not in ('SM_Tool_TicketPunch_Body', 'SM_Tool_TicketPunch_Lever'):
            tot += a.tris
    print(f'S8 TRIS total (punch counted once, complete): {tot} (brief about 5,200)')
    for nm, s, cap, k in S8.get('labels', []):
        print(f'S8 LABEL {nm} {s!r}: cap {cap * 100:.2f} cm, sideways {k:.2f}')
    # the punch hanging on the board: its extent on the board face and its clearance to the other hooks' cards
    H = S8['punch_home']
    pts = [H @ v.co for v in ASSETS['SM_Tool_TicketPunch'].obj.data.vertices]
    us, vs, ws = [p.y for p in pts], [p.z for p in pts], [p.x for p in pts]
    print(f'S8 PUNCH hanging on Home_Punch: u {min(us) * 100:.1f}..{max(us) * 100:.1f} cm, v {min(vs) * 100:.1f}..'
          f'{max(vs) * 100:.1f} cm, w {min(ws) * 100:.1f}..{max(ws) * 100:.1f} cm off the back face; halo polys '
          f'{S8["halo_polys"]}')
    for nm in ('SM_Tool_TicketPunch', 'SM_Pax_BoardingPass', 'SM_Stowaway_Case', 'SM_Stowaway_Case_Open',
               'SM_Stowaway_Newspaper', 'SM_Stowaway_CoatSkirt', 'SM_Stowaway_Collar', 'SM_Pax_Hat_SnapBrim',
               'SM_Stowaway_Shades', 'SM_Cabin_PurserHooks'):
        vs_ = [v.co for v in ASSETS[nm].obj.data.vertices]
        lo = [min(v[i] for v in vs_) * 100 for i in range(3)]
        hi = [max(v[i] for v in vs_) * 100 for i in range(3)]
        print(f'S8 BOUNDS {nm} (Blender cm; UE Y = -Blender Y): X {lo[0]:.1f}..{hi[0]:.1f}  Y {lo[1]:.1f}..{hi[1]:.1f}  '
              f'Z {lo[2]:.1f}..{hi[2]:.1f}')
    for nm in S8_SOCKETS:
        bone, rl, rr = _s8_socket_rel(nm)
        print(f'S8 SOCKET {nm} on {bone}: rel loc ({rl[0]:.2f}, {rl[1]:.2f}, {rl[2]:.2f}) rot (pitch {rr[0]:.2f}, '
              f'yaw {rr[1]:.2f}, roll {rr[2]:.2f}); component {S8_SOCKETS[nm][1]}')
    print(f'S8 SOCKET PassHand on hand_r: rel loc {PASSHAND_REL[0]} rot (pitch 0, yaw {PASSHAND_REL[1]}, roll 0)')
    L, X, Y, Z = _comp_frame_rel('head', HAT_REL[0], HAT_REL[1])
    print(f'S8 HAT frame (BP HatMesh on head): component loc ({L.x:.2f}, {L.y:.2f}, {L.z:.2f}) X ({X.x:.3f}, {X.y:.3f}, '
          f'{X.z:.3f}) Z ({Z.x:.3f}, {Z.y:.3f}, {Z.z:.3f})')
    print('S8 PLACE SM_Cabin_PurserHooks (+ _OnOrder at the same transform): world (85, -2390, 125) yaw 90 (brief)')


# ================================================================ previews
MANNY_FBX = os.path.join(OUT, 'Source', 'Manny_Simple.fbx')


def _s8_manny_bm():
    """The passenger mannequin (reference pose) as a bmesh in character-local Blender metres, facing +X; None if the
    FBX is missing."""
    if not os.path.isfile(MANNY_FBX):
        print('S8 NOTE Manny_Simple.fbx missing: the stowaway previews use the grey stand-in')
        return None
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=MANNY_FBX)
    new = [o for o in bpy.data.objects if o not in before]
    me_obj = next(o for o in new if o.type == 'MESH')
    bm = bmesh.new()
    bm.from_mesh(me_obj.data)
    bmesh.ops.transform(bm, matrix=R(0, 0, 90) @ me_obj.matrix_world, verts=bm.verts)
    for o in new:
        bpy.data.objects.remove(o, do_unlink=True)
    for m in [m for m in bpy.data.materials if m.name.startswith('MI_Manny')]:
        bpy.data.materials.remove(m)
    zs = [v.co.z for v in bm.verts]
    print(f'S8 MANNY imported: {len(bm.faces)} faces, height {max(zs):.3f} m')
    return bm


def _s8_person(name, base, tint, hat, manny, stowaway):
    """A passenger at base (Blender matrix, facing its +X): the mannequin (or stand-in) in tint, the hat on the BP's
    HatMesh frame, and the stowaway's props on their sockets. Returns the objects made."""
    before = {o.name for o in PREVIEW.objects}
    if manny is None:
        standin(name, base, tint, hat)
    else:
        cache = S8.setdefault('manny_me', {})
        if tint not in cache:                             # one merged mesh per tint, linked by every copy
            ob = pv_mesh(name, [(manny.copy(), tint, Matrix.Identity(4))])
            cache[tint] = ob.data
            ob.matrix_world = base
        else:
            ob = bpy.data.objects.new(name, cache[tint])
            PREVIEW.objects.link(ob)
            ob.matrix_world = base
        inst(hat, base @ s8_attach('Hat'))
        if stowaway:
            inst('SM_Stowaway_CoatSkirt', base @ s8_attach('CoatSocket'))
            inst('SM_Stowaway_Collar', base @ s8_attach('CollarSocket'))
            inst('SM_Stowaway_Shades', base @ s8_attach('ShadesSocket'))
    return [o for o in PREVIEW.objects if o.name not in before]


def stage8_previews():
    global S8C
    S8C = bpy.data.collections.new('PreviewStage8')
    scene.collection.children.link(S8C)
    S8C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X0 = SX8
    manny = _s8_manny_bm()
    S8['manny'] = manny is not None
    # ---- the board wall: bulkhead B (Hull Cream) 10 cm behind the board's back, the cabin floor
    pv_mesh('pv_s8_wall', [(bm_box(0.1, 4.0, 2.6), 'HullCream', T(X0 - 0.15, 0.0, 1.3)),
                           (bm_box(3.0, 4.0, 0.1), 'StationPanel', T(X0 + 1.4, 0.0, -0.05))])
    BZ = 0.90                                                       # the board's bottom over the cabin floor (world Z 125)
    for k, home in ((0, True), (1, False)):
        Bm = T(X0, -0.65 + 1.30 * k, BZ)
        inst('SM_Cabin_PurserHooks', Bm)
        inst('SM_Cabin_PurserHooks_OnOrder', Bm)
        if home:
            inst('SM_Tool_TicketPunch', Bm @ sk('SM_Cabin_PurserHooks', 'Home_Punch'))
        S8[f'board{k}'] = Bm
    # ---- the punch alone, three views, on a slate backdrop, plus its solid black twin; body + lever closed
    PY = 3.0
    pv_mesh('pv_s8_punchbg', [(bm_box(0.05, 2.4, 1.4), 'StationPanel', T(X0 - 0.10, PY, 1.0))])
    TOP = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))            # X -> +Y, Z (throat) -> +X (the camera)
    inst('SM_Tool_TicketPunch', T(X0, PY - 0.62, 1.0) @ R(0, 0, 90))                  # side on: throat up, handles right
    inst('SM_Tool_TicketPunch', T(X0, PY + 0.02, 1.0) @ TOP)                          # top: the throat toward the camera
    inst('SM_Tool_TicketPunch', T(X0, PY + 0.30, 1.0) @ R(0, 0, 180))                 # the jaw end on
    inst('SM_Tool_TicketPunch', T(X0, PY + 0.55, 1.0) @ R(0, 0, 60) @ R(-25, 0, 0))   # three-quarter
    inst('SM_Tool_TicketPunch_Body', T(X0, PY + 0.80, 1.0) @ R(0, 0, 90))
    inst('SM_Tool_TicketPunch_Lever', T(X0, PY + 0.80, 1.0) @ R(0, 0, 90) @ R(0, -12, 0))   # closed: Blender -12 about Y = UE pitch +12
    o = inst('SM_Tool_TicketPunch', T(X0, PY - 0.30, 1.0) @ R(0, 0, 90))
    S8['black'] = [o]
    # ---- the passes at 1.2 m on a cabin-cream backdrop
    QY = 5.0
    pv_mesh('pv_s8_passbg', [(bm_box(0.05, 1.6, 1.0), 'PanelSlate', T(X0 - 0.10, QY, 1.2))])
    inst('SM_Pax_BoardingPass', T(X0 + 0.02, QY - 0.03, 1.27) @ R(0, 0, 90))
    inst('SM_Pax_BoardingPass_Punched', T(X0 + 0.02, QY - 0.03, 1.13) @ R(0, 0, 90))
    # ---- the stowaway and P-02: front, side and back pairs, and their solid black pair (front)
    CY = 8.0
    for yoff, yaw in ((0.0, 0), (30.0, 90), (34.0, 180)):
        pv_floor(f'pv_s8_floor{int(yoff)}', 6, 4, (X0 + 1.0, CY + yoff + 0.45))
        _s8_person('pv_s8_stow', T(X0, CY + yoff, 0) @ R(0, 0, yaw), 'RockDust', 'SM_Pax_Hat_SnapBrim', manny, True)
        _s8_person('pv_s8_p02', T(X0, CY + yoff + 0.9, 0) @ R(0, 0, yaw), 'SunsetHaze', 'SM_Pax_Hat_Fedora', manny, False)
        if manny is not None:                                     # P-02 holding the pass (reference pose: arm down)
            inst('SM_Pax_BoardingPass', T(X0, CY + yoff + 0.9, 0) @ R(0, 0, yaw) @ s8_attach('PassHand'))
    pv_floor('pv_s8_floorblk', 6, 4, (X0 + 1.0, CY + 3.05))
    S8['black'] += _s8_person('pv_s8_stow_blk', T(X0, CY + 2.6, 0), 'Ink', 'SM_Pax_Hat_SnapBrim', manny, True)
    S8['black'] += _s8_person('pv_s8_p02_blk', T(X0, CY + 3.5, 0), 'Ink', 'SM_Pax_Hat_Fedora', manny, False)
    # ---- the rack with the case, two real bags; the solid black twin with a real suitcase on end
    RY = 14.0
    Rm = T(X0 + 1.0, RY, 0) @ R(0, 0, 90)               # the rack's open side (local -Y) faces Blender +X (the aisle)
    inst('SM_Cabin_LuggageRack_Floor', Rm)
    inst('SM_Cabin_LuggageRack_Frame', Rm)
    inst('SM_Stowaway_Case', T(X0 + 0.48, RY - 0.62, 0.015))            # a back corner, front to the open side
    inst('SM_Bag_Suitcase', T(X0 + 0.75, RY + 0.05, 0.015) @ R(0, 0, 90))
    inst('SM_Bag_Trunk', T(X0 + 0.80, RY + 0.62, 0.015) @ R(0, 0, 90))
    pv_floor('pv_s8_rackfloor', 5, 4, (X0 + 1.5, RY))
    S8['black'].append(inst('SM_Stowaway_Case', T(X0 + 0.6, RY + 2.6, 0.0)))
    S8['black'].append(inst('SM_Bag_Suitcase', T(X0 + 0.6, RY + 3.4, 0.35) @ R(0, 90, 0)))   # a real suitcase stood on end
    # ---- the open case, the newspaper (held, and lying on a stand-in lid)
    OY = 19.0
    pv_floor('pv_s8_openfloor', 4, 4, (X0 + 0.5, OY))
    inst('SM_Stowaway_Case_Open', T(X0 + 0.5, OY, 0))
    NY = 22.0
    pv_mesh('pv_s8_newsbg', [(bm_box(0.05, 1.6, 1.4), 'PanelSlate', T(X0 - 0.35, NY, 1.2))])
    inst('SM_Stowaway_Newspaper', T(X0, NY - 0.25, 1.35))
    inst('SM_Stowaway_Newspaper', T(X0 + 0.05, NY + 0.30, 0.975) @ R(0, -90, 0))  # lying flat, masthead up
    pv_mesh('pv_s8_lid', [(bm_box(0.45, 0.40, 0.04, 0.02, 2), 'HullCream', T(X0 + 0.05, NY + 0.30, 0.92))])
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        S8C.objects.link(o)


def stage8_renders():
    if os.environ.get('STAGE8_NORENDER'):
        return
    S8C.hide_render = False
    X0 = SX8
    lights = []

    def lamp(loc, e=150, size=0.4):
        pl = bpy.data.lights.new(f'S8Lamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = size
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
    for y_ in (0.0, 3.0, 5.0, 8.5, 12.0, 14.0, 17.0, 19.0, 22.0):
        lamp((X0 + 1.6, y_, 2.6), 220)
    blk = bpy.data.materials.new('S8_SolidBlack')
    blk.use_nodes = True
    bsdf = next(n for n in blk.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1.0)
    bsdf.inputs['Roughness'].default_value = 1.0
    for o in S8.get('black', []):
        for sl in o.material_slots:
            sl.link = 'OBJECT'
            sl.material = blk
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_s8{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
        return tiles[-1]
    B0, B1 = S8['board0'], S8['board1']
    c0, c1 = (B0 @ Vector((0, 0, 0.3))), (B1 @ Vector((0, 0, 0.3)))
    ts(c0 + Vector((1.15, 0.0, 0.05)), c0, 35)                                     # 1 the board, the punch home
    ts(c1 + Vector((1.15, 0.0, 0.05)), c1, 35)                                     # 2 the punch gone: the halo, ON ORDER
    ts(c0 + Vector((1.5, -1.0, 0.45)), (c0 + c1) / 2 + Vector((0, 0, 0.15)), 30)    # 3 both boards from the aisle, the rods
    PY = 3.0
    ts((X0 + 0.80, PY - 0.46, 1.0), (X0, PY - 0.46, 1.0), 50)                       # 4 the punch side on, its black twin
    ts((X0 + 0.70, PY + 0.10, 1.0), (X0, PY + 0.10, 1.0), 50)                       # 5 top (throat to camera), jaw end
    ts((X0 + 0.80, PY + 0.72, 1.0), (X0, PY + 0.72, 1.0), 50)                       # 6 three-quarter; body + lever closed 12
    QY = 5.0
    ts((X0 + 1.2, QY + 0.07, 1.2), (X0, QY + 0.07, 1.2), 50)                        # 6 the passes at 1.2 m
    CY = 8.0
    ts((X0 + 3.2, CY + 0.45, 1.05), (X0, CY + 0.45, 0.95), 35)                      # 7 front: stowaway, P-02 with the pass
    ts((X0 + 3.2, CY + 30.45, 1.05), (X0, CY + 30.45, 0.95), 35)                    # 8 side (their right)
    ts((X0 + 3.2, CY + 34.45, 1.05), (X0, CY + 34.45, 0.95), 35)                    # 9 back
    ts((X0 + 3.0, CY + 3.05, 1.0), (X0, CY + 3.05, 0.92), 35)                       # 10 solid black beside P-02
    ts((X0 + 0.7, CY + 0.15, 1.62), (X0 + 0.05, CY, 1.58), 40)                      # 11 the stowaway's head, close
    RY = 14.0
    ts((X0 + 3.4, RY - 1.6, 1.7), (X0 + 0.8, RY - 0.2, 0.55), 30)                   # 12 the case in the rack
    ts((X0 + 3.6, RY + 3.0, 0.8), (X0 + 0.6, RY + 3.0, 0.5), 35)                   # 13 black: case w/ legs vs suitcase
    OY = 19.0
    ts((X0 + 1.2, OY + 0.9, 1.25), (X0 + 0.1, OY, 0.05), 30)                         # 14 the open case
    NY = 22.0
    ts((X0 + 1.1, NY + 0.0, 1.35), (X0, NY + 0.05, 1.22), 35)                       # 15 the newspaper held and lying
    contact_sheet(tiles, 4, '46_Stage8.png', '46_Stage8_Gray.png')
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    S8C.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
