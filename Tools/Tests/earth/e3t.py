"""Earth launch E3 checks (2P PIE, listen server + 1 client): a per-frame watcher on a slate tick (deduped on the server's
real time: the post-tick runs once per PIE window), plus an optional hand-flying program for the client pilot (real seat
keys: D/A yoke roll, S pull back, LeftShift/LeftControl throttle). Logs [E3T] lines:
  ROW    every second: nose along / cross (server pose), speed, odometer, stop bar state on S and C, crates moved
  BAR    a stop bar mesh's visibility changed on S or C (red / green / sign lamps) - blink toggles are counted, not logged
  POST   an edge post's mesh changed on S or C
  TICK   a camera kick began on S or C (camera rotation minus control rotation jumped): with the odometer
  STATE  the hand program's steps, SUM at the end.
Use: import e3t; e3t.run(secs, prog=None|'hand'); e3t.stop(). Hand program (passenger level, Mixed run):
  wait   AUTO to TAKE_AT m along; take: D 0.4 s (AUTO off), LeftShift 0.6 s
  grass  hold the nose GRASS_CROSS m right of the line (D/A bang-bang) until 4 posts are down or along >= GRASS_END
  back   steer back to the line; stop: full brake (LeftControl + S) once on the tarmac before HS_STOP_MAX m: a hard stop
  go     LeftShift 1.5 s, cross the bar uncleared (incursion), STRAY_AT m along: D held until 31 m off, then every key up
         and the lever to idle (LeftControl 2.5 s): idle -> stray hold; STRAY_DONE when stopped."""
import unreal, math, time, builtins
import cargo_driver as d
import pf_driver as p
import e1t

def log(s):
    unreal.log('[E3T] ' + s)

TAKE_AT, GRASS_CROSS, GRASS_END, HS_STOP_MAX, STRAY_AT = 80.0, 13.0, 250.0, 290.0, 328.0
BARS = ('E2_StopBar', 'E2_StopBar_Clear', 'E2_StopBar_SignLamps')
POSTS = ['E2_EdgePost_%02d' % i for i in range(1, 17)]
_S = {}

def _kd(k, on):
    key = ('client', k)
    if bool(_S['down'].get(key)) == on:
        return
    pcw = d.pc('client')
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _S['down'][key] = on

def _vis(w, lab):
    a = p.actor(w, lab)
    if a is None:
        return None
    c = a.get_component_by_class(unreal.StaticMeshComponent)
    return bool(c.is_visible()) and not a.get_editor_property('hidden')

def _mesh(w, lab):
    a = p.actor(w, lab)
    if a is None:
        return '?'
    m = a.get_component_by_class(unreal.StaticMeshComponent).static_mesh
    return m.get_name() if m else 'None'

def _cam(who):
    pcw = d.pc(who)
    cr = pcw.player_camera_manager.get_camera_rotation()
    kr = pcw.get_control_rotation()
    return sum(abs((a - b + 180) % 360 - 180) for a, b in ((cr.pitch, kr.pitch), (cr.yaw, kr.yaw), (cr.roll, kr.roll)))

def bars(who):
    w = d.pc(who)
    return tuple(_vis(w, b) for b in BARS)

def _tick(dt_unused):
    if not _S or _S.get('done'):
        return
    try:
        ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
        if _S['last_ws'] is not None and abs(_S['last_ws'] - ws) < 1e-6:
            return
        dtw = ws - _S['last_ws'] if _S['last_ws'] is not None else 0.0
        _S['last_ws'] = ws
        now = time.time()
        mx, my, hd, nx, ny = e1t.pose('server')
        along, cross, _ = e1t.xtrack(nx, ny)
        if _S['prev'] is not None:
            _S['odo'] += math.hypot(mx - _S['prev'][0], my - _S['prev'][1])
        _S['prev'] = (mx, my)
        _S['hist'].append((ws, mx, my))
        _S['hist'] = [h for h in _S['hist'] if ws - h[0] <= 0.5]
        h0 = _S['hist'][0]
        sp = math.hypot(mx - h0[1], my - h0[2]) / (ws - h0[0]) if ws - h0[0] > 0.2 else _S['sp']
        _S['sp'] = sp
        # stop bar and posts, both machines (every 4th frame)
        _S['n'] += 1
        if _S['n'] % 4 == 0:
            for who in ('server', 'client'):
                b = bars(who)
                old = _S['bars'].get(who)
                if old is not None and old != b:
                    if old[:2] != b[:2]:
                        log('BAR %s red %s green %s lamps %s at %.1f s, along %.1f' % (who, b[0], b[1], b[2], now - _S['t0'], along))
                    if old[2] != b[2]:
                        _S['blinks'][who] = _S['blinks'].get(who, 0) + 1
                        _S['last_blink'][who] = now - _S['t0']
                _S['bars'][who] = b
                w = d.pc(who)
                for lab in POSTS:
                    m = _mesh(w, lab)
                    o = _S['posts'].get((who, lab))
                    if o is not None and o != m:
                        log('POST %s %s %s -> %s at %.1f s, along %.1f cross %+.1f' % (who, lab, o, m, now - _S['t0'], along, cross))
                    _S['posts'][(who, lab)] = m
        # camera kicks
        for who in ('server', 'client'):
            c = _cam(who)
            k = _S['cam'].setdefault(who, {'on': False, 'n': 0, 'odo': [], 'quiet': 0.0, 'peak': 0.0})
            if not k['on'] and c > 0.002:
                k['on'] = True; k['n'] += 1; k['odo'].append(_S['odo']); k['peak'] = c; k['t_on'] = now
                if who == 'client' or _S['log_srv_ticks']:
                    log('TICK %s #%d at odo %.1f m, along %.1f, %.1f m/s' % (who, k['n'], _S['odo'], along, sp))
            elif k['on']:
                k['peak'] = max(k['peak'], c)
                k['quiet'] = k['quiet'] + dtw if c < 0.0005 else 0.0
                if k['quiet'] > 0.15:
                    k['on'] = False; k['quiet'] = 0.0
                    if who == 'client' or _S['log_srv_ticks']:
                        log('TICKEND %s #%d peak %.3f deg, %.2f s' % (who, k['n'], k['peak'], now - k['t_on']))
        if now >= _S['next_row']:
            _S['next_row'] = now + 1.0
            moved = _crates_moved()
            log('ROW %s %.1f s | along %.1f cross %+.2f | %.2f m/s | odo %.1f | bars S %s C %s | crates max %.0f cm' % (
                _S['state'], now - _S['t0'], along, cross, sp, _S['odo'], _fmt(_S['bars'].get('server')), _fmt(_S['bars'].get('client')), moved))
        _S['xh'].append((ws, cross))
        _S['xh'] = [h for h in _S['xh'] if ws - h[0] <= 0.3]
        xr = (cross - _S['xh'][0][1]) / (ws - _S['xh'][0][0]) if ws - _S['xh'][0][0] > 0.15 else 0.0
        if _S['prog'] == 'hand':
            _hand(now, along, cross, sp, hd)
        elif _S['prog'] == 'posts':
            _posts(now, along, cross, sp, xr)
        if now - _S['t0'] > _S['secs']:
            log('END (timeout) state %s' % _S['state']); stop()
    except Exception as e:
        log('ERR %s' % e); stop()

def _fmt(b):
    if not b:
        return '-'
    return ('R' if b[0] else '-') + ('G' if b[1] else '-') + ('L' if b[2] else '-')

def _crates_moved():
    c1 = e1t.crates()
    return max([math.hypot(c1[k][0] - v[0], c1[k][1] - v[1]) for k, v in _S['c0'].items() if k in c1] or [0.0])

def _set(st, msg=''):
    _S['state'] = st
    log('STATE %s %s' % (st, msg))

def _hand(now, along, cross, sp, hd):
    st = _S['state']
    if st == 'wait' and along >= TAKE_AT:
        _kd('D', True); _S['until'] = now + 0.4; _set('take', 'D down at %.1f m along, %.2f m/s' % (along, sp))
    elif st == 'take' and now >= _S['until']:
        _kd('D', False); _kd('LeftShift', True); _S['until'] = now + 0.6; _set('take2')
    elif st == 'take2' and now >= _S['until']:
        _kd('LeftShift', False); _set('grass', 'track cross %+.0f' % GRASS_CROSS)
    elif st == 'grass':
        err = GRASS_CROSS - cross
        _kd('D', err > 0.8); _kd('A', err < -0.8)
        down = len([1 for (w, l), m in _S['posts'].items() if w == 'server' and m.endswith('_Down')])
        if down >= 4 or along >= GRASS_END:
            _set('back', '%d posts down at %.1f m along, cross %+.2f' % (down, along, cross))
    elif st == 'back':
        err = 0.0 - cross
        _kd('D', err > 0.6); _kd('A', err < -0.6)
        if abs(cross) < 2.0 and _S.get('on_tarmac_at') is None:
            _S['on_tarmac_at'] = now
        if _S.get('on_tarmac_at') and now - _S['on_tarmac_at'] > 1.5 and along < HS_STOP_MAX:
            _kd('D', False); _kd('A', False); _kd('LeftControl', True); _kd('S', True)
            _S['brake_from'] = sp; _set('stop', 'full brake at %.1f m along, %.2f m/s, cross %+.2f' % (along, sp, cross))
        elif along >= HS_STOP_MAX:
            _kd('D', False); _kd('A', False); _set('go', 'no room to brake (%.1f m along)' % along)
    elif st == 'stop':
        if sp < 0.05:
            _S.setdefault('stopped_at', now)
            if now - _S['stopped_at'] > 1.0:
                _kd('S', False); _kd('LeftControl', False); _kd('LeftShift', True); _S['until'] = now + 1.5
                _set('go', 'stopped at %.1f m along (from %.2f m/s), crates max %.0f cm' % (along, _S['brake_from'], _crates_moved()))
        else:
            _S.pop('stopped_at', None)
    elif st == 'go':
        if now >= _S.get('until', 0):
            _kd('LeftShift', False)
        err = 0.0 - cross
        _kd('D', err > 0.6 and along < STRAY_AT); _kd('A', err < -0.6 and along < STRAY_AT)
        if along >= STRAY_AT:
            _kd('A', False); _kd('LeftShift', False); _kd('D', True); _set('swing', 'D held at %.1f m along, %.2f m/s' % (along, sp))
    elif st == 'swing':
        if abs(cross) >= 31.0:
            _kd('D', False); _kd('LeftControl', True); _S['until'] = now + 2.5
            _set('idle', 'keys up at %.1f m off, %.2f m/s, along %.1f' % (cross, sp, along))
    elif st == 'idle':
        if now >= _S['until']:
            _kd('LeftControl', False)
        if sp < 0.05 and now >= _S['until']:
            _S.setdefault('idle_stop', now)
            if now - _S['idle_stop'] > 1.0:
                _set('done', 'STRAY_DONE stopped %.1f m off, along %.1f' % (cross, along))
        else:
            _S.pop('idle_stop', None)

POSTS_AT, POSTS_END = 95.0, 292.0

def _steer(target, cross, xr, gain=0.35, vmax=1.5):
    want = max(-vmax, min(vmax, gain * (target - cross)))
    _kd('D', xr < want - 0.25); _kd('A', xr > want + 0.25)

def _posts(now, along, cross, sp, xr):
    """Gentle: the caller turns AUTO off (client|NavAuto on the STATE wantoff line); PD steering on the cross rate to
    GRASS_CROSS m right of the line over every post to POSTS_END m along, back to the line
    then STATE wanton (the caller turns AUTO on: it holds short at the bar)."""
    st = _S['state']
    if st == 'wait' and along >= POSTS_AT:
        _S['until'] = now + 1.5; _set('wantoff', 'at %.1f m along, %.2f m/s' % (along, sp))
    elif st == 'wantoff' and now >= _S['until']:
        _set('track', 'cross %+.1f, %.2f m/s' % (cross, sp))
    elif st == 'track':
        _steer(GRASS_CROSS, cross, xr)
        if along >= POSTS_END - 22.0:
            _set('back', '%d posts down at %.1f m along' % (len([1 for (w, l), m in _S['posts'].items() if w == 'server' and m.endswith('_Down')]), along))
    elif st == 'back':
        _steer(0.0, cross, xr, 0.5, 2.5)
        if along >= 280.0 and abs(cross) < 1.5:
            _kd('D', False); _kd('A', False); _set('wanton', 'back on the line at %.1f m along, cross %+.2f, %.2f m/s' % (along, cross, sp))
        elif along >= 300.0:
            _kd('D', False); _kd('A', False); _set('wanton', 'NOT back on the line at %.1f m along, cross %+.2f' % (along, cross))

def run(secs=300.0, prog=None, log_srv_ticks=True):
    stop()
    _S.clear()
    _S.update(t0=time.time(), secs=secs, prog=prog, state='wait' if prog else 'watch', down={}, next_row=0.0, done=False,
              last_ws=None, prev=None, odo=0.0, hist=[], sp=0.0, n=0, bars={}, posts={}, blinks={}, last_blink={}, cam={},
              c0=e1t.crates(), log_srv_ticks=log_srv_ticks, xh=[])
    builtins._e3t_h = unreal.register_slate_post_tick_callback(_tick)
    log('RUN start (%s), crates %d, bars S %s C %s' % (prog, len(_S['c0']), _fmt(bars('server')), _fmt(bars('client'))))

def summary():
    if not _S:
        return
    cam = {w: (k['n'], ['%.0f' % o for o in k['odo']]) for w, k in _S['cam'].items()}
    gaps = {}
    for w, k in _S['cam'].items():
        o = k['odo']
        gaps[w] = ['%.1f' % (o[i + 1] - o[i]) for i in range(len(o) - 1)]
    down = {w: sorted(l[-2:] for (ww, l), m in _S['posts'].items() if ww == w and m.endswith('_Down')) for w in ('server', 'client')}
    log('SUM odo %.1f m | blinks S %s C %s (last at %s) | posts down S %s C %s | crates max %.0f cm' % (
        _S['odo'], _S['blinks'].get('server', 0), _S['blinks'].get('client', 0), _S['last_blink'], down['server'], down['client'], _crates_moved()))
    for w, (n, o) in cam.items():
        log('SUM ticks %s %d, gaps (m) %s' % (w, n, ' '.join(gaps[w][:60])))

def stop():
    h = getattr(builtins, '_e3t_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e3t_h = None
    for (w, k), on in list(_S.get('down', {}).items()):
        if on:
            _kd(k, False)
    if _S and not _S.get('done'):
        summary()
    if _S:
        _S['done'] = True

def posts(who):
    w = d.pc(who)
    down = [l[-2:] for l in POSTS if _mesh(w, l).endswith('_Down')]
    log('POSTS %s down %s | bars %s' % (who, down, _fmt(bars(who))))
