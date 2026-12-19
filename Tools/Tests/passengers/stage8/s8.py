"""Stage 8 (ticket check and one stowaway) PIE probes, both machines. Logs lines tagged [S8].

state(tag)       every passenger and stowaway per machine: location, PassProp / StowawayCase visibility, capsule size
punch(tag)       the ticket punch per machine: holder, location, the Lever's relative pitch
lever(secs)      samples the punch Lever pitch on both machines every frame for secs, logs the peak per machine
cubicle(tag)     the toilet cubicle per machine: leaf yaws, slider mesh, leaf bounds (does the bifold swing into the aisle?)
rack(tag)        the rack spot per machine: OpenCase visibility, mesh and bounds against the rack frame
track(secs, per) the stowaway per machine every per s: location, speed (the bolt / tired / lead look the same?)
"""
import time
import unreal
import cargo_driver as d
import px


def log(m):
    d.log('[S8] ' + m)


def _all(machine, cls):
    return unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), cls)


def _comp(a, name):
    for c in a.get_components_by_class(unreal.SceneComponent):
        if c.get_name() == name:
            return c
    return None


def _bb(c):
    o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
    return 'X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f' % (o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z)


def _f(v):
    return '(%.0f,%.0f,%.0f)' % (v.x, v.y, v.z)


def ids(m):
    """px.pax ids plus S-01 for the stowaway (debug label 'Mr. Nobody')."""
    r = dict(px.pax(d.pc(m)))
    for a in _all(m, unreal.PassengerCharacter):
        if 'Nobody' in px.label(a) and a not in r.values():
            r['S-01'] = a
    return r


def state(tag=''):
    for m in ('server', 'client'):
        rows = []
        ids_ = {v: k for k, v in ids(m).items()}
        for a in _all(m, unreal.PassengerCharacter):
            pp = _comp(a, 'PassProp')
            sc = _comp(a, 'StowawayCase')
            cap = a.get_component_by_class(unreal.CapsuleComponent)
            mesh = a.get_component_by_class(unreal.SkeletalMeshComponent)
            rows.append('%s %s v%.0f pass %s%s case %s cap %.0fx%.0f body %s coll %s' % (
                ids_.get(a, a.get_name()[-12:]), _f(a.get_actor_location()), a.get_velocity().length(),
                pp.is_visible() if pp else '-', (':' + pp.static_mesh.get_name()) if pp and pp.static_mesh else '',
                sc.is_visible() if sc else '-', cap.get_unscaled_capsule_radius() if cap else 0,
                cap.get_unscaled_capsule_half_height() if cap else 0, mesh.is_visible() if mesh else '-', a.get_actor_enable_collision()))
        log('STATE %s %s: %s' % (tag, m, ' | '.join(rows)))


def punch(tag=''):
    for m in ('server', 'client'):
        for a in _all(m, unreal.TicketPunch):
            lv = _comp(a, 'Lever')
            log('PUNCH %s %s: %s at %s lever %s pitch %.1f owner %s' % (tag, m, a.get_name(), _f(a.get_actor_location()),
                lv.static_mesh.get_name() if lv and lv.static_mesh else '-', lv.relative_rotation.pitch if lv else 0,
                a.get_attach_parent_actor().get_name() if a.get_attach_parent_actor() else None))


_lv = {}
_lh = [None]


def lever(secs=1.5):
    _lv.clear()
    _lv.update(dict(until=time.time() + secs, peak={'server': 0.0, 'client': 0.0}, n=0))
    if _lh[0] is None:
        _lh[0] = unreal.register_slate_post_tick_callback(_lever_tick)
    log('LEVER sampling %.1fs' % secs)


def _lever_tick(dt):
    if not _lv:
        return
    for m in ('server', 'client'):
        try:
            for a in _all(m, unreal.TicketPunch):
                lv = _comp(a, 'Lever')
                if lv:
                    _lv['peak'][m] = max(_lv['peak'][m], abs(lv.relative_rotation.pitch))
        except Exception:
            pass
    _lv['n'] += 1
    if time.time() > _lv['until']:
        log('LEVER peak pitch server %.1f client %.1f (%d frames)' % (_lv['peak']['server'], _lv['peak']['client'], _lv['n']))
        _lv.clear()


def cubicle(tag=''):
    for m in ('server', 'client'):
        for a in _all(m, unreal.ToiletCubicle):
            parts = []
            for n in ('DoorLeaf', 'DoorLeafFore', 'Slider', 'Newspaper'):
                c = _comp(a, n)
                if c:
                    parts.append('%s yaw %.0f %s%s %s' % (n, c.relative_rotation.yaw, c.static_mesh.get_name() if c.static_mesh else '-',
                                                       '' if c.is_visible() else '(hidden)', _bb(c)))
            log('WC %s %s: %s' % (tag, m, ' | '.join(parts)))


def rack(tag=''):
    for m in ('server', 'client'):
        for a in _all(m, unreal.StowawayRackSpot):
            c = _comp(a, 'OpenCase')
            log('RACK %s %s: spot %s open case %s %s %s' % (tag, m, _f(a.get_actor_location()), c.is_visible() if c else '-',
                c.static_mesh.get_name() if c and c.static_mesh else '-', _bb(c) if c else ''))


_tr = {}
_th = [None]


def track(secs=10.0, per=0.5, tag='ST'):
    _tr.clear()
    _tr.update(dict(until=time.time() + secs, per=per, nxt=0.0, t0=time.time(), tag=tag))
    if _th[0] is None:
        _th[0] = unreal.register_slate_post_tick_callback(_track_tick)


def _stow(m):
    return ids(m).get('S-01')


def _track_tick(dt):
    if not _tr:
        return
    now = time.time()
    if now < _tr['nxt']:
        return
    _tr['nxt'] = now + _tr['per']
    r = []
    for m in ('server', 'client'):
        try:
            a = _stow(m)
            r.append('%s %s v%.0f' % (m, _f(a.get_actor_location()) if a else '-', a.get_velocity().length() if a else 0))
        except Exception as e:
            r.append('%s err %s' % (m, e))
    log('ST %s %.1f | %s' % (_tr['tag'], now - _tr['t0'], ' | '.join(r)))
    if now > _tr['until']:
        _tr.clear()


def names(tag=''):
    for m in ('server', 'client'):
        log('NAMES %s %s: %s' % (tag, m, [a.get_name() for a in _all(m, unreal.PassengerCharacter)]))


def aim_stow(who, dz=20.0, keep=True):
    """Aim player who at the stowaway's chest (its own world's copy)."""
    a = _stow(who if who == 'server' else 'client')
    l = a.get_actor_location()
    d.look_at(who, (l.x, l.y, l.z + dz), keep)


_cn = {}
_ch = [None]


def corner(secs=20.0, near=110.0, far=300.0):
    """Every 0.4 s until it is Tired (or secs): the host stands near cm from the stowaway on the hold-centre side (along
    Y), the client far cm on the other side, both looking at it (server teleports)."""
    _cn.clear()
    _cn.update(dict(until=time.time() + secs, nxt=0.0, near=near, far=far, t0=time.time()))
    if _ch[0] is None:
        _ch[0] = unreal.register_slate_post_tick_callback(_corner_tick)
    log('CORNER start')


def _corner_tick(dt):
    if not _cn:
        return
    now = time.time()
    if now < _cn['nxt']:
        return
    _cn['nxt'] = now + 0.4
    a = _stow('server')
    if a is None:
        _cn.clear()
        return
    st = px.label(a)
    l = a.get_actor_location()
    if 'BOLTING' in st.upper():
        _cn['bolt'] = True
    if ('TIRED' in st.upper() and _cn.get('bolt')) or now > _cn['until']:
        log('CORNER end %.1f s: %s at %s' % (now - _cn['t0'], st, _f(l)))
        _cn.clear()
        return
    if not _cn.get('bolt'):
        return   # still tired from before: wait for it to bolt again
    s = 1.0 if l.y < -1000 else -1.0   # the near crew on the hold-centre side
    d.teleport('server', l.x, l.y + s * _cn['near'], -90 if s > 0 else 90)
    d.teleport('client', l.x, l.y - s * _cn['far'], 90 if s > 0 else -90)


def near_stow(who, dist=90.0):
    """Server-teleport who to stand dist cm from the stowaway on the side toward the hold's centre line (X 0)."""
    l = _stow('server').get_actor_location()
    dx, dy = (0.0, 1.0) if abs(l.x) < 40 else ((-1.0 if l.x > 0 else 1.0), 0.0)
    if dy and l.y > -600:
        dy = -1.0
    import math
    yaw = math.degrees(math.atan2(-dy, -dx))
    d.teleport(who, l.x + dx * dist, l.y + dy * dist, yaw)
    log('NEAR %s %.0f cm from the stowaway at %s' % (who, dist, _f(l)))
