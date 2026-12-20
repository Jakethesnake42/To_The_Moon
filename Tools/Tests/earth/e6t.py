"""Earth launch E6 N-player watcher (PIE, every PIE world, per game frame, deduped on the server's real time). Like e5t
but for any number of machines (server, client, client2, client3). Logs [E6T] lines:
ROW (every `every` s while anything moves, else every 2 s): per machine (S, C, C2, C3) the altitude (m, the ship's mains
in that world's E2_GateDeck frame), WhiteAlpha, gear shown (E2G_GearNose), field shown (E2_GateDeck).
EVENT on each change of gear / field / punch shell shown. POP when WhiteAlpha jumps more than POP_STEP in one frame.
BACK when a machine's altitude goes DOWN by more than BACK_M in one frame while the server climbs (rubber-banding).
HITCH when the server's world frame takes more than 50 ms.
SUM at stop(): per machine peak alpha, pops, swap->clear time, gear-hide altitude, back-steps.
sync(tag): one line per client: the largest crate and player position difference against the server (ship-local cm).
Use: e6t.run(secs); e6t.stop(); e6t.sync('tag')."""
import unreal, time, builtins
import cargo_driver as d
import pf_driver as p
import e4t

POP_STEP = 0.12
BACK_M = 0.5
_S = {}
SHORT = {'server': 'S', 'client': 'C', 'client2': 'C2', 'client3': 'C3'}


def log(s):
    unreal.log('[E6T] ' + s)


def machines():
    return sorted(d.pcs().keys(), key=lambda k: (k != 'server', k))


def _alpha(pcw):
    try:
        ppv = p.actor(pcw, 'E5_PPV_WhiteOut')
        arr = ppv.get_editor_property('settings').get_editor_property('weighted_blendables').get_editor_property('array')
        for wb in arr:
            o = wb.get_editor_property('object')
            if o is not None and hasattr(o, 'get_scalar_parameter_value'):
                return o.get_scalar_parameter_value('WhiteAlpha')
    except Exception:
        pass
    return -1.0


def _shown(pcw, label):
    try:
        return not p.actor(pcw, label).get_editor_property('hidden')
    except Exception:
        return None


def _alt(w):
    try:
        dk = p.actor(d.pc(w), 'E2_GateDeck')
        return dk.get_actor_transform().inverse_transform_location(e4t.MAINS_W).z / 100.0
    except Exception:
        return -999.0


def _read():
    r = {}
    for w in _S['ws']:
        pcw = d.pc(w)
        r[w] = dict(a=_alpha(pcw), gear=_shown(pcw, 'E2G_GearNose'), field=_shown(pcw, 'E2_GateDeck'),
                    shell=_shown(pcw, 'E5_PunchShell'), alt=_alt(w))
    return r


def _tick(dt_unused):
    if not _S or _S.get('done'):
        return
    try:
        ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
        if _S['last_ws'] is not None and abs(_S['last_ws'] - ws) < 1e-6:
            return
        _S['last_ws'] = ws
        now = time.time()
        wdt = unreal.GameplayStatics.get_world_delta_seconds(d.pc('server'))
        r = _read()
        if wdt > 0.05:
            _S['hitch'].append(wdt)
            if len(_S['hitch']) <= 10:
                log('HITCH server frame %.0f ms (alt %.0f m, WhiteAlpha %.2f)' % (wdt * 1000, r['server']['alt'], r['server']['a']))
        prev = _S.get('prev')
        moving = False
        for w in _S['ws']:
            a = r[w]['a']
            _S['peak'][w] = max(_S['peak'][w], a)
            if prev:
                da = a - prev[w]['a']
                if abs(da) > 0.002:
                    moving = True
                if abs(da) > POP_STEP:
                    _S['pops'][w] += 1
                    log('POP %s WhiteAlpha %.2f -> %.2f in one frame (alt %.0f m)' % (w, prev[w]['a'], a, r[w]['alt']))
                for k in ('gear', 'field', 'shell'):
                    if r[w][k] != prev[w][k]:
                        log('EVENT %s %s shown %s -> %s (alt %.1f m, WhiteAlpha %.2f)' % (w, k, prev[w][k], r[w][k], r[w]['alt'], a))
                        if k == 'field' and r[w][k] is False:
                            _S['swap'][w] = now
                        if k == 'gear' and r[w][k] is False:
                            _S['gear'][w] = r[w]['alt']
                dz = r[w]['alt'] - prev[w]['alt']
                if r[w]['field'] and prev[w]['field'] and 1.0 < r[w]['alt'] < 3000 and dz < -BACK_M:
                    _S['back'][w] += 1
                    if _S['back'][w] <= 5:
                        log('BACK %s altitude %.1f -> %.1f m in one frame' % (w, prev[w]['alt'], r[w]['alt']))
                if abs(dz) > 0.01:
                    moving = True
            if _S['swap'].get(w) and a <= 0.01 and w not in _S['clear']:
                _S['clear'][w] = now - _S['swap'][w]
                log('CLEAR %s WhiteAlpha 0 %.2f s after the field went' % (w, _S['clear'][w]))
        _S['prev'] = r
        step = _S['every'] if moving else 2.0
        if now >= _S['next_row']:
            _S['next_row'] = now + step
            log('ROW t %.2f | ' % (now - _S['t0']) + ' | '.join(
                '%s alt %.0f white %.2f gear %s field %s' % (SHORT.get(w, w), r[w]['alt'], r[w]['a'],
                                                             'Y' if r[w]['gear'] else 'n', 'Y' if r[w]['field'] else 'n')
                for w in _S['ws']))
        if now - _S['t0'] > _S['secs']:
            stop()
    except Exception as e:
        log('ERR %s' % e)
        _S['done'] = True


def run(secs=300.0, every=0.25):
    stop()
    _S.clear()
    ws = machines()
    _S.update(t0=time.time(), secs=secs, every=every, last_ws=None, next_row=0.0, done=False, prev=None, ws=ws,
              peak={w: 0.0 for w in ws}, pops={w: 0 for w in ws}, swap={}, clear={}, gear={}, back={w: 0 for w in ws}, hitch=[])
    builtins._e6t_h = unreal.register_slate_post_tick_callback(_tick)
    r = _read()
    log('RUN start on %s: ' % ws + ' | '.join('%s alt %.1f white %.2f gear %s field %s' % (
        SHORT.get(w, w), r[w]['alt'], r[w]['a'], r[w]['gear'], r[w]['field']) for w in ws))


def stop():
    h = getattr(builtins, '_e6t_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e6t_h = None
    if _S and not _S.get('summed'):
        _S['summed'] = True
        _S['done'] = True
        log('SUM hitches over 50 ms on the server: %d%s' % (len(_S['hitch']), (' (worst %.0f ms)' % (max(_S['hitch']) * 1000)) if _S['hitch'] else ''))
        log('SUM ' + ' | '.join('%s peak %.2f pops %d clear %s gear hid at %s back %d' % (
            SHORT.get(w, w), _S['peak'][w], _S['pops'][w],
            '%.2f s' % _S['clear'][w] if w in _S['clear'] else '-',
            '%.1f m' % _S['gear'][w] if w in _S['gear'] else '-', _S['back'][w]) for w in _S['ws']))


def _ship_frame(pcw):
    """The ship's frame in this world: the cargo hold's HoldVolume (moves with the ship in every world)."""
    for a in unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.HoldVolume):
        return a.get_actor_transform()
    return None


def _players(pcw):
    res = {}
    for ch in unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.Character):
        ps = ch.get_editor_property('player_state')
        if ps is not None:
            res[ps.get_player_name()] = ch.get_actor_location()
    return res


def sync(tag=''):
    """Largest crate / player position gap between the server and each client, in the ship's frame (cm)."""
    sw = d.pc('server')
    sf = _ship_frame(sw)
    sc = {k: sf.inverse_transform_location(a.get_actor_location()) for k, a in d.crates(sw).items()}
    sp = {k: sf.inverse_transform_location(v) for k, v in _players(sw).items()}
    for w in machines():
        if w == 'server':
            continue
        cw = d.pc(w)
        cf = _ship_frame(cw)
        cc = {k: cf.inverse_transform_location(a.get_actor_location()) for k, a in d.crates(cw).items()}
        cp = {k: cf.inverse_transform_location(v) for k, v in _players(cw).items()}
        dc = [((sc[k] - cc[k]).length(), k) for k in sc if k in cc]
        dp = [((sp[k] - cp[k]).length(), k) for k in sp if k in cp]
        mc = max(dc) if dc else (0.0, '-')
        mp = max(dp) if dp else (0.0, '-')
        log('SYNC %s %s: crates %d, worst %.1f cm (%s) | players %d, worst %.1f cm (%s)' % (
            tag, w, len(dc), mc[0], mc[1], len(dp), mp[0], mp[1]))


def _exposure(pcw):
    for a in unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.PostProcessVolume):
        if 'PPV_FieldExposure' in [str(t) for t in a.tags]:
            return a.get_editor_property('blend_weight')
    return -1.0


def state(tag=''):
    """One line per machine: white, field shown, Origin Earth shown, field exposure blend weight, gear legs shown."""
    for w in machines():
        pcw = d.pc(w)
        log('STATE %s %s: white %.2f | field shown %s | Origin shown %s | exposure weight %.2f | gear %s | alt %.1f m' % (
            tag, w, _alpha(pcw), _shown(pcw, 'E2_GateDeck'), _shown(pcw, 'E5_OriginEarth'), _exposure(pcw),
            [_shown(pcw, g) for g in e4t.GEAR], _alt(w)))
