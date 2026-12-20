"""Earth launch E1 check C (2P PIE): the client in the pilot seat drives the taxi with the real seat keys (D/A yoke roll,
S pull back, LeftShift/LeftControl throttle). A self-timed state machine on a slate tick, timed off the server's field
pose (e1t.pose), so the bridge's latency doesn't matter:
  wait    AUTO taxis until the nose wheel is START m along the line
  take    D tapped 0.4 s (the yoke past 0.35: AUTO off), then LeftShift held (throttle up)
  accel   until 14.5 m/s (or GUARD m along): LeftShift up, LeftControl + S held (throttle 0, pull back: BRAKE)
  brake   until stopped 0.4 s: BRAKE line (speed, distance from the key press and from the first slowing frame)
  steer   LeftShift 1.2 s, A held until 22 m off the line (or 25 s), then A up, LeftControl 3 s
  auto    NavAuto on (client), tracked to the end of the line; RECOVER line when back within 0.5 m
Shots are taken by the caller off the [E1C] lines. Also the E look shots: SHOT_HS / SHOT_LU log lines at the hold short
(nose 298 m along) and the line-up (404 m along)."""
import unreal, math, time, builtins
import cargo_driver as d
import e1t

def log(s):
    unreal.log('[E1C] ' + s)

START, GUARD = 110.0, 262.0
_S = {}

def _kd(k, on):
    key = ('client', k)
    if bool(_S['down'].get(key)) == on:
        return
    pcw = d.pc('client')
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _S['down'][key] = on

def _release_all():
    for (w, k), on in list(_S.get('down', {}).items()):
        if on:
            _kd(k, False)

def _cmd(who, c):
    pcw = d.pc(who)
    unreal.SystemLibrary.execute_console_command(pcw, c, pcw)

def _tick(dt_unused):
    if not _S or _S.get('done'):
        return
    try:
        ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
        if _S['hist'] and abs(_S['hist'][-1][0] - ws) < 1e-6:
            return
        mx, my, hd, nx, ny = e1t.pose('server')
        along, cross, _ = e1t.xtrack(nx, ny)
        _S['hist'].append((ws, mx, my))
        _S['hist'] = [h for h in _S['hist'] if ws - h[0] <= 0.3]
        h0 = _S['hist'][0]
        sp = math.hypot(mx - h0[1], my - h0[2]) / (ws - h0[0]) if ws - h0[0] > 0.1 else _S.get('sp', 0.0)
        _S['sp'] = sp
        if _S['last'] is not None:
            _S['path'] += math.hypot(mx - _S['last'][0], my - _S['last'][1])
        _S['last'] = (mx, my)
        now = time.time()
        st = _S['state']
        if now >= _S['next_row']:
            _S['next_row'] = now + 1.0
            log('ROW %s %.1f s | along %.1f cross %+.2f | speed %.2f m/s | hd %.1f' % (st, now - _S['t0'], along, cross, sp, hd))
        if not _S['hs'] and along >= 298.0:
            _S['hs'] = True; log('SHOT_HS along %.1f cross %+.2f speed %.1f' % (along, cross, sp))
        if not _S['lu'] and along >= 404.0:
            _S['lu'] = True; log('SHOT_LU along %.1f cross %+.2f speed %.1f' % (along, cross, sp))
        if st == 'wait':
            if along >= START:
                _kd('D', True); _S['until'] = now + 0.4; _S['state'] = 'take'
                log('TAKEOVER: D down at %.1f m along, %.2f m/s, cross %+.2f' % (along, sp, cross))
        elif st == 'take':
            if now >= _S['until']:
                _kd('D', False); _kd('LeftShift', True); _S['state'] = 'accel'; _S['vmax'] = 0.0
                log('ACCEL: LeftShift held from %.1f m along' % along)
        elif st == 'accel':
            _S['vmax'] = max(_S['vmax'], sp)
            if sp >= 14.5 or along >= GUARD:
                _kd('LeftShift', False); _kd('LeftControl', True); _kd('S', True)
                _S.update(state='brake', b0=_S['path'], v0=sp, bt=now, slow=None, stop_t=None)
                log('BRAKE KEYS: at %.1f m along, %.2f m/s (%s)' % (along, sp, 'reached 14.5' if sp >= 14.5 else 'guard'))
        elif st == 'brake':
            if _S['slow'] is None and sp < _S['v0'] - 0.3:
                _S['slow'] = _S['path']
            if sp < 0.05:
                _S['stop_t'] = _S['stop_t'] or now
                if now - _S['stop_t'] >= 0.4:
                    _kd('S', False); _kd('LeftControl', False)
                    log('BRAKE: from %.2f m/s stopped in %.1f m from the key press (%.1f m from the first slowing frame), %.1f s; at %.1f m along, cross %+.2f' % (
                        _S['v0'], _S['path'] - _S['b0'], _S['path'] - (_S['slow'] or _S['b0']), _S['stop_t'] - _S['bt'], along, cross))
                    _kd('LeftShift', True); _S.update(state='steer', until=now + 1.2, a_on=False, steer_t=now)
            else:
                _S['stop_t'] = None
        elif st == 'steer':
            if not _S['a_on'] and now >= _S['until']:
                _kd('LeftShift', False); _kd('A', True); _S['a_on'] = True
                log('STEER: A held at %.1f m along, %.2f m/s' % (along, sp))
            if _S['a_on'] and (abs(cross) >= 22.0 or now - _S['steer_t'] > 25.0):
                _kd('A', False); _kd('LeftControl', True); _S.update(state='off', until=now + 3.0)
                log('OFFLINE: A up at cross %+.2f m, along %.1f, hd %.1f, %.2f m/s' % (cross, along, hd, sp))
        elif st == 'off':
            if now >= _S['until']:
                _kd('LeftControl', False)
                # the caller sends "client|NavAuto on" through the bridge off this line (a console command run from here
                # on the client's PC never reaches the server: "NavAuto: not the server")
                _S.update(state='auto', at=now, maxx=abs(cross))
                log('AUTO_NOW: cross %+.2f m, along %.1f, hd %.1f, %.2f m/s' % (cross, along, hd, sp))
        elif st == 'auto':
            _S['maxx'] = max(_S['maxx'], abs(cross))
            if not _S.get('rec') and abs(cross) <= 0.5:
                _S['rec'] = True
                log('RECOVER: back within 0.5 m of the line %.1f s after AUTO, at %.1f m along (max %.1f m off)' % (now - _S['at'], along, _S['maxx']))
            if along >= 412.5:
                log('END at the line end: along %.1f cross %+.2f hd %.1f' % (along, cross, hd)); stop(); return
        if now - _S['t0'] > _S['secs']:
            log('END (timeout) state %s' % st); stop()
    except Exception as e:
        log('ERR %s' % e); stop()

def run(secs=200.0):
    stop()
    _S.update(t0=time.time(), secs=secs, state='wait', hist=[], last=None, path=0.0, down={}, next_row=0.0, hs=False, lu=False, done=False)
    builtins._e1c_h = unreal.register_slate_post_tick_callback(_tick)
    log('RUN start (START %.0f m, GUARD %.0f m)' % (START, GUARD))

def stop():
    h = getattr(builtins, '_e1c_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e1c_h = None
    if _S.get('down'):
        _release_all()
    _S['done'] = True
