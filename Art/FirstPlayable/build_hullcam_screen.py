"""M_HullCamScreen and RT_HullCam: the Hull-O-Vision screen, CLEAR since Jake's call (20 Dec 2026: "remove the visual
filter so the picture is more clear"). Used by the cockpit monitor and the docking station's screen (same material).

Before (F6d, EVA_Brief 23): barrel 0.06, the feed's luminance posterized to 5 steps of Ink / ScopeAmber_Glow / Starlight,
scanlines every other line at 60 %, a 160 x 120 feed, Brightness 1.6.
Now: the feed in full colour, undistorted, no steps, no scanlines:
    col = pow(saturate(Feed), FeedGamma)          (the capture is FinalColorLDR, display-encoded: back to linear)
  kept: the channel label top left (T_UI_HullCamLabels, Starlight with an Ink drop shadow), the rounded-rectangle edge
  (now a 3 % fade to Ink), PowerOn (the dot that opens into the picture), Roll (the channel-change roll).
  Emissive = col x Brightness (1.0) x EyeAdaptationInverse.
  Parameters: Feed, Labels, Channel, PowerOn, Roll, Brightness 1.0, FeedGamma 2.2, InkUV, StarUV.
  FeedGamma: if the feed looks dark and contrasty on the screen, 1.0; washed out, 2.2 (the default).
RT_HullCam (the cockpit monitor's feed asset): 512 x 384 RGBA8 (was 160 x 120). The docking station makes its own target
in C++ (TTMHullCam::MakeFeedTarget, FeedWidth / FeedHeight in Source/ToTheMoon/Flight/HullCamMount.h).

In the open editor: py "<repo>/Art/FirstPlayable/build_hullcam_screen.py" (rebuilds both, logs 'HULLCAM' lines; then
save). import_to_unreal.py (--set F6d / F7aFix) calls the same functions.
"""
import csv
import os
import unreal

SRC = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/') if '__file__' in globals() else \
    'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
ROOT = '/Game/Art/FirstPlayable'
TEX_DIR, MAT_DIR = ROOT + '/Textures', ROOT + '/Materials'
FEED_W, FEED_H = 512, 384

HCS_HLSL = r"""
// M_HullCamScreen, clear (Jake, 20 Dec 2026). UV = the screen slot's 0-1 UV (U right, V down). Returns the emissive colour.
float3 raw = Texture2DSample(Feed, FeedSampler, float2(UV.x, frac(UV.y + Roll))).rgb;
float3 col = pow(saturate(raw), FeedGamma);                               // FinalColorLDR is display-encoded
// the channel name, top left: the label atlas (8 rows = EHullCamChannel: AUTO, 1 DOOR .. 5 NOSE, DOCK, blank),
// Starlight with a small Ink drop shadow
float2 lsz = float2(0.40, 8.0 / 120.0);
float2 lu = (UV - 0.075 - float2(1.0 / 160.0, 1.0 / 120.0)) / lsz;
if (lu.x >= 0.0 && lu.x < 1.0 && lu.y >= 0.0 && lu.y < 1.0)
    if (Texture2DSample(Labels, LabelsSampler, float2(lu.x, (Channel + lu.y) / 8.0)).a > 0.5) col = InkC;
lu = (UV - 0.075) / lsz;
if (lu.x >= 0.0 && lu.x < 1.0 && lu.y >= 0.0 && lu.y < 1.0)
    if (Texture2DSample(Labels, LabelsSampler, float2(lu.x, (Channel + lu.y) / 8.0)).a > 0.5) col = StarC;
// the rounded-rectangle edge, a narrow fade to Ink
float2 p = (UV - 0.5) * float2(4.0, 3.0);
float2 q = abs(p) - float2(1.5, 1.0);
float sdf = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.5;
col = lerp(InkC, col, saturate(-sdf / 0.03));
// PowerOn: 0 off (Ink); 0-0.3 a Starlight dot grows into a line across; 0.3-1 the line opens into the picture
float pw = saturate(PowerOn);
float w = saturate(pw / 0.3);
float h = saturate((pw - 0.3) / 0.7);
float2 d = abs(UV - 0.5);
float m = (d.x < 0.5 * w && d.y < max(0.5 * h, 0.006)) ? 1.0 : 0.0;
float3 o = lerp(InkC, lerp(StarC, col, h), m);
o += StarC * exp(-dot(d, d) * 4000.0) * (1.0 - h) * step(0.001, pw);    // the dot
return o;
"""


def build_feed_target(log):
    eal = unreal.EditorAssetLibrary
    p = TEX_DIR + '/RT_HullCam'
    rt = unreal.load_asset(p) if eal.does_asset_exist(p) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'RT_HullCam', TEX_DIR, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    before = f'{rt.get_editor_property("size_x")} x {rt.get_editor_property("size_y")}'
    rt.set_editor_property('size_x', FEED_W)
    rt.set_editor_property('size_y', FEED_H)
    rt.set_editor_property('render_target_format', unreal.TextureRenderTargetFormat.RTF_RGBA8)
    rt.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    rt.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    rt.set_editor_property('clear_color', unreal.LinearColor(0, 0, 0, 1))
    rt.modify()
    log.append(f'HULLCAM RT_HullCam: {before} -> {FEED_W} x {FEED_H} RGBA8, clamp')
    return rt


def build_hullcam_screen_material(log, rt=None):
    mel = unreal.MaterialEditingLibrary
    eal = unreal.EditorAssetLibrary
    at = unreal.AssetToolsHelpers.get_asset_tools()
    if rt is None:
        rt = unreal.load_asset(TEX_DIR + '/RT_HullCam')
    labels = unreal.load_asset(TEX_DIR + '/Icons/T_UI_HullCamLabels')
    tex_col = unreal.load_asset(TEX_DIR + '/T_Palette_BaseColor')
    if not isinstance(labels, unreal.Texture2D):
        log.append('HULLCAM NOTE T_UI_HullCamLabels missing: M_HullCamScreen not built (run build_f6d_textures.py, then --set F6d)')
        return None
    p = MAT_DIR + '/M_HullCamScreen'
    mat = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset('M_HullCamScreen', MAT_DIR, unreal.Material,
                                                                                unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    with open(f'{SRC}/Textures/Palette.csv', newline='') as f:
        uv = {r['Name']: (float(r['U']), float(r['V'])) for r in csv.DictReader(f)}
    bad = []

    def link(a, ao, b, bi):
        if not mel.connect_material_expressions(a, ao, b, bi):
            bad.append(f'{a.get_name()}.{ao} -> {b.get_name()}.{bi}')
    cells = []
    for k, (pn, sw) in enumerate((('InkUV', 'Ink'), ('StarUV', 'Starlight'))):
        vp = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1300, -200 + 220 * k)
        vp.set_editor_property('parameter_name', pn)
        vp.set_editor_property('default_value', unreal.LinearColor(uv[sw][0], 1.0 - uv[sw][1], 0, 0))
        mk = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1100, -200 + 220 * k)
        mk.set_editor_property('r', True); mk.set_editor_property('g', True)
        mk.set_editor_property('b', False); mk.set_editor_property('a', False)
        ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -900, -200 + 220 * k)
        ts.set_editor_property('texture', tex_col)
        ts.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        link(vp, '', mk, '')
        link(mk, '', ts, 'UVs')
        cells.append(ts)
    uvn = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -500)
    feed = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -900, 500)
    feed.set_editor_property('parameter_name', 'Feed')
    feed.set_editor_property('texture', rt)
    lab = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -900, 650)
    lab.set_editor_property('parameter_name', 'Labels')
    lab.set_editor_property('texture', labels)
    scal = {}
    for k, (pn, dv) in enumerate((('Channel', 1.0), ('PowerOn', 1.0), ('Roll', 0.0), ('Brightness', 1.0), ('FeedGamma', 2.2))):
        sp = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 800 + 120 * k)
        sp.set_editor_property('parameter_name', pn)
        sp.set_editor_property('default_value', dv)
        scal[pn] = sp
    cu = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, 200)
    cu.set_editor_property('code', HCS_HLSL)
    cu.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cu.set_editor_property('description', 'HullCamScreen (clear)')
    names = ['UV', 'Feed', 'Labels', 'Channel', 'PowerOn', 'Roll', 'FeedGamma', 'InkC', 'StarC']
    ins = []
    for n_ in names:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n_)
        ins.append(ci)
    cu.set_editor_property('inputs', ins)
    for src_, n_ in ((uvn, 'UV'), (feed, 'Feed'), (lab, 'Labels'), (scal['Channel'], 'Channel'),
                     (scal['PowerOn'], 'PowerOn'), (scal['Roll'], 'Roll'), (scal['FeedGamma'], 'FeedGamma')):
        link(src_, '', cu, n_)
    for ts, n_ in zip(cells, ('InkC', 'StarC')):
        link(ts, 'RGB', cu, n_)
    m1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 200)
    link(cu, '', m1, 'A')
    link(scal['Brightness'], '', m1, 'B')
    eai = mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, -150, 400)
    m2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 50, 200)
    link(m1, '', m2, 'A')
    link(eai, '', m2, 'B')
    if not mel.connect_material_property(m2, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        bad.append('Emissive')
    mel.recompile_material(mat)
    mat.modify()
    log.append(f'HULLCAM M_HullCamScreen: clear full colour (no posterize, amber or scanlines, no barrel), pow(feed, '
               f'FeedGamma 2.2) x Brightness 1.0 x EyeAdaptationInverse, labels, 3 % edge, PowerOn, Roll; links ok: {not bad} {bad}')
    return mat


if __name__ != 'hullcam_lib':                      # import_to_unreal.py execs it as 'hullcam_lib'
    _log = []
    _rt = build_feed_target(_log)
    build_hullcam_screen_material(_log, _rt)
    _log.append('HULLCAM done: save RT_HullCam and M_HullCamScreen (File > Save All)')
    for line in _log:
        unreal.log_warning(line)
