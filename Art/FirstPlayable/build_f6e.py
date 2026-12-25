# ================================================================ F6e-3: the Gibby Jets (look): the JET TOP-UP valve,
# the backpack checks, previews and review renders
# Brief: Docs/Art/Brief_F6e_GibbyJets.md. Spec: Docs/EVA_Plan.md "F6e: Suit thrusters, the Gibby Jets".
# The backpack itself (SM_Suit_Backpack, rebuilt as the Gibby Jets) is build_backpack() / gj_nozzles() in build_eva.py,
# because the locker suit (SM_SuitLocker_Suit) and the locker's halo share it.
# exec'd by build_first_playable.py after build_dome.py. Rebuild:
#   blender -b --factory-startup --python build_first_playable.py -- <out> --only F6e
#   (F6E_NORENDER=1 skips the sheets 55_GibbyJets_Pack, 56_GibbyJets_FX).
# Valve frame (matches EvaJetTopUpValve.cpp): pivot = the plate's back centre on the wall, +Z out of the wall, +X DOWN,
# Y across; everything inside the Use box (X, Y +-13 cm, Z -4..12). Wall drawing frame VW: x = the reader's right
# (+Y), y = up (-X), z = out (+Z).
F6E = {}
F6E_C = None
F6E_Y0 = -20000.0                                # preview studio (Blender Y, m)
F6E_BUDGET = {'SM_Suit_Backpack': 1800, 'SM_JetValve_Base': 900, 'SM_JetValve_Knob': 150}
VW = Matrix(((0, -1, 0, 0), (1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))   # columns x -> +Y, y -> -X, z -> +Z
JV_BIB = Vector((0.0, 0.03, 0.0))          # UE (0, -3): UE Y = -Blender Y (the brief's numbers are UE)
JV_KNOB_Z = 0.09
JV_DIAL = (-0.053, 0.010, 0.042)                  # drawing (u = Blender +Y = UE -Y, v = up): UE X -1, Y +5.3, r 4.2
                                                   # (the brief's Y +7 r 4.5 ran over the hazard border)


def _f6(name, note, nocol=True):
    a = Asset(name, note, nocol=nocol)
    a.section = 'F6e'
    return a


def _clip(poly, clip):
    """Sutherland-Hodgman: poly clipped by a convex CCW polygon."""
    out = list(poly)
    for i in range(len(clip)):
        if not out:
            break
        A, B = clip[i], clip[(i + 1) % len(clip)]
        inp, out = out, []

        def inside(p):
            return (B[0] - A[0]) * (p[1] - A[1]) - (B[1] - A[1]) * (p[0] - A[0]) >= -1e-12

        for k in range(len(inp)):
            P, Q = inp[k], inp[(k + 1) % len(inp)]
            if inside(Q):
                if not inside(P):
                    out.append(_isect(P, Q, A, B))
                out.append(Q)
            elif inside(P):
                out.append(_isect(P, Q, A, B))
    return out


def _isect(P, Q, A, B):
    x1, y1, x2, y2 = P[0], P[1], Q[0], Q[1]
    x3, y3, x4, y4 = A[0], A[1], B[0], B[1]
    den = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
    t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / den
    return (x1 + t * (x2 - x1), y1 + t * (y2 - y1))


def _dial_pt(v, r):
    a_ = math.radians(-135.0 + 270.0 * v)          # clockwise from 12 o'clock, 0 % at lower left, 100 % at lower right
    return (r * math.sin(a_), r * math.cos(a_))


def _valve():
    a = _f6('SM_JetValve_Base', 'JET TOP-UP valve (F6e-3, brief section 3), on the hold\'s port wall by the CYCLE panel: a Panel Slate plate 24 x 24 x 1.5 (corners r 2), a 2.5 cm Hi-Vis / Ink 45 deg hazard border 0.5 proud, the Starlight plaque JET TOP-UP (Ink cap 2.2) inside the border at the top, a chrome hose bib (pipe stub r 1.8 out to Z 6, a bulbous body r 2.6, a stem r 0.8 to Z 9, a spout r 1.2 pointing down), the gauge r 4.2 (chrome bezel, Hull Cream face, 10 Ink ticks, a Go Green band 90-100 %, a fixed Ink needle at 100 %), an Ink rubber hose sagging down from the spout and round to a chrome bayonet coupling resting on a chrome cradle at the lower left (seen from the room: the bib right of centre, the dial left; UE: bib Y -3, dial Y +5.3, coupling Y +5.9, as the brief\'s numbers). Pivot = the plate\'s back centre on the wall: +Z out of the wall, +X DOWN, Y across (the code\'s frame). Everything inside the Use box (X, Y +-13, Z -4..12). Socket Knob (X 0, Y -3, Z 9; SM_JetValve_Knob turns about its +Z). No collision (the Use box is the code\'s).')
    a.add(bm_extrude(rrect(0.24, 0.24, 0.02, 3), 0.0, 0.015, cham=0.003), 'PanelSlate', mat=VW, smooth_angle=40)
    outer, inner = rrect(0.235, 0.235, 0.018, 3), rrect(0.19, 0.19, 0.006, 3)
    a.add(bm_band(outer + outer[:1], inner + inner[:1], 0.015, 0.020), 'Ink', mat=VW)
    strips = [rect(-0.1175, 0.095, 0.1175, 0.1175), rect(-0.1175, -0.1175, 0.1175, -0.095),
              rect(-0.1175, -0.095, -0.095, 0.095), rect(0.095, -0.095, 0.1175, 0.095)]
    oc = ccw(outer)
    stripes = []
    for k in range(-12, 13):
        c = 0.024 * k
        par = [(c - 0.2, -0.2), (c + 0.012 - 0.2, -0.2), (c + 0.012 + 0.2, 0.2), (c + 0.2, 0.2)]
        for st in strips:
            p = _clip(_clip(ccw(par), ccw(st)), oc)
            if len(p) >= 3 and abs(sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1]
                                       for i in range(len(p)))) > 2e-7:
                stripes.append(p)
    a.add(bm_flat_polys(stripes, 0.0203), 'HiVisYellow', mat=VW)
    # Review 1 J5: the plaque stands 2 mm proud of the hazard border (top Z 2.2) and the letters 1 mm above it
    a.add(bm_extrude(rrect(0.17, 0.035, 0.004, 2, cy=0.0775), 0.015, 0.022), 'Starlight', mat=VW)
    text(a, 'JET TOP-UP', 0.022, 'Ink', VW, 0, 0.0775, 0.023, max_w=0.16, res=1)
    # the hose bib (local X down, Y across, Z out)
    bx, by = JV_BIB.x, JV_BIB.y
    a.add(bm_cyl(0.018, 0.045, 10), 'ChromeTrim', mat=T(bx, by, 0.0375), smooth_angle=50)
    a.add(bm_sphere(0.026, 8, 5), 'ChromeTrim', mat=T(bx, by, 0.06))
    a.add(bm_cyl(0.008, 0.03, 8), 'ChromeTrim', mat=T(bx, by, 0.075))
    a.add(bm_cyl(0.012, 0.035, 8), 'ChromeTrim', mat=T(bx + 0.035, by, 0.06) @ R(0, 90, 0), smooth_angle=50)
    # the dial
    du, dv, dr = JV_DIAL
    D = VW @ T(du, dv, 0.015)
    a.add(lathe_wind([(dr, 0.0), (dr, 0.012), (dr - 0.006, 0.015)], 16), 'ChromeTrim', mat=D, smooth_angle=50)
    rf = dr - 0.006
    a.add(bm_disc(rf, 16), 'HullCream', mat=D @ T(0, 0, 0.0135))
    band = [_dial_pt(0.9 + 0.1 * k / 3, rf - 0.003) for k in range(4)] + [_dial_pt(1.0 - 0.1 * k / 3, rf - 0.010) for k in range(4)]
    a.add(bm_flat_tri([band], 0.0139), 'GoGreen', mat=D)
    ticks = []
    for k in range(10):
        v = k / 9
        p0, p1 = _dial_pt(v, rf - 0.011), _dial_pt(v, rf - 0.003)
        n_ = (-(p1[1] - p0[1]), p1[0] - p0[0])
        ln = math.hypot(*n_)
        n_ = (n_[0] / ln * 0.0012, n_[1] / ln * 0.0012)
        ticks.append([(p0[0] - n_[0], p0[1] - n_[1]), (p0[0] + n_[0], p0[1] + n_[1]), (p1[0] + n_[0], p1[1] + n_[1]),
                      (p1[0] - n_[0], p1[1] - n_[1])])
    a.add(bm_flat_polys([ccw(t_) for t_ in ticks], 0.0141), 'Ink', mat=D)
    tip = _dial_pt(1.0, rf - 0.006)
    a.add(bm_flat_tri([[(-0.0025 * tip[1] / (rf - 0.006), 0.0025 * tip[0] / (rf - 0.006)), tip,
                        (0.0025 * tip[1] / (rf - 0.006), -0.0025 * tip[0] / (rf - 0.006))]], 0.0145), 'Ink', mat=D)
    a.add(bm_disc(0.004, 8), 'Ink', mat=D @ T(0, 0, 0.0147))
    # the hose: from the spout tip down and round to the coupling on its cradle (lower left, seen from the room)
    path = [(0.0525, by, 0.06), (0.066, by + 0.002, 0.057), (0.082, by - 0.000, 0.052), (0.095, by - 0.008, 0.048),
            (0.103, by - 0.020, 0.045), (0.106, by - 0.034, 0.043), (0.105, by - 0.048, 0.042), (0.102, by - 0.060, 0.041),
            (0.100, by - 0.070, 0.040), (0.100, by - 0.074, 0.040)]
    a.add(tube3d([Vector(p) for p in path], 0.012, 6), 'Ink', smooth_angle=60)
    a.add(bm_cyl(0.018, 0.03, 10), 'ChromeTrim', mat=T(0.100, by - 0.089, 0.040) @ R(90, 0, 0), smooth_angle=50)
    for s_ in (-1, 1):
        a.add(bm_box(0.008, 0.008, 0.006), 'ChromeTrim', mat=T(0.100 + s_ * 0.021, by - 0.092, 0.040))
    a.add(bm_box(0.026, 0.024, 0.008), 'ChromeTrim', mat=T(0.100, by - 0.089, 0.024))
    a.socket('Knob', mat=T(bx, by, JV_KNOB_Z))
    k = _f6('SM_JetValve_Knob', 'JET TOP-UP valve hand wheel (F6e-3): a Hi-Vis four-spoke wheel r 4 (rim r 0.7), a chrome hub r 1.2. Pivot on its axis at SM_JetValve_Base socket Knob; it turns about local +Z (the code\'s quarter turn). No collision.')
    k.add(bm_torus(0.04, 0.007, 10, 4), 'HiVisYellow', mat=T(0, 0, 0.012), smooth_angle=60)
    k.add(bm_cyl(0.012, 0.02, 6), 'ChromeTrim', mat=T(0, 0, 0.01), smooth_angle=50)
    for q in range(4):
        k.add(bm_box(0.03, 0.006, 0.006), 'HiVisYellow', mat=R(0, 0, 45 + 90 * q) @ T(0.026, 0, 0.012))


def f6e_meshes():
    global SECTION
    keep = SECTION
    SECTION = 'F6e'
    _valve()
    SECTION = keep


def _ued(p):
    return (round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1))


def f6e_post_build():
    for nm, b in F6E_BUDGET.items():
        a = ASSETS[nm]
        vs = a.obj.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        print(f'F6E TRIS {nm}: {a.tris} / {b}{"  OVER" if a.tris > b else ""}  bounds X {min(xs) * 100:.1f}..'
              f'{max(xs) * 100:.1f} Y {min(ys) * 100:.1f}..{max(ys) * 100:.1f} Z {min(zs) * 100:.1f}..{max(zs) * 100:.1f} cm (Blender)')
        for sn, sm in a.sockets:
            x_ = sm.col[0].to_3d(); z_ = sm.col[2].to_3d()
            print(f'F6E SOCKET {nm}.{sn}: UE loc {_ued(sm.translation)}  +X (UE) {_ued(x_ / 100)}  +Z (UE) {_ued(z_ / 100)}')
    vb = ASSETS['SM_JetValve_Base'].obj.data.vertices
    kn = ASSETS['SM_JetValve_Knob'].obj.data.vertices
    pts = [v.co for v in vb] + [v.co + Vector((JV_BIB.x, JV_BIB.y, JV_KNOB_Z)) for v in kn]
    ok = all(abs(p.x) <= 0.13 and abs(p.y) <= 0.13 and -0.04 <= p.z <= 0.12 for p in pts)
    print(f'F6E VALVE inside the Use box (X, Y +-13, Z -4..12): {ok}')
    for nm in ('SM_SuitLocker_Suit', 'SM_SuitLocker'):
        if nm in ASSETS:
            vs = ASSETS[nm].obj.data.vertices
            print(f'F6E LOCKER {nm}: {ASSETS[nm].tris} tris, X {min(v.co.x for v in vs) * 100:.1f}..{max(v.co.x for v in vs) * 100:.1f} cm')
    print(f'F6E LOCKER bay: X +-{(LK_BAY - 0.015) * 100:.1f} cm round each bay centre (divider and sides)')


# ================================================================ previews (render-hidden) and the review sheets
def _arrow(parts, M_, base, d, L=0.22):
    m, _ = along(base, base + d * L)
    parts.append((bm_cyl(0.006, L, 6), 'GoGreen', M_ @ m))
    m2, _ = along(base + d * L, base + d * (L + 0.05))
    parts.append((bm_cyl(0.02, 0.05, 8, r2=0.001), 'GoGreen', M_ @ m2))


def _puffs(objs, BPm, which, thin=False, seed=3):
    """A frozen frame of NS_GibbyJet's intended look (mesh puffs along each firing nozzle's +X)."""
    rng = random.Random(seed)
    for nm in which:
        S = BPm @ esk('SM_Suit_Backpack', nm)
        d = S.col[0].to_3d().normalized()
        o = S.translation
        n_ = 3 if thin else 6
        for i in range(n_):
            t = (i + 0.5) / n_
            dist = (0.08 + 0.45 * t) if not thin else (0.04 + 0.12 * t)
            sc = (0.08 + 0.27 * min(1.0, t / 0.6)) * (1.0 - max(0.0, (t - 0.6) / 0.4)) if not thin else 0.2
            jit = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))) * 0.02 * (1 + 2 * t)
            mesh_ = 'SM_FX_Puff' if (i % 5 == 4 or (thin and i == 2)) else 'SM_FX_Puff_Light'
            objs.append(inst(mesh_, T(*(o + d * dist + jit)) @ R(rng.uniform(0, 90), rng.uniform(0, 90), 0) @ scl(max(sc, 0.03))))


def _cutout(objs, BPm):
    rng = random.Random(9)
    for nm in ('Jet_Down_L', 'Jet_Down_R'):
        S = BPm @ esk('SM_Suit_Backpack', nm)
        o, d = S.translation, S.col[0].to_3d().normalized()
        for i in range(4):
            objs.append(inst('SM_FX_Puff', T(*(o + d * (0.05 + 0.05 * i))) @ R(rng.uniform(0, 90), 0, rng.uniform(0, 90)) @ scl(0.3)))
        for i in range(3):
            g = math.radians(120 * i + 40 * (nm[-1] == 'R'))
            p = o + d * 0.35 + Vector((0.08 * math.cos(g), 0.08 * math.sin(g), -0.05 * i))
            objs.append(inst('SM_FX_Puff', T(*p) @ R(0, 0, 40 * i) @ scl(0.15)))


def f6e_previews():
    global F6E_C
    F6E_C = bpy.data.collections.new('PreviewF6e')
    scene.collection.children.link(F6E_C)
    F6E_C.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    B = T(0, F6E_Y0, 0)
    F6E['B'] = B
    # five suits on a slate deck; suit 0 has the socket arrows; suits 1-4 fire (forward, strafe right, up, sputter);
    # suit 5 coughs out (cut-out)
    pv_mesh('pv_f6e_deck', [(bm_box(30.0, 8.0, 0.1), 'PanelSlate', B @ T(6.0, 0, -0.05))])
    suits = []
    for k, cell in enumerate(('CobaltBlue', 'CherryRed', 'Avocado', 'Grape', 'JetBlack', 'ShuttleOrange')):
        base = B @ T(3.0 * k, 0, 0)
        f6_suit(base, cell, number=1 + k % 2)
        suits.append(base @ T(-0.16, 0, 1.30))
    F6E['suits'] = suits
    arrows = []
    for nm, base, d, up in gj_nozzles():
        S = esk('SM_Suit_Backpack', nm)
        _arrow(arrows, suits[0], S.translation, S.col[0].to_3d().normalized())
    pv_mesh('pv_f6e_arrows', arrows)
    fx = []
    _puffs(fx, suits[1], ('Jet_Aft_L', 'Jet_Aft_R'))                     # PushForward
    _puffs(fx, suits[2], ('Jet_Aft_L', 'Jet_Fwd_L'))                     # PushRight
    _puffs(fx, suits[3], ('Jet_Down_L', 'Jet_Down_R'))                   # PushUp
    _puffs(fx, suits[4], ('Jet_Aft_L', 'Jet_Aft_R'), thin=True)          # sputter (forward)
    _cutout(fx, suits[5])
    # the 10 m checks: a suit before Deep Space (the studio background) and one before a cream hull wall
    far = B @ T(0, 30.0, 0)
    f6_suit(far, 'CobaltBlue', number=1)
    F6E['far'] = far
    hull = B @ T(0, 45.0, 0)
    pv_mesh('pv_f6e_hullwall', [(bm_box(0.3, 14.0, 8.0), 'HullCream', hull @ T(1.2, 0, 2.0))])
    f6_suit(hull @ R(0, 0, 180), 'CherryRed', number=2)
    F6E['hull'] = hull
    # the valve: on a Station Panel wall card beside a CYCLE panel (the hold's port wall), and alone
    W = B @ T(0, -20.0, 0)
    pv_mesh('pv_f6e_wall', [(bm_box(0.1, 2.4, 2.4), 'StationPanel', W @ T(-0.05, 0, 1.6))])
    VM = W @ T(0, 0.30, 2.0) @ R(0, 90, 0)      # valve frame: +Z out of the wall (+X here), +X down
    inst('SM_JetValve_Base', VM)
    inst('SM_JetValve_Knob', VM @ esk('SM_JetValve_Base', 'Knob'))
    place_panel(W @ T(0, -0.25, 1.95), 'Lamp_Sealed')
    F6E['valve'] = VM
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        F6E_C.objects.link(o)


def f6e_renders():
    if os.environ.get('F6E_NORENDER'):
        return
    F6E_C.hide_render = False
    keep = (sun.rotation_euler.copy(), sun_d.energy, cam_d.clip_end, cam_d.clip_start, scene.render.resolution_x,
            scene.render.resolution_y)
    sun.rotation_euler = Euler((math.radians(50), 0, math.radians(200)), 'XYZ')
    sun_d.energy = 3.0
    cam_d.clip_end, cam_d.clip_start = 500.0, 0.02
    tiles = []

    def ts(loc, target, lens_=35, pre='_f6e'):
        tiles.append(f'{pre}{len(tiles):02d}.png')
        shot(tiles[-1], tuple(loc), tuple(target), lens_)
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    s0 = F6E['suits'][0].translation
    ts(s0 + Vector((-1.6, 0.0, 0.15)), s0 + Vector((-0.1, 0, -0.02)), 50)                 # behind
    ts(s0 + Vector((-0.15, 1.6, 0.1)), s0 + Vector((-0.1, 0, -0.02)), 50)                 # side (the wearer's left)
    ts(s0 + Vector((-1.2, -1.1, 0.6)), s0 + Vector((-0.1, 0, -0.02)), 50)                 # three-quarter, above
    ts(s0 + Vector((-0.65, -0.2, -0.12)), s0 + Vector((-0.3, 0, -0.1)), 50)               # the decal close
    f = F6E['far'].translation
    ts(f + Vector((-8.0, -6.0, 1.6)), f + Vector((-0.1, 0, 1.2)), 50)                     # 10 m, Deep Space
    h = F6E['hull'].translation
    ts(h + Vector((-8.0, 6.0, 1.6)), h + Vector((0.1, 0, 1.2)), 50)                       # 10 m, cream hull
    v = F6E['valve'].translation
    ts(v + Vector((0.8, 0, 0)), v, 35)                                                    # the valve at 0.8 m
    ts(v + Vector((1.6, 0.8, -0.3)), v + Vector((0, -0.28, 0)), 35)                       # beside the CYCLE panel
    contact_sheet(tiles, 4, '55_GibbyJets_Pack.png', '55_GibbyJets_Pack_Gray.png')
    tiles.clear()
    for k, lbl in enumerate(('forward', 'strafe right', 'up', 'sputter', 'cut-out')):
        s_ = F6E['suits'][k + 1].translation
        ts(s_ + Vector((-1.6, -1.4, 0.4)), s_ + Vector((-0.35, 0, -0.1)), 35, '_f6x')
    s_ = F6E['suits'][2].translation
    ts(s_ + Vector((-0.4, -2.2, 0.3)), s_ + Vector((-0.2, 0, 0.0)), 35, '_f6x')           # strafe right, side on
    contact_sheet(tiles, 3, '56_GibbyJets_FX.png', '56_GibbyJets_FX_Gray.png')
    tiles.clear()
    sun.rotation_euler, sun_d.energy = keep[0], keep[1]
    cam_d.clip_end, cam_d.clip_start = keep[2], keep[3]
    scene.render.resolution_x, scene.render.resolution_y = keep[4], keep[5]
    F6E_C.hide_render = True
