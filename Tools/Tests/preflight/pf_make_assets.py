# Stage 3 pre-flight Blueprints in /Game/Preflight (editor-operator). Re-runnable: existing assets are updated, not recreated.
L = []
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
P = '/Game/Preflight'
M = '/Game/Art/FirstPlayable/Meshes/'
def mesh(n): return unreal.load_asset(M + n)
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r): return unreal.Rotator(roll=r, pitch=p, yaw=y)
saved = []

def get_or_create(name, cls, factory, acls):
    full = P + '/' + name
    if eal.does_asset_exist(full):
        return unreal.load_asset(full)
    a = at.create_asset(name, P, acls, factory)
    L.append('created ' + full)
    return a

def bp_of(name, parent):
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', parent)
    bp = get_or_create(name, None, f, unreal.Blueprint)
    return bp, unreal.get_default_object(bp.generated_class())

def finish(bp, cdo_check):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    L.append('%s: %s' % (bp.get_name(), cdo_check(cdo)))
    eal.save_loaded_asset(bp, False); saved.append(bp.get_path_name())

def sm(cdo, comp, m, loc=None, rot=None):
    c = cdo.get_editor_property(comp)
    c.set_editor_property('static_mesh', m)
    if loc is not None: c.set_editor_property('relative_location', loc)
    if rot is not None: c.set_editor_property('relative_rotation', rot)
    return c

def add_comp(bp, cls, name):
    handles = sds.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        o = SDL.get_object(SDL.get_data(h))
        if o and o.get_class() == cls.static_class():
            return o
    p = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=cls, blueprint_context=bp)
    nh, fail = sds.add_new_subobject(p)
    if fail: L.append('add %s failed: %s' % (name, fail))
    sds.rename_subobject(nh, name)
    return SDL.get_object(SDL.get_data(nh))

def mname(c, comp):
    m = c.get_editor_property(comp).get_editor_property('static_mesh')
    return m.get_name() if m else None

# Hi-Vis material instance for the strap band and the painted cart bay
mi = get_or_create('MI_StrapHiVis', None, unreal.MaterialInstanceConstantFactoryNew(), unreal.MaterialInstanceConstant)
unreal.MaterialEditingLibrary.set_material_instance_parent(mi, unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))
unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(1.0, 0.584, 0.046, 1.0))  # #FFC93C in linear
unreal.MaterialEditingLibrary.update_material_instance(mi)
eal.save_loaded_asset(mi, False); saved.append(mi.get_path_name())

# Check button
bp, c = bp_of('BP_CheckButton', unreal.PreflightCheckButton)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Button_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Button_Cap_HiVis'))
c.set_editor_property('UnsignedCapMesh', mesh('SM_Ctrl_Button_Cap_HiVis'))
c.set_editor_property('SignedCapMesh', mesh('SM_Ctrl_Button_Cap_Green'))
lab = c.get_editor_property('Label')
lab.set_editor_property('relative_location', V(13, 0, 1))   # placed with +Z out of the wall and +X down: label under the cap
lab.set_editor_property('world_size', 6.0)
lab.set_editor_property('text_render_color', unreal.Color(r=32, g=36, b=44, a=255))   # ink on the cream walls (white was unreadable)
finish(bp, lambda d: 'base %s cap %s unsigned %s signed %s label %s' % (mname(d, 'BaseMesh'), mname(d, 'MovingMesh'), d.get_editor_property('UnsignedCapMesh').get_name(), d.get_editor_property('SignedCapMesh').get_name(), d.get_editor_property('Label').get_editor_property('relative_location')))

# Launch key
bp, c = bp_of('BP_LaunchKey', unreal.LaunchKey)
sm(c, 'BaseMesh', mesh('SM_Ctrl_LaunchKey_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_LaunchKey'), V(0, 0, 3))
finish(bp, lambda d: 'base %s key %s' % (mname(d, 'BaseMesh'), mname(d, 'MovingMesh')))

# Gyro toggle: arm rests at +25 pitch (off), flips to -25 (on)
bp, c = bp_of('BP_GyroToggle', unreal.GyroToggle)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Toggle_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Toggle_Arm'), V(0, 0, 2.5), R(25, 0, 0))
c.set_editor_property('MovingActiveRotation', R(-50, 0, 0))
finish(bp, lambda d: 'base %s arm %s' % (mname(d, 'BaseMesh'), mname(d, 'MovingMesh')))

# Hold door
bp, c = bp_of('BP_HoldDoor', unreal.HoldDoor)
sm(c, 'LeafMesh', mesh('SM_Hold_DoorLeaf'))
c.set_editor_property('OpenOffset', V(0, -190, 0))
finish(bp, lambda d: 'leaf %s open %s' % (mname(d, 'LeafMesh'), d.get_editor_property('OpenOffset')))

# Door button and latch lever
bp, c = bp_of('BP_DoorButton', unreal.HoldDoorControl)
c.set_editor_property('ControlRole', unreal.HoldDoorControlRole.DOOR_BUTTON)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Button_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Button_Cap_HiVis'))
finish(bp, lambda d: 'role %s' % d.get_editor_property('ControlRole'))
bp, c = bp_of('BP_DoorLatch', unreal.HoldDoorControl)
c.set_editor_property('ControlRole', unreal.HoldDoorControlRole.LATCH_LEVER)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Lever_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Lever_Handle'), V(0, 0, 5), R(20, 0, 0))
c.set_editor_property('MovingActiveOffset', V(0, 0, 0))
c.set_editor_property('MovingActiveRotation', R(-40, 0, 0))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(12, 12, 20)); uz.set_editor_property('relative_location', V(0, 0, 18))
finish(bp, lambda d: 'role %s handle %s' % (d.get_editor_property('ControlRole'), mname(d, 'MovingMesh')))

# Tie-down point: the D-ring is in the floor mesh; band = engine cube with the Hi-Vis MI
bp, c = bp_of('BP_TieDownPoint', unreal.TieDownPoint)
c.set_editor_property('StrapBandMesh', unreal.load_asset('/Engine/BasicShapes/Cube'))
for b in ('BandRise', 'BandTop'):
    comp = c.get_editor_property(b); comp.set_editor_property('override_materials', [mi])
finish(bp, lambda d: 'band %s mat %s' % (d.get_editor_property('StrapBandMesh').get_name(), d.get_editor_property('BandTop').get_editor_property('override_materials')))

# Cart bay clamp lever (BayBox is set per placed instance)
bp, c = bp_of('BP_CartBay', unreal.CartBay)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Lever_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Lever_Handle'), V(0, 0, 5), R(20, 0, 0))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(12, 12, 20)); uz.set_editor_property('relative_location', V(0, 0, 18))
finish(bp, lambda d: 'lever %s' % mname(d, 'MovingMesh'))

# Fuel port, option (a) (stage 3d): the socket keeps the port's axes (+X = out of the hull, so the C++ default pop
# velocity (140,0,120) throws the nozzle out onto the dock) and NozzlePlugRotation turns the nozzle 180 so its spout
# (+X) points into the port.
bp, c = bp_of('BP_FuelPort', unreal.FuelPortSocket)
sm(c, 'BaseMesh', mesh('SM_Fuel_ShipPort'))
ns = c.get_editor_property('NozzleSocket')
ns.set_editor_property('relative_location', V(60, 0, -11)); ns.set_editor_property('relative_rotation', R(0, 0, 0))
c.set_editor_property('NozzlePlugRotation', R(0, 180, 0))
c.set_editor_property('PopVelocityCmS', V(140, 0, 120))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(15, 32, 32)); uz.set_editor_property('relative_location', V(5, 0, 0))
finish(bp, lambda d: 'port %s socket %s %s plugrot %s pop %s' % (mname(d, 'BaseMesh'), d.get_editor_property('NozzleSocket').get_editor_property('relative_location'), d.get_editor_property('NozzleSocket').get_editor_property('relative_rotation'), d.get_editor_property('NozzlePlugRotation'), d.get_editor_property('PopVelocityCmS')))

# Hold cart stand-in (mass/friction/phys mat left to AHoldCart's code)
bp, c = bp_of('BP_HoldCart', unreal.HoldCart)
cm = sm(c, 'CrateMesh', mesh('SM_Crate_Standard'))
cm.set_editor_property('relative_scale3d', V(1.0, 0.76, 0.667))
c.set_editor_property('SecuredGrabRefusal', 'Clamped')
ci = add_comp(bp, unreal.CargoItemComponent, 'CargoItem')
ci.set_editor_property('ManifestId', 'CART'); ci.set_editor_property('bCountsOnManifest', False)
tr = add_comp(bp, unreal.TextRenderComponent, 'CartLabel')
tr.set_editor_property('text', 'CART'); tr.set_editor_property('world_size', 30.0)
tr.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
tr.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
tr.set_editor_property('text_render_color', unreal.Color(r=20, g=20, b=20, a=255))
tr.set_editor_property('relative_location', V(0, 0, 91)); tr.set_editor_property('relative_rotation', R(90, 0, 0))
tr.set_editor_property('relative_scale3d', V(1.0, 1.0 / 0.76, 1.0))
tr.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
finish(bp, lambda d: 'mesh %s scale %s refusal %s mass %s' % (mname(d, 'CrateMesh'), d.get_editor_property('CrateMesh').get_editor_property('relative_scale3d'), d.get_editor_property('SecuredGrabRefusal'), d.get_editor_property('MassKg')))

# Fuel nozzle prop
bp, c = bp_of('BP_FuelNozzle', unreal.CargoCrate)
sm(c, 'CrateMesh', mesh('SM_Fuel_Nozzle'))
c.set_editor_property('MassKg', 8.0); c.set_editor_property('bStartSecured', True); c.set_editor_property('SecuredGrabRefusal', 'Plugged in')
ci = add_comp(bp, unreal.CargoItemComponent, 'CargoItem')
ci.set_editor_property('ManifestId', 'NOZZLE'); ci.set_editor_property('bCountsOnManifest', False)
finish(bp, lambda d: 'mesh %s mass %s startSecured %s refusal %s' % (mname(d, 'CrateMesh'), d.get_editor_property('MassKg'), d.get_editor_property('bStartSecured'), d.get_editor_property('SecuredGrabRefusal')))

# Verify the Blueprint-added components kept their values after compile
for n in ('BP_HoldCart', 'BP_FuelNozzle'):
    bp = unreal.load_asset(P + '/' + n)
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if o and o.get_class().get_name() == 'CargoItemComponent':
            L.append('%s CargoItem id %s counts %s' % (n, o.get_editor_property('ManifestId'), o.get_editor_property('bCountsOnManifest')))

# Starfield backdrop material (stage 3d): unlit, two-sided, engine star texture tiled, for a big sphere around the ship
MEL = unreal.MaterialEditingLibrary
mat = get_or_create('M_Starfield', None, unreal.MaterialFactoryNew(), unreal.Material)
MEL.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
tc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -700, 0)
tc.set_editor_property('u_tiling', 1.0); tc.set_editor_property('v_tiling', 1.0)   # Pillbox Review 2: T_Stars_Sky once
tx = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -450, 0)
tx.set_editor_property('texture', unreal.load_asset('/Game/Art/FirstPlayable/Textures/T_Stars_Sky'))
mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 0)
mul.set_editor_property('const_b', 4.0)
MEL.connect_material_expressions(tc, '', tx, 'UVs')
MEL.connect_material_expressions(tx, 'RGB', mul, 'A')
MEL.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)
eal.save_loaded_asset(mat, False); saved.append(mat.get_path_name())
L.append('M_Starfield: %d expressions' % MEL.get_num_material_expressions(mat))

out('ASSETS\n' + '\n'.join(L) + '\nSAVED ' + ' '.join(saved))
