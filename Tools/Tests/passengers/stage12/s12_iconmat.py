# M_PaxIcon: Icon texture RGB x Brightness x EyeAdaptationInverse (exposure-independent, like a sticker) -> Emissive, A -> Opacity Mask (unlit, masked, two-sided). Rebuilds the graph.
import unreal
MEL = unreal.MaterialEditingLibrary
try:
    out
except NameError:
    out = print
B = float(globals().get('BRIGHT', 1.0))
m = unreal.load_asset('/Game/Passengers/M_PaxIcon')
MEL.delete_all_material_expressions(m)
t = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
t.set_editor_property('parameter_name', 'Icon')
t.set_editor_property('texture', unreal.load_asset('/Game/Art/FirstPlayable/Textures/Icons/T_Mood_Fine'))
t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
s = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 250)
s.set_editor_property('parameter_name', 'Brightness'); s.set_editor_property('default_value', B)
mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 0)
MEL.connect_material_expressions(t, 'RGB', mul, 'A'); MEL.connect_material_expressions(s, '', mul, 'B')
eai = MEL.create_material_expression(m, unreal.MaterialExpressionEyeAdaptationInverse, -500, 400)
mul2 = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -50, 100)
MEL.connect_material_expressions(mul, '', mul2, 'A'); MEL.connect_material_expressions(eai, '', mul2, 'B')
MEL.connect_material_property(mul2, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(t, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_asset('/Game/Passengers/M_PaxIcon')
out('M_PaxIcon rebuilt, Brightness %.2f' % B)
