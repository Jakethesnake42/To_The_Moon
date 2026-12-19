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


STOW_PICK = ['newest']


def ids(m):
    """px.pax ids plus S-01 for the stowaway (debug label 'Mr. Nobody'). With several stowaways, S-01 is the newest
    spawned one (highest name suffix) unless STOW_PICK[0] is an actor-name substring."""
    r = dict(px.pax(d.pc(m)))
    st = [a for a in _all(m, unreal.PassengerCharacter) if 'Nobody' in px.label(a) and a not in r.values()]
    if st:
        if STOW_PICK[0] != 'newest' and m == 'server':
            st2 = [a for a in st if STOW_PICK[0] in a.get_name()]
            st = st2 or st
        import re
        def key(a):
            sn = re.findall(r'S-(\d+)', a.get_name())
            if sn:
                return int(sn[0])
            n = re.findall(r'(\d+)', a.get_name())
            return int(n[-1]) if n else 0
        r['S-01'] = max(st, key=key)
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


_pt = {}
_ph = [None]


def pant(secs=9.0, tag='PANT'):
    """Every frame for secs, per machine: the stowaway mesh's relative pitch and roll range, its relative Z range, and
    the fraction of frames with an audio component playing (the pant loop). Logs one PANT line per machine at the end,
    plus a sample every 1 s."""
    _pt.clear()
    _pt.update(dict(until=time.time() + secs, t0=time.time(), tag=tag, nxt=0.0,
                    m={k: dict(p=[], r=[], z=[], snd=0, n=0, names=set()) for k in ('server', 'client')}))
    if _ph[0] is None:
        _ph[0] = unreal.register_slate_post_tick_callback(_pant_tick)
    log('%s start' % tag)


def _pant_tick(dt):
    if not _pt:
        return
    now = time.time()
    sample = now >= _pt['nxt']
    if sample:
        _pt['nxt'] = now + 1.0
    for m in ('server', 'client'):
        try:
            a = _stow(m)
            if a is None:
                continue
            mesh = a.get_component_by_class(unreal.SkeletalMeshComponent)
            rr = mesh.relative_rotation
            rl = mesh.relative_location
            st = _pt['m'][m]
            st['p'].append(rr.pitch); st['r'].append(rr.roll); st['z'].append(rl.z); st['n'] += 1
            playing = [c for c in a.get_components_by_class(unreal.AudioComponent) if c.is_playing()]
            if playing:
                st['snd'] += 1
                for c in playing:
                    st['names'].add(c.sound.get_name() if c.sound else c.get_name())
            if sample:
                log('%s %s %.1f s: pitch %.1f roll %.1f z %.1f yaw %.0f sound %s' % (_pt['tag'], m, now - _pt['t0'], rr.pitch, rr.roll, rl.z, rr.yaw, [c.sound.get_name() if c.sound else c.get_name() for c in playing]))
        except Exception as e:
            pass
    if now > _pt['until']:
        for m, st in _pt['m'].items():
            if st['n']:
                log('%s %s END %d frames: pitch %.1f..%.1f roll %.1f..%.1f z %.1f..%.1f, sound playing %d%% %s' % (
                    _pt['tag'], m, st['n'], min(st['p']), max(st['p']), min(st['r']), max(st['r']), min(st['z']), max(st['z']),
                    100 * st['snd'] // st['n'], sorted(st['names'])))
        _pt.clear()


_pw = {}
_pwh = [None]


def pant_when_tired(timeout=40.0, secs=9.0, tag='PANT', shot_dist=0.0):
    """Waits (server label) until the newest stowaway goes from BOLTING to TIRED, then runs pant(secs)."""
    _pw.clear()
    _pw.update(dict(until=time.time() + timeout, secs=secs, tag=tag, bolt=False))
    if _pwh[0] is None:
        _pwh[0] = unreal.register_slate_post_tick_callback(_pw_tick)
    log('%s waiting for a fresh tire' % tag)


def _pw_tick(dt):
    if not _pw:
        return
    a = _stow('server')
    st = px.label(a).upper() if a else ''
    if 'BOLTING' in st:
        _pw['bolt'] = True
    if _pw['bolt'] and 'TIRED' in st:
        tag, secs = _pw['tag'], _pw['secs']
        _pw.clear()
        log('%s tired now at %s' % (tag, _f(a.get_actor_location())))
        pant(secs, tag)
        return
    if time.time() > _pw['until']:
        log('%s timed out (%s)' % (_pw['tag'], st))
        _pw.clear()


_pn = {}
_pnh = [None]


def pinch(start=900.0, step=60.0, per=0.5, ymin=-2385.0, ymax=-1645.0, timeout=25.0, tag='PINCH'):
    """Waits for BOLTING, then every `per` s puts the host at stowaway Y + D and the client at Y - D (same X lane,
    clamped to the cabin ymin..ymax) and shrinks D by `step`. Logs D, both real distances and the state each step,
    and the distances when the label turns TIRED."""
    _pn.clear()
    _pn.update(dict(D=start, step=step, per=per, ymin=ymin, ymax=ymax, nxt=0.0, until=time.time() + timeout,
                    tag=tag, bolt=False, t0=time.time()))
    if _pnh[0] is None:
        _pnh[0] = unreal.register_slate_post_tick_callback(_pn_tick)
    log('%s waiting for BOLTING' % tag)


def _pn_tick(dt):
    if not _pn:
        return
    a = _stow('server')
    if a is None:
        return
    st = px.label(a).upper()
    now = time.time()
    if not _pn['bolt']:
        if 'BOLTING' in st:
            _pn['bolt'] = True
            _pn['t0'] = now
            log('%s bolting at %s' % (_pn['tag'], _f(a.get_actor_location())))
        elif now > _pn['until']:
            log('%s timed out waiting (%s)' % (_pn['tag'], st)); _pn.clear()
        return
    l = a.get_actor_location()
    if 'TIRED' in st:
        hs = d.pawn('server').get_actor_location(); cl = d.pawn('client').get_actor_location()
        log('%s GAVE UP at D %.0f: stow %s host %.0f cm client %.0f cm (host dy %+.0f, client dy %+.0f) after %.1f s' % (
            _pn['tag'], _pn['D'] + _pn['step'], _f(l), (hs - l).length(), (cl - l).length(), hs.y - l.y, cl.y - l.y, now - _pn['t0']))
        _pn.clear()
        return
    if now < _pn['nxt']:
        return
    _pn['nxt'] = now + _pn['per']
    D = _pn['D']
    ymin, ymax = (_pn['ymin'], _pn['ymax']) if l.y < -1615 else (-1590.0, -430.0)
    hy = min(max(l.y + D, ymin), ymax)
    cy = min(max(l.y - D, ymin), ymax)
    d.teleport('server', l.x, hy, -90)
    d.teleport('client', l.x, cy, 90)
    log('%s D %.0f stow %s host dy %+.0f client dy %+.0f | %s' % (_pn['tag'], D, _f(l), hy - l.y, cy - l.y, st))
    _pn['D'] = max(D - _pn['step'], 60.0)
    if now > _pn['until']:
        log('%s timed out (%s)' % (_pn['tag'], st)); _pn.clear()


_fx = {}
_fxh = [None]


def fixed(hx, hy, cx, cy, secs=12.0, per=0.3, tag='FIX', wait=30.0):
    """Waits for BOLTING, puts host at (hx,hy) and client at (cx,cy) once (they then stand still), and logs the
    stowaway every `per` s for `secs`. Counts Y direction reversals of more than 40 cm and logs the distances to both
    crew when TIRED shows."""
    _fx.clear()
    _fx.update(dict(h=(hx, hy), c=(cx, cy), secs=secs, per=per, tag=tag, until=time.time() + wait, bolt=False,
                    nxt=0.0, ys=[], tired=False))
    if _fxh[0] is None:
        _fxh[0] = unreal.register_slate_post_tick_callback(_fx_tick)
    log('%s waiting for BOLTING' % tag)


def _fx_tick(dt):
    if not _fx:
        return
    a = _stow('server')
    if a is None:
        return
    st = px.label(a).upper()
    now = time.time()
    tag = _fx['tag']
    if not _fx['bolt']:
        if 'BOLTING' in st:
            _fx['bolt'] = True
            _fx['t0'] = now
            _fx['end'] = now + _fx['secs']
            d.teleport('server', _fx['h'][0], _fx['h'][1], -90)
            d.teleport('client', _fx['c'][0], _fx['c'][1], 90)
            log('%s bolting at %s, crew placed' % (tag, _f(a.get_actor_location())))
        elif now > _fx['until']:
            log('%s timed out waiting (%s)' % (tag, st)); _fx.clear()
        return
    l = a.get_actor_location()
    if 'TIRED' in st and not _fx['tired']:
        _fx['tired'] = True
        hs = d.pawn('server').get_actor_location(); cl = d.pawn('client').get_actor_location()
        log('%s TIRED after %.1f s at %s: host %.0f cm (dy %+.0f) client %.0f cm (dy %+.0f)' % (
            tag, now - _fx['t0'], _f(l), (hs - l).length(), hs.y - l.y, (cl - l).length(), cl.y - l.y))
    if now >= _fx['nxt']:
        _fx['nxt'] = now + _fx['per']
        _fx['ys'].append(l.y)
        log('%s %.1f stow %s %s' % (tag, now - _fx['t0'], _f(l), 'TIRED' if 'TIRED' in st else 'BOLT'))
    if now > _fx['end']:
        ys = _fx['ys']
        rev, last_dir, pivot = [], 0, ys[0] if ys else 0
        for y in ys[1:]:
            dy = y - pivot
            if abs(dy) < 40:
                continue
            dr = 1 if dy > 0 else -1
            if last_dir and dr != last_dir:
                rev.append(round(pivot))
            last_dir, pivot = dr, y
        log('%s END reversals %d at Y %s, Y range %.0f..%.0f' % (tag, len(rev), rev, min(ys), max(ys)))
        _fx.clear()


_lw = {}
_lwh = [None]


def leadwatch(secs=20.0, per=0.25, tag='LW', pax=None):
    """Logs every `per` s (server): the follower (the newest stowaway, or px id `pax`), its leader (the client pawn),
    their distance, the follower's AI move status and immediate move destination."""
    _lw.clear()
    _lw.update(dict(until=time.time() + secs, per=per, nxt=0.0, tag=tag, pax=pax, t0=time.time()))
    if _lwh[0] is None:
        _lwh[0] = unreal.register_slate_post_tick_callback(_lw_tick)
    log('%s start' % tag)


def _lw_tick(dt):
    if not _lw:
        return
    now = time.time()
    if now < _lw['nxt']:
        return
    _lw['nxt'] = now + _lw['per']
    try:
        a = ids('server').get(_lw['pax']) if _lw['pax'] else _stow('server')
        c = d.pawn('client')
        l = a.get_actor_location(); cl = c.get_actor_location()
        ai = a.get_controller()
        ms = ai.get_move_status() if ai else None
        dest = ai.get_immediate_move_destination() if ai else None
        log('%s %.2f f %s v%.0f | lead %s | dist %.0f | move %s dest %s' % (_lw['tag'], now - _lw['t0'], _f(l), a.get_velocity().length(), _f(cl), (cl - l).length(), str(ms).split('.')[-1] if ms is not None else '-', _f(dest) if dest else '-'))
    except Exception as e:
        log('%s err %s' % (_lw['tag'], e))
    if now > _lw['until']:
        log('%s end' % _lw['tag'])
        _lw.clear()


def blocker_info():
    w = d.pc('server').get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.EvaAirlock):
        for c in a.get_components_by_class(unreal.PrimitiveComponent):
            if 'Blocker' in c.get_name() or 'Room' in c.get_name():
                log('BLOCKER %s %s at %s coll %s' % (a.get_name(), c.get_name(), _f(c.get_world_location()), c.get_collision_enabled()))


def place_tired(x, y, tag='PLACE'):
    """If the newest stowaway shows TIRED, moves it (server) to (x, y) and logs OK; else logs NOT."""
    a = _stow('server')
    st = px.label(a).upper()
    if 'TIRED' in st:
        a.set_actor_location(unreal.Vector(x, y, 125), False, True)
        log('%s OK at %s' % (tag, _f(a.get_actor_location())))
    else:
        log('%s NOT (%s)' % (tag, st))
