# Mixed runs 14a: add /Game/Passengers/DA_Mission_Mixed to BP_FirstPersonGameMode's MissionTemplates (keep the rest), compile, save.
import unreal
GM = '/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode'
bp = unreal.load_asset(GM)
cdo = unreal.get_default_object(bp.generated_class())
mix = unreal.load_asset('/Game/Passengers/DA_Mission_Mixed')
cur = list(cdo.get_editor_property('MissionTemplates'))
if any(t and t.get_path_name() == mix.get_path_name() for t in cur):
    out('already listed')
else:
    cur.append(mix)
    cdo.set_editor_property('MissionTemplates', cur)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
ok = unreal.EditorAssetLibrary.save_asset(GM, only_if_is_dirty=False)
cdo = unreal.get_default_object(unreal.load_asset(GM).generated_class())
out('saved %s: %s; MissionTemplates %s' % (GM, ok, [t.get_path_name() for t in cdo.get_editor_property('MissionTemplates')]))
out('dirty maps %s' % [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
