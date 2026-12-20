"""Earth launch E2: places Gibby Field (the E2 art layout of build_earthfield.py earthfield_previews) in the open level,
in the ground layer (tag ShipExterior_Ground, Movable), and the landing gear on EVA_ShipExt_Hull. Idempotent: it first
deletes every actor labelled E2_*. Also deletes the old home dock floor (Ground_HomePad, Dock_Platform): the gate deck
replaces it (same top height, z-fights otherwise, and the pad would bury the apron and the gear).

Frames: Blender preview (bx, by, bz) -> field frame (m): fx = bx - FX0 - 9, fy = -by, height bz; Blender yaw t -> field
yaw -t. Field frame -> world through AShipExteriorRoot (its rest transform and GroundContactPointCm), like
FieldToRestWorld. Run in the editor (bridge_runpy.sh). Prints E2 lines."""
import unreal, math, random

F = '/Game/Art/FirstPlayable/Meshes/'
MAT = '/Game/Art/FirstPlayable/Materials/'
TAG = 'ShipExterior_Ground'
FOLDER = 'EarthField'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

def log(s):
    out('E2 ' + s)

acts = eas.get_all_level_actors()
for a in acts:
    lab = a.get_actor_label()
    if lab.startswith('E2_') or lab in ('Ground_HomePad', 'Dock_Platform'):
        log('delete %s' % lab)
        eas.destroy_actor(a)
acts = eas.get_all_level_actors()
root = [a for a in acts if a.get_class().get_name() == 'ShipExteriorRoot'][0]
hull = [a for a in acts if a.get_actor_label() == 'EVA_ShipExt_Hull'][0]
RT = root.get_actor_transform()
RYAW = root.get_actor_rotation().yaw
C = root.get_editor_property('ground_contact_point_cm')

def fw(fx, fy, h=0.0):
    return RT.transform_location(unreal.Vector(C.x + fx * 100.0, C.y + fy * 100.0, C.z + h))

def mesh(n):
    m = unreal.load_asset(F + n)
    if not m:
        raise RuntimeError('missing ' + n)
    return m

def tag(a, label, extra=()):
    a.set_actor_label(label)
    a.tags = [unreal.Name(TAG)] + [unreal.Name(t) for t in extra]
    a.set_folder_path(FOLDER)

def put(label, n, fx, fy, h=0.0, fyaw=0.0, scale=(1, 1, 1), col=True, mat=None):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, fw(fx, fy, h), unreal.Rotator(0.0, 0.0, RYAW + fyaw))
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(mesh(n) if isinstance(n, str) else n)
    if mat:
        c.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if not col:
        c.set_collision_profile_name('NoCollision')
    tag(a, label)
    return a

# the grass: the walkable floor is the engine cube, 14 km, top 20 cm under the tarmac tops, its mesh hidden; the look is
# SM_Field_Hill_04 (palette greens) flattened to 15 km just under the apron (a lit swatch MI on the cube came out dark)
g = put('E2_Grass', unreal.load_asset('/Engine/BasicShapes/Cube'), 291.0, -150.0, -30.0, 0.0, (14000, 14000, 0.2), True)
g.static_mesh_component.set_editor_property('visible', False)
gl = put('E2_GrassLook', 'SM_Field_Hill_04', 291.0, -150.0, -21.0, 0.0, (6.0, 6.0, 0.0005), col=False)
for c in (gl.static_mesh_component,):
    c.set_editor_property('cast_shadow', False)
    c.set_editor_property('affect_distance_field_lighting', False)

# Gate 3 deck: pivot = deck top, middle of the ship-side edge, 12 cm aft of the hull's HF 0 (2 cm behind the door ring)
deck = put('E2_GateDeck', 'SM_Field_GateDeck', -9.12, 0.0, 220.0)
# terminal: its GateDeck socket (0,-20 m) is 14 m aft of and 2.2 m under the deck pivot; pylon on its Pylon socket
put('E2_Terminal', 'SM_Field_Terminal', -23.12, 20.0)
put('E2_Pylon', 'SM_Field_Pylon', -23.12 + 3.0, 20.0 + 37.0)
# tarmac
put('E2_Apron', 'SM_Field_Apron', 21.88, 20.0)
for i, (y0, sx) in enumerate(((-50.0, 1.0), (-150.0, 1.0), (-250.0, 0.5))):
    put('E2_TaxiwayA_%d' % (i + 1), 'SM_Field_Taxiway', 51.0, y0, 0.0, -90.0, (sx, 1, 1))
put('E2_Runway27', 'SM_Field_Runway', 731.0, -322.5)
# hold short (field (51, -270): the default route's bar), traffic from the gate side
put('E2_StopBar', 'SM_Field_StopBar', 51.0, -270.0, 0.0, -90.0, col=False)
put('E2_StopBar_SignLamps', 'SM_Field_StopBar_SignLamps', 51.0, -270.0, 0.0, -90.0, col=False)
# edge posts along taxiway A, both sides, every 25 m (all standing; E3 swaps them to _Down)
n = 0
for k, y in enumerate(range(65, 265, 25)):
    for sx in (-1, 1):
        n += 1
        put('E2_EdgePost_%02d' % n, 'SM_Field_EdgePost', 51.0 + sx * 13.0, -float(y), 0.0, -90.0 * sx, col=False)
# tower, fuel truck (dressing; the dock pump is not moved onto it)
put('E2_Tower', 'SM_Field_Tower', 181.0, 150.0)
put('E2_FuelTruck', 'SM_Field_FuelTruck', -4.0, 9.0, 0.0, -160.0)

# the taxi line: SM_Field_TaxiLine tiles as spline meshes along the code's default route (FShipTaxiRoute::MakeDefault:
# corners (-6,0) (51,0) (51,-322.5) (106,-322.5), 25 m fillets), whole tiles stretched to end at the line-up point
def route_pt(s):
    segs = [('L', (-6.0, 0.0), (26.0, 0.0)), ('A', (26.0, -25.0), 90.0, 0.0), ('L', (51.0, -25.0), (51.0, -297.5)),
            ('A', (76.0, -297.5), 180.0, 270.0), ('L', (76.0, -322.5), (106.0, -322.5))]
    for sg in segs:
        if sg[0] == 'L':
            (x0, y0), (x1, y1) = sg[1], sg[2]
            L = math.hypot(x1 - x0, y1 - y0)
            if s <= L + 1e-6:
                ux, uy = (x1 - x0) / L, (y1 - y0) / L
                return (x0 + ux * s, y0 + uy * s, ux, uy)
            s -= L
        else:
            (cx, cy), a0, a1 = sg[1], sg[2], sg[3]
            L = 25.0 * math.pi / 2
            if s <= L + 1e-6:
                a = math.radians(a0 + (a1 - a0) * s / L)
                px, py = cx + 25.0 * math.cos(a), cy + 25.0 * math.sin(a)
                sgn = 1.0 if a1 > a0 else -1.0
                return (px, py, -math.sin(a) * sgn, math.cos(a) * sgn)
            s -= L
    return None
TOTAL = 32.0 + 272.5 + 30.0 + 2 * 25.0 * math.pi / 2
NT = int(round(TOTAL / 30.0))
TL = TOTAL / NT
tile = mesh('SM_Field_TaxiLine')
for i in range(NT):
    p0, p1 = route_pt(i * TL), route_pt(min((i + 1) * TL, TOTAL - 1e-4))
    a = eas.spawn_actor_from_class(unreal.SplineMeshActor, fw(0, 0, 0), unreal.Rotator(0.0, 0.0, RYAW))
    c = a.get_component_by_class(unreal.SplineMeshComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(tile)
    c.set_editor_property('spline_boundary_min', 0.0)
    c.set_editor_property('spline_boundary_max', 3000.0)
    c.set_collision_profile_name('NoCollision')
    T = TL * 100.0
    c.set_start_and_end(unreal.Vector(p0[0] * 100, p0[1] * 100, 0), unreal.Vector(p0[2] * T, p0[3] * T, 0),
                        unreal.Vector(p1[0] * 100, p1[1] * 100, 0), unreal.Vector(p1[2] * T, p1[3] * T, 0), True)
    tag(a, 'E2_TaxiLine_%02d' % (i + 1))
log('taxi line: %d tiles of %.2f m, %.1f m in all, ends at (%.1f, %.1f)' % (NT, TL, TOTAL, route_pt(TOTAL - 1e-4)[0], route_pt(TOTAL - 1e-4)[1]))

# trees (two ISMs on one actor) and hills: the preview's own random sequence (random.Random(7), same draws)
FX0, X0 = -20000.0, -20000.0
rnd = random.Random(7)
xa, y_apr = X0 + 60.0, 50.0
yr = y_apr + 250.0 + 22.5
ax0 = X0 - 0.12 - 14.0
def free(x, y):
    if abs(y - yr) < 90 and xa - 200 < x < xa - 120 + 1600.0 + 120:
        return False
    if ax0 - 40 < x < ax0 + 130 and -110 < y < y_apr + 280:
        return False
    if X0 - 1150 < x < X0 - 250 and -1150 < y < -450:
        return False
    return True
trees = {'SM_Tree_Fir': [], 'SM_Tree_Lollipop': []}
cx, cy = X0 + 400.0, 120.0
for i in range(520):
    a_ = rnd.random() * 2 * math.pi
    r_ = 450 + rnd.random() * 1100
    x, y = cx + r_ * math.cos(a_), cy + r_ * math.sin(a_)
    if free(x, y):
        sc_ = 0.8 + rnd.random() * 0.9
        nm = 'SM_Tree_Fir' if rnd.random() < 0.45 else 'SM_Tree_Lollipop'
        trees[nm].append((x, y, rnd.random() * 360, sc_))
for ccx, ccy, nn in ((ax0 - 60, -40, 40), (X0 + 230, -200, 30), (ax0 - 40, 60, 25)):
    for i in range(nn):
        x, y = ccx + (rnd.random() - 0.5) * 70, ccy + (rnd.random() - 0.5) * 70
        nm = 'SM_Tree_Fir' if rnd.random() < 0.5 else 'SM_Tree_Lollipop'
        trees[nm].append((x, y, rnd.random() * 360, 0.8 + rnd.random() * 0.5))
hills = []
for i in range(18):
    a_ = i / 18 * 2 * math.pi + rnd.random() * 0.3
    r_ = 2600 + rnd.random() * 1800
    k = 1 + i % 4
    hills.append(('SM_Field_Hill_%02d' % k, cx + r_ * math.cos(a_), cy + r_ * math.sin(a_), rnd.random() * 360, 0.8 + rnd.random() * 0.6))
def bf(x, y):
    return x - FX0 - 9.0, -y
# trees: one actor, an ISM per mesh, instances in the actor's frame = the field frame at the contact point
ta = eas.spawn_actor_from_class(unreal.StaticMeshActor, fw(0, 0, 0), unreal.Rotator(0.0, 0.0, RYAW))
ta.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
ta.static_mesh_component.set_collision_profile_name('NoCollision')
tag(ta, 'E2_Trees')
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
handles = sds.k2_gather_subobject_data_for_instance(ta)
rooth = handles[0]
ntrees = 0
for nm, lst in trees.items():
    h, fail = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=rooth, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None))
    sds.rename_subobject(h, unreal.Text('ISM_' + nm[3:]))
    ism = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
    ism.set_mobility(unreal.ComponentMobility.MOVABLE)
    ism.set_static_mesh(mesh(nm))
    ism.set_collision_profile_name('NoCollision')
    for x, y, yw, sc in lst:
        fx, fy = bf(x, y)
        ism.add_instance(unreal.Transform(unreal.Vector(fx * 100, fy * 100, 0), unreal.Rotator(0, 0, -yw), unreal.Vector(sc, sc, sc)), False)
        ntrees += 1
    log('%s: %d instances' % (nm, len(lst)))
for i, (nm, x, y, yw, sc) in enumerate(hills):
    fx, fy = bf(x, y)
    put('E2_Hill_%02d' % (i + 1), nm, fx, fy, 0.0, -yw, (sc, sc, sc), col=False)

# landing gear on the hull (HF cm; README hinges), wheels on the axle sockets
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('E2G_'):
        eas.destroy_actor(a)
def gear(label, n, loc, scale=(1, 1, 1), parent=None, socket=''):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, hull.get_actor_location(), hull.get_actor_rotation())
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(mesh(n))
    c.set_collision_profile_name('NoCollision')
    a.set_actor_label(label)
    a.set_folder_path('ShipGear')
    a.attach_to_actor(parent or hull, socket, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, False)
    a.set_actor_relative_location(unreal.Vector(*loc), False, False)
    a.set_actor_relative_scale3d(unreal.Vector(*scale))
    return a
nose = gear('E2G_GearNose', 'SM_ShipExt_GearNose', (1900, 0, -58))
for s in ('Axle_L', 'Axle_R'):
    gear('E2G_NoseWheel_' + s[-1], 'SM_ShipExt_GearWheel', (0, 0, 0), (0.778, 1, 0.778), nose, s)
for side, y, sy in (('Port', -195, 1), ('Stbd', 195, -1)):
    m = gear('E2G_GearMain_' + side, 'SM_ShipExt_GearMain', (900, y, -38), (1, sy, 1))
    for s in ('Axle_Fwd', 'Axle_Aft'):
        w = 'SM_ShipExt_GearWheel_Whitewall' if (side == 'Port' and s == 'Axle_Aft') else 'SM_ShipExt_GearWheel'
        gear('E2G_MainWheel_%s_%s' % (side, s[5:]), w, (0, 0, 0), (1, 1, 1), m, s)
log('done: deck at %s, trees %d, hills %d' % (deck.get_actor_location(), ntrees, len(hills)))
