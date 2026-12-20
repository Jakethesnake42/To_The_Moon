"""Earth launch E1/E2 PIE helpers (2P): the field's pose on both machines read from E2_GateDeck (its field spot is fixed:
(-9.12, 0) m, 220 cm up, yaw 0), the nose wheel's and the mains' offsets from the taxi line (the default route), frame
times, crates. Logs [E1] lines. Import with the bridge: import importlib, e1; importlib.reload(e1)."""
import unreal, math, time
import cargo_driver as d
import pf_driver as p

def log(s):
    unreal.log('[E1] ' + s)

DECK_F = (-912.0, 0.0, 220.0)          # the deck pivot in the field frame (cm)
NOSE_W = None
SEGS = [('L', (-6.0, 0.0), (26.0, 0.0)), ('A', (26.0, -25.0), 90.0, 0.0), ('L', (51.0, -25.0), (51.0, -297.5)),
        ('A', (76.0, -297.5), 180.0, 270.0), ('L', (76.0, -322.5), (106.0, -322.5))]

def _route_pts(step=0.25):
    pts = []
    for sg in SEGS:
        if sg[0] == 'L':
            (x0, y0), (x1, y1) = sg[1], sg[2]
            n = max(1, int(math.hypot(x1 - x0, y1 - y0) / step))
            pts += [(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n) for i in range(n)]
        else:
            (cx, cy), a0, a1 = sg[1], sg[2], sg[3]
            n = int(25.0 * math.pi / 2 / step)
            pts += [(cx + 25 * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + 25 * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n)]
    pts.append(SEGS[-1][2])
    return pts
ROUTE = _route_pts()

def xtrack(px, py):
    """(along m, signed cross m (+ = right of travel, field +Y when heading +X), index) of a field point vs the default line."""
    bi, bd = 0, 1e18
    for i, (x, y) in enumerate(ROUTE):
        dd = (px - x) ** 2 + (py - y) ** 2
        if dd < bd:
            bi, bd = i, dd
    j = min(bi, len(ROUTE) - 2)
    hx, hy = ROUTE[j + 1][0] - ROUTE[j][0], ROUTE[j + 1][1] - ROUTE[j][1]
    hl = math.hypot(hx, hy) or 1.0
    cr = (hx * (py - ROUTE[bi][1]) - hy * (px - ROUTE[bi][0])) / hl
    return bi * 0.25, cr, bi

_T = {}                          # stale callbacks of older versions read _T: kept empty forever
_TR = globals().get('_TR', {})
_h = globals().get('_h', [None])
_last = globals().get('_last', [None])
if _h[0] is not None:            # a reload: drop the old module's tick (it holds the old code)
    unreal.unregister_slate_post_tick_callback(_h[0])
    _h[0] = None
    _TR.clear()

def _deck(who):
    return p.actor(d.pc(who), 'E2_GateDeck')

def field_of(who, world):
    """A world point in the field frame (m) on this machine, from E2_GateDeck."""
    dk = _deck(who)
    loc = dk.get_actor_transform().inverse_transform_location(world)
    return (loc.x + DECK_F[0]) / 100.0, (loc.y + DECK_F[1]) / 100.0

def pose(who):
    """(mains x, mains y, heading deg, nose x, nose y) in the field frame on this machine."""
    w = d.pc(who)
    mains = unreal.Vector(0.0, -1300.0, -185.0)              # GroundContactPointCm in world (fixed: the ship never moves)
    nose = p.actor(w, 'E2G_GearNose').get_actor_location()
    nose = unreal.Vector(nose.x, nose.y, -185.0)
    mx, my = field_of(who, mains)
    nx, ny = field_of(who, nose)
    hd = -(_deck(who).get_actor_rotation().yaw - (-90.0))     # the field turns the other way to the ship
    hd = (hd + 180) % 360 - 180
    return mx, my, hd, nx, ny

def crates():
    out = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.CargoCrate):
        ci = a.get_component_by_class(unreal.CargoItemComponent)
        if ci:
            l = a.get_actor_location()
            out[str(ci.get_editor_property('ManifestId'))] = (l.x, l.y, l.z)
    return out

def track(secs=60.0, tag='taxi', every=1.0):
    _TR.clear()
    _TR.update(dict(tag=tag, t0=time.time(), until=time.time() + secs, every=every, next=0.0, rows=[], c0=crates()))
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)
    log('TRACK %s start, crates %s' % (tag, {k: '(%.0f,%.0f)' % (v[0], v[1]) for k, v in _TR['c0'].items()}))

def _tick(dt):
    if not _TR:
        return
    now = time.time()
    try:
        s = pose('server'); c = pose('client')
    except Exception as e:
        log('T err %s' % e); _TR.clear(); return
    t = now - _TR['t0']
    ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
    wc = unreal.GameplayStatics.get_real_time_seconds(d.pc('client'))
    if _TR['rows'] and abs(_TR['rows'][-1][4] - ws) < 1e-6:
        return                                   # the slate post-tick runs once per PIE window: one row per frame
    dt = ws - _TR['rows'][-1][4] if _TR['rows'] else 0.0
    _TR['rows'].append((t, dt, s, c, ws, wc))
    if t >= _TR['next']:
        _TR['next'] = t + _TR['every']
        ns = xtrack(s[3], s[4]); nc = xtrack(c[3], c[4]); ms = xtrack(s[0], s[1])
        log('T %s %.1f s | S mains (%.1f,%.1f) hd %.1f nose off %.2f m (s %.0f) mains off %.2f | C hd %.1f nose off %.2f | S-C %.2f m %.1f deg | dt %.1f ms' % (
            _TR['tag'], t, s[0], s[1], s[2], ns[1], ns[0], ms[1], c[2], nc[1], math.hypot(s[0] - c[0], s[1] - c[1]), abs(s[2] - c[2]), dt * 1000))
    if now > _TR['until']:
        summary()
        _TR.clear()

def summary():
    rows = _TR['rows']
    _last[0] = rows
    tag = _TR['tag']
    if len(rows) < 10:
        log('SUM %s: too few rows' % tag); return
    def stats(k):
        sp = []; vj = []; yj = []; st = []
        prev = None; pv = None; pyr = None
        for (t, dt, s, c, ws, wc) in rows:
            q = s if k == 0 else c
            tw = ws if k == 0 else wc
            if prev is not None and tw - prev[0] > 1e-5:
                dt = tw - prev[0]
                vx, vy = (q[0] - prev[1][0]) / dt, (q[1] - prev[1][1]) / dt
                yr = ((q[2] - prev[1][2] + 180) % 360 - 180) / dt
                v = math.hypot(vx, vy)
                sp.append(v)
                if pv is not None:
                    vj.append(math.hypot(vx - pv[0], vy - pv[1]))
                    yj.append(abs(yr - pyr))
                pv = (vx, vy); pyr = yr
                if v < 0.05:
                    st.append(q[2])
            prev = (tw, q)
        return sp, vj, yj, st
    out = []
    for k, nm in ((0, 'S'), (1, 'C')):
        sp, vj, yj, st = stats(k)
        vj_s = sorted(vj); yj_s = sorted(yj)
        out.append('%s: top speed %.1f m/s, frame-to-frame speed change p50 %.2f / p99 %.2f / max %.2f m/s, yaw-rate change p99 %.1f / max %.1f deg/s, heading spread while stopped %.3f deg' % (
            nm, max(sp), vj_s[len(vj_s) // 2], vj_s[int(len(vj_s) * 0.99)], vj_s[-1], yj_s[int(len(yj_s) * 0.99)], yj_s[-1], (max(st) - min(st)) if st else -1))
    noses = [abs(xtrack(s[3], s[4])[1]) for (t, dt, s, c, ws, wc) in rows]
    nosec = [abs(xtrack(c[3], c[4])[1]) for (t, dt, s, c, ws, wc) in rows]
    mains = [abs(xtrack(s[0], s[1])[1]) for (t, dt, s, c, ws, wc) in rows]
    dts = sorted(r[1] for r in rows[1:])
    sc = [math.hypot(s[0] - c[0], s[1] - c[1]) for (t, dt, s, c, ws, wc) in rows]
    c1 = crates()
    moved = {k: math.hypot(c1[k][0] - v[0], c1[k][1] - v[1]) for k, v in _TR['c0'].items() if k in c1}
    log('SUM %s: %s | %s' % (tag, out[0], out[1]))
    log('SUM %s: nose off the line max S %.2f C %.2f m, mains off max %.2f m, S-C max %.2f m, frame dt p50 %.1f p99 %.1f max %.1f ms (%d frames) | crates moved %s' % (
        tag, max(noses), max(nosec), max(mains), max(sc), dts[len(dts) // 2] * 1000, dts[int(len(dts) * 0.99)] * 1000, dts[-1] * 1000, len(rows),
        {k: '%.0f cm' % v for k, v in moved.items()}))

def vis(who, tag=''):
    """The deck's and the grass floor's hidden flag and collision on this machine."""
    w = d.pc(who)
    for lab in ('E2_GateDeck', 'E2_Apron', 'E2_Grass', 'E2_Terminal'):
        a = p.actor(w, lab)
        c = a.get_component_by_class(unreal.StaticMeshComponent)
        log('VIS %s %s %s: hidden %s, actor collision %s, comp collision %s' % (tag, who, lab, a.get_editor_property('hidden'), a.get_actor_enable_collision(), c.get_collision_enabled()))


def dump(t_from, n=24):
    """Per-frame rows of the last track from t_from s: dt, server and client mains (x, y) and heading, and the step."""
    rows = [r for r in (_last[0] or []) if r[0] >= t_from][:n]
    prev = None
    for (t, dt, s, c, ws, wc) in rows:
        st = '' if prev is None else ' | step S %.3f m %.2f deg  C %.3f m %.2f deg' % (math.hypot(s[0] - prev[2][0], s[1] - prev[2][1]), s[2] - prev[2][2], math.hypot(c[0] - prev[3][0], c[1] - prev[3][1]), c[2] - prev[3][2])
        log('ROW %.3f ws %.4f wc %.4f dt %.1f ms S (%.3f, %.3f) %.2f  C (%.3f, %.3f) %.2f%s' % (t, ws, wc, dt * 1000, s[0], s[1], s[2], c[0], c[1], c[2], st))
        prev = (t, dt, s, c, ws, wc)
