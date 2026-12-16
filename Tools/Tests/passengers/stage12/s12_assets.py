# Stage 12 wiring, part 1 (assets): icon material, BP_PassengerCharacter icons, BP_PaperCup, BP_SeatBeltSignSwitch,
# DA_Mission_Passenger Cruise 120 s. Run in the editor (not PIE) through Tools/Tests/bridge_runpy.sh. Idempotent.
import unreal
EAL = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
ICONS = '/Game/Art/FirstPlayable/Textures/Icons/'
try:
    out
except NameError:
    out = print

def bp(path, parent):
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', parent)
    d, n = path.rsplit('/', 1)
    return AT.create_asset(n, d, unreal.Blueprint, f)

def cdo(b):
    return unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(b))

# 1) Icon sprite material: unlit, masked, two-sided; TextureSampleParameter2D "Icon"
MP = '/Game/Passengers/M_PaxIcon'
if not EAL.does_asset_exist(MP):
    m = AT.create_asset('M_PaxIcon', '/Game/Passengers', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property('two_sided', True)
    t = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -400, 0)
    t.set_editor_property('parameter_name', 'Icon')
    t.set_editor_property('texture', unreal.load_asset(ICONS + 'T_Mood_Fine'))
    t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    MEL.connect_material_property(t, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(t, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    MEL.recompile_material(m)
    EAL.save_asset(MP)
    out('created ' + MP)
mat = unreal.load_asset(MP)

# 2) BP_PassengerCharacter icons
pb = unreal.load_asset('/Game/Passengers/BP_PassengerCharacter'); pc = cdo(pb)
B = unreal.PassengerMoodBand; W = unreal.PassengerWant
moods = {}
for name in ('HAPPY', 'FINE', 'UNEASY', 'UPSET', 'FURIOUS'):
    moods[getattr(B, name)] = unreal.load_asset(ICONS + 'T_Mood_' + name.capitalize())
wants = {W.DRINK: unreal.load_asset(ICONS + 'T_Want_Drink'), W.CALM: unreal.load_asset(ICONS + 'T_Want_Calm'),
         W.STRETCH: unreal.load_asset(ICONS + 'T_Want_Stretch')}
pc.set_editor_property('icon_base_material', mat)
pc.set_editor_property('mood_icon_textures', moods)
pc.set_editor_property('want_icon_textures', wants)
unreal.BlueprintEditorLibrary.compile_blueprint(pb)
EAL.save_asset('/Game/Passengers/BP_PassengerCharacter')
out('pax icons: %s / %s' % (len(cdo(pb).get_editor_property('mood_icon_textures')), len(cdo(pb).get_editor_property('want_icon_textures'))))

# 3) BP_PaperCup
cb = bp('/Game/Passengers/BP_PaperCup', unreal.PaperCup); cc = cdo(cb)
cc.set_editor_property('mass_kg', 0.3)
cc.set_editor_property('physical_material', unreal.load_asset('/Game/Cargo/PM_Crate'))
mesh = cc.get_editor_property('crate_mesh')
mesh.set_static_mesh(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Galley_Cup'))
mesh.set_collision_profile_name('PhysicsActor')
bi = mesh.get_editor_property('body_instance'); bi.set_editor_property('use_ccd', True)
mesh.set_editor_property('body_instance', bi)
unreal.BlueprintEditorLibrary.compile_blueprint(cb)
EAL.save_asset('/Game/Passengers/BP_PaperCup')
m2 = cdo(cb).get_editor_property('crate_mesh')
out('cup: mesh=%s profile=%s ccd=%s mass=%s pm=%s' % (m2.static_mesh.get_name() if m2.static_mesh else None, m2.get_collision_profile_name(), m2.get_editor_property('body_instance').get_editor_property('use_ccd'), cdo(cb).get_editor_property('mass_kg'), cdo(cb).get_editor_property('physical_material')))

# 4) BP_SeatBeltSignSwitch (toggle on the plate; transforms from BP_GyroToggle, 0.6 cm out for the plate)
gy = unreal.get_default_object(unreal.load_object(None, '/Game/Preflight/BP_GyroToggle.BP_GyroToggle_C'))
sb = bp('/Game/Passengers/BP_SeatBeltSignSwitch', unreal.SeatBeltSignSwitch); sc = cdo(sb)
gb, gm, gu = gy.get_editor_property('base_mesh'), gy.get_editor_property('moving_mesh'), gy.get_editor_property('use_zone')
bm, mm, uz = sc.get_editor_property('base_mesh'), sc.get_editor_property('moving_mesh'), sc.get_editor_property('use_zone')
bm.set_static_mesh(gb.static_mesh); mm.set_static_mesh(gm.static_mesh)
bm.set_editor_property('relative_location', gb.relative_location + unreal.Vector(0, 0, 0.6))
mm.set_editor_property('relative_location', gm.relative_location + unreal.Vector(0, 0, 0.6))
mm.set_editor_property('relative_rotation', gm.relative_rotation)
uz.set_editor_property('relative_location', gu.relative_location + unreal.Vector(0, 0, 0.6))
uz.set_box_extent(gu.get_unscaled_box_extent())
sc.set_editor_property('moving_active_rotation', gy.get_editor_property('moving_active_rotation'))
unreal.BlueprintEditorLibrary.compile_blueprint(sb)
EAL.save_asset('/Game/Passengers/BP_SeatBeltSignSwitch')
s2 = cdo(sb)
out('switch: base=%s arm=%s armrel=%s/%s MAR=%s plate=%s lens=%s/%s' % (s2.get_editor_property('base_mesh').static_mesh, s2.get_editor_property('moving_mesh').static_mesh,
    s2.get_editor_property('moving_mesh').relative_location, s2.get_editor_property('moving_mesh').relative_rotation, s2.get_editor_property('moving_active_rotation'),
    s2.get_editor_property('plate_mesh').static_mesh, s2.get_editor_property('repeater_off_mesh'), s2.get_editor_property('repeater_on_mesh')))

# 5) DA_Mission_Passenger: the default passenger phase list with Cruise 120 s
da = unreal.load_asset('/Game/Passengers/DA_Mission_Passenger')
P = unreal.MissionPhase
def e(ph, t=0.0, fee=0, auto=0.0):
    x = unreal.MissionPhaseEntry(); x.set_editor_property('phase', ph); x.set_editor_property('timer_seconds', t)
    x.set_editor_property('late_fee', fee); x.set_editor_property('auto_advance_seconds', auto); return x
phases = list(da.get_editor_property('phases'))
if not phases:
    phases = [e(P.BOARDING, 180, 250), e(P.PREFLIGHT_CHECKS, 90, 150), e(P.LAUNCH), e(P.TICKET_CHECK, auto=1),
              e(P.CRUISE, auto=120), e(P.IN_FLIGHT_EVENTS, auto=1), e(P.ARRIVAL), e(P.SHORE_LEAVE, 300, 500, 1),
              e(P.REFUEL, 120, 100), e(P.PAYOUT)]
else:
    for x in phases:
        if x.get_editor_property('phase') == P.CRUISE: x.set_editor_property('auto_advance_seconds', 120.0)
da.set_editor_property('phases', phases)
EAL.save_asset('/Game/Passengers/DA_Mission_Passenger')
for x in unreal.load_asset('/Game/Passengers/DA_Mission_Passenger').get_editor_property('phases'):
    out('  phase %s timer %s fee %s auto %s' % (x.get_editor_property('phase'), x.get_editor_property('timer_seconds'), x.get_editor_property('late_fee'), x.get_editor_property('auto_advance_seconds')))
