# Editor: load Lvl_PassengerRun (if not loaded) and list belts, rack, seats, interior volumes, sign.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
w = unreal.EditorLevelLibrary.get_editor_world()
if 'Lvl_PassengerRun' not in w.get_path_name():
    les.load_level('/Game/Maps/Test/Lvl_PassengerRun')
L = []
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    lb = a.get_actor_label(); cn = a.get_class().get_name()
    if any(k in (lb + cn).lower() for k in ('belt', 'rack', 'seat', 'interior', 'shipvolume', 'hold', 'sign')):
        s = '%s [%s] at %s rot %s tags %s' % (lb, cn, a.get_actor_location(), a.get_actor_rotation(), [str(t) for t in a.tags])
        if isinstance(a, unreal.Volume) or 'Volume' in cn:
            o, e = a.get_actor_bounds(False)
            s += ' bounds %s ext %s' % (o, e)
        if isinstance(a, unreal.StaticMeshActor):
            c = a.static_mesh_component
            s += ' sm=%s stepup=%s profile=%s' % (c.static_mesh.get_name() if c.static_mesh else None, c.get_editor_property('can_character_step_up_on'), c.get_collision_profile_name())
        if isinstance(a, unreal.PassengerSeat):
            cs = [c.get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent)]
            s += ' comps=%s' % cs
        L.append(s)
out('\n'.join(L))
