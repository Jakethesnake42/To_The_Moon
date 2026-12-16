"""F1: runs f1_ppv.py (cockpit exposure volume) on both test levels and saves them. Run after f1_place.py (which deletes FD_* actors)."""
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
p = 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_ppv.py'
for lvl in ('/Game/Maps/Test/Lvl_PassengerRun', '/Game/Maps/Test/Lvl_CargoRun'):
    les.load_level(lvl)
    exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out})
    out('%s saved %s' % (lvl, les.save_current_level()))
out('DIRTY %s' % [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages() + unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
