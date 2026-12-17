import unreal, cargo_driver as d
def under(who):
    pc = d.pc(who); w = pc.get_world(); pawn = pc.get_controlled_pawn(); q = pawn.get_actor_location()
    h = unreal.SystemLibrary.line_trace_single(w, q, q - unreal.Vector(0, 0, 300), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [pawn], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    near = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        l = a.get_actor_label() or a.get_name()
        if any(k in l for k in ('Crate', 'Cart', 'crate', 'cart')):
            p = a.get_actor_location()
            if abs(p.x - q.x) < 250 and abs(p.y - q.y) < 250: near.append('%s(%.0f,%.0f,%.0f)' % (l, p.x, p.y, p.z))
    unreal.log('[LT] UNDER %s at (%.0f,%.0f,%.0f): floor hit %s; nearby %s' % (who, q.x, q.y, q.z, (t[9].get_actor_label() or t[9].get_name(), t[10].get_name(), round(t[4].z)) if t and t[0] else None, near))
