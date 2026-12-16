# Builds the stage 4 depot berth into /Game/Maps/Test/Lvl_CargoRun (editor-operator). Re-runnable: removes its own
# actors (label prefix "AR_") first. The berth stands where the home dock stands, outside the cargo door: door in the
# bulkhead at y -400 (outer face), hold floor z 35, ship hull x +-200. Berth deck x +-400, y -400..600, top z 35.
# Every depot actor is tagged ShipExterior_Depot (hidden with no collision until docked) and sits in folder "Depot".
import math
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
MAP = '/Game/Maps/Test/Lvl_CargoRun'
if ues.get_editor_world().get_path_name().split('.')[0] != MAP:
    les.load_level(MAP)
L = []
TAG = 'ShipExterior_Depot'
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r=0): return unreal.Rotator(roll=r, pitch=p, yaw=y)
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('AR_'):
        eas.destroy_actor(a)
mi = lambda n: unreal.load_asset('/Game/Arrival/' + n)
TEAL, ORANGE, PAD = mi('MI_Depot_Teal'), mi('MI_Depot_Orange'), mi('MI_Depot_PadHiVis')
CUBE = '/Engine/BasicShapes/Cube'

def tagit(a, label):
    a.set_actor_label('AR_' + label); a.set_folder_path('Depot')
    a.set_editor_property('tags', [TAG])
    return a
def spawn(c, label, loc, rot=R(0, 0)):
    return tagit(eas.spawn_actor_from_class(c, loc, rot), label)
def box(label, ctr, size, mat, collide=True, path=CUBE, rot=R(0, 0)):
    """Engine cube centred at ctr with size in cm."""
    a = spawn(unreal.StaticMeshActor, label, ctr, rot)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(path))
    a.set_actor_scale3d(V(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if mat: c.set_material(0, mat)
    if not collide:   # a profile, not set_collision_enabled: the BlockAll preset comes back on load (the starfield sphere then expelled crates and trapped pawns)
        c.set_collision_profile_name('NoCollision')
    return a
def text(label, loc, rot, s, size, color):
    a = spawn(unreal.TextRenderActor, label, loc, rot)
    t = a.text_render
    t.set_editor_property('text', s); t.set_editor_property('world_size', size)
    t.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
    t.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    t.set_editor_property('text_render_color', color)
    return a

# --- berth deck (20 cm slab, top flush with the hold floor / door sill at z 35)
box('Berth_Deck', V(0, 100, 25), (800, 1000, 20), TEAL)
# --- railings: solid 1 m panels on every open side (nothing slides under), 10 cm thick, orange
RH, RZ = 100.0, 35 + 50.0
box('Rail_Left', V(-405, 100, RZ), (10, 1000, RH), ORANGE)
box('Rail_Right', V(405, 100, RZ), (10, 1000, RH), ORANGE)
box('Rail_Far', V(0, 605, RZ), (820, 10, RH), ORANGE)
box('Rail_HullL', V(-305, -395, RZ), (200, 10, RH), ORANGE)    # along the hull face beside the door, x -405..-205
box('Rail_HullR', V(305, -395, RZ), (200, 10, RH), ORANGE)
# --- DELIVERIES pad and the zone over it: 4 x 4 m, centre 7 m from the door, box bottom on the pad floor
PAD_C = V(0, 300, 35)
box('Pad_Paint', V(PAD_C.x, PAD_C.y, 35.3), (400, 400, 0.5), PAD, collide=False)
zone = spawn(unreal.DeliveryZone, 'DeliveryZone', V(PAD_C.x, PAD_C.y, 35 + 150))
zone.get_editor_property('ZoneBox').set_box_extent(V(200, 200, 150))
text('Pad_Label', V(0, 160, 36.5), R(90, -90), 'DELIVERIES', 45, unreal.Color(r=20, g=20, b=24, a=255))
# --- depot desk beside the pad with the SIGN FOR DELIVERY button on top (~1.1 m), label on the desk front
DESK = V(320, 300, 0)
box('Desk', V(DESK.x, DESK.y, 35 + 52.5), (70, 140, 105), TEAL)              # top at z 140
btn = spawn(unreal.load_class(None, '/Game/Arrival/BP_DeliverySignButton.BP_DeliverySignButton_C'), 'SignButton', V(DESK.x, DESK.y, 140), R(0, 0))
btn.set_actor_scale3d(V(1.6, 1.6, 1.6))
text('SignButton_Label', V(DESK.x - 36, DESK.y, 110), R(0, 180), 'SIGN FOR\nDELIVERY', 14, unreal.Color(r=255, g=230, b=160, a=255))
# --- depot clock (kit mesh, mirrored on import: yaw 180 faces -Y) against the left rail beside the pad, facing the berth (+X)
clk = spawn(unreal.StaticMeshActor, 'Depot_Clock', V(-370, 300, 35), R(0, -90))
clk.static_mesh_component.set_static_mesh(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Dock_Clock'))
# --- company sign over the far rail, facing the cargo door (-Y)
box('Sign_Board', V(0, 612, 265), (640, 6, 130), TEAL)
text('Sign_Title', V(0, 606, 290), R(0, -90), "GIBBY'S ORBITAL DEPOT", 48, unreal.Color(r=255, g=150, b=30, a=255))
text('Sign_Sub', V(0, 606, 230), R(0, -90), 'DELIVERIES  -  SLOT RENTED BY THE MINUTE', 20, unreal.Color(r=240, g=235, b=220, a=255))
# --- outer door button for the depot side (the home dock's one is tagged ShipExterior_Dock and hides after lift-off)
door = next(a for a in eas.get_all_level_actors() if a.get_actor_label() == 'PF_HoldDoor')
db = spawn(unreal.load_class(None, '/Game/Preflight/BP_DoorButton.BP_DoorButton_C'), 'DoorButton_Outside_Depot', V(-130, -400, 160),
           unreal.MathLibrary.make_rot_from_zx(V(0, 1, 0), V(0, 0, -1)))
db.set_editor_property('Door', door)
# --- stars around the depot too (it is an orbital depot); same sphere as the space backdrop, no collision
star = box('Depot_Starfield', V(0, -1000, 200), (10000, 10000, 10000), unreal.load_asset('/Game/Preflight/M_Starfield'), collide=False, path='/Engine/BasicShapes/Sphere')
star.static_mesh_component.set_editor_property('cast_shadow', False)

for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('AR_'):
        o, e = a.get_actor_bounds(False)
        r = a.get_actor_rotation()
        L.append('%s loc %.0f %.0f %.0f rot p%.0f y%.0f | ctr %.0f %.0f %.0f ext %.0f %.0f %.0f tags %s' % (a.get_actor_label(), a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z, r.pitch, r.yaw, o.x, o.y, o.z, e.x, e.y, e.z, [str(t) for t in a.tags]))
zb = zone.get_editor_property('ZoneBox')
L.append('zone box world %s ext %s (bottom z %.0f)' % (zb.get_world_location(), zb.get_unscaled_box_extent(), zb.get_world_location().z - zb.get_unscaled_box_extent().z))
iv = next(a for a in eas.get_all_level_actors() if a.get_actor_label() == 'PF_ShipInteriorVolume')
dt = iv.get_editor_property('DockingBrakeTuning')
L.append('docking brake (placed): ' + ' '.join('%s=%s' % (n, dt.get_editor_property(n)) for n in ('PushDirection', 'DurationSeconds', 'RampUpSeconds', 'RampDownSeconds', 'AftAccelG', 'AftMaxSpeedCmS', 'JoltSpeedCmS', 'JoltIntervalMinSeconds', 'JoltIntervalMaxSeconds', 'JoltHopRatio', 'CameraShakeScale', 'ImpactSpeedScale', 'FloorGripRelief', 'AngularDamping', 'MaxAngularSpeedDegS', 'Intensity', 'JoltAftRatio')))
cdt = unreal.get_default_object(unreal.ShipInteriorVolume).get_editor_property('DockingBrakeTuning')
L.append('docking brake (CDO):    ' + ' '.join('%s=%s' % (n, cdt.get_editor_property(n)) for n in ('PushDirection', 'DurationSeconds', 'RampUpSeconds', 'RampDownSeconds', 'AftAccelG', 'AftMaxSpeedCmS', 'JoltSpeedCmS', 'JoltIntervalMinSeconds', 'JoltIntervalMaxSeconds', 'JoltHopRatio', 'CameraShakeScale', 'ImpactSpeedScale', 'FloorGripRelief', 'AngularDamping', 'MaxAngularSpeedDegS', 'Intensity', 'JoltAftRatio')))
for n in ('KickAllCameraJolt', 'KickImpactSpeedScale'):
    try:
        L.append('%s placed %s cdo %s' % (n, iv.get_editor_property(n), unreal.get_default_object(unreal.ShipInteriorVolume).get_editor_property(n)))
    except Exception as ex:
        L.append('%s: %s' % (n, ex))
w = ues.get_editor_world()
ok = les.save_current_level()
L.append('saved map %s: %s' % (MAP, ok))
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ('AR_Depot_Starfield', 'AR_Pad_Paint', 'PF_Starfield'):
        c = a.static_mesh_component
        L.append('%s collision %s profile %s' % (a.get_actor_label(), c.get_collision_enabled(), c.get_collision_profile_name()))
out('AR_LEVEL\n' + '\n'.join(L))
