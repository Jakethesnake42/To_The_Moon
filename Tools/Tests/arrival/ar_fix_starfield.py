# One-off: the stage 3 starfield and cart-bay paint used set_collision_enabled, which the BlockAll preset undoes on load.
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
L = []
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ('PF_Starfield', 'PF_CartBay_Paint'):
        c = a.static_mesh_component
        c.set_collision_profile_name('NoCollision')
        L.append('%s -> %s %s' % (a.get_actor_label(), c.get_collision_enabled(), c.get_collision_profile_name()))
L.append('saved %s' % les.save_current_level())
out('FIX\n' + '\n'.join(L))
