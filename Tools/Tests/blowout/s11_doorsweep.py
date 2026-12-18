# Stage 11: what a pawn-sized sphere hits going out through the rear door (server PIE world, from 300 cm inside to 300 cm
# out, at chest height), every blocking hit on the Pawn channel. Run through the bridge: py "exec(open(...).read())".
import unreal
import cargo_driver as d
w = d.pc('server')
pawns = [c for c in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character)]
for z in (60, 100, 133, 180):
    hits = unreal.SystemLibrary.sphere_trace_multi_by_profile(w, unreal.Vector(0, -700, z), unreal.Vector(0, -100, z), 34.0, 'Pawn',
                                                   False, pawns, unreal.DrawDebugTrace.NONE, True)
    out = []
    for h in hits or []:
        t = h.to_tuple()
        out.append('%s.%s at y %.0f block %s' % (t[9].get_actor_label() if t[9] else '?', t[10].get_name() if t[10] else '?', t[4].y, t[0]))
    unreal.log('[S11] DOORSWEEP z %d: %s' % (z, out))
