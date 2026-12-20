# Dome terminal T1 test helpers (PIE bridge). Loaded by dome/t1_lib.sh (loadt1). Docs/DomeTerminal_Plan.md "Test plan".
# Layout (t1_place.py): dome centre (0, 3200, 35) r 15 m, pylon at its centre, GATE 1 X -200..200 at Y 605, tube to
# Y 1714. Every DT_* actor is either Destination layer (visual) or ShipExterior_Depot (collision, nav).
import unreal, time
import cargo_driver as d

DOME = (0.0, 3200.0, 35.0)
PYLON_TOP = (0.0, 3200.0, 330.0)


def log(m):
    unreal.log('[T1T] ' + m)


def _acts(who, prefix='DT_'):
    return [a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor) if _label(a).startswith(prefix)]


def _label(a):
    try:
        return a.get_actor_label()
    except Exception:
        return ''


def find(who, label):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
        if _label(a) == label:
            return a
    return None


def vis(who='server', tag=''):
    """Every DT_ actor on this machine: shown or hidden, collision on or off, where it is drawn now."""
    r = []
    for a in sorted(_acts(who), key=_label):
        l = a.get_actor_location()
        r.append('%s:%s%s@(%.0f,%.0f,%.0f)x%.2f' % (_label(a)[3:], 'H' if a.get_editor_property('hidden') else 'v',
                                                  'C' if a.get_actor_enable_collision() else '', l.x, l.y, l.z, a.get_actor_scale3d().x))
    log('VIS %s %s n %d | %s' % (tag, who, len(r), ' '.join(r)))


def look_dome(who='server', z=900.0):
    """Aim who's view at the dome (its cupola where the Destination layer draws it now)."""
    c = find(who, 'DT_Dome_Cupola')
    if not c:
        log('LOOKDOME %s: no cupola' % who); return
    l = c.get_actor_location()
    s = c.get_actor_scale3d().x
    tgt = (l.x, l.y, l.z - 600.0 * s)
    d.look_at(who, tgt, keep=True)
    e = d._eye(who)
    log('LOOKDOME %s eye (%.0f, %.0f, %.0f) cupola (%.0f, %.0f, %.0f) layer scale %.3f range %.0f m hidden %s' % (
        who, e.x, e.y, e.z, l.x, l.y, l.z, s, (l - e).length() / 100.0, c.get_editor_property('hidden')))


def navpaths(tag=''):
    """NavMesh paths on the server's world (dynamic nav, as the depot exterior has it now)."""
    w = d.pc('server')
    NS = unreal.NavigationSystemV1
    V = unreal.Vector
    for nm, a, b in (('door->gate1', V(0, -300, 40), V(0, 640, 40)), ('door->tube', V(0, -300, 40), V(0, 1300, 40)),
                     ('door->dome_front', V(0, -300, 40), V(0, 2200, 40)), ('door->pylon_E', V(0, -300, 40), V(400, 3200, 40)),
                     ('door->dome_far', V(0, -300, 40), V(0, 4400, 40)), ('lounge->dome_W', V(-900, 260, 40), V(-900, 3400, 40)),
                     ('dome_far->door', V(0, 4400, 40), V(0, -300, 40))):
        p = NS.find_path_to_location_synchronously(w, a, b)
        if not p or not p.path_points:
            log('NAVPATH %s %s: none' % (tag, nm)); continue
        pts = p.path_points
        ln = sum((pts[i + 1] - pts[i]).length() for i in range(len(pts) - 1))
        log('NAVPATH %s %s: %d pts len %.0f partial %s end (%.0f, %.0f)' % (tag, nm, len(pts), ln, p.is_partial(), pts[-1].x, pts[-1].y))


def send(pid, x, y):
    """Server: tell passenger pid's AI controller to walk to (x, y) on the NavMesh."""
    import px
    a = px.pax(d.pc('server')).get(pid)
    if not a:
        log('SEND %s: no such passenger' % pid); return
    c = a.get_controller()
    r = c.move_to_location(unreal.Vector(x, y, 125), 60.0, True, True, True, True, None, True) if c else None
    l = a.get_actor_location()
    log('SEND %s from (%.0f, %.0f) to (%.0f, %.0f): %s %s' % (pid, l.x, l.y, x, y, c.get_class().get_name() if c else None, r))


_pt = {}


def _pt_tick(dt):
    if not _pt or time.time() > _pt['until']:
        if _pt.get('h') is not None:
            unreal.unregister_slate_post_tick_callback(_pt['h'])
            log('PAXDOME %s done: through GATE 1 %s, in the dome %s' % (_pt['tag'], sorted(_pt['gate']), sorted(_pt['dome'])))
            _pt.clear()
        return
    if time.time() < _pt['next']:
        return
    _pt['next'] = time.time() + _pt['period']
    try:
        import px
        r = []
        for who in ('server', 'client'):
            for pid, a in sorted(px.pax(d.pc(who)).items()):
                if pid not in _pt['ids']:
                    continue
                l = a.get_actor_location()
                if who == 'server':
                    if abs(l.x) < 200 and 590 < l.y < 640:
                        _pt['gate'].add(pid)
                    if ((l.x - DOME[0]) ** 2 + (l.y - DOME[1]) ** 2) ** 0.5 < 1450:
                        _pt['dome'].add(pid)
                r.append('%s %s (%.0f,%.0f,%.0f)' % (who[0], pid, l.x, l.y, l.z))
        log('PD %s %.1f | %s' % (_pt['tag'], time.time() - _pt['t0'], ' | '.join(r)))
    except Exception as e:
        log('PD err %s' % e)


def paxdome(ids, seconds=40.0, period=1.0, tag='pd'):
    """Track passengers ids on both machines; at the end say who crossed GATE 1 and who reached the dome (server)."""
    if _pt.get('h') is not None:
        unreal.unregister_slate_post_tick_callback(_pt['h'])
    _pt.clear()
    _pt.update(dict(ids=set(ids), until=time.time() + seconds, period=period, next=0.0, tag=tag, t0=time.time(), gate=set(), dome=set()))
    _pt['h'] = unreal.register_slate_post_tick_callback(_pt_tick)


def bodies(tag=''):
    """Simulating physics bodies on each machine (crates, props) and the passengers/players count."""
    for who in ('server', 'client'):
        n = 0
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
            for c in a.get_components_by_class(unreal.PrimitiveComponent):
                if c.is_simulating_physics():
                    n += 1
        log('BODIES %s %s: %d simulating components, %d passengers' % (tag, who, n,
            len(unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.PassengerCharacter))))


_ft = {}


def _ft_tick(dt):
    if not _ft:
        return
    _ft['dts'].append(dt)
    if time.time() > _ft['until']:
        unreal.unregister_slate_post_tick_callback(_ft['h'])
        v = sorted(_ft['dts'])
        n = len(v)
        log('FRAMES %s: %d frames in %.1f s, avg %.1f ms, p50 %.1f, p95 %.1f, max %.1f ms' % (
            _ft['tag'], n, sum(v), 1000 * sum(v) / n, 1000 * v[n // 2], 1000 * v[int(n * 0.95)], 1000 * v[-1]))
        _ft.clear()


def frames(secs=5.0, tag='ft'):
    """Editor frame times (every PIE window draws in the same frame) over secs: avg, p50, p95, max."""
    if _ft.get('h') is not None:
        unreal.unregister_slate_post_tick_callback(_ft['h'])
    _ft.clear()
    _ft.update(dict(dts=[], until=time.time() + secs, tag=tag))
    _ft['h'] = unreal.register_slate_post_tick_callback(_ft_tick)


def dtvis(on, tag=''):
    """Show or hide every DT_ visual (not the collision proxies) on both machines, by component visibility (the
    exterior root re-shows hidden Destination actors, so actor hiding doesn't stick). For an A/B frame-time check."""
    n = 0
    for who in ('server', 'client'):
        for a in _acts(who):
            if _label(a).endswith('Collision'):
                continue
            for c in a.get_components_by_class(unreal.PrimitiveComponent):
                c.set_visibility(on)
                n += 1
    log('DTVIS %s %s: %d components' % (tag, on, n))
