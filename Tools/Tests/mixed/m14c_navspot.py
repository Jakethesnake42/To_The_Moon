# Stage 14c fix retest probe: the stand spots 98dfa89's GetShoreWalkTarget tries around a crate (90/120 cm, every 30 deg,
# nearest to P-02 first), each with: projected nav point, in a non-rack HoldVolume (eye +60), a clear world-static line
# to the crate's middle, and the nav path from P-02 (points, partial, end). Logs [NAVSPOT] lines. Usage (bridge @py):
#   import m14c_navspot; m14c_navspot.run('C-03', 8)
import math
import unreal
import cargo_driver as d
import px


def _crate(w, cid):
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.CargoCrate):
        try:
            if str(a.get_editor_property('cargo_id')) == cid:
                return a
        except Exception:
            pass
    return [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.CargoCrate) if 'Fragile' in a.get_name()][0]


def run(cid='C-03', top=8, pid='P-02'):
    pc = d.pc('server')
    w = pc.get_world()
    crate = _crate(pc, cid)
    pax = px.pax(pc)[pid]
    me = pax.get_actor_location()
    c = crate.get_actor_location()
    holds = [h for h in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.HoldVolume)]
    tw = unreal.Vector(me.x - c.x, me.y - c.y, 0)
    n = math.hypot(tw.x, tw.y) or 1.0
    tx, ty = tw.x / n, tw.y / n
    cands = []
    for r in (90.0, 120.0):
        for s in range(12):
            a = math.radians(30.0 * s)
            dx, dy = tx * math.cos(a) - ty * math.sin(a), tx * math.sin(a) + ty * math.cos(a)
            cands.append((c.x + dx * r, c.y + dy * r, r, 30 * s))
    cands.sort(key=lambda p: (p[0] - me.x) ** 2 + (p[1] - me.y) ** 2)
    unreal.log('[NAVSPOT] %s at (%.0f, %.0f), %s at (%.0f, %.0f); %d hold volumes' % (pid, me.x, me.y, cid, c.x, c.y, len(holds)))
    for (x, y, r, ang) in cands[:top]:
        p = unreal.Vector(x, y, me.z)
        inhold = []
        for h in holds:
            o, e = h.get_actor_bounds(False)
            z = c.z + 60
            inside = abs(x - o.x) <= e.x and abs(y - o.y) <= e.y and abs(z - o.z) <= e.z
            inhold.append('%s:%s' % (h.get_actor_label(), 'in' if inside else 'out'))
        hit = unreal.SystemLibrary.line_trace_single(pc, unreal.Vector(x, y, c.z + 60), unreal.Vector(c.x, c.y, c.z + 35),
                                                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [crate, pax],
                                                    unreal.DrawDebugTrace.NONE, True)
        blk = hit.to_tuple()[9].get_actor_label() if hit and hit.to_tuple()[0] and hit.to_tuple()[9] else '-'
        path = unreal.NavigationSystemV1.find_path_to_location_synchronously(pc, me, p)
        pts = list(path.path_points) if path else []
        end = pts[-1] if pts else None
        unreal.log('[NAVSPOT]  r%.0f a%d (%.0f, %.0f): hold %s, line blocked by %s, path %d pts partial %s end %s' % (
            r, ang, x, y, ','.join(inhold), blk, len(pts), path.is_partial() if path else None,
            ('(%.0f, %.0f)' % (end.x, end.y)) if end else None))
