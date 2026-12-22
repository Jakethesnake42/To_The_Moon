# Dome terminal T2 + T3 test helpers (PIE bridge). Loaded by dome/t2_lib.sh (loadt2). Placement: dome/t2_place.py
# (DTK_* actors: the kit in the Destination layer, the flip board, horn speaker, lights, chair collision and attraction
# points in the Depot set). Reuses dome_t1 (send, paxdome, navpaths, bodies, frames).
import unreal, time
import cargo_driver as d
import dome_t1 as t1
from dome_t1 import send, paxdome, navpaths, bodies, frames, find, _label

DOME = t1.DOME


def log(m):
    unreal.log('[T2T] ' + m)


def _acts(who, prefix='DTK_'):
    return [a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor) if _label(a).startswith(prefix)]


def vis(who='server', tag=''):
    """DTK_ actors and DK_Depot_Station on this machine: shown/hidden, collision, where and how big they are drawn."""
    r = []
    for a in sorted(_acts(who) + [x for x in [find(who, 'DK_Depot_Station')] if x], key=_label):
        if _label(a).startswith('DTK_Pt_'):
            continue
        l = a.get_actor_location()
        r.append('%s:%s%s@(%.0f,%.0f,%.0f)x%.2f' % (_label(a).replace('DTK_', ''), 'H' if a.get_editor_property('hidden') else 'v',
                                                  'C' if a.get_actor_enable_collision() else '', l.x, l.y, l.z, a.get_actor_scale3d().x))
    st = find(who, 'DK_Depot_Station')
    m = st.static_mesh_component.static_mesh.get_name() if st else None
    log('VIS %s %s n %d station mesh %s | %s' % (tag, who, len(r), m, ' '.join(r)))


def look_dome(who='server', z=-200.0):
    """Aim who's view at the dome where the Destination layer draws it now."""
    c = find(who, 'DTK_Dome')
    if not c:
        log('LOOKDOME %s: no DTK_Dome' % who); return
    l = c.get_actor_location()
    s = c.get_actor_scale3d().x
    d.look_at(who, (l.x, l.y, l.z + z * s), keep=True)
    e = d._eye(who)
    log('LOOKDOME %s eye (%.0f, %.0f, %.0f) dome (%.0f, %.0f, %.0f) layer scale %.3f range %.0f m hidden %s' % (
        who, e.x, e.y, e.z, l.x, l.y, l.z, s, (l - e).length() / 100.0, c.get_editor_property('hidden')))


def _rows(who):
    """The flip board's first face, as drawn on this machine (its TextRender rows), and whether it is hidden."""
    b = find(who, 'DTK_FlipBoard')
    if not b:
        return None, None, 0
    texts = b.get_components_by_class(unreal.TextRenderComponent)
    rows = [str(tr.get_editor_property('text')) for tr in texts[:3]]
    return rows, b.get_editor_property('hidden'), len(texts)


def board(who='server', tag=''):
    rows, hid, n = _rows(who)
    log('BOARD %s %s hidden %s faces*rows %d | %s' % (tag, who, hid, n, ' | '.join('[%s]' % r.rstrip() for r in (rows or []))))


_bw = {}


def _bw_tick(dt):
    if not _bw:
        return
    now = time.time()
    if now > _bw['until']:
        unreal.unregister_slate_post_tick_callback(_bw['h'])
        log('BOARDWATCH %s done: %s' % (_bw['tag'], ', '.join('%s %d changes (%d mid-flip frames)' % (w, _bw['n'][w], _bw['mid'][w])
                                                              for w in _bw['who'])))
        _bw.clear()
        return
    for w in _bw['who']:
        try:
            rows, hid, _ = _rows(w)
        except Exception as e:
            log('BW err %s' % e); continue
        if rows is None:
            continue
        key = tuple(rows)
        if key != _bw['last'].get(w):
            _bw['n'][w] += 1
            # a row with a character between its old and new text is mid-flip: count frames whose rows match neither
            # the first nor the latest settled text (rough, logged for the eye)
            mid = _bw['last'].get(w) is not None
            if mid:
                _bw['mid'][w] += 1
            if _bw['n'][w] <= _bw['maxlog'] or not mid:
                log('BW %s %.2f %s%s | %s' % (_bw['tag'], now - _bw['t0'], w, ' H' if hid else '', ' | '.join('[%s]' % r.rstrip() for r in rows)))
            _bw['last'][w] = key
            _bw.setdefault('since', {})[w] = now
        elif now - _bw.get('since', {}).get(w, now) > 0.4 and _bw.get('settled', {}).get(w) != key:
            # unchanged for 0.4 s: a settled text (the clock ticks each second, so log the status row's word only once)
            _bw.setdefault('settled', {})[w] = key
            word = key[2].rstrip()[:12] if len(key) > 2 else ''
            if _bw.setdefault('words', {}).setdefault(w, []) == [] or _bw['words'][w][-1] != word:
                _bw['words'][w].append(word)
                log('BWSET %s %.2f %s%s | %s' % (_bw['tag'], now - _bw['t0'], w, ' H' if hid else '', ' | '.join('[%s]' % r.rstrip() for r in key)))


def boardwatch(secs=20.0, tag='bw', who=('server', 'client'), maxlog=60):
    """Log every change of the board's first face on each machine for secs (the flips show as a run of changes)."""
    if _bw.get('h') is not None:
        unreal.unregister_slate_post_tick_callback(_bw['h'])
    _bw.clear()
    _bw.update(dict(until=time.time() + secs, tag=tag, t0=time.time(), who=list(who), last={}, n={w: 0 for w in who},
                    mid={w: 0 for w in who}, maxlog=maxlog))
    _bw['h'] = unreal.register_slate_post_tick_callback(_bw_tick)


def pts(who='server'):
    """The dome's attraction points as this machine has them."""
    r = []
    for a in _acts(who, 'DTK_Pt_'):
        l = a.get_actor_location()
        r.append('%s(%.0f,%.0f)%s' % (_label(a)[7:], l.x, l.y, a.get_editor_property('type')))
    log('PTS %s n %d | %s' % (who, len(r), ' '.join(sorted(r))))


def send_pt(pid, label):
    """Server: walk passenger pid to the attraction point with this label (just a MoveTo, like send)."""
    a = find('server', label)
    if not a:
        log('SENDPT %s: no %s' % (pid, label)); return
    l = a.get_actor_location()
    send(pid, l.x, l.y)


def at_points(tag=''):
    """Server: each passenger within 1.5 m (2D) of a dome point: the point, the 2D distance (cm) and the passenger's goal."""
    import px
    ps = [(_label(a), a.get_actor_location()) for a in _acts('server', 'DTK_Pt_')]
    r = []
    for pid, p in sorted(px.pax(d.pc('server')).items()):
        l = p.get_actor_location()
        best, dist = None, 1e9
        for q in ps:
            dd = ((q[1].x - l.x) ** 2 + (q[1].y - l.y) ** 2) ** 0.5
            if dd < dist:
                best, dist = q, dd
        if best and dist < 150:
            r.append('%s@%s %.0fcm' % (pid, best[0][7:], dist))
    log('ATPTS %s %d | %s' % (tag, len(r), ' '.join(r)))


def dtvis(on, tag=''):
    """Show or hide every dome kit visual (DTK_Dome, DTK_Gangway, DTK_FlipBoard, the lights) and the far model on both
    machines, by component visibility (the exterior root re-shows hidden Destination actors). For a GPU A/B."""
    n = 0
    for who in ('server', 'client'):
        for a in _acts(who) + [x for x in [find(who, 'DK_Depot_Station')] if x]:
            lb = _label(a)
            if lb.endswith('Collision') or lb.startswith('DTK_Pt_'):
                continue
            for c in a.get_components_by_class(unreal.SceneComponent):
                if isinstance(c, (unreal.PrimitiveComponent, unreal.LightComponent)):
                    c.set_visibility(on)
                    n += 1
    log('DTVIS %s %s: %d components' % (tag, on, n))


def fuel():
    """The tank as the server's nav sim has it (NavFuel with no argument prints it)."""
    d.pc('server').console_command('NavFuel')


def ppv(ev=None, enabled=None, tag=''):
    """Both machines: set PPV_DomeExposure's fixed EV100 (min = max) and/or enable it (X1 tuning in PIE)."""
    for who in ('server', 'client'):
        v = find(who, 'PPV_DomeExposure')
        if not v:
            log('PPV %s: none on %s' % (tag, who)); continue
        if enabled is not None:
            v.set_editor_property('enabled', enabled)
        if ev is not None:
            s = v.get_editor_property('settings')
            s.set_editor_property('auto_exposure_min_brightness', float(ev))
            s.set_editor_property('auto_exposure_max_brightness', float(ev))
            v.set_editor_property('settings', s)
        s = v.get_editor_property('settings')
        log('PPV %s %s enabled %s hidden %s EV %.2f..%.2f bloom %.2f' % (tag, who, v.get_editor_property('enabled'), v.get_editor_property('hidden'),
            s.get_editor_property('auto_exposure_min_brightness'), s.get_editor_property('auto_exposure_max_brightness'), s.get_editor_property('bloom_intensity')))


def chair_ignore_pawn():
    """PIE only (server and client copies): the hidden chair collision copy ignores Pawn, gameplay-coder's fallback 2."""
    n = 0
    for tag in ('server', 'client'):
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(tag), unreal.Actor):
            if _label(a) == 'DTK_Dome_ChairCollision':
                for c in a.get_components_by_class(unreal.StaticMeshComponent):
                    c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_IGNORE)
                    n += 1
    log('CHAIRNOPAWN %d chair collision components ignore Pawn' % n)
