"""F4 asteroid field / radar test helpers (PIE, through the bridge). editor-operator.

  f4.state(tag)            one line per machine: field state, contacts in range, nearest threat, lamps, arrows, klaxon.
  f4.watch(seconds, tag)   log every lamp / arrow / klaxon change on both machines (with time), then a SUMMARY.
  f4.rocks(tag)            compare the drawn rock instances (ISMs of AAsteroidFieldActor) between server and client.
  f4.pilot_view(name)      level the seated pilot's view straight ahead (pitch 0 in the seat frame).
Logs "LogPython: [F4] ...". The tick handle lives on sys._f3_handle so the bridge's PIE-end cleanup unregisters it.
"""
import sys
import time

import unreal
import cargo_driver as d


def log(msg):
    unreal.log("[F4] " + msg)


def _console(ctx):
    a = unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.FlightDeckConsole)
    return a[0] if a else None


def _field(ctx):
    return unreal.AsteroidFieldComponent.get(ctx)


def _mesh(c, comp):
    for cc in c.get_components_by_class(unreal.StaticMeshComponent):
        if cc.get_name() == comp:
            sm = cc.static_mesh
            if not sm or not cc.is_visible():
                return '-'
            return 'ON' if sm.get_name().endswith('_On') else 'off'
    return '?'


def _klaxon(ctx):
    for a in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.StaticMeshActor):
        if a.get_actor_label() == 'FD_Klaxon' or a.get_name().startswith('FD_Klaxon'):
            for ch in a.root_component.get_children_components(True):
                if isinstance(ch, unreal.AudioComponent):
                    return 'PLAY' if ch.is_playing() else 'stop'
            return 'none'
    c = _console(ctx)
    if c:
        for ch in c.get_components_by_class(unreal.AudioComponent):
            pass
    return 'nohorn'


def snap(name):
    ctx = d.pc(name)
    c = _console(ctx)
    f = _field(ctx)
    st = str(f.get_field_state()).split('.')[-1] if f else '?'
    r = f.get_radar_contacts() if f else (0, [])
    n = r[0] if isinstance(r, tuple) else r
    thr = f.get_nearest_threat() if f else None
    tline = '-'
    if isinstance(thr, tuple) and thr[0]:
        t = thr[1]
        tline = '#%d %s t%.1f gap%.1f' % (t.rock_index, str(t.size).split('.')[-1], t.time_to_closest_s, t.closest_gap_m)
    elif thr is True:
        tline = 'yes'
    lamps = (_mesh(c, 'RockLamp'), _mesh(c, 'CollisionLamp'), _mesh(c, 'ArrowLeft'), _mesh(c, 'ArrowRight'),
             _mesh(c, 'ArrowHigh'), _mesh(c, 'ArrowLow')) if c else ('?',) * 6
    return {'st': st, 'n': n, 'thr': tline, 'lamps': lamps, 'klax': _klaxon(ctx)}


def _fmt(s):
    return '%s rocks%d thr[%s] ROCK %s COLL %s L%s R%s H%s Lo%s klaxon %s' % (
        s['st'], s['n'], s['thr'], s['lamps'][0], s['lamps'][1], s['lamps'][2], s['lamps'][3], s['lamps'][4], s['lamps'][5], s['klax'])


def state(tag=''):
    for n in ('server', 'client'):
        try:
            log('STATE %s %s: %s' % (tag, n, _fmt(snap(n))))
        except Exception as e:
            log('STATE %s %s: ERR %s' % (tag, n, e))


W = {}


def _key(s):
    return (s['lamps'][0], s['lamps'][1], s['lamps'][2], s['lamps'][3], s['lamps'][4], s['lamps'][5], s['klax'])


def _tick(dt):
    if not W:
        return
    now = time.time()
    W.setdefault('dts', []).append((dt, W.get('active', False)))
    if now >= W['end']:
        for n in ('server', 'client'):
            s = W['cnt'][n]
            log('SUMMARY %s %s: ROCK on %d times (%.1f s), COLL on-frames %.1f s, klaxon starts %d (%.1f s), arrows seen %s' % (
                W['tag'], n, s['rock_on'], s['rock_t'], s['coll_t'], s['klax_on'], s['klax_t'], sorted(s['arrows'])))
        a = sorted(x for x, act in W.get('dts', []) if act)
        if a:
            log('SUMMARY %s frame dt while ACTIVE: avg %.1f ms p95 %.1f max %.1f (%d frames)' % (
                W['tag'], 1000 * sum(a) / len(a), 1000 * a[int(len(a) * 0.95)], 1000 * a[-1], len(a)))
        W.clear()
        return
    if now < W['next']:
        return
    W['next'] = now + 0.05
    t = now - W['t0']
    for n in ('server', 'client'):
        try:
            s = snap(n)
        except Exception as e:
            continue
        k = _key(s)
        if n == 'server':
            W['active'] = s['st'].startswith('ACTIVE')
        cnt = W['cnt'][n]
        dt_ = t - cnt['last_t']
        cnt['last_t'] = t
        if cnt['prev'] is not None:
            p = cnt['prev']
            if p[0] == 'ON':
                cnt['rock_t'] += dt_
            if p[1] == 'ON':
                cnt['coll_t'] += dt_
            if p[6] == 'PLAY':
                cnt['klax_t'] += dt_
        if k[0] == 'ON' and (cnt['prev'] is None or cnt['prev'][0] != 'ON'):
            cnt['rock_on'] += 1
        if k[6] == 'PLAY' and (cnt['prev'] is None or cnt['prev'][6] != 'PLAY'):
            cnt['klax_on'] += 1
        for i, nm in ((2, 'L'), (3, 'R'), (4, 'H'), (5, 'Lo')):
            if k[i] == 'ON':
                cnt['arrows'].add(nm)
        # log changes (ignore the COLLISION blink itself: log only when klaxon / rock / arrows change)
        kk = (k[0], k[2], k[3], k[4], k[5], k[6])
        if kk != cnt['prevk']:
            log('W %s %6.2f %s %s' % (W['tag'], t, n, _fmt(s)))
            cnt['prevk'] = kk
        cnt['prev'] = k


def watch(seconds=30.0, tag='w'):
    W.clear()
    W.update({'end': time.time() + seconds, 'next': 0.0, 't0': time.time(), 'tag': tag,
              'cnt': {n: {'prev': None, 'prevk': None, 'last_t': 0.0, 'rock_on': 0, 'rock_t': 0.0, 'coll_t': 0.0,
                          'klax_on': 0, 'klax_t': 0.0, 'arrows': set()} for n in ('server', 'client')}})
    h = getattr(sys, '_f3_handle', None)
    if h is not None:
        try:
            unreal.unregister_slate_post_tick_callback(h)
        except Exception:
            pass
    sys._f3_handle = unreal.register_slate_post_tick_callback(_tick)
    log('watch %s for %.0f s' % (tag, seconds))


def _isms(ctx):
    a = unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.AsteroidFieldActor)
    if not a:
        return None, []
    act = a[0]
    out = []
    for c in act.get_components_by_class(unreal.InstancedStaticMeshComponent):
        sm = c.static_mesh
        n = c.get_instance_count()
        insts = []
        for i in range(n):
            t = c.get_instance_transform(i, True)
            insts.append(t)
        out.append((c.get_name(), sm.get_name() if sm else None, insts, c.is_visible()))
    return act, out


def rocks(tag=''):
    sa, s = _isms(d.pc('server'))
    ca, c = _isms(d.pc('client'))
    if not sa or not ca:
        log('ROCKS %s: field actor server %s client %s' % (tag, bool(sa), bool(ca)))
        return
    sm = {x[0]: x for x in s}
    cm = {x[0]: x for x in c}
    tot = 0; vis_s = 0; vis_c = 0; gaps = []; sgaps = []; mism = []
    for k in sorted(set(sm) | set(cm)):
        if k not in sm or k not in cm:
            mism.append(k); continue
        a, b = sm[k][2], cm[k][2]
        if len(a) != len(b) or sm[k][1] != cm[k][1]:
            mism.append('%s n%d/%d %s/%s' % (k, len(a), len(b), sm[k][1], cm[k][1]))
        for ta, tb in zip(a, b):
            tot += 1
            sa_ = ta.scale3d.x; sb_ = tb.scale3d.x
            if sa_ > 1e-3: vis_s += 1
            if sb_ > 1e-3: vis_c += 1
            if sa_ > 1e-3 and sb_ > 1e-3:
                # compare in each field actor's own frame (the exterior root moves the actor with the ship)
                la = sa.get_actor_transform().inverse_transform_location(ta.translation)
                lb = ca.get_actor_transform().inverse_transform_location(tb.translation)
                gaps.append((la - lb).length())
                sgaps.append(abs(sa_ - sb_) / max(sa_, 1e-3))
    gaps.sort()
    log('ROCKS %s: instances %d, drawn server %d client %d, comps server %d client %d, mismatched %s; gap (actor frame, cm) '
        'mean %.0f p95 %.0f max %.0f; scale diff max %.3f' % (
            tag, tot, vis_s, vis_c, len(s), len(c), mism[:6], sum(gaps) / max(len(gaps), 1),
            gaps[int(len(gaps) * 0.95)] if gaps else 0, gaps[-1] if gaps else 0, max(sgaps) if sgaps else 0))
    for k in sorted(sm):
        log('  ISM %s mesh %s n %d (drawn %d) vis %s' % (k, sm[k][1], len(sm[k][2]), sum(1 for t in sm[k][2] if t.scale3d.x > 1e-3), sm[k][3]))


def pilot_view(name, pitch=0.0):
    pc = d.pc(name)
    r = pc.get_control_rotation()
    pc.set_control_rotation(unreal.Rotator(roll=0.0, pitch=pitch, yaw=r.yaw))


def lens_px(name, tag=''):
    """Screen pixels (viewport space) of the scope centre, the threat bar lenses and the klaxon for player name."""
    pc = d.pc(name)
    c = _console(pc)
    vs = pc.get_viewport_size()
    res = []
    for comp in ('RockLamp', 'CollisionLamp', 'ArrowLeft', 'ArrowRight', 'ArrowHigh', 'ArrowLow', 'RadarSlotPlate'):
        for cc in c.get_components_by_class(unreal.StaticMeshComponent):
            if cc.get_name() == comp:
                o = cc.get_world_location()
                r_ = unreal.GameplayStatics.project_world_to_screen(pc, o, False)
                ok, sp = (r_ if isinstance(r_, tuple) else (True, r_))
                res.append('%s=(%.0f,%.0f)%s' % (comp, sp.x, sp.y, '' if ok else '!'))
    log('LENSPX %s %s viewport %s %s' % (tag, name, vs, ' '.join(res)))


_FX = {}


def _fx_tick(dt):
    try:
        now = time.time()
        if now > _FX.get('end', 0):
            fx_off()
            return
        for nc in unreal.ObjectIterator(unreal.NiagaraComponent):
            p = nc.get_path_name()
            if 'UEDPIE_' not in p:
                continue
            a = nc.get_asset()
            if not a or a.get_name() != _FX.get('name'):
                continue
            k = p.split('UEDPIE_')[1].split('_')[0]
            st = (nc.is_active(), nc.is_visible())
            key = (p, st)
            if key in _FX['seen']:
                continue
            _FX['seen'].add(key)
            loc = nc.get_world_location()
            log('FX %s world %s %s active %s visible %s at (%.0f,%.0f,%.0f) scale %s t %.2f' % (
                _FX['name'], k, nc.get_name(), st[0], st[1], loc.x, loc.y, loc.z, nc.get_world_scale(), now - _FX['t0']))
    except Exception as e:
        log('fx tick error %s' % e)


def fx_on(name='NS_RockShatter', seconds=20):
    fx_off()
    _FX.update({'name': name, 'end': time.time() + seconds, 't0': time.time(), 'seen': set()})
    sys._f4fx = unreal.register_slate_post_tick_callback(_fx_tick)
    log('fx watch on %s' % name)


def fx_off():
    h = getattr(sys, '_f4fx', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        sys._f4fx = None
