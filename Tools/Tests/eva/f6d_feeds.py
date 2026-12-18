# F6d: print each hull camera's lens (world location, rotation, FOV) in the open editor level, for feed shots
# (look.sh-style viewport captures from the lens; the game's feed is 4:3 at FOV 80 for 1 DOOR, 70 for the others).
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6d_feeds.py 60
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in sorted(eas.get_all_level_actors(), key=lambda a: a.get_actor_label()):
    if not isinstance(a, unreal.HullCamMount):
        continue
    cm = [c for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'CameraMesh'][0]
    t = cm.get_socket_transform('Lens', unreal.RelativeTransformSpace.RTS_WORLD)
    l, r = t.translation, t.rotation.rotator()
    f = r.get_forward_vector() if hasattr(r, 'get_forward_vector') else unreal.MathLibrary.get_forward_vector(r)
    out('LENS %s %.1f %.1f %.1f P %.1f Y %.1f R %.1f fwd (%.2f %.2f %.2f) aim %s' % (a.get_actor_label(), l.x, l.y, l.z, r.pitch, r.yaw, r.roll,
        f.x, f.y, f.z, a.get_editor_property('aim_offset')))
