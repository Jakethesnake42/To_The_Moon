"""Earth launch E5 look test helpers (PIE, every PIE world; runtime only, nothing saved): show the punch shell with a
WhiteAlpha on a MID of MI_PP_WhiteOut in E5_PPV_WhiteOut, show the Origin Earth in front of the cockpit with a RimStrength
on a MID of MI_Planet_Earth (b3d7119; was MI_Palette_Planet), count the high puffs on screen. Logs [E5L] lines."""
import unreal
import cargo_driver as d
import pf_driver as p

def log(s):
    unreal.log('[E5L] ' + s)

MAT = '/Game/Art/FirstPlayable/Materials/'

def _worlds():
    return [(w, d.pc(w)) for w in ('server', 'client')]

def whiteout(show, alpha=0.85):
    for who, pcw in _worlds():
        sh = p.actor(pcw, 'E5_PunchShell')
        sh.set_actor_hidden_in_game(not show)
        ppv = p.actor(pcw, 'E5_PPV_WhiteOut')
        mid = unreal.MaterialLibrary.create_dynamic_material_instance(pcw, unreal.load_asset(MAT + 'MI_PP_WhiteOut')) \
            if hasattr(unreal, 'MaterialLibrary') else unreal.KismetMaterialLibrary.create_dynamic_material_instance(pcw, unreal.load_asset(MAT + 'MI_PP_WhiteOut'))
        mid.set_scalar_parameter_value('WhiteAlpha', alpha)
        s = ppv.get_editor_property('settings')
        s.set_editor_property('weighted_blendables', unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=mid)]))
        ppv.set_editor_property('settings', s)
        c = sh.static_mesh_component
        log('WHITE %s shell shown %s, WhiteAlpha %.2f, custom depth %s stencil %d' % (
            who, show, mid.get_scalar_parameter_value('WhiteAlpha'), c.get_editor_property('render_custom_depth'), c.get_editor_property('custom_depth_stencil_value')))

def restore_whiteout():
    for who, pcw in _worlds():
        p.actor(pcw, 'E5_PunchShell').set_actor_hidden_in_game(True)
        ppv = p.actor(pcw, 'E5_PPV_WhiteOut')
        s = ppv.get_editor_property('settings')
        s.set_editor_property('weighted_blendables', unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=unreal.load_asset(MAT + 'MI_PP_WhiteOut'))]))
        ppv.set_editor_property('settings', s)
    log('WHITE restored (shell hidden, MI_PP_WhiteOut WhiteAlpha %.2f)' % unreal.load_asset(MAT + 'MI_PP_WhiteOut').get_scalar_parameter_value('WhiteAlpha'))

def earth(show, rim=1.0, loc=(0.0, -6200.0, -700.0), scale=1.0):
    for who, pcw in _worlds():
        e = p.actor(pcw, 'E5_OriginEarth')
        e.set_actor_hidden_in_game(not show)
        if show:
            e.set_actor_location(unreal.Vector(*loc), False, True)
            e.set_actor_rotation(unreal.Rotator(-60.0, 10.0, 0.0), True)
            e.set_actor_scale3d(unreal.Vector(scale, scale, scale))
            c = e.static_mesh_component
            mid = c.create_dynamic_material_instance(0, unreal.load_asset(MAT + 'MI_Planet_Earth'))
            mid.set_scalar_parameter_value('RimStrength', rim)
            log('EARTH %s shown at %s scale %.1f RimStrength %.2f' % (who, e.get_actor_location(), scale, mid.get_scalar_parameter_value('RimStrength')))
        else:
            log('EARTH %s hidden' % who)

def puffs(who='server', labels=('E5_CloudHigh', 'E5_CloudDeck')):
    """How many puffs of each cloud actor project onto who's screen (frustum only, not occlusion)."""
    pcw = d.pc(who)
    vx, vy = pcw.get_viewport_size()
    res = {}
    for lab in labels:
        n = 0
        for ism in p.actor(pcw, lab).get_components_by_class(unreal.InstancedStaticMeshComponent):
            for i in range(ism.get_instance_count()):
                sp = pcw.project_world_location_to_screen(ism.get_instance_transform(i, True).translation, False)
                if isinstance(sp, tuple):
                    sp = sp[-1]
                if sp is not None and 0 <= sp.x <= vx and 0 <= sp.y <= vy:
                    n += 1
        res[lab] = n
    log('PUFFS %s on screen: %s' % (who, res))

def aim_earth(who='server'):
    """Point who's view at the Origin Earth where the game put it (no move, no material change); log where it is."""
    pcw = d.pc(who)
    e = p.actor(pcw, 'E5_OriginEarth')
    loc = e.get_actor_location()
    d.look_at(who, (loc.x, loc.y, loc.z))
    sp = pcw.project_world_location_to_screen(loc, False)
    if isinstance(sp, tuple):
        sp = sp[-1]
    m = e.static_mesh_component.get_material(0)
    log('EARTH %s at %s scale %.2f hidden %s material %s, %.0f cm from the eye, on screen at %s' % (
        who, loc, e.get_actor_scale3d().x, e.get_editor_property('hidden'), m.get_name() if m else None,
        (loc - pcw.get_controlled_pawn().get_actor_location()).length(), sp))

def glass(**params):
    """Test only: a MID of M_Windshield_Glass on every slot of FD_WindshieldGlass in both worlds with these scalars
    (e.g. BodyGlow=0, OpacityBase=0). glass() with no params puts the asset back."""
    m = unreal.load_asset(MAT + 'M_Windshield_Glass')
    for who, pcw in _worlds():
        a = p.actor(pcw, 'FD_WindshieldGlass')
        for c in a.get_components_by_class(unreal.MeshComponent):
            for i in range(c.get_num_materials()):
                if not params:
                    c.set_material(i, m)
                    continue
                mid = c.create_dynamic_material_instance(i, m)
                for k, v in params.items():
                    mid.set_scalar_parameter_value(k, v)
        log('GLASS %s %s' % (who, params or 'asset restored'))

def earthcam(who, on=True, at=(0.0, -400.0, -260.0)):
    """who's view from the bridge runner at world `at` (just under the hull) looking at the Origin Earth's centre
    (no glass in the way). on=False: back to the pawn."""
    import e4look
    pcw = d.pc(who)
    runner = unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.load_class(None, "/Game/Tests/BP_TestConsoleRunner.BP_TestConsoleRunner_C"))[0]
    if not on:
        return e4look.outcam(who, False)
    e = p.actor(pcw, 'E5_OriginEarth')
    loc = unreal.Vector(*at)
    rot = unreal.MathLibrary.find_look_at_rotation(loc, e.get_actor_location())
    runner.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    runner.set_actor_location_and_rotation(loc, rot, False, True)
    pcw.set_view_target_with_blend(runner, 0.0)
    log('EARTHCAM %s at %s looking %s at the Earth %s scale %.2f' % (who, loc, rot, e.get_actor_location(), e.get_actor_scale3d().x))

def porthole(who, x, y, z=-160.0):
    """who looks from where it stands toward world (x, y, z) (a porthole aim)."""
    d.look_at(who, (x, y, z))
