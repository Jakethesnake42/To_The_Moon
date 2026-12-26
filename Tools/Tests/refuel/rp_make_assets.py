# Stages 5/6 assets (editor-operator). Re-runnable: existing assets are updated, not recreated.
# /Game/Refuel: M_RefuelLamp + MI_RefuelLamp_{Off,Green,Amber,Red} (Red = make_refuel_lamp_red.py's values), BP_DepotNozzle, BP_FuelPumpStation, BP_FuelPumpHandle,
# BP_FuelPumpClip. Also: BP_FuelPort ring lamp + dial, crate type DeliveryPay.
L = []
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
P = '/Game/Refuel'
M = '/Game/Art/FirstPlayable/Meshes/'
def mesh(n): return unreal.load_asset(M + n)
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r): return unreal.Rotator(roll=r, pitch=p, yaw=y)
OUT_Y = unreal.MathLibrary.make_rot_from_xz(V(0, 0, 1), V(0, 1, 0))   # pump-front controls: local X up, local Z out of the front (+Y)

def get_or_create(path, name, factory, acls):
    full = path + '/' + name
    if eal.does_asset_exist(full):
        return unreal.load_asset(full)
    a = at.create_asset(name, path, acls, factory)
    L.append('created ' + full)
    return a

def bp_of(name, parent, path=P):
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', parent)
    bp = get_or_create(path, name, f, unreal.Blueprint)
    return bp, unreal.get_default_object(bp.generated_class())

def finish(bp, check):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    L.append('%s: %s' % (bp.get_name(), check(cdo)))
    eal.save_loaded_asset(bp, False)

def sm(cdo, comp, m, loc=None, rot=None, scale=None):
    c = cdo.get_editor_property(comp)
    c.set_editor_property('static_mesh', m)
    if loc is not None: c.set_editor_property('relative_location', loc)
    if rot is not None: c.set_editor_property('relative_rotation', rot)
    if scale is not None: c.set_editor_property('relative_scale3d', scale)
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

def loc(c, comp):
    x = c.get_editor_property(comp)
    return '%s %s' % (x.get_editor_property('relative_location'), x.get_editor_property('relative_rotation'))

# ---- lamp material: Color -> base colour, Color x Glow -> emissive
if not eal.does_directory_exist(P): eal.make_directory(P)
mat = get_or_create(P, 'M_RefuelLamp', unreal.MaterialFactoryNew(), unreal.Material)
MEL.delete_all_material_expressions(mat)
col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
col.set_editor_property('parameter_name', 'Color'); col.set_editor_property('default_value', unreal.LinearColor(0.05, 0.05, 0.05, 1))
glow = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 200)
glow.set_editor_property('parameter_name', 'Glow'); glow.set_editor_property('default_value', 0.0)
mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 150)
MEL.connect_material_expressions(col, '', mul, 'A'); MEL.connect_material_expressions(glow, '', mul, 'B')
MEL.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 300); rough.set_editor_property('r', 0.4)
MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(mat); eal.save_loaded_asset(mat, False)
lamps = {}
# Green = GoGreen_Lamp in linear at Glow 0.6 (R3-M1, Docs/Art/RewardLoop_Brief.md: sampled in PIE so the ring reads green, not mint)
# Red = Hazard Red #E63946 in linear at Glow 0.5, the surge warning (R3.6; the same values as Art/FirstPlayable/make_refuel_lamp_red.py,
# built here too so a re-run always keeps the red warning). Amber stays for anything else that names it.
def _rp_srgb_to_linear(v):
    v /= 255.0
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
_rp_red = tuple(_rp_srgb_to_linear(v) for v in (0xE6, 0x39, 0x46))
for n, c, g in (('Off', (0.04, 0.04, 0.045), 0.0), ('Green', (0.012, 0.434, 0.195), 0.6), ('Amber', (1.0, 0.42, 0.02), 8.0), ('Red', _rp_red, 0.5)):
    mi = get_or_create(P, 'MI_RefuelLamp_' + n, unreal.MaterialInstanceConstantFactoryNew(), unreal.MaterialInstanceConstant)
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(c[0], c[1], c[2], 1))
    MEL.set_material_instance_scalar_parameter_value(mi, 'Glow', g)
    MEL.update_material_instance(mi); eal.save_loaded_asset(mi, False)
    lamps[n] = mi

# ---- crate types: DeliveryPay (economy-designer)
for n, pay in (('Small', 350), ('Standard', 600), ('Fragile', 950), ('Heavy', 1200)):
    t = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_' + n)
    t.set_editor_property('DeliveryPay', pay); eal.save_loaded_asset(t, False)
    L.append('DA_CrateType_%s: pay %d declared %d forfeit %d' % (n, t.get_editor_property('DeliveryPay'), t.get_editor_property('DeclaredValue'), t.get_editor_property('ForfeitFee')))

# ---- depot nozzle: SM_Fuel_Nozzle, 8 kg, pivot at the grip, spout +X; points along the view while held
bp, c = bp_of('BP_DepotNozzle', unreal.CargoCrate)
sm(c, 'CrateMesh', mesh('SM_Fuel_Nozzle'))
c.set_editor_property('MassKg', 8.0); c.set_editor_property('bStartSecured', True)
c.set_editor_property('SecuredGrabRefusal', 'In the holster')
g = c.get_editor_property('Grabbable')
g.set_editor_property('bAimAlongView', True); g.set_editor_property('AimLocalAxis', V(1, 0, 0)); g.set_editor_property('AimLocalUp', V(0, 0, 1))
ci = add_comp(bp, unreal.CargoItemComponent, 'CargoItem')
ci.set_editor_property('ManifestId', 'DEPOT_NOZZLE'); ci.set_editor_property('bCountsOnManifest', False)
finish(bp, lambda d: 'mesh %s mass %s secured %s aim %s %s' % (mname(d, 'CrateMesh'), d.get_editor_property('MassKg'), d.get_editor_property('bStartSecured'), d.get_editor_property('Grabbable').get_editor_property('bAimAlongView'), d.get_editor_property('Grabbable').get_editor_property('AimLocalAxis')))

# ---- pump station. SM_Fuel_Pump: front is +Y in Unreal (kit mirrored), reel on +X at z 100, holster shelf at (-30, 29..47, 58..66).
# Holstered nozzle hangs spout-down into the holster: pivot (grip) at (-38, 44, 119), pitch -90 -> spout tip (55,0,8) lands at (-30, 44, 64).
bp, c = bp_of('BP_FuelPumpStation', unreal.FuelPumpStation)
sm(c, 'BaseMesh', mesh('SM_Fuel_Pump'))
hs = c.get_editor_property('HolsterSocket'); hs.set_editor_property('relative_location', V(-38, 44, 119)); hs.set_editor_property('relative_rotation', R(-90, 0, 0))
hr = c.get_editor_property('HoseReel'); hr.set_editor_property('relative_location', V(66, 22, 85)); hr.set_editor_property('relative_rotation', R(0, 0, 0))
lamp = sm(c, 'PressureLamp', mesh('SM_Ctrl_Button_Cap_Green'), V(-34, 31, 150), OUT_Y, V(1.6, 1.6, 1.2))
lamp.set_editor_property('override_materials', [lamps['Off']])
for comp, z, size in (('TankReadout', 158, 11.0), ('PumpReadout', 144, 9.0)):
    tr = c.get_editor_property(comp)
    tr.set_editor_property('relative_location', V(8, 37, z)); tr.set_editor_property('relative_rotation', R(0, 90, 0))
    tr.set_editor_property('world_size', size); tr.set_editor_property('text_render_color', unreal.Color(r=250, g=244, b=228, a=255))
# Reward loop R3: the surge warning (LampAmberMaterial, named before R3) is Hazard Red at 2 Hz: MI_RefuelLamp_Red, built above
c.set_editor_property('LampOffMaterial', lamps['Off']); c.set_editor_property('LampGreenMaterial', lamps['Green']); c.set_editor_property('LampAmberMaterial', lamps['Red'])
c.set_editor_property('WarningBlinkHz', 2.0)
c.set_editor_property('NozzleSpoutTipLocal', V(0, 0, 0))   # see the report: the port's NozzleSocket is the stage 3 grip point, 60 cm out of the hull
ht = c.get_editor_property('HoseTether')
if ht:
    ht.set_editor_property('HoseLocalOffset', V(-15, 0, 13))
    L.append('tether %s length %.0f mesh %s offset %s' % (ht.get_class().get_name(), ht.get_editor_property('MaxLengthCm'), ht.get_editor_property('HoseMesh').get_name() if ht.get_editor_property('HoseMesh') else None, ht.get_editor_property('HoseLocalOffset')))
else:
    L.append('NO HoseTether component on the station CDO')
finish(bp, lambda d: 'base %s holster %s reel %s lamp %s tip %s warning %s %.1f Hz' % (mname(d, 'BaseMesh'), loc(d, 'HolsterSocket'), loc(d, 'HoseReel'), mname(d, 'PressureLamp'), d.get_editor_property('NozzleSpoutTipLocal'), d.get_editor_property('LampAmberMaterial').get_name() if d.get_editor_property('LampAmberMaterial') else None, d.get_editor_property('WarningBlinkHz')))

# ---- pump handle (lever, pulls down) and clip (toggle): placed as separate actors on the pump front
bp, c = bp_of('BP_FuelPumpHandle', unreal.FuelPumpHandle)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Lever_Base'))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Lever_Handle'), V(0, 0, 5), R(25, 0, 0))
c.set_editor_property('MovingActiveRotation', R(-45, 0, 0))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(16, 12, 22)); uz.set_editor_property('relative_location', V(0, 0, 20))
finish(bp, lambda d: 'base %s handle %s active %s' % (mname(d, 'BaseMesh'), mname(d, 'MovingMesh'), d.get_editor_property('MovingActiveRotation')))
bp, c = bp_of('BP_FuelPumpClip', unreal.FuelPumpClip)
sm(c, 'BaseMesh', mesh('SM_Ctrl_Toggle_Base'), None, None, V(1.6, 1.6, 1.6))
sm(c, 'MovingMesh', mesh('SM_Ctrl_Toggle_Arm'), V(0, 0, 4), R(30, 0, 0), V(1.6, 1.6, 1.6))
c.set_editor_property('MovingActiveRotation', R(-60, 0, 0))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(10, 10, 12)); uz.set_editor_property('relative_location', V(0, 0, 10))
finish(bp, lambda d: 'base %s arm %s active %s' % (mname(d, 'BaseMesh'), mname(d, 'MovingMesh'), d.get_editor_property('MovingActiveRotation')))

# ---- fuel port: ring lamp = SM_Fuel_ShipPort_RingLamp (reward loop R3), the torus round the port's mouth, split out of
# SM_Fuel_ShipPort with the same pivot and axes, so it sits at zero offset and covers the base mesh's dark lens exactly.
# (Before R3: a flat green button cap scaled into a halo behind the ring; that is the fallback if the mesh is missing.)
# Dial beside the port (+X side of the door).
bp = unreal.load_asset('/Game/Preflight/BP_FuelPort'); c = unreal.get_default_object(bp.generated_class())
if eal.does_asset_exist(M + 'SM_Fuel_ShipPort_RingLamp'):
    rl = sm(c, 'RingLamp', mesh('SM_Fuel_ShipPort_RingLamp'), V(0, 0, 0), R(0, 0, 0), V(1, 1, 1))
else:
    L.append('NOTE SM_Fuel_ShipPort_RingLamp missing: ring lamp is the old scaled button cap (import --set RewardR3)')
    rl = sm(c, 'RingLamp', mesh('SM_Ctrl_Button_Cap_Green'), V(3.5, 0, 0), R(-90, 0, 0), V(6.6, 6.6, 0.6))
rl.set_editor_property('override_materials', [lamps['Off']])
dr = c.get_editor_property('DialReadout'); dr.set_editor_property('relative_location', V(5, -52, 0)); dr.set_editor_property('world_size', 10.0)
dr.set_editor_property('text_render_color', unreal.Color(r=32, g=36, b=44, a=255))
finish(bp, lambda d: 'ring %s %s dial %s seatrot %s' % (mname(d, 'RingLamp'), loc(d, 'RingLamp'), loc(d, 'DialReadout'), d.get_editor_property('DepotNozzleSeatRotation')))
out('RP ASSETS\n' + '\n'.join(L))
