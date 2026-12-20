# Stage 14d test probe (2P PIE): the three oversize items (BP_Crate_Oversize*, all O-01).
#   ov(tag)                 both machines: each item's hidden, collision, sim, location, yaw/pitch/roll, mesh, tag component
#   look(key, dist, h)      both players face the item's OVERSIZE tag (server dist cm, client dist+60 cm, a little aside)
#   item(who, key)          the actor
import math
import unreal
import cargo_driver as d

KEYS = ('Tuba', 'Clock', 'Canoe')


def log(m):
    unreal.log('[M14D] ' + m)


def item(who, key):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.CargoCrate):
        if a.get_class().get_name().startswith('BP_Crate_Oversize' + key):
            return a
    return None


def _info(a):
    m = a.get_editor_property('crate_mesh')
    tags = []
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        sm = c.get_editor_property('static_mesh')
        if sm and 'Tag' in sm.get_name():
            r = c.get_world_rotation()
            tags.append('%s vis=%s pitch %.0f roll %.0f' % (sm.get_name(), c.is_visible(), r.pitch, r.roll))
    dm = [c.get_editor_property('static_mesh').get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent)
          if c.get_editor_property('static_mesh') and 'Damaged' in c.get_editor_property('static_mesh').get_name() and c.is_visible()]
    l, r = a.get_actor_location(), a.get_actor_rotation()
    return 'hid=%d col=%s sim=%s at (%.0f,%.0f,%.0f) ypr (%.0f,%.0f,%.0f) mesh %s vis=%s damagedvis %s tag %s' % (
        a.get_editor_property('bHidden'), m.get_collision_enabled().name[:5], m.is_simulating_physics(), l.x, l.y, l.z,
        r.yaw, r.pitch, r.roll, m.get_editor_property('static_mesh').get_name(), m.is_visible(), dm, tags)


def ov(tag):
    for k in KEYS:
        for who in ('server', 'client'):
            a = item(who, k)
            log('OV %s %s %s: %s' % (tag, k, who, _info(a) if a else 'MISSING'))


def tagcomp(a):
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        sm = c.get_editor_property('static_mesh')
        if sm and 'Tag' in sm.get_name():
            return c
    return None


def look(key, dist=120.0, h=0.0):
    """Both players face the OVERSIZE tag square on from dist cm (server) and dist+60 cm a little to the side (client),
    along the decal's thin axis, on the side away from the item's middle. Logs the item's bounds bottom."""
    d._lookers.clear()
    a = item('server', key)
    c = tagcomp(a)
    t = c.get_world_location()
    n = c.get_right_vector()
    mid = a.get_actor_location()
    if (t.x - mid.x) * n.x + (t.y - mid.y) * n.y < 0:
        n = unreal.Vector(-n.x, -n.y, 0)
    o, e = a.get_actor_bounds(False)
    log('LOOK %s tag at (%.0f,%.0f,%.0f) facing (%.2f,%.2f) | bounds z %.0f..%.0f' % (key, t.x, t.y, t.z, n.x, n.y, o.z - e.z, o.z + e.z))
    for who, dd, side in (('server', dist, 0.0), ('client', dist + 60.0, 40.0)):
        sx, sy = t.x + n.x * dd - n.y * side, t.y + n.y * dd + n.x * side
        yaw = math.degrees(math.atan2(-n.y, -n.x))
        d.teleport(who, sx, sy, yaw)
        d.look_at(who, (t.x, t.y, t.z + h), True)


def place(key, x, y, z, yaw=0.0, roll=0.0):
    """Server: teleport the item to (x, y, z) with yaw (and roll, to stand it leaning), velocities zeroed."""
    a = item('server', key)
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(roll, 0.0, yaw), False, True)
    m = a.get_editor_property('crate_mesh')
    m.set_physics_linear_velocity(unreal.Vector(0, 0, 0))
    m.set_physics_angular_velocity_in_degrees(unreal.Vector(0, 0, 0))
    log('PLACE %s at (%.0f, %.0f, %.0f) yaw %.0f' % (key, x, y, z, yaw))


def sock(key, name, who='server'):
    a = item(who, key)
    return a.get_editor_property('crate_mesh').get_socket_location(name)


def aim(who, key, name, dist=75.0, dz=0.0):
    """Teleport player who dist cm out from the item's socket name (away from the item's middle, level) and aim at it."""
    a = item('server', key)
    s = sock(key, name)
    mid = a.get_actor_location()
    dx, dy = s.x - mid.x, s.y - mid.y
    L = max(math.hypot(dx, dy), 1.0)
    d.teleport(who, s.x + dx / L * dist, s.y + dy / L * dist, math.degrees(math.atan2(-dy, -dx)))
    d.look_at(who, (s.x, s.y, s.z + dz), True)
    log('AIM %s at %s %s (%.0f,%.0f,%.0f) from %.0f cm' % (who, key, name, s.x, s.y, s.z, dist))


# kept across importlib.reload (the scripts reload this module on every call)
_w = globals().get('_w', {})
_wh = globals().get('_wh', [None])
_last_trace = globals().get('_last_trace', [None])


def watch(key, secs=6.0, tag='W', every=0.25):
    """Every frame for secs: the item's tilt (angle of its up axis from vertical) and height on both machines, and both
    pawns' feet height; logs every `every` s and a summary (max tilt, time it passed 45 deg, max pawn rise)."""
    import time
    _w.clear()
    _w.update(dict(key=key, t0=time.time(), until=time.time() + secs, tag=tag, next=0.0, every=every, maxtilt=0.0, t45=None,
                   pz0={}, rise={'server': 0.0, 'client': 0.0}))
    if _wh[0] is None:
        _wh[0] = unreal.register_slate_post_tick_callback(lambda dt: globals()['_wtick'](dt))
    log('WATCH %s %s %.1fs' % (tag, key, secs))


def _tilt(a):
    u = a.get_actor_up_vector()
    return math.degrees(math.acos(max(-1.0, min(1.0, u.z))))


def _wtick(dt):
    import time
    if not _w:
        return
    now = time.time() - _w['t0']
    try:
        s, c = item('server', _w['key']), item('client', _w['key'])
        ts, tc = _tilt(s), _tilt(c)
        _w['maxtilt'] = max(_w['maxtilt'], ts)
        _w['maxtc'] = max(_w.get('maxtc', 0.0), tc)
        if _w['t45'] is None and ts >= 45.0:
            _w['t45'] = now
        for who in ('server', 'client'):
            p = d.server_pawn(who)
            z = p.get_actor_location().z
            _w['pz0'].setdefault(who, z)
            _w['rise'][who] = max(_w['rise'][who], z - _w['pz0'][who])
        _w.setdefault('trace', []).append((now, ts, tc, d.server_pawn('server').get_velocity().length(), d.server_pawn('server').get_actor_rotation().yaw))
        if now >= _w['next']:
            _w['next'] = now + _w['every']
            ls, lc = s.get_actor_location(), c.get_actor_location()
            log('W %s %.2f tilt S %.0f C %.0f | z S %.0f C %.0f | gap %.0f | S at (%.0f,%.0f) yaw %.0f' % (_w['tag'], now, ts, tc, ls.z, lc.z,
                (ls - lc).length(), ls.x, ls.y, s.get_actor_rotation().yaw) + ' | pawns ' + ' '.join(
                '%s (%.0f,%.0f)' % (w_[0], d.server_pawn(w_).get_actor_location().x, d.server_pawn(w_).get_actor_location().y) for w_ in ('server', 'client')))
    except Exception as e:
        log('W err %s' % e)
    if time.time() - _w['t0'] > _w['until'] - _w['t0']:
        log('WATCH %s done: max tilt %.0f deg (client %.0f), passed 45 deg at %s, pawn rise S %.0f C %.0f cm' % (
            _w['tag'], _w['maxtilt'], _w.get('maxtc', 0.0), ('%.2f s' % _w['t45']) if _w['t45'] is not None else 'never', _w['rise']['server'], _w['rise']['client']))
        _last_trace[0] = _w.get('trace')
        _w.clear()


def ends(key):
    """(front, rear) grab sockets of the item: front = the one further toward -Y (into the ship)."""
    a = item('server', key)
    names = [str(n) for n in a.get_editor_property('Grabbable').get_editor_property('grab_point_sockets')]
    names.sort(key=lambda n: sock(key, n).y)
    log('ENDS %s front %s rear %s' % (key, names[0], names[-1]))
    return names[0], names[-1]


def carry_in(key, front_who='client', rear_who='server', fy=-1150.0, ry=-850.0, x=0.0, timeout=9.0, speed=1.0):
    """Both carriers walk in line toward -Y (front to fy, rear to ry) at the same time, keeping their view."""
    d.walk(front_who, x, fy, timeout=timeout, speed=speed)
    d.walk(rear_who, x, ry, timeout=timeout, speed=speed)


def push(key, vx, vy, vz=0.0):
    """Server: set the item's linear velocity (cm/s)."""
    m = item('server', key).get_editor_property('crate_mesh')
    m.set_physics_linear_velocity(unreal.Vector(vx, vy, vz))
    log('PUSH %s (%.0f, %.0f, %.0f) cm/s' % (key, vx, vy, vz))


_r = globals().get('_r', {})


def spin(key, secs=4.0, tag='R'):
    """For secs: how far the item rolls (sum of its frame-to-frame rotation, deg), how far it travels, peak spin rate."""
    import time
    a = item('server', key)
    _r.clear()
    _r.update(dict(key=key, until=time.time() + secs, tag=tag, q=a.get_actor_rotation().quaternion(), deg=0.0, p0=a.get_actor_location(), peak=0.0))
    if not _r.get('h'):
        _r['h'] = unreal.register_slate_post_tick_callback(lambda dt: globals()['_rtick'](dt))


def _rtick(dt):
    import time
    if not _r.get('key'):
        return
    a = item('server', _r['key'])
    q = a.get_actor_rotation().quaternion()
    p_ = _r['q']
    dot = abs(q.x * p_.x + q.y * p_.y + q.z * p_.z + q.w * p_.w)
    ang = math.degrees(2.0 * math.acos(max(-1.0, min(1.0, dot))))
    _r['deg'] += ang
    _r['peak'] = max(_r['peak'], ang / max(dt, 1e-3))
    _r['q'] = q
    if time.time() > _r['until']:
        p = a.get_actor_location()
        log('SPIN %s %s: rolled %.0f deg in all, travelled %.0f cm, peak %.0f deg/s, ends tilt %.0f' % (
            _r['tag'], _r['key'], _r['deg'], (p - _r['p0']).length(), _r['peak'], _tilt(a)))
        h = _r.get('h')
        _r.clear()
        _r['h'] = h


def pax_by(key, pid='P-03', tag=''):
    """Server: where passenger pid stands relative to the item: 2D gap from her capsule to the item's box (negative =
    inside its footprint), her feet height against the item's top, and the distance centre to centre."""
    import px
    a = item('server', key)
    p = px.pax(d.pc('server'))[pid]
    l = p.get_actor_location()
    o, e = a.get_actor_bounds(True)
    # gap from her centre to the box in 2D (axis-aligned world bounds; a lying canoe along Y is axis-aligned)
    dx = max(abs(l.x - o.x) - e.x, 0.0)
    dy = max(abs(l.y - o.y) - e.y, 0.0)
    inside = abs(l.x - o.x) <= e.x and abs(l.y - o.y) <= e.y
    gap = -1.0 if inside else math.hypot(dx, dy)
    feet = l.z - p.get_editor_property('CapsuleComponent').get_scaled_capsule_half_height()
    log('BESIDE %s %s %s at (%.0f,%.0f) feet z %.0f | item box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f | 2D gap to box %s cm | centre to centre %.0f cm' % (
        tag, pid, key, l.x, l.y, feet, o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z,
        'INSIDE footprint' if inside else '%.0f' % gap, math.hypot(l.x - o.x, l.y - o.y)))


def side_of(key, pid='P-03', tag='', who='server'):
    """Which face of the item passenger pid stands off, in the item's own frame: 'long side' or 'end', the gap to that
    face, and how far her facing is from the direction to the item (deg). Works for any yaw."""
    import px
    a = item(who, key)
    p = px.pax(d.pc(who))[pid]
    m = a.get_editor_property('crate_mesh')
    bb = m.get_editor_property('static_mesh').get_bounding_box()
    sc = m.get_world_scale()
    cx, cy = (bb.min.x + bb.max.x) * 0.5 * sc.x, (bb.min.y + bb.max.y) * 0.5 * sc.y
    ex, ey = (bb.max.x - bb.min.x) * 0.5 * sc.x, (bb.max.y - bb.min.y) * 0.5 * sc.y
    l = p.get_actor_location()
    lp = m.get_world_transform().inverse_transform_location(l)
    ox, oy = lp.x - cx, lp.y - cy
    gx, gy = max(abs(ox) - ex, 0.0), max(abs(oy) - ey, 0.0)
    long_is_x = ex >= ey
    # off the +-Y faces when the y gap dominates; the long faces are the ones parallel to the long axis
    off_y = gy >= gx
    face = 'long side' if (off_y == long_is_x) else 'end'
    if gx > 0 and gy > 0:
        face += ' (corner)'
    near_local = unreal.Vector(max(-ex, min(ex, ox)) + cx, max(-ey, min(ey, oy)) + cy, lp.z)
    near = m.get_world_transform().transform_location(near_local)
    to = unreal.Vector(near.x - l.x, near.y - l.y, 0)
    f = p.get_actor_forward_vector()
    L = max(math.hypot(to.x, to.y), 1e-3)
    face_err = math.degrees(math.acos(max(-1.0, min(1.0, (f.x * to.x + f.y * to.y) / L / max(math.hypot(f.x, f.y), 1e-3)))))
    log(('SIDEC ' if key.startswith('C-') else 'SIDE ') + '%s %s %s: off the %s, %.0f cm from it (local gaps x %.0f y %.0f; item %.0f x %.0f cm), facing %.0f deg off the item, at (%.0f,%.0f) feet z %.0f' % (
        tag, who, pid, face, math.hypot(gx, gy), gx, gy, ex * 2, ey * 2, face_err, l.x, l.y,
        l.z - p.get_editor_property('CapsuleComponent').get_scaled_capsule_half_height()))


def side_of_crate(cid, pid, tag=''):
    """side_of for a manifest crate by id (C-03 and the like)."""
    a = d.crates(d.pc('server'))[cid]
    global item
    _orig = item
    try:
        item = lambda who, key: d.crates(d.pc(who))[cid]
        side_of(cid, pid, tag)
    finally:
        item = _orig


def tilt_report(tag='carry'):
    """From the last watch's per-frame trace (kept in _last_trace): tilt S/C 2 s after t_stop, the largest steady lean
    (mean over any 1 s window with spread under 5 deg), and the peak S/C from t_turn to t_turn+1.5 s."""
    tr = _last_trace[0] or []
    # the first stop: the carrier moved (over 100 cm/s) and then slowed under 10 cm/s; the turn: the first frame his yaw
    # changes by more than 3 deg from the previous frame after the stop
    moved = False
    t_stop = t_turn = None
    for i, r in enumerate(tr):
        if r[3] > 100:
            moved = True
        if moved and t_stop is None and r[3] < 10:
            t_stop = r[0]
        if t_stop is not None and t_turn is None and i > 0:
            dy = abs((r[4] - tr[i - 1][4] + 180) % 360 - 180)
            if dy > 3:
                t_turn = r[0]
    t_stop = t_stop or 0.0
    t_turn = t_turn or 0.0
    def at(t):
        best = min(tr, key=lambda r: abs(r[0] - t))
        return best
    a = at(t_stop + 2.0)
    win = [r for r in tr if t_turn <= r[0] <= t_turn + 1.5]
    ps = max((r[1] for r in win), default=0)
    pc = max((r[2] for r in win), default=0)
    steady = 0.0
    for i, r in enumerate(tr):
        w = [q for q in tr if r[0] <= q[0] <= r[0] + 1.0]
        if len(w) > 10 and w[-1][0] - r[0] > 0.9:
            vals = [q[1] for q in w]
            if max(vals) - min(vals) < 5.0:
                steady = max(steady, sum(vals) / len(vals))
    log('TILTREP %s: stop at %.2f s, turn at %.2f s | 2 s after the stop (%.2f s) S %.0f C %.0f | steady lean max %.0f | turn peak S %.0f C %.0f (diff %.0f)' % (
        tag, t_stop, t_turn, a[0], a[1], a[2], steady, ps, pc, abs(ps - pc)))
