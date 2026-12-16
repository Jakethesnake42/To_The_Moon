import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
out = []
def dirty():
    return [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()] + \
           [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
out.append('dirty before: %s' % dirty())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
les.load_level('/Game/Maps/Test/Lvl_CargoRun')
out.append('cargo dirty after load: %s' % dirty())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
les.load_level('/Game/Maps/Test/Lvl_PassengerRun')
out.append('pax dirty after load: %s' % dirty())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
out.append('dirty end: %s' % dirty())
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
out.append('world: %s' % w.get_path_name())
open('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/px_final_save.txt', 'w').write('\n'.join(out))
