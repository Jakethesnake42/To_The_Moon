"""Passenger boarding (stage 7d) test helpers on top of cargo_driver / pf_driver (editor-operator).

  @py|import px; px.state('tag')            # log both worlds: passengers (pos, label, attach), crew, seats
  @py|import px; px.face('client', 'P-02')  # server-teleport crew in front of a passenger and aim at its chest
  @py|import px; px.track(('P-02',), 6)     # sample server vs client passenger positions for N s (max gap)
Passengers are found by the name in their debug label. Everything logs as "LogPython: [PX] ...".
"""
import math
import time
import unreal
import cargo_driver as d

NAMES = {'P-01': 'Ploom', 'P-02': 'Vandersnoot', 'P-03': 'Kowalski', 'P-04': 'Fitch', 'P-05': 'Okafor', 'P-06': 'Pemberton'}


def log(msg):
    unreal.log("[PX] " + msg)


def label(a):
    t = a.get_editor_property('DebugLabel')
    return str(t.get_editor_property('text')).replace('\n', ' / ') if t else ''


def pax(ctx):
    res = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.PassengerCharacter):
        lb = label(a)
        for pid, n in NAMES.items():
            if n in lb:
                res[pid] = a
    return res


def seats(ctx):
    return {str(s.get_editor_property('SeatId')): s for s in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.PassengerSeat)}


def _f(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def state(tag=""):
    lines = ["STATE %s" % tag]
    for name, p in sorted(d.pcs().items()):
        lines.append(" world of %s:" % name)
        for pid, a in sorted(pax(p).items()):
            par = a.get_attach_parent_actor()
            v = a.get_velocity()
            mesh = a.get_editor_property('Mesh')
            lines.append("  %s at %s vel %.0f yaw %.0f attached %s hidden %s coll %s label [%s] meshrot %s" % (
                pid, _f(a.get_actor_location()), math.hypot(v.x, v.y), a.get_actor_rotation().yaw,
                par.get_actor_label() if par else None, a.get_editor_property('hidden'), a.get_actor_enable_collision(), label(a),
                str(mesh.get_editor_property('relative_rotation')) if mesh else None))
        for ch in unreal.GameplayStatics.get_all_actors_of_class(p, unreal.Character):
            if isinstance(ch, unreal.PassengerCharacter):
                continue
            cm = ch.get_editor_property("character_movement")
            v = ch.get_velocity()
            lines.append("  crew %s at %s vel %.0f max %.0f" % (ch.get_name(), _f(ch.get_actor_location()), math.hypot(v.x, v.y), cm.get_editor_property("max_walk_speed")))
    log("\n".join(lines))


def pos(name, pid):
    a = pax(d.pc(name)).get(pid)
    return a.get_actor_location() if a else None


def face(name, pid, dist=110.0, side=None):
    """Server-teleport crew member `name` to stand dist cm from passenger pid (on the aisle side / toward the hold
    centre line, or along `side` (dx, dy)), then aim at the passenger's chest (kept aimed)."""
    a = pax(d.pc('server'))[pid]
    l = a.get_actor_location()
    if side is None:
        dx, dy = (-l.x, 0.0) if abs(l.x) > 20 else (0.0, 1.0 if l.y < -400 else -1.0)
        if abs(dx) < 1 and abs(dy) < 1:
            dx, dy = 0.0, 1.0
    else:
        dx, dy = side
    n = max(math.hypot(dx, dy), 1e-3)
    x, y = l.x + dx / n * dist, l.y + dy / n * dist
    d.teleport(name, x, y, math.degrees(math.atan2(-dy, -dx)))
    log("%s faces %s at %s from (%.0f, %.0f)" % (name, pid, _f(l), x, y))


def aim(name, pid, dz=20.0):
    a = pax(d.pc(name))[pid]
    l = a.get_actor_location()
    d.look_at(name, (l.x, l.y, l.z + dz), keep=False)


_tr = {}
_h = [None]


def track(ids=('P-01', 'P-02', 'P-03', 'P-04'), seconds=6.0, period=0.25, tag='track'):
    """Sample server vs client positions; log per id the max gap, the path extremes and the final spots."""
    _tr.clear()
    _tr.update(dict(ids=ids, until=time.time() + seconds, period=period, next=0.0, tag=tag, data={i: [] for i in ids}))
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)
    log("TRACK %s start %s for %.1fs" % (tag, ids, seconds))


def _tick(dt):
    if not _tr:
        return
    now = time.time()
    if now < _tr['next']:
        return
    _tr['next'] = now + _tr['period']
    try:
        sp, cp = pax(d.pc('server')), pax(d.pc('client'))
    except Exception:
        return
    for i in _tr['ids']:
        s, c = sp.get(i), cp.get(i)
        if s and c:
            ls, lc = s.get_actor_location(), c.get_actor_location()
            _tr['data'][i].append((ls, lc, (ls - lc).length()))
    if now >= _tr['until']:
        lines = ["TRACK %s done" % _tr['tag']]
        for i, rows in _tr['data'].items():
            if not rows:
                lines.append("  %s: no samples" % i); continue
            gaps = [r[2] for r in rows]
            xs = [r[0].x for r in rows]; ys = [r[0].y for r in rows]; zs = [r[0].z for r in rows]
            lines.append("  %s: n %d maxgap %.0f finalgap %.0f | server x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f | final S %s C %s" % (
                i, len(rows), max(gaps), gaps[-1], min(xs), max(xs), min(ys), max(ys), min(zs), max(zs), _f(rows[-1][0]), _f(rows[-1][1])))
        log("\n".join(lines))
        _tr.clear()


def place(pid, x, y, z=125.0, yaw=-90.0):
    """Server: teleport a standing passenger (debug, like PaxStand then a move)."""
    a = pax(d.pc('server'))[pid]
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw), False, True)
    log("placed %s at (%.0f, %.0f, %.0f)" % (pid, x, y, z))


def fees(tag=''):
    """Log the fee ledger lines on both machines."""
    lines = ['FEES %s' % tag]
    for name, p in sorted(d.pcs().items()):
        gs = unreal.GameplayStatics.get_game_state(p)
        md = gs.get_component_by_class(unreal.MissionDirectorComponent)
        try:
            led = md.get_fee_ledger()
        except Exception as e:
            led = None; lines.append(' %s: %s' % (name, e))
        if led is not None:
            try:
                for e in led.get_editor_property('entries'):
                    lines.append(' %s: %s %s %s' % (name, e.get_editor_property('amount'), str(e.get_editor_property('category')).split('.')[-1].split(':')[0], e.get_editor_property('reason')))
            except Exception as ex:
                lines.append(' %s: ledger %s (%s)' % (name, led, ex))
    log('\n'.join(lines))


def navpaths(tag, pairs):
    """Server world: log nav path results for ((x,y,z),(x,y,z)) pairs."""
    w = d.pc('server').get_world()
    lines = ['NAVPATHS %s' % tag]
    for a, b in pairs:
        p = unreal.NavigationSystemV1.find_path_to_location_synchronously(w, unreal.Vector(*a), unreal.Vector(*b))
        if p is None:
            lines.append('  %s -> %s : NO PATH' % (a, b)); continue
        pts = p.get_editor_property('path_points')
        lines.append('  %s -> %s : %d pts len %.0f partial %s' % (a, b, len(pts), p.get_path_length(), p.is_partial()))
    log('\n'.join(lines))


_bt = {}


def bags(ctx):
    out = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.Actor):
        if a.get_class().get_name().startswith('BP_Bag_'):
            out[a.get_actor_label().split('_')[1]] = a
    return out


def bag_place(kind, x, y, z=60.0):
    a = bags(d.pc('server'))[kind]
    a.set_actor_location(unreal.Vector(x, y, z), False, True)
    log('bag %s placed at (%.0f, %.0f, %.0f)' % (kind, x, y, z))


def bagtrack(seconds=10.0, period=0.05, tag=''):
    """Server: log each bag's peak speed (cm/s) over the window."""
    ctx = d.pc('server')
    st = {'t': 0.0, 'peak': {}, 'start': {k: v.get_actor_location() for k, v in bags(ctx).items()}}

    def tick(dt):
        st['t'] += dt
        for k, a in bags(ctx).items():
            s = a.get_velocity().length()
            if s > st['peak'].get(k, (0, None))[0]:
                st['peak'][k] = (s, a.get_actor_location())
        if st['t'] >= seconds:
            unreal.unregister_slate_post_tick_callback(st['h'])
            lines = ['BAGTRACK %s' % tag]
            for k, a in bags(ctx).items():
                p = st['peak'].get(k, (0, None))
                moved = (a.get_actor_location() - st['start'][k]).length()
                l = a.get_actor_location(); lines.append('  %s: peak %.0f cm/s, moved %.0f cm, now (%.0f, %.0f, %.0f)' % (k, p[0], moved, l.x, l.y, l.z))
            log('\n'.join(lines))
    st['h'] = unreal.register_slate_post_tick_callback(tick)
    log('BAGTRACK %s start' % tag)


def looks(tag=''):
    """Both worlds: each passenger's body material(s) and hat mesh; each seat's belt mesh visibility; the sign's lamp."""
    lines = ['LOOKS %s' % tag]
    for name, p in sorted(d.pcs().items()):
        for pid, a in sorted(pax(p).items()):
            m = a.get_editor_property('Mesh')
            mats = sorted(set(mm.get_name() if mm else 'None' for mm in m.get_materials()))
            h = a.get_editor_property('HatMesh')
            hs = h.get_editor_property('static_mesh') if h else None
            lines.append(' %s %s body %s hat %s' % (name, pid, mats, hs.get_name() if hs else None))
        bl = []
        for sid, s in sorted(seats(p).items()):
            o = s.get_editor_property('BeltOpenMesh'); b = s.get_editor_property('BeltBuckledMesh')
            bl.append('%s:%s' % (sid, 'BUCKLED' if b.is_visible() and not o.is_visible() else ('open' if o.is_visible() and not b.is_visible() else 'o%d/b%d' % (o.is_visible(), b.is_visible()))))
        lines.append(' %s belts %s' % (name, ' '.join(bl)))
        for sg in unreal.GameplayStatics.get_all_actors_of_class(p, unreal.SeatBeltSign):
            lines.append(' %s sign lamp %s' % (name, 'LIT' if sg.get_editor_property('LampMesh').is_visible() else 'off'))
    log('\n'.join(lines))
