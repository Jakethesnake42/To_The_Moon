# Reward loop R2 editor-round art fixes for the Wish Book, kept apart from the R3 set:
#   1. T_WB_Stamp_CreditHold: re-import (the subline now sits on two lines inside the stamp border; build_wishbook_ui.py)
#   2. M_WB_Desaturate: a UI material that draws its texture parameter "Texture" in true grey with the texture's own
#      alpha. WishBookWidget::SetAdGrey finds it by name in /Game/UI/WishBook, makes an MID, sets "Texture" to the ad
#      art and tints the image (1, 1, 1, 0.75). Slate hands that tint to a UI material as the vertex colour, so the
#      graph multiplies by VertexColor (RGB and alpha) for the 0.75 to take effect.
#      Graph: TextureSampleParameter2D "Texture" (sRGB colour sampler, default T_WB_Item_LavaLamp)
#             RGB -> Desaturation (Fraction 1, luminance 0.3 / 0.59 / 0.11) x VertexColor.RGB -> Final Color
#             A x VertexColor.A -> Opacity. Domain User Interface, blend Translucent.
#      Cook: /Game/UI/WishBook is in DirectoriesToAlwaysCook (Config/DefaultGame.ini), so the by-name load cooks; the
#      default texture is in the same folder.
# Headless (editor closed, or at least with neither asset open):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook/import_wishbook_r2fix.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook/import_wishbook_r2fix.py"
# Writes Art/UI/WishBook/import_report_WishBookR2Fix.txt.
import os
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon/Art/UI/WishBook'
DST = '/Game/UI/WishBook'
TEX = ['T_WB_Stamp_CreditHold']
MAT = 'M_WB_Desaturate'
PARAM = 'Texture'                      # WishBookWidget.cpp BookDesaturateTextureParam
DEFAULT_TEX = 'T_WB_Item_LavaLamp'

log = []
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# ---------------------------------------------------------------- 1. the stamp (R2 texture settings)
tasks = []
for n in TEX:
    src = f'{ROOT}/{n}.png'
    if not os.path.isfile(src):
        log.append(f'MISSING PNG {src} (run Art/UI/WishBook/build_wishbook_ui.py)')
        continue
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = DST
    t.destination_name = n
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in TEX:
    tex = unreal.load_asset(f'{DST}/{n}')
    if not isinstance(tex, unreal.Texture2D):
        log.append(f'MISSING texture {DST}/{n}')
        continue
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    ok = eal.save_loaded_asset(tex, only_if_is_dirty=False)
    log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, no mips, saved {ok}')


# ---------------------------------------------------------------- 2. M_WB_Desaturate
def wipe_expressions(m):
    """Delete every expression. In UE 5.8 delete_all_material_expressions can leave part of the graph (see
    build_hullcam_screen.py), so delete the rest one by one. Returns how many are left (0)."""
    for _ in range(4):
        mel.delete_all_material_expressions(m)
        if mel.get_num_material_expressions(m) == 0:
            return 0
        for e in list(mel.get_material_expressions(m)):
            mel.delete_material_expression(m, e)
    return mel.get_num_material_expressions(m)


def build_desaturate():
    p = f'{DST}/{MAT}'
    default_tex = unreal.load_asset(f'{DST}/{DEFAULT_TEX}')
    if not isinstance(default_tex, unreal.Texture2D):
        log.append(f'{MAT} NOT BUILT: default texture {DST}/{DEFAULT_TEX} missing (run import_wishbook_ui.py first)')
        return
    mat = unreal.load_asset(p) if eal.does_asset_exist(p) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        MAT, DST, unreal.Material, unreal.MaterialFactoryNew())
    left = wipe_expressions(mat)
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_UI)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    made = []
    bad = []

    def mk(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        made.append(e)
        return e

    def link(a, ao, b, bi):
        if not mel.connect_material_expressions(a, ao, b, bi):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bi}')

    ts = mk(unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    ts.set_editor_property('parameter_name', PARAM)
    ts.set_editor_property('texture', default_tex)
    ts.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    one = mk(unreal.MaterialExpressionConstant, -500, 160)
    one.set_editor_property('r', 1.0)
    de = mk(unreal.MaterialExpressionDesaturation, -400, 0)
    de.set_editor_property('luminance_factors', unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    vc = mk(unreal.MaterialExpressionVertexColor, -400, 260)
    rgb = mk(unreal.MaterialExpressionMultiply, -150, 0)
    alpha = mk(unreal.MaterialExpressionMultiply, -150, 220)
    link(ts, 'RGB', de, '')
    link(one, '', de, 'Fraction')
    link(de, '', rgb, 'A')
    link(vc, '', rgb, 'B')               # the default output is the RGB
    link(ts, 'A', alpha, 'A')
    link(vc, 'A', alpha, 'B')
    if not mel.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Final Color')
    if not mel.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY):
        bad.append('Opacity')
    mel.recompile_material(mat)
    mat.modify()
    n = mel.get_num_material_expressions(mat)
    tex_params = list(mel.get_texture_parameter_names(mat))
    dom = mat.get_editor_property('material_domain')
    blend = mat.get_editor_property('blend_mode')
    ok = eal.save_loaded_asset(mat, only_if_is_dirty=False)
    problems = []
    if left:
        problems.append(f'{left} expressions survived the wipe')
    if n != len(made):
        problems.append(f'{n} expressions, built {len(made)}')
    if tex_params != [PARAM]:
        problems.append(f'texture parameters {tex_params}, want [{PARAM}]')
    if bad:
        problems.append(f'links failed {bad}')
    log.append(f'{MAT}: domain {dom}, blend {blend}, texture parameters {tex_params} (default {DEFAULT_TEX}), '
               f'{n} expressions, desaturation 1 x vertex colour, alpha x vertex alpha, saved {ok}; '
               f'problems: {problems if problems else "none"}')


build_desaturate()
out = '\n'.join(log)
unreal.log_warning('Wish Book R2 fix import:\n' + out)
with open(f'{ROOT}/import_report_WishBookR2Fix.txt', 'w') as f:
    f.write(out + '\n')
