# F7 docking test helpers (Docs/ShipFlightDamage_Plan.md F7). Loaded by f7_lib.sh (loadf7) after each PIE start.
# The docking station is DK_DockingStation on bulkhead A (world (152, -1625, 35), facing -Y into the cabin); its operator
# spot is 62 cm out (y -1687). The DOCK camera HC_Cam_5_DOCK sits at (0, -390, 377) looking +Y.
import unreal, time
import cargo_driver as d, pf_driver as p

ST = (152.0, -1625.0, 35.0)


def log(m):
    unreal.log('[F7T] ' + m)


def man(who):
    """Stand who at the station (a step back from the operator spot), face it and press Use."""
    d.teleport(who, 152, -1730, 90)
    p.use(who, 'DK_DockingStation')
    log('%s mans the station' % who)


def step_away(who):
    d.key(who, 'SpaceBar', 0.15)
    log('%s steps away (Space)' % who)


def gs(who='server'):
    return unreal.GameplayStatics.get_game_state(d.pc(who))


def nav(who='server'):
    g = gs(who)
    return g.get_component_by_class(unreal.ShipNavComponent) if g else None


def dc(who='server'):
    g = gs(who)
    return g.get_component_by_class(unreal.DockingControlComponent) if g else None


def state(who='server', tag=''):
    n = nav(who)
    if n is None:
        log('%s no nav' % who); return
    def g(fn, *a):
        try:
            return getattr(n, fn)(*a)
        except Exception as e:
            return 'n/a'
    def v2(x):
        return '(%.2f, %.2f)' % (x.x, x.y) if hasattr(x, 'x') else str(x)
    def en(x):
        return str(x).split('.')[-1].split(':')[0] if x != 'n/a' else x
    log('%s %s phase %s ctrl %s range %.2f closing %.2f offset %s lever %.2f stick %s gate %.0f' % (
        tag, who, en(g('get_dock_phase')), en(g('get_dock_controller')), g('get_dock_range_m'), g('get_dock_closing_speed_ms'),
        v2(g('get_dock_offset_m')), g('get_dock_lever_ms'), v2(g('get_dock_stick')), g('get_distance_to_gate_m')))


_trk = []


def track(secs=20.0, every=1.0, who=('server', 'client'), tag='DT'):
    _trk.append(dict(until=time.time() + secs, every=every, next=0.0, who=who, tag=tag))
    _install()


def _tick(dt):
    now = time.time()
    for t in list(_trk):
        if now >= t['next']:
            t['next'] = now + t['every']
            for w in t['who']:
                state(w, t['tag'])
        if now > t['until']:
            _trk.remove(t)


_h = [None]


def _install():
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


# ---- fly the back-in from the station with the real keys (W/S stick up/down, A/D sideways, Left Shift / Left Ctrl the
# lever), reading this machine's own replicated dials: centre the offset, lever to `far` m/s, `near` inside near_m.
_fly = {}
_down = {}


def _kd(who, k, on):
    key = (who, k)
    if bool(_down.get(key)) == on:
        return
    pcw = d.pc(who)
    unreal.SystemLibrary.execute_console_command(pcw, 'Input.%skey %s' % ('+' if on else '-', k), pcw)
    _down[key] = on


def station(who):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.DockingStation):
        return a


def fly(who, far=1.0, near=0.4, near_m=6.0, dead=0.10, secs=120.0, sx=1, sy=1, aim=None):
    """aim: (right, up) offset to steer to instead of (0, 0) (for the 1.5 m off-centre bump)."""
    _fly[who] = dict(far=far, near=near, near_m=near_m, dead=dead, until=time.time() + secs, sx=sx, sy=sy, tap=0.0,
                     aim=aim or (0.0, 0.0), last='')
    _install()
    log('%s flies: lever %.2f then %.2f inside %.0f m, aim %s' % (who, far, near, near_m, aim))


def unfly(who):
    _fly.pop(who, None)
    for k in ('W', 'S', 'A', 'D', 'LeftShift', 'LeftControl'):
        _kd(who, k, False)


def _fly_tick():
    now = time.time()
    for who, f in list(_fly.items()):
        n = nav(who)
        if n is None or now > f['until']:
            unfly(who); log('%s fly: stopped (timeout)' % who); continue
        ph = str(n.get_dock_phase()).split('.')[-1].split(':')[0]
        ct = str(n.get_dock_controller()).split('.')[-1].split(':')[0]
        if ph == 'LATCHED' or ph == 'NONE':
            unfly(who); log('%s fly: done (%s)' % (who, ph)); continue
        if ph != 'BACK_IN' or ct != 'OPERATOR':
            for k in ('W', 'S', 'A', 'D', 'LeftShift', 'LeftControl'):
                _kd(who, k, False)
            continue
        off = n.get_dock_offset_m()
        ex, ey = off.x - f['aim'][0], off.y - f['aim'][1]
        # damping: lead the offset by its rate (the stick moves the ship sideways with lag; bang-bang alone overshoots)
        pv = f.get('prev')
        if pv and now > pv[2]:
            vx, vy = (off.x - pv[0]) / (now - pv[2]), (off.y - pv[1]) / (now - pv[2])
            f['v'] = (0.7 * f.get('v', (0, 0))[0] + 0.3 * vx, 0.7 * f.get('v', (0, 0))[1] + 0.3 * vy)
        f['prev'] = (off.x, off.y, now)
        v = f.get('v', (0.0, 0.0))
        ex, ey = ex + f.get('lead', 2.0) * v[0], ey + f.get('lead', 2.0) * v[1]
        dz = f['dead']
        _kd(who, 'S' if f['sy'] > 0 else 'W', ey > dz)
        _kd(who, 'W' if f['sy'] > 0 else 'S', ey < -dz)
        _kd(who, 'A' if f['sx'] > 0 else 'D', ex > dz)
        _kd(who, 'D' if f['sx'] > 0 else 'A', ex < -dz)
        st = station(who)
        cur = n.get_dock_lever_ms()
        tgt = f['far'] if n.get_dock_range_m() > f['near_m'] else f['near']
        _kd(who, 'LeftShift', cur < tgt - 0.12)
        _kd(who, 'LeftControl', cur > tgt + 0.12)
        msg = 'ph %s r %.1f c %.2f off (%.2f, %.2f) lever %.2f -> %.2f' % (ph, n.get_dock_range_m(), n.get_dock_closing_speed_ms(), off.x, off.y, cur, tgt)
        if now >= f['tap']:
            f['tap'] = now + 2.0
            log('%s fly: %s' % (who, msg))


_old_tick = _tick


def _tick(dt):
    _old_tick(dt)
    if _fly:
        _fly_tick()


def depot(who='server', tag=''):
    """Where the moving depot copy is drawn on this machine (the berth, the station, the gate) and the DOCK camera."""
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.StaticMeshActor):
        l = a.get_actor_label() if hasattr(a, 'get_actor_label') else a.get_name()
        m = a.static_mesh_component.static_mesh
        mn = m.get_name() if m else ''
        if mn in ('SM_Depot_Berth', 'SM_Depot_Station', 'SM_Depot_ApproachGate'):
            p = a.get_actor_location(); r = a.get_actor_rotation(); s = a.get_actor_scale3d()
            log('%s %s %s at (%.0f, %.0f, %.0f) yaw %.1f scale %.3f hidden %s' % (tag, who, mn, p.x, p.y, p.z, r.yaw, s.x, a.get_editor_property('hidden')))
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.HullCamMount):
        if str(a.get_editor_property('channel')).find('DOCK') >= 0:
            p = a.get_actor_location(); r = a.get_actor_rotation()
            log('%s %s DOCK cam at (%.0f, %.0f, %.0f) yaw %.1f pitch %.1f' % (tag, who, p.x, p.y, p.z, r.yaw, r.pitch))


_kick = []


def kick(secs=20.0, thresh=20.0):
    """Server: log any loose crate moving faster than thresh cm/s (a dock kick), at most every 0.25 s, for secs."""
    _kick.append(dict(until=time.time() + secs, next=0.0))
    _install()


def _kick_tick():
    now = time.time()
    for k in list(_kick):
        if now > k['until']:
            _kick.remove(k); continue
        if now < k['next']:
            continue
        for c in d.crates(d.pc('server')).values():
            pc_ = c.get_component_by_class(unreal.PrimitiveComponent)
            v = pc_.get_physics_linear_velocity() if pc_ else None
            if v and v.length() > 20.0:
                p_ = c.get_actor_location()
                log('KICK %s v (%.0f, %.0f, %.0f) |%.0f| cm/s at (%.0f, %.0f, %.0f)' % (c.get_name(), v.x, v.y, v.z, v.length(), p_.x, p_.y, p_.z))
                k['next'] = now + 0.25


_old_tick2 = _tick


def _tick(dt):
    _old_tick2(dt)
    if _kick:
        _kick_tick()


def cap(who='client', tag=''):
    """The DOCK captures on this machine: the station's and the DOCK mount's (where, which way, what they hide), and
    the Far starfield sphere."""
    w = d.pc(who)
    for cls in (unreal.DockingStation, unreal.HullCamMount):
        for a in unreal.GameplayStatics.get_all_actors_of_class(w, cls):
            if cls is unreal.HullCamMount and str(a.get_editor_property('channel')).find('DOCK') < 0:
                continue
            for c in a.get_components_by_class(unreal.SceneCaptureComponent2D):
                p = c.get_world_location(); r = c.get_world_rotation()
                log('%s %s %s/%s at (%.0f, %.0f, %.0f) rot (P %.1f Y %.1f R %.1f) fov %.0f mode %s showonly %d hidden %d every %s active %s' % (
                    tag, who, a.get_name(), c.get_name(), p.x, p.y, p.z, r.pitch, r.yaw, r.roll, c.get_editor_property('fov_angle'),
                    c.get_editor_property('primitive_render_mode'), len(c.get_editor_property('show_only_actors')),
                    len(c.get_editor_property('hidden_actors')), c.get_editor_property('capture_every_frame'), c.is_active()))
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
        if 'ShipExterior_Far' in [str(t) for t in a.tags]:
            p = a.get_actor_location()
            log('%s %s Far %s at (%.0f, %.0f, %.0f) scale %.1f hidden %s' % (tag, who, a.get_name(), p.x, p.y, p.z, a.get_actor_scale3d().x, a.get_editor_property('hidden')))


_cough = []


def cough(secs=14.0, who='client'):
    """Log each change of IsDockRcsCoughing on who's machine for secs."""
    _cough.append(dict(until=time.time() + secs, who=who, last=None))
    _install()


def _cough_tick():
    now = time.time()
    for c in list(_cough):
        if now > c['until']:
            _cough.remove(c); continue
        n = nav(c['who'])
        v = bool(n.is_dock_rcs_coughing()) if n else None
        if v != c['last']:
            c['last'] = v
            log('COUGH %s %s' % ('on' if v else 'off', c['who']))


_old_tick3 = _tick


def _tick(dt):
    _old_tick3(dt)
    if _cough:
        _cough_tick()


def feed(who='client', name='feed'):
    """Export the station's DOCK capture render target on who's machine to Saved/Shots/F7/feed/<name>.hdr|png (the raw
    feed, before the monitor's material)."""
    w = d.pc(who)
    import os
    out_dir = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F7/feed'
    os.makedirs(out_dir, exist_ok=True)
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.DockingStation):
        for c in a.get_components_by_class(unreal.SceneCaptureComponent2D):
            rt = c.get_editor_property('texture_target')
            if not rt:
                log('FEED %s %s: no render target' % (who, name)); continue
            unreal.RenderingLibrary.export_render_target(w, rt, out_dir, '%s_%s' % (name, who))
            n = nav(who)
            log('FEED %s %s: %s %dx%d fmt %s (range %.1f m)' % (who, name, rt.get_name(), rt.get_editor_property('size_x'), rt.get_editor_property('size_y'),
                rt.get_editor_property('render_target_format'), n.get_dock_range_m() if n else -1))


_gate = []


def gate_at(metres=300.0, secs=90.0):
    """Log 'GATEAT <m>' once when the server's distance to the gate first drops under metres (for a timed shot)."""
    _gate.append(dict(until=time.time() + secs, m=metres))
    _install()


def _gate_tick():
    now = time.time()
    for g in list(_gate):
        n = nav('server')
        dist = n.get_distance_to_gate_m() if n else -1
        if now > g['until']:
            _gate.remove(g); continue
        if 0 <= dist < g['m']:
            log('GATEAT %.0f: %.0f m, speed closing %.1f m/s' % (g['m'], dist, n.get_dock_closing_speed_ms()))
            _gate.remove(g)


_old_tick4 = _tick


def _tick(dt):
    _old_tick4(dt)
    if _gate:
        _gate_tick()


def look_gate(who='server'):
    """Aim who's view at the gate actor where it is drawn now; log the eye, the gate and the pitch needed."""
    w = d.pc(who)
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
        if 'ShipExterior_Gate' in [str(t) for t in a.tags]:
            g = a.get_actor_location()
            pc_ = d.pc(who)
            cm = pc_.player_camera_manager
            e = cm.get_camera_location()
            r = cm.get_camera_rotation()
            v = g - e
            import math
            pitch = math.degrees(math.atan2(v.z, math.hypot(v.x, v.y)))
            log('LOOKGATE %s eye (%.0f, %.0f, %.0f) view pitch %.1f yaw %.1f | gate (%.0f, %.0f, %.0f) scale %.3f hidden %s | pitch to gate %.1f' % (
                who, e.x, e.y, e.z, r.pitch, r.yaw, g.x, g.y, g.z, a.get_actor_scale3d().x, a.get_editor_property('hidden'), pitch))
            d.look_at(who, (g.x, g.y, g.z), keep=True)


# ---- retest round helpers (F7 fixes, 1d3c3f7)

def crates(tag=''):
    """Server: each crate's speed (cm/s) and whether its body is awake."""
    parts = []
    for mid, c in sorted(d.crates(d.pc('server')).items()):
        pc_ = c.get_component_by_class(unreal.PrimitiveComponent)
        v = pc_.get_physics_linear_velocity().length() if pc_ else -1
        awake = pc_.is_any_rigid_body_awake() if pc_ else None
        parts.append('%s %.1f%s' % (mid, v, ' AWAKE' if awake else ''))
    log('CRATES %s %s' % (tag, ' | '.join(parts)))


_cw = []


def crate_watch(secs=40.0, every=1.0, tag='CW'):
    """Server: log the crates every `every` s for secs (awake flags and speeds)."""
    _cw.append(dict(until=time.time() + secs, every=every, next=0.0, tag=tag))
    _install()


def _cw_tick():
    now = time.time()
    for c in list(_cw):
        if now > c['until']:
            _cw.remove(c); continue
        if now >= c['next']:
            c['next'] = now + c['every']
            crates(c['tag'])


_old_tick5 = _tick


def _tick(dt):
    _old_tick5(dt)
    if _cw:
        _cw_tick()


def force_latch(tag=''):
    """Server: ForceDockLatch(); log the phase and controller before and after."""
    n = nav('server')
    b = (str(n.get_dock_phase()), str(n.get_dock_controller()))
    n.force_dock_latch()
    a = (str(n.get_dock_phase()), str(n.get_dock_controller()))
    log('FORCELATCH %s before %s/%s after %s/%s range %.2f' % (tag, b[0], b[1], a[0], a[1], n.get_dock_range_m()))


def lead(who='client', tag=''):
    n = nav(who)
    log('LEAD %s %s %.3f s' % (tag, who, n.get_dock_prediction_lead_seconds()))


def lamp(tag=''):
    """Server: where the cockpit DOCKING STN lamp is (for framing the shot)."""
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.DockStnLamp):
        p_ = a.get_actor_location()
        log('LAMP %s %s at (%.1f, %.1f, %.1f)' % (tag, a.get_name(), p_.x, p_.y, p_.z))
        return p_


_rng = []


def range_at(metres=8.0, who='server', secs=200.0, phase='BACK_IN'):
    """Log 'RANGEAT <m>' once when who's dock range in that phase first drops under metres."""
    _rng.append(dict(until=time.time() + secs, m=metres, who=who, phase=phase))
    _install()


def _rng_tick():
    now = time.time()
    for r in list(_rng):
        if now > r['until']:
            _rng.remove(r); continue
        n = nav(r['who'])
        if n and r['phase'] in str(n.get_dock_phase()) and 0 <= n.get_dock_range_m() < r['m']:
            log('RANGEAT %.0f %s: %.2f m' % (r['m'], r['who'], n.get_dock_range_m()))
            _rng.remove(r)


_old_tick6 = _tick


def _tick(dt):
    _old_tick6(dt)
    if _rng:
        _rng_tick()


def feed_test(who='client', name='ft'):
    """The DOCK feed three ways on who's machine: as is; with the Far/Near/Space star spheres hidden from the capture;
    and with only the depot berth layer drawn. Tells occlusion from 'not drawn / out of frame'. Restores the capture."""
    w = d.pc(who)
    st = None
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.DockingStation):
        st = a
    if not st:
        log('FEEDTEST %s: no station' % who); return
    c = st.get_component_by_class(unreal.SceneCaptureComponent2D)
    feed(who, name + '_asis')
    stars, depot = [], []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
        tags = [str(t) for t in a.tags]
        if 'ShipExterior_Far' in tags or 'ShipExterior_Near' in tags:
            stars.append(a)
        if 'ShipExterior_Destination' in tags:
            depot.append(a)
    old_hidden = list(c.get_editor_property('hidden_actors'))
    old_mode = c.get_editor_property('primitive_render_mode')
    old_only = list(c.get_editor_property('show_only_actors'))
    try:
        c.set_editor_property('hidden_actors', stars)
        c.capture_scene()
        feed(who, name + '_nostars')
        c.set_editor_property('hidden_actors', old_hidden)
        c.set_editor_property('show_only_actors', depot)
        c.set_editor_property('primitive_render_mode', unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        c.capture_scene()
        feed(who, name + '_onlydepot')
    finally:
        c.set_editor_property('hidden_actors', old_hidden)
        c.set_editor_property('show_only_actors', old_only)
        c.set_editor_property('primitive_render_mode', old_mode)
    p_ = c.get_world_location()
    log('FEEDTEST %s %s: %d star actors %s, %d depot actors; capture at (%.0f, %.0f, %.0f)' % (who, name, len(stars), [s.get_name() for s in stars], len(depot), p_.x, p_.y, p_.z))
    for s in stars:
        q = s.get_actor_location()
        log('FEEDTEST   %s at (%.0f, %.0f, %.0f) scale %.1f hidden %s' % (s.get_name(), q.x, q.y, q.z, s.get_actor_scale3d().x, s.get_editor_property('hidden')))
    depot_ = [a for a in depot if 'Berth' in a.static_mesh_component.static_mesh.get_name()]
    for a in depot_[:1]:
        q = a.get_actor_location()
        log('FEEDTEST   berth %s at (%.0f, %.0f, %.0f) yaw %.1f scale %.2f hidden %s' % (a.get_name(), q.x, q.y, q.z, a.get_actor_rotation().yaw, a.get_actor_scale3d().x, a.get_editor_property('hidden')))
