"""Passenger stage 9 art: the ticket offer and Express Disembarkation (Docs/Art/Brief_Stage9_Lever.md; style
Docs/ArtStyle.md "Express Disembarkation and the ticket offer (stage 9)").

  SM_Cabin_ExpressPanel                         the lever panel on bulkhead A (3): sign, NEW! burst, gauge, INTERLOCK
                                                seat, taped card, Ink gate in a hazard frame, boss, hinge block
  SM_Cabin_ExpressGuard, SM_Cabin_ExpressLever  the red guard (3a) and the Hi-Vis D-handle lever (3b)
  SM_Express_Interlock_Sealed / _Open / _Off    the INTERLOCK tile, three sibling meshes (3d)
  SM_Tool_TicketBook                            the walk-up fare book (4)
  SM_Cabin_PurserHooks_BookHalo                 the book's halo on the purser's board (4a)
  SM_Stowaway_CashWad                           the money from under the hat (5b)

Also (loaded in the editor, so FBX only): SM_Cabin_PurserHooks gets Home_TicketBook = the book's pivot pose (4a),
SM_Ship_BulkheadA the ExpressLever socket (2; build_ship.py), SM_Float_Bubble the HatTop socket (6; build_blowout.py).
`--only Stage9` exports those three too (their `also`). add_stage9_sockets.py adds the two sockets in the editor
without a re-import.

The thinking stickers T_Pax_Thinking_1..3 are build_thinking_icons.py (Pillow); the sounds Tools/Audio/synth_sfx.py.

Not run on its own: build_first_playable.py exec's this file after build_stage8.py and calls stage9_meshes() before its
build loop, stage9_post_build() after it, stage9_previews() before the FBX export and stage9_renders() at the end.
`--only Stage9` renders 47_Stage9.png (+ _Gray). STAGE9_NORENDER=1 skips the renders.

Frames. Every mesh is built with +X its front and +Z up; the FBX import flips Blender Y. The panel's drawing frame is
FACE['+X']: x = u (the reader's right, toward the door = Blender +Y = UE -Y), y = v (up), z = out of the wall (+X).
"""

S9 = {}
S9C = None
S9_BUDGET = {'SM_Cabin_ExpressPanel': 2600,      # Review 1: panel 2,600 and book 950 (keep all the text)
             'SM_Cabin_ExpressGuard': 300, 'SM_Cabin_ExpressLever': 400,
             'SM_Express_Interlock_Sealed': 250, 'SM_Express_Interlock_Open': 250, 'SM_Express_Interlock_Off': 250,
             'SM_Tool_TicketBook': 950, 'SM_Cabin_PurserHooks_BookHalo': 40, 'SM_Stowaway_CashWad': 120}
SX9 = -700.0                                   # the stage 9 studio (Blender X, m), clear of stage 8's at -640

EP_F = FACE['+X']                              # panel drawing frame: x = u, y = v, z = out
EP_PLATE = 0.03                                # the back plate's front face
EP_GATE = 0.04                                 # the gate plate's face
EP_GAUGE = (-0.26, -0.15)
EP_GAUGE_FACE = 0.046                          # the gauge face: 1.6 proud of the back plate
EP_SEAT = (-0.04, -0.14)
EP_LAMP_Z = 0.036                              # the tile's pivot (its 1.2 thick lens sits on the plate face)
EP_HINGE = (0.24, 0.21, 0.07)                  # guard hinge axis: (u, v, out)
EP_PIVOT = (0.24, -0.24, 0.082)                # lever pivot
GUARD_OPEN, LEVER_FIRED = 95.0, 90.0
TILE_K = 1.5
BOOK_HANG_Z = 0.1325                           # the ring's top inside, above the book's centre


def _s9_asset(name, note, nocol=False, tool=False):
    a = (Tool if tool else Asset)(name, note, nocol=nocol)
    a.section = 'Stage9'
    return a


def _s9_label(a, s, cap, sw, F, u, v, z, room, kmin=0.75, res=1, left=False):
    """Text at (u, v) on frame F (centred, or left-aligned at u), cap kept, condensed sideways down to kmin to fit
    room; below that shrunk evenly. Logs S9 LABEL."""
    b = bm_text(s, cap, None, res)
    xs = [q.co.x for q in b.verts]
    w = max(xs) - min(xs)
    k = min(1.0, room / w)
    f = 1.0
    if k < kmin:
        f = room / (w * kmin)
        k = kmin
    x0 = min(xs) if left else (max(xs) + min(xs)) / 2
    tr = sum(len(q.verts) - 2 for q in b.faces)
    a.add(b, sw, mat=F @ T(u, v, z) @ Matrix.Diagonal((k * f, f, 1, 1)) @ T(-x0, 0, 0))
    S9.setdefault('labels', []).append((a.name, s, cap * f, k, tr))


def _ring_flat(outer, inner, z=0.0):
    """A flat band between two matching closed outlines, facing +Z."""
    q = []
    n = len(outer)
    for k in range(n):
        j = (k + 1) % n
        q.append([Vector((*outer[k], z)), Vector((*outer[j], z)), Vector((*inner[j], z)), Vector((*inner[k], z))])
    return orient(bm_tris(q), lambda c: Vector((0, 0, 1)))


def _ell(rx, ry, n, cx=0.0, cy=0.0):
    return [(cx + rx * math.cos(2 * math.pi * k / n), cy + ry * math.sin(2 * math.pi * k / n)) for k in range(n)]


def _tc(a, tag):
    """Tris so far in asset a, logged per part (S9 PARTS)."""
    n = sum(len(f.verts) - 2 for f in a.bm.faces)
    S9.setdefault('parts', []).append((a.name, tag, n))


def gauge_dir(v):
    """Needle direction on the panel face (u, v) for fill v: the dock dial convention (angle = 135 - 270 v about the
    socket's +Z from +X up toward +Y, the reader's left): EMPTY lower left, FULL lower right."""
    a = math.radians(dial_angle(v))
    return Vector((-math.sin(a), math.cos(a)))


# ================================================================ 3. the lever panel
def _s9_panel():
    F = EP_F
    a = _s9_asset('SM_Cabin_ExpressPanel', 'Express Disembarkation lever panel (stage 9 brief 3): Panel Slate back plate '
                  '80 W x 64 H x 3 with a chrome lip and screws; the Hull Cream enamel sign (G badge, EXPRESS / DISEMBARKATION, '
                  'three orange speed lines, "Gopher Spacelines thanks you for flying with us.", 1. LIFT 2. PULL 3. WAVE GOODBYE) '
                  'with an orange NEW! burst; the AIR TANK gauge (chrome bezel, cream face, ticks every 10 %, one Go Green FULL '
                  'band 92-100 %, E and FULL) and REFILL 60 SEC; INTERLOCK and its Ink tile seat; the taped card LAMP WORKS. / '
                  'INTERLOCK ON ORDER.; the Ink gate plate in a hazard-striped frame (door side) with the chrome pivot boss and '
                  'hinge block. Pivot = the back plate centre on the wall (bulkhead A socket ExpressLever), +X out of the wall, '
                  '+Z up, +u (the reader\'s right, toward the door) = UE -Y. Sockets GuardHinge (the guard\'s hinge axis: pitch '
                  '+95 opens it), LeverPivot (yaw 180: pitch +90 fires the lever, out toward the reader), GaugeNeedle and '
                  'Lamp_Interlock (+Z out of the face, +X up: the kit\'s lens convention), UsePoint (+X out). UCX: the back '
                  'plate, the gate (the use target).')
    # back plate, lip, the visible screws (the sign hides two, the hazard frame one)
    a.add(bm_extrude(rrect(0.80, 0.64, 0.04, 3), 0.0, EP_PLATE, cham=0.008, back=False), 'PanelSlate', mat=F)
    a.add(bm_rim(rrect(0.795, 0.635, 0.0375, 3), rrect(0.775, 0.615, 0.0275, 3), 0.024, 0.0315), 'ChromeTrim', mat=F)
    for su, sv in ((0.36, 0.28), (-0.36, -0.28), (0.0, -0.28)):
        a.add(bm_extrude(ngon(0.008, 6, su, sv), EP_PLATE - 0.001, EP_PLATE + 0.003, cham=0.0015, back=False), 'ChromeTrim', mat=F)
    _tc(a, 'plate')
    # ---- the sign: 42 x 26 x 1 at u -37..+5, v +3..+29
    SZ = EP_PLATE + 0.01
    a.add(bm_extrude(rrect(0.42, 0.26, 0.02, 2, -0.16, 0.16), EP_PLATE, SZ, cham=0.002, back=False), 'HullCream', mat=F)
    a.add(_ring_flat(rrect(0.40, 0.24, 0.012, 2, -0.16, 0.16), rrect(0.384, 0.224, 0.006, 2, -0.16, 0.16)), 'PanelSlate',
          mat=F @ T(0, 0, SZ + 0.0003))
    badge_lite(a, 0.035, F @ T(-0.32, 0.24, SZ), n=14)
    _s9_label(a, 'EXPRESS', 0.045, 'Ink', F, -0.14, 0.24, SZ + 0.0004, 0.255)
    _s9_label(a, 'DISEMBARKATION', 0.030, 'Ink', F, -0.16, 0.185, SZ + 0.0004, 0.37)
    for L, h, v in ((0.34, 0.012, 0.153), (0.26, 0.009, 0.138), (0.18, 0.006, 0.126)):
        a.add(bm_flat_polys([rrect(L, h, h / 2 * 0.98, 2, -0.33 + L / 2, v)], SZ + 0.0004), 'ShuttleOrange', mat=F)
    _s9_label(a, 'Gopher Spacelines thanks you', 0.016, 'Ink', F, -0.16, 0.100, SZ + 0.0004, 0.37, res=2)
    _s9_label(a, 'for flying with us.', 0.016, 'Ink', F, -0.16, 0.077, SZ + 0.0004, 0.37, res=2)
    _s9_label(a, '1. LIFT   2. PULL   3. WAVE GOODBYE', 0.012, 'Ink', F, -0.16, 0.056, SZ + 0.0004, 0.37, res=2)   # clear of the rule (v 4-4.8)
    # NEW! burst: 8 points r 4.5 / 2.8, 0.6 proud of the sign, over its top right corner
    star = [((0.045 if k % 2 == 0 else 0.028) * math.cos(math.pi * k / 8 + math.pi / 16),
             (0.045 if k % 2 == 0 else 0.028) * math.sin(math.pi * k / 8 + math.pi / 16)) for k in range(16)]
    a.add(bm_extrude([(0.02 + x, 0.28 + y) for x, y in star], SZ, SZ + 0.006, back=False), 'ShuttleOrange', mat=F)
    _s9_label(a, 'NEW!', 0.014, 'HullCream', F, 0.02, 0.28, SZ + 0.0063, 0.046, kmin=0.7)
    _tc(a, 'sign')
    # ---- the AIR TANK gauge at (-26, -15): bezel r 9-10.5 standing 1.2 over the cream face (1.6 proud of the plate)
    G = F @ T(EP_GAUGE[0], EP_GAUGE[1], 0)
    a.add(lathe_wind([(0.105, EP_PLATE), (0.105, EP_GAUGE_FACE + 0.012), (0.090, EP_GAUGE_FACE + 0.012),
                      (0.090, EP_GAUGE_FACE)], 20), 'ChromeTrim', mat=G, smooth_angle=50)
    a.add(bm_disc(0.0905, 20), 'HullCream', mat=G @ T(0, 0, EP_GAUGE_FACE))
    GZ = EP_GAUGE_FACE + 0.0004
    ticks = []
    for i in range(11):
        d = gauge_dir(i / 10)
        r0 = 0.066 if i == 5 else 0.074
        ticks.append(poly_beam(tuple(d * r0), tuple(d * 0.086), 0.0045 if i == 5 else 0.0035))
    a.add(bm_flat_polys(ticks, GZ), 'Ink', mat=G)
    th = lambda v: 225.0 - 270.0 * v                    # gauge_dir's angle from +u, counter-clockwise
    a.add(bm_flat_polys([flat_sector(0.0575, 0.0725, th(1.0), th(0.92), 3)], GZ), 'GoGreen', mat=G)
    dd = gauge_dir(0.96) * 0.049
    a.add(bm_flat_polys([ngon(0.005, 8, dd.x, dd.y)], GZ), 'Ink', mat=G)
    e = gauge_dir(0.10) * 0.052                         # E and FULL just inside their ends, off the needle's line
    _s9_label(a, 'E', 0.014, 'Ink', G, e.x, e.y, GZ, 0.02)
    f_ = gauge_dir(0.86) * 0.045
    _s9_label(a, 'FULL', 0.014, 'Ink', G, f_.x, f_.y, GZ, 0.045)
    _s9_label(a, 'AIR TANK', 0.012, 'Ink', G, 0.0, 0.034, GZ, 0.10)
    _s9_label(a, 'REFILL 60 SEC', 0.010, 'HullCream', F, EP_GAUGE[0], -0.275, EP_PLATE + 0.0003, 0.15, res=2)
    _tc(a, 'gauge')
    # ---- INTERLOCK: the header and the Ink seat for the 19.5 x 8.25 tile
    _s9_label(a, 'INTERLOCK', 0.016, 'HullCream', F, -0.04, -0.08, EP_PLATE + 0.0003, 0.19, res=3)
    a.add(bm_flat_polys([rrect(0.205, 0.0925, 0.010, 2, *EP_SEAT)], EP_PLATE + 0.0002), 'Ink', mat=F)
    # the taped card: 16 x 4.5 x 0.2, tilted 3 degrees, two Regolith tape tabs
    CC = F @ T(-0.04, -0.245, EP_PLATE + 0.0003) @ R(0, 0, 3)
    a.add(bm_extrude(rect(-0.08, -0.0225, 0.08, 0.0225), 0.0, 0.002, back=False), 'HullCream', mat=CC)
    _s9_label(a, 'LAMP WORKS.', 0.011, 'Ink', CC, 0.0, 0.009, 0.0024, 0.125, res=2)
    _s9_label(a, 'INTERLOCK ON ORDER.', 0.011, 'Ink', CC, 0.0, -0.009, 0.0024, 0.125, res=2)        # clear of the tape tabs
    a.add(bm_flat_polys([rot2(rect(-0.006, -0.016, 0.006, 0.016), g, cx_, 0.0) for cx_, g in ((-0.082, 25), (0.082, -25))],
                        0.0026), 'Regolith', mat=CC)
    _tc(a, 'interlock+card')
    # ---- the gate: Ink plate in a 2 wide hazard frame, the pivot boss, the hinge block
    a.add(bm_extrude(rect(0.12, -0.28, 0.36, 0.21), EP_PLATE, EP_GATE, back=False), 'Ink', mat=F)
    HZ = EP_PLATE + 0.0003
    for x0, y0, x1, y1 in ((0.10, -0.30, 0.38, -0.28), (0.10, 0.21, 0.38, 0.23), (0.10, -0.28, 0.12, 0.21), (0.36, -0.28, 0.38, 0.21)):
        hazard(a, F, x0, y0, x1, y1, w=0.0125, z=HZ)
    _tc(a, 'gate+hazard')
    a.add(bm_cyl(0.035, 0.03, 12), 'ChromeTrim', mat=F @ T(EP_PIVOT[0], EP_PIVOT[1], EP_GATE + 0.015))
    a.add(bm_box(0.22, 0.015, 0.03), 'ChromeTrim', mat=F @ T(0.24, 0.21, EP_GATE + 0.015))
    # sockets
    a.socket('GuardHinge', mat=T(*(F @ Vector(EP_HINGE))))
    a.socket('LeverPivot', mat=T(*(F @ Vector(EP_PIVOT))) @ R(0, 0, 180))
    a.socket('GaugeNeedle', mat=F @ T(EP_GAUGE[0], EP_GAUGE[1], EP_GAUGE_FACE + 0.0006) @ R(0, 0, 90))
    a.socket('Lamp_Interlock', mat=F @ T(EP_SEAT[0], EP_SEAT[1], EP_LAMP_Z) @ R(0, 0, 90))
    a.socket('UsePoint', mat=T(*(F @ Vector((0.24, 0.09, 0.22)))))
    a.col((EP_PLATE, 0.80, 0.64), (EP_PLATE / 2, 0, 0))
    a.col((0.22, 0.28, 0.53), (0.11, 0.24, -0.035))


def _s9_guard():
    g = _s9_asset('SM_Cabin_ExpressGuard', 'Express lever guard (stage 9 brief 3a): a Hazard Red box cover 22 W x 24 H x 17 '
                  'deep, open at the back and the bottom, Ink inside, a Hull Cream rounded triangle (side 12) with an Ink "!" on '
                  'its front. Pivot = the hinge axis along its top (panel socket GuardHinge), +X out, +Z up; UE pitch 0 = shut, '
                  '+95 = open (the free edge swings out and up). No collision.', nocol=True)
    hx = EP_HINGE[2]
    x0, x1 = 0.045 - hx, 0.215 - hx               # back edge (0.5 off the gate), front
    zt, zb = 0.0, -0.24
    t = 0.008
    W = 0.11
    L = [(x0, zt), (x1 - 0.006, zt), (x1 - 0.0018, zt - 0.0018), (x1, zt - 0.006), (x1, zb), (x1 - t, zb), (x1 - t, zt - t), (x0, zt - t)]
    g.add(bm_extrude(L, -(W - t), W - t), 'HazardRed', mat=R(90, 0, 0))            # top + front, across the width
    side = [(x0, zt), (x1 - 0.006, zt), (x1, zt - 0.006), (x1, zb), (x0, zb)]
    for z0_, z1_ in ((-W, -(W - t)), (W - t, W)):                                 # the two side plates (local z = -Blender Y)
        g.add(bm_extrude(side, z0_, z1_), 'HazardRed', mat=R(90, 0, 0))
    # Ink inside: the front's back, the top's underside, the sides' insides (0.5 mm into the open box)
    e = 0.0005
    fr = [(x1 - t - e, -W + t, zt - t), (x1 - t - e, W - t, zt - t), (x1 - t - e, W - t, zb), (x1 - t - e, -W + t, zb)]
    tp = [(x0, -W + t, zt - t - e), (x1 - t, -W + t, zt - t - e), (x1 - t, W - t, zt - t - e), (x0, W - t, zt - t - e)]
    g.add(orient(bm_tris([[Vector(p) for p in fr]]), lambda c: Vector((-1, 0, 0))), 'Ink')
    g.add(orient(bm_tris([[Vector(p) for p in tp]]), lambda c: Vector((0, 0, -1))), 'Ink')
    for s_ in (-1, 1):
        y_ = s_ * (W - t - e)
        f = [Vector((x0, y_, zt - t)), Vector((x1 - t, y_, zt - t)), Vector((x1 - t, y_, zb)), Vector((x0, y_, zb))]
        g.add(orient(bm_tris([f]), lambda c, s_=s_: Vector((0, -s_, 0))), 'Ink')
    # the front: a cream rounded triangle (side 12, point up) with an Ink "!" (cap about 6)
    FG = T(x1, 0, 0) @ FACE['+X']
    tri = rot2(rtri(0.12, 0.010, 3), 90)
    cz = -0.115
    g.add(bm_flat_polys([[(x, y + cz) for x, y in tri]], 0.0004), 'HullCream', mat=FG)
    k = 0.022
    g.add(bm_flat_polys([[(x * k, y * k + cz - 0.003) for x, y in p] for p in EXCL_CM], 0.0008), 'Ink', mat=FG)


def _s9_lever():
    lv = _s9_asset('SM_Cabin_ExpressLever', 'Express lever (stage 9 brief 3b): a chrome arm 2.4 x 2.4 x 28 up from a chrome '
                   'pivot pin, a Hi-Vis Yellow D-handle (a stirrup 14 W x 8.5 H: grip bar r 1.6 across the top, legs r 1.2). '
                   'Pivot = the arm\'s centre line on the boss (panel socket LeverPivot, which is yawed 180: its +X points into '
                   'the wall, +Y toward the door), +Z up the arm; UE pitch 0 = stowed (up), +60 = the 2 s hold\'s end, +90 = '
                   'fired (horizontal, the handle 45 cm off the wall). Symmetric front to back. No collision.', nocol=True)
    lv.add(bm_cyl(0.014, 0.03, 10), 'ChromeTrim', mat=R(90, 0, 0))
    lv.add(bm_box(0.024, 0.024, 0.28, 0.005, 1), 'ChromeTrim', (0, 0, 0.14))
    top = 0.365
    gz = top - 0.016
    lv.add(tube3d([Vector(p) for p in ((0, -0.058, gz), (0, -0.058, 0.316), (0, -0.036, 0.284), (0, 0.036, 0.284),
                                       (0, 0.058, 0.316), (0, 0.058, gz))], 0.012, 8), 'HiVisYellow', smooth_angle=50)
    lv.add(bm_cyl(0.016, 0.14, 12), 'HiVisYellow', mat=T(0, 0, gz) @ R(90, 0, 0), smooth_angle=50)


def _s9_tiles():
    k = TILE_K
    w, h = 0.13 * k, 0.055 * k
    rows = (('Sealed', 'GoGreen_Lamp', 'circle', 'SEALED', 'Ink', 'Ink',
             'lit steady Go Green on MI_Palette_Lamp, an Ink ring mark and SEALED: the inner door is sealed'),
            ('Open', 'HazardRed_Glow', 'tri', 'OPEN', 'Ink', 'Ink',
             'lit Hazard Red on MI_Palette_Lamp, an Ink triangle with an "!" and OPEN: the inner door is open (steady; '
             'blinks 1 Hz with _Off while the lever is held)'),
            ('Off', 'Ink', 'tri', 'OPEN', 'PanelSlate', 'PanelSlate',
             'the blink\'s off state: an Ink lens, the triangle and OPEN in Panel Slate (MI_Palette)'))
    for st, lens, mark, word, mk_sw, txt_sw, what in rows:
        a = _s9_asset(f'SM_Express_Interlock_{st}', f'INTERLOCK tile (stage 9 brief 3d): the docking annunciator recipe at 1.5x, '
                      f'{w * 100:.1f} x {h * 100:.2f} cm; {what}. Siblings _Sealed / _Open / _Off on one pivot = the seat centre '
                      '(panel socket Lamp_Interlock), +Z out of the face, +X up. No collision.', nocol=True)
        a.add(bm_extrude(rrect(w, h, 0.006 * k, 2), -0.004 * k, 0.004 * k, cham=0.0015 * k, back=False), lens, mat=HB_F)
        mz = 0.004 * k + 0.0003
        mx = -w / 2 + 0.016 * k
        if mark == 'circle':
            a.add(_ring_flat(ngon(0.0125, 16, mx, 0), ngon(0.0092, 16, mx, 0), mz), mk_sw, mat=HB_F)
        else:
            cy = -0.0015
            a.add(_ring_flat(ngon(0.0145, 3, mx, cy, rot=90), ngon(0.0095, 3, mx, cy, rot=90), mz), mk_sw, mat=HB_F)
            a.add(bm_flat_polys([[(mx + x * 0.003, cy + y * 0.003 - 0.0004) for x, y in p] for p in EXCL_CM], mz), mk_sw,
                  mat=HB_F)
        tx0 = mx + 0.0165
        room = w / 2 - 0.006 * k - tx0
        _s9_label(a, word, 0.024, txt_sw, HB_F, tx0 + room / 2, 0.0, mz, room, res=3)


# ================================================================ 4. the walk-up fare ticket book
def _s9_book():
    b = _s9_asset('SM_Tool_TicketBook', 'Walk-up fare ticket book (stage 9 brief 4; grabbable, 0.4 kg; 1.5x real, 12 W x 20 H x '
                  '3.2): a Cabin Teal card back, a Hull Cream pad of tickets (Regolith leaf lines on its edges), the top ticket '
                  'in the pass\'s look (a teal header WALK-UP FARE, GOPHER SPACELINES, ONE (1) SEAT, CASH ONLY, NO REFUNDS IN '
                  'FLIGHT, a dotted perforation 3 from the edge), five torn stubs under the chrome binding bar (two rivets), a '
                  'chrome hang ring on top, a Hi-Vis rubber band 5 up from the bottom with a Walnut pencil (Ink tip) tucked '
                  'under it, its tip 3 past the inboard (-Y) edge. No price. Pivot = the book\'s centre, +X out of the front '
                  'face, +Z up the book (the binding), +Y across. Sockets Grip (at the band, front face, centre-left: the held '
                  'socket), Hang (the ring\'s top inside: the point on the hook; +Z up). One box UCX.', tool=True)
    FB = FACE['+X']                                     # x = across (+Y), y = up (+Z), z = out (+X)
    b.add(bm_extrude(rrect(0.12, 0.20, 0.01, 1), -0.016, -0.012, cham=0.0015), 'CabinTeal', mat=FB, sil='body')
    b.add(bm_box(0.022, 0.11, 0.165), 'HullCream', (-0.001, 0, -0.0095), sil='body')
    # the pad's leaf lines on its sides and bottom
    for s_ in (-1, 1):
        Fs = T(0, s_ * 0.0552, 0) @ (R(90, 0, 180) if s_ > 0 else R(90, 0, 0))
        xs = (0.0047, -0.0027) if s_ > 0 else (-0.0047, 0.0027)
        b.add(bm_flat_polys([rect(x_ - 0.0004, -0.091, x_ + 0.0004, 0.072) for x_ in xs]), 'Regolith', mat=Fs)
    Fb = T(0, 0, -0.0922) @ R(180, 0, 0)
    b.add(bm_flat_polys([rect(x_ - 0.0004, -0.054, x_ + 0.0004, 0.054) for x_ in (-0.0047, 0.0027)]), 'Regolith', mat=Fb)
    # the top ticket
    FT = T(0.0102, 0, 0) @ FB
    b.add(bm_flat_polys([rect(-0.055, 0.048, 0.055, 0.073)]), 'CabinTeal', mat=FT)
    _s9_label(b, 'WALK-UP FARE', 0.012, 'HullCream', FT, -0.008, 0.0605, 0.0003, 0.090)
    for i, s in enumerate(('GOPHER SPACELINES', 'ONE (1) SEAT', 'CASH ONLY', 'NO REFUNDS IN FLIGHT')):
        _s9_label(b, s, 0.007, 'Ink', FT, -0.049, 0.036 - 0.015 * i, 0.0003, 0.069, kmin=0.6, left=True)
    dots = [ngon(0.0012, 4, 0.025, 0.046 - 0.012 * k_) for k_ in range(10) if not (-0.059 < 0.046 - 0.012 * k_ < -0.040)]
    b.add(bm_flat_polys(dots, 0.0003), 'Ink', mat=FT)
    b.add(bm_flat_polys([rect(0.031, 0.034, 0.049, 0.038), rect(0.031, 0.024, 0.045, 0.027)], 0.0003), 'Ink', mat=FT)   # the stub
    b.add(bm_flat_polys([_ell(0.0075, 0.0072, 8, -0.044 + 0.022 * k_, 0.0755) for k_ in range(5)], 0.0007), 'HullCream', mat=FT)
    # binding bar, rivets, hang ring
    b.add(bm_box(0.034, 0.12, 0.02, 0.002, 1), 'ChromeTrim', (0, 0, 0.09), sil='body')
    for y_ in (-0.04, 0.04):
        b.add(bm_cyl(0.005, 0.002, 6), 'ChromeTrim', mat=T(0.0175, y_, 0.09) @ R(0, 90, 0))
    b.add(bm_torus(0.018, 0.0035, 10, 4), 'ChromeTrim', mat=T(0, 0, 0.118) @ R(0, 90, 0), sil='ring', smooth_angle=60)
    # the rubber band (5 up from the bottom, 1.5 wide) and the pencil under it, tip 3 past the -Y edge
    BZ = -0.05
    b.add(bm_wall(rect(-0.0165, -0.0605, 0.0108, 0.0605), BZ - 0.0075, BZ + 0.0075), 'HiVisYellow', sil='body')
    tip = Vector((0.0165, -0.090, -0.020))
    d = Vector((0, -math.cos(math.radians(30)), math.sin(math.radians(30))))
    tail = tip - d * 0.09
    m, Lw = along(tail, tail + d * 0.078)
    b.add(bm_cyl(0.006, Lw, 6), 'WalnutVeneer', mat=m @ R(0, 0, 30), sil='pencil')
    m, Lt = along(tail + d * 0.078, tail + d * 0.084)                                 # the sharpened wood
    b.add(bm_cyl(0.006, Lt, 6, r2=0.0036), 'WalnutVeneer', mat=m @ R(0, 0, 30), sil='pencil')
    m, Lt = along(tail + d * 0.084, tip)                                              # the Ink lead
    b.add(bm_cyl(0.0036, Lt, 6, r2=0.0008), 'Ink', mat=m @ R(0, 0, 30), sil='pencil')
    yc = tail.y + d.y * (BZ - tail.z) / d.z                 # where the pencil crosses the band: the band lifts over it
    b.add(bm_box(0.0115, 0.034, 0.015), 'HiVisYellow', (0.0178, yc, BZ))
    S9['book_pencil_cross'] = yc
    b.socket('Grip', (0.0125, -0.02, BZ))
    b.socket('Hang', (0, 0, BOOK_HANG_Z))
    b.col((0.032, 0.12, 0.20), (0, 0, 0))
    return b


def _s9_board_book(book):
    """Home_TicketBook on the purser's board = the book's pivot pose with its Hang on hook B's rod top, its back 1 cm
    off the board; the halo from the hanging book's part hulls."""
    board = ASSETS['SM_Cabin_PurserHooks']
    u, v = PB_HOOKS['B']
    rod_top = v + 0.006
    w = PB_FRONT + 0.010 + 0.016                        # the ring's plane: the back cover 1 cm off the board face
    H = T(*(PB_F @ Vector((u, rod_top, w)))) @ T(0, 0, -BOOK_HANG_Z)
    board.sockets = [(n_, H if n_ == 'Home_TicketBook' else m_) for n_, m_ in board.sockets]
    board.also = tuple(getattr(board, 'also', ())) + ('Stage9',)
    S9['book_home'] = H
    hl = _s9_asset('SM_Cabin_PurserHooks_BookHalo', 'The ticket book\'s halo on the purser\'s board (stage 9 brief 4a): the '
                   'hanging book\'s filled outline (body, ring, pencil notch) grown 1.2 cm, Hull Cream, 1 mm proud of the board. '
                   'Same pivot as SM_Cabin_PurserHooks: place it at the board\'s transform (stage 9 shows it with the book and '
                   'hides _OnOrder). No collision.', nocol=True)
    polys = [hull2d([((H @ p).y, (H @ p).z) for p in pts]) for g_, pts in book.groups.items()]
    halo(hl, polys, PB_FRONT + 0.001, frame=PB_F, grow=0.012)
    S9['halo_polys'] = len(polys)


# ================================================================ 5b. the cash wad
def _s9_wad():
    a = _s9_asset('SM_Stowaway_CashWad', 'The stowaway\'s cash wad (stage 9 brief 5b): a fat roll of Station Panel notes '
                  'folded in half, 12 W x 6 H x 2.5, the fold a rounded U at +X; Ink print bars and an empty oval frame on '
                  'both faces (no face, number or currency), a Shuttle Orange paper band round the middle. Pivot = the band\'s '
                  'centre; +X along the wad (to the fold), +Z up, faces +-Y: attach on PassHand like the pass. No collision.',
                  nocol=True)
    r = 0.0125
    # Review 1 C: the face outline (X, Z) rounds into a U at the fold, r 2.5 on both +X corners; the loose end stays square
    ru = 0.025
    prof = ([(-0.06, -0.03)] + arc_pts(0.06 - ru, -0.03 + ru, ru, -90, 0, 4) + arc_pts(0.06 - ru, 0.03 - ru, ru, 0, 90, 4)
            + [(-0.06, 0.03)])
    a.add(bm_extrude(prof, -r, r), 'StationPanel', mat=R(90, 0, 0))     # profile z -> UE up, depth -> +-Y
    a.add(bm_extrude(rect(-0.011, -0.0135, 0.011, 0.0135), -0.0305, 0.0305), 'ShuttleOrange')
    for s_ in (-1, 1):
        Fw = T(0, s_ * (r + 0.0003), 0) @ (R(90, 0, 180) if s_ > 0 else R(90, 0, 0))
        sx = -s_                                        # the frame's x runs along -X on the +Y face
        bars = [rect(min(sx * -0.052, sx * -0.022), y_ - 0.0016, max(sx * -0.052, sx * -0.022), y_ + 0.0016)
                for y_ in (0.014, 0.0, -0.014)]
        a.add(bm_flat_polys(bars), 'Ink', mat=Fw)
        # Review 1 C: the portrait oval is wider than tall (3.4 x 2.6, 0.3 rule), so it can't read as a 0
        a.add(_ring_flat(_ell(0.017, 0.013, 10, sx * 0.031), _ell(0.014, 0.010, 10, sx * 0.031)), 'Ink', mat=Fw)


def stage9_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Stage9'
    _s9_panel()
    _s9_guard()
    _s9_lever()
    _s9_tiles()
    book = _s9_book()
    _s9_board_book(book)
    _s9_wad()
    for nm in ('SM_Ship_BulkheadA', 'SM_Float_Bubble'):      # their new sockets (ExpressLever, HatTop) export with Stage9
        ASSETS[nm].also = tuple(getattr(ASSETS[nm], 'also', ())) + ('Stage9',)
    SECTION = keep


# ================================================================ checks
def _ue_loc(m):
    p = m.translation
    return (p.x * 100, -p.y * 100, p.z * 100)


def stage9_post_build():
    tot = 0
    for nm, b in S9_BUDGET.items():
        a = ASSETS[nm]
        over = '  OVER' if a.tris > b else ''
        print(f'S9 TRIS {nm}: {a.tris} / {b}{over}  sockets {[n for n, _ in a.sockets]}  UCX {len(a.ucx)}')
        tot += a.tris
    print(f'S9 TRIS total: {tot} (brief about 3,500)')
    for nm, tag, n in S9.get('parts', []):
        print(f'S9 PARTS {nm} up to {tag}: {n}')
    for nm, s, cap, k, tr in S9.get('labels', []):
        print(f'S9 LABEL {nm} {s!r}: cap {cap * 100:.2f} cm, sideways {k:.2f}, {tr} tris')
    for nm in ('SM_Cabin_ExpressPanel', 'SM_Tool_TicketBook'):
        for sn, m in ASSETS[nm].sockets:
            print(f'S9 SOCKET {nm}.{sn}: UE loc ({_ue_loc(m)[0]:.2f}, {_ue_loc(m)[1]:.2f}, {_ue_loc(m)[2]:.2f})')
    for nm, sn in (('SM_Cabin_PurserHooks', 'Home_TicketBook'), ('SM_Ship_BulkheadA', 'ExpressLever'), ('SM_Float_Bubble', 'HatTop')):
        m = dict(ASSETS[nm].sockets)[sn]
        print(f'S9 SOCKET {nm}.{sn}: UE loc ({_ue_loc(m)[0]:.2f}, {_ue_loc(m)[1]:.2f}, {_ue_loc(m)[2]:.2f}), rot 0')
    for nm in ('SM_Cabin_ExpressPanel', 'SM_Cabin_ExpressGuard', 'SM_Cabin_ExpressLever', 'SM_Express_Interlock_Sealed',
               'SM_Tool_TicketBook', 'SM_Stowaway_CashWad', 'SM_Cabin_PurserHooks_BookHalo'):
        vs_ = [v.co for v in ASSETS[nm].obj.data.vertices]
        lo = [min(v[i] for v in vs_) * 100 for i in range(3)]
        hi = [max(v[i] for v in vs_) * 100 for i in range(3)]
        print(f'S9 BOUNDS {nm} (Blender cm; UE Y = -Blender Y): X {lo[0]:.1f}..{hi[0]:.1f}  Y {lo[1]:.1f}..{hi[1]:.1f}  '
              f'Z {lo[2]:.1f}..{hi[2]:.1f}')
    # the moving parts in the panel frame: the guard open, the lever stowed and fired
    pan = dict(ASSETS['SM_Cabin_ExpressPanel'].sockets)
    for nm, sock, ang in (('SM_Cabin_ExpressGuard', 'GuardHinge', 0.0), ('SM_Cabin_ExpressGuard', 'GuardHinge', GUARD_OPEN),
                          ('SM_Cabin_ExpressLever', 'LeverPivot', 0.0), ('SM_Cabin_ExpressLever', 'LeverPivot', 60.0),
                          ('SM_Cabin_ExpressLever', 'LeverPivot', LEVER_FIRED)):
        M_ = pan[sock] @ R(0, -ang, 0)                     # UE pitch +ang = Blender -ang about the socket's Y
        pts = [M_ @ v.co for v in ASSETS[nm].obj.data.vertices]
        xs, ys, zs = [p.x for p in pts], [p.y for p in pts], [p.z for p in pts]
        print(f'S9 MOTION {nm} at {ang:.0f}: out X {min(xs) * 100:.1f}..{max(xs) * 100:.1f}  u {min(ys) * 100:.1f}..'
              f'{max(ys) * 100:.1f}  v {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm; HF Z {238 + min(zs) * 100:.1f}..'
              f'{238 + max(zs) * 100:.1f}')
    # the book on the board
    H = S9['book_home']
    pts = [H @ v.co for v in ASSETS['SM_Tool_TicketBook'].obj.data.vertices]
    print(f'S9 BOOK on Home_TicketBook: back X {min(p.x for p in pts) * 100:.1f} (board face {PB_FRONT * 100:.1f}), '
          f'Z {min(p.z for p in pts) * 100:.1f}..{max(p.z for p in pts) * 100:.1f}, u {min(p.y for p in pts) * 100:.1f}..'
          f'{max(p.y for p in pts) * 100:.1f}; halo polys {S9["halo_polys"]}; pencil crosses the band at y '
          f'{S9["book_pencil_cross"] * 100:.1f}')
    hv = [v.co for v in ASSETS['SM_Cabin_PurserHooks_BookHalo'].obj.data.vertices]
    print(f'S9 HALO u {min(p.y for p in hv) * 100:.1f}..{max(p.y for p in hv) * 100:.1f}  Z {min(p.z for p in hv) * 100:.1f}..'
          f'{max(p.z for p in hv) * 100:.1f} (the card cord at Z about 20.8; the board edge u +-18.75 inside its rim)')
    print('S9 PLACE SM_Cabin_ExpressPanel: bulkhead A socket ExpressLever = world (110, -1625, 273) yaw -90 (brief 2)')


# ================================================================ previews
def _s9_billboard(name, png, mat, size):
    """A textured preview card facing local +X (the camera side), size x size m, straight alpha."""
    me = bpy.data.meshes.new(name)
    h = size / 2
    me.from_pydata([(0, -h, -h), (0, h, -h), (0, h, h), (0, -h, h)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new()
    for li, (u_, v_) in zip(range(4), ((0, 0), (1, 0), (1, 1), (0, 1))):
        uv.data[li].uv = (u_, v_)
    mt = bpy.data.materials.new(name + '_M')
    mt.use_nodes = True
    nt = mt.node_tree
    bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    tex = nt.nodes.new('ShaderNodeTexImage')
    tex.image = bpy.data.images.load(png)
    nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
    nt.links.new(tex.outputs['Alpha'], bsdf.inputs['Alpha'])
    try:
        nt.links.new(tex.outputs['Color'], bsdf.inputs['Emission Color'])
        bsdf.inputs['Emission Strength'].default_value = 0.6
    except KeyError:
        pass
    me.materials.append(mt)
    o = bpy.data.objects.new(name, me)
    PREVIEW.objects.link(o)
    o.matrix_world = mat
    return o


def _s9_panel_inst(P, guard=0.0, lever=0.0, lamp='Sealed', fill=1.0):
    """The panel and its moving parts at P (the panel pivot's world matrix)."""
    inst('SM_Cabin_ExpressPanel', P)
    inst('SM_Cabin_ExpressGuard', P @ sk('SM_Cabin_ExpressPanel', 'GuardHinge') @ R(0, -guard, 0))
    inst('SM_Cabin_ExpressLever', P @ sk('SM_Cabin_ExpressPanel', 'LeverPivot') @ R(0, -lever, 0))
    inst('SM_DockStation_DialNeedle', P @ sk('SM_Cabin_ExpressPanel', 'GaugeNeedle') @ R(0, 0, dial_angle(fill))
         @ Matrix.Diagonal((1.5, 1.5, 1.5, 1)))
    (inst if lamp == 'Off' else inst_lamp)(f'SM_Express_Interlock_{lamp}', P @ sk('SM_Cabin_ExpressPanel', 'Lamp_Interlock'))


def _s9_crew(name, base):
    """A 180 cm crew stand-in (preview only): no hat."""
    pv_mesh(name, [(bm_cyl(0.19, 1.05, 14, r2=0.15), 'CabinTeal', base @ T(0, 0, 0.525)),
                   (bm_cyl(0.16, 0.42, 14, r2=0.13), 'CabinTeal', base @ T(0, 0, 1.26)),
                   (bm_sphere(0.11, 14, 8), 'SunsetHaze', base @ T(0, 0, 1.69))])


def _s9_bulkhead(B, fired):
    inst('SM_Ship_BulkheadA', B)
    cp = B @ sk('SM_Ship_BulkheadA', 'CyclePanel')
    inst('SM_Airlock_CyclePanel', cp)
    inst('SM_SealWarn_TileBracket', cp)
    inst('SM_SealWarn_Tile_Off', cp @ sk('SM_SealWarn_TileBracket', 'Tile'))
    inst('SM_Airlock_CycleButton', cp @ sk('SM_Airlock_CyclePanel', 'Button'))
    for nm in ('Lamp_Sealed',):
        inst_lamp('SM_Airlock_Lens_Green_On', cp @ sk('SM_Airlock_CyclePanel', nm))
    ds = B @ sk('SM_Ship_BulkheadA', 'Stage9')
    inst('SM_DockStation_Panel', ds)
    for nm, v in (('Needle_Range', 0.3), ('Needle_Closing', 0.1)):
        inst('SM_DockStation_DialNeedle', ds @ sk('SM_DockStation_Panel', nm) @ R(0, 0, dial_angle(v)))
    inst('SM_DockStation_Stick', ds @ sk('SM_DockStation_Panel', 'Stick'))
    inst('SM_DockStation_Lever', ds @ sk('SM_DockStation_Panel', 'Lever'))
    fr = B @ sk('SM_Ship_BulkheadA', 'InnerDoor')
    inst('SM_Airlock_InnerDoor_Frame', fr)
    inst('SM_Airlock_InnerDoor_Leaf', fr @ sk('SM_Airlock_InnerDoor_Frame', 'Hinge'))
    _s9_panel_inst(B @ sk('SM_Ship_BulkheadA', 'ExpressLever'), GUARD_OPEN if fired else 0.0, LEVER_FIRED if fired else 0.0,
                   'Open' if fired else 'Sealed', 0.0 if fired else 1.0)


def _s9_head_centre():
    me = S8.get('manny_me', {}).get('RockDust')
    if me is None:
        return Vector((0.0, 0.0, 1.66))
    vs_ = [v.co for v in me.vertices if v.co.z > 1.56]
    lo = Vector([min(v[i] for v in vs_) for i in range(3)])
    hi = Vector([max(v[i] for v in vs_) for i in range(3)])
    c = (lo + hi) / 2
    S9['head'] = (c, hi.z)
    return c


def stage9_previews():
    global S9C
    S9C = bpy.data.collections.new('PreviewStage9')
    scene.collection.children.link(S9C)
    S9C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X0 = SX9
    S9['black'] = []
    # ---- bulkhead A from the cabin: guard shut (y 0), fired over a crew member at the CYCLE twin (y 8)
    for k, fired in ((0, False), (1, True)):
        B = T(X0, 8.0 * k, 0)
        _s9_bulkhead(B, fired)
        pv_floor(f'pv_s9_floor{k}', 6, 5, (X0 + 2.5, 8.0 * k))
        S9[f'bulk{k}'] = B
    _s9_crew('pv_s9_crew', T(X0 + 0.25 + 0.40, 8.0 - 0.88, 0) @ R(0, 0, 180))
    # ---- panels on a plain wall: shut / open at 60 / fired, then the three lamp and gauge states
    PY = 16.0
    pv_mesh('pv_s9_wall', [(bm_box(0.1, 7.0, 1.6), 'HullCream', T(X0 - 0.05, PY + 2.4, 2.38))])
    states = [(0.0, 0.0, 'Sealed', 1.0), (GUARD_OPEN, 60.0, 'Open', 1.0), (GUARD_OPEN, LEVER_FIRED, 'Open', 0.0),
              (0.0, 0.0, 'Sealed', 1.0), (0.0, 0.0, 'Open', 0.5), (GUARD_OPEN, 30.0, 'Off', 0.0)]
    for i, (g_, l_, lamp, fill) in enumerate(states):
        _s9_panel_inst(T(X0, PY + 1.0 * i, 2.38), g_, l_, lamp, fill)
    # ---- the purser's board: book and punch home; the book gone (the halo)
    BY = 26.0
    pv_mesh('pv_s9_bwall', [(bm_box(0.1, 4.0, 2.6), 'HullCream', T(X0 - 0.15, BY, 1.3)),
                            (bm_box(3.0, 4.0, 0.1), 'StationPanel', T(X0 + 1.4, BY, -0.05))])
    for k, home in ((0, True), (1, False)):
        Bm = T(X0, BY - 0.65 + 1.30 * k, 0.90)
        inst('SM_Cabin_PurserHooks', Bm)
        inst('SM_Cabin_PurserHooks_BookHalo', Bm)
        inst('SM_Tool_TicketPunch', Bm @ sk('SM_Cabin_PurserHooks', 'Home_Punch'))
        if home:
            inst('SM_Tool_TicketBook', Bm @ sk('SM_Cabin_PurserHooks', 'Home_TicketBook'))
        S9[f'board{k}'] = Bm
    # ---- the book alone (front, side, three-quarter), the wad; the black line-up: book, punch, pass, wad
    QY = 31.0
    pv_mesh('pv_s9_bookbg', [(bm_box(0.05, 2.4, 1.2), 'StationPanel', T(X0 - 0.12, QY + 0.4, 1.2))])
    inst('SM_Tool_TicketBook', T(X0, QY - 0.10, 1.2))
    inst('SM_Tool_TicketBook', T(X0, QY + 0.10, 1.2) @ R(0, 0, 90))
    inst('SM_Tool_TicketBook', T(X0, QY + 0.30, 1.2) @ R(0, 0, -35) @ R(0, 15, 0))
    inst('SM_Stowaway_CashWad', T(X0, QY + 0.60, 1.22) @ R(0, 0, 90))                 # its -Y face to the camera
    inst('SM_Stowaway_CashWad', T(X0, QY + 0.80, 1.22) @ R(0, 0, -50) @ R(-20, 0, 0))
    LY = 35.0
    pv_mesh('pv_s9_blkbg', [(bm_box(0.05, 2.4, 1.2), 'StationPanel', T(X0 - 0.12, LY + 0.5, 1.2))])
    S9['black'].append(inst('SM_Tool_TicketBook', T(X0, LY, 1.2)))
    S9['black'].append(inst('SM_Tool_TicketPunch', T(X0, LY + 0.24, 1.20) @ R(0, 0, 90) @ R(0, -90, 0)))
    S9['black'].append(inst('SM_Pax_BoardingPass', T(X0, LY + 0.40, 1.2) @ R(0, 0, 90)))
    S9['black'].append(inst('SM_Stowaway_CashWad', T(X0, LY + 0.74, 1.2) @ R(0, 0, 90)))
    # ---- the stowaway: thinking (bubble, three dots), bought (hat up, the wad in hand)
    CY = 40.0
    manny = True if S8.get('manny_me', {}).get('RockDust') is not None else _s8_manny_bm()   # True: the cached mesh
    hc = _s9_head_centre()
    icons = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Textures', 'Icons')
    pv_floor('pv_s9_stowfloor', 6, 4, (X0 + 1.0, CY + 0.45))
    _s8_person('pv_s9_think', T(X0, CY, 0), 'RockDust', 'SM_Pax_Hat_SnapBrim', manny, True)
    _s9_billboard('pv_s9_bubble', os.path.join(icons, 'T_Pax_Thinking_3.png'), T(X0, CY, 0) @ T(hc.x + 0.05, 0.24, hc.z + 0.27),
                  0.26)
    Bb = T(X0, CY + 0.9, 0)
    before = {o.name for o in PREVIEW.objects}
    _s8_person('pv_s9_bought', Bb, 'RockDust', 'SM_Pax_Hat_SnapBrim', manny, True)
    hat = next(o for o in PREVIEW.objects if o.name not in before and o.name.startswith('SM_Pax_Hat_SnapBrim'))
    hat.matrix_world = Bb @ T(0, 0, 0.10) @ s8_attach('Hat') @ HAT_STOW_ADJ @ R(0, -15, 0)     # up 10, tipped back 15
    inst('SM_Stowaway_CashWad', Bb @ s8_attach('PassHand'))
    # ---- the stowaway in the bubble and ring, the hat on HatTop (8 deg jaunty roll); front pair and side
    FY = 44.0
    for k, yaw in ((0, 0), (1, 90)):
        Bf = T(X0, FY + 3.0 * k, 0) @ R(0, 0, yaw)
        pv_floor(f'pv_s9_floatfloor{k}', 6, 4, (X0 + 1.0, FY + 3.0 * k))
        before = {o.name for o in PREVIEW.objects}
        _s8_person(f'pv_s9_float{k}', Bf, 'RockDust', 'SM_Pax_Hat_SnapBrim', manny, True)
        hat = next(o for o in PREVIEW.objects if o.name not in before and o.name.startswith('SM_Pax_Hat_SnapBrim'))
        bub = Bf @ T(*hc)
        inst('SM_Float_Bubble', bub)
        hat.matrix_world = bub @ sk('SM_Float_Bubble', 'HatTop') @ R(8, 0, 0)
        inst('SM_FloatRing_Full', Bf @ T(0.0228, 0.0, 0.95))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        S9C.objects.link(o)


S9_LAMP_BULK = float(os.environ.get('S9_LAMP_BULK', 200))
S9_LAMP_WALL = float(os.environ.get('S9_LAMP_WALL', 110))


def stage9_renders():
    if os.environ.get('STAGE9_NORENDER'):
        return
    S9C.hide_render = False
    X0 = SX9
    lights = []

    def lamp(loc, e=150, size=0.4):
        pl = bpy.data.lights.new(f'S9Lamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = size
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
    # Review 1 A/B: the first lamps sat 1.6-2 m from the panel at 220-300 W and clipped it (HazardRed read pink and
    # ShuttleOrange yellow). The wall lamps now stand farther out at panel height, so the panel gets about the light
    # the dado stripe gets and the swatches render true.
    for y_ in (-1.0, 1.0, 7.0, 9.0):
        lamp((X0 + 3.2, y_, 1.8), S9_LAMP_BULK)
    for y_ in (16.0, 18.0, 20.0, 22.0):
        lamp((X0 + 2.6, y_, 2.2), S9_LAMP_WALL)
    for y_ in (26.0, 31.0, 35.5, 40.5, 44.0, 47.0):
        lamp((X0 + 1.6, y_, 2.8), 220)
    blk = bpy.data.materials.new('S9_SolidBlack')
    blk.use_nodes = True
    bsdf = next(n for n in blk.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1.0)
    bsdf.inputs['Roughness'].default_value = 1.0
    for o in S9.get('black', []):
        for sl in o.material_slots:
            sl.link = 'OBJECT'
            sl.material = blk
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_s9{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    W = 0.25                                                            # bulkhead A's cabin face
    ts((X0 + W + 3.4, -0.95, 1.6), (X0 + W, -0.85, 1.55), 22)            # 1 bulkhead A's starboard half from the cabin
    ts((X0 + W + 1.2, -0.95, 1.65), (X0 + W, -1.08, 2.30), 26)           # 2 from 1.2 m, eye 165: sign, lamp, gauge read
    ts((X0 + W + 1.9, 8.0 - 0.1, 1.55), (X0 + W + 0.1, 8.0 - 1.0, 2.0), 26)   # 3 fired over the crew member, the guard open
    ts((X0 + W + 0.55, 8.0 - 3.4, 2.35), (X0 + W + 0.3, 8.0 - 0.95, 2.05), 30)   # 4 from starboard: the travel, head clearance
    PY = 16.0
    ts((X0 + 1.05, PY, 2.38), (X0, PY, 2.38), 40)                        # 5 front, guard shut, SEALED, FULL
    ts((X0 + 0.9, PY + 1.0 - 0.55, 2.55), (X0 + 0.1, PY + 1.05, 2.33), 32)   # 6 three-quarter: guard open, lever 60
    ts((X0 + 0.9, PY + 2.0 - 0.60, 2.50), (X0 + 0.2, PY + 2.05, 2.28), 30)   # 7 three-quarter: fired 90
    for i in (3, 4, 5):                                                  # 8-10 SEALED + FULL, OPEN + half, OFF (blink) + E
        ts((X0 + 0.68, PY + i - 0.15, 2.38 - 0.16), (X0, PY + i - 0.15, 2.38 - 0.16), 40)
    BY = 26.0
    for k in (0, 1):                                                     # 11 book and punch home, 12 the book gone
        c = S9[f'board{k}'] @ Vector((0, 0, 0.3))
        ts(c + Vector((1.15, 0.0, 0.05)), c, 35)
    QY = 31.0
    ts((X0 + 0.9, QY + 0.1, 1.2), (X0, QY + 0.1, 1.2), 50)              # 13 the book: front, side, three-quarter
    ts((X0 + 0.60, QY + 0.70, 1.25), (X0, QY + 0.70, 1.21), 50)         # 14 the cash wad (face, three-quarter)
    LY = 35.0
    ts((X0 + 1.7, LY + 0.37, 1.2), (X0, LY + 0.37, 1.2), 50)            # 15 black: book, punch, pass, wad
    CY = 40.0
    ts((X0 + 2.3, CY + 0.45, 1.55), (X0, CY + 0.45, 1.35), 32)          # 16 thinking (three dots) and bought
    FY = 44.0
    ts((X0 + 3.0, FY, 1.45), (X0, FY, 1.35), 32)                          # 17 in the bubble and ring, front
    ts((X0 + 3.0, FY + 3.0, 1.45), (X0, FY + 3.0, 1.35), 32)              # 18 side
    contact_sheet(tiles, 4, '47_Stage9.png', '47_Stage9_Gray.png')
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    S9C.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
