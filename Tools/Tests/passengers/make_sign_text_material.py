# M_SignText_Unlit: the departure board's text, unlit so it reads in the gate deck's shade (R3 editor round: the cream
# front text on the lit DefaultTextMaterialOpaque came out about 5 grey above the dark flip cards).
# /Game/Art/FirstPlayable/Materials/M_SignText_Unlit (that folder is in DirectoriesToAlwaysCook; ADepartureBoard loads it
# by path and keeps the Blueprint's text material if it is missing).
#
# Built as a copy of /Engine/EngineMaterials/DefaultTextMaterialOpaque, so the font part is the engine's exactly: the
# "Font" FontSampleParameter (RobotoDistanceField, page 0; UTextRenderComponent sets every font parameter of its
# material to the component's font) into Lerp(-90, 90) -> Opacity Mask, Masked, clip 0.3333, two-sided. Then:
#   Unlit; Base Color unplugged;
#   Emissive = Power(VertexColor.RGB, 2.2) x Brightness x EyeAdaptationInverse
# The vertex colour is the component's TextRenderColor (an FColor passed raw, 0-1 per channel), so the power turns the
# sRGB swatch into linear; EyeAdaptationInverse puts it on screen at about its own value at any exposure (the
# M_RadarScope / M_DispatchCard rule), the same in shade and in sun. Brightness 1.0: a swatch, never a glow (keep it <= 1).
#
#   headless:  UnrealEditor-Cmd "<uproject>" -run=pythonscript -script="<this file>" -unattended -nop4 -nosplash
#   editor:    py "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/make_sign_text_material.py"
import unreal

SRC = '/Engine/EngineMaterials/DefaultTextMaterialOpaque'
MAT_DIR = '/Game/Art/FirstPlayable/Materials'
MAT = 'M_SignText_Unlit'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def build_sign_text(log):
    path = f'{MAT_DIR}/{MAT}'
    if eal.does_asset_exist(path) and not eal.delete_asset(path):
        log.append(f'{MAT} NOT BUILT: could not delete the old copy')
        return None
    mat = eal.duplicate_asset(SRC, path)
    if not isinstance(mat, unreal.Material):
        log.append(f'{MAT} NOT BUILT: could not copy {SRC}')
        return None
    bad = []
    base_in = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
    vc = base_in if isinstance(base_in, unreal.MaterialExpressionVertexColor) else \
        mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -700, -200)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    pw = mel.create_material_expression(mat, unreal.MaterialExpressionPower, -450, -200)
    pw.set_editor_property('const_exponent', 2.2)
    br = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, -40)
    br.set_editor_property('parameter_name', 'Brightness')
    br.set_editor_property('default_value', 1.0)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, -160)
    eai = mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, -80, -160)
    # The vertex colour's first output is RGBA (unnamed); the Emissive input takes its RGB. The inverse's input is listed
    # as "Light Value" or "LightValue" depending on the build, so both are tried.
    for a, ao, b, bis in [(vc, '', pw, ['Base']), (pw, '', mul, ['A']), (br, '', mul, ['B']), (mul, '', eai, ['Light Value', 'LightValue', 'LightValueInput', ''])]:
        if not any(mel.connect_material_expressions(a, ao, b, bi) for bi in bis):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bis}')
    if not mel.connect_material_property(eai, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Emissive')
    # Base Color is ignored by Unlit; unplug it so nothing suggests it matters
    try:
        mel.connect_material_property(None, '', unreal.MaterialProperty.MP_BASE_COLOR)
    except Exception:
        pass
    mel.recompile_material(mat)
    ok = eal.save_loaded_asset(mat, only_if_is_dirty=False)
    mask = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_OPACITY_MASK)
    emi = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    log.append(f'{MAT}: shading {mat.get_editor_property("shading_model")}, blend {mat.get_editor_property("blend_mode")}, '
               f'two-sided {mat.get_editor_property("two_sided")}, clip {mat.get_editor_property("opacity_mask_clip_value"):.4f}; '
               f'opacity mask <- {mask.get_name() if mask else None}, emissive <- {emi.get_name() if emi else None}; '
               f'font params {list(mel.get_font_parameter_names(mat)) if hasattr(mel, "get_font_parameter_names") else "?"}, '
               f'scalar params {list(mel.get_scalar_parameter_names(mat))}, {mel.get_num_material_expressions(mat)} expressions, '
               f'saved {ok}; problems: {bad if bad else "none"}')
    return mat


if __name__ == '__main__':
    _log = []
    build_sign_text(_log)
    unreal.log_warning('SIGNTEXT\n' + '\n'.join(_log))
