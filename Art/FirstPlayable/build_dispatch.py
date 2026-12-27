# ================================================================ Switch-on S3: the Gibby Dispatch Console (look)
# SM_Dispatch_Console (the cabinet: walnut body on chrome feet, the sloping key bed with three wells, the cream hood with
# three card windows and lamp bosses, the orange GIBBY DISPATCH fascia, the bell shelf), the three piano keys and their
# labels, the flip card's face (slot M_DispatchCard) and back, the diamond lamp off / on, the NOT YET! tape, the desk
# bell and its plunger. Previews on the Gate 3 deck beside the OPEN THE GATE lever and the Wish Book lectern, and the
# review sheet 64_DispatchConsole.
# Brief: Docs/Art/Brief_DispatchConsole.md sections 1-2 and 4. Spec: Docs/SwitchOn_Plan.md section 6.
# exec'd by build_first_playable.py after build_reward_r3.py. Rebuild:
#   blender -b --factory-startup --python build_first_playable.py -- <out> --only Dispatch
#   (DS_NORENDER=1 skips the renders). Import: Art/UI/Dispatch/import_dispatch.py (texture, material, meshes, sounds).
# The cards' sample faces come from Art/UI/Dispatch/build_dispatch_cards.py (run it first).
# The brief is in cm; this script is in metres (Blender), UE = (x, -y, z) x 100.
# Pivot of the console = the floor at the cabinet's front centre, +X toward the player, +Z up. Blender -Y = UE +Y: the
# player's LEFT (key 0, FREIGHT; the lever's side) is Blender -Y; the bell shelf is on Blender +Y.
DS = {}
DS_C = None
DS_Y0 = 1120.0           # preview studio (Blender Y, m): near the origin (float32), 60 m from R3's
DS_BUDGET = {'SM_Dispatch_Console': 2400, 'SM_Dispatch_Key_Freight': 260, 'SM_Dispatch_Key_Passengers': 260,
             'SM_Dispatch_Key_Combo': 260, 'SM_Dispatch_KeyLabel_Freight': 150, 'SM_Dispatch_KeyLabel_Passengers': 150,
             'SM_Dispatch_KeyLabel_Combo': 150, 'SM_Dispatch_CardFace': 4, 'SM_Dispatch_CardBack': 4,
             'SM_Dispatch_Lamp_Off': 60, 'SM_Dispatch_Lamp_On': 60, 'SM_Dispatch_LockTape': 80,
             'SM_Dispatch_Bell': 320, 'SM_Dispatch_BellPlunger': 320}
DS_HALF_W, DS_D, DS_RC, DS_FOOT = 0.65, 0.60, 0.08, 0.06
DS_BED_F, DS_BED_B, DS_BED_A = 0.92, 1.00, 15.0          # the key bed: 92 at the front to 100 at the back, 15 deg
DS_BED_X = -(DS_BED_B - DS_BED_F) / math.tan(math.radians(DS_BED_A))      # the bed's back edge (x -0.299)
DS_BED_L = -DS_BED_X / math.cos(math.radians(DS_BED_A))                   # the bed's slope length (0.309)
DS_HOOD_H, DS_HOOD_A = 0.48, 20.0                         # the riser: 100 to 148, tilted back 20 deg
DS_HOOD_L = DS_HOOD_H / math.cos(math.radians(DS_HOOD_A))                 # its face length (0.511)
DS_HOOD_TX = DS_BED_X - DS_HOOD_H * math.tan(math.radians(DS_HOOD_A))     # the hood's top front edge (x -0.473)
DS_TOP = DS_BED_B + DS_HOOD_H                             # 1.48: the hood top, the fascia from here to 1.70
DS_FASCIA = (DS_HOOD_TX - 0.007, -0.58, DS_TOP, 1.70)     # x front, x back, z0, z1
DS_KEY_Y = (-0.38, 0.0, 0.38)                             # 0 FREIGHT (player's left), 1 PASSENGERS, 2 COMBO
DS_KEYS = ('Freight', 'Passengers', 'Combo')
DS_KEY_BODY = {'Freight': 'PanelSlate', 'Passengers': 'CabinTeal', 'Combo': 'ShuttleOrange'}
DS_KEY_WORD = {'Freight': 'FREIGHT', 'Passengers': 'PASSENGERS', 'Combo': 'COMBO'}
DS_KEY_L, DS_KEY_W, DS_KEY_T, DS_KEY_TOP = 0.30, 0.32, 0.08, 0.03   # a key 30 D x 32 W x 8 H; its top 3 cm over the bed
DS_KEY_CAP = 0.10                                         # the Hi-Vis cap: the front 10 cm
DS_HINGE = -0.28                                          # the hinge on the bed (bed frame x): the key front overhangs 2 cm
DS_WELL = (-0.29, 0.05, 0.17, 0.13)                       # bed frame: x back, x front (past the edge), half width, depth
#   13 deep (Review 2, from 10): the front corner of a key turned 12 deg reaches 11.1 under the bed
DS_PRESS = 12.0                                           # selected: turned 12 deg about Key_n (Review 2; the cap front drops 6.2 cm)
DS_WIN_W, DS_WIN_H, DS_WIN_S = 0.36, 0.40, 0.215          # card windows 36 x 40, centre 21.5 up the hood face
DS_CARD_X = -0.002                                        # the card plane 2 mm behind the hood face (frame 3 mm proud)
DS_LAMP_S = 0.455                                         # the lamp bosses' centre up the hood face
DS_SHELF = (-0.35, -0.05, 0.655, 0.855, DS_BED_F)         # the bell shelf: x0, x1, y0, y1, top z
DS_BED = T(0, 0, DS_BED_F) @ R(0, DS_BED_A, 0)            # bed frame: -X up the slope, +X toward the player, +Z normal
DS_HOOD = T(DS_BED_X, 0, DS_BED_B) @ R(0, -DS_HOOD_A, 0)  # hood frame: +X out of the face, +Z up the face
MAT_DCARD = bpy.data.materials.new('M_DispatchCard')     # export stand-in for the face's slot (the import assigns the real one)
MAT_DCARD.use_nodes = True
_bd = next(n for n in MAT_DCARD.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
_bd.inputs['Base Color'].default_value = [srgb_to_lin(c) for c in hex_srgb('FFF6D8')] + [1]


def _ds(name, note, nocol=True):
    a = Tool(name, note, nocol=nocol)
    a.section = 'Dispatch'
    if os.environ.get('DS_PARTS'):                   # debug: the tris of every part as it is added
        add0 = a.add

        def add_(part, sw, *ar, **kw):
            print(f'DS PART {name} {sw}: {sum(len(f.verts) - 2 for f in part.faces)}')
            return add0(part, sw, *ar, **kw)
        a.add = add_
    return a


def dispatch_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Dispatch'
    ds_console()
    for k in DS_KEYS:
        ds_key(k)
        ds_label(k)
    ds_card()
    ds_lamps()
    ds_tape()
    ds_bell()
    SECTION = keep


def _bevel_vertical(bm, xs, r, segs=3):
    """Round the cabinet's vertical corner edges (x in xs, |y| = the half width) with radius r."""
    bm.normal_update()
    edges = [e for e in bm.edges if abs(e.verts[0].co.x - e.verts[1].co.x) < 1e-6
             and abs(e.verts[0].co.y - e.verts[1].co.y) < 1e-6 and abs(e.verts[0].co.z - e.verts[1].co.z) > 1e-3
             and any(abs(e.verts[0].co.x - x) < 1e-6 for x in xs) and abs(abs(e.verts[0].co.y) - DS_HALF_W) < 1e-6]
    bmesh.ops.bevel(bm, geom=edges, offset=r, segments=segs, profile=0.5, affect='EDGES', clamp_overlap=True)
    return bm


def _profile_solid(pts, xs_round):
    """A side profile (x, z) extruded across the cabinet width, its listed vertical corners rounded."""
    b = bm_extrude(pts, -DS_HALF_W, DS_HALF_W)
    bm_xf(b, FACE['-Y'])                             # drawing (x, y) -> (X, Z); z -> -Y
    return _bevel_vertical(b, xs_round, DS_RC)


# ---------------------------------------------------------------- the cabinet
def ds_console():
    a = _ds('SM_Dispatch_Console', "Gibby Dispatch Console (switch-on S3; Docs/Art/Brief_DispatchConsole.md section 2): a 1960s radio-console cabinet, the Wish Book lectern's sibling. A walnut body 130 W x 60 D, its vertical corners rounded r 8, on four chrome tapered feet 6 tall, with a chrome trim strip round its sides and back at the bed's front height; the key bed sloping 15 deg toward the player from 92 at the front to 100 at the back, with three Ink-lined key wells 34 wide, open at the front so the keys' Hi-Vis fronts show; the Hull Cream hood rising from 100 to 148, tilted back 20 deg, with three card windows 36 x 40 at a pitch of 38 (1.5 cm recesses with Ink side walls and a Hull Cream back wall, framed in chrome 1 wide, 3 mm proud), a chrome diamond lamp boss above each and, along its top edge, PICK A RUN. THE HOST HAS THE FINAL SAY. (Ink on cream); the Shuttle Orange fascia 130 x 22 on top (148-170) with GIBBY DISPATCH in cream on its front and again on its back; the walnut bell shelf 20 W x 30 D at 92 on the far end from the lever (the player's right), on a chrome bracket. Plain walnut sides and back. Pivot = the floor at the cabinet's front centre, +X toward the player, +Z up. Sockets: Key_0..2 (each key's hinge at the back of its well, on the bed: +X down the slope toward the player, +Z the bed's normal; the key turns about the socket's Y, front down), Use_0..2 (each key cap's top centre at rest), Card_0..2 (each window's centre on the card plane, 2 mm behind the hood face: +X out of the face, +Z up it; the card flips about Y), Lamp_0..2 (each boss's face), Bell (the shelf top's centre, +X toward the player). 0 = FREIGHT on the player's left, 1 = PASSENGERS, 2 = COMBO. UCX: the body and bed (a hull: the wells are filled to the bed surface, so a trace stops just under each key cap), the hood (a hull), the fascia (a box) and the shelf (a box).", nocol=False)
    # 1. the walnut body with the bed (one solid) minus the three wells (Ink lined)
    body = _profile_solid([(0.0, DS_FOOT), (0.0, DS_BED_F), (DS_BED_X, DS_BED_B), (-DS_D, DS_BED_B), (-DS_D, DS_FOOT)],
                          (0.0, -DS_D))
    bm_uv(body, 'WalnutVeneer')
    cut = []
    x0, x1, hw, dep = DS_WELL
    for y in DS_KEY_Y:
        c = bm_box(x1 - x0, 2 * hw, dep + 0.05)
        bm_xf(c, DS_BED @ T((x0 + x1) / 2, y, -dep / 2 + 0.025))
        cut.append(bm_uv(c, 'Ink'))
    a.add(bool_cut(body, cut), None, keep_uv=True, smooth_angle=40, sil='body')
    # 2. the cream hood with the three window recesses (Ink side walls, Hull Cream back walls behind the cards)
    hood = _profile_solid([(DS_BED_X, DS_BED_B), (DS_HOOD_TX, DS_TOP), (-DS_D, DS_TOP), (-DS_D, DS_BED_B)], (-DS_D,))
    bm_uv(hood, 'WalnutVeneer')                       # plain walnut sides, top and back; the riser's face is cream
    uvl = hood.loops.layers.uv.verify()
    hood.normal_update()
    nf = (DS_HOOD.to_3x3() @ Vector((1, 0, 0))).normalized()
    for f in hood.faces:
        if f.normal.dot(nf) > 0.98:
            for l in f.loops:
                l[uvl].uv = cell_uv('HullCream')
    cut = []
    for y in DS_KEY_Y:
        c = bm_box(0.035, DS_WIN_W, DS_WIN_H)              # 1.5 cm deep into the face, 2 cm out past it
        bm_uv(c, 'Ink')                                    # Ink side walls (a shadow line round the card) ...
        uvc = c.loops.layers.uv.verify()
        c.normal_update()
        for f in c.faces:                                  # ... and a Hull Cream back wall (Review 1 DN1): a card in
            if f.normal.x < -0.98:                         # mid-flip shows an empty cream window, not a black hole
                for l in f.loops:
                    l[uvc].uv = cell_uv('HullCream')
        bm_xf(c, DS_HOOD @ T(0.0025, y, DS_WIN_S))
        cut.append(c)
    a.add(bool_cut(hood, cut), None, keep_uv=True, smooth_angle=40, sil='hood')
    # chrome window frames (1 wide, 3 mm proud) and the lamp bosses (a chrome diamond plate, 6 mm proud)
    for y in DS_KEY_Y:
        F = DS_HOOD @ T(0, y, DS_WIN_S) @ FACE['+X']
        o = rect(-DS_WIN_W / 2 - 0.01, -DS_WIN_H / 2 - 0.01, DS_WIN_W / 2 + 0.01, DS_WIN_H / 2 + 0.01)
        i = rect(-DS_WIN_W / 2, -DS_WIN_H / 2, DS_WIN_W / 2, DS_WIN_H / 2)
        a.add(bm_band(o + [o[0]], i + [i[0]], 0.0, 0.003), 'ChromeTrim', mat=F, smooth_angle=30)
        B = DS_HOOD @ T(0, y, DS_LAMP_S) @ FACE['+X']
        a.add(bm_extrude([(0.036, 0), (0, 0.036), (-0.036, 0), (0, -0.036)], 0.0, 0.006, cham=0.002, back=False),
              'ChromeTrim', mat=B, smooth_angle=30)
    # the fine print along the hood's top edge (Ink on the cream)
    FP = DS_HOOD @ T(0.0005, 0, DS_HOOD_L - 0.012) @ FACE['+X']
    text(a, 'PICK A RUN. THE HOST HAS THE FINAL SAY.', 0.016, 'Ink', FP, 0, 0, 0.001, max_w=0.80, res=1)
    # 3. the orange fascia, GIBBY DISPATCH on both faces (each printed the right way round)
    fx0, fx1, fz0, fz1 = DS_FASCIA
    a.add(bm_box(fx0 - fx1, 2 * DS_HALF_W, fz1 - fz0, bev=0.006, segs=1), 'ShuttleOrange',
          mat=T((fx0 + fx1) / 2, 0, (fz0 + fz1) / 2), sil='fascia')
    zc = (fz0 + fz1) / 2
    text(a, 'GIBBY DISPATCH', 0.08, 'HullCream', T(fx0, 0, zc) @ FACE['+X'], 0, 0, 0.0015, max_w=1.18, res=1)
    text(a, 'GIBBY DISPATCH', 0.08, 'HullCream', T(fx1, 0, zc) @ FACE['-X'], 0, 0, 0.0015, max_w=1.18, res=1)
    # 4. the feet and the chrome trim strip round the sides and back
    for x in (-0.07, -DS_D + 0.07):
        for y in (-DS_HALF_W + 0.07, DS_HALF_W - 0.07):
            a.add(bm_cyl(0.026, DS_FOOT, 8, r2=0.016), 'ChromeTrim', mat=T(x, y, DS_FOOT / 2) @ R(180, 0, 0))
    # rrect runs counter-clockwise from the front right corner's arc round the back to the front left's: the open path
    # round the sides and back (the front, where the key notches are, has no strip)
    side = rrect(DS_D, 2 * DS_HALF_W, DS_RC, 3, -DS_D / 2, 0.0)
    out_, in_ = [], []
    for k, (x, y) in enumerate(side):
        px, py = side[max(k - 1, 0)]
        nx, ny = side[min(k + 1, len(side) - 1)]
        tx, ty = nx - px, ny - py
        L = math.hypot(tx, ty) or 1.0
        nxo, nyo = ty / L, -tx / L                 # the outward normal of a counter-clockwise ring
        out_.append((x + nxo * 0.004, y + nyo * 0.004))
        in_.append((x - nxo * 0.002, y - nyo * 0.002))
    a.add(bm_band(out_, in_, DS_BED_F - 0.022, DS_BED_F - 0.004), 'ChromeTrim', smooth_angle=60)
    # 5. the bell shelf on its bracket (the far end from the lever: the player's right, Blender +Y)
    sx0, sx1, sy0, sy1, sz = DS_SHELF
    a.add(bm_box(sx1 - sx0, sy1 - sy0, 0.025, bev=0.004, segs=1), 'WalnutVeneer',
          mat=T((sx0 + sx1) / 2, (sy0 + sy1) / 2, sz - 0.0125), sil='shelf')
    for x in (sx0 + 0.05, sx1 - 0.05):
        a.add(tube3d([Vector((x, DS_HALF_W - 0.002, sz - 0.20)), Vector((x, sy1 - 0.03, sz - 0.026))], 0.008, 6),
              'ChromeTrim', smooth_angle=50)
    # sockets
    for k, y in enumerate(DS_KEY_Y):
        a.socket(f'Key_{k}', mat=DS_BED @ T(DS_HINGE, y, 0.0))
        a.socket(f'Use_{k}', mat=DS_BED @ T(DS_HINGE + DS_KEY_L - DS_KEY_CAP / 2, y, DS_KEY_TOP))
        a.socket(f'Card_{k}', mat=DS_HOOD @ T(DS_CARD_X, y, DS_WIN_S))
        a.socket(f'Lamp_{k}', mat=DS_HOOD @ T(0.006, y, DS_LAMP_S))
    a.socket('Bell', mat=T((sx0 + sx1) / 2, (sy0 + sy1) / 2, sz))
    # collision
    hw = DS_HALF_W
    a.col_hull([Vector((x, y, z)) for x, z in ((0.0, 0.0), (0.0, DS_BED_F), (DS_BED_X, DS_BED_B), (-DS_D, DS_BED_B),
                                                (-DS_D, 0.0)) for y in (-hw, hw)])
    a.col_hull([Vector((x, y, z)) for x, z in ((DS_BED_X, DS_BED_B), (DS_HOOD_TX, DS_TOP), (-DS_D, DS_TOP),
                                                (-DS_D, DS_BED_B)) for y in (-hw, hw)])
    a.col((fx0 - fx1, 2 * hw, fz1 - fz0), loc=((fx0 + fx1) / 2, 0, (fz0 + fz1) / 2))
    a.col((sx1 - sx0, sy1 - sy0, 0.025), loc=((sx0 + sx1) / 2, (sy0 + sy1) / 2, sz - 0.0125))


# ---------------------------------------------------------------- the keys, labels and tape
def ds_key(k):
    a = _ds(f'SM_Dispatch_Key_{k}', f"Dispatch Console key, {DS_KEY_WORD[k]} (switch-on S3 brief section 2, call 4): a piano key 30 D x 32 W x 8 H, rounded r 1.5, its body {DS_KEY_BODY[k]}, the front 10 cm a Hi-Vis cap wrapping the top and the front face (the use cue, 1.5x). Pivot = the hinge at the key's back on the bed surface (console socket Key_n): +X toward the player down the slope, +Z the bed's normal; the top stands 3 cm over the bed, the bottom 5 cm into the well. Selected: pitch the key 12 deg front-down about the socket's Y (Review 2; the front drops 6.2 cm into the 13 cm well; the well is 10 deep); a client nudge: 0.5 cm. Add SM_Dispatch_KeyLabel_{k} at the same transform (it rides the key). Socket Tape (the cap top's centre: SM_Dispatch_LockTape while locked). No collision (Use_n is the trace target).")
    zc = DS_KEY_TOP - DS_KEY_T / 2
    body_l = DS_KEY_L - DS_KEY_CAP
    a.add(bm_box(body_l + 0.005, DS_KEY_W, DS_KEY_T, bev=0.015, segs=2), DS_KEY_BODY[k], mat=T((body_l + 0.005) / 2, 0, zc))
    a.add(bm_box(DS_KEY_CAP, DS_KEY_W + 0.002, DS_KEY_T + 0.002, bev=0.015, segs=2), 'HiVisYellow',
          mat=T(DS_KEY_L - DS_KEY_CAP / 2, 0, zc))
    a.socket('Tape', loc=(DS_KEY_L - DS_KEY_CAP / 2, 0, DS_KEY_TOP + 0.001))


def _icon_polys(kind, s):
    """Flat Ink icons for the key cap tops (drawing x = the player's right, y = away from the player), s = 5 cm."""
    h = s / 2
    w = s * 0.09

    def bar(p, q):
        return poly_beam(p, q, w)
    if kind == 'crate':
        c = h * 0.9
        return [bar((-c, -c), (c, -c)), bar((c, -c), (c, c)), bar((c, c), (-c, c)), bar((-c, c), (-c, -c)),
                bar((-c, -c), (c, c)), bar((-c, c), (c, -c))]
    if kind == 'seat':
        return [bar((-h * 0.5, h * 0.9), (-h * 0.5, -h * 0.1)), bar((-h * 0.5, -h * 0.1), (h * 0.7, -h * 0.1)),
                bar((h * 0.55, -h * 0.1), (h * 0.55, -h * 0.9)), bar((-h * 0.4, -h * 0.1), (-h * 0.4, -h * 0.9))]
    # both: a small crate on the left, a small seat on the right
    cs = [[(x * 0.55 - h * 0.45, y * 0.55) for x, y in p] for p in _icon_polys('crate', s)[:4]]
    ss = [[(x * 0.6 + h * 0.5, y * 0.6) for x, y in p] for p in _icon_polys('seat', s)]
    return cs + ss


def ds_label(k):
    a = _ds(f'SM_Dispatch_KeyLabel_{k}', f"Dispatch Console key label, {DS_KEY_WORD[k]} (switch-on S3 brief section 2): mesh decals 1 mm proud on the Hi-Vis cap of SM_Dispatch_Key_{k}: the word on the cap's front face (built-in sign font, cap 3.0, Ink, at most 26 wide) and a 5 cm Ink icon on its top ({ {'Freight': 'a crate', 'Passengers': 'a seat', 'Combo': 'a crate and a seat'}[k] }). Pivot = the key's (add it at the same transform, it rides the key). No collision.")
    zc = DS_KEY_TOP - DS_KEY_T / 2
    FF = T(DS_KEY_L + 0.001, 0, zc) @ FACE['+X']
    text(a, DS_KEY_WORD[k], 0.030, 'Ink', FF, 0, 0, 0.0, max_w=0.26, res=1)
    FT = T(DS_KEY_L - DS_KEY_CAP / 2 + 0.005, 0, DS_KEY_TOP + 0.002) @ R(0, 0, 90)
    kind = {'Freight': 'crate', 'Passengers': 'seat', 'Combo': 'both'}[k]
    a.add(bm_flat_tri(_icon_polys(kind, 0.05)), 'Ink', mat=FT)


def ds_tape():
    a = _ds('SM_Dispatch_LockTape', "Gibby tape on a locked Dispatch Console key (switch-on S3 brief section 2, call 6): a Shuttle Orange strip 6 wide laid across the key cap at 8 deg, its ends folded down the cap's sides (40 long in all), following the cap's rounded edges; two cream round G dots and, in the middle, a cream label with NOT YET! (built-in sign font, cap 2.2, Ink). The same on every key. Pivot = the key's socket Tape (the cap top's centre), the key's axes. No collision.")
    r_ = 0.015
    hw = DS_KEY_W / 2 + 0.001
    prof = [(-hw, -0.045)]
    for j in range(4):                                    # round the left edge, across, round the right edge
        g = math.radians(180 - 90 * j / 3)
        prof.append((-hw + r_ + r_ * math.cos(g), -r_ + r_ * math.sin(g)))
    for j in range(4):
        g = math.radians(90 - 90 * j / 3)
        prof.append((hw - r_ + r_ * math.cos(g), -r_ + r_ * math.sin(g)))
    prof.append((hw, -0.045))
    t8, half = math.tan(math.radians(8)), 0.03 / math.cos(math.radians(8))
    quads = []
    lift = 0.0008
    for (y0, z0), (y1, z1) in zip(prof, prof[1:]):
        dy, dz = y1 - y0, z1 - z0
        L = math.hypot(dy, dz) or 1.0
        oy, oz = -dz / L * lift, dy / L * lift            # outward: the profile runs up the left, over, down the right
        c0 = max(-0.16, min(0.16, y0)) * t8
        c1 = max(-0.16, min(0.16, y1)) * t8
        quads.append([Vector((c0 + half, y0 + oy, z0 + oz)), Vector((c1 + half, y1 + oy, z1 + oz)),
                      Vector((c1 - half, y1 + oy, z1 + oz)), Vector((c0 - half, y0 + oy, z0 + oz))])   # faces out
    a.add(bm_tris(quads), 'ShuttleOrange', smooth_angle=60)
    TOP = T(0, 0, lift + 0.0004) @ R(0, 0, 90 - 8)        # drawing x along the tape (the player's right), y away
    a.add(bm_flat_polys([rect(-0.075, -0.022, 0.075, 0.022)], 0.0), 'HullCream', mat=TOP)
    text(a, 'NOT YET!', 0.022, 'Ink', TOP, 0, 0, 0.0004, max_w=0.14, res=1)
    for u in (-0.115, 0.115):
        a.add(bm_disc(0.011, 8), 'HullCream', mat=TOP @ T(u, 0, 0))


# ---------------------------------------------------------------- the card, lamps and bell
def _quad_uv(w, h):
    """A w x h quad facing +X (y = the viewer's right, z = up), UV 0-1 (u right, v up)."""
    b = bmesh.new()
    uv = b.loops.layers.uv.verify()
    vs = [b.verts.new((0, y, z)) for y, z in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]
    f = b.faces.new(vs)
    for l in f.loops:
        l[uv].uv = (l.vert.co.y / w + 0.5, l.vert.co.z / h + 0.5)
    b.normal_update()
    if f.normal.x < 0:
        f.normal_flip()
    bmesh.ops.triangulate(b, faces=b.faces)
    return b


def ds_card():
    a = _ds('SM_Dispatch_CardFace', "Dispatch Console flip card, face (switch-on S3 brief section 3): a flat card 36 x 40, two triangles facing +X, UV 0-1 over the face (u = the viewer's right, v up; UE V 0 = the card's top). One material slot, M_DispatchCard (the card's render target x Brightness x EyeAdaptationInverse). Pivot = the card's centre (console socket Card_n, 2 mm behind the hood face, 5 mm behind the chrome frame's front): it flips about the socket's Y in 0.35 s, SM_Dispatch_CardBack showing mid-turn. No collision.")
    a.mats = [MAT_DCARD]
    a.add(_quad_uv(DS_WIN_W, DS_WIN_H), None, mat_index=0, keep_uv=True)
    b = _ds('SM_Dispatch_CardBack', "Dispatch Console flip card, back (switch-on S3 brief section 3): the same 36 x 40 card facing -X, 0.5 mm behind the face, Starlight with a solid Shuttle Orange disc r 6 and a cream G in its centre (Review 2: reads mid-flip). Pivot = SM_Dispatch_CardFace's (add both at Card_n; they turn together). No collision.")
    b.add(_quad_uv(DS_WIN_W, DS_WIN_H), 'Starlight', mat=T(-0.0005, 0, 0) @ R(0, 0, 180))
    # z = out of the back (-X). The G is drawn upside down on the card: the game turns the card a full 360 deg about
    # Y (pitch), so the back faces the viewer when the card is upside down (180 deg) and the G then reads upright
    BF = T(-0.0008, 0, 0) @ FACE['-X'] @ R(0, 0, 180)
    b.add(bm_disc(0.06, 16), 'ShuttleOrange', mat=BF @ T(0, 0, 0.0003))
    text(b, 'G', 0.066, 'HullCream', BF, 0, 0, 0.0006, res=2, bold=0.0025)   # cap 6.6, a heavy G in the disc's middle


def ds_lamps():
    for st, sw in (('Off', 'PanelSlate'), ('On', 'SignalBlue_Glow')):
        a = _ds(f'SM_Dispatch_Lamp_{st}', f"Dispatch Console diamond lamp, {'off' if st == 'Off' else 'lit'} (switch-on S3 brief section 2, call 5): a diamond lens 5 x 5, chamfered, 1 cm proud, {'Panel Slate' if st == 'Off' else 'Signal Blue glow on MI_Palette_Lamp (the chosen run: the objective colour)'}. Pivot = the lens's back centre, +X out (console socket Lamp_n). Swap Off / On with the key state. No collision.")
        d = 0.025
        a.add(bm_extrude([(d, 0), (0, d), (-d, 0), (0, -d)], 0.0, 0.010, cham=0.004, back=False), sw, mat=FACE['+X'],
              smooth_angle=25)


def ds_bell():
    a = _ds('SM_Dispatch_Bell', "Dispatch Console desk bell (switch-on S3 brief section 2, call 7): a chrome hotel-desk bell, the dome r 6 x 5 high on a walnut base r 7.5 x 1.5, and beside it on the player's side a Hull Cream tent card 12 x 5 with CREW SUGGESTIONS / RING ONCE (Ink, two lines). Not a use target (no Hi-Vis). Pivot = the base's underside centre, +X toward the player (console socket Bell). Socket Plunger (the dome's top: SM_Dispatch_BellPlunger). No collision.")
    a.add(bm_cyl(0.075, 0.015, 12), 'WalnutVeneer', mat=T(0, 0, 0.0075), smooth_angle=50)
    prof = [(0.060, 0.015)] + [(0.060 * math.cos(math.radians(g)), 0.015 + 0.050 * math.sin(math.radians(g)))
                               for g in (20, 40, 60, 75)] + [(0.0, 0.065)]
    a.add(lathe_wind(prof, 12), 'ChromeTrim', smooth_angle=60)
    # the tent card: two leaning faces meeting at the ridge, the text on the player's face
    for sgn in (1, -1):
        F = T(0.105 + sgn * 0.008, 0, 0.025) @ R(0, -sgn * 18, 0)
        a.add(bm_box(0.002, 0.12, 0.052), 'HullCream', mat=F)
    FT = T(0.105 + 0.008, 0, 0.025) @ R(0, -18, 0) @ T(0.0012, 0, 0) @ FACE['+X']
    text(a, 'CREW SUGGESTIONS', 0.009, 'Ink', FT, 0, 0.008, 0.0, max_w=0.11, res=1)
    text(a, 'RING ONCE', 0.009, 'Ink', FT, 0, -0.010, 0.0, max_w=0.11, res=1)
    a.socket('Plunger', loc=(0, 0, 0.065))
    p = _ds('SM_Dispatch_BellPlunger', "Dispatch Console bell plunger (switch-on S3 brief section 2): a chrome stem r 0.8 x 1.8 and a knob r 1.6. Pivot = the stem's foot (SM_Dispatch_Bell socket Plunger), +Z up; it dips 0.8 cm when the bell rings. No collision.")
    p.add(bm_cyl(0.008, 0.018, 6), 'ChromeTrim', mat=T(0, 0, 0.009))
    p.add(bm_sphere(0.016, 8, 4), 'ChromeTrim', mat=T(0, 0, 0.018 + 0.010) @ Matrix.Diagonal((1, 1, 0.65, 1)))


# ---------------------------------------------------------------- checks
def _ds_uer(m):
    p = m.translation
    return f'({p.x * 100:.1f}, {-p.y * 100:.1f}, {p.z * 100:.1f})'


def _ds_key_sweep(con, key):
    """Review 2: the key's clearance through its whole travel, 0 to DS_PRESS deg in 0.5 deg steps. Each angle: the
    lowest key point against the well floor (bed frame), the back edge against the well's back wall, the side walls,
    the distance of every key vertex to the cabinet's surface and of every cabinet vertex near the well to the key's
    surface (so a well rim can't poke into the key's side), and a ray-parity inside test both ways (a vertex inside the
    other mesh counts as a hit). All three keys share one geometry."""
    from mathutils.bvhtree import BVHTree
    cm_ = con.obj.data
    cm_.calc_loop_triangles()
    cab = BVHTree.FromPolygons([v.co.copy() for v in cm_.vertices], [t.vertices[:] for t in cm_.loop_triangles])
    km = ASSETS['SM_Dispatch_Key_Freight'].obj.data
    km.calc_loop_triangles()
    x0, x1, hw, dep = DS_WELL
    sk0 = dict(con.sockets)['Key_0']
    inv_bed = DS_BED.inverted()
    near = [v.co.copy() for v in cm_.vertices
            if abs((inv_bed @ v.co).y - DS_KEY_Y[0]) < hw + 0.02 and x0 - 0.03 < (inv_bed @ v.co).x < x1 + 0.02
            and (inv_bed @ v.co).z > -dep - 0.03]
    def inside(tree, p):                                          # odd hits along a ray out of the well's open front = inside
        d, n, o = Vector((0.95, 0.10, -0.30)).normalized(), 0, p.copy()
        for _ in range(64):
            hit = tree.ray_cast(o, d)
            if hit[0] is None:
                break
            n += 1
            o = hit[0] + d * 1e-5
        return n % 2 == 1

    worst = None
    pen = 0
    steps = int(round(DS_PRESS / 0.5))
    for i in range(steps + 1):
        a_ = DS_PRESS * i / steps
        M = sk0 @ R(0, a_, 0)
        pts = [M @ v.co for v in key]
        bed = [inv_bed @ p for p in pts]
        floor = min(p.z for p in bed) + dep                       # the well floor is at bed z -dep
        backw = min(p.x for p in bed) - x0                        # the well's back wall at bed x x0
        side = hw - max(abs(p.y - DS_KEY_Y[0]) for p in bed)      # the side walls
        sd = min(cab.find_nearest(p)[3] for p in pts)
        pen += sum(inside(cab, p) for p in pts)
        kb = BVHTree.FromPolygons([M @ v.co for v in km.vertices], [t.vertices[:] for t in km.loop_triangles])
        rim = min([kb.find_nearest(q)[3] for q in near] or [1.0])
        pen += sum(inside(kb, q) for q in near)
        row = (a_, floor, backw, side, sd, rim)
        if i % 4 == 0 or i == steps:
            print(f'DS SWEEP {a_:4.1f} deg: floor {floor * 100:5.2f} cm, back wall {backw * 100:5.2f}, sides {side * 100:4.2f}, '
                  f'key to cabinet {sd * 100:5.2f}, cabinet near the well to key {rim * 100:5.2f}')
        if worst is None or min(row[1:]) < min(worst[1:]):
            worst = row
    a_, floor, backw, side, sd, rim = worst
    ok = min(worst[1:]) > 0.0 and pen == 0
    print(f'DS CHECK key sweep 0-{DS_PRESS:.0f} deg ({steps + 1} steps): tightest at {a_:.1f} deg, floor {floor * 100:.2f} cm, '
          f'back wall {backw * 100:.2f}, sides {side * 100:.2f}, key to cabinet {sd * 100:.2f}, cabinet to key {rim * 100:.2f} '
          f'(vertices inside the other mesh: {pen}; {"clear" if ok else "HITS"})')



def dispatch_post_build():
    total = 0
    for nm, b in DS_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'DS TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  bounds X {min(xs) * 100:.1f}..'
              f'{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)'
              f'  UCX {len(a.cols) + len(a.hulls)}')
    con = ASSETS['SM_Dispatch_Console']
    for nm, m in con.sockets:
        print(f'DS SOCKET {nm}: UE {_ds_uer(m)}')
    for k in DS_KEYS:
        print(f'DS SOCKET SM_Dispatch_Key_{k} Tape: UE {_ds_uer(dict(ASSETS["SM_Dispatch_Key_" + k].sockets)["Tape"])}')
    print(f'DS SOCKET SM_Dispatch_Bell Plunger: UE {_ds_uer(dict(ASSETS["SM_Dispatch_Bell"].sockets)["Plunger"])}')
    # the full set as placed: the cabinet, three keys and labels, three faces and backs, three lamps, three tapes, the bell
    n = (con.tris + sum(ASSETS[f'SM_Dispatch_Key_{k}'].tris + ASSETS[f'SM_Dispatch_KeyLabel_{k}'].tris for k in DS_KEYS)
         + 3 * (ASSETS['SM_Dispatch_CardFace'].tris + ASSETS['SM_Dispatch_CardBack'].tris + ASSETS['SM_Dispatch_Lamp_On'].tris
                + ASSETS['SM_Dispatch_LockTape'].tris) + ASSETS['SM_Dispatch_Bell'].tris + ASSETS['SM_Dispatch_BellPlunger'].tris)
    print(f'DS TRIS the placed set (all three keys taped): {n} (brief about 4,300)')
    # the pressed key against the well floor, the key against the hood, the card's flip against the window
    key = ASSETS['SM_Dispatch_Key_Freight'].obj.data.vertices
    _ds_key_sweep(con, key)
    back = min(v.co.x for v in key) + DS_HINGE
    print(f'DS CHECK key back at bed x {back * 100:.1f} cm; the well ends at {DS_WELL[0] * 100:.1f}, the hood at '
          f'{-DS_BED_L * 100:.1f}')
    front = max(v.co.x for v in key) + DS_HINGE
    print(f'DS CHECK key front at bed x {front * 100:.1f} cm (past the cabinet front by {front * 100:.1f})')
    print(f'DS CHECK the hood face is {DS_HOOD_L * 100:.1f} long: window {DS_WIN_S * 100 - 20:.1f}-{DS_WIN_S * 100 + 20:.1f}, '
          f'lamp boss {DS_LAMP_S * 100 - 3.6:.1f}-{DS_LAMP_S * 100 + 3.6:.1f}, fine print at {(DS_HOOD_L - 0.012) * 100:.1f}')
    top = (DS_HOOD @ Vector((0, 0, DS_WIN_S + DS_WIN_H / 2))).z
    print(f'DS CHECK card top at z {top * 100:.1f} cm (brief 148: the lamp boss and the fine print sit above it, under the fascia)')
    for t in TEXT_FIT:
        if any(w in t for w in ('GIBBY DISPATCH', 'PICK A RUN', 'FREIGHT', 'PASSENGERS', 'COMBO', 'NOT YET', 'CREW SUGG',
                                'RING ONCE')):
            print('DS TEXT', t)


# ---------------------------------------------------------------- previews (render-hidden) and the review sheet
def _ds_card_mat(png):
    path = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'UI', 'Dispatch', 'Samples', png))
    m = bpy.data.materials.new('pv_' + png)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    em = nt.nodes.new('ShaderNodeEmission')
    tx = nt.nodes.new('ShaderNodeTexImage')
    if os.path.isfile(path):
        tx.image = bpy.data.images.load(path)
    else:
        print(f'DS NOTE card sample missing: {path} (run Art/UI/Dispatch/build_dispatch_cards.py)')
    em.inputs['Strength'].default_value = 1.0
    nt.links.new(tx.outputs['Color'], em.inputs['Color'])
    nt.links.new(em.outputs[0], o.inputs['Surface'])
    return m


def _ds_console_at(P, states, cards, flip=None):
    """states: per key 'selected' / 'up' / 'locked'; cards: per key the sample PNG; flip: (key, deg) mid-turn."""
    inst('SM_Dispatch_Console', P)
    for k, nm in enumerate(DS_KEYS):
        st = states[k]
        KM = P @ sk('SM_Dispatch_Console', f'Key_{k}') @ (R(0, DS_PRESS, 0) if st == 'selected' else Matrix.Identity(4))
        inst(f'SM_Dispatch_Key_{nm}', KM)
        inst(f'SM_Dispatch_KeyLabel_{nm}', KM)
        if st == 'locked':
            inst('SM_Dispatch_LockTape', KM @ sk(f'SM_Dispatch_Key_{nm}', 'Tape'))
        CM = P @ sk('SM_Dispatch_Console', f'Card_{k}')
        if flip and flip[0] == k:
            CM = CM @ R(0, flip[1], 0)
        o = inst('SM_Dispatch_CardFace', CM)
        o.material_slots[0].link = 'OBJECT'
        o.material_slots[0].material = _ds_card_mat(cards[k])
        inst('SM_Dispatch_CardBack', CM)
        LM = P @ sk('SM_Dispatch_Console', f'Lamp_{k}')
        if st == 'selected':
            inst_lamp('SM_Dispatch_Lamp_On', LM)
        else:
            inst('SM_Dispatch_Lamp_Off', LM)
    BM = P @ sk('SM_Dispatch_Console', 'Bell')
    inst('SM_Dispatch_Bell', BM)
    inst('SM_Dispatch_BellPlunger', BM @ sk('SM_Dispatch_Bell', 'Plunger'))


def dispatch_previews():
    global DS_C
    DS_C = bpy.data.collections.new('PreviewDispatch')
    scene.collection.children.link(DS_C)
    DS_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, DS_Y0, 0)
    # the Gate 3 deck corner as placed (brief section 1, UE -> Blender (x, -y) / 100, the deck top at z 0 here):
    # the console at (-440, 880) yaw -90 and the lever at (-210, 870) yaw -90. The lectern really stands at (520, 80);
    # here it is set 1.2 m past the bell shelf for scale only.
    O = B @ T(4.40, 8.80, 0)                              # so the console lands at the studio origin + (0, 0)
    YAW = R(0, 0, 90)                                     # UE yaw -90 = Blender +90: the fronts face Blender +Y (the ship)
    CON = O @ T(-4.40, -8.80, 0) @ YAW
    LEV = O @ T(-2.10, -8.70, 0) @ YAW
    LEC = CON @ T(0.0, 2.0, 0)                           # for scale: 2 m along the console's +Y (past the bell shelf)
    pv_mesh('pv_ds_deck', [(bm_box(9.0, 7.0, 0.05), 'StationPanel', B @ T(0.5, 1.0, -0.025))])
    _ds_console_at(CON, ('selected', 'up', 'locked'),
                   ('Card_Freight_Selected.png', 'Card_Passengers_Unselected.png', 'Card_Combo_Locked.png'))
    inst('SM_GateLever_Post', LEV)
    inst('SM_GateLever_Handle', LEV @ sk('SM_GateLever_Post', 'Pivot') @ R(0, -35, 0))
    inst('SM_WishBook_Lectern', LEC)
    inst('SM_WishBook_Book', LEC @ sk('SM_WishBook_Lectern', 'Book'))
    DS['con'], DS['lev'], DS['lec'] = CON, LEV, LEC
    # a crew stand-in waiting 3 m out on the bell side, for scale (out of the host and crew shots' way)
    standin('pv_ds_crew', CON @ T(2.6, 1.6, 0) @ R(0, 0, 200), 'SunsetHaze', 'SM_Pax_Hat_Fedora')
    # 2. the second console: COMBO selected (a field band), PASSENGERS up (light field), FREIGHT up; FREIGHT's card mid-flip
    C2 = B @ T(6.0, 0, 0) @ YAW
    pv_mesh('pv_ds_deck2', [(bm_box(4.0, 4.0, 0.05), 'StationPanel', B @ T(6.0, 1.0, -0.025))])
    _ds_console_at(C2, ('up', 'up', 'selected'),
                   ('Card_Freight_Selected.png', 'Card_Passengers_Unselected.png', 'Card_Combo_Selected.png'), flip=(0, 70))
    DS['con2'] = C2
    # 3. the longest-line cards: a third console; the locked PASSENGERS card past 90 deg, its back (the orange G) out
    C3 = B @ T(10.0, 0, 0) @ YAW
    pv_mesh('pv_ds_deck3', [(bm_box(4.0, 4.0, 0.05), 'StationPanel', B @ T(10.0, 1.0, -0.025))])
    _ds_console_at(C3, ('selected', 'up', 'locked'),
                   ('Card_Longest_Realistic.png', 'Card_Longest_Worst.png', 'Card_Passengers_Locked.png'), flip=(2, 120))
    DS['con3'] = C3
    for o_ in [o_ for o_ in PREVIEW.objects if o_.name not in start]:
        PREVIEW.objects.unlink(o_)
        DS_C.objects.link(o_)


def dispatch_renders():
    if os.environ.get('DS_NORENDER'):
        return
    DS_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(55), 0, math.radians(150)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end, cam_d.clip_start = 500.0, 0.02
    tiles = []

    def at(M, p):
        return (M @ Vector(p).to_4d()).to_3d()

    def ts(M, loc, target, lens_=35):
        tiles.append(f'_ds{len(tiles):02d}.png')
        shot(tiles[-1], tuple(at(M, loc)), tuple(at(M, target)), lens_)
    C, C2, C3 = DS['con'], DS['con2'], DS['con3']
    # the two shots the brief names, full size first (1920 x 1080, a game screen)
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    shot('64_Dispatch_Host1m.png', tuple(at(C, (1.0, 0.0, 1.62))), tuple(at(C, (-0.35, 0.0, 1.22))), 22)
    shot('64_Dispatch_Crew3m.png', tuple(at(C, (3.0, -0.9, 1.62))), tuple(at(C, (-0.3, -0.9, 1.0))), 24)
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    ts(C, (1.0, 0.0, 1.62), (-0.35, 0.0, 1.12), 30)                   # the host at 1 m (640 x 480: the small-screen read)
    ts(C, (3.0, -0.9, 1.62), (-0.3, -0.9, 1.0), 24)                   # the crew at 3 m, the lever in frame
    ts(C, (5.5, -1.2, 2.2), (-0.3, -0.6, 0.9), 24)                    # the corner: lever, console, lectern (scale)
    ts(C, (-1.6, -3.6, 1.1), (-0.3, 0.0, 0.9), 35)                    # from the lever's side and behind: the profile
    ts(C, (0.55, -0.35, 1.25), (-0.33, -0.38, 1.20), 35)              # FREIGHT's card at 0.9 m: the text
    ts(C, (0.45, 0.15, 1.40), (0.0, 0.0, 0.92), 30)                   # the key bed from above: down key, labels, tape
    ts(C, (0.45, 0.95, 1.25), (-0.20, 0.75, 0.95), 35)                # the bell and its tent card
    ts(C, (-3.0, 0.6, 1.9), (-0.5, 0.0, 1.4), 30)                     # the back: GIBBY DISPATCH on the back face
    ts(C2, (1.0, 0.0, 1.62), (-0.35, 0.0, 1.12), 30)                  # COMBO selected, a field band, FREIGHT mid-flip
    ts(C2, (0.45, 0.30, 1.35), (0.0, 0.38, 0.92), 30)                 # COMBO's key down
    ts(C3, (1.0, 0.0, 1.62), (-0.35, 0.0, 1.12), 30)                  # the longest lines on the cards
    ts(C3, (0.55, 0.05, 1.25), (-0.33, -0.02, 1.20), 30)              # the worst case close
    contact_sheet(tiles, 4, '64_DispatchConsole.png', '64_DispatchConsole_Gray.png')
    # Review 2: the card back mid-flip (120 deg) and the selected key at 12 deg in its 13 cm well
    tiles = []
    ts(C3, (1.0, 0.0, 1.62), (-0.35, 0.15, 1.15), 30)                 # the host at 1 m: the third card past 90 deg
    ts(C3, (0.60, 0.70, 1.45), (-0.37, 0.38, 1.18), 35)               # the card back close: the orange disc, cream G
    ts(C, (0.75, -0.38, 0.86), (0.0, -0.38, 0.86), 30)                # FREIGHT down 12 deg: into the well's open front
    ts(C, (0.70, -0.85, 1.15), (0.0, -0.38, 0.90), 30)                # FREIGHT down, from the front corner
    contact_sheet(tiles, 2, '65_Dispatch_Review2.png', '65_Dispatch_Review2_Gray.png')
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    DS_C.hide_render = True
