"""Mixed runs 14a probes (editor-operator, PIE). Log lines start with [M14].

state(tag, ids): for each manifest item (crates C-, bags L-) on the server and the client: object name, hidden, collision,
  simulating, awake, removed-by-ground-crew flag, bAlwaysRelevant, position and yaw; then the server-client gap (cm, deg).
  An item missing on a machine is listed as MISSING.
sleepwatch(ids, secs, tag): every 0.1 s for secs, logs when each item first sleeps on each machine and the largest gap.
"""
import time
import unreal
import cargo_driver as d

try:
    import s8
except Exception:
    s8 = None


def log(m):
    unreal.log('[M14] ' + m)


def _items(name):
    return d.crates(d.pc(name))


def _info(a):
    root = a.get_editor_property('RootComponent')
    sim = awake = None
    try:
        sim = root.is_simulating_physics()
        awake = root.is_any_rigid_body_awake()
    except Exception:
        pass
    ci = a.get_component_by_class(unreal.CargoItemComponent)
    rem = None
    try:
        rem = ci.is_removed_by_ground_crew()
    except Exception:
        try:
            rem = ci.get_editor_property('bRemovedByGroundCrew')
        except Exception:
            pass
    try:
        rel = a.get_editor_property('bAlwaysRelevant')
    except Exception:
        rel = None
    hid = a.get_editor_property('bHidden')
    col = a.get_actor_enable_collision()
    try:
        qc = str(root.get_collision_enabled()).split('.')[-1].rstrip('>').split(':')[0]
    except Exception:
        qc = '?'
    return dict(name=a.get_name(), hid=hid, col=col, qc=qc, sim=sim, awake=awake, rem=rem, rel=rel,
                loc=a.get_actor_location(), rot=a.get_actor_rotation())


def _f(v):
    return '(%.1f, %.1f, %.1f)' % (v.x, v.y, v.z)


def _rotgap(a, b):
    g = 0.0
    for p in ('roll', 'pitch', 'yaw'):
        x = abs(getattr(a, p) - getattr(b, p)) % 360.0
        g = max(g, min(x, 360.0 - x))
    return g


def state(tag='', ids=None):
    s, c = _items('server'), _items('client')
    keys = sorted(set(s) | set(c))
    if ids:
        keys = [k for k in keys if any(k.startswith(i) for i in ids)]
    for k in keys:
        row = []
        si = _info(s[k]) if k in s else None
        cl = _info(c[k]) if k in c else None
        for who, i in (('S', si), ('C', cl)):
            if i is None:
                row.append('%s MISSING' % who)
            else:
                row.append('%s %s hid=%d col=%d/%s sim=%s awake=%s rem=%s rel=%s at %s yaw %.1f' % (
                    who, i['name'], i['hid'], i['col'], i['qc'], i['sim'], i['awake'], i['rem'], i['rel'], _f(i['loc']), i['rot'].yaw))
        gap = ''
        if si and cl:
            gap = ' | gap %.2f cm %.2f deg' % ((si['loc'] - cl['loc']).length(), _rotgap(si['rot'], cl['rot']))
        log('STATE %s %s: %s%s' % (tag, k, ' || '.join(row), gap))


_sw = {}
_swh = [None]


def sleepwatch(ids=('C-',), secs=4.0, tag='SW'):
    _sw.clear()
    _sw.update(dict(ids=ids, t0=time.time(), until=time.time() + secs, tag=tag, next=0.0, slept={}, gap={}))
    if _swh[0] is None:
        _swh[0] = unreal.register_slate_post_tick_callback(_sw_tick)
    log('SLEEPWATCH %s %s %.1fs' % (tag, list(ids), secs))


def _sw_tick(dt):
    if not _sw:
        return
    now = time.time()
    if now < _sw['next']:
        return
    _sw['next'] = now + 0.1
    t = now - _sw['t0']
    try:
        s, c = _items('server'), _items('client')
        for k in sorted(set(s) & set(c)):
            if not any(k.startswith(i) for i in _sw['ids']):
                continue
            si, ci = _info(s[k]), _info(c[k])
            for who, i in (('S', si), ('C', ci)):
                if (k, who) not in _sw['slept'] and i['awake'] is False:
                    _sw['slept'][(k, who)] = t
            g = (si['loc'] - ci['loc']).length()
            r = _rotgap(si['rot'], ci['rot'])
            og = _sw['gap'].get(k, (0.0, 0.0))
            _sw['gap'][k] = (max(og[0], g), max(og[1], r))
    except Exception as e:
        log('SW error %s' % e)
    if now >= _sw['until']:
        keys = sorted(set(k for k, _ in _sw['slept']) | set(_sw['gap']))
        for k in keys:
            log('SLEEPWATCH %s %s: asleep S %s C %s | max gap %.2f cm %.2f deg' % (
                _sw['tag'], k, _fmt(_sw['slept'].get((k, 'S'))), _fmt(_sw['slept'].get((k, 'C'))),
                _sw['gap'].get(k, (0, 0))[0], _sw['gap'].get(k, (0, 0))[1]))
        _sw.clear()


def _fmt(t):
    return 'never' if t is None else '%.1fs' % t


def walk_through(who, cid):
    """Teleport who onto item cid's spot (server's location) and report where the pawn ends up after a moment."""
    a = _items('server')[cid]
    l = a.get_actor_location()
    d.teleport(who, l.x + 120, l.y, 180.0)
    d.walk(who, l.x - 120, l.y, look=None, speed=1.0, timeout=4.0)
    log('WALKTHROUGH %s through %s spot %s (started 120 cm +X, walking to 120 cm -X)' % (who, cid, _f(l)))


def where(who, tag=''):
    p = d.pawn(who)
    log('WHERE %s %s %s' % (tag, who, _f(p.get_actor_location())))


def stmt_texts(name='server', tag=''):
    """Every visible TextBlock in name's results widget, in widget order, one [M14] line each (the statement as text)."""
    import rc
    n = 0
    for t in rc._in_world(name, unreal.TextBlock):
        try:
            s = str(t.get_text()).strip()
            if s and t.is_visible():
                log('TXT %s %s: %s' % (tag, name, s.replace('\n', ' / ')))
                n += 1
        except Exception:
            pass
    log('TXT %s %s: %d lines' % (tag, name, n))


def place(cid, x, y, z, yaw=0.0):
    """Server: teleport manifest item cid to (x, y, z) with yaw, velocities zeroed (replicates to clients)."""
    a = _items('server')[cid]
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, yaw), False, True)
    root = a.get_editor_property('RootComponent')
    try:
        root.set_physics_linear_velocity(unreal.Vector(0, 0, 0))
        root.set_physics_angular_velocity_in_degrees(unreal.Vector(0, 0, 0))
    except Exception:
        pass
    log('PLACE %s at (%.0f, %.0f, %.0f) yaw %.0f' % (cid, x, y, z, yaw))
