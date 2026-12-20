"""Earth launch E5 2P watcher (PIE, both worlds, per game frame, deduped on the server's real time). Logs [E5T] lines:
ROW (every `every` s while anything moves, else every 2 s): server altitude (m, mains in the E2_GateDeck frame),
WhiteAlpha S/C (the white-out PPV's blendable), punch shell shown S/C, field (E2_GateDeck) shown S/C, field exposure PPV
blend weight S/C. EVENT on each change of shell / field shown. POP when WhiteAlpha jumps more than POP_STEP in one
frame on either machine (a smooth 1.25 s fade at 60 fps moves about 0.02 a frame). SUM at stop(): peak alpha, pops,
frames with alpha > 0.01 after the field went (stuck white), time from the swap to alpha 0.
Use: e5t.run(secs); e5t.stop()."""
import unreal, time, builtins
import cargo_driver as d
import pf_driver as p
import e4t

POP_STEP = 0.12
_S = {}

def log(s):
    unreal.log('[E5T] ' + s)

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

def _exposure(pcw):
    for a in unreal.GameplayStatics.get_all_actors_of_class(pcw, unreal.PostProcessVolume):
        if 'PPV_FieldExposure' in [str(t) for t in a.tags]:
            return a.get_editor_property('blend_weight')
    return -1.0

def _shown(pcw, label):
    try:
        return not p.actor(pcw, label).get_editor_property("hidden")
    except Exception:
        return None

def _read():
    r = {}
    for w in ('server', 'client'):
        pcw = d.pc(w)
        r[w] = dict(a=_alpha(pcw), shell=_shown(pcw, 'E5_PunchShell'), field=_shown(pcw, 'E2_GateDeck'), exp=_exposure(pcw))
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
        r = _read()
        try:
            alt = (e4t._alt('server')[0] - _S['z0']) / 100.0
        except Exception:
            alt = -1.0
        prev = _S.get('prev')
        moving = False
        for w in ('server', 'client'):
            a = r[w]['a']
            _S['peak'][w] = max(_S['peak'][w], a)
            if prev:
                da = a - prev[w]['a']
                if abs(da) > 0.002:
                    moving = True
                if abs(da) > POP_STEP:
                    _S['pops'] += 1
                    log('POP %s WhiteAlpha %.2f -> %.2f in one frame (alt %.0f m)' % (w, prev[w]['a'], a, alt))
                for k in ('shell', 'field'):
                    if r[w][k] != prev[w][k]:
                        log('EVENT %s %s shown %s -> %s (alt %.0f m, WhiteAlpha %.2f)' % (w, k, prev[w][k], r[w][k], alt, a))
                        if k == 'field' and r[w][k] is False:
                            _S['swap'][w] = now
                if abs(r[w]['exp'] - prev[w]['exp']) > 0.002:
                    moving = True
            if _S['swap'].get(w) and a <= 0.01 and w not in _S['clear']:
                _S['clear'][w] = now - _S['swap'][w]
                log('CLEAR %s WhiteAlpha 0 %.2f s after the field went' % (w, _S['clear'][w]))
            if _S['swap'].get(w) and now - _S['swap'][w] > 3.0 and a > 0.01:
                _S['stuck'][w] += 1
        _S['prev'] = r
        step = _S['every'] if moving else 2.0
        if now >= _S['next_row']:
            _S['next_row'] = now + step
            log('ROW t %.2f | alt %.0f | white S %.2f C %.2f | shell S %s C %s | field S %s C %s | exposure S %.2f C %.2f' % (
                now - _S['t0'], alt, r['server']['a'], r['client']['a'], r['server']['shell'], r['client']['shell'],
                r['server']['field'], r['client']['field'], r['server']['exp'], r['client']['exp']))
        if now - _S['t0'] > _S['secs']:
            stop()
    except Exception as e:
        log('ERR %s' % e)
        _S['done'] = True

def run(secs=300.0, every=0.25):
    stop()
    _S.clear()
    try:
        z0 = e4t._alt('server')[0]
    except Exception:
        z0 = 0.0
    _S.update(t0=time.time(), secs=secs, every=every, last_ws=None, next_row=0.0, done=False, z0=z0, prev=None,
              peak={'server': 0.0, 'client': 0.0}, pops=0, swap={}, clear={}, stuck={'server': 0, 'client': 0})
    builtins._e5t_h = unreal.register_slate_post_tick_callback(_tick)
    r = _read()
    log('RUN start: white S %.2f C %.2f, shell S %s C %s, field S %s C %s, exposure S %.2f C %.2f' % (
        r['server']['a'], r['client']['a'], r['server']['shell'], r['client']['shell'], r['server']['field'], r['client']['field'],
        r['server']['exp'], r['client']['exp']))

def stop():
    h = getattr(builtins, '_e5t_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e5t_h = None
    if _S and not _S.get('summed'):
        _S['summed'] = True
        _S['done'] = True
        log('SUM peak WhiteAlpha S %.2f C %.2f | pops %d | swap->clear S %s C %s | frames still white 3 s after the swap S %d C %d' % (
            _S['peak']['server'], _S['peak']['client'], _S['pops'],
            '%.2f s' % _S['clear']['server'] if 'server' in _S['clear'] else '-', '%.2f s' % _S['clear']['client'] if 'client' in _S['clear'] else '-',
            _S['stuck']['server'], _S['stuck']['client']))
