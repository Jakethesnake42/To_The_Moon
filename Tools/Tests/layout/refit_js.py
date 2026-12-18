# Cabin refit C4: the cockpit jump seats (Docs/ShipLayout_Plan.md 19.5, 19.10), read in both PIE worlds.
#   import refit_js; refit_js.state('tag')   -> [JS] lines: pan pitch, lamp and fasten meshes, who is seated, per world
#   refit_js.pos('tag')                      -> [JS] POS lines: every crew pawn's location in the server world
import unreal
import cargo_driver as d


def log(m):
    unreal.log('[JS] ' + m)


def seats(who):
    return sorted((a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.CrewJumpSeat)),
                  key=lambda a: a.get_actor_location().x)


def _comp(a, name):
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name() == name:
            return c
    return None


def state(tag=''):
    for who in ('server', 'client'):
        try:
            ss = seats(who)
        except Exception as e:
            log('%s %s: %s' % (tag, who, e))
            continue
        for s in ss:
            pan = _comp(s, 'PanMesh')
            lamp = _comp(s, 'BeltLampMesh')
            fas = _comp(s, 'FastenMesh')
            occ = None
            try:
                occ = s.get_editor_property('seat_state').get_editor_property('pawn')
            except Exception:
                pass
            side = 'Port' if s.get_actor_location().x < 0 else 'Stbd'
            log('%s %s %s pan pitch %.0f | lamp %s | fasten %s | seated %s' % (
                tag, who, side, pan.get_relative_transform().rotation.rotator().pitch if pan else -999,
                lamp.static_mesh.get_name() if lamp and lamp.static_mesh else None,
                fas.static_mesh.get_name() if fas and fas.static_mesh else None, occ.get_name() if occ else None))


def pos(tag=''):
    host = d.pc('server')
    for c in unreal.GameplayStatics.get_all_actors_of_class(host, unreal.Character):
        ctl = c.get_controller()
        if ctl is None or 'PlayerController' not in ctl.get_class().get_name():
            continue
        l = c.get_actor_location()
        log('POS %s %s (%.1f, %.1f, %.1f) mode %s' % (tag, c.get_name()[-4:], l.x, l.y, l.z,
            c.get_movement_component().movement_mode))


_tr = {}
_h = [None]


def _crew():
    host = d.pc('server')
    res = []
    for c in unreal.GameplayStatics.get_all_actors_of_class(host, unreal.Character):
        ctl = c.get_controller()
        if ctl is not None and 'PlayerController' in ctl.get_class().get_name():
            res.append(c)
    return res


def track(secs=6.0, tag='T'):
    """Server world: each crew pawn's largest move from where it was at the start (cm), logged at the end."""
    import time
    _tr.clear()
    _tr['tag'] = tag
    _tr['until'] = time.time() + secs
    _tr['start'] = {c.get_name()[-4:]: c.get_actor_location() for c in _crew()}
    _tr['max'] = {k: 0.0 for k in _tr['start']}
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


def _tick(dt):
    import time
    if not _tr:
        return
    try:
        for c in _crew():
            k = c.get_name()[-4:]
            if k in _tr['start']:
                _tr['max'][k] = max(_tr['max'][k], (c.get_actor_location() - _tr['start'][k]).length())
    except Exception:
        pass
    if time.time() > _tr['until']:
        log('TRACK %s max move %s' % (_tr['tag'], ', '.join('%s %.0f cm' % (k, v) for k, v in sorted(_tr['max'].items()))))
        _tr.clear()
