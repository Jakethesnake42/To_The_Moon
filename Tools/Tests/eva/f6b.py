# F6b outside-job test helpers (Docs/EVA_Plan.md "The outside jobs (F6b)"). Loaded by Tools/Tests/eva/f6b_lib.sh into the
# PIE bridge's Python. Zone labels are the level's zone actors (DZ_*); job points come from their OuterJob.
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
    """The tool in who's hand (server world)."""
    pw = d.server_pawn(who)
    for t in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.RepairTool):
        try:
            if t.get_holder_pawn() == pw:
                return t
        except Exception:
            pass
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
    """Dish: distance from the mast seat (server), speed, and the server/client gap."""
    s = job('Antenna').translation
    return 'seat-dist %.0f | %s' % (dist(dish().get_actor_location(), s), actpair('EvaAntennaDish'))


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
