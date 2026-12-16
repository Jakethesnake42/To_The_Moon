ar = unreal.AssetRegistryHelpers.get_asset_registry()
f = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath('/Script/Engine', 'SoundWave')], package_paths=['/Engine'], recursive_paths=True)
L = []
for x in ar.get_assets(f):
    s = x.get_asset()
    L.append('%.2f loop=%s %s' % (s.get_editor_property('duration'), s.get_editor_property('looping'), x.package_name))
out('SOUNDS\n' + '\n'.join(sorted(L)))
