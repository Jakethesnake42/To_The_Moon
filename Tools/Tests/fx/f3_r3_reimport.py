# F3 round 3: reimport only the palette textures and the six re-exported meshes (pipeline-artist, F3 round 2 fixes
# 1, 2, 3, 5), keeping each mesh's materials. Mirrors Art/FirstPlayable/import_to_unreal.py (legacy FBX,
# convert_scene_unit, UCX hulls, fix_sockets, palette texture settings). Run via bridge_runpy.sh.
import re
import unreal

SRC = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
ROOT = '/Game/Art/FirstPlayable'
TEX, MESH, MAT = ROOT + '/Textures', ROOT + '/Meshes', ROOT + '/Materials'
MESHES = ['SM_FlightDeck_AutoCap_On', 'SM_HullBoard_Lens_Ok', 'SM_FlightDeck_DialFace_Hull',
          'SM_Zone_WallPanel_Dented', 'SM_FX_Spark', 'SM_FX_Spark_Orange']
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()


def task(filename, dest, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', filename)
    t.set_editor_property('destination_path', dest)
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    if options is not None:
        t.set_editor_property('options', options)
    return t


def fix_sockets(sm):
    res = []
    for sk in list(sm.get_sockets_by_tag('')):
        sname = str(sk.get_editor_property('socket_name'))
        m = re.match(r'^(.*)\.\d{3}$', sname)
        if m:
            base = m.group(1)
            old = sm.find_socket(base)
            if old is not None and old != sk:
                sm.remove_socket(old)
            sk.set_editor_property('socket_name', base)
            sname = base
        rot = unreal.MathLibrary.compose_rotators(unreal.Rotator(roll=90.0, pitch=0.0, yaw=0.0),
                                                  sk.get_editor_property('relative_rotation'))
        sk.set_editor_property('relative_rotation', rot)
        s = sk.get_editor_property('relative_scale')
        sk.set_editor_property('relative_scale', unreal.Vector(1.0, 1.0, 1.0))
        l = sk.get_editor_property('relative_location')
        res.append('%s @(%.1f, %.1f, %.1f) rot(P %.0f, Y %.0f, R %.0f) scale %g->1' % (
            sname, l.x, l.y, l.z, rot.pitch, rot.yaw, rot.roll, s.x))
    if res:
        sm.modify()
    return res


lamp = unreal.load_asset(MAT + '/MI_Palette_Lamp')
out('R3 lamp EmissiveStrength before %s' % mel.get_material_instance_scalar_parameter_value(lamp, 'EmissiveStrength'))

# palette textures (same settings as import_to_unreal.py)
at.import_asset_tasks([task(SRC + '/Textures/T_Palette_BaseColor.png', TEX), task(SRC + '/Textures/T_Palette_RMA.png', TEX)])
for n, srgb in (('T_Palette_BaseColor', True), ('T_Palette_RMA', False)):
    tex = unreal.load_asset(TEX + '/' + n)
    tex.set_editor_property('srgb', srgb)
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    tex.modify()
    out('R3 %s %d x %d srgb %s' % (n, tex.blueprint_get_size_x(), tex.blueprint_get_size_y(), srgb))

# meshes
mats = {}
for n in MESHES:
    sm = unreal.load_asset(MESH + '/' + n)
    mats[n] = [sm.get_material(i) for i in range(len(sm.static_materials))]
    aid = sm.get_editor_property('asset_import_data')
    if isinstance(aid, unreal.FbxStaticMeshImportData):
        aid.set_editor_property('convert_scene_unit', True)
unreal.SystemLibrary.execute_console_command(unreal.EditorLevelLibrary.get_editor_world(), 'Interchange.FeatureFlags.Import.FBX 0')
tasks = []
for n in MESHES:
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
    tasks.append(task(SRC + '/FBX/' + n + '.fbx', MESH, ui))
at.import_asset_tasks(tasks)
unreal.SystemLibrary.execute_console_command(unreal.EditorLevelLibrary.get_editor_world(), 'Interchange.FeatureFlags.Import.FBX 1')
for n in MESHES:
    sm = unreal.load_asset(MESH + '/' + n)
    for i, m in enumerate(mats[n]):
        if m and i < len(sm.static_materials):
            sm.set_material(i, m)
    socks = fix_sockets(sm)
    ext = sm.get_bounds().box_extent
    tris = unreal.EditorStaticMeshLibrary.get_number_verts(sm, 0) if hasattr(unreal, 'EditorStaticMeshLibrary') else -1
    out('R3 %s: %.1f x %.1f x %.1f cm, mats %s, verts %s, sockets %s' % (
        n, 2 * ext.x, 2 * ext.y, 2 * ext.z, [sm.get_material(i).get_name() for i in range(len(sm.static_materials))], tris, socks))
for p in eal.list_assets(MESH, recursive=False):
    a = unreal.load_asset(p)
    if isinstance(a, (unreal.Material, unreal.MaterialInstance)):
        eal.delete_asset(p)
        out('R3 deleted stray ' + p)
saved = []
for p in [TEX + '/T_Palette_BaseColor', TEX + '/T_Palette_RMA'] + [MESH + '/' + n for n in MESHES]:
    saved.append((p.split('/')[-1], eal.save_asset(p, only_if_is_dirty=False)))
out('R3 saved %s' % saved)
out('R3 lamp EmissiveStrength after %s' % mel.get_material_instance_scalar_parameter_value(lamp, 'EmissiveStrength'))
out('R3 dirty maps %s content %s' % ([p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
                                      [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]))
