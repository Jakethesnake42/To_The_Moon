# F6a placement in Lvl_CargoRun (Art/FirstPlayable/README.md "EVA" > "Frames, placement and sockets" and "The rail
# network"). Run in the editor through the bridge: Tools/Tests/bridge_runpy.sh Tools/Tests/eva/eva_place.py 300
# Idempotent: every actor it makes is labelled EVA_*; a re-run deletes those first (about 45) and places them again.
# Also swaps the aft hold segment's mesh for SM_Hold_Segment_Airlock. Does not save (run the save step yourself).
# Rails come from Tools/Tests/eva/rails_hf.json (extract_rails.py, Blender background).
import json, math
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon'
KIT = '/Game/Art/FirstPlayable/Meshes/'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
V = unreal.Vector
ML = unreal.MathLibrary


def R(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def TF(loc=(0, 0, 0), rot=None, scale=(1, 1, 1)):
    return unreal.Transform(V(*loc), rot or R(), V(*scale))


def compose(child, parent):
    return ML.compose_transforms(child, parent)


HF = TF((0, -400, 35), R(yaw=-90))
AF = compose(TF((90, -200, 0)), HF)


def mesh(n):
    return unreal.load_asset(KIT + n)


def sock(meshname, s):
    so = mesh(meshname).find_socket(s)
    if so is None:
        raise RuntimeError('no socket %s on %s' % (s, meshname))
    return TF((so.relative_location.x, so.relative_location.y, so.relative_location.z), so.relative_rotation,
              (so.relative_scale.x, so.relative_scale.y, so.relative_scale.z))


def rot_zx(z, x, frame):
    """A rotation in frame with +Z along z and +X along x (frame-local vectors)."""
    return compose(TF((0, 0, 0), ML.make_rot_from_zx(V(*z), V(*x))), TF((0, 0, 0), frame.rotation.rotator())).rotation.rotator()


LOG = []


def finish(a, label, folder, world):
    a.set_actor_label(label)
    a.set_folder_path(folder)
    a.set_actor_transform(world, False, False)
    LOG.append(label)
    return a


def place_mesh(name, world, label, folder):
    a = eas.spawn_actor_from_object(mesh(name), world.translation, world.rotation.rotator())
    a.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    return finish(a, label, folder, world)


def place_class(cls, world, label, folder):
    a = eas.spawn_actor_from_class(cls, world.translation, world.rotation.rotator())
    return finish(a, label, folder, world)


# ---- clear a previous run
old = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith('EVA_')]
for a in old:
    eas.destroy_actor(a)
out('removed %d old EVA_ actors' % len(old))

# ---- the hold: swap the aft segment's mesh
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor) and a.get_actor_label() == 'Hold_Segment_1':
        a.static_mesh_component.set_static_mesh(mesh('SM_Hold_Segment_Airlock'))
        out('Hold_Segment_1 -> %s at %s' % (a.static_mesh_component.static_mesh.get_name(), a.get_actor_location()))

# ---- exterior at HF
for n in ('SM_ShipExt_Hull', 'SM_ShipExt_Nose', 'SM_ShipExt_AirlockBlister', 'SM_ShipExt_Wing', 'SM_ShipExt_Fin',
          'SM_ShipExt_Nozzle', 'SM_ShipExt_AntennaMast'):
    place_mesh(n, HF, 'EVA_' + n[3:], 'Exterior')
place_mesh('SM_Antenna_Dish', compose(sock('SM_ShipExt_AntennaMast', 'DishSeat'), HF), 'EVA_Antenna_Dish', 'Exterior')
for side, letter, y, sy in (('Port', 'P', -430, 1), ('Starboard', 'S', 430, -1)):
    root = compose(TF((725, y, 40), None, (1, sy, 1)), HF)
    place_mesh('SM_ThrusterPod_Root', root, 'EVA_Pod_Root_' + side, 'Exterior')
    tip = compose(sock('SM_ThrusterPod_Root', 'Kink'), root)
    place_mesh('SM_ThrusterPod_Tip', tip, 'EVA_Pod_Tip_' + side, 'Exterior')
    let = compose(compose(TF((0, 0, 0), None, (1, sy, 1)), sock('SM_ThrusterPod_Tip', 'Letter')), tip)
    place_mesh('SM_ThrusterPod_Letter_' + letter, let, 'EVA_Pod_Letter_' + letter, 'Exterior')
c, s = 0.227, 0.974
for k, (x, y, z, nz) in {'CabinPort': (700, -214.2, 190, (0, -s, c)), 'CabinStarboard': (700, 214.2, 190, (0, s, c)),
                         'Hold': (300, -214.2, 190, (0, -s, c))}.items():
    w = TF((x, y, z), ML.make_rot_from_zx(V(*nz), V(1, 0, 0)))
    place_mesh('SM_ZoneOut_Plate_Intact', compose(w, HF), 'EVA_ZonePlate_' + k, 'Exterior')
place_mesh('SM_ZoneOut_Plate_Intact_Flat', compose(TF((-10, 158, 120), ML.make_rot_from_zx(V(-1, 0, 0), V(0, 0, 1))), HF),
           'EVA_ZonePlate_EngineBay', 'Exterior')

# ---- the airlock room at AF
place_mesh('SM_Airlock_Room', AF, 'EVA_Airlock_Room', 'Airlock')
airlock = place_class(unreal.EvaAirlock, compose(TF((20, -150, 0), R(yaw=-90)), AF), 'EVA_Airlock', 'Airlock')
down = (0, 0, -1)
ctl = []
for label, role, loc, z in (('EVA_CyclePanel_Room', unreal.EvaAirlockControlRole.CYCLE_PANEL, (-85, -245, 138), (1, 0, 0)),
                            ('EVA_CyclePanel_Hold', unreal.EvaAirlockControlRole.CYCLE_PANEL, (85, 0, 138), (0, 1, 0)),
                            ('EVA_Wheel_Hold', unreal.EvaAirlockControlRole.INNER_WHEEL, None, (0, 1, 0)),
                            ('EVA_Wheel_Room', unreal.EvaAirlockControlRole.INNER_WHEEL, None, (0, -1, 0))):
    if loc is None:
        loc = sock('SM_Airlock_InnerDoor_Frame', 'UsePoint_Hold' if 'Hold' in label else 'UsePoint_Room').translation
        loc = (loc.x, loc.y, loc.z)
    w = compose(TF(loc, ML.make_rot_from_zx(V(*z), V(*down))), AF)
    a = place_class(unreal.EvaAirlockControl, w, label, 'Airlock')
    a.set_editor_property('control_role', role)
    a.set_editor_property('airlock', airlock)
    ctl.append(a)
locker = place_class(unreal.EvaSuitLocker, compose(TF((210, 0, 0), R(yaw=90)), AF), 'EVA_SuitLocker', 'Airlock')
place_class(unreal.EvaHullPlateRack, compose(TF((125, -95, 0), R(yaw=180)), AF), 'EVA_HullPlateRack', 'Airlock')
for n, z in ((1, 135), (2, 100)):
    clip = place_class(unreal.EvaTetherClipPoint, compose(TF((125, -250, z), R(yaw=180)), AF), 'EVA_DRing_%d' % n, 'Airlock')
    reel = place_class(unreal.EvaTetherReel, compose(TF((210, 0, 0), R(yaw=90)), AF), 'EVA_Reel_%d' % n, 'Airlock')
    reel.set_editor_property('reel_number', n)
    reel.set_editor_property('mount_locker', locker)
    reel.set_editor_property('clip_point', clip)
    clip.set_editor_property('reel', reel)
    reel.set_actor_transform(reel.get_actor_transform(), False, False)
lamp = place_class(unreal.EvaCrewOutsideLamp, TF((0, -1500, 150)), 'EVA_CrewOutsideLamp', 'Airlock')
lamp.call_method('SnapToConsole')   # the bool bSnapToConsole hides the snake_case function name

# ---- rails
data = json.load(open(ROOT + '/Tools/Tests/eva/rails_hf.json'))
FP = unreal.GrabRailFittingPiece
FA = unreal.GrabRailFittingAnchor


def unit(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return [c / l for c in v]


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def closest(pts, p):
    """(distance along the polyline of the point closest to p, gap cm, tangent there, up there)."""
    best, acc = None, 0.0
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        d = sub(b, a)
        L = math.sqrt(dot(d, d))
        t = max(0.0, min(1.0, dot(sub(p, a), d) / (L * L)))
        q = [a[k] + d[k] * t for k in range(3)]
        g = math.sqrt(dot(sub(p, q), sub(p, q)))
        if best is None or g < best[1]:
            best = (acc + L * t, g, unit(d), i)
        acc += L
    return best


fit = {r['name']: [] for r in data['runs']}
trim = {r['name']: [0.0, 0.0] for r in data['runs']}
for r in data['runs']:
    r['up'] = [unit(u) for u in r['up']]
    if r['hoop_start']:
        fit[r['name']].append((FP.END_HOOP, FA.START, 0.0, False))
    if r['hoop_end']:
        fit[r['name']].append((FP.END_HOOP, FA.END, 0.0, False))
# T junctions: on the run whose axis passes through the T (its through-tube), branch side from the spline's right
for t in data['tj']:
    n = unit(t['n'])
    p = [t['p'][k] + n[k] * 12.5 for k in range(3)]        # the axis point over the hull point
    thr, br = unit(t['through']), unit(t['branch'])
    host = None
    for r in data['runs']:
        d, gap, tan, i = closest(r['pts'], p)
        L = sum(math.sqrt(dot(sub(b, a), sub(b, a))) for a, b in zip(r['pts'], r['pts'][1:]))
        if gap < 2.0 and abs(dot(tan, thr)) > 0.9 and (host is None or (d > 1 and d < L - 1)):
            host = (r, d, tan, i, L)
    r, d, tan, i, L = host
    right = cross(r['up'][i], tan)
    fit[r['name']].append((FP.T_JUNCTION, FA.DISTANCE, d, dot(right, br) < 0))
    # the branch rail (and the run that carries on past a T at a rail's end) gives up its first / last 30 cm
    for o in data['runs']:
        if o is r:
            continue
        for end, q in ((0, o['pts'][0]), (1, o['pts'][-1])):
            if math.sqrt(dot(sub(q, p), sub(q, p))) < 3.0:
                trim[o['name']][end] = 30.0
    if d < 1 or d > L - 1:                                  # a T on the host's end: the host's tube stops at the T too
        pass
    LOG.append('T on %s at %.1f cm (other side %s)' % (r['name'], d, dot(right, br) < 0))

for k, r in enumerate(data['runs']):
    label = 'EVA_Rail_%02d_%s' % (k + 1, r['name'].replace(' ', ''))
    a = place_class(unreal.GrabRail, HF, label, 'Exterior/Rails')
    sp = a.get_editor_property('spline')
    sp.clear_spline_points(False)
    for p in r['pts']:
        sp.add_spline_point(V(*p), unreal.SplineCoordinateSpace.LOCAL, False)
    for i, u in enumerate(r['up']):
        sp.set_spline_point_type(i, unreal.SplinePointType.LINEAR, False)
        sp.set_up_vector_at_spline_point(i, V(*u), unreal.SplineCoordinateSpace.LOCAL, False)
    sp.update_spline()
    try:
        sp.set_editor_property('spline_has_been_edited', True)
    except Exception as e:
        LOG.append('bSplineHasBeenEdited: %s' % e)
    fits = []
    for piece, anchor, d, other in fit[r['name']]:
        f = unreal.GrabRailFitting()
        f.set_editor_property('piece', piece)
        f.set_editor_property('anchor', anchor)
        f.set_editor_property('distance_cm', d)
        f.set_editor_property('other_side', other)
        fits.append(f)
    a.set_editor_property('tube_trim_start_cm', trim[r['name']][0])
    a.set_editor_property('tube_trim_end_cm', trim[r['name']][1])
    a.set_editor_property('fittings', fits)
    LOG.append('%s: %d pts, %.1f cm, fittings %s, trim %s' % (label, sp.get_number_of_spline_points(), sp.get_spline_length(),
               [(str(x[0]).split('.')[-1], round(x[2], 1), x[3]) for x in fit[r['name']]], trim[r['name']]))

for l in LOG:
    out(l)
out('placed %d EVA_ actors' % len([a for a in eas.get_all_level_actors() if a.get_actor_label().startswith('EVA_')]))
