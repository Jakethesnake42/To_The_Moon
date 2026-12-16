# Builds the stage 3 additions into /Game/Maps/Test/Lvl_CargoRun (editor-operator). Re-runnable: removes its own
# actors (label prefix "PF_") first. Layout: dock at +Y, cargo door in the bulkhead at y -400, nose at y -1600,
# hold floor z 35, inner walls x +-200, bulkhead inner face y -415 / outer face y -400.
import math
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
MAP = '/Game/Maps/Test/Lvl_CargoRun'
if ues.get_editor_world().get_path_name().split('.')[0] != MAP:
    les.load_level(MAP)
L = []
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r=0): return unreal.Rotator(roll=r, pitch=p, yaw=y)
def wall(n, down=(0, 0, -1)):
    """Rotation for a control whose +Z points out of a surface with normal n and whose +X points 'down'."""
    return unreal.MathLibrary.make_rot_from_zx(V(*n), V(*down))
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('PF_'):
        eas.destroy_actor(a)

def cls(name): return unreal.load_class(None, '/Game/Preflight/%s.%s_C' % (name, name))
def spawn(c, label, loc, rot=R(0, 0)):
    a = eas.spawn_actor_from_class(c, loc, rot)
    a.set_actor_label('PF_' + label)
    a.set_folder_path('Preflight')
    return a
def smesh(label, path, loc, rot=R(0, 0), scale=None, mat=None, collide=True):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    a.set_actor_label('PF_' + label); a.set_folder_path('Preflight')
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(path))
    if scale: a.set_actor_scale3d(scale)
    if mat: c.set_material(0, mat)
    if not collide: c.set_collision_profile_name('NoCollision')   # a profile: set_collision_enabled does not survive the BlockAll preset on load
    return a

# --- ship interior volume: hold + cockpit, +X (aft) toward the cargo door (+Y)
vol = spawn(unreal.ShipInteriorVolume, 'ShipInteriorVolume', V(0, -1000, 210), R(0, 90))
vol.get_editor_property('Box').set_box_extent(V(600, 205, 175))

# --- cargo door in the dock bulkhead opening (leaf shut position), opens toward -X
door = spawn(cls('BP_HoldDoor'), 'HoldDoor', V(0, -407.5, 35), R(0, -90))
IN, OUT = (0, -1, 0), (0, 1, 0)
b_in = spawn(cls('BP_DoorButton'), 'DoorButton_Inside', V(-122, -415, 160), wall(IN))
b_out = spawn(cls('BP_DoorButton'), 'DoorButton_Outside', V(-130, -400, 160), wall(OUT))
latch = spawn(cls('BP_DoorLatch'), 'DoorLatch', V(-170, -415, 160), wall(IN))
for c in (b_in, b_out, latch):
    c.set_editor_property('Door', door)

# --- tie-down points at the D-rings (rings at x +-80, every 1 m from y -450); 3 per side, 3 m apart, clear of the door
for i, y in enumerate((-650, -950, -1250)):
    for s, x in (('L', -80), ('R', 80)):
        spawn(cls('BP_TieDownPoint'), 'TieDown_%s%d' % (s, i + 1), V(x, y, 35))

# --- cart bay (right wall, toward the nose), painted bay, cart just inside the door
mi = unreal.load_asset('/Game/Preflight/MI_StrapHiVis')
BAY = V(140, -1400, 35)
paint = smesh('CartBay_Paint', '/Engine/BasicShapes/Cube', V(BAY.x, BAY.y, 35.2), scale=V(0.95, 1.4, 0.004), mat=mi, collide=False)
bay = spawn(cls('BP_CartBay'), 'CartBay', V(199, -1235, 150), wall((-1, 0, 0)))   # between portholes (y -1100 / -1300)
bb = bay.get_editor_property('BayBox')
bb.set_world_location_and_rotation(V(BAY.x, BAY.y, 35 + 45), R(0, 90), False, False)   # box X = cart's long axis (PreflightAllDone puts the cart in with the box rotation)
bb.set_box_extent(V(75, 50, 45))
cart = spawn(cls('BP_HoldCart'), 'HoldCart', V(0, -560, 36), R(0, 90))
bay.set_editor_property('Cart', cart)

# --- cockpit nook: console facing the nose, pilot on the +Y side; gyro and key on the sloped panel
CX, CY = -40.0, -1480.0
cons = smesh('Cockpit_Console', '/Game/Art/FirstPlayable/Meshes/SM_Cockpit_Console', V(CX, CY, 35), R(0, -90))
# Its one UCX box covers the sloped panel, so traces to the panel controls hit the console: let Visibility through
cons.static_mesh_component.set_collision_profile_name('InvisibleWall')   # blocks everything but Visibility
SA = math.atan2(0.45, 0.55)
SDIR, SN = (math.cos(SA), math.sin(SA)), (-math.sin(SA), math.cos(SA))
def panel(s, ly, lift=0.03):
    """Console-local slope point (kit math, metres) -> world cm; ly in UE local cm (+ = world +X)."""
    px = -0.4 + SDIR[0] * s + SN[0] * lift; pz = 0.8 + SDIR[1] * s + SN[1] * lift
    return V(CX + ly, CY - px * 100, 35 + pz * 100)
N_P = (0, SN[0] * -1, SN[1])          # panel normal in world: local (-sin, 0, cos) -> world (0, sin, cos)
DOWN_P = (0, SDIR[0], -SDIR[1])       # down-slope in world: local (-cos, 0, -sin) -> world (0, cos, -sin)
gyro = spawn(cls('BP_GyroToggle'), 'GyroToggle', panel(0.35, 35), wall(N_P, DOWN_P))
key = spawn(cls('BP_LaunchKey'), 'LaunchKey', panel(0.16, -12), wall(N_P, DOWN_P))

# --- fuel port on the hull outside, right of the door at 1.5 m; nozzle plugged at the socket
port = spawn(cls('BP_FuelPort'), 'FuelPort', V(120, -400, 185), R(0, 90))
sock = port.get_editor_property('NozzleSocket')
plug = unreal.MathLibrary.compose_rotators(port.get_editor_property('NozzlePlugRotation'), sock.get_world_rotation())   # socket * plug rotation, as the C++ does
noz = spawn(cls('BP_FuelNozzle'), 'FuelNozzle', sock.get_world_location(), plug)
port.set_editor_property('Nozzle', noz)

# --- check buttons beside their items
CB = cls('BP_CheckButton')
I = unreal.PreflightItem
for item, label, loc, rot in (
        (I.DOOR, 'Check_Door', V(-147, -415, 115), wall(IN)),
        (I.STRAPS, 'Check_Straps', V(-199, -950, 150), wall((1, 0, 0))),
        (I.CART_CLAMP, 'Check_Cart', V(199, -1180, 150), wall((-1, 0, 0))),
        (I.GYRO, 'Check_Gyro', panel(0.2, -40), wall(N_P, DOWN_P)),
        (I.FUEL_HOSE, 'Check_Hose', V(175, -400, 185), wall(OUT))):
    b = spawn(CB, label, loc, rot)
    b.set_editor_property('Item', item)


# --- stage 3d: launch sequence scenery
# Shake tuning on the interior volume stays at the C++ defaults (a fresh spawn has no overrides); log it to prove it
st = vol.get_editor_property('LaunchShakeTuning')
L.append('launch shake: grip %.2f aftmax %.0f hop %.2f jolt %.0f angdamp %.1f maxang %.0f' % tuple(st.get_editor_property(n) for n in ('FloorGripRelief', 'AftMaxSpeedCmS', 'JoltHopRatio', 'JoltSpeedCmS', 'AngularDamping', 'MaxAngularSpeedDegS')))
# Exterior volume just outside the cargo door: +X (arrow) points away from the ship (+Y), OverboardBox inner face on the
# bulkhead's outer face (y -400), 3 m deep; the fitted pawn wall sits on that face
ext = spawn(unreal.ShipExteriorVolume, 'ShipExteriorVolume', V(0, -250, 185), R(0, 90))
ext.get_editor_property('OverboardBox').set_box_extent(V(150, 150, 150))
ext.set_editor_property('Door', door)
# Where players left outside at lift-off (and late joiners in flight) appear: by the cockpit, 1 m up, facing aft (+Y)
cq = spawn(unreal.TargetPoint, 'CrewQuarters', V(-60, -1390, 135), R(0, 90))
cq.set_editor_property('tags', ['CrewQuarters'])
# Starfield backdrop: a 50 m sphere round the ship, unlit stars, shown only in space (no collision, no shadow)
star = smesh('Starfield', '/Engine/BasicShapes/Sphere', V(0, -1000, 200), scale=V(100, 100, 100), mat=unreal.load_asset('/Game/Preflight/M_Starfield'), collide=False)
star.static_mesh_component.set_editor_property('cast_shadow', False)
star.set_editor_property('tags', ['ShipExterior_Space'])
# Dock scenery hidden in space: dock deck (with its gantry), clock, ground pad, height fog, outer door button. Never the ship parts.
DOCK = ('Dock_Platform', 'Dock_Clock', 'Ground_HomePad', 'ExponentialHeightFog', 'PF_DoorButton_Outside')   # height fog tints the starfield blue
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    tags = [str(t) for t in a.tags]
    want = lab in DOCK
    if want != ('ShipExterior_Dock' in tags):
        tags = [t for t in tags if t != 'ShipExterior_Dock'] + (['ShipExterior_Dock'] if want else [])
        a.set_editor_property('tags', tags)
    if want or 'ShipExterior_Space' in tags or 'CrewQuarters' in tags:
        L.append('tagged %s %s' % (lab, tags))

for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('PF_'):
        o, e = a.get_actor_bounds(False)
        r = a.get_actor_rotation()
        L.append('%s loc %.0f %.0f %.0f rot p%.0f y%.0f r%.0f | ctr %.0f %.0f %.0f ext %.0f %.0f %.0f' % (a.get_actor_label(), a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z, r.pitch, r.yaw, r.roll, o.x, o.y, o.z, e.x, e.y, e.z))
L.append('baybox world %s ext %s' % (bb.get_world_location(), bb.get_unscaled_box_extent()))
L.append('nozzle at %s rot %s' % (noz.get_actor_location(), noz.get_actor_rotation()))
L.append('world %s' % ues.get_editor_world().get_path_name())
out('LEVEL\n' + '\n'.join(L))
