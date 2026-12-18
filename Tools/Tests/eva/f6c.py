"""F6c (adrift and the tug) test helpers (editor-operator, PIE). Distances are from the box round the ship's grab rails
(here: the EVA_Rail_* splines' points); speeds from the pawn's movement on each machine."""
import unreal
import cargo_driver as d

_trk = {}


def log(m):
    unreal.log('[F6C] ' + m)


def rail_points(who='server'):
    w = d.pc(who).get_world()
    pts = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        if (a.get_actor_label() or a.get_name()).startswith('EVA_Rail') or 'GrabRail' in a.get_class().get_name():
            sp = a.get_component_by_class(unreal.SplineComponent)
            if sp:
                n = sp.get_number_of_spline_points()
                pts += [sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD) for i in range(n)]
            else:
                pts.append(a.get_actor_location())
    return pts


def nearest_rail_m(p, who='server'):
    pts = rail_points(who)
    return min((p - q).length() for q in pts) / 100.0 if pts else -1


def push(who, vx, vy, vz):
    """Set the floating pawn's velocity on its own machine and on the server (cm/s)."""
    for m in (who, 'server'):
        pw = d.server_pawn(who) if m == 'server' else d.pawn(who)
        mv = pw.get_movement_component()
        mv.set_editor_property('velocity', unreal.Vector(vx, vy, vz))
    log('%s pushed to (%.0f,%.0f,%.0f) cm/s' % (who, vx, vy, vz))


def where(who, tag=''):
    for m in ('server', who):
        pw = d.server_pawn(who) if m == 'server' else d.pawn(who)
        p = pw.get_actor_location(); v = pw.get_movement_component().velocity
        log('%s %s on %s: at (%.0f,%.0f,%.0f) speed %.0f cm/s (v %.0f,%.0f,%.0f) nearest rail %.1f m mode %s' % (tag, who, m, p.x, p.y, p.z,
            v.length(), v.x, v.y, v.z, nearest_rail_m(p), pw.get_movement_component().movement_mode))


def track(who='client', secs=10.0, every=0.5, tag='TRK'):
    _trk[tag] = dict(who=who, until=_now() + secs, every=every, next=0.0)
    if 'h' not in _trk:
        _trk['h'] = unreal.register_slate_post_tick_callback(_tick)


def _now():
    import time
    return time.time()


def _tick(dt):
    t = _now()
    for tag, s in list(_trk.items()):
        if tag == 'h':
            continue
        if t >= s['until']:
            log('TRACK END %s' % tag); _trk.pop(tag); continue
        if t >= s['next']:
            s['next'] = t + s['every']
            try:
                pair(tag) if s.get('pair') else where(s['who'], tag)
            except Exception as e:
                log('track %s: %s' % (tag, e))


def rails_summary(who='server'):
    w = d.pc(who).get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        sp = a.get_component_by_class(unreal.SplineComponent)
        if sp and ('Rail' in (a.get_actor_label() or a.get_name()) or 'Rail' in a.get_class().get_name()):
            n = sp.get_number_of_spline_points()
            pts = [sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD) for i in range(n)]
            log('RAIL %s %s: %s' % (a.get_actor_label() or a.get_name(), a.get_class().get_name(), ' '.join('(%.0f,%.0f,%.0f)' % (p.x, p.y, p.z) for p in pts)))


def lamp_text(who='server'):
    w = d.pc(who).get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.EvaCrewOutsideLamp):
        txt = [str(c.get_editor_property('text')) for c in a.get_components_by_class(unreal.TextRenderComponent)]
        log('LAMP on %s: %s' % (who, txt))


def pair(tag=''):
    """Rescuer (server) and towed (client) positions/speeds on both machines, and their gap."""
    out = []
    for m in ('server', 'client'):
        get = (lambda w: d.server_pawn(w)) if m == 'server' else (lambda w: d.pawn(w) if w == 'client' else host_proxy())
        try:
            a = get('server'); b = get('client')
            pa = a.get_actor_location(); pb = b.get_actor_location()
            out.append('%s: host (%.0f,%.0f,%.0f) %.0f cm/s | client (%.0f,%.0f,%.0f) %.0f cm/s | gap %.0f' % (m, pa.x, pa.y, pa.z,
                a.get_velocity().length(), pb.x, pb.y, pb.z, b.get_velocity().length(), (pa - pb).length()))
        except Exception as e:
            out.append('%s: %s' % (m, e))
    log('PAIR %s %s' % (tag, ' || '.join(out)))


def ptrack(secs=8.0, every=0.5, tag='P'):
    _trk[tag] = dict(who=None, until=_now() + secs, every=every, next=0.0, pair=True)
    if 'h' not in _trk:
        _trk['h'] = unreal.register_slate_post_tick_callback(_tick)


def host_proxy():
    """The client world's copy of the host's pawn."""
    cp = d.pawn('client')
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('client'), unreal.Character):
        if c != cp and c.get_editor_property('player_state') is not None:
            return c


def aim(rescuer, towed):
    """Point the rescuer's view at the towed one's capsule centre, as the rescuer's own machine sees it."""
    import math
    me = d.pawn(rescuer)
    other = d.server_pawn(towed) if rescuer == 'server' else host_proxy()
    eye = me.get_actor_location() + unreal.Vector(0, 0, me.get_editor_property('base_eye_height'))
    v = other.get_actor_location() - eye
    yaw = math.degrees(math.atan2(v.y, v.x)); pitch = math.degrees(math.atan2(v.z, math.hypot(v.x, v.y)))
    d.set_view(rescuer, pitch, yaw)
    log('aim %s -> %s: pitch %.1f yaw %.1f, %.0f cm' % (rescuer, towed, pitch, yaw, v.length()))


def aim_grab(rescuer, towed, hold=0.15):
    aim(rescuer, towed)
    d.key(rescuer, 'LeftMouseButton', hold)


def put_behind(rescuer, towed, cm=120.0):
    """Put towed (still) cm behind the rescuer's back, level with them (server)."""
    import usetrace as u
    me = d.server_pawn(rescuer)
    yaw = d.pc(rescuer).get_control_rotation().yaw
    f = unreal.Rotator(roll=0, pitch=0, yaw=yaw).get_forward_vector()
    p = me.get_actor_location() - f * cm
    u.put_still(towed, p.x, p.y, p.z)


def quarters_check(who, tag=''):
    """Where the pickup put who: distance from PF_CrewQuarters, what is under and around the capsule (seats, walls)."""
    w = d.pc('server').get_world()
    cq = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.TargetPoint) if 'CrewQuarters' in [str(t) for t in a.tags]]
    pw = d.server_pawn(who); p = pw.get_actor_location()
    dist = (p - cq[0].get_actor_location()).length() if cq else -1
    cap = pw.get_component_by_class(unreal.CapsuleComponent)
    r, hh = cap.get_scaled_capsule_radius(), cap.get_scaled_capsule_half_height()
    hits = unreal.SystemLibrary.capsule_overlap_actors(w, p, r - 2, hh - 2, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], None, [pw]) or []
    down = unreal.SystemLibrary.line_trace_single(w, p, p - unreal.Vector(0, 0, 300), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [pw], unreal.DrawDebugTrace.NONE, True)
    floor = down.to_tuple()[9].get_actor_label() if down and down.to_tuple()[9] else None
    log('QUARTERS %s %s at (%.0f,%.0f,%.0f) %.0f cm from PF_CrewQuarters | overlaps %s | floor %s | mode %s' % (tag, who, p.x, p.y, p.z, dist,
        [a.get_actor_label() or a.get_name() for a in hits], floor, pw.get_movement_component().movement_mode))
