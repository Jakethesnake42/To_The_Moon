# Stage 17 V2 (editor-operator): survey the hold's starboard wall near the LIFE RING station and place ASpareAirRack.
# survey(): logs actors with x > 100 and -1000 < y < -400 (name, class, location, bounds). place(x,y,z,yaw): spawns or
# moves the one SpareAirRack in the open level, modify() first, then forces the save (Python moves don't dirty maps).
import unreal
def _log(s): unreal.log('[V2R] ' + s)
def _actors():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
def survey(xmin=60, ymin=-1000, ymax=-400):
    for a in _actors():
        l = a.get_actor_location()
        if l.x > xmin and ymin < l.y < ymax:
            o, e = a.get_actor_bounds(False)
            _log('%s | %s | loc (%.0f,%.0f,%.0f) yaw %.0f | box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (a.get_actor_label(), a.get_class().get_name(),
                 l.x, l.y, l.z, a.get_actor_rotation().yaw, o.x-e.x, o.x+e.x, o.y-e.y, o.y+e.y, o.z-e.z, o.z+e.z))
    _log('survey done')
def find_rack():
    return [a for a in _actors() if a.get_class().get_name() == 'SpareAirRack']
def place(x, y, z, yaw):
    cls = unreal.load_class(None, '/Script/ToTheMoon.SpareAirRack')
    racks = find_rack()
    if racks:
        r = racks[0]; r.modify()
        r.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw), False, True)
    else:
        r = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
        r.modify(); r.set_actor_label('SpareAirRack')
    o, e = r.get_actor_bounds(False)
    _log('rack %s at (%.0f,%.0f,%.0f) yaw %.0f | box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (r.get_name(), x, y, z, yaw, o.x-e.x, o.x+e.x, o.y-e.y, o.y+e.y, o.z-e.z, o.z+e.z))
    for c in r.get_components_by_class(unreal.SceneComponent):
        w = c.get_world_location(); _log('  comp %s (%s) at (%.0f,%.0f,%.0f)' % (c.get_name(), c.get_class().get_name(), w.x, w.y, w.z))
def save():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ok = unreal.EditorLoadingAndSavingUtils.save_packages([world.get_outermost()], False)
    _log('saved %s: %s' % (world.get_outermost().get_name(), ok))
def load(m):
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/Maps/Test/' + m)
def find(sub):
    for a in _actors():
        if sub.lower() in a.get_actor_label().lower() or sub.lower() in a.get_class().get_name().lower():
            l = a.get_actor_location(); o, e = a.get_actor_bounds(False)
            _log('%s | %s | loc (%.0f,%.0f,%.0f) | box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (a.get_actor_label(), a.get_class().get_name(), l.x, l.y, l.z, o.x-e.x, o.x+e.x, o.y-e.y, o.y+e.y, o.z-e.z, o.z+e.z))
    _log('find done')
def comps_near(x, y, z, r=80):
    # static mesh components (any actor) whose bounds centre is within r of the point
    for a in _actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            o, e, _r = unreal.SystemLibrary.get_component_bounds(c)
            if abs(o.x-x) < r and abs(o.y-y) < r and abs(o.z-z) < r:
                _log('%s.%s (%s) | x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (a.get_actor_label(), c.get_name(), c.static_mesh.get_name() if c.static_mesh else '-', o.x-e.x, o.x+e.x, o.y-e.y, o.y+e.y, o.z-e.z, o.z+e.z))
    _log('near done')
def meshes_named(sub, xmin=100):
    for a in _actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            n = c.static_mesh.get_name() if c.static_mesh else ''
            if sub.lower() in n.lower() or sub.lower() in c.get_name().lower():
                o, e, _r = unreal.SystemLibrary.get_component_bounds(c)
                if o.x > xmin:
                    _log('%s.%s (%s) | x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f' % (a.get_actor_label(), c.get_name(), n, o.x-e.x, o.x+e.x, o.y-e.y, o.y+e.y, o.z-e.z, o.z+e.z))
    _log('named done')
