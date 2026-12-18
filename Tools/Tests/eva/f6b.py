# F6b outside-job test helpers (Docs/EVA_Plan.md "The outside jobs (F6b)"). Loaded by Tools/Tests/eva/f6b_lib.sh into the
# PIE bridge's Python. Zone labels are the level's zone actors (DZ_*); job points come from their OuterJob.
import math
import sys
import unreal
sys.path.insert(0, 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout')
import cargo_driver as d
import pf_driver as p
import usetrace as u

ZL = {'Nose': 'DZ_Nose', 'CabinPort': 'DZ_CabinPort', 'CabinStarboard': 'DZ_CabinStarboard', 'CargoHold': 'DZ_Hold',
      'EngineBay': 'DZ_EngineBay', 'ThrusterLeft': 'DZ_ThrusterLeft', 'ThrusterRight': 'DZ_ThrusterRight',
      'Antenna': 'DZ_Antenna'}


def log(m):
    unreal.log('[F6B] ' + m)


def _v(v):
    return '(%.0f,%.0f,%.0f)' % (v.x, v.y, v.z)


def job(zone, who='server'):
    """The zone's outside job point (world transform): +X out of the hull."""
    return p.actor(d.pc(who), ZL[zone]).get_outer_job_world_transform()


def at_job(zone, out=90.0, up=0.0, side=0.0, who='server'):
    """A point out cm off the job point along its +X, up along its +Z, side along its +Y."""
    t = job(zone, who)
    r = t.rotation.rotator()
    f, z, y = r.get_forward_vector(), r.get_up_vector(), r.get_right_vector()
    o = t.translation
    return unreal.Vector(o.x + f.x * out + z.x * up + y.x * side, o.y + f.y * out + z.y * up + y.y * side,
                         o.z + f.z * out + z.z * up + y.z * side)


def stand(who, zone, out=90.0, up=0.0, side=0.0, look=(0.0, 0.0, 0.0)):
    """Float who with the eye out cm in front of the job point (put still), looking at the job point (+look offsets
    out/up/side)."""
    e = at_job(zone, out, up, side)
    pw = d.server_pawn(who)
    eye = pw.get_editor_property('base_eye_height') if pw else 64.0
    u.put_still(who, e.x, e.y, e.z - eye)
    tgt = at_job(zone, look[0], look[1], look[2])
    d.look_at(who, (tgt.x, tgt.y, tgt.z), keep=True)
    log('%s stands at the %s job: eye %s, job %s' % (who, zone, _v(e), _v(job(zone).translation)))


def look(who, zone, out=0.0, up=0.0, side=0.0):
    tgt = at_job(zone, out, up, side)
    d.look_at(who, (tgt.x, tgt.y, tgt.z), keep=True)


def held(who):
    """The actor in who's hands (server world), from the pawn's Grabber (RepairTool has no Python holder getter)."""
    pw = d.server_pawn(who)
    try:
        g = pw.get_editor_property('Grabber')
        h = g.get_held_grabbable() if g else None
        return h.get_owner() if h else None
    except Exception:
        return None


def tools(cls_part, who='server'):
    return [a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.RepairTool)
            if cls_part in a.get_class().get_name()]


def toolpos(cls_part, tag=''):
    """Where every tool of a class is on both machines (the lanyard dangle and the drift)."""
    for who in ('server', 'client'):
        for t in tools(cls_part, who):
            try:
                hp = t.get_holder_pawn()
            except Exception:
                hp = None
            log('TOOL %s %s %s %s at %s v %.0f holder %s' % (tag, who, t.get_class().get_name(), t.get_name(),
                _v(t.get_actor_location()), t.get_velocity().length(), hp.get_name() if hp else None))


def dist(a, b):
    return ((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2) ** 0.5


_trk = {'h': None, 'until': 0.0, 'next': 0.0, 'every': 0.25, 'what': None, 'tag': '', 'n': 0}


def track(what, secs=6.0, every=0.25, tag='T'):
    """Log a function's value on a slate tick (what: a zero-argument function returning a string)."""
    import time
    _trk.update(until=time.time() + secs, next=0.0, every=every, what=what, tag=tag, n=0)
    if _trk['h'] is None:
        _trk['h'] = unreal.register_slate_post_tick_callback(_ttick)


def _ttick(dt):
    import time
    now = time.time()
    if _trk['what'] is None or now > _trk['until']:
        _trk['what'] = None
        return
    if now >= _trk['next']:
        _trk['next'] = now + _trk['every']
        _trk['n'] += 1
        try:
            log('TRK %s %d %s' % (_trk['tag'], _trk['n'], _trk['what']()))
        except Exception as e:
            log('TRK %s error %s' % (_trk['tag'], e))
            _trk['what'] = None


def toolpair(cls_part):
    """'server pos | client pos | gap' for the first tool of a class."""
    s, c = tools(cls_part, 'server'), tools(cls_part, 'client')
    if not s or not c:
        return 'missing'
    a, b = s[0].get_actor_location(), c[0].get_actor_location()
    return 'srv %s cli %s gap %.1f' % (_v(a), _v(b), dist(a, b))


def actpair(label_or_cls):
    """Same for an actor class name (e.g. EvaAntennaDish)."""
    def first(who):
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
            if a.get_class().get_name().startswith(label_or_cls):
                return a
    s, c = first('server'), first('client')
    if not s or not c:
        return 'missing'
    a, b = s.get_actor_location(), c.get_actor_location()
    return 'srv %s cli %s gap %.1f v %.0f' % (_v(a), _v(b), dist(a, b), s.get_velocity().length())


def pod_tip(side='Port'):
    """The pod tip's world pitch/roll on both machines (the bend)."""
    r = []
    for who in ('server', 'client'):
        pod = p.actor(d.pc(who), 'EVA_Pod_' + side)
        tip = [c for c in pod.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'Tip']
        if tip:
            rr = tip[0].get_editor_property('relative_rotation')
            r.append('%s tip rel P %.1f Y %.1f R %.1f' % (who, rr.pitch, rr.yaw, rr.roll))
    return ' | '.join(r)


def plate_state(zone='CabinPort'):
    """The hull plate nearest the zone's job point on each machine: distance, the angle of its +X to the job's +X (out of
    the hull), speed, spin (deg/s)."""
    j = job(zone)
    jf = j.rotation.rotator().get_forward_vector()
    r = []
    for who in ('server', 'client'):
        best = None
        for t in tools('HullPlate', who):
            dd = dist(t.get_actor_location(), j.translation)
            if best is None or dd < best[0]:
                best = (dd, t)
        if best is None:
            r.append('%s none' % who)
            continue
        t = best[1]
        f = t.get_actor_forward_vector()
        ang = __import__('math').degrees(__import__('math').acos(max(-1.0, min(1.0, f.x * jf.x + f.y * jf.y + f.z * jf.z))))
        try:
            prim = t.get_components_by_class(unreal.PrimitiveComponent)[0]
            spin = prim.get_physics_angular_velocity_in_degrees().length()
        except Exception:
            spin = -1
        r.append('%s %s d %.0f ang %.0f v %.0f spin %.0f' % (who, t.get_name(), best[0], ang, t.get_velocity().length(), spin))
    return ' | '.join(r)


def go_plate(zone='CabinPort', secs=6.0, every=0.25, tag='P'):
    track(lambda: plate_state(zone), secs, every, tag)


def junk(who='server'):
    """The nose zone's junk pieces: {name: (ScrapePoint world transform, visible)}."""
    z = p.actor(d.pc(who), 'DZ_Nose')
    r = {}
    for c in z.get_components_by_class(unreal.StaticMeshComponent):
        m = c.get_editor_property('static_mesh')
        if m and 'Junk' in m.get_name():
            t = c.get_socket_transform('ScrapePoint') if c.does_socket_exist('ScrapePoint') else c.get_component_transform()
            r[m.get_name()] = (t, c.is_visible())
    return r


def junk_line():
    out = []
    for who in ('server', 'client'):
        out.append(who + ' ' + ', '.join('%s %s %s' % (k[8:], _v(t.translation), 'shown' if vis else 'hidden')
                                         for k, (t, vis) in sorted(junk(who).items())))
    return ' | '.join(out)



def at_junk(name, out=90.0, up=0.0):
    """The piece's scrape point, and a point out cm off it along the nose job's +X (out of the glass)."""
    o = junk()['SM_Zone_Junk_' + name][0].translation
    r = job('Nose').rotation.rotator()
    f, z = r.get_forward_vector(), r.get_up_vector()
    return o, unreal.Vector(o.x + f.x * out + z.x * up, o.y + f.y * out + z.y * up, o.z + f.z * out + z.z * up)


def stand_junk(who, name, out=90.0, up=0.0):
    o, e = at_junk(name, out, up)
    pw = d.server_pawn(who)
    eye = pw.get_editor_property('base_eye_height') if pw else 64.0
    u.put_still(who, e.x, e.y, e.z - eye)
    d.look_at(who, (o.x, o.y, o.z), keep=True)
    log('%s stands at the %s junk: eye %s, scrape point %s' % (who, name, _v(e), _v(o)))


def look_junk(who, name):
    o = at_junk(name, 0)[0]
    d.look_at(who, (o.x, o.y, o.z), keep=True)


def tumblers():
    out = []
    for who in ('server', 'client'):
        a = unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.EvaJunkTumbler)
        out.append('%s %d: ' % (who, len(a)) + ', '.join('%s %s v %.0f' % (t.get_name(), _v(t.get_actor_location()), t.get_velocity().length()) for t in a))
    return ' | '.join(out)


def widen_nose_box(y=125.0):
    """Runtime only (both worlds): the nose job point's Use box half-width along the glass (its local Y = world X), so
    the tray at X -58 is inside it. The level fix is DZ_Nose OuterUseExtent in layout_place.py."""
    for who in ('server', 'client'):
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.EvaOuterJobPoint):
            if abs(a.get_actor_location().y + 2636) < 40:
                b = a.get_components_by_class(unreal.BoxComponent)[0]
                e = b.get_unscaled_box_extent()
                b.set_box_extent(unreal.Vector(e.x, y, e.z))
                log('%s nose Use box %s -> %s' % (who, _v(e), _v(b.get_unscaled_box_extent())))


def dish():
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Actor):
        if a.get_class().get_name().startswith('EvaAntennaDish'):
            return a


def dish_line():
    """Dish: distance from the mast seat and from the mount's CablePoint (server), the sideways offset off the mast line
    (the swing), speed, and the server/client gap."""
    s = job('Antenna').translation
    a = dish().get_actor_location()
    cp = s
    try:
        m = p.actor(d.pc('server'), 'EVA_AntennaMount')
        h = m.get_components_by_class(unreal.HoseTetherComponent)[0]
        cp = h.get_world_location()
    except Exception:
        pass
    return 'seat-dist %.0f cable-pt-dist %.0f side (%+.0f,%+.0f) | %s' % (dist(a, s), dist(a, cp), a.x - s.x, a.y - s.y,
                                                                    actpair('EvaAntennaDish'))


def float_near(who, target, dist_cm=100.0, up=40.0):
    """Float who dist_cm off target (a world point) on the side away from the ship's centre line, looking at it."""
    t = unreal.Vector(target.x, target.y, target.z)
    side = -1.0 if t.x < 0 else 1.0
    e = unreal.Vector(t.x + side * dist_cm * 0.8, t.y, t.z + up)
    pw = d.server_pawn(who)
    u.put_still(who, e.x, e.y, e.z - pw.get_editor_property('base_eye_height'))
    d.look_at(who, (t.x, t.y, t.z), keep=True)
    log('%s floats by %s: eye %s' % (who, _v(t), _v(e)))


def tool_line(cls_part, who='client'):
    """The first tool of a class: distance from who's pawn, speed, held."""
    t = tools(cls_part, 'server')[0]
    pw = d.server_pawn(who)
    return '%s d-pawn %.0f v %.0f held %s | %s' % (t.get_name(), dist(t.get_actor_location(), pw.get_actor_location()),
                                                  t.get_velocity().length(), t.is_held(), toolpair(cls_part))


_perf = {}


def perf(secs=8.0, tag='PERF'):
    """Frame dt (slate ticks) for secs, then one line: avg / p95 / max ms and the simulating body count (server world)."""
    import time
    _perf.clear()
    _perf.update(dict(t1=time.time() + secs, dts=[], tag=tag))
    if 'h' not in _perf_h:
        _perf_h['h'] = unreal.register_slate_post_tick_callback(_ptick)


_perf_h = {}


def _ptick(dt):
    import time
    if not _perf:
        return
    _perf['dts'].append(dt)
    if time.time() < _perf['t1']:
        return
    a = sorted(_perf['dts'])
    n = 0
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Actor):
        for pc in c.get_components_by_class(unreal.PrimitiveComponent):
            try:
                if pc.is_simulating_physics():
                    n += 1
            except Exception:
                pass
    outside = sum(1 for w in ('server', 'client') if 'float' in str(d.server_pawn(w).get_movement_component().movement_mode).lower() or True)
    log('%s frame dt avg %.1f ms p95 %.1f max %.1f (%d frames), simulating bodies %d' % (
        _perf['tag'], 1000 * sum(a) / max(len(a), 1), 1000 * a[int(len(a) * 0.95)], 1000 * a[-1], len(a), n))
    _perf.clear()


def aim_report(who='client', reach=200.0):
    """Log what who's camera ray hits (Visibility, multi) within reach: actor/component, distance."""
    pc = d.pc(who)
    cm = pc.player_camera_manager
    eye = cm.get_camera_location()
    f = cm.get_camera_rotation().get_forward_vector()
    hits = unreal.SystemLibrary.line_trace_multi(pc, eye, eye + f * reach, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True,
                                                 [pc.get_controlled_pawn()], unreal.DrawDebugTrace.NONE, True) or []
    parts = []
    for h in hits:
        t = h.to_tuple()
        parts.append('%s/%s %.0f%s' % (t[9].get_name() if t[9] else None, t[10].get_name() if t[10] else None,
                                       (t[4] - eye).length(), ' BLOCK' if t[0] else ''))
    log('AIM %s eye %s: %s' % (who, _v(eye), '; '.join(parts) or 'nothing'))


def dish_centre():
    """The dish bowl's bounds centre (its pivot is at the mast stem, about 35 cm off the bowl)."""
    return dish().get_actor_bounds(False)[0]


def dish_seat_line():
    """The held dish against its seat cone: distance (actor origin to seat), up angle off the seat +Z, held, secured."""
    s = job('Antenna')
    a = dish()
    dd = dist(a.get_actor_location(), s.translation)
    up = a.get_actor_up_vector()
    sz = s.rotation.rotator().get_forward_vector()  # the job +X: out of the hull, the seat +Z
    ang = math.degrees(math.acos(max(-1.0, min(1.0, up.x * sz.x + up.y * sz.y + up.z * sz.z))))
    return 'seat-dist %.0f up-off %.0f deg | %s' % (dd, ang, actpair('EvaAntennaDish'))


def dish_nudge(who='client', gain=1.0):
    """One step of lining the held dish up: move the holder by the dish-to-seat offset (gain of it); log the result."""
    s = job('Antenna').translation
    a = dish().get_actor_location()
    pw = d.server_pawn(who)
    l = pw.get_actor_location()
    u.put_still(who, l.x + (s.x - a.x) * gain, l.y + (s.y - a.y) * gain, l.z + (s.z - a.z) * gain)
    log('DISHNUDGE ' + dish_seat_line())


def _t(v):
    """A Vector as an (x, y, z) tuple (d.look_at)."""
    return (v.x, v.y, v.z)


def near_tool_centre(cls_part, who='client'):
    """Bounds centre of who's own copy of the nearest tool of a class (what who's grab ray sees)."""
    pc = d.pc(who)
    pl = pc.get_controlled_pawn().get_actor_location()
    t = min(tools(cls_part, who), key=lambda a: dist(a.get_actor_location(), pl))
    return t.get_actor_bounds(False)[0]


def look_tool(cls_part, who='client', lead=0.3):
    """Point who's view at who's own copy of the nearest tool, led by its velocity for lead seconds."""
    pc = d.pc(who)
    pl = pc.get_controlled_pawn().get_actor_location()
    t = min(tools(cls_part, who), key=lambda a: dist(a.get_actor_location(), pl))
    c = t.get_actor_bounds(False)[0]
    v = t.get_velocity()
    d.look_at(who, (c.x + v.x * lead, c.y + v.y * lead, c.z + v.z * lead), keep=True)


class _LivePoint(list):
    """A point d.look_at(keep=True) re-reads every frame (cargo_driver unpacks list targets)."""
    def __init__(self, fn):
        super().__init__([0.0, 0.0, 0.0])
        self.fn = fn

    def __iter__(self):
        c = self.fn()
        return iter((c.x, c.y, c.z))


def follow_tool(cls_part, who='client'):
    """Keep who's view on who's own copy of the nearest tool of a class, every frame (a dangling lanyard tool)."""
    pc = d.pc(who)

    def centre():
        pl = pc.get_controlled_pawn().get_actor_location()
        return min(tools(cls_part, who), key=lambda a: dist(a.get_actor_location(), pl)).get_actor_bounds(False)[0]
    d.look_at(who, _LivePoint(centre), keep=True)


def plate_gap(zone='CabinStarboard', who='server'):
    """The held or seated hull plate nearest the zone's job point (who's world): its gap to the hull straight behind it
    (traced along the job's -X), its offset off the job point, the angle of its +X to the job +X, and whether it is held."""
    j = job(zone, who)
    jf = j.rotation.rotator().get_forward_vector()
    pc = d.pc(who)
    t = min(tools('HullPlate', who), key=lambda a: dist(a.get_actor_location(), j.translation))
    c = t.get_actor_bounds(False)[0]
    ign = [t] + [p.get_controlled_pawn() for p in (d.pc('server'), d.pc('client')) if p.get_world() == pc.get_world()]
    h = unreal.SystemLibrary.line_trace_single(pc, c, c - jf * 150.0, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ign,
                                               unreal.DrawDebugTrace.NONE, True)
    tt = h.to_tuple() if h else None
    gap = '%.0f to %s' % (dist(tt[4], c), tt[9].get_name() if tt[9] else '?') if tt and tt[0] else 'none in 150'
    f = t.get_actor_forward_vector()
    ang = math.degrees(math.acos(max(-1.0, min(1.0, f.x * jf.x + f.y * jf.y + f.z * jf.z))))
    off = c - j.translation
    held = False
    try:
        held = t.get_holder_pawn() is not None
    except Exception:
        pass
    return '%s gap %s | off-job %.0f (out %.0f) | ang %.0f | held %s' % (t.get_name(), gap, off.length(),
                                                                       off.x * jf.x + off.y * jf.y + off.z * jf.z, ang, held)


def flip_plate(zone='CabinPort'):
    """Server: turn the plate nearest the zone's job point back to front (180 deg about world Z), as a jammed hand-over."""
    j = job(zone)
    t = min(tools('HullPlate', 'server'), key=lambda a: dist(a.get_actor_location(), j.translation))
    r = t.get_actor_rotation()
    t.set_actor_rotation(unreal.Rotator(roll=r.roll, pitch=r.pitch, yaw=r.yaw + 180.0), True)
    log('FLIP %s yaw %.0f -> %.0f' % (t.get_name(), r.yaw, r.yaw + 180.0))


def pod_tip_world(side='Port'):
    """The pod tip's bounds centre on both machines, and its relative rotation (server): for the droop (Z) and the turn
    away from the hull (|X| grows: the pods hang at X -245 / +245)."""
    r = []
    for who in ('server', 'client'):
        pod = p.actor(d.pc(who), 'EVA_Pod_' + side)
        tip = [c for c in pod.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'Tip'][0]
        o, e, rad = unreal.SystemLibrary.get_component_bounds(tip)
        rr = tip.get_editor_property('relative_rotation')
        r.append('%s tip %s rel P %.1f Y %.1f R %.1f' % (who, _v(o), rr.pitch, rr.yaw, rr.roll))
    return ' | '.join(r)


def look_pod(who, side='Port'):
    """Point who's view at the pod tip's bounds centre (the pod body, not the job point)."""
    pod = p.actor(d.pc(who), 'EVA_Pod_' + side)
    tip = [c for c in pod.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'Tip'][0]
    o = unreal.SystemLibrary.get_component_bounds(tip)[0]
    d.look_at(who, (o.x, o.y, o.z), keep=True)


def put_tool(cls_part, point, who='client'):
    """Server: move who's nearest tool of a class to a world point and stop it (a dangling lanyard tool into a job box)."""
    pl = d.server_pawn(who).get_actor_location()
    t = min(tools(cls_part, 'server'), key=lambda a: dist(a.get_actor_location(), pl))
    t.set_actor_location(point, False, True)
    for c in t.get_components_by_class(unreal.PrimitiveComponent):
        try:
            c.set_physics_linear_velocity(unreal.Vector(0, 0, 0))
            c.set_physics_angular_velocity_in_degrees(unreal.Vector(0, 0, 0))
        except Exception:
            pass
    log('PUT %s at %s (%.0f cm from %s)' % (t.get_name(), _v(point), dist(point, pl), who))


def handle_point(zone='CabinStarboard', who='client', side=1):
    """World point of a hull plate's handle (local (8.5, +-30, 0), side +1/-1), for the plate nearest the zone's job."""
    j = job(zone, who)
    t = min(tools('HullPlate', who), key=lambda a: dist(a.get_actor_location(), j.translation))
    return t.get_actor_transform().transform_location(unreal.Vector(8.5, 30.0 * side, 0.0))


def look_handle(zone='CabinStarboard', who='client', side=1):
    h = handle_point(zone, who, side)
    d.look_at(who, (h.x, h.y, h.z), keep=True)
    log('%s looks at the plate handle %+d at %s' % (who, side, _v(h)))


def gun_line(who='server'):
    """The rivet gun's battery: charge / max (server copy, and who's copy)."""
    out = []
    for w in ('server', who):
        g = tools('RivetGun', w)
        out.append('%s %s' % (w, ' '.join('%s %.0f/%.0f' % (t.get_name(), t.get_editor_property('charge'), t.get_editor_property('max_charge')) for t in g) or 'none'))
    return ' | '.join(out)
