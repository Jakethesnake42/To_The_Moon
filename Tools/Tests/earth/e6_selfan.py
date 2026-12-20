"""125-ray fan from the host's current view point over FD_HullCamSelector's bounds (5x5x5 points, +-8/8/6 cm):
what the Use (visibility) trace hits first. Run through bridge_runpy.sh while the host sits in the pilot seat."""
import unreal, cargo_driver as d, f6d
w = d.pc('server')
l, r = w.get_player_view_point()
s = f6d.selector('server')
o, ext = s.get_actor_bounds(False)
hit = {}
for dx in range(-8, 9, 4):
    for dy in range(-8, 9, 4):
        for dz in range(-6, 7, 3):
            t = unreal.Vector(o.x + dx, o.y + dy, o.z + dz)
            tt = unreal.SystemLibrary.line_trace_single(w, l, l + (t - l) * 1.5, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True).to_tuple()
            a = tt[9] if tt[0] else None
            lab = a.get_actor_label() if a else None
            hit[lab] = hit.get(lab, 0) + 1
out('SELFAN eye (%.0f,%.0f,%.0f) -> %s; selector %.0f %%' % (l.x, l.y, l.z, hit, 100.0 * hit.get('FD_HullCamSelector', 0) / 125))
