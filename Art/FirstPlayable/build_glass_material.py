"""M_Windshield_Glass, unlit (art Review 4 M1: space read tan through the cockpit glass).

The lit translucent glass (Default Lit, Surface ForwardShading, GlassColor Starlight) was lit by the level's sun at the
cabin exposure and veiled everything behind it: Cruise space read (181,163,126) through FD_WindshieldGlass and navy
(10,12,42) with it hidden; the Origin Earth's ocean was washed out the same way. Even at OpacityBase 0.0 the lit body
leaks (the specular of a Surface ForwardShading translucent is not scaled by its opacity).

Now: Translucent, UNLIT (no light can veil it), single-sided as before:
    glint    = min(VertexColor.A, saturate((TexCoord0.U - 0.5) x 20))
    Emissive = lerp(BodyColour x BodyGlow, GlassColor, glint) x EyeAdaptationInverse
    Opacity  = saturate(lerp(OpacityBase, OpacityGlint, glint) + Fresnel(exp 5) x EdgeOpacity)
  The glint flag is in two places (art Review 4): vertex alpha AND UV0 (glint faces U 0.75, body U 0.25; Blender's
  glass_uv_mask). A mesh imported without vertex colours reads alpha 1 and the UVs still decide; a mesh with the old UVs
  (all 0.5) shows no glints, never a veil.
  BodyColour Earth Sky (linear 0.2705, 0.5906, 0.7913) x BodyGlow 0.15 at OpacityBase 0.03: a faint cool tint (about
  +0.004 linear over black space; the bright field loses 3%). GlassColor Starlight at OpacityGlint 0.03 on the glint
  strips (vertex alpha 1) and EdgeOpacity 0.10 toward grazing angles: the hint that says "glass". The exposure
  compensation keeps the glints the same strength in the cabin, on the deck and in space.
  Art Review 5 G1 (20 Dec 2026): at OpacityGlint 0.30 the unlit glints read as solid cream planks over space (about
  153 grey); the rule is <= 60 grey over space with the clear glass at 25-27. 0.07 measured 83-88 grey in game, so
  0.04 (about 55 by the same curve); a real 0.04 read 63-72, so 0.03. Tune OpacityGlint alone (0.02 if it still reads
  over 60, 0.04 if the strips vanish over the bright sky); nothing else changes.
Every mesh slot that uses M_Windshield_Glass gets it (windshield, portholes, airlock door, helmet, bubble, tug, lounge,
vending, moon rock dome, pillbox).

Run headless (the editor CLOSED):
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "<repo>/ToTheMoon.uproject"
      -run=pythonscript -script="<repo>/Art/FirstPlayable/build_glass_material.py"
import_to_unreal.py (--set FlightDeck or a full run) calls build_windshield_glass() from here, so the two never differ.
Logs 'GLASS before:' and 'GLASS after:' lines.
"""
import unreal

GLASS_PATH = '/Game/Art/FirstPlayable/Materials/M_Windshield_Glass'
DEFAULTS = {'OpacityBase': 0.03, 'OpacityGlint': 0.03, 'EdgeOpacity': 0.10, 'BodyGlow': 0.15}
BODY = unreal.LinearColor(0.2705, 0.5906, 0.7913, 1)        # Earth Sky #8ECAE6, linear
GLINT = unreal.LinearColor(1.0, 0.922, 0.686, 1)            # Starlight #FFF6D8, linear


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


def _describe(m, mel):
    out = [f"blend {m.get_editor_property('blend_mode')}", f"shading {m.get_editor_property('shading_model')}",
           f"lighting {m.get_editor_property('translucency_lighting_mode')}", f"two_sided {m.get_editor_property('two_sided')}"]
    for n in mel.get_scalar_parameter_names(m) if hasattr(mel, 'get_scalar_parameter_names') else []:
        out.append(f'{n} {mel.get_material_default_scalar_parameter_value(m, n)}')
    for n in mel.get_vector_parameter_names(m) if hasattr(mel, 'get_vector_parameter_names') else []:
        out.append(f'{n} {mel.get_material_default_vector_parameter_value(m, n)}')
    out.append(f'{mel.get_num_material_expressions(m)} expressions')
    return ', '.join(out)


def build_windshield_glass(log=None):
    log = log if log is not None else []
    mel = unreal.MaterialEditingLibrary
    eal = unreal.EditorAssetLibrary
    if eal.does_asset_exist(GLASS_PATH):
        m = unreal.load_asset(GLASS_PATH)
        log.append('GLASS before: ' + _describe(m, mel))
    else:
        d, n = GLASS_PATH.rsplit('/', 1)
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(n, d, unreal.Material, unreal.MaterialFactoryNew())
        log.append('GLASS before: (new asset)')
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', False)
    left = _wipe_expressions(m, mel)
    bad = [f'{left} expressions survived the wipe'] if left else []
    made = []

    def node(cls, x, y, **p):
        made.append(cls)
        e = mel.create_material_expression(m, cls, x, y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def sp(name, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=DEFAULTS[name])

    def link(a, ao, b, bi):
        if not mel.connect_material_expressions(a, ao, b, bi):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bi}')

    vc = node(unreal.MaterialExpressionVertexColor, -1000, 200)
    body = node(unreal.MaterialExpressionVectorParameter, -1000, -300, parameter_name='BodyColour', default_value=BODY)
    glow = sp('BodyGlow', -1000, -180)
    glint = node(unreal.MaterialExpressionVectorParameter, -1000, -60, parameter_name='GlassColor', default_value=GLINT)
    bm = node(unreal.MaterialExpressionMultiply, -800, -250)
    lc = node(unreal.MaterialExpressionLinearInterpolate, -600, -150)
    eai = node(unreal.MaterialExpressionEyeAdaptationInverse, -600, 0)
    em = node(unreal.MaterialExpressionMultiply, -400, -100)
    tc = node(unreal.MaterialExpressionTextureCoordinate, -1400, 280)
    tu = node(unreal.MaterialExpressionComponentMask, -1300, 280, r=True, g=False, b=False, a=False)
    half = node(unreal.MaterialExpressionConstant, -1300, 360, r=0.5)
    tsub = node(unreal.MaterialExpressionSubtract, -1200, 300)
    k20 = node(unreal.MaterialExpressionConstant, -1200, 380, r=20.0)
    tmul = node(unreal.MaterialExpressionMultiply, -1100, 300)
    tsat = node(unreal.MaterialExpressionSaturate, -1000, 300)
    gmin = node(unreal.MaterialExpressionMin, -850, 250)
    o0 = sp('OpacityBase', -1000, 320)
    o1 = sp('OpacityGlint', -1000, 400)
    lo = node(unreal.MaterialExpressionLinearInterpolate, -700, 340)
    fr = node(unreal.MaterialExpressionFresnel, -1000, 500, exponent=5.0, base_reflect_fraction=0.0)
    eo = sp('EdgeOpacity', -1000, 600)
    fm = node(unreal.MaterialExpressionMultiply, -700, 520)
    ad = node(unreal.MaterialExpressionAdd, -500, 420)
    sat = node(unreal.MaterialExpressionSaturate, -350, 420)
    for a, ao, b, bi in ((body, '', bm, 'A'), (glow, '', bm, 'B'), (bm, '', lc, 'A'), (glint, '', lc, 'B'), (gmin, '', lc, 'Alpha'),
                         (tc, '', tu, ''), (tu, '', tsub, 'A'), (half, '', tsub, 'B'), (tsub, '', tmul, 'A'), (k20, '', tmul, 'B'),
                         (tmul, '', tsat, ''), (vc, 'A', gmin, 'A'), (tsat, '', gmin, 'B'),
                         (lc, '', em, 'A'), (eai, '', em, 'B'),
                         (o0, '', lo, 'A'), (o1, '', lo, 'B'), (gmin, '', lo, 'Alpha'),
                         (fr, '', fm, 'A'), (eo, '', fm, 'B'), (lo, '', ad, 'A'), (fm, '', ad, 'B'), (ad, '', sat, '')):
        link(a, ao, b, bi)
    if not mel.connect_material_property(em, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Emissive')
    if not mel.connect_material_property(sat, '', unreal.MaterialProperty.MP_OPACITY):
        bad.append('Opacity')
    mel.recompile_material(m)
    stale = _check_expressions(m, mel, len(made), DEFAULTS)
    saved = eal.save_loaded_asset(m, False) if not stale else False
    log.append('GLASS after: ' + _describe(m, mel) + f'; links ok: {not bad} {bad}; '
               f'expressions clean: {not stale} {stale}; saved: {saved}')
    return m


if __name__ != 'glass_lib':                        # import_to_unreal.py execs it as 'glass_lib' and calls the function
    _log = []
    build_windshield_glass(_log)
    for line in _log:
        unreal.log_warning(line)
