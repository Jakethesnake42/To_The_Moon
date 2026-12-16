# F2: reimport SM_Cabin_LuggageRack_Floor alone (thick UCX box from pipeline-artist), keep its material, report collision.
# Mirrors Art/FirstPlayable/import_to_unreal.py's options (legacy FBX, convert_scene_unit, UCX hulls). Run via bridge_runpy.sh.
import unreal
NAME = 'SM_Cabin_LuggageRack_Floor'
PATH = '/Game/Art/FirstPlayable/Meshes/' + NAME
FBX = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/FBX/' + NAME + '.fbx'
eal = unreal.EditorAssetLibrary


def coll(sm):
    body = sm.get_editor_property('body_setup')
    agg = body.get_editor_property('agg_geom')
    r = []
    for b in agg.get_editor_property('box_elems'):
        c = b.get_editor_property('center')
        r.append('box c(%.1f,%.1f,%.1f) size %.1f x %.1f x %.1f' % (c.x, c.y, c.z, b.get_editor_property('x'), b.get_editor_property('y'), b.get_editor_property('z')))
    for cv in agg.get_editor_property('convex_elems'):
        try:
            eb = cv.get_editor_property('elem_box')
            r.append('convex box x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f' % (eb.min.x, eb.max.x, eb.min.y, eb.max.y, eb.min.z, eb.max.z))
        except Exception as e:
            r.append('convex (%s)' % [x for x in dir(cv) if not x.startswith('_')][:30])
    b = sm.get_bounds()
    r.append('render bounds o(%.1f,%.1f,%.1f) ext(%.1f,%.1f,%.1f)' % (b.origin.x, b.origin.y, b.origin.z, b.box_extent.x, b.box_extent.y, b.box_extent.z))
    return r


sm = unreal.load_asset(PATH)
mats = [sm.get_material(i) for i in range(len(sm.static_materials))]
out('RACK before: %s | mats %s' % (coll(sm), [m.get_name() if m else None for m in mats]))
aid = sm.get_editor_property('asset_import_data')
if isinstance(aid, unreal.FbxStaticMeshImportData):
    aid.set_editor_property('convert_scene_unit', True)
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
ui = unreal.FbxImportUI()
ui.set_editor_property('import_mesh', True)
ui.set_editor_property('import_as_skeletal', False)
ui.set_editor_property('import_materials', False)
ui.set_editor_property('import_textures', False)
ui.set_editor_property('import_animations', False)
ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
sd = ui.static_mesh_import_data
sd.set_editor_property('combine_meshes', True)
sd.set_editor_property('auto_generate_collision', False)
sd.set_editor_property('generate_lightmap_u_vs', True)
sd.set_editor_property('one_convex_hull_per_ucx', True)
sd.set_editor_property('convert_scene_unit', True)
t = unreal.AssetImportTask()
t.set_editor_property('filename', FBX)
t.set_editor_property('destination_path', '/Game/Art/FirstPlayable/Meshes')
t.set_editor_property('automated', True)
t.set_editor_property('replace_existing', True)
t.set_editor_property('save', False)
t.set_editor_property('options', ui)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
sm = unreal.load_asset(PATH)
for i, m in enumerate(mats):
    if m and i < len(sm.static_materials):
        sm.set_material(i, m)
for p in eal.list_assets('/Game/Art/FirstPlayable/Meshes', recursive=False):
    a = unreal.load_asset(p)
    if isinstance(a, (unreal.Material, unreal.MaterialInstance)):
        eal.delete_asset(p)
        out('deleted stray ' + p)
saved = eal.save_asset(PATH, only_if_is_dirty=False)
out('RACK after: %s | mats %s | saved %s | imported %s' % (coll(sm), [sm.get_material(i).get_name() for i in range(len(sm.static_materials))], saved, list(t.get_editor_property('imported_object_paths'))))
