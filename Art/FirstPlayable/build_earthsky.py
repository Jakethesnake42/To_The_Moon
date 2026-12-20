# ================================================================ EARTH LAUNCH E5: the clouds, the sky and the Origin Earth
# Brief: Docs/Art/EarthLaunch_DomeTerminal_Brief.md (Part A rows SM_CloudPuff, cloud sea; Part B "the climb"); spec:
# Docs/EarthLaunch_Plan.md ("Climb", "The transition", stage E5); Docs/MotionIllusion_Plan.md 4.4 (the Origin layer).
# exec'd by build_first_playable.py after build_earthfield.py (its gear_mats, FX0, GD_H are in scope).
# Rebuild: blender -b --factory-startup --python build_first_playable.py -- <out> --only EarthSky
#   (EARTHSKY_NORENDER=1 skips 52_EarthSky.png and 52_EarthSky_Keyframes.png).
# The sky material itself is built in the editor: build_sky_materials.py (editor-operator); its keyframes are
# EarthSky_Keys.csv, the same table SKY_KEYS below (the preview renders use it too).
import random

ES = {}
ES_C = None
EX0 = 40000.0                                   # the E5 studio (Blender X, m), far from every other preview
EARTH_R = 10.0                                  # SM_Origin_Earth radius (m); AShipExteriorRoot scales it
ES_BUDGET = {'SM_CloudPuff_01': 300, 'SM_CloudPuff_02': 300, 'SM_CloudPuff_03': 300, 'SM_CloudPuff_04': 300,
             'SM_Cloud_PunchShell': 400, 'SM_Origin_Earth': 1300, 'SM_Origin_CloudSea': 2600}

# The sky keyframes (seconds from rotate, AUTO; the plan's beat table). Colours are sRGB hex, as on screen; the material
# blends them in linear. Field = MI_Sky_Field on the field dome (Ground layer); Space = MI_Sky_Space on the starfield
# sphere (Far layer). BandHeight = the sine of the elevation where the band colour peaks (smaller = a thinner band).
SKY_KEYS = [
    # name,      t,     sphere,  zenith,   band,     horizon,  band_h, stars
    ('Ground',   0.0,   'Field', '8ECAE6', 'B0D8EA', 'C4E3EF', 0.30, 0.0),   # Earth Sky over a pale horizon
    ('Climb',    10.0,  'Field', '6FAFD6', 'A4D2E8', 'C4E3EF', 0.25, 0.0),   # the zenith deepens a little
    ('Swap',     12.75, 'Space', '8ECAE6', 'B0D8EA', 'C4E3EF', 0.25, 0.0),   # peak white: the space sphere starts here
    ('Booster',  14.0,  'Space', '8ECAE6', 'FFB4A2', '8ECAE6', 0.18, 0.0),   # Earth Sky, Sunset Haze band, Earth Sky
    ('Dusk',     19.0,  'Space', '2E3A72', '8E6FB0', 'FFB4A2', 0.14, 0.0),   # zenith first toward Deep Space
    ('StarsOn',  20.0,  'Space', '27306A', '8467AC', 'FFB4A2', 0.13, 0.0),   # stars start to fade in
    ('Space',    24.0,  'Space', '14172E', '4B2E83', 'FFB4A2', 0.08, 1.0),   # Deep Space, Nebula Violet, thin Sunset Haze
    ('Cruise',   34.0,  'Space', '14172E', '14172E', '14172E', 0.08, 1.0),   # Deep Space throughout, as today
]


def _lin(hx):
    return [srgb_to_lin(c) for c in hex_srgb(hx)] + [1.0]


def _es(name, note):
    a = Asset(name, note, nocol=True)
    a.section = 'EarthSky'
    return a


def _bisect_fill(bm, z=0.0, cap=True):
    """Cuts a bmesh at Z = z, keeps the top, and closes the cut with one flat face (the cloud's flat base)."""
    geom = list(bm.verts) + list(bm.edges) + list(bm.faces)
    res = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, 0, z), plane_no=(0, 0, 1), clear_inner=True)
    if cap:
        cut = [e for e in res['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]
        if cut:
            bmesh.ops.holes_fill(bm, edges=cut, sides=0)
    bm.normal_update()
    for f in bm.faces:                                   # the base faces down
        if abs(f.calc_center_median().z - z) < 1e-4 and f.normal.z > 0.99:
            f.normal_flip()
    bm.normal_update()
    return bm


def _lumpy_ico(r, subdiv, rnd, jit=0.14, sq=1.0):
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=subdiv, radius=r)
    for v in b.verts:
        v.co *= 1.0 + jit * (rnd.random() - 0.35)
        v.co.z *= sq
    return b


# ---------------------------------------------------------------- 1. cumulus puffs
PUFFS = {1: [(0, 0, 22), (20, 4, 15), (-18, -3, 13)],
         2: [(0, 0, 18), (16, -6, 14), (-14, 6, 12), (4, 12, 10)],
         3: [(0, 0, 26), (24, 0, 12)],
         4: [(0, 0, 14), (13, 3, 11), (-12, 2, 11), (24, -2, 8)]}


def _puffs():
    for k, blobs in PUFFS.items():
        rnd = random.Random(50 + k)
        a = _es(f'SM_CloudPuff_{k:02d}', f'Earth launch E5: cumulus puff {k}, {len(blobs)} lumpy icosahedra squashed to 0.6 tall, '
                'cut flat at the base, flat-shaded: Starlight tops (lit, MI_Palette, never emissive), a Station Panel base. '
                'Built about 40-60 m across (real scale for the cloud deck at 1,200-1,600 m): scale 0.5-4 when placing. '
                'Pivot = the middle of the flat base. Used high in the field sky and as the cloud deck in the climb. '
                'No collision.')
        for cx, cy, r in blobs:
            b = _lumpy_ico(r, 2 if r > 11 else 1, rnd, 0.16, 0.6)   # (create_icosphere: 1 = the 20-face icosahedron, 2 = 80)
            for v in b.verts:
                v.co += Vector((cx, cy, 0.22 * r))
            _bisect_fill(b, 0.0)
            base = b.copy()
            bmesh.ops.delete(base, geom=[f for f in base.faces if f.normal.z > -0.99], context='FACES')
            bmesh.ops.delete(b, geom=[f for f in b.faces if f.normal.z <= -0.99], context='FACES')
            a.add(b, 'Starlight', mat=Matrix.Identity(4), smooth_angle=FLAT)
            a.add(base, 'StationPanel', mat=Matrix.Identity(4), smooth_angle=FLAT)


# ---------------------------------------------------------------- 2. the punch shell (the cloud card round the ship)
SHELL_C, SHELL_ABC = (12.7, 0.0, 2.0), (17.0, 11.0, 10.0)


def _shell():
    rnd = random.Random(61)
    a = _es('SM_Cloud_PunchShell', 'Earth launch E5: the cloud card round the ship for the white-out: a lumpy, flat-shaded '
            'Starlight ellipsoid 34 x 22 x 20 m, normals facing in, built in the hull\'s HF frame (pivot = the HF origin: '
            'attach it to the ship exterior at 0,0,0). Shown only from R+12 to R+13.5. Its actor renders Custom Depth '
            'with Stencil 1, so M_PP_WhiteOut whitens it and never the cabin. MI_Palette. No collision.')
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=3, radius=1.0)
    for v in b.verts:
        d = v.co.normalized()
        lump = 1.0 + 0.10 * rnd.random() + 0.06 * math.sin(3.0 * d.x + 1.3) * math.cos(4.0 * d.y)
        v.co = Vector((d.x * SHELL_ABC[0], d.y * SHELL_ABC[1], d.z * SHELL_ABC[2])) * max(1.0, lump)
    for f in b.faces:
        f.normal_flip()
    b.normal_update()
    a.add(b, 'Starlight', mat=T(*SHELL_C), smooth_angle=FLAT)


# ---------------------------------------------------------------- 3. the Origin Earth and its cloud sea
CONTINENTS = [((0.25, 0.10, 1.0), 0.55), ((0.9, -0.3, 0.35), 0.45), ((-0.7, 0.55, 0.2), 0.50), ((-0.2, -0.9, -0.3), 0.40),
              ((0.4, 0.7, -0.6), 0.35), ((-0.6, -0.2, -0.75), 0.30)]


def _land(d, rnd_tbl):
    s = 0.0
    for (c, w) in CONTINENTS:
        cv = Vector(c).normalized()
        s += math.exp(-((1.0 - d.dot(cv)) / (w * w * 0.5)))
    return s + rnd_tbl


def _earth():
    rnd = random.Random(71)
    a = _es('SM_Origin_Earth', f'Earth launch E5 / MotionIllusion 4.4: the Origin Earth, a faceted sphere r {EARTH_R:.0f} m '
            '(subdivided icosahedron, flat-shaded): Cabin Teal ocean with Earth Sky shallows along the coasts, land facets '
            'in Canopy, Grass and Fir, Starlight polar caps. The launch site (Gibby Field\'s continent) faces +Z, so with '
            'no rotation the ship sits over land in the cloud sea. MI_Palette_Planet (M_Toon_Master, RimLight on, Earth '
            'Sky rim). Pivot = the centre; AShipExteriorRoot scales it (OriginStartDistanceCm). Pair with '
            'SM_Origin_CloudSea (same pivot and transform). No collision.')
    b = bmesh.new()
    bmesh.ops.create_icosphere(b, subdivisions=4, radius=EARTH_R)         # 1,280 faces
    b.faces.ensure_lookup_table()
    kind = {}
    for f in b.faces:
        d = f.calc_center_median().normalized()
        kind[f.index] = 'land' if _land(d, 0.25 * (rnd.random() - 0.5)) > 0.55 else 'sea'
        if abs(d.z) > 0.93:
            kind[f.index] = 'ice'
    b.edges.ensure_lookup_table()
    sw = {}
    for f in b.faces:
        k = kind[f.index]
        if k == 'land':
            r = rnd.random()
            sw[f.index] = 'Canopy' if r < 0.55 else ('Grass' if r < 0.85 else 'Fir')
        elif k == 'ice':
            sw[f.index] = 'Starlight'
        else:
            coast = any(kind[g.index] == 'land' for e in f.edges for g in e.link_faces if g.index != f.index)
            sw[f.index] = 'EarthSky' if coast else 'CabinTeal'
    for s in sorted(set(sw.values())):
        c = b.copy()
        c.faces.ensure_lookup_table()
        bmesh.ops.delete(c, geom=[f for f in c.faces if sw[f.index] != s], context='FACES')
        a.add(c, s, mat=Matrix.Identity(4), smooth_angle=FLAT)
    b.free()
    # the cloud sea: chunky rafts laid on the surface, dense on the +Z (launch) side, a scatter elsewhere
    cs = _es('SM_Origin_CloudSea', 'Earth launch E5: the cloud sea on the Origin Earth, chunky flat-shaded Starlight rafts '
             '(lumpy half-icosahedra squashed flat) lying on the surface, a dense sea over the +Z launch side (the deck the '
             'ship just punched through) and loose bands elsewhere. Same pivot and transform as SM_Origin_Earth. MI_Palette '
             '(no rim). No collision.')
    rnd = random.Random(72)
    rafts = []
    for i in range(70):                                  # the launch side: within 45 deg of +Z
        th, ph = math.radians(45) * math.sqrt(rnd.random()), rnd.random() * 2 * math.pi
        rafts.append((th, ph, 0.75 + 0.65 * rnd.random(), 1))
    for i in range(80):                                  # bands elsewhere
        th = math.radians(50 + 120 * rnd.random())
        ph = rnd.random() * 2 * math.pi
        if abs(math.sin(2.2 * ph + th * 3.0)) < 0.55:
            continue
        rafts.append((th, ph, 0.45 + 0.5 * rnd.random(), 1))
    for th, ph, s, sub in rafts:
        p = Vector((math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th)))
        q = Vector((0, 0, 1)).rotation_difference(p)
        rb = _lumpy_ico(1.0, sub, rnd, 0.2, 1.0)
        for v in rb.verts:
            v.co = Vector((v.co.x * s, v.co.y * s * (0.6 + 0.4 * rnd.random()), v.co.z * 0.22 * s))
        _bisect_fill(rb, 0.0, cap=False)
        M_ = T(*(p * (EARTH_R + 0.02))) @ q.to_matrix().to_4x4() @ R(0, 0, rnd.random() * 360)
        cs.add(rb, 'Starlight', mat=M_, smooth_angle=FLAT)


def earthsky_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'EarthSky'
    _puffs()
    _shell()
    _earth()
    SECTION = keep


def earthsky_post_build():
    for nm, bud in ES_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        print(f'E5 TRIS {nm}: {a.tris} / {bud}{"  OVER" if a.tris > bud else ""}  bounds X {min(v.co.x for v in vs):.2f}..'
              f'{max(v.co.x for v in vs):.2f} Y {min(v.co.y for v in vs):.2f}..{max(v.co.y for v in vs):.2f} Z '
              f'{min(v.co.z for v in vs):.2f}..{max(v.co.z for v in vs):.2f} m')
    me = ASSETS['SM_Origin_Earth'].obj.data
    cnt = {}
    for p in me.polygons:
        c = tuple(round(x, 3) for x in me.uv_layers[0].data[p.loop_start].uv)
        cnt[c] = cnt.get(c, 0) + 1
    print('E5 EARTH faces by UV cell:', cnt)
    # the keyframe table for code (physics-netcode drives MID_Sky from it) and for editor-operator's spot checks
    rows = ['key,t_from_rotate_s,sphere,zenith_hex,band_hex,horizon_hex,band_height,star_alpha,'
            'zenith_lin_r,zenith_lin_g,zenith_lin_b,band_lin_r,band_lin_g,band_lin_b,horizon_lin_r,horizon_lin_g,horizon_lin_b']
    for nm, t, sph, zen, band, hor, bh, st in SKY_KEYS:
        lv = [f'{c:.4f}' for h in (zen, band, hor) for c in _lin(h)[:3]]
        rows.append(','.join([nm, f'{t:g}', sph, '#' + zen, '#' + band, '#' + hor, f'{bh:g}', f'{st:g}'] + lv))
    with open(os.path.join(OUT, 'EarthSky_Keys.csv'), 'w', encoding='utf-8', newline='\n') as f_:
        f_.write('\n'.join(rows) + '\n')
    print('E5 wrote EarthSky_Keys.csv')


# ================================================================ previews and the review sheet
def _rim_material():
    m = MAT.copy()
    m.name = 'M_Palette_PlanetRim_pv'
    nt = m.node_tree
    outn = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL')
    src = outn.inputs['Surface'].links[0].from_socket
    lw = nt.nodes.new('ShaderNodeLayerWeight'); lw.inputs['Blend'].default_value = 0.35
    pw = nt.nodes.new('ShaderNodeMath'); pw.operation = 'POWER'; pw.inputs[1].default_value = 2.0
    mu = nt.nodes.new('ShaderNodeMath'); mu.operation = 'MULTIPLY'; mu.inputs[1].default_value = 2.5
    em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Color'].default_value = _lin('8ECAE6')
    ad = nt.nodes.new('ShaderNodeAddShader')
    nt.links.new(lw.outputs['Facing'], pw.inputs[0]); nt.links.new(pw.outputs[0], mu.inputs[0])
    nt.links.new(mu.outputs[0], em.inputs['Strength'])
    nt.links.new(src, ad.inputs[0]); nt.links.new(em.outputs[0], ad.inputs[1])
    nt.links.new(ad.outputs[0], outn.inputs['Surface'])
    return m


def _sky_world():
    """A preview copy of M_SkyGradient in the world: the camera rays see the gradient (+ stars), the ambient stays bg_amb."""
    tc = wn.nodes.new('ShaderNodeTexCoord')
    nz = wn.nodes.new('ShaderNodeVectorMath'); nz.operation = 'NORMALIZE'
    sp = wn.nodes.new('ShaderNodeSeparateXYZ')
    ramp = wn.nodes.new('ShaderNodeValToRGB'); ramp.color_ramp.interpolation = 'EASE'
    ramp.color_ramp.elements.new(0.3)
    vo = wn.nodes.new('ShaderNodeTexVoronoi'); vo.inputs['Scale'].default_value = 260.0
    lt = wn.nodes.new('ShaderNodeMath'); lt.operation = 'LESS_THAN'; lt.inputs[1].default_value = 0.045
    sa = wn.nodes.new('ShaderNodeMath'); sa.operation = 'MULTIPLY'
    mx = wn.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.blend_type = 'ADD'
    mx.inputs[7].default_value = _lin('FFF6D8')                     # Color B (the Mix node's sockets repeat per type)
    ab = wn.nodes.new('ShaderNodeMath'); ab.operation = 'ABSOLUTE'          # |elevation|: the sky mirrors below the horizon
    wn.links.new(tc.outputs['Generated'], nz.inputs[0]); wn.links.new(nz.outputs['Vector'], sp.inputs[0])
    wn.links.new(sp.outputs['Z'], ab.inputs[0]); wn.links.new(ab.outputs[0], ramp.inputs['Fac'])
    wn.links.new(nz.outputs['Vector'], vo.inputs['Vector'])
    wn.links.new(vo.outputs['Distance'], lt.inputs[0]); wn.links.new(lt.outputs[0], sa.inputs[0])
    wn.links.new(sa.outputs[0], mx.inputs[0]); wn.links.new(ramp.outputs['Color'], mx.inputs[6])
    return {'ramp': ramp, 'stars': sa, 'out': mx}


def _set_sky(W, key):
    nm, t, sph, zen, band, hor, bh, st = key
    els = W['ramp'].color_ramp.elements
    els[0].position, els[0].color = 0.0, _lin(hor)
    els[1].position, els[1].color = bh, _lin(band)
    els[2].position, els[2].color = 1.0, _lin(zen)
    W['stars'].inputs[1].default_value = st
    bg_amb.inputs['Color'].default_value = _lin(zen if st < 0.5 else '4B2E83')


def _key(name):
    return next(k for k in SKY_KEYS if k[0] == name)


def earthsky_previews():
    global ES_C
    ES_C = bpy.data.collections.new('PreviewEarthSky')
    scene.collection.children.link(ES_C)
    ES_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    X = EX0
    # the four puffs in a row
    for k in range(1, 5):
        inst(f'SM_CloudPuff_{k:02d}', T(X + (k - 1) * 70.0, -600.0, 0))
    # the ship in the punch shell (gear stowed), checked for clearance
    S = T(X, 400.0, 0)
    before = {o.name for o in PREVIEW.objects}
    place_exterior(S)
    ship = [o for o in PREVIEW.objects if o.name not in before]
    for nm, Mx in gear_mats(S, stowed=True):
        inst(nm, Mx)
    worst = 0.0
    for o in ship:
        if o.type != 'MESH':
            continue
        for v in o.data.vertices:
            p = S.inverted() @ (o.matrix_world @ v.co)
            q = sum(((p[i] - SHELL_C[i]) / SHELL_ABC[i]) ** 2 for i in range(3))
            worst = max(worst, math.sqrt(q))
    print(f'E5 SHELL: the ship reaches {worst:.2f} of the shell\'s inner ellipsoid (under 0.92 leaves room for the facets)')
    sh = inst('SM_Cloud_PunchShell', S)
    sh.visible_shadow = False                            # as in game: the shell casts no shadow (it would shade itself grey)
    ES['shell'] = S
    # above the cloud sea (R+13.5) and leaving (R+24): a ship over the Origin Earth
    rim = _rim_material()
    # in game the Earth must stay inside the 75 m starfield sphere (centre distance + radius < 75 m): R+13.5 = scale 3.5
    # (r 35 m) with its centre 39.5 m under the hold floor; R+24 = scale 1 at 35 m
    for key, Bm, sc, ctr in (('Booster', T(X, 800.0, 0), 3.5, (12.0, 0.0, -39.5)),
                             ('Space', T(X, 2000.0, 0), 1.0, (-6.0, -14.0, -32.0))):
        place_exterior(Bm)
        for nm, Mx in gear_mats(Bm, stowed=True):
            inst(nm, Mx)
        EM = Bm @ T(*ctr) @ R(10, -8, 0) @ Matrix.Diagonal((sc, sc, sc, 1))
        o = inst('SM_Origin_Earth', EM)
        o.data = o.data.copy(); o.data.materials[0] = rim
        inst('SM_Origin_CloudSea', EM)
        ES[key] = Bm
    # the whole globe alone
    G = T(X, 3400.0, 0)
    o = inst('SM_Origin_Earth', G)
    o.data = o.data.copy(); o.data.materials[0] = rim
    inst('SM_Origin_CloudSea', G)
    ES['globe'] = G
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        ES_C.objects.link(o)
    # the cloud deck over Gibby Field (1,200-1,600 m), in the field's own studio collection
    rnd = random.Random(81)
    deck = []
    cx, cy = FX0 + 900.0, 0.0
    for i in range(130):
        a_, r_ = rnd.random() * 2 * math.pi, 120 + 2600 * math.sqrt(rnd.random())
        deck.append((f'SM_CloudPuff_{1 + i % 4:02d}', T(cx + r_ * math.cos(a_), cy + r_ * math.sin(a_),
                     1200.0 + 400.0 * rnd.random()) @ R(0, 0, rnd.random() * 360) @
                     Matrix.Diagonal(((1.2 + 2.4 * rnd.random()),) * 3 + (1,))))
    for i in range(10):                                  # a few high fair-weather puffs seen from the field
        deck.append((f'SM_CloudPuff_{1 + i % 4:02d}', T(FX0 + 300 + rnd.uniform(-2500, 2500), rnd.uniform(-2500, 2500),
                     1500.0) @ R(0, 0, rnd.random() * 360)))
    ES['deck'] = []
    for nm, Mx in deck:
        o = inst(nm, Mx)
        PREVIEW.objects.unlink(o)
        ES_C.objects.link(o)


def _keyframe_strip():
    """52_EarthSky_Keyframes.png: the gradient formula of M_SkyGradient at each key, elevation -0.15 (bottom) to 1 (top),
    one column per key, left to right as SKY_KEYS. The same smoothstep blends as the material (on |elevation|), in
    linear."""
    import numpy as np
    W_, H_ = 120, 360
    cols = []
    for nm, t, sph, zen, band, hor, bh, st in SKY_KEYS:
        e = np.abs(np.linspace(1.0, -0.15, H_))[:, None]
        def ss(a, b, x):
            u = np.clip((x - a) / max(1e-4, b - a), 0, 1)
            return u * u * (3 - 2 * u)
        Lh, Lb, Lz = (np.array(_lin(h)[:3]) for h in (hor, band, zen))
        c = Lh + (Lb - Lh) * ss(0.0, bh, e)[..., None]
        c = c + (Lz - c) * ss(bh, 1.0, e)[..., None]
        c = np.repeat(c, W_, axis=1)
        rng = np.random.default_rng(5)
        stars = (rng.random((H_, W_)) > 0.995) * st
        c = np.clip(c + stars[..., None] * np.array(_lin('FFF6D8')[:3]), 0, 1)
        c[:, -3:] = 0.0
        cols.append(c)
    img = np.concatenate(cols, axis=1)
    srgb = np.where(img <= 0.0031308, 12.92 * img, 1.055 * np.power(img, 1 / 2.4) - 0.055)
    rgba = np.concatenate([srgb, np.ones(srgb.shape[:2] + (1,))], axis=2)[::-1].astype(np.float32)
    im = bpy.data.images.new('52_EarthSky_Keyframes', rgba.shape[1], rgba.shape[0], alpha=False)
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw = os.path.join(OUT, 'Renders', '52_EarthSky_Keyframes.png')
    im.file_format = 'PNG'
    im.save()
    print('rendered 52_EarthSky_Keyframes.png')


def earthsky_renders():
    if os.environ.get('EARTHSKY_NORENDER'):
        return
    _keyframe_strip()
    ES_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, bg_amb.inputs['Color'].default_value[:],
            bg_amb.inputs['Strength'].default_value, cam_d.clip_end, cam_d.clip_start,
            scene.render.resolution_x, scene.render.resolution_y)
    W = _sky_world()
    old_link = [l for l in wn.links if l.to_node == bg_cam]
    old_col = bg_cam.inputs['Color'].default_value[:]
    wn.links.new(W['out'].outputs[2], bg_cam.inputs['Color'])
    sun.rotation_euler = Euler((math.radians(35), 0, math.radians(30)), 'XYZ')
    sun_d.energy = 3.5
    bg_amb.inputs['Strength'].default_value = 0.8
    cam_d.clip_start, cam_d.clip_end = 0.3, 12000.0
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    tiles = []

    def ts(loc, target, lens_=35):
        tiles.append(f'_e5{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    X = EX0
    _set_sky(W, _key('Ground'))
    ts((X + 105, -410, 25), (X + 105, -600, 12), 35)                                # the four puffs
    E2_vis = globals().get('E2_C')
    if E2_vis is not None:
        E2_vis.hide_render = False
    _set_sky(W, _key('Climb'))
    ts((FX0 + 60, 0, 1150), (FX0 + 1400, 300, 1050), 24)                            # climbing into the deck over the field
    ts((FX0 + 80, 0, 3.6), (FX0 + 300, 120, 120), 24)                                # from the field: puffs high up
    if E2_vis is not None:
        E2_vis.hide_render = True
    _set_sky(W, _key('Swap'))
    S = ES['shell']
    ts(S @ Vector((-2.0, 5.0, 4.0)), S @ Vector((14.0, 0.0, 1.5)), 24)              # the punch shell round the ship
    _set_sky(W, _key('Booster'))
    B = ES['Booster']
    ts(B @ Vector((-12.0, -17.0, 6.0)), B @ Vector((12.0, 0.0, -1.0)), 28)         # R+13.5: above the cloud sea
    _set_sky(W, _key('Space'))
    B = ES['Space']
    ts(B @ Vector((-34.0, 26.0, 14.0)), B @ Vector((2.0, -6.0, -12.0)), 20)        # R+24: Earth falls away, stars
    _set_sky(W, _key('Cruise'))
    G = ES['globe']
    ts(G @ Vector((0.0, -34.0, 14.0)), G @ Vector((0, 0, 0)), 35)                   # the Origin Earth alone, from orbit
    _set_sky(W, _key('Space'))
    ts(G @ Vector((0.0, -20.0, 30.0)), G @ Vector((0, 0, 4)), 35)                   # the launch side and its cloud sea
    contact_sheet(tiles, 4, '52_EarthSky.png', '52_EarthSky_Gray.png')
    for l in list(wn.links):
        if l.to_node == bg_cam:
            wn.links.remove(l)
    bg_cam.inputs['Color'].default_value = old_col
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    bg_amb.inputs['Color'].default_value = keep[2]
    bg_amb.inputs['Strength'].default_value = keep[3]
    cam_d.clip_end, cam_d.clip_start = keep[4], keep[5]
    scene.render.resolution_x, scene.render.resolution_y = keep[6], keep[7]
    ES_C.hide_render = True
