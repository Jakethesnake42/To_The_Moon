"""Earth launch E4/M1 look helpers (PIE, both worlds; runtime only, nothing saved). Logs [E4L] lines.
env(): what the field's lighting actors (height fog, sky light, sun, sky atmosphere, PPVs) and the exterior layers are
doing in each PIE world. hide(label, on): hide/show an actor by label in both worlds (e.g. FD_WindshieldGlass)."""
import unreal
import cargo_driver as d
import pf_driver as p

def log(s):
    unreal.log('[E4L] ' + s)

KINDS = ('ExponentialHeightFog', 'SkyLight', 'DirectionalLight', 'SkyAtmosphere', 'VolumetricCloud', 'PostProcessVolume')

def env(whos=('server', 'client')):
    for who in whos:
        pcw = d.pc(who)
        for a in unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.Actor):
            cn = a.get_class().get_name()
            if cn not in KINDS:
                continue
            comp = a.root_component
            vis = comp.is_visible() if comp else None
            extra = ''
            if cn == 'PostProcessVolume':
                extra = 'unbound %s weight %.2f enabled %s' % (a.unbound, a.blend_weight, a.enabled)
            log('ENV %s %s %s tags %s hiddenInGame %s compVisible %s %s' % (who, cn, a.get_actor_label(), [str(t) for t in a.tags], a.is_hidden_ed() if False else a.get_editor_property('hidden'), vis, extra))
        sp = unreal.GameplayStatics.get_all_actors_with_tag(pcw, 'ShipExterior_Space')
        log('ENV %s space-tagged %s' % (who, [(x.get_actor_label(), x.get_editor_property('hidden')) for x in sp]))

def hide(label, on=True, whos=('server', 'client')):
    for who in whos:
        a = p.actor(d.pc(who), label)
        if a is None:
            log('HIDE %s %s not found' % (who, label)); continue
        a.set_actor_hidden_in_game(on)
        log('HIDE %s %s hidden %s' % (who, label, a.get_editor_property('hidden')))

def hide_class(cls_name, on=True, whos=('server', 'client')):
    for who in whos:
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
            if a.get_class().get_name() == cls_name:
                a.set_actor_hidden_in_game(on)
                log('HIDE %s %s %s hidden %s' % (who, cls_name, a.get_actor_label(), a.get_editor_property('hidden')))

def outcam(who, on=True, local=(1000.0, -1300.0, -110.0), target=(1000.0, 0.0, -120.0)):
    """Look at the hull from outside (EVA_ShipExt_Hull frame, cm), to see the gear: who's view target becomes the
    bridge's own BP_TestConsoleRunner (a harness actor, moved there; no camera component, so the view is its location
    and rotation). on=False: back to the pawn and the runner back under the world."""
    pcw = d.pc(who)
    runner = unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.load_class(None, "/Game/Tests/BP_TestConsoleRunner.BP_TestConsoleRunner_C"))[0]
    if not on:
        pcw.set_view_target_with_blend(d.pawn(who), 0.0)
        runner.set_actor_location(unreal.Vector(0, 0, -100000), False, True)
        log('OUTCAM %s off' % who); return
    hull = p.actor(pcw, 'EVA_ShipExt_Hull')
    t = hull.get_actor_transform()
    loc = t.transform_location(unreal.Vector(*local))
    tgt = t.transform_location(unreal.Vector(*target))
    rot = unreal.MathLibrary.find_look_at_rotation(loc, tgt)
    runner.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    runner.set_actor_location_and_rotation(loc, rot, False, True)
    pcw.set_view_target_with_blend(runner, 0.0)
    log('OUTCAM %s at %s looking %s (hull at %s, runner at %s)' % (who, loc, rot, hull.get_actor_location(), runner.get_actor_location()))
