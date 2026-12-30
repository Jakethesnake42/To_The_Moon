"""Earth launch E5: the sky gradient, the star fade and the cloud-punch white-out. Run INSIDE the open editor
(editor-operator):
    py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/build_sky_materials.py"

Spec: Docs/Art/EarthLaunch_DomeTerminal_Brief.md Part B, Docs/EarthLaunch_Plan.md "The transition"; keyframes in
Art/FirstPlayable/EarthSky_Keys.csv (written by build_earthsky.py; preview 52_EarthSky_Keyframes.png). Builds, in
/Game/Art/FirstPlayable/Materials (each rebuilt from scratch if it exists; nothing else is touched):

M_SkyGradient  unlit, two-sided, Is Sky. For a sphere around the viewer (the field dome, or the starfield sphere).
    e      = |dot(normalize(WorldPosition - ObjectPositionWS), ObjectOrientation)|   (sine of the elevation against the
             sphere's own +Z, mirrored below the horizon, so the Far layer's rotation carries the horizon)
    sky    = lerp(lerp(HorizonColour, BandColour, smoothstep(0, BandHeight, e)), ZenithColour,
                  smoothstep(BandHeight, ZenithHeight, e))        (ZenithHeight: art Review 3 M2)
    stars  = T_Stars_Sky (UV x1, as M_Starfield; Pillbox Review 2) x StarStrength x StarAlpha
    Emissive = sky x SkyStrength x EyeAdaptationInverse + stars
  Parameters: ZenithColour, BandColour, HorizonColour (linear), BandHeight, ZenithHeight, StarAlpha, StarStrength (4),
  SkyStrength (1). Keep ZenithHeight above BandHeight (every key in the CSV does).
  EyeAdaptationInverse puts the sky on screen at its swatch whatever the exposure (the M_Starfield Deep Space rule);
  SkyStrength is the one tuning value (target from the cockpit: 190-220 grey on the ground, never 255).
MI_Sky_Field   the Ground key (field dome)            MI_Sky_Space   the Swap key (the starfield sphere from peak white)
M_PP_WhiteOut  post process, before tonemapping. Whitens only the pixels where the punch shell is the visible surface:
    shell  = (CustomStencil == StencilValue) and (SceneDepth + 10 cm >= CustomDepth)
    out    = lerp(PostProcessInput0, WhiteColour x EyeAdaptationInverse, WhiteAlpha x shell)
  Never the cabin: the cabin hides the shell in SceneDepth. Needs Project Settings > Rendering > Custom Depth-Stencil
  Pass = Enabled with Stencil, and SM_Cloud_PunchShell's actor: Render CustomDepth on, CustomDepth Stencil Value 1,
  Cast Shadow off. Parameters WhiteAlpha (0; the code runs 0 -> 0.85 -> 0 over 1.5 s), WhiteColour (Starlight x 0.85),
  StencilValue (1).
MI_PP_WhiteOut its instance (put it in the white-out PPV's blendables; code drives a MID of it).

The first run is the real test of this script (written offline): read the log. Any 'links ok' False names the node
pair to wire by hand from the formulas above.
"""
import unreal

try:
    out
except NameError:
    out = print

DIR = '/Game/Art/FirstPlayable/Materials'
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
L = []


def lc(r, g, b):
    return unreal.LinearColor(r, g, b, 1.0)


# the keys (linear), from EarthSky_Keys.csv
GROUND = dict(ZenithColour=lc(0.2705, 0.5906, 0.7913), BandColour=lc(0.4342, 0.6867, 0.8228),
              HorizonColour=lc(0.5520, 0.7682, 0.8632), BandHeight=0.30, ZenithHeight=1.0, StarAlpha=0.0)
SWAP = dict(ZenithColour=lc(0.2705, 0.5906, 0.7913), BandColour=lc(0.4342, 0.6867, 0.8228),
            HorizonColour=lc(0.5520, 0.7682, 0.8632), BandHeight=0.25, ZenithHeight=0.9, StarAlpha=0.0)
STARLIGHT_085 = lc(0.85, 0.784, 0.583)


def fresh_material(name):
    path = f'{DIR}/{name}'
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = at.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())
    return m


def node(m, cls, x, y, **props):
    n = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def link(ok, a, a_out, b, b_in):
    r = mel.connect_material_expressions(a, a_out, b, b_in)
    if not r:
        ok.append(f'{a.get_class().get_name()}.{a_out or "out"} -> {b.get_class().get_name()}.{b_in or "in"}')
    return r


def sparam(m, name, val, x, y):
    return node(m, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)


def vparam(m, name, val, x, y):
    return node(m, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=val)


def try_set(obj, prop, values):
    for v in values:
        try:
            obj.set_editor_property(prop, v)
            return str(v)
        except Exception:
            continue
    return 'NOT SET'


# ---------------------------------------------------------------- M_SkyGradient
m = fresh_material('M_SkyGradient')
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)
L.append('M_SkyGradient Is Sky: ' + try_set(m, 'is_sky', [True]))
bad = []
wp = node(m, unreal.MaterialExpressionWorldPosition, -1500, 0)
op = node(m, unreal.MaterialExpressionObjectPositionWS, -1500, 120)
oo = node(m, unreal.MaterialExpressionObjectOrientation, -1500, 240)
sub = node(m, unreal.MaterialExpressionSubtract, -1300, 40)
nrm = node(m, unreal.MaterialExpressionNormalize, -1150, 40)
dot = node(m, unreal.MaterialExpressionDotProduct, -1000, 120)
ab = node(m, unreal.MaterialExpressionAbs, -870, 120)
c0 = node(m, unreal.MaterialExpressionConstant, -870, 260, r=0.0)
zh = sparam(m, 'ZenithHeight', 1.0, -870, 340)
bh = sparam(m, 'BandHeight', 0.30, -870, 420)
s1 = node(m, unreal.MaterialExpressionSmoothStep, -650, 200)
s2 = node(m, unreal.MaterialExpressionSmoothStep, -650, 380)
hz = vparam(m, 'HorizonColour', GROUND['HorizonColour'], -650, -300)
bd = vparam(m, 'BandColour', GROUND['BandColour'], -650, -150)
zn = vparam(m, 'ZenithColour', GROUND['ZenithColour'], -450, -300)
l1 = node(m, unreal.MaterialExpressionLinearInterpolate, -420, -120)
l2 = node(m, unreal.MaterialExpressionLinearInterpolate, -220, -120)
ss = sparam(m, 'SkyStrength', 1.0, -220, 40)
eai = node(m, unreal.MaterialExpressionEyeAdaptationInverse, -220, 140)
m1 = node(m, unreal.MaterialExpressionMultiply, -40, -60)
m2 = node(m, unreal.MaterialExpressionMultiply, 100, -20)
# Pillbox Review 2: the stars are T_Stars_Sky (build_star_sky.py / import_star_sky.py), once over the sphere
tc = node(m, unreal.MaterialExpressionTextureCoordinate, -650, 600, u_tiling=1.0, v_tiling=1.0)
tx = node(m, unreal.MaterialExpressionTextureSample, -450, 600, texture=unreal.load_asset('/Game/Art/FirstPlayable/Textures/T_Stars_Sky'))
st = sparam(m, 'StarStrength', 4.0, -450, 780)
sa = sparam(m, 'StarAlpha', 0.0, -450, 860)
m3 = node(m, unreal.MaterialExpressionMultiply, -220, 640)
m4 = node(m, unreal.MaterialExpressionMultiply, -60, 700)
add = node(m, unreal.MaterialExpressionAdd, 260, 100)
for a_, ao, b_, bi in ((wp, '', sub, 'A'), (op, '', sub, 'B'), (sub, '', nrm, ''), (nrm, '', dot, 'A'), (oo, '', dot, 'B'),
                       (dot, '', ab, ''),
                       (c0, '', s1, 'Min'), (bh, '', s1, 'Max'), (ab, '', s1, 'Value'),
                       (bh, '', s2, 'Min'), (zh, '', s2, 'Max'), (ab, '', s2, 'Value'),
                       (hz, '', l1, 'A'), (bd, '', l1, 'B'), (s1, '', l1, 'Alpha'),
                       (l1, '', l2, 'A'), (zn, '', l2, 'B'), (s2, '', l2, 'Alpha'),
                       (l2, '', m1, 'A'), (ss, '', m1, 'B'), (m1, '', m2, 'A'), (eai, '', m2, 'B'),
                       (tc, '', tx, 'UVs'), (tx, 'RGB', m3, 'A'), (st, '', m3, 'B'), (m3, '', m4, 'A'), (sa, '', m4, 'B'),
                       (m2, '', add, 'A'), (m4, '', add, 'B')):
    link(bad, a_, ao, b_, bi)
if not mel.connect_material_property(add, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    bad.append('Add -> Emissive')
mel.recompile_material(m)
eal.save_loaded_asset(m, False)
L.append(f'M_SkyGradient: {mel.get_num_material_expressions(m)} expressions, links ok: {not bad} {bad}')


def make_mi(name, parent, vals):
    path = f'{DIR}/{name}'
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        at.create_asset(name, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, v in vals.items():
        if isinstance(v, unreal.LinearColor):
            mel.set_material_instance_vector_parameter_value(mi, k, v)
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, False)
    L.append(f'{name}: parent {parent.get_name()}, ' + ', '.join(f'{k} {v}' for k, v in vals.items()))
    return mi


make_mi('MI_Sky_Field', m, GROUND)
make_mi('MI_Sky_Space', m, SWAP)

# ---------------------------------------------------------------- M_PP_WhiteOut
p = fresh_material('M_PP_WhiteOut')
L.append('M_PP_WhiteOut domain: ' + try_set(p, 'material_domain', [unreal.MaterialDomain.MD_POST_PROCESS]))
loc = [getattr(unreal.BlendableLocation, n) for n in ('BL_SCENE_COLOR_BEFORE_BLOOM', 'BL_SCENE_COLOR_AFTER_DOF',
                                                     'BL_BEFORE_TONEMAPPING') if hasattr(unreal.BlendableLocation, n)]
L.append('M_PP_WhiteOut blendable location: ' + try_set(p, 'blendable_location', loc))
bad = []
SID = unreal.SceneTextureId


def scene_tex(tid, x, y):
    return node(p, unreal.MaterialExpressionSceneTexture, x, y, scene_texture_id=tid)


ppi = scene_tex(SID.PPI_POST_PROCESS_INPUT0, -1100, -200)
cst = scene_tex(SID.PPI_CUSTOM_STENCIL, -1100, 0)
cdp = scene_tex(SID.PPI_CUSTOM_DEPTH, -1100, 200)
sdp = scene_tex(SID.PPI_SCENE_DEPTH, -1100, 400)
rgb = node(p, unreal.MaterialExpressionComponentMask, -850, -200, r=True, g=True, b=True, a=False)
sR = node(p, unreal.MaterialExpressionComponentMask, -850, 0, r=True, g=False, b=False, a=False)
cR = node(p, unreal.MaterialExpressionComponentMask, -850, 200, r=True, g=False, b=False, a=False)
dR = node(p, unreal.MaterialExpressionComponentMask, -850, 400, r=True, g=False, b=False, a=False)
sv = sparam(p, 'StencilValue', 1.0, -850, 80)
d1 = node(p, unreal.MaterialExpressionSubtract, -680, 20)
a1 = node(p, unreal.MaterialExpressionAbs, -560, 20)
o1 = node(p, unreal.MaterialExpressionOneMinus, -450, 20)
t1 = node(p, unreal.MaterialExpressionSaturate, -340, 20)
tol = node(p, unreal.MaterialExpressionConstant, -850, 500, r=10.0)
ad1 = node(p, unreal.MaterialExpressionAdd, -680, 420)
d2 = node(p, unreal.MaterialExpressionSubtract, -560, 300)
k1 = node(p, unreal.MaterialExpressionConstant, -560, 420, r=0.1)
mk = node(p, unreal.MaterialExpressionMultiply, -450, 300)
t2 = node(p, unreal.MaterialExpressionSaturate, -340, 300)
wa = sparam(p, 'WhiteAlpha', 0.0, -340, 160)
ma = node(p, unreal.MaterialExpressionMultiply, -200, 100)
mb = node(p, unreal.MaterialExpressionMultiply, -80, 160)
wc = vparam(p, 'WhiteColour', STARLIGHT_085, -340, -360)
eai = node(p, unreal.MaterialExpressionEyeAdaptationInverse, -340, -250)
mw = node(p, unreal.MaterialExpressionMultiply, -160, -300)
lp = node(p, unreal.MaterialExpressionLinearInterpolate, 80, -150)
for a_, ao, b_, bi in ((ppi, 'Color', rgb, ''), (cst, 'Color', sR, ''), (cdp, 'Color', cR, ''), (sdp, 'Color', dR, ''),
                       (sR, '', d1, 'A'), (sv, '', d1, 'B'), (d1, '', a1, ''), (a1, '', o1, ''), (o1, '', t1, ''),
                       (dR, '', ad1, 'A'), (tol, '', ad1, 'B'), (ad1, '', d2, 'A'), (cR, '', d2, 'B'),
                       (d2, '', mk, 'A'), (k1, '', mk, 'B'), (mk, '', t2, ''),
                       (wa, '', ma, 'A'), (t1, '', ma, 'B'), (ma, '', mb, 'A'), (t2, '', mb, 'B'),
                       (wc, '', mw, 'A'), (eai, '', mw, 'B'),
                       (rgb, '', lp, 'A'), (mw, '', lp, 'B'), (mb, '', lp, 'Alpha')):
    link(bad, a_, ao, b_, bi)
if not mel.connect_material_property(lp, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    bad.append('Lerp -> Emissive')
mel.recompile_material(p)
eal.save_loaded_asset(p, False)
L.append(f'M_PP_WhiteOut: {mel.get_num_material_expressions(p)} expressions, links ok: {not bad} {bad}')
make_mi('MI_PP_WhiteOut', p, {'WhiteAlpha': 0.0, 'StencilValue': 1.0})

out('SKY MATERIALS\n' + '\n'.join(L))
