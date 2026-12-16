# Stage 4 retest: economy-designer's decided crate values (DeclaredValue / ForfeitFee). Loads Lvl_CargoRun too.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if ues.get_editor_world().get_path_name().split('.')[0] != '/Game/Maps/Test/Lvl_CargoRun':
    les.load_level('/Game/Maps/Test/Lvl_CargoRun')
L = []
for n, (dv, ff) in {'Small': (500, 300), 'Standard': (900, 350), 'Fragile': (1500, 450), 'Heavy': (1300, 500)}.items():
    t = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_' + n)
    before = (t.get_editor_property('DeclaredValue'), t.get_editor_property('ForfeitFee'))
    t.set_editor_property('DeclaredValue', dv); t.set_editor_property('ForfeitFee', ff)
    unreal.EditorAssetLibrary.save_loaded_asset(t, False)
    L.append('%s: %s -> declared %d forfeit %d | threshold %.0f dmg %s' % (n, before, t.get_editor_property('DeclaredValue'), t.get_editor_property('ForfeitFee'), t.get_editor_property('HardImpactThresholdCmS'), t.get_editor_property('DamagedMaterial').get_name()))
L.append('world ' + ues.get_editor_world().get_path_name())
out('FEES\n' + '\n'.join(L))
