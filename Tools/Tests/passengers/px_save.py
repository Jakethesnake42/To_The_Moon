ok = unreal.EditorLoadingAndSavingUtils.save_current_level()
dirty = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
out('saved level %s dirty %s' % (ok, dirty))
