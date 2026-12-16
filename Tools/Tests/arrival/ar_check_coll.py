ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
L = []
for w in [ues.get_editor_world()] + [d for d in []]:
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
        if a.get_actor_label() in ('AR_Depot_Starfield', 'PF_Starfield', 'AR_Pad_Paint', 'AR_Berth_Deck'):
            c = a.static_mesh_component
            L.append('%s enabled %s profile %s actorcoll %s' % (a.get_actor_label(), c.get_collision_enabled(), c.get_collision_profile_name(), a.get_actor_enable_collision()))
import cargo_driver as d
for n in ('server', 'client'):
    for a in unreal.GameplayStatics.get_all_actors_with_tag(d.pc(n), 'ShipExterior_Depot'):
        if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name() == 'Sphere':
            c = a.static_mesh_component
            L.append('PIE %s %s enabled %s profile %s actorcoll %s' % (n, a.get_name(), c.get_collision_enabled(), c.get_collision_profile_name(), a.get_actor_enable_collision()))
out('COLL\n' + '\n'.join(L))
