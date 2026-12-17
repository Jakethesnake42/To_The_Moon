"""F3 level wiring (editor, not PIE): the damage-zone actors and the Hull Status Board in the open level
(Lvl_CargoRun / Lvl_PassengerRun). Run through bridge_runpy.sh. Idempotent: deletes DZ_* actors and re-places them.
Positions: Docs/Art/DamageZones_Brief.md placement table; the engine bay keeps the brief's spot (+150, -415, 35) and the
launch ReadyButton moves off the aft bulkhead onto the starboard hull wall beside it (the only clear way, see
Art/FirstPlayable/README.md "Placement and test")."""
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
LVL = world.get_name()
Z = unreal.ShipDamageZone


def actors():
    return unreal.EditorLevelLibrary.get_all_level_actors()


def by_label(lab):
    for a in actors():
        if a.get_actor_label() == lab:
            return a
    return None


def rot(yaw):
    return unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)


for a in list(actors()):
    if a.get_actor_label().startswith('DZ_'):
        eas.destroy_actor(a)


def wall(label, zone, loc, yaw):
    a = eas.spawn_actor_from_class(unreal.ShipWallZoneActor, unreal.Vector(*loc), rot(yaw))
    a.set_actor_label(label)
    a.set_editor_property('zone', zone)
    return a


wall('DZ_CabinPort', Z.CABIN_PORT, (-200, -1100, 35), 90)
wall('DZ_CabinStarboard', Z.CABIN_STARBOARD, (200, -1100, 35), -90)
hold = wall('DZ_Hold', Z.CARGO_HOLD, (-200, -700, 35), 90)
if LVL == 'Lvl_CargoRun':
    hold.set_editor_property('use_popped_tie_down', True)

# Engine bay: the brief's spot, panel on the cabin side (local -X toward the nose = yaw +90)
eb = eas.spawn_actor_from_class(unreal.ShipEngineBayZoneActor, unreal.Vector(150, -415, 35), rot(90))
eb.set_actor_label('DZ_EngineBay')

# The launch ready button was at (130, -415.5, 145) on the bulkhead, in the middle of the panel: move it onto the
# starboard hull wall just forward of the bulkhead (same height, faces -X into the hold, clear of the bay -500 porthole)
rb = by_label('ReadyButton')
if rb:
    l = rb.get_actor_location()
    if abs(l.x - 130) < 1 and abs(l.y + 415.5) < 1:
        rb.set_actor_location_and_rotation(unreal.Vector(200.0, -445.0, 145.0), rot(-90), False, False)
        out('moved ReadyButton to (200, -445, 145) yaw -90')
    else:
        out('ReadyButton already at (%.1f, %.1f, %.1f)' % (l.x, l.y, l.z))

bulk = by_label('FD_NoseBulkhead')
nose = eas.spawn_actor_from_class(unreal.ShipNoseZoneActor, unreal.Vector(0, -1550, 35), rot(-90))
nose.set_actor_label('DZ_Nose')
nose.set_editor_property('mount_actor', bulk)
nose.call_method('SnapToMount')
board = eas.spawn_actor_from_class(unreal.HullStatusBoard, unreal.Vector(0, -1550, 250), rot(-90))
board.set_actor_label('DZ_HullBoard')
board.set_editor_property('mount_actor', bulk)
board.call_method('SnapToMount')

for a in actors():
    if a.get_actor_label().startswith('DZ_') or a.get_actor_label() == 'ReadyButton':
        l = a.get_actor_location(); r = a.get_actor_rotation()
        out('%s %s loc(%.1f,%.1f,%.1f) rot(P%.1f Y%.1f R%.1f)' % (LVL, a.get_actor_label(), l.x, l.y, l.z, r.pitch, r.yaw, r.roll))
