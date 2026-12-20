# ================================================================ MIXED RUNS 14c: the passenger with freight
# Brief: Docs/Art/Brief_Stage14c_Freight.md (section 1). exec'd by build_first_playable.py after build_stage9.py, so
# every kit helper (Asset, bm_text, bm_extrude, rrect, M, T, R, inst, pv_mesh, shot, contact_sheet...) is in scope.
#   SM_Decal_FreightLabel  Mr. Vandersnoot's freight label on both +-Y faces of C-03 (SM_Crate_Fragile), one mesh,
#                          pivot = the crate's pivot (bottom centre), so it attaches at the identity. No collision.
# Rebuild: blender -b --factory-startup --python build_first_playable.py -- <out> --only Stage14c
#   (STAGE14C_NORENDER=1 skips 48_Stage14c.png). The want icon T_Want_CheckCrate is build_mood_icons.py's.

SX14 = -760.0                                   # the 14c studio (Blender X, m), clear of stage 9's at -700
S14 = {}
S14C = None
S14_BUDGET = {'SM_Decal_FreightLabel': 1200}

FL_D = 0.35                                     # C-03's half depth: the label's back sits on the face
FL_Z = 0.595                                    # label centre height (the free strip above the band, Z 0.532-0.66)
FL_T = 0.002                                    # card thickness: its front 2 mm off the body (Y +-0.352)
FL_ROLL = 2.0                                   # stuck on by hand
FL_W, FL_H = 0.42, 0.11


def _s14_text(a, s, cap, F, u, v, z, room, align='left', shear=0.0, bold=0.0, res=2):
    """Ink text on frame F with its baseline at v, left-aligned at u (or right-aligned), condensed sideways to fit
    room if it has to. shear slants it (hand lettering). Logs S14 LABEL."""
    b = bm_text(s, cap, None, res, bold)
    for q in b.verts:                           # bm_text puts the baseline at -cap/2: move it to 0
        q.co.y += cap / 2
        q.co.x += shear * q.co.y
    xs = [q.co.x for q in b.verts]
    w = max(xs) - min(xs)
    k = min(1.0, room / w)
    x0 = min(xs) if align == 'left' else max(xs)
    tr = sum(len(f.verts) - 2 for f in b.faces)
    a.add(b, 'Ink', mat=F @ T(u, v, z) @ Matrix.Diagonal((k, 1, 1, 1)) @ T(-x0, 0, 0))
    S14.setdefault('labels', []).append((s, cap, k, w * k, tr))
    return w * k


def _s14_freight_label():
    a = Asset('SM_Decal_FreightLabel', 'Mixed runs 14c (Brief_Stage14c_Freight.md section 1): Mr. Vandersnoot\'s freight '
              'label on both +-Y faces of C-03 (SM_Crate_Fragile) in the strip above the Sunset Haze band. A Starlight card '
              '42 x 11 x 0.2 (corner r 0.8, rolled 2 deg) with an Ink rule, a Shuttle Orange top stripe, the Ink THIS SIDE UP '
              'arrow, PROPERTY OF / MR. VANDERSNOOT (big, bold) / THIS SIDE UP. with PLEASE. (underlined twice) on its row. Pivot = the crate\'s pivot '
              '(bottom centre), so it attaches at the identity; labels centred at Z 59.5 on Y +-35.2. No collision, '
              'no navigation.', nocol=True)
    a.section = 'Stage14c'
    for side in (-1, 1):
        rot = (90, 0, 0) if side == -1 else (90, 0, 180)       # crate()'s icon frames: +X across, +Y up, +Z out
        F = M((0, side * FL_D, FL_Z), rot) @ R(0, 0, FL_ROLL)
        z1 = FL_T + 0.0003                                     # printed layer
        z2 = FL_T + 0.0006                                     # the arrow over the stripe, the text
        a.add(bm_extrude(rrect(FL_W, FL_H, 0.008, 2), 0.0, FL_T, back=False), 'Starlight', mat=F)
        a.add(_ring_flat(rrect(FL_W - 0.008, FL_H - 0.008, 0.004, 2),               # the rule: 0.5 wide, 0.4 in
                         rrect(FL_W - 0.018, FL_H - 0.018, 0.001, 2)), 'Ink', mat=F @ T(0, 0, z1))
        top = FL_H / 2 - 0.009                                  # the rule's inner edge (v +4.6)
        a.add(bm_flat_polys([rect(-(FL_W / 2 - 0.009), top - 0.006, FL_W / 2 - 0.009, top)]), 'ShuttleOrange',
              mat=F @ T(0, 0, z1))
        au = -0.165                                             # the 60s "this way up" arrow, v -4.4..+4.4
        a.add(bm_flat_polys([[(au - 0.03, 0.009), (au + 0.03, 0.009), (au, 0.044)],
                             rect(au - 0.012, -0.036, au + 0.012, 0.0095),
                             rect(au - 0.03, -0.044, au + 0.03, -0.0355)]), 'Ink', mat=F @ T(0, 0, z2))
        room = FL_W / 2 - 0.012 + 0.115
        # Editor round fix (19 Dec 2026): the one-line owner at cap 1.0 blurred at 0.8 m in game. Now two lines: a small
        # PROPERTY OF, then the name big and bold; THIS SIDE UP. drops a little and shares its row with PLEASE.
        _s14_text(a, 'PROPERTY OF', 0.009, F, -0.115, 0.029, z2, room, bold=0.0002)               # v 2.9..3.8
        _s14_text(a, 'MR. VANDERSNOOT', 0.018, F, -0.115, 0.004, z2, room, bold=0.0005)           # v 0.4..2.2, the name
        _s14_text(a, 'THIS SIDE UP.', 0.020, F, -0.115, -0.030, z2, room, bold=0.0004)            # v -3.0..-1.0
        # PLEASE.: hand-lettered, right edge at u +19, baseline v -3.2 (the THIS SIDE UP. row), tilted 5 deg up to the
        # right about the word's middle, slanted; two Ink underlines 0.3 thick, the second shorter (all inside the rule)
        G = F @ T(0.19, -0.032, 0)
        PIV = G @ T(-0.04, 0, 0) @ R(0, 0, 5) @ T(0.04, 0, 0)
        wd = _s14_text(a, 'PLEASE.', 0.016, PIV, 0.0, 0.0, z2, 0.12, align='right', shear=0.18)
        a.add(bm_flat_polys([rect(-wd, -0.0042, 0.001, -0.0012), rect(-0.8 * wd, -0.0078, -0.08 * wd, -0.0048)]),
              'Ink', mat=PIV @ T(0, 0, z2))
    S14['label'] = a
    return a


def stage14c_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'Stage14c'
    _s14_freight_label()
    SECTION = keep


def stage14c_post_build():
    for nm, b in S14_BUDGET.items():
        a = ASSETS[nm]
        print(f'S14 TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  UCX {len(a.ucx)}')
    for s, cap, k, w, tr in S14.get('labels', []):
        print(f'S14 LABEL {s!r}: cap {cap * 100:.1f} cm, sideways {k:.2f}, width {w * 100:.1f} cm, {tr} tris')
    a = ASSETS['SM_Decal_FreightLabel']
    vs = [v.co for v in a.obj.data.vertices]
    if vs:
        for side in (-1, 1):
            pv = [v for v in vs if v.y * side > 0]
            print(f'S14 BOUNDS side {side:+d} (Blender Y): X {min(v.x for v in pv) * 100:.1f}..{max(v.x for v in pv) * 100:.1f}, '
                  f'Y {min(abs(v.y) for v in pv) * 100:.2f}..{max(abs(v.y) for v in pv) * 100:.2f}, '
                  f'Z {min(v.z for v in pv) * 100:.1f}..{max(v.z for v in pv) * 100:.1f} '
                  f'(band top 53.2, face bevel from 66, body face 35)')


# ================================================================ previews (render-hidden) and the review sheet
def stage14c_previews():
    global S14C
    S14C = bpy.data.collections.new('PreviewStage14c')
    scene.collection.children.link(S14C)
    S14C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X0 = SX14
    pv_floor('pv_s14_floor', 8, 12, (X0, 2.0))
    inst('SM_Crate_Fragile', T(X0, 0, 0))                          # C-03 with its labels
    inst('SM_Decal_FreightLabel', T(X0, 0, 0))
    S14['black'] = []                                               # silhouette: C-03 with and without the label
    for k, lab in ((0, False), (1, True)):
        S14['black'].append(inst('SM_Crate_Fragile', T(X0 + 0.6 * (2 * k - 1), 6.0, 0)))
        if lab:
            S14['black'].append(inst('SM_Decal_FreightLabel', T(X0 + 0.6 * (2 * k - 1), 6.0, 0)))
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        S14C.objects.link(o)


S14_LAMP = float(os.environ.get('S14_LAMP', 40))       # the kit's sun and sky do most of it; more clips the cream


def stage14c_renders():
    if os.environ.get('STAGE14C_NORENDER'):
        return
    S14C.hide_render = False
    X0 = SX14
    lights = []

    def lamp(loc, e):
        pl = bpy.data.lights.new(f'S14Lamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]
        pl.shadow_soft_size = 0.4
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc
        lights.append(po)
    # hold-like light from the reader's side, far enough out not to clip the cream (stage 9 Review 1 lesson)
    for x_, y_ in ((-0.8, -3.2), (0.9, -3.0), (0.0, 3.2)):
        lamp((X0 + x_, y_, 2.2), S14_LAMP)
    blk = bpy.data.materials.new('S14_SolidBlack')
    blk.use_nodes = True
    bsdf = next(n for n in blk.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1.0)
    bsdf.inputs['Roughness'].default_value = 1.0
    for o in S14.get('black', []):
        for sl in o.material_slots:
            sl.link = 'OBJECT'
            sl.material = blk
    keep_samples = getattr(getattr(scene, 'eevee', None), 'taa_render_samples', None)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_s14{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    c = (X0, -FL_D, FL_Z)                                           # the reader's face (Blender -Y), label centre
    ts((X0, -FL_D - 0.8, 1.20), (X0, -FL_D, 0.50), 35)              # 1 at arm's length: 0.8 m, eye 120 (carrying)
    ts((X0, -FL_D - 2.0, 1.60), (X0, -FL_D, 0.45), 35)              # 2 from 2 m, eye 160 (the hold aisle)
    ts((X0 + 1.4, -FL_D - 1.5, 1.45), (X0, 0, 0.42), 35)            # 3 three-quarter
    ts((X0, FL_D + 0.8, 1.20), (X0, FL_D, 0.50), 35)                # 4 the other face's copy at 0.8 m (not mirrored)
    ts((X0, -FL_D - 0.62, FL_Z), c, 40)                              # 5 close: the label head-on
    ts((X0, -FL_D - 0.8, 1.20), c, 35)                               # 7 the in-game check: 0.8 m, eye 120, at 960 x 540
    ts((X0, 6.0 - 3.0, 0.45), (X0, 6.0, 0.40), 35)                   # 6 black: C-03 without / with the label
    contact_sheet(tiles, 3, '48_Stage14c.png', '48_Stage14c_Gray.png')
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    if keep_samples is not None:
        scene.eevee.taa_render_samples = keep_samples
    S14C.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
