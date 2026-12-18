"""F7a "damage changes flying" test helpers (Docs/ShipFlightDamage_Plan.md F7a.9 and the F7a playtest checklist).
Loaded by f7a_lib.sh (loadf7a) after each PIE start. Logs as "LogPython: [F7A] ...". editor-operator.

  fd(who, tag)                 one line: nav (speed, throttle, lever, yoke, attitude, yaw rate, lane, wall) and the
                               replicated fly-damage block on that machine (server / client)
  track(secs, every, whos, tag) fd every `every` s
  loose(tag) / loose_watch     server: crates, the cart and cups, moved since loose_start() (cm, +x = starboard)
  lamps(who, tag)              the console's THRUSTER L / R, ENGINE LIMIT and red line meshes on that machine
  events(who) / evcount(tag)   count OnEngineCough / OnEngineCatch / OnThrusterBackOnline / OnFlyDamageChanged per machine
  seat(who) / unseat(who)      sit in / leave the pilot seat
  hold(who, level, secs)       seated: hold the yoke's roll at `level` (-1..1) with the A / D keys (PWM on a local model of
                               the seat's yoke ramp: 4/s toward the key, 3/s back to centre)
  straight(who, secs)          seated: fly straight against the pull (heading hold on this machine's own nav view)
  wall_watch(who, tag)         log the time from now to the first lane-wall contact
"""
import math
import time

import unreal
import cargo_driver as d
import pf_driver as p


def log(m):
    unreal.log('[F7A] ' + m)


def en(x):
    return str(x).split('.')[-1].split(':')[0].split('>')[0].strip()


def gs(who='server'):
    return unreal.GameplayStatics.get_game_state(d.pc(who))


def nav(who='server'):
    g = gs(who)
    return g.get_component_by_class(unreal.ShipNavComponent) if g else None


def now_srv(who='server'):
    g = gs(who)
    return g.get_server_world_time_seconds() if g else 0.0


def fd(who='server', tag=''):
    n = nav(who)
    if n is None:
        log('FD %s %s: no nav' % (tag, who)); return
    s = n.get_fly_damage_state()
    a = n.get_attitude(); r = n.get_turn_rates_deg_s(); y = n.get_yoke(); l = n.get_lane_offset_m()
    ln = n.get_lane_offset_normalized()
    log('FD %s %s mode %s auto %s pilot %s spd %.1f thr %.3f lever %.3f yoke(%.2f,%.2f,%.2f) att(P%.1f Y%.2f R%.1f) '
        'rate(Y%.2f R%.1f) lane(%.2f,%.2f) n(%.2f) wall %s | act %s off %s side %s L %s R %s pull %.2f cap %s %.0f frac %.3f '
        'over %s cough %s #%d long %s weave %s relight #%d | %s' % (
            tag, who, en(n.get_nav_mode()), n.is_autopilot_on(), n.get_pilot_pawn().get_name() if n.get_pilot_pawn() else None,
            n.get_speed_ms(), n.get_throttle(), n.get_throttle_lever(), y.x, y.y, y.z, a.pitch, a.yaw, a.roll, r.y, r.z,
            l.x, l.y, ln.x, n.is_in_lane_wall(),
            s.get_editor_property('active'), s.get_editor_property('debug_off'), en(s.get_editor_property('pull_side')),
            en(s.get_editor_property('left_pod')), en(s.get_editor_property('right_pod')), s.get_editor_property('pull_deg_s'),
            s.get_editor_property('cap_on'), s.get_editor_property('cap_speed_ms'), s.get_editor_property('cap_lever_fraction'),
            s.get_editor_property('over_red_line'), s.get_editor_property('coughing'), s.get_editor_property('cough_serial'),
            s.get_editor_property('cough_long'), s.get_editor_property('auto_weave'), s.get_editor_property('relight_serial'),
            n.build_fly_damage_summary()))


_trk = []


def track(secs=20.0, every=1.0, whos=('server', 'client'), tag='T'):
    _trk.append(dict(until=time.time() + secs, every=every, next=0.0, whos=whos, tag=tag))
    _install()
    log('TRACK %s start %.0f s every %.2f s %s' % (tag, secs, every, whos))


# ---- loose bodies (server): crates incl. the cart and nozzles, and paper cups
_ls = {}


def _bodies(who='server'):
    pc = d.pc(who)
    res = dict(d.crates(pc))
    cls = getattr(unreal, 'PaperCup', None)
    if cls:
        for i, c in enumerate(sorted(unreal.GameplayStatics.get_all_actors_of_class(pc, cls), key=lambda x: x.get_name())):
            res['cup%d' % i] = c
    return res


def loose_start(who='server'):
    _ls.clear()
    for k, a in _bodies(who).items():
        _ls[k] = a.get_actor_location()
    log('LOOSE start %s: %s' % (who, sorted(_ls)))


def loose(tag='', who='server'):
    parts = []
    for k, a in sorted(_bodies(who).items()):
        p0 = _ls.get(k)
        q = a.get_actor_location()
        pr = a.get_component_by_class(unreal.PrimitiveComponent)
        v = pr.get_physics_linear_velocity().length() if pr else -1
        awake = pr.is_any_rigid_body_awake() if pr else False
        if p0 is None:
            parts.append('%s new' % k); continue
        parts.append('%s dx %+.0f dy %+.0f v %.0f%s' % (k, q.x - p0.x, q.y - p0.y, v, ' AWAKE' if awake else ''))
    log('LOOSE %s %s | %s' % (tag, who, ' | '.join(parts)))


_lw = []


def loose_watch(secs=20.0, every=2.0, tag='LW', who='server'):
    _lw.append(dict(until=time.time() + secs, every=every, next=0.0, tag=tag, who=who))
    _install()


# ---- console lamps and the red line
def console(who='server'):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.FlightDeckConsole):
        return a


def lamps(who='server', tag=''):
    c = console(who)
    if c is None:
        log('LAMPS %s %s: no console' % (tag, who)); return
    parts = []
    for comp in c.get_components_by_class(unreal.StaticMeshComponent):
        nm = comp.get_name()
        if nm in ('ThrusterLampL', 'ThrusterLampR', 'EngineLimitLamp', 'ThrottleRedLine'):
            m = comp.static_mesh
            vis = comp.is_visible() and not comp.get_editor_property('hidden_in_game')
            extra = ''
            if nm == 'ThrottleRedLine':
                rr = comp.get_relative_transform().rotation.rotator()
                extra = ' rel(P%.1f Y%.1f R%.1f)' % (rr.pitch, rr.yaw, rr.roll)
            parts.append('%s %s%s%s' % (nm, m.get_name() if m else None, '' if vis else ' HIDDEN', extra))
    log('LAMPS %s %s | %s' % (tag, who, ' | '.join(sorted(parts))))


# ---- events per machine (the replicated block fires them on clients)
EV = {}
_bound = {}


def _rec(who, kind, arg):
    EV.setdefault((who, kind), []).append((time.time(), arg))
    log('EVENT %s %s %s t %.2f srv %.2f' % (who, kind, arg, time.time(), now_srv(who)))


def events(who='server'):
    n = nav(who)
    if n is None or _bound.get(who) is n:
        return
    _bound[who] = n
    fns = {'cough': lambda b_long: _rec(who, 'cough', 'long' if b_long else 'short'),
           'catch': lambda: _rec(who, 'catch', ''),
           'relight': lambda b_left: _rec(who, 'relight', 'left' if b_left else 'right'),
           'changed': lambda: _rec(who, 'changed', '')}
    for kind, dele in (('cough', 'on_engine_cough'), ('catch', 'on_engine_catch'), ('relight', 'on_thruster_back_online'),
                       ('changed', 'on_fly_damage_changed')):
        _bound[(who, kind)] = fns[kind]          # keep a reference
        getattr(n, dele).add_callable(fns[kind])
    log('EVENTS bound on %s' % who)


def evreset():
    EV.clear()


def evcount(tag=''):
    keys = sorted(set(k for k in EV))
    log('EVCOUNT %s %s' % (tag, ' | '.join('%s %s %d' % (w, k, len(EV[(w, k)])) for w, k in keys)))


# ---- the pilot seat
def seat(who):
    d.teleport(who, -58, -2620, -90)   # cabin refit: the cockpit is 200 further forward
    p.use(who, 'FD_PilotSeat')
    log('%s sits in the pilot seat' % who)


def unseat(who):
    d.key(who, 'SpaceBar', 0.15)
    log('%s leaves the seat (Space)' % who)


_down = {}


def _kd(who, k, on):
    key = (who, k)
    if bool(_down.get(key)) == on:
        return
    pcw = d.pc(who)
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _down[key] = on


_hold = {}


def hold(who, level, secs=20.0):
    _hold[who] = dict(mode='fixed', level=level, until=time.time() + secs, est=0.0, last=time.time(), sum=0.0, cnt=0)
    _install()
    log('HOLD %s yoke roll %.2f for %.0f s' % (who, level, secs))


def straight(who, secs=30.0, kp=0.12, kd=0.35, ki=0.04, sign=1.0):
    """Heading hold on this machine's own nav view: yoke = -(kp*yaw + kd*yawrate + ki*int(yaw)), yaw in deg about the
    heading at the start. sign flips the yoke if the yaw sign is the other way."""
    n = nav(who)
    _hold[who] = dict(mode='straight', until=time.time() + secs, est=0.0, last=time.time(), y0=n.get_attitude().yaw,
                      kp=kp, kd=kd, ki=ki, i=0.0, sign=sign, sum=0.0, cnt=0, nextlog=0.0)
    _install()
    log('STRAIGHT %s for %.0f s (heading %.2f)' % (who, secs, _hold[who]['y0']))


def release(who):
    h = _hold.pop(who, None)
    _kd(who, 'A', False); _kd(who, 'D', False)
    if h and h.get('cnt'):
        log('HOLD %s released: mean commanded yoke %.3f over %d ticks' % (who, h['sum'] / h['cnt'], h['cnt']))


def _hold_tick():
    now = time.time()
    for who, h in list(_hold.items()):
        if now > h['until']:
            release(who); continue
        dt = max(0.0, min(0.1, now - h['last'])); h['last'] = now
        # the seat's yoke model: toward +1 with D, -1 with A at 4/s, back to 0 at 3/s with no key
        if _down.get((who, 'D')):
            h['est'] = min(1.0, h['est'] + 4.0 * dt)
        elif _down.get((who, 'A')):
            h['est'] = max(-1.0, h['est'] - 4.0 * dt)
        else:
            h['est'] = h['est'] - math.copysign(min(abs(h['est']), 3.0 * dt), h['est'])
        if h['mode'] == 'fixed':
            want = h['level']
        else:
            n = nav(who)
            yaw = n.get_attitude().yaw - h['y0']
            yaw = (yaw + 180.0) % 360.0 - 180.0
            rate = n.get_turn_rates_deg_s().y
            h['i'] = max(-20.0, min(20.0, h['i'] + yaw * dt))
            want = max(-1.0, min(1.0, -h['sign'] * (h['kp'] * yaw + h['kd'] * rate + h['ki'] * h['i'])))
            if now >= h['nextlog']:
                h['nextlog'] = now + 1.0
                log('STR %s yaw %+.2f rate %+.2f want %+.2f est %+.2f' % (who, yaw, rate, want, h['est']))
        h['sum'] += want; h['cnt'] += 1
        if want > h['est'] + 0.02:
            _kd(who, 'A', False); _kd(who, 'D', True)
        elif want < h['est'] - 0.02:
            if h['est'] > 0.0 and want >= 0.0:
                _kd(who, 'A', False); _kd(who, 'D', False)
            elif h['est'] < 0.0 and want <= 0.0 and want > h['est'] - 0.02 and False:
                pass
            else:
                _kd(who, 'D', False); _kd(who, 'A', True)
        else:
            # inside the band: let it coast toward centre only if the target is nearer centre
            _kd(who, 'A', False); _kd(who, 'D', False)


# ---- the lane wall
_ww = {}


def wall_watch(who='server', tag='W', secs=40.0):
    n = nav(who)
    _ww[who] = dict(t0=time.time(), until=time.time() + secs, tag=tag, l0=n.get_lane_offset_m().x, y0=n.get_attitude().yaw)
    _install()
    log('WALLWATCH %s %s start lane %.2f yaw %.2f' % (tag, who, _ww[who]['l0'], _ww[who]['y0']))


def _ww_tick():
    now = time.time()
    for who, w in list(_ww.items()):
        n = nav(who)
        if n is None or now > w['until']:
            log('WALLWATCH %s %s: no wall in %.0f s' % (w['tag'], who, now - w['t0'])); _ww.pop(who); continue
        if n.is_in_lane_wall():
            a = n.get_attitude()
            log('WALLWATCH %s %s: WALL after %.2f s (lane %.2f -> %.2f, yaw %.2f -> %.2f, roll %.1f)' % (
                w['tag'], who, now - w['t0'], w['l0'], n.get_lane_offset_m().x, w['y0'], a.yaw, a.roll))
            _ww.pop(who)


def _tick(dt):
    now = time.time()
    for t in list(_trk):
        if now >= t['next']:
            t['next'] = now + t['every']
            for w in t['whos']:
                try:
                    fd(w, t['tag'])
                except Exception as e:
                    log('FD %s %s error %s' % (t['tag'], w, e))
        if now > t['until']:
            _trk.remove(t)
    for t in list(_lw):
        if now >= t['next']:
            t['next'] = now + t['every']
            loose(t['tag'], t['who'])
        if now > t['until']:
            _lw.remove(t)
    if _hold:
        _hold_tick()
    if _ww:
        _ww_tick()



def junk(who='server', tag=''):
    """F7a blind glass: each nose junk piece's world spot and visibility (pilot's panes are at world X < 0, the
    copilot's at X > 0), the hull cam screen's channel (5 = NOSE) and the camera its capture sits at."""
    import f6d
    parts = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.ShipNoseZoneActor):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            n = c.get_name()
            if n.startswith('Junk'):
                l = c.get_world_location()
                parts.append('%s %s (%.0f, %.0f, %.0f)' % (n, 'VIS' if c.is_visible() else 'hid', l.x, l.y, l.z))
    cs = f6d.cam_state(who)
    cam = ('ch %.0f power %.2f at %s' % (cs[0], cs[1], cs[3])) if cs else 'no monitor'
    log('JUNK %s %s | %s | %s' % (tag, who, ' | '.join(parts), cam))

import sys
_KEY = '_f7a_tick_handle'


def _install():
    h = getattr(sys, _KEY, None)
    if h is not None:
        try:
            unreal.unregister_slate_post_tick_callback(h)
        except Exception:
            pass
    setattr(sys, _KEY, unreal.register_slate_post_tick_callback(_tick))
