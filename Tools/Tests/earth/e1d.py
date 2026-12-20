"""Earth launch fix pass, taxi fixes (2c73ebc), 2P PIE: the client in the pilot seat, real seat keys, a self-timed state
machine on a slate tick timed off the server's field pose (e1t.pose). Logs [E1D] lines:
  wait   AUTO taxis to START m along taxiway A
  tap    D tapped 0.15 s (the takeover); TAP line: the heading 0.6 s before vs 2.5 s after (want within about 1 deg)
  steer  A held until the heading is 40 deg off the line's, then A up; LeftControl 3 s (the lever to idle)
  drift  yoke centred, lever idle: STRAY when she has stopped 30+ m off the line (or END after DRIFT_MAX s)
  auto   AUTO_NOW (the caller sends client|NavAuto on); rows; BACK if the progress along the line goes down 5+ m
         (toward the gate); RECOVER within 0.5 m; END at the line end."""
import unreal, math, time, builtins
import cargo_driver as d
import e1t

def log(s):
    unreal.log('[E1D] ' + s)

START, DRIFT_MAX = 110.0, 60.0
_S = {}

def _kd(k, on):
    key = ('client', k)
    if bool(_S['down'].get(key)) == on:
        return
    pcw = d.pc('client')
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _S['down'][key] = on

def _tick(dt_unused):
    if not _S or _S.get('done'):
        return
    try:
        ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
        if _S['hist'] and abs(_S['hist'][-1][0] - ws) < 1e-6:
            return
        mx, my, hd, nx, ny = e1t.pose('server')
        along, cross, _ = e1t.xtrack(nx, ny)
        _S['hist'].append((ws, mx, my, hd))
        _S['hist'] = [h for h in _S['hist'] if ws - h[0] <= 3.5]
        recent = [h for h in _S['hist'] if ws - h[0] <= 0.3]
        h0 = recent[0]
        sp = math.hypot(mx - h0[1], my - h0[2]) / (ws - h0[0]) if ws - h0[0] > 0.1 else _S.get('sp', 0.0)
        _S['sp'] = sp
        now = time.time()
        st = _S['state']
        if now >= _S['next_row']:
            _S['next_row'] = now + 1.0
            log('ROW %s %.1f s | along %.1f cross %+.2f | speed %.2f m/s | hd %.1f' % (st, now - _S['t0'], along, cross, sp, hd))
        if st == 'wait':
            if along >= START:
                old = [h for h in _S['hist'] if ws - h[0] >= 0.6]
                _S['hd0'] = old[-1][3] if old else hd
                _kd('D', True); _S.update(state='tap', until=now + 0.15, tap_t=now)
                log('TAP DOWN at %.1f m along, %.2f m/s, hd %.2f (0.6 s before %.2f)' % (along, sp, hd, _S['hd0']))
        elif st == 'tap':
            if _S['down'].get(('client', 'D')) and now >= _S['until']:
                _kd('D', False)
            if now - _S['tap_t'] >= 2.5:
                dh = (hd - _S['hd0'] + 180) % 360 - 180
                log('TAP: heading %.2f -> %.2f (%+.2f deg) 2.5 s after a 0.15 s D tap; cross %+.2f m, %.2f m/s' % (_S['hd0'], hd, dh, cross, sp))
                _S['hdl'] = hd
                _kd('A', True); _S['state'] = 'steer'
        elif st == 'steer':
            dh = (hd - _S['hdl'] + 180) % 360 - 180
            if abs(dh) >= 40.0:
                _kd('A', False); _kd('LeftControl', True); _S.update(state='drift', until=now + 3.0, d0=now)
                log('DRIFT: A up at %+.1f deg off the line heading, cross %+.2f, %.2f m/s' % (dh, cross, sp))
        elif st == 'drift':
            if _S['down'].get(('client', 'LeftControl')) and now >= _S['until']:
                _kd('LeftControl', False)
            if abs(cross) >= 30.0 and sp < 0.05:
                _S['stop_t'] = _S.get('stop_t') or now
                if now - _S['stop_t'] >= 3.0:
                    log('STRAY: stopped by herself at cross %+.2f m, along %.1f, hd %.1f (%.1f s after the yoke centred)' % (cross, along, hd, now - _S['d0']))
                    _S.update(state='auto', at=now, a0=along, amin=along, rec=False)
                    log('AUTO_NOW: cross %+.2f, along %.1f, hd %.1f' % (cross, along, hd))
            else:
                _S['stop_t'] = None
            if now - _S['d0'] > DRIFT_MAX:
                log('DRIFT TIMEOUT: cross %+.2f, along %.1f, %.2f m/s' % (cross, along, sp))
                _S.update(state='auto', at=now, a0=along, amin=along, rec=False)
                log('AUTO_NOW: cross %+.2f, along %.1f, hd %.1f' % (cross, along, hd))
        elif st == 'auto':
            if along < _S['amin']:
                _S['amin'] = along
                if _S['a0'] - along >= 5.0 and not _S.get('back'):
                    _S['back'] = True; log('BACK: progress went down to %.1f (from %.1f), toward the gate' % (along, _S['a0']))
            if not _S['rec'] and abs(cross) <= 0.5 and now - _S['at'] > 2.0:
                _S['rec'] = True
                log('RECOVER: within 0.5 m of the line %.1f s after AUTO at %.1f m along (started %.1f, lowest %.1f)' % (now - _S['at'], along, _S['a0'], _S['amin']))
            if along >= 412.5:
                log('END at the line end: along %.1f cross %+.2f hd %.1f, %.1f s after AUTO' % (along, cross, hd, now - _S['at'])); stop(); return
        if now - _S['t0'] > _S['secs']:
            log('END (timeout) state %s' % st); stop()
    except Exception as e:
        log('ERR %s' % e); stop()

def run(secs=230.0):
    stop()
    _S.clear()
    _S.update(t0=time.time(), secs=secs, state='wait', hist=[], down={}, next_row=0.0, done=False)
    builtins._e1d_h = unreal.register_slate_post_tick_callback(_tick)
    log('RUN start (START %.0f m)' % START)

def stop():
    h = getattr(builtins, '_e1d_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e1d_h = None
    for (w, k), on in list(_S.get('down', {}).items()):
        if on:
            _kd(k, False)
    _S['done'] = True
