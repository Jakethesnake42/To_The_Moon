# Stage 14d: place the three oversize BPs by the bag drop in Lvl_PassengerRun (rerunnable: moves existing ones), check
# no overlaps with other actors, save the level.
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
SPOTS = {'Tuba': (345, 150, 90), 'Clock': (-290, 330, 180), 'Canoe': (-357, -230, 90)}   # on the depot deck (its collision ends at y 400)
acts = eas.get_all_level_actors()
for key, (x, y, yaw) in SPOTS.items():
    label = 'Oversize_O-01_%s' % key
    a = [b for b in acts if b.get_actor_label() == label]
    if a:
        a = a[0]
    else:
        cls = unreal.load_asset('/Game/Cargo/BP_Crate_Oversize%s' % key).generated_class()
        a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, 36), unreal.Rotator(0, 0, yaw))
        a.set_actor_label(label)
    a.set_actor_location_and_rotation(unreal.Vector(x, y, 36), unreal.Rotator(0, 0, yaw), False, True)
    o, e = a.get_actor_bounds(False)
    hits = []
    for b in eas.get_all_level_actors():
        if b == a: continue
        bo, be = b.get_actor_bounds(False)
        if be.x > 1500 or be.y > 1500 or be.z < 0.5 or b.get_class().get_name() in ('HoldVolume', 'NavMeshBoundsVolume', 'PointLight', 'AmbientSound', 'NavModifierVolume'):
            continue
        if abs(bo.x - o.x) < be.x + e.x and abs(bo.y - o.y) < be.y + e.y and abs(bo.z - o.z) < be.z + e.z:
            hits.append('%s(%s)' % (b.get_actor_label(), b.get_class().get_name()))
    out('%s at (%.0f,%.0f,%.0f) yaw %.0f box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f | bounds overlap: %s' % (
        label, x, y, 36, yaw, o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z, hits))
unreal.EditorLevelLibrary.save_current_level()
out('level saved')
