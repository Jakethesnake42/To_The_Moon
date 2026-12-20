"""The Origin Earth's own unlit look (art Review 4: the lit Earth's ocean read 166,231,232 at the cabin exposure even
with the glass hidden and RimStrength 0.5; the brief wants the ocean 90-140, brighter cloud bands, a thin rim).

M_Planet_Unlit: Opaque, UNLIT, single-sided. Palette-driven, so the mesh UVs pick the swatch as on MI_Palette:
    shade    = lerp(ShadeMin, 1, saturate(dot(VertexNormalWS, normalize(LightDir))))     (a fixed day side, no sun)
    rim      = Fresnel(exponent RimExponent) x RimColour x RimStrength
    Emissive = (T_Palette_BaseColor(UV) x Brightness x shade + rim) x EyeAdaptationInverse
  EyeAdaptationInverse puts each swatch on screen at about its own value at any exposure (the lamps' rule), so the
  Cabin Teal ocean (#1F7A8C, grey about 100) lands in 90-140 and the Starlight clouds near white, whatever the sun.
MI_Planet_Earth   (SM_Origin_Earth):    Brightness 1.0, ShadeMin 0.55, RimStrength 0.35 (Earth Sky rim), RimExponent 4
MI_Planet_Clouds  (SM_Origin_CloudSea): Brightness 1.0, ShadeMin 0.70, RimStrength 0.0
LightDir (world) defaults to (0.45, -0.35, 0.82): the day side faces up and a little toward the ship's port quarter.

Run headless (the editor CLOSED):
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "<repo>/ToTheMoon.uproject"
      -run=pythonscript -script="<repo>/Art/FirstPlayable/build_planet_material.py"
It also sets slot 0 of SM_Origin_Earth / SM_Origin_CloudSea and saves them. import_to_unreal.py (--set EarthSky)
calls build_planet_materials() from here. Logs 'PLANET ...' lines.
"""
import unreal

MAT_DIR = '/Game/Art/FirstPlayable/Materials'
MESH_DIR = '/Game/Art/FirstPlayable/Meshes'
TEX = '/Game/Art/FirstPlayable/Textures/T_Palette_BaseColor'
RIM = unreal.LinearColor(0.2705, 0.5906, 0.7913, 1)         # Earth Sky #8ECAE6, linear
LIGHT = unreal.LinearColor(0.45, -0.35, 0.82, 0)
MIS = {'MI_Planet_Earth': ({'Brightness': 1.0, 'ShadeMin': 0.55, 'RimStrength': 0.35, 'RimExponent': 4.0}, 'SM_Origin_Earth'),
       'MI_Planet_Clouds': ({'Brightness': 1.0, 'ShadeMin': 0.70, 'RimStrength': 0.0, 'RimExponent': 4.0}, 'SM_Origin_CloudSea')}


def _wipe_expressions(m, mel):
    """Delete every expression. In UE 5.8 delete_all_material_expressions leaves part of the graph (M_Windshield_Glass
    kept 3 stale ScalarParameters and the material used their old values), so delete the rest one by one until none
    are left. Returns how many are left (0)."""
    for _ in range(4):
        mel.delete_all_material_expressions(m)
        if mel.get_num_material_expressions(m) == 0:
            return 0
        # UE 5.8: delete_all removed 21 of 40 nodes in one pass; get_material_expressions lists the rest
        for e in list(mel.get_material_expressions(m)):
            mel.delete_material_expression(m, e)
    return mel.get_num_material_expressions(m)


def _check_expressions(m, mel, made, defaults=None):
    """After a rebuild: the expression count is what the build made, one parameter per name, and each scalar's
    default is the build's. Returns a list of problems (empty = clean)."""
    bad = []
    n = mel.get_num_material_expressions(m)
    if n != made:
        bad.append(f'{n} expressions, built {made} (stale nodes)')
    names = list(mel.get_scalar_parameter_names(m)) + list(mel.get_vector_parameter_names(m))
    dup = sorted({str(x) for x in names if names.count(x) > 1})
    if dup:
        bad.append(f'duplicate parameters {dup}')
    for k, v in (defaults or {}).items():
        got = mel.get_material_default_scalar_parameter_value(m, k)
        if abs(got - v) > 1e-5:
            bad.append(f'{k} reads {got}, built {v}')
    return bad


def build_planet_materials(log=None):
    log = log if log is not None else []
    mel = unreal.MaterialEditingLibrary
    eal = unreal.EditorAssetLibrary
    at = unreal.AssetToolsHelpers.get_asset_tools()
    path = MAT_DIR + '/M_Planet_Unlit'
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        _wipe_expressions(m, mel)
    else:
        m = at.create_asset('M_Planet_Unlit', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', False)
    bad = []

    made = []

    def node(cls, x, y, **p):
        made.append(cls)
        e = mel.create_material_expression(m, cls, x, y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def sp(name, val, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)

    def link(a, ao, b, bi):
        if not mel.connect_material_expressions(a, ao, b, bi):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bi}')

    tex = node(unreal.MaterialExpressionTextureSampleParameter2D, -1100, -300, parameter_name='Palette',
               texture=unreal.load_asset(TEX))
    br = sp('Brightness', 1.0, -1100, -100)
    vn = node(unreal.MaterialExpressionVertexNormalWS, -1300, 100)
    ld = node(unreal.MaterialExpressionVectorParameter, -1300, 200, parameter_name='LightDir', default_value=LIGHT)
    ldm = node(unreal.MaterialExpressionComponentMask, -1150, 200, r=True, g=True, b=True, a=False)
    ldn = node(unreal.MaterialExpressionNormalize, -1050, 200)
    dp = node(unreal.MaterialExpressionDotProduct, -950, 130)
    sat = node(unreal.MaterialExpressionSaturate, -850, 130)
    smin = sp('ShadeMin', 0.55, -850, 230)
    one = node(unreal.MaterialExpressionConstant, -850, 300, r=1.0)
    sh = node(unreal.MaterialExpressionLinearInterpolate, -700, 180)
    c1 = node(unreal.MaterialExpressionMultiply, -800, -250)
    c2 = node(unreal.MaterialExpressionMultiply, -550, -150)
    rex = sp('RimExponent', 4.0, -1100, 420)
    fr = node(unreal.MaterialExpressionFresnel, -900, 420, base_reflect_fraction=0.0)
    rc = node(unreal.MaterialExpressionVectorParameter, -900, 520, parameter_name='RimColour', default_value=RIM)
    rs = sp('RimStrength', 0.35, -900, 620)
    r1 = node(unreal.MaterialExpressionMultiply, -700, 460)
    r2 = node(unreal.MaterialExpressionMultiply, -550, 520)
    ad = node(unreal.MaterialExpressionAdd, -400, 0)
    eai = node(unreal.MaterialExpressionEyeAdaptationInverse, -400, 150)
    out = node(unreal.MaterialExpressionMultiply, -250, 50)
    for a, ao, b, bi in ((tex, 'RGB', c1, 'A'), (br, '', c1, 'B'),
                         (ld, '', ldm, ''), (ldm, '', ldn, ''), (vn, '', dp, 'A'), (ldn, '', dp, 'B'), (dp, '', sat, ''),
                         (smin, '', sh, 'A'), (one, '', sh, 'B'), (sat, '', sh, 'Alpha'),
                         (c1, '', c2, 'A'), (sh, '', c2, 'B'),
                         (rex, '', fr, 'ExponentIn'), (fr, '', r1, 'A'), (rc, '', r1, 'B'), (r1, '', r2, 'A'), (rs, '', r2, 'B'),
                         (c2, '', ad, 'A'), (r2, '', ad, 'B'), (ad, '', out, 'A'), (eai, '', out, 'B')):
        link(a, ao, b, bi)
    if not mel.connect_material_property(out, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Emissive')
    mel.recompile_material(m)
    stale = _check_expressions(m, mel, len(made))
    if not stale:
        eal.save_loaded_asset(m, False)
    log.append(f'PLANET M_Planet_Unlit: unlit opaque, {mel.get_num_material_expressions(m)} expressions, links ok: {not bad} {bad}, '
               f'expressions clean: {not stale} {stale}')
    made = {}
    for name, (vals, mesh) in MIS.items():
        p = MAT_DIR + '/' + name
        mi = unreal.load_asset(p) if eal.does_asset_exist(p) else \
            at.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, m)
        for k, v in vals.items():
            mel.set_material_instance_scalar_parameter_value(mi, k, v)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)
        made[mesh] = mi
        log.append(f'PLANET {name}: ' + ', '.join(f'{k} {mel.get_material_instance_scalar_parameter_value(mi, k):.2f}' for k in vals))
        mp = MESH_DIR + '/' + mesh
        if eal.does_asset_exist(mp):
            sm = unreal.load_asset(mp)
            before = [str(s.material_interface.get_name()) if s.material_interface else 'None' for s in sm.static_materials]
            for i in range(len(sm.static_materials)):
                sm.set_material(i, mi)
            saved = eal.save_loaded_asset(sm, False)
            log.append(f'PLANET {mesh}: slots {before} -> {name}; saved {saved}')
    return made


if __name__ != 'planet_lib':                       # import_to_unreal.py execs it as 'planet_lib' and calls the function
    _log = []
    build_planet_materials(_log)
    for line in _log:
        unreal.log_warning(line)
