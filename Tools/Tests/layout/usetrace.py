"""Use-trace probe (PIE): what the game's Use trace (Visibility, simple collision, 250 cm) would hit from a player's
current view, on their own machine. lt_usetrace(who, label): aim at the actor (first visible component bounds centre or
a named point), wait one frame via the bridge, then call probe(who)."""
import unreal, cargo_driver as d


def probe(who, tag=''):
    pc = d.pc(who); w = pc.get_world()
    loc, rot = pc.get_player_view_point()
    fwd = rot.get_forward_vector()
    pawn = pc.get_controlled_pawn()
    ign = [pawn] + [a for a in pawn.get_attached_actors()] if pawn else []
    hs = unreal.SystemLibrary.line_trace_multi(w, loc, loc + fwd * 250, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ign, unreal.DrawDebugTrace.NONE, True)
    hits = []
    for h in hs or []:
        t = h.to_tuple()
        hits.append('%s.%s@%.0f%s' % (t[9].get_actor_label() or t[9].get_name(), t[10].get_name(), t[3] * 250 if t[3] else 0, ' START-IN' if t[1] else ''))
    unreal.log('[LT] USETRACE %s %s: eye (%.0f,%.0f,%.0f) pitch %.1f yaw %.1f -> %s' % (who, tag, loc.x, loc.y, loc.z, rot.pitch, rot.yaw, hits or 'nothing'))
