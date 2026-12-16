"""F1 level wiring (editor, not PIE): flight deck + exterior root in the open level (Lvl_CargoRun / Lvl_PassengerRun).
Run through the bridge (bridge_runpy.sh). Idempotent: deletes what it placed before (labels FD_* / NAV_* / F1_*) and
re-places. Deck frame: console pivot at DECK_ORIGIN, X toward the nose (world -Y in both test levels)."""
import unreal

EAS = unreal.EditorActorSubsystem
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ML = unreal.MathLibrary
world = unreal.EditorLevelLibrary.get_editor_world()
LVL = world.get_name()

FLOOR_Z = 35.0
NOSE_WALL_Y = -1600.0          # cabin face of the nose wall (old Hold_Bulkhead_Far)
DECK_YAW = -90.0               # deck +X = world -Y
DECK = unreal.Transform(unreal.Vector(0.0, NOSE_WALL_Y + 50.0, FLOOR_Z), unreal.Rotator(roll=0, pitch=0, yaw=DECK_YAW), unreal.Vector(1, 1, 1))
STAR_CENTRE = unreal.Vector(0.0, -1000.0, 200.0)

def mesh(n):
    return unreal.load_asset('/Game/Art/FirstPlayable/Meshes/' + n)

def actors():
    return unreal.EditorLevelLibrary.get_all_level_actors()

def by_label(lab):
    for a in actors():
        if a.get_actor_label() == lab:
            return a
    return None

def local_to_world(v):
    return ML.transform_location(DECK, v)

def deck_rot(local_rot):
    return ML.compose_rotators(local_rot, DECK.rotation.rotator())

def set_tags(a, tags):
    a.set_editor_property('tags', [unreal.Name(t) for t in tags])

def spawn_sm(label, sm, loc, rot, scale=None, coll=None, movable=False):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    a.set_actor_label(label)
    c = a.static_mesh_component
    if movable:
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(sm)
    if scale:
        a.set_actor_scale3d(scale)
    if coll:
        c.set_collision_profile_name(coll)
    return a

# ---- clean previous runs ----
for a in list(actors()):
    lab = a.get_actor_label()
    if lab.startswith('FD_') or lab.startswith('NAV_') or lab.startswith('F1_'):
        eas.destroy_actor(a)

# ---- remove the old deck pieces ----
for lab in ('PF_Cockpit_Console', 'Hold_Bulkhead_Far', 'Hold_DoorLeaf_Far'):
    a = by_label(lab)
    if a:
        out('removed %s' % lab)
        eas.destroy_actor(a)

# ---- console, seat, AUTO ----
console = eas.spawn_actor_from_class(unreal.FlightDeckConsole, DECK.translation, DECK.rotation.rotator())
console.set_actor_label('FD_Console')
seat = eas.spawn_actor_from_class(unreal.PilotSeat, local_to_world(unreal.Vector(-108, 0, 0)), DECK.rotation.rotator())
seat.set_actor_label('FD_PilotSeat')
auto = eas.spawn_actor_from_class(unreal.AutopilotButton, local_to_world(unreal.Vector(-24, -34, 68)), DECK.rotation.rotator())
auto.set_actor_label('FD_AutoButton')
console.set_editor_property('linked_pilot_seat', seat)
console.set_editor_property('linked_auto_button', auto)
console.snap_linked_actors()
for a in (seat, auto):
    l = a.get_actor_location(); r = a.get_actor_rotation()
    out('snapped %s loc(%.1f,%.1f,%.1f) rot(P%.1f Y%.1f R%.1f)' % (a.get_actor_label(), l.x, l.y, l.z, r.pitch, r.yaw, r.roll))

# ---- reused left-wing controls on their sockets ----
def to_socket(lab, sock):
    a = by_label(lab)
    if not a:
        out('missing %s (not in this level)' % lab)
        return
    t = console.get_deck_socket_transform(sock)
    a.set_actor_location_and_rotation(t.translation, t.rotation.rotator(), False, False)
    l = a.get_actor_location(); r = a.get_actor_rotation()
    out('moved %s -> %s loc(%.1f,%.1f,%.1f) rot(P%.1f Y%.1f R%.1f)' % (lab, sock, l.x, l.y, l.z, r.pitch, r.yaw, r.roll))

to_socket('PF_LaunchKey', 'LaunchKey')
to_socket('PF_GyroToggle', 'GyroToggle')
to_socket('PX_SeatBeltSwitch', 'SeatBeltPlate')

# Gyro check button: knee face under the gyro toggle (+Z out of the knee face, +X down so BP_CheckButton's label sits
# below the button), clear of the slope controls
chk = by_label('PF_Check_Gyro')
if chk:
    loc = local_to_world(unreal.Vector(-41.2, -72.0, 40.0))
    out_n = ML.quat_rotate_vector(DECK.rotation, unreal.Vector(-1, 0, 0))
    rot = ML.make_rot_from_zx(out_n, unreal.Vector(0, 0, -1))
    chk.set_actor_location_and_rotation(loc, rot, False, False)
    out('moved PF_Check_Gyro loc(%.1f,%.1f,%.1f) rot(P%.1f Y%.1f R%.1f)' % (loc.x, loc.y, loc.z, rot.pitch, rot.yaw, rot.roll))

# ---- nose wall, glass, reticle ----
bulk = spawn_sm('FD_NoseBulkhead', mesh('SM_FlightDeck_NoseBulkhead'), local_to_world(unreal.Vector(50, 0, 0)), DECK.rotation.rotator())
bc = bulk.static_mesh_component
gt = bc.get_socket_transform('Glass', unreal.RelativeTransformSpace.RTS_WORLD)
glass = spawn_sm('FD_WindshieldGlass', mesh('SM_FlightDeck_WindshieldGlass'), gt.translation, gt.rotation.rotator(), coll='NoCollision')
glass.static_mesh_component.set_cast_shadow(False)
rt = bc.get_socket_transform('Reticle', unreal.RelativeTransformSpace.RTS_WORLD)
ret = spawn_sm('FD_DockReticle', mesh('SM_FlightDeck_DockReticle'), rt.translation, rt.rotation.rotator(), coll='NoCollision')
ret.set_actor_hidden_in_game(True)
ret.set_is_temporarily_hidden_in_editor(True)
try:
    ret.set_editor_property('hidden', True)
except Exception as e:
    out('hidden prop: %s' % e)

# ---- props that stood where the console is now ----
for lab, loc in (('PX_Dawdle_CockpitDoor', unreal.Vector(125, -1465, 125)), ('PF_CrewQuarters', unreal.Vector(-90, -1335, 135))):
    a = by_label(lab)
    if a:
        a.set_actor_location(loc, False, False)
        out('moved %s -> (%.0f,%.0f,%.0f)' % (lab, loc.x, loc.y, loc.z))

# ---- exterior ----
root = eas.spawn_actor_from_class(unreal.ShipExteriorRoot, STAR_CENTRE, unreal.Rotator(roll=0, pitch=0, yaw=-90))
root.set_actor_label('NAV_ExteriorRoot')

star = by_label('PF_Starfield')
sc = star.static_mesh_component
sc.set_mobility(unreal.ComponentMobility.MOVABLE)
sc.set_collision_profile_name('NoCollision')
star.set_actor_enable_collision(False)   # ShipExteriorRoot checks the actor-level switch
tags = [str(t) for t in star.tags]
for t in ('ShipExterior_Space', 'ShipExterior_Far'):
    if t not in tags:
        tags.append(t)
set_tags(star, tags)

planet = spawn_sm('NAV_Planet', unreal.load_asset('/Engine/BasicShapes/Sphere'), unreal.Vector(-1200, -3500, -1800),
                  unreal.Rotator(0, 0, 0), unreal.Vector(12, 12, 12), coll='NoCollision', movable=True)
planet.static_mesh_component.set_material(0, unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Pax_Regolith'))
planet.static_mesh_component.set_cast_shadow(False)
set_tags(planet, ['ShipExterior_Space', 'ShipExterior_Far'])
planet.set_actor_enable_collision(False)

station = spawn_sm('NAV_DepotStation', unreal.load_asset('/Engine/BasicShapes/Cube'), unreal.Vector(1200, -4000, 200),
                   unreal.Rotator(0, 0, 0), unreal.Vector(8, 8, 4), coll='NoCollision', movable=True)
station.static_mesh_component.set_material(0, unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Pax_StationPanel'))
station.static_mesh_component.set_cast_shadow(False)
set_tags(station, ['ShipExterior_Space', 'ShipExterior_Destination'])
station.set_actor_enable_collision(False)

out('F1 placed in %s' % LVL)
