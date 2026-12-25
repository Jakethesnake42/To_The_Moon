"""F6e-2 PIE helpers (import after cargo_driver as d and f6e): the Use trace the way the controller runs it (camera view,
Visibility, 250 cm), the valve's box, the client's actor location every frame (first-hit trace)."""
import unreal
import cargo_driver as d

def log(s):
    unreal.log('[F6E2] ' + s)

def valve(who='server'):
    w = d.pawn(who).get_world()
    vs = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.load_class(None, '/Script/ToTheMoon.EvaJetTopUpValve'))
    return vs[0] if vs else None

def use_trace(who='client', tag=''):
    pc = d.pc(who)
    cam = pc.player_camera_manager
    loc, rot = cam.get_camera_location(), cam.get_camera_rotation()
    end = loc + unreal.MathLibrary.get_forward_vector(rot) * 250.0
    hit = unreal.SystemLibrary.line_trace_single(d.pawn(who), loc, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False,
                                                 [d.pawn(who)], unreal.DrawDebugTrace.NONE, True)
    v = valve(who)
    o, e = (v.get_actor_bounds(False) if v else (None, None))
    if hit:
        t = hit.to_tuple()
        a, c, dist = t[9], t[10], t[3]
        log('%s USE TRACE %s: hit %s / %s at %.0f cm | valve box origin %s extent %s' % (tag, who, a.get_name() if a else None,
            c.get_name() if c else None, dist, o, e))
    else:
        log('%s USE TRACE %s: no hit (valve at %s)' % (tag, who, v.get_actor_location() if v else None))

# --- per-frame location trace (F6e-1 first-hit issue) ---
_tr = {'h': None, 'n': 0, 'who': 'client', 'tag': '', 'left': 0}

def _tick(dt):
    if _tr['left'] <= 0:
        return
    _tr['left'] -= 1
    p, sp = d.pawn(_tr['who']), d.server_pawn(_tr['who'])
    l, s = p.get_actor_location(), sp.get_actor_location()
    t = p.get_world().get_time_seconds() if hasattr(p.get_world(), 'get_time_seconds') else unreal.GameplayStatics.get_time_seconds(p)
    log('%s FRAME %d t %.3f dt %.4f | client (%.2f, %.2f, %.2f) v %.1f | server (%.2f, %.2f, %.2f) v %.1f | gap %.2f' % (
        _tr['tag'], _tr['n'], unreal.GameplayStatics.get_time_seconds(p), dt, l.x, l.y, l.z, p.get_velocity().length(),
        s.x, s.y, s.z, sp.get_velocity().length(), (l - s).length()))
    _tr['n'] += 1
    if _tr['left'] == 0:
        log('%s FRAME END' % _tr['tag'])

def frames(tag, n=150, who='client'):
    if _tr['h'] is None:
        _tr['h'] = unreal.register_slate_post_tick_callback(_tick)
    _tr.update(n=0, who=who, tag=tag, left=n)
