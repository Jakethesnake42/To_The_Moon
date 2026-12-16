# Make Lvl_PassengerRun as a "Save As" copy of Lvl_CargoRun (no duplicate_asset: the unsaved duplicate world leaks on the next map load and crashes), load it, dump actors.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
src, dst = '/Game/Maps/Test/Lvl_CargoRun', '/Game/Maps/Test/Lvl_PassengerRun'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not unreal.EditorAssetLibrary.does_asset_exist(dst):
    les.load_level(src)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ok = unreal.EditorLoadingAndSavingUtils.save_map(w, dst)
    w = None
    out('save_map as %s' % ok)
else:
    les.load_level(dst)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
out('editor world now %s' % w.get_path_name())
w = None
lines = []
for a in eas.get_all_level_actors():
    o, e = a.get_actor_bounds(False)
    r = a.get_actor_rotation()
    lines.append('%s | %s | loc %.0f %.0f %.0f | rot %.0f %.0f %.0f | ctr %.0f %.0f %.0f ext %.0f %.0f %.0f | tags %s' % (
        a.get_actor_label(), a.get_class().get_name() + ' | ' + str(a.get_folder_path()), a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z,
        r.pitch, r.yaw, r.roll, o.x, o.y, o.z, e.x, e.y, e.z, [str(t) for t in a.tags]))
open('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/pax_dump_actors.txt', 'w').write('\n'.join(sorted(lines)))
out('dumped %d' % len(lines))
