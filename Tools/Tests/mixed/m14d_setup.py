# Stage 14d editor setup: the three oversize crate types (DA_CrateType_Oversize*) and crate BPs (BP_Crate_Oversize*,
# duplicated from BP_Crate_Standard), set as Docs/MixedRuns_Plan.md 14d asks, compiled and saved. Rerunnable.
import unreal
eal = unreal.EditorAssetLibrary
T = '/Game/Cargo/Types'
M = '/Game/Art/FirstPlayable/Meshes'
S = '/Game/Audio/SFX'
ITEMS = {
    'Tuba':  dict(name='Tuba case', sound='SFX_OversizeTubaParp', thr=400.0, two=False, mass=25.0, com=(-15, 0, 32),
                  topple=False, strap=0.0, grips=['Grip'], stiff=0.3, damp=0.4),
    'Clock': dict(name='Grandfather clock', sound='SFX_OversizeClockBong', thr=350.0, two=True, mass=70.0, com=(0, 0, 125),
                  topple=True, strap=0.0, grips=['Grip_L', 'Grip_R'], stiff=1.0, damp=1.0),
    'Canoe': dict(name='Canoe', sound='SFX_OversizeCanoeThunk', thr=450.0, two=True, mass=35.0, com=None,
                  topple=False, strap=30.0, grips=['Grip_Bow', 'Grip_Stern'], stiff=1.0, damp=1.0),
}

def log(m):
    try:
        out(m)
    except NameError:
        unreal.log(m)

for key, it in ITEMS.items():
    # --- the crate type
    da_path = '%s/DA_CrateType_Oversize%s' % (T, key)
    da = eal.load_asset(da_path) if eal.does_asset_exist(da_path) else None
    if da is None:
        f = unreal.DataAssetFactory()
        f.set_editor_property('data_asset_class', unreal.CargoCrateType)
        da = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_CrateType_Oversize%s' % key, T, unreal.CargoCrateType, f)
    da.set_editor_property('is_oversize', True)
    da.set_editor_property('is_luggage', False)
    da.set_editor_property('display_name', it['name'])
    da.set_editor_property('delivery_pay', 400)
    da.set_editor_property('forfeit_fee', 400)
    da.set_editor_property('declared_value', 500)
    da.set_editor_property('damage_sound', eal.load_asset('%s/%s' % (S, it['sound'])))
    da.set_editor_property('damaged_mesh', eal.load_asset('%s/SM_Oversize_%s_Damaged' % (M, key)))
    da.set_editor_property('hard_impact_threshold_cm_s', it['thr'])
    da.set_editor_property('two_person_lift', it['two'])
    eal.save_loaded_asset(da, False)

    # --- the crate BP
    bp_path = '/Game/Cargo/BP_Crate_Oversize%s' % key
    if not eal.does_asset_exist(bp_path):
        eal.duplicate_asset('/Game/Cargo/BP_Crate_Standard', bp_path)
    bp = eal.load_asset(bp_path)
    cdo = unreal.get_default_object(bp.generated_class())
    mesh = cdo.get_editor_property('crate_mesh')
    sm = eal.load_asset('%s/SM_Oversize_%s' % (M, key))
    mesh.set_editor_property('static_mesh', sm)
    cdo.set_editor_property('mass_kg', it['mass'])
    cdo.set_editor_property('override_center_of_mass', it['com'] is not None)
    cdo.set_editor_property('center_of_mass_cm', unreal.Vector(*(it['com'] or (0, 0, 0))))
    cdo.set_editor_property('dent_when_toppled', it['topple'])
    cdo.set_editor_property('strap_along_hold_max_deg', it['strap'])
    g = cdo.get_editor_property('grabbable')
    g.set_editor_property('grab_point_sockets', [unreal.Name(s) for s in it['grips']])
    g.set_editor_property('hold_angular_stiffness_scale', it['stiff'])
    g.set_editor_property('hold_angular_damping_scale', it['damp'])
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
        if o and o.get_class().get_name() == 'CargoItemComponent':
            o.set_editor_property('manifest_id', 'O-01')
            o.set_editor_property('crate_type', da)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp, False)
    # check from a fresh CDO
    cdo = unreal.get_default_object(bp.generated_class())
    m2 = cdo.get_editor_property('crate_mesh')
    ci = [unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
          for h in sds.k2_gather_subobject_data_for_blueprint(bp)]
    ci = [o for o in ci if o and o.get_class().get_name() == 'CargoItemComponent'][0]
    bs = sm.get_editor_property('body_setup')
    log('[14D] %s: mesh %s preset %s trace %s hulls %d | mass %.0f com %s %s topple %s strap %.0f | grips %s stiff %.1f damp %.1f | item %s %s'
        % (key, m2.get_editor_property('static_mesh').get_name(), m2.get_collision_profile_name(), bs.get_editor_property('collision_trace_flag'),
           len(bs.get_editor_property('agg_geom').get_editor_property('convex_elems')),
           cdo.get_editor_property('mass_kg'), cdo.get_editor_property('override_center_of_mass'), cdo.get_editor_property('center_of_mass_cm'),
           cdo.get_editor_property('dent_when_toppled'), cdo.get_editor_property('strap_along_hold_max_deg'),
           [str(s) for s in cdo.get_editor_property('grabbable').get_editor_property('grab_point_sockets')],
           cdo.get_editor_property('grabbable').get_editor_property('hold_angular_stiffness_scale'),
           cdo.get_editor_property('grabbable').get_editor_property('hold_angular_damping_scale'),
           ci.get_editor_property('manifest_id'), ci.get_editor_property('crate_type').get_name()))
    log('[14D] %s type: oversize %s luggage %s "%s" pay %d forfeit %d value %d sound %s damaged %s thr %.0f two %s'
        % (key, da.get_editor_property('is_oversize'), da.get_editor_property('is_luggage'), da.get_editor_property('display_name'),
           da.get_editor_property('delivery_pay'), da.get_editor_property('forfeit_fee'), da.get_editor_property('declared_value'),
           da.get_editor_property('damage_sound').get_name(), da.get_editor_property('damaged_mesh').get_name(),
           da.get_editor_property('hard_impact_threshold_cm_s'), da.get_editor_property('two_person_lift')))
