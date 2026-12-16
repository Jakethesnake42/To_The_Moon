# Stage 4 (arrival and unload) assets in /Game/Arrival plus crate type settings (editor-operator).
# Re-runnable: existing assets are updated, not recreated. Run through Tools/Tests/bridge_runpy.sh.
L = []
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
P = '/Game/Arrival'
M = '/Game/Art/FirstPlayable/Meshes/'
def mesh(n): return unreal.load_asset(M + n)
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r): return unreal.Rotator(roll=r, pitch=p, yaw=y)
saved = []

def get_or_create(name, factory, acls):
    full = P + '/' + name
    if eal.does_asset_exist(full):
        return unreal.load_asset(full)
    a = at.create_asset(name, P, acls, factory)
    L.append('created ' + full)
    return a

def save(a):
    eal.save_loaded_asset(a, False); saved.append(a.get_path_name())

# --- depot paint: flat colour instances of the engine's BasicShapeMaterial (Color param, linear values)
def flat_mi(name, rgb):
    mi = get_or_create(name, unreal.MaterialInstanceConstantFactoryNew(), unreal.MaterialInstanceConstant)
    MEL.set_material_instance_parent(mi, unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))
    MEL.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    MEL.update_material_instance(mi)
    save(mi)
    return mi
flat_mi('MI_Depot_Teal', (0.02, 0.22, 0.24))        # company teal: deck, desk, sign board
flat_mi('MI_Depot_Orange', (0.90, 0.25, 0.03))      # company orange: railings, sign text backing
flat_mi('MI_Depot_PadHiVis', (1.0, 0.584, 0.046))   # painted DELIVERIES pad (same Hi-Vis as the straps)

# --- damaged crate look: the kit palette texture tinted red with a dim red glow, one instance per crate type
mat = get_or_create('M_Crate_Damaged', unreal.MaterialFactoryNew(), unreal.Material)
MEL.delete_all_material_expressions(mat)
pal = MEL.get_material_instance_texture_parameter_value(unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Palette'), 'PaletteColor')
tx = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
tx.set_editor_property('parameter_name', 'PaletteColor'); tx.set_editor_property('texture', pal)
desat = MEL.create_material_expression(mat, unreal.MaterialExpressionDesaturation, -450, 0)
frac = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, 250)
frac.set_editor_property('r', 0.6)
tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, 200)
tint.set_editor_property('parameter_name', 'DamageTint'); tint.set_editor_property('default_value', unreal.LinearColor(1.0, 0.18, 0.12, 1.0))
mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 0)
glow = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 200)
glow.set_editor_property('const_b', 0.15)
rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -200, 350)
rough.set_editor_property('r', 0.9)
MEL.connect_material_expressions(tx, 'RGB', desat, '')
MEL.connect_material_expressions(frac, '', desat, 'Fraction')
MEL.connect_material_expressions(desat, '', mul, 'A')
MEL.connect_material_expressions(tint, '', mul, 'B')
MEL.connect_material_expressions(tint, '', glow, 'A')
MEL.connect_material_property(mul, '', unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(mat)
save(mat)

# Decided thresholds (cm/s along the contact normal) and a damaged instance per type
TYPES = {'Small': (700.0, (1.0, 0.20, 0.10)), 'Standard': (500.0, (1.0, 0.16, 0.12)),
         'Fragile': (300.0, (1.0, 0.10, 0.18)), 'Heavy': (350.0, (0.95, 0.22, 0.08))}
for n, (thr, rgb) in TYPES.items():
    mi = get_or_create('MI_Crate_Damaged_' + n, unreal.MaterialInstanceConstantFactoryNew(), unreal.MaterialInstanceConstant)
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_vector_parameter_value(mi, 'DamageTint', unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    MEL.update_material_instance(mi)
    save(mi)
    t = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_' + n)
    t.set_editor_property('HardImpactThresholdCmS', thr)
    t.set_editor_property('DamagedMaterial', mi)
    save(t)
    L.append('%s: threshold %.0f damaged %s' % (n, t.get_editor_property('HardImpactThresholdCmS'), t.get_editor_property('DamagedMaterial').get_name()))

# --- SIGN FOR DELIVERY button: console-kit button, green cap, label in front of it
f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', unreal.DeliverySignButton)
bp = get_or_create('BP_DeliverySignButton', f, unreal.Blueprint)
c = unreal.get_default_object(bp.generated_class())
c.get_editor_property('BaseMesh').set_editor_property('static_mesh', mesh('SM_Ctrl_Button_Base'))
c.get_editor_property('MovingMesh').set_editor_property('static_mesh', mesh('SM_Ctrl_Button_Cap_Green'))
uz = c.get_editor_property('UseZone')
uz.set_editor_property('box_extent', V(14, 14, 9)); uz.set_editor_property('relative_location', V(0, 0, 4))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
c = unreal.get_default_object(bp.generated_class())
L.append('BP_DeliverySignButton: base %s cap %s usezone %s @ %s buzzer %s' % (
    c.get_editor_property('BaseMesh').static_mesh.get_name(), c.get_editor_property('MovingMesh').static_mesh.get_name(),
    c.get_editor_property('UseZone').get_editor_property('box_extent'), c.get_editor_property('UseZone').get_editor_property('relative_location'),
    c.get_editor_property('BuzzerSound')))

out('AR_ASSETS\n' + '\n'.join(L) + '\nSAVED ' + ' '.join(saved))
