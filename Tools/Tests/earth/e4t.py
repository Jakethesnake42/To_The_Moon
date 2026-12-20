"""Earth launch E4 checks (2P PIE, listen server + 1 client): a per-frame watcher on a slate tick (deduped on the server's
real time, as e3t), plus optional pilot programs for the client (real seat keys: D/A yoke roll, S pull back / W push,
LeftShift/LeftControl throttle; AUTO through the bridge runner). Logs [E4T] lines:
  ROW    every second: state, nose along / cross, speed (server pose), altitude S/C (the mains over the field, from
         E2_GateDeck), field pitch S/C, gear fold S/C (deg), cargo slid aft (max, cm), hold player y, camera rattle peak
         S/C (deg), frame dt avg/max (ms)
  GEAR   the gear legs' fold passed 0/45/89 deg on S or C (with the altitude)
  STATE  program steps; SUM at the end: the client's altitude smoothness in the air (held frames, steps), max |C-S|
Programs ('prog'):
  None     watch only
  'walk'   at 40 m up the server walks forward (W) for 4 s: hold player y before / after
  'late'   the client takes the roll: at the line-up NavAuto off, full throttle, never pulls back (late rotate)
  'bar'    hand taxi to the bar: NavAuto off at TAKE_AT m along, hold about BAR_SPEED m/s on the line, full throttle
           from AUTO_AT+6 m before the bar, NavAuto on at AUTO_AT m before it (then 'stall' at the line-up if STALL)
  'grass'  (passenger level) NavAuto off at 60 m along, the right edge (cross +13) at 2.6-3.2 m/s to GRASS_END, back
           to the line, full brake once on the tarmac (hard stop), then 'bar' from there
  'stall'  at the line-up NavAuto off, full throttle, hold S from ROTATE_MS until the STALL, then let go
Use: import e4t; e4t.run(secs, prog, auto_at=10.0, then_stall=False); e4t.stop()."""
import unreal, math, time, builtins
import cargo_driver as d
import pf_driver as p
import e1t, e3t

def log(s):
    unreal.log('[E4T] ' + s)

REL_S = 0.4                 # keys up this long before NavAuto on (see _bar)
BAR_ALONG = 316.0           # the hold-short bar, nose wheel along the E2 line (m)
LINE_END = 413.0
_S = {}
GEAR = ('E2G_GearMain_Port', 'E2G_GearMain_Stbd', 'E2G_GearNose')
MAINS_W = unreal.Vector(0.0, -1300.0, -185.0)

def _kd(k, on):
    if bool(_S['down'].get(k)) == on:
        return
    pcw = d.pc('client')
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _S['down'][k] = on

def _send(who, cmd):
    import pie_console_bridge as pb
    pb._send(who, d.pc(who), cmd)
    log('SEND %s <- %s' % (who, cmd))

def _alt(who):
    dk = p.actor(d.pc(who), 'E2_GateDeck')
    t = dk.get_actor_transform()
    z = t.inverse_transform_location(MAINS_W).z
    return z, dk.get_actor_rotation().pitch

def _gear(who):
    out = []
    w = d.pc(who)
    for lab in GEAR:
        a = p.actor(w, lab)
        r = a.root_component.get_editor_property('relative_rotation')
        out.append(r)
    return out

def _fold(rots, rots0):
    return max(abs(((a.roll - b.roll) + 180) % 360 - 180) + abs(((a.pitch - b.pitch) + 180) % 360 - 180) + abs(((a.yaw - b.yaw) + 180) % 360 - 180)
               for a, b in zip(rots, rots0))

def _cargo():
    out = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Actor):
        ci = a.get_component_by_class(unreal.CargoItemComponent)
        if ci:
            out[a.get_name()] = a.get_actor_location()
    return out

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
        if dtw > 0:
            _S['dts'].append(dtw)
        mx, my, hd, nx, ny = e1t.pose('server')
        along, cross, _ = e1t.xtrack(nx, ny)
        _S['hist'].append((ws, mx, my))
        _S['hist'] = [h for h in _S['hist'] if ws - h[0] <= 0.5]
        h0 = _S['hist'][0]
        sp = math.hypot(mx - h0[1], my - h0[2]) / (ws - h0[0]) if ws - h0[0] > 0.2 else _S['sp']
        _S['sp'] = sp
        zs, ps = _alt('server'); zc, pc_ = _alt('client')
        a_s = (zs - _S['z0s']) / 100.0; a_c = (zc - _S['z0c']) / 100.0
        _S['alt'] = a_s
        # the client's field in the air: per-frame change, held frames, steps
        if a_s >= 1499.0 and not _S.get('swapped'):
            _S['swapped'] = True; log('MARK the top (%.0f m up): client field tracking stops' % a_s)
        if a_s > 1.0 and not _S.get('swapped'):
            prev = _S.get('prev_c')
            if prev is not None:
                dc = a_c - prev
                _S['dcs'].append(dc)
                if abs(dc) < 1e-4 and _S.get('prev_ds', 0) > 0.05:
                    _S['held'] += 1
                rec = _S['dcs'][-12:-1]
                if len(rec) >= 8:
                    med = sorted(abs(x) for x in rec)[len(rec) // 2]
                    if abs(dc) > max(3.0 * med, 0.4):
                        _S['steps'] += 1
                        if _S['steps'] <= 12:
                            log('STEP client field jumped %.2f m in a frame (median %.2f) at %.0f m up' % (dc, med, a_s))
            _S['prev_ds'] = a_s - _S.get('prev_s', a_s)
            _S['maxdiff'] = max(_S['maxdiff'], abs(a_c - a_s))
            # a big field move right at the swap is a snap
        _S['prev_c'] = a_c; _S['prev_s'] = a_s
        # gear
        for who in ('server', 'client'):
            f = _fold(_gear(who), _S['g0'][who])
            _S['fold'][who] = f
            mk = _S['gmark'][who]
            for th in (1.0, 45.0, 89.0):
                if f >= th and th not in mk:
                    mk.add(th); log('GEAR %s fold passed %.0f deg at %.1f m up (%.1f s)' % (who, th, a_s, now - _S['t0']))
        # camera rattle
        for who in ('server', 'client'):
            c = e3t._cam(who)
            _S['campk'][who] = max(_S['campk'][who], c)
        # program
        prog = _S['prog']
        if prog:
            _program(now, along, cross, sp, a_s)
        if now >= _S['next_row']:
            _S['next_row'] = now + 1.0
            cg = _cargo()
            aft = [cg[k].y - v.y for k, v in _S['c0'].items() if k in cg]
            sy = d.pawn('server').get_actor_location().y
            dts = _S['dts'] or [0.0]
            log('ROW %s %.1f s | along %.1f cross %+.2f | %.1f m/s | alt S %.1f C %.1f | pitch S %+.1f C %+.1f | gear S %.0f C %.0f | cargo aft max %+.0f cm (%d) | holdY %.0f | rattle S %.3f C %.3f | dt %.1f/%.1f ms' % (
                _S['state'], now - _S['t0'], along, cross, sp, a_s, a_c, ps, pc_, _S['fold']['server'], _S['fold']['client'],
                max(aft) if aft else 0.0, len(aft), sy, _S['campk']['server'], _S['campk']['client'],
                1000 * sum(dts) / len(dts), 1000 * max(dts)))
            _S['campk'] = {'server': 0.0, 'client': 0.0}
            _S['dts'] = []
        if now - _S['t0'] > _S['secs']:
            log('END (timeout) state %s' % _S['state']); stop()
    except Exception as e:
        log('ERR %s' % e); stop()

def _set(st, msg=''):
    _S['state'] = st
    log('STATE %s %s' % (st, msg))

def _steer(target, cross, xr, gain=0.35, vmax=1.5):
    want = max(-vmax, min(vmax, gain * (target - cross)))
    _kd('D', xr < want - 0.25); _kd('A', xr > want + 0.25)

def _speed(sp, lo, hi):
    _kd('LeftShift', sp < lo); _kd('LeftControl', sp > hi)

def _program(now, along, cross, sp, alt):
    st = _S['state']
    _S['xh'].append((now, cross))
    _S['xh'] = [h for h in _S['xh'] if now - h[0] <= 0.3]
    xr = (cross - _S['xh'][0][1]) / (now - _S['xh'][0][0]) if now - _S['xh'][0][0] > 0.15 else 0.0
    prog = _S['prog']
    lined = _S.get('lined')
    if prog == 'walk':
        if st == 'wait' and alt >= 40.0:
            _S['y0'] = d.pawn('server').get_actor_location().y
            unreal.SystemLibrary.execute_console_command(d.pc('server'), 'Input.+key W', d.pc('server'))
            _S['until'] = now + 4.0; _set('walk', 'W down at %.0f m up, hold player y %.0f' % (alt, _S['y0']))
        elif st == 'walk' and now >= _S['until']:
            unreal.SystemLibrary.execute_console_command(d.pc('server'), 'Input.-key W', d.pc('server'))
            y1 = d.pawn('server').get_actor_location().y
            _set('walked', 'W up at %.0f m up: hold player y %.0f -> %.0f (%+.0f cm, - = forward)' % (alt, _S['y0'], y1, y1 - _S['y0']))
        return
    if prog == 'grass':
        if st == 'wait' and along >= 60.0:
            _send('client', 'NavAuto off'); _S['until'] = now + 1.2; _set('wantoff', 'at %.1f m along, %.2f m/s' % (along, sp))
        elif st == 'wantoff' and now >= _S['until']:
            _set('grass', 'cross %+.1f, %.2f m/s' % (cross, sp))
        elif st == 'grass':
            _steer(13.0, cross, xr)
            if abs(cross) > 8.0:
                _speed(sp, 2.6, 3.2)
                if 'grass_on' not in _S:
                    _S['grass_on'] = now; log('MARK on the grass at %.1f m along' % along)
            if along >= _S['grass_end']:
                _kd('LeftControl', False); _set('back', 'off the grass at %.1f m along after %.0f s on it' % (along, now - _S.get('grass_on', now)))
        elif st == 'back':
            _steer(0.0, cross, xr, 0.5, 2.5)
            _speed(sp, 4.5, 6.0)
            if abs(cross) < 1.0:
                _S.setdefault('tarmac_at', now)
            if _S.get('tarmac_at') and now - _S['tarmac_at'] > 2.0 and sp > 4.0:
                _kd('D', False); _kd('A', False); _kd('LeftShift', False); _kd('LeftControl', True); _kd('S', True)
                _S['brake_from'] = sp; _set('brake', 'full brake at %.1f m along, %.2f m/s, cross %+.2f' % (along, sp, cross))
        elif st == 'brake':
            if sp < 0.05:
                _S.setdefault('stopped_at', now)
                if now - _S['stopped_at'] > 1.5:
                    _kd('S', False); _kd('LeftControl', False)
                    _set('bar', 'stopped at %.1f m along from %.2f m/s' % (along, _S['brake_from']))
            else:
                _S.pop('stopped_at', None)
        elif st == 'bar':
            _bar(now, along, cross, sp, xr)
        elif st == 'barrel':
            _barrel(now, along, sp)
        elif st in ('barauto', 'roll', 'lined', 'stall', 'pull', 'flown'):
            _after(now, along, cross, sp, alt)
        return
    if prog == 'bar':
        if st == 'wait' and along >= _S['take_at']:
            _send('client', 'NavAuto off'); _S['until'] = now + 1.2; _set('wantoff', 'at %.1f m along, %.2f m/s' % (along, sp))
        elif st == 'wantoff' and now >= _S['until']:
            _set('bar', '%.1f m before the bar' % (BAR_ALONG - along))
        elif st == 'bar':
            _bar(now, along, cross, sp, xr)
        elif st == 'barrel':
            _barrel(now, along, sp)
        else:
            _after(now, along, cross, sp, alt)
        return
    if prog in ('late', 'stall'):
        if st == 'wait':
            _S['state'] = 'barauto'
        _after(now, along, cross, sp, alt)

def _bar(now, along, cross, sp, xr):
    to_bar = BAR_ALONG - along
    _steer(0.0, cross, xr, 0.5, 2.5)
    _speed(sp, _S['bar_speed'] - 0.4, _S['bar_speed'] + 0.4)
    # let go of every key REL_S before AUTO goes on (else the last lagged yoke input reaches the server after the AUTO on
    # and reads as the pilot taking the yoke: "takes the yoke: AUTO off"), so release that far earlier
    if to_bar <= _S['auto_at'] + sp * REL_S:
        for k in ('D', 'A', 'LeftShift', 'LeftControl', 'S'):
            _kd(k, False)
        _S['until'] = now + REL_S
        _set('barrel', 'keys released %.1f m before the bar at %.2f m/s' % (to_bar, sp))

def _barrel(now, along, sp):
    if now >= _S['until']:
        _send('client', 'NavAuto on')
        _set('barauto', 'AUTO on %.1f m before the bar at %.2f m/s' % (BAR_ALONG - along, sp))

def _after(now, along, cross, sp, alt):
    """At the line-up: 'late' (full throttle, never pull) or 'stall' (pull from 72 m/s, hold until the STALL)."""
    st = _S['state']
    mode = 'stall' if (_S['prog'] == 'stall' or _S['then_stall']) else ('late' if _S['prog'] == 'late' or _S['then_late'] else None)
    if mode is None:
        return
    if st == 'barauto' and along >= LINE_END - 2.0 and sp < 1.0:
        _S.setdefault('lu_at', now)
        if now - _S['lu_at'] > 0.3:
            _send('client', 'NavAuto off'); _kd('LeftShift', True); _S['until'] = now + 2.5
            _set('roll', '%s: AUTO off and full throttle at the line-up (%.1f m along)' % (mode, along))
    elif st == 'roll':
        if now >= _S['until']:
            _kd('LeftShift', False)
        if mode == 'stall' and sp >= 74.0:
            _kd('S', True); _set('pull', 'S held from %.1f m/s' % sp)
    elif st == 'pull':
        if _S.get('stalled'):
            _kd('S', False); _set('flown', 'S let go after the STALL at %.0f m up' % alt)
        elif now - _S.get('pull_t', now) > 0 and alt > 0:
            _S.setdefault('pull_t', now)
            if now - _S['pull_t'] > 25.0:
                _kd('S', False); _set('flown', 'no STALL after 25 s of S')

def stalled():
    _S['stalled'] = True

def run(secs=300.0, prog=None, auto_at=10.0, then_stall=False, then_late=False, take_at=250.0, bar_speed=6.5, grass_end=200.0):
    stop()
    _S.clear()
    z0s, _ = _alt('server'); z0c, _ = _alt('client')
    _S.update(t0=time.time(), secs=secs, prog=prog, state='wait' if prog else 'watch', down={}, next_row=0.0, done=False,
              last_ws=None, hist=[], sp=0.0, z0s=z0s, z0c=z0c, dcs=[], held=0, steps=0, maxdiff=0.0, fold={'server': 0.0, 'client': 0.0},
              g0={w: _gear(w) for w in ('server', 'client')}, gmark={'server': set(), 'client': set()},
              campk={'server': 0.0, 'client': 0.0}, dts=[], c0=_cargo(), xh=[], auto_at=auto_at, then_stall=then_stall,
              then_late=then_late, take_at=take_at, bar_speed=bar_speed, grass_end=grass_end, alt=0.0)
    builtins._e4t_h = unreal.register_slate_post_tick_callback(_tick)
    log('RUN start (%s), cargo %d, mains z S %.0f C %.0f' % (prog, len(_S['c0']), z0s, z0c))

def swapped():
    _S['swapped'] = True

def summary():
    if not _S:
        return
    dc = [abs(x) for x in _S['dcs'] if abs(x) > 1e-4]
    med = sorted(dc)[len(dc) // 2] if dc else 0.0
    log('SUM client field in the air: %d frames, median move %.2f m/frame, max %.2f m, held frames %d, steps %d, max |C-S| %.1f m' % (
        len(_S['dcs']), med, max(dc) if dc else 0.0, _S['held'], _S['steps'], _S['maxdiff']))

def stop():
    h = getattr(builtins, '_e4t_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e4t_h = None
    for k, on in list(_S.get('down', {}).items()):
        if on:
            _kd(k, False)
    if _S and not _S.get('done'):
        summary()
    if _S:
        _S['done'] = True
