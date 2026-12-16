# Undo the in-memory test crunch sound (ar2 Q4) and report crate type values + dirty packages.
eal = unreal.EditorAssetLibrary
L = []
for n in ('Small', 'Standard', 'Fragile', 'Heavy'):
    t = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_' + n)
    if t.get_editor_property('DamageSound'):
        t.set_editor_property('DamageSound', None)
        eal.save_loaded_asset(t, False)
        L.append('%s: test sound cleared and saved' % n)
    L.append('%s declared %d forfeit %d sound %s' % (n, t.get_editor_property('DeclaredValue'), t.get_editor_property('ForfeitFee'), t.get_editor_property('DamageSound')))
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()] + [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
L.append('dirty: %s' % dirty)
out('RESTORE\n' + '\n'.join(L))
