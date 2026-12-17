"""Copy the open level (expected Lvl_PassengerRun, clean) to /Game/Scratch/Lvl_F3Check and open the copy.
Gotchas: never duplicate_asset + load_level a map; save_map writes the copy and the editor stays on the source."""
import unreal
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
if dirty:
    out('REFUSED: dirty maps ' + str(dirty))
else:
    w = unreal.UnrealEditorSubsystem().get_editor_world()
    ok = unreal.EditorLoadingAndSavingUtils.save_map(w, '/Game/Scratch/Lvl_F3Check')
    out('save_map copy %s; editor on %s' % (ok, unreal.UnrealEditorSubsystem().get_editor_world().get_path_name()))
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/Scratch/Lvl_F3Check')
    out('now on ' + unreal.UnrealEditorSubsystem().get_editor_world().get_path_name())
