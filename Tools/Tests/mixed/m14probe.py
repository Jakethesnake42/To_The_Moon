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


def sweep(tag='', who='client', zmin=-5000.0):
    """Fall sweep: on that machine, every actor that is hidden with a root that simulates physics, and every actor below
    zmin. Logs SWEEP <tag> lines, then a count."""
    world = d.pc(who).get_world()
    n = 0
    total = 0
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        total += 1
        try:
            root = a.get_editor_property('RootComponent')
        except Exception:
            root = None
        sim = False
        try:
            sim = bool(root and isinstance(root, unreal.PrimitiveComponent) and root.is_simulating_physics())
        except Exception:
            pass
        hid = a.get_editor_property('bHidden')
        z = a.get_actor_location().z
        if (hid and sim) or z < zmin:
            n += 1
            tags = ','.join(str(t) for t in a.tags)
            log('SWEEP %s %s %s (%s) hid=%s sim=%s at %s tags=[%s]' % (tag, who, a.get_name(), a.get_class().get_name(), hid, sim, _f(a.get_actor_location()), tags))
    log('SWEEP %s %s: %d offender(s) of %d actors' % (tag, who, n, total))


def find(tag, words, who='server'):
    """Log every actor on that machine whose name contains one of the words: name, class, location, hidden, simulating."""
    world = d.pc(who).get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        n = a.get_name()
        if any(w in n for w in words):
            i = _info(a)
            log('FIND %s %s %s (%s) at %s hid=%s sim=%s' % (tag, who, n, a.get_class().get_name(), _f(i['loc']), i['hid'], i['sim']))


def hose(tag=''):
    """For each machine: the pump station's hose tether (tethered actor) and every instanced mesh component on the station
    (instance count, visible) - the drawn hose segments."""
    for who in ('server', 'client'):
        world = d.pc(who).get_world()
        for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            if 'FuelPumpStation' not in a.get_name():
                continue
            parts = []
            for c in a.get_components_by_class(unreal.ActorComponent):
                cn = c.get_class().get_name()
                if 'Hose' in cn or 'Instanced' in cn:
                    s = '%s(%s)' % (c.get_name(), cn)
                    try:
                        s += ' tethered=%s' % (c.get_editor_property('TetheredActor').get_name() if c.get_editor_property('TetheredActor') else None)
                    except Exception:
                        pass
                    try:
                        s += ' n=%d vis=%s' % (c.get_instance_count(), c.is_visible())
                    except Exception:
                        pass
                    parts.append(s)
            log('HOSE %s %s %s hid=%s: %s' % (tag, who, a.get_name(), a.get_editor_property('bHidden'), ' | '.join(parts)))


def hosepts(tag=''):
    """The drawn hose segments' world positions (first, middle, last) and scale on each machine."""
    for who in ('server', 'client'):
        world = d.pc(who).get_world()
        for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            if 'FuelPumpStation' not in a.get_name():
                continue
            for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
                n = c.get_instance_count()
                pts = []
                for i in sorted(set([0, n // 2, n - 1])):
                    t = c.get_instance_transform(i, True)
                    if isinstance(t, (tuple, list)):
                        t = [x for x in t if isinstance(x, unreal.Transform)][0]
                    pts.append('%d:%s s%s' % (i, _f(t.translation), _f(t.scale3d)))
                log('HOSEPTS %s %s n=%d hidingame=%s mesh=%s %s' % (tag, who, n, c.get_editor_property('bHiddenInGame'), c.get_editor_property('StaticMesh').get_name() if c.get_editor_property('StaticMesh') else None, ' '.join(pts)))


def place_actor(name, x, y, z, who='server'):
    """Server: move the actor with this name to (x, y, z), velocities zeroed."""
    world = d.pc(who).get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        if a.get_name() == name:
            a.set_actor_location(unreal.Vector(x, y, z), False, True)
            root = a.get_editor_property('RootComponent')
            try:
                root.set_physics_linear_velocity(unreal.Vector(0, 0, 0))
                root.set_physics_angular_velocity_in_degrees(unreal.Vector(0, 0, 0))
            except Exception:
                pass
            log('PLACEACTOR %s at %s' % (name, _f(a.get_actor_location())))
            return
    log('PLACEACTOR %s not found' % name)


def track(tag, names):
    """Both machines: each named actor's hidden, collision, simulating, location and the gap; MISSING if gone."""
    for n in names:
        parts = []
        locs = []
        for who in ('server', 'client'):
            world = d.pc(who).get_world()
            hit = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a.get_name() == n]
            if not hit:
                parts.append('%s MISSING' % who[0].upper())
                continue
            i = _info(hit[0])
            locs.append(i['loc'])
            parts.append('%s hid=%d col=%d/%s sim=%s at %s' % (who[0].upper(), i['hid'], i['col'], i['qc'], i['sim'], _f(i['loc'])))
        gap = (locs[0] - locs[1]).length() if len(locs) == 2 else -1
        log('TRACK %s %s: %s | gap %.2f cm' % (tag, n, ' || '.join(parts), gap))


def track_cls(tag, cls):
    """Both machines: every actor whose class name contains cls (use a class with one instance), as track() does."""
    locs = []
    parts = []
    for who in ('server', 'client'):
        world = d.pc(who).get_world()
        hit = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if cls in a.get_class().get_name()]
        if not hit:
            parts.append('%s MISSING' % who[0].upper())
            continue
        for a in hit:
            i = _info(a)
            locs.append(i['loc'])
            parts.append('%s %s hid=%d col=%d/%s sim=%s awake=%s at %s' % (who[0].upper(), i['name'], i['hid'], i['col'], i['qc'], i['sim'], i['awake'], _f(i['loc'])))
    gap = (locs[0] - locs[-1]).length() if len(locs) >= 2 else -1
    log('TRACKC %s %s: %s | gap %.2f cm' % (tag, cls, ' || '.join(parts), gap))


def _hose_points(who):
    world = d.pc(who).get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        if 'FuelPumpStation' not in a.get_name():
            continue
        for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            pts = []
            for i in range(c.get_instance_count()):
                t = c.get_instance_transform(i, True)
                if isinstance(t, (tuple, list)):
                    t = [x for x in t if isinstance(x, unreal.Transform)][0]
                pts.append(t.translation)
            return pts, c.is_visible() and not c.get_editor_property('bHiddenInGame') and not a.get_editor_property('bHidden')
    return [], False


def hosez(tag=''):
    """The drawn depot hose on both machines: segment count, every segment's z, the lowest z, visible, and the largest
    server-client segment gap."""
    got = {}
    for who in ('server', 'client'):
        pts, vis = _hose_points(who)
        got[who] = pts
        zs = ' '.join('%.0f' % p.z for p in pts)
        log('HOSEZ %s %s n=%d vis=%s minz=%.1f maxz=%.1f z: %s' % (tag, who, len(pts), vis, min([p.z for p in pts] or [0]), max([p.z for p in pts] or [0]), zs))
    s, c = got.get('server', []), got.get('client', [])
    if s and len(s) == len(c):
        g = max((a - b).length() for a, b in zip(s, c))
        log('HOSEZ %s gap max %.2f cm (first %s last %s)' % (tag, g, _f(s[0]), _f(s[-1])))


def look_post(who='server', dist=260.0, side=0.0):
    """Stand player who dist cm in front of the shore leave post (the lounge post, not the cabin repeater) and look at its
    text (140 cm up), kept. Logs the post's location and its text lines."""
    world = d.pc(who).get_world()
    posts = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
             if 'ShoreLeavePost' in a.get_class().get_name() and 'Repeater' not in a.get_class().get_name()]
    if not posts:
        log('POST none in %s' % who)
        return
    a = posts[0]
    l, f, r = a.get_actor_location(), a.get_actor_forward_vector(), a.get_actor_right_vector()
    texts = []
    for c in a.get_components_by_class(unreal.TextRenderComponent):
        try:
            texts.append('%s="%s"@%.0f vis=%s' % (c.get_name(), c.get_editor_property('text'), c.get_editor_property('relative_location').z, c.is_visible()))
        except Exception as ex:
            texts.append('%s ?%s' % (c.get_name(), ex))
    log('POST %s %s at %s fwd %s | %s' % (who, a.get_name(), _f(l), _f(f), ' | '.join(texts)))
    p = l + f * dist + r * side
    d.teleport(who, p.x, p.y, 0.0)
    d.look_at(who, (l.x, l.y, l.z + 140.0), True)
