# S3, the Gibby Dispatch Console: M_DispatchCard, the flip cards' lit face (Docs/Art/Brief_DispatchConsole.md section 3,
# the M_RadarScope / M_PaxIcon pattern). /Game/Art/FirstPlayable/Materials/M_DispatchCard (that folder is in
# DirectoriesToAlwaysCook; the default texture comes with it as a hard reference, so no ini change).
#   Unlit, Opaque, Surface, one-sided.
#   Emissive = Card.RGB x EyeAdaptationInverse x lerp(BandBrightness, Brightness, Mask.R) (the face reads the same at
#   any deck exposure; Review 3, S3-M1: the state's Brightness lifts only the paper, the bands keep their swatch).
#   Parameters (gameplay-coder sets them on a MID per card):
#     Card        TextureSampleParameter2D, Color (sRGB) sampler, default T_Dispatch_CardBase. The code sets each card's
#                 UCanvasRenderTarget2D here. Keep the RT 8-bit (the default B8G8R8A8, not bForceLinearGamma): an 8-bit
#                 RT reads as sRGB and matches this sampler; a float RT would want a Linear Color sampler and a linear
#                 default (Gotchas: an sRGB default in a Linear Color sampler won't compile).
#     Brightness  Scalar, default 1.0: the paper's brightness per state (code: 2.1 selected, 0.86 others, 0.6 locked).
#     BandBrightness Scalar, default 0.86: the header band, field band and border, the same in every state.
#     Mask        TextureSampleParameter2D, Color sampler, default white (all paper). The code sets each card's mask
#                 render target (R8, the card's size): 1 on the paper, 0 on the header band, field band and border. A
#                 separate mask, not the card RT's alpha: canvas text blended over a band would write its coverage into
#                 the alpha and leave a lifted fringe round the band text.
# Exec'd by import_dispatch.py (after the texture import), or on its own:
#   headless:  UnrealEditor-Cmd "<uproject>" -run=pythonscript -script="<this file>" -unattended -nop4 -nosplash
#   editor:    py "C:/Users/Mulli/Projects/To_the_Moon/Art/UI/Dispatch/make_dispatch_card_material.py"
import unreal

MAT_DIR = '/Game/Art/FirstPlayable/Materials'
MAT = 'M_DispatchCard'
TEX = '/Game/Art/FirstPlayable/Textures/Dispatch/T_Dispatch_CardBase'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def _wipe(m):
    """UE 5.8: delete_all_material_expressions can leave part of the graph (build_hullcam_screen.py), so delete the
    rest one by one. Returns how many are left (0)."""
    for _ in range(4):
        mel.delete_all_material_expressions(m)
        if mel.get_num_material_expressions(m) == 0:
            return 0
        for e in list(mel.get_material_expressions(m)):
            mel.delete_material_expression(m, e)
    return mel.get_num_material_expressions(m)


def build_dispatch_card(log):
    tex = unreal.load_asset(TEX) if eal.does_asset_exist(TEX) else None
    if not isinstance(tex, unreal.Texture2D):
        log.append(f'{MAT} NOT BUILT: {TEX} missing (import it first: import_dispatch.py does)')
        return None
    p = f'{MAT_DIR}/{MAT}'
    mat = unreal.load_asset(p) if eal.does_asset_exist(p) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        MAT, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    left = _wipe(mat)
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_SURFACE)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('two_sided', False)
    made, bad = [], []

    def mk(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        made.append(e)
        return e

    def link(a, ao, b, bi):
        if not mel.connect_material_expressions(a, ao, b, bi):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bi}')
    card = mk(unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    card.set_editor_property('parameter_name', 'Card')
    card.set_editor_property('texture', tex)
    card.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    br = mk(unreal.MaterialExpressionScalarParameter, -700, 260)
    br.set_editor_property('parameter_name', 'Brightness')
    br.set_editor_property('default_value', 1.0)
    band = mk(unreal.MaterialExpressionScalarParameter, -700, 360)
    band.set_editor_property('parameter_name', 'BandBrightness')
    band.set_editor_property('default_value', 0.86)
    white = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture')
    mask = mk(unreal.MaterialExpressionTextureSampleParameter2D, -700, 460)
    mask.set_editor_property('parameter_name', 'Mask')
    if white:
        mask.set_editor_property('texture', white)
    mask.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    lerp = mk(unreal.MaterialExpressionLinearInterpolate, -450, 300)
    eai = mk(unreal.MaterialExpressionEyeAdaptationInverse, -450, 500)
    m1 = mk(unreal.MaterialExpressionMultiply, -400, 0)
    m2 = mk(unreal.MaterialExpressionMultiply, -200, 0)
    link(band, '', lerp, 'A')
    link(br, '', lerp, 'B')
    link(mask, 'R', lerp, 'Alpha')
    link(card, 'RGB', m1, 'A')
    link(lerp, '', m1, 'B')
    link(m1, '', m2, 'A')
    link(eai, '', m2, 'B')
    if not mel.connect_material_property(m2, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Emissive')
    mel.recompile_material(mat)
    mat.modify()
    n = mel.get_num_material_expressions(mat)
    problems = ([f'{left} survived the wipe'] if left else []) + ([f'{n} expressions, built {len(made)}'] if n != len(made) else []) \
        + ([f'links failed {bad}'] if bad else [])
    tp = list(mel.get_texture_parameter_names(mat))
    sp = list(mel.get_scalar_parameter_names(mat))
    ok = eal.save_loaded_asset(mat, only_if_is_dirty=False)
    log.append(f'{MAT}: unlit opaque, Card x lerp(BandBrightness, Brightness, Mask.R) x EyeAdaptationInverse -> Emissive; texture params {tp}, scalar params '
               f'{sp}, {n} expressions, saved {ok}; problems: {problems if problems else "none"}')
    return mat


if __name__ == '__main__':
    _log = []
    build_dispatch_card(_log)
    unreal.log_warning('M_DispatchCard:\n' + '\n'.join(_log))
