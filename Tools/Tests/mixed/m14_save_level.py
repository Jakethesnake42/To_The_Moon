# Save the open level (only if it is Lvl_PassengerRun and it is the only dirty map).
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
d = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
if world.get_name() != 'Lvl_PassengerRun' or d != ['/Game/Maps/Test/Lvl_PassengerRun']:
    out('REFUSE: %s dirty %s' % (world.get_name(), d))
else:
    ok = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    out('saved %s: %s; dirty now %s' % (world.get_name(), ok, [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]))
