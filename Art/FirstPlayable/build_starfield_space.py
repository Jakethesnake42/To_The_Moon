"""Deep Space background for M_Starfield (F4 Review 1, round 2 ruling b). Run INSIDE the open editor (editor-operator):
    py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/build_starfield_space.py"

M_Starfield (/Game/Preflight, built by Tools/Tests/preflight/pf_make_assets.py) is unlit, two-sided, emissive =
T_Sky_Stars x 4, so between the stars space is pure black (0, 0, 0). ArtStyle: space is Deep Space #14172E, never black.
This inserts, in front of Emissive and without touching the star nodes:

    Emissive = <existing star term> + SpaceColour x SpaceStrength x EyeAdaptationInverse

SpaceColour = Deep Space in linear (0.0070, 0.0086, 0.0273). EyeAdaptationInverse undoes the auto exposure, so the
background lands at its swatch on screen whatever the cabin exposure is (the same rule as MI_Palette_Lamp, MI_Palette_Rock's
rim and M_RadarScope, whose Ink face (0.011, 0.011, 0.014) measures 16-25 grey in flight). Expected on screen, through
the windshield with OpacityBase 0.0: about (8-12, 10-16, 30-40), grey 13-22, blue highest. SpaceStrength 1.0 is the one
tuning value: grey under 10 -> 1.5, over 35 -> 0.7.

Idempotent: if the Add (desc 'DeepSpaceBackground') is already wired to Emissive it changes nothing and says so.
Read-only on levels: it lists every open-level actor whose label contains 'Starfield' and the material it renders with.
"""
import unreal

try:
    out
except NameError:
    out = print

PATH = '/Game/Preflight/M_Starfield'
SPACE = (0.0070, 0.0086, 0.0273)   # #14172E sRGB -> linear
STRENGTH = 1.0
MARK = 'DeepSpaceBackground'

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
L = []
mat = unreal.load_asset(PATH)
if mat is None:
    L.append('ERROR %s not found' % PATH)
else:
    emi = unreal.MaterialProperty.MP_EMISSIVE_COLOR
    cur = mel.get_material_property_input_node(mat, emi)
    if isinstance(cur, unreal.MaterialExpressionAdd) and str(cur.get_editor_property('desc')) == MARK:
        L.append('M_Starfield: Deep Space background already in place, nothing changed')
    elif cur is None:
        L.append('M_Starfield: ERROR nothing is wired to Emissive; not changed')
    else:
        try:
            out_name = mel.get_material_property_input_node_output_name(mat, emi)
        except AttributeError:
            out_name = ''
        col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 300)
        col.set_editor_property('parameter_name', 'SpaceColour')
        col.set_editor_property('default_value', unreal.LinearColor(SPACE[0], SPACE[1], SPACE[2], 1.0))
        k = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 480)
        k.set_editor_property('parameter_name', 'SpaceStrength')
        k.set_editor_property('default_value', STRENGTH)
        m1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -450, 350)
        eai = mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, -450, 520)
        m2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 400)
        add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -50, 150)
        add.set_editor_property('desc', MARK)
        ok = [mel.connect_material_expressions(col, '', m1, 'A'),
              mel.connect_material_expressions(k, '', m1, 'B'),
              mel.connect_material_expressions(m1, '', m2, 'A'),
              mel.connect_material_expressions(eai, '', m2, 'B'),
              mel.connect_material_expressions(cur, out_name, add, 'A'),
              mel.connect_material_expressions(m2, '', add, 'B'),
              mel.connect_material_property(add, '', emi)]
        mel.recompile_material(mat)
        saved = eal.save_loaded_asset(mat, False)
        L.append('M_Starfield: Deep Space background added (links ok: %s), SpaceColour %s, SpaceStrength %.2f, saved %s'
                 % (ok, SPACE, STRENGTH, saved))
    L.append('M_Starfield: %d expressions' % mel.get_num_material_expressions(mat))

try:
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if 'Starfield' in a.get_actor_label():
            for c in a.get_components_by_class(unreal.StaticMeshComponent):
                m = c.get_material(0)
                L.append('level actor %s: slot 0 %s' % (a.get_actor_label(), m.get_path_name() if m else None))
except Exception as e:   # no level open (commandlet) or API difference: the material change above still stands
    L.append('level check skipped: %s' % e)

out('STARFIELD\n' + '\n'.join(L))
