"""Earth launch final pass (b276cc9), 2P PIE: the client in the pilot seat, real seat keys, timed off the server's field
pose (e1t.pose). Logs [E1F] lines:
  wait   AUTO taxis to PUSH_AT m along taxiway A
  push   D held (full yoke, past 0.5) for 1.2 s: PUSH rows of the heading every frame for 1.2 s (it should turn at once,
         no takeover hold); then AUTO_NOW1 (the caller sends client|NavAuto on)
  auto1  AUTO to SWING_AT m along (on the runway, near the end)
  swing  A held until the heading is 90 deg off the line's, LeftControl 2 s; then AUTO_NOW2 (client|NavAuto on)
  auto2  rows with the speed; END when lined up at the end (or timeout)."""
import unreal, math, time, builtins
import cargo_driver as d
import e1t

def log(s):
    unreal.log('[E1F] ' + s)

PUSH_AT, SWING_AT = 110.0, 385.0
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
        _S['hist'] = [h for h in _S['hist'] if ws - h[0] <= 0.5]
        h0 = _S['hist'][0]
        sp = math.hypot(mx - h0[1], my - h0[2]) / (ws - h0[0]) if ws - h0[0] > 0.2 else _S.get('sp', 0.0)
        _S['sp'] = sp
        now = time.time()
        st = _S['state']
        if now >= _S['next_row'] and st not in ('push',):
            _S['next_row'] = now + 1.0
            log('ROW %s %.1f s | along %.1f cross %+.2f | speed %.2f m/s | hd %.1f' % (st, now - _S['t0'], along, cross, sp, hd))
        if st == 'wait':
            if along >= PUSH_AT:
                _kd('D', True); _S.update(state='push', p0=ws, hd0=hd)
                log('PUSH DOWN (D, full yoke) at %.1f m along, %.2f m/s, hd %.2f' % (along, sp, hd))
        elif st == 'push':
            t = ws - _S['p0']
            log('PUSH %.3f s hd %.2f (%+.2f)' % (t, hd, hd - _S['hd0']))
            if t >= 1.2:
                _kd('D', False); _S['state'] = 'auto1'
                log('AUTO_NOW1: D up after 1.2 s, hd %+.2f from the press, cross %+.2f' % (hd - _S['hd0'], cross))
        elif st == 'auto1':
            if along >= SWING_AT:
                _S.update(state='swing', hdl=hd); _kd('A', True)
                log('SWING: A held at %.1f m along, %.2f m/s, hd %.1f' % (along, sp, hd))
        elif st == 'swing':
            dh = (hd - _S['hdl'] + 180) % 360 - 180
            if _S['down'].get(('client', 'A')) and abs(dh) >= 90.0:
                _kd('A', False); _kd('LeftControl', True); _S['until'] = now + 2.0
                log('SWUNG: %+.1f deg off at %.1f m along, cross %+.2f, %.2f m/s' % (dh, along, cross, sp))
            if not _S['down'].get(('client', 'A')) and now >= _S.get('until', 1e18):
                _kd('LeftControl', False); _S.update(state='auto2', at=now, vmax=0.0)
                log('AUTO_NOW2: %+.1f deg off, along %.1f, cross %+.2f, %.2f m/s' % (dh, along, cross, sp))
        elif st == 'auto2':
            if now - _S['at'] > 2.0:
                _S['vmax'] = max(_S['vmax'], sp)
        if now - _S['t0'] > _S['secs']:
            log('END (timeout) state %s' % st); stop()
    except Exception as e:
        log('ERR %s' % e); stop()

def run(secs=260.0):
    stop()
    _S.clear()
    _S.update(t0=time.time(), secs=secs, state='wait', hist=[], down={}, next_row=0.0, done=False)
    builtins._e1f_h = unreal.register_slate_post_tick_callback(_tick)
    log('RUN start (PUSH %.0f m, SWING %.0f m)' % (PUSH_AT, SWING_AT))

def stop():
    h = getattr(builtins, '_e1f_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e1f_h = None
    for (w, k), on in list(_S.get('down', {}).items()):
        if on:
            _kd(k, False)
    if 'vmax' in _S:
        log('STOP: rejoin top speed %.2f m/s' % _S['vmax'])
    _S['done'] = True


def auto_button_point(who='client'):
    """World point of the flight deck console's AUTO button (socket 'Auto') in who's world."""
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.FlightDeckConsole):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.does_socket_exist('Auto'):
                return c.get_socket_location('Auto')
    return None


def aim_auto(who='client'):
    pt = auto_button_point(who)
    log('AUTO button at %s' % pt)
    if pt is not None:
        d.look_at(who, (pt.x, pt.y, pt.z))
