# Cabin refit C4: the cockpit jump seats (Docs/ShipLayout_Plan.md 19.5, 19.10), read in both PIE worlds.
#   import refit_js; refit_js.state('tag')   -> [JS] lines: pan pitch, lamp and fasten meshes, who is seated, per world
#   refit_js.pos('tag')                      -> [JS] POS lines: every crew pawn's location in the server world
import unreal
import cargo_driver as d


def log(m):
    unreal.log('[JS] ' + m)


def seats(who):
    return sorted((a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.CrewJumpSeat)),
                  key=lambda a: a.get_actor_location().x)


def _comp(a, name):
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name() == name:
            return c
    return None


def state(tag=''):
    for who in ('server', 'client'):
        try:
            ss = seats(who)
        except Exception as e:
            log('%s %s: %s' % (tag, who, e))
            continue
        for s in ss:
            pan = _comp(s, 'PanMesh')
            lamp = _comp(s, 'BeltLampMesh')
            fas = _comp(s, 'FastenMesh')
            occ = None
            try:
                occ = s.get_editor_property('seat_state').get_editor_property('pawn')
            except Exception:
                pass
            side = 'Port' if s.get_actor_location().x < 0 else 'Stbd'
            log('%s %s %s pan pitch %.0f | lamp %s | fasten %s | seated %s' % (
                tag, who, side, pan.get_relative_transform().rotation.rotator().pitch if pan else -999,
                lamp.static_mesh.get_name() if lamp and lamp.static_mesh else None,
                fas.static_mesh.get_name() if fas and fas.static_mesh else None, occ.get_name() if occ else None))


def pos(tag=''):
    host = d.pc('server')
    for c in unreal.GameplayStatics.get_all_actors_of_class(host, unreal.Character):
        ctl = c.get_controller()
        if ctl is None or 'PlayerController' not in ctl.get_class().get_name():
            continue
        l = c.get_actor_location()
        log('POS %s %s (%.1f, %.1f, %.1f) mode %s' % (tag, c.get_name()[-4:], l.x, l.y, l.z,
            c.get_movement_component().movement_mode))


_tr = {}
_h = [None]


def _crew():
    host = d.pc('server')
    res = []
    for c in unreal.GameplayStatics.get_all_actors_of_class(host, unreal.Character):
        ctl = c.get_controller()
        if ctl is not None and 'PlayerController' in ctl.get_class().get_name():
            res.append(c)
    return res


def track(secs=6.0, tag='T'):
    """Server world: each crew pawn's largest move from where it was at the start (cm), logged at the end."""
    import time
    _tr.clear()
    _tr['tag'] = tag
    _tr['until'] = time.time() + secs
    _tr['start'] = {c.get_name()[-4:]: c.get_actor_location() for c in _crew()}
    _tr['max'] = {k: 0.0 for k in _tr['start']}
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


def _tick(dt):
    import time
    if not _tr:
        return
    try:
        for c in _crew():
            k = c.get_name()[-4:]
            if k in _tr['start']:
                _tr['max'][k] = max(_tr['max'][k], (c.get_actor_location() - _tr['start'][k]).length())
    except Exception:
        pass
    if time.time() > _tr['until']:
        log('TRACK %s max move %s' % (_tr['tag'], ', '.join('%s %.0f cm' % (k, v) for k, v in sorted(_tr['max'].items()))))
        _tr.clear()


def _w(who):
    return d.pc(who).get_world()


def reels(who='server'):
    """Each reel (bulkhead tether reels and the LIFE RING reel): LineExit socket, the needle's spot and dial normal."""
    w = _w(who)
    res = []
    for cls in (unreal.EvaTetherReel, unreal.LifeRingReel):
        for r in unreal.GameplayStatics.get_all_actors_of_class(w, cls):
            body = _comp(r, 'Body')
            nd = _comp(r, 'NeedleMesh')
            le = body.get_socket_location('LineExit') if body and body.does_socket_exist('LineExit') else None
            res.append((r, le, nd.get_world_location() if nd else None, nd.get_up_vector() if nd else None))
    return res


def dial_view(who, tag=''):
    """From `who`'s camera: per reel, the angle between the view ray and the dial normal; the dial's apparent short/long
    axis ratio is |cos| of it (pass >= 0.75)."""
    import math
    pc = d.pc(who)
    cam = pc.player_camera_manager.get_camera_location()
    for r, le, nl, nu in reels(who):
        if nl is None:
            continue
        v = (cam - nl)
        dist = v.length()
        v = v / max(dist, 1e-3)
        c = abs(v.x * nu.x + v.y * nu.y + v.z * nu.z)
        log('DIAL %s %s %s: needle (%.0f,%.0f,%.0f) normal (%.2f,%.2f,%.2f) cam (%.0f,%.0f,%.0f) %.0f cm, view %.0f deg off the normal, round ratio %.2f %s' % (
            tag, who, r.get_actor_label() or r.get_name(), nl.x, nl.y, nl.z, nu.x, nu.y, nu.z, cam.x, cam.y, cam.z, dist,
            math.degrees(math.acos(min(c, 1.0))), c, 'PASS' if c >= 0.75 else 'FAIL'))


def lines(who='server', tag=''):
    """LineExit of each reel vs the nearest point of every rope / tether chain (ISM instances) in `who`'s world."""
    w = _w(who)
    chains = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            n = c.get_instance_count()
            if n and c.is_visible():
                pts = [c.get_instance_transform(i, True).translation for i in range(n)]
                chains.append(('%s.%s' % (a.get_actor_label() or a.get_name(), c.get_name()), pts))
    for r, le, nl, nu in reels(who):
        if le is None:
            continue
        best = None
        for name, pts in chains:
            for p in pts:
                dd = (p - le).length()
                if best is None or dd < best[0]:
                    best = (dd, name, p)
        log('LINE %s %s %s: LineExit (%.1f,%.1f,%.1f) nearest rope point %s' % (tag, who, r.get_actor_label() or r.get_name(), le.x, le.y, le.z,
            '%.1f cm (%s at %.1f,%.1f,%.1f)' % (best[0], best[1], best[2].x, best[2].y, best[2].z) if best else 'none'))


def cone_clear(machine='server', walker='client', tag=''):
    """The walker's tether chain vs EVA_ShipExt_NoseCone: plain crossings, and the largest sphere (5..30 cm) swept along
    every segment that still misses the cone (= the line's clearance off the cone, to 5 cm)."""
    w = _w(machine)
    srv = d.server_pawn(walker)
    me = None
    for p in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
        if p.player_state and srv.player_state and p.player_state.get_player_name() == srv.player_state.get_player_name():
            me = p
    if not me:
        log('CONE %s: no walker' % machine); return
    vis = []
    for c in me.get_components_by_class(unreal.InstancedStaticMeshComponent):
        if c.is_visible() and 'Hook' not in c.get_name() and c.get_instance_count():
            vis.append([c.get_instance_transform(i, True).translation for i in range(c.get_instance_count())])
    seq = []
    for k, ch in enumerate(vis):
        seq += list(zip(ch, ch[1:]))
        if k + 1 < len(vis):
            seq.append((ch[-1], vis[k + 1][0]))
    def hits(r):
        out_ = []
        for a, b in seq:
            if r == 0:
                hs = unreal.SystemLibrary.line_trace_multi_for_objects(w, a, b, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [me], unreal.DrawDebugTrace.NONE, True)
            else:
                hs = unreal.SystemLibrary.sphere_trace_multi_for_objects(w, a, b, r, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [me], unreal.DrawDebugTrace.NONE, True)
            for h in hs or []:
                t = h.to_tuple()
                if t[9] and t[9].get_actor_label() == 'EVA_ShipExt_NoseCone':
                    out_.append(t[4])
        return out_
    h0 = hits(0)
    clear = 0
    for r in (5, 10, 15, 20, 25, 30):
        if hits(r):
            break
        clear = r
    log('CONE %s %s: walker (%.0f,%.0f,%.0f), %d segments, %d crossing(s) of the cone %s; clearance off the cone >= %d cm (< %d)' % (
        tag, machine, me.get_actor_location().x, me.get_actor_location().y, me.get_actor_location().z, len(seq), len(h0),
        ['(%.0f,%.0f,%.0f)' % (p.x, p.y, p.z) for p in h0[:4]], clear, clear + 5))


_ct = {}


def crewtrack(walker='server', secs=6.0, period=0.25, tag='CT'):
    """Every `period` s for `secs` s: the walker's Y and speed in the server world and in the walker's own world."""
    import time
    _ct.clear()
    _ct.update(walker=walker, until=time.time() + secs, period=period, next=0.0, t0=time.time(), tag=tag)
    if _ct.get('h') is None:
        _ct['h'] = unreal.register_slate_post_tick_callback(_cttick)


def _pawn_in(machine, walker):
    srv = d.server_pawn(walker)
    for p in unreal.GameplayStatics.get_all_actors_of_class(_w(machine), unreal.Character):
        if p.player_state and srv.player_state and p.player_state.get_player_name() == srv.player_state.get_player_name():
            return p
    return None


def _cttick(dt):
    import time
    if 'until' not in _ct:
        return
    now = time.time()
    if now < _ct['next']:
        return
    _ct['next'] = now + _ct['period']
    try:
        s = []
        for m in ('server', _ct['walker']) if _ct['walker'] != 'server' else ('server',):
            p = _pawn_in(m, _ct['walker'])
            if p:
                l = p.get_actor_location(); v = p.get_velocity()
                s.append('%s (%.0f,%.0f) v %.0f' % (m, l.x, l.y, v.length()))
        log('CT %s %.2f | %s' % (_ct['tag'], now - _ct['t0'], ' | '.join(s)))
    except Exception as e:
        log('CT err %s' % e)
    if now > _ct['until']:
        _ct.pop('until', None)
