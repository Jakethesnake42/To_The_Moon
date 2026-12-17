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


def probe_seated(who, tag='', reach=250, own_label=None):
    """As the game's seated Use trace: single Visibility line, own seat (and anything attached) ignored."""
    pc = d.pc(who); w = pc.get_world()
    loc, rot = pc.get_player_view_point()
    fwd = rot.get_forward_vector()
    pawn = pc.get_controlled_pawn()
    ign = [pawn] + list(pawn.get_attached_actors()) if pawn else []
    seats = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor) if 'pilotseat' in a.get_class().get_name().lower()]
    own = None
    for s in seats:
        try:
            if s.get_seated_pawn() == pawn: own = s
        except Exception:
            pass
    if own is None and own_label:
        own = next((s for s in seats if s.get_actor_label() == own_label), None)
    if own: ign.append(own)
    hs = unreal.SystemLibrary.line_trace_multi(w, loc, loc + fwd * reach, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ign, unreal.DrawDebugTrace.NONE, True)
    hits = ['%s.%s@%.0f' % (h.to_tuple()[9].get_actor_label() or h.to_tuple()[9].get_name(), h.to_tuple()[10].get_name(), (h.to_tuple()[4] - loc).length()) for h in hs or []]
    unreal.log('[LT] USETRACE-SEATED %s %s: own seat %s, eye (%.0f,%.0f,%.0f) pitch %.1f yaw %.1f -> %s' % (who, tag, own.get_actor_label() if own else None, loc.x, loc.y, loc.z, rot.pitch, rot.yaw, hits or 'nothing'))


def scan_seated(who, own_label, target_label, tag=''):
    """From the seated eye, sweep pitch/yaw and count lines (own seat ignored) whose first hit is target_label."""
    pc = d.pc(who); w = pc.get_world()
    loc, rot = pc.get_player_view_point()
    pawn = pc.get_controlled_pawn()
    acts = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor)
    ign = [pawn] + list(pawn.get_attached_actors()) + [a for a in acts if a.get_actor_label() == own_label]
    tgt = [a for a in acts if a.get_actor_label() == target_label][0]
    o, e = tgt.get_actor_bounds(False)
    base = unreal.MathLibrary.find_look_at_rotation(loc, o)
    good, firsts = [], {}
    for dp in range(-30, 31, 3):
        for dy in range(-30, 31, 3):
            r = unreal.Rotator(roll=0, pitch=base.pitch + dp, yaw=base.yaw + dy)
            h = unreal.SystemLibrary.line_trace_single(w, loc, loc + r.get_forward_vector() * 250, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ign, unreal.DrawDebugTrace.NONE, True)
            t = h.to_tuple() if h else None
            nm = (t[9].get_actor_label() if t and t[0] else '-')
            firsts[nm] = firsts.get(nm, 0) + 1
            if nm == target_label: good.append((dp, dy))
    unreal.log('[LT] USESCAN %s %s -> %s: base pitch %.1f yaw %.1f; %d/441 lines hit it %s; first hits %s' % (who, tag, target_label, base.pitch, base.yaw, len(good), good[:12], firsts))


def bounds_centre(label):
    w = d.pc('server').get_world()
    a = [x for x in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor) if x.get_actor_label() == label][0]
    o, e = a.get_actor_bounds(False)
    unreal.log('[LT] BOUNDS %s centre (%.1f,%.1f,%.1f) ext (%.1f,%.1f,%.1f); usezone %s' % (label, o.x, o.y, o.z, e.x, e.y, e.z, a.get_component_by_class(unreal.BoxComponent).get_world_location() if a.get_component_by_class(unreal.BoxComponent) else None))
    return o


def seat_limits():
    for who in ('server', 'client'):
        pc = d.pc(who); w = pc.get_world()
        for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
            if 'pilotseat' in a.get_class().get_name().lower():
                pr = []
                for k in ('seated_look_yaw_limit_deg', 'seated_look_pitch_min_deg', 'seated_look_pitch_max_deg', 'copilot_seat'):
                    try:
                        pr.append('%s=%s' % (k, a.get_editor_property(k)))
                    except Exception:
                        pass
                unreal.log('[LT] SEAT %s %s %s yaw %.1f %s' % (who, a.get_actor_label(), a.get_class().get_name(), a.get_actor_rotation().yaw, pr))
        cm = pc.player_camera_manager
        unreal.log('[LT] CAM %s yaw min %.1f max %.1f, control yaw %.1f' % (who, cm.get_editor_property('view_yaw_min'), cm.get_editor_property('view_yaw_max'), pc.get_control_rotation().yaw))


def cone_pie():
    V = unreal.Vector
    for who in ('server', 'client'):
        w = d.pc(who).get_world()
        cone = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor) if a.get_actor_label() == 'EVA_ShipExt_NoseCone'][0]
        res = []
        for s, t in (((0, -3600, 150), (0, -2000, 150)), ((0, -2400, 700), (0, -2400, 0)), ((600, -2450, 150), (0, -2450, 150)), ((-600, -2800, 120), (0, -2800, 120))):
            # pawn-sized sweep on the Pawn channel's view: capsule trace by channel Visibility and by object WorldStatic
            h = unreal.SystemLibrary.capsule_trace_single(w, V(*s), V(*t), 34, 88, unreal.TraceTypeQuery.TRACE_TYPE_QUERY2, False, [], unreal.DrawDebugTrace.NONE, True)
            tt = h.to_tuple() if h else None
            res.append('%s->%s' % (s, (tt[9].get_actor_label(), round(tt[4].x), round(tt[4].y), round(tt[4].z)) if tt and tt[0] else None))
        inside = []
        for y in (-2300, -2400, -2500):
            hs = unreal.SystemLibrary.capsule_overlap_actors(w, V(0, y, 133), 34, 88, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], None, [])
            inside.append('%d:%s' % (y, [a.get_actor_label() for a in hs or [] if 'Nose' in a.get_actor_label()]))
        unreal.log('[LT] CONE-PIE %s camera-channel capsule sweeps %s; cockpit capsule overlaps %s; cone response pawn %s' % (who, res, inside, cone.static_mesh_component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)))


def nose_spot(out_cm=60.0):
    """World spot just outside the nose JobPoint (copilot pane hole), on the server: socket + out_cm along whichever
    socket axis direction leaves the hull (a capsule there overlaps no WorldStatic)."""
    w = d.pc('server').get_world()
    cone = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor) if a.get_actor_label() == 'EVA_ShipExt_NoseCone'][0]
    c = cone.static_mesh_component
    tf = c.get_socket_transform('JobPoint', unreal.RelativeTransformSpace.RTS_WORLD)
    loc = tf.translation; rot = tf.rotation.rotator()
    best = None
    for name, v in (('+X', rot.get_forward_vector()), ('-X', rot.get_forward_vector() * -1.0), ('+Z', rot.get_up_vector()), ('-Z', rot.get_up_vector() * -1.0)):
        p = loc + v * out_cm
        hs = unreal.SystemLibrary.capsule_overlap_actors(w, p, 34, 88, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], None, [])
        hs = [a.get_actor_label() for a in hs or [] if 'Volume' not in a.get_class().get_name()]
        unreal.log('[LT] NOSESPOT %s socket (%.0f,%.0f,%.0f) -> (%.0f,%.0f,%.0f) overlaps %s' % (name, loc.x, loc.y, loc.z, p.x, p.y, p.z, hs))
        if not hs and best is None:
            best = p
    return best


_wt = {'h': None}


def walker_track(who='client', secs=6.0, every=0.25, tag=''):
    """Log the walker's server position every `every` s for `secs` s, with any WorldStatic hull piece the step from the
    last position crosses (PF_ShipExteriorVolume's PawnBlocker skipped)."""
    import time
    pawn = d.server_pawn(who); w = pawn.get_world()
    st = {'t0': time.time(), 'next': 0.0, 'last': pawn.get_actor_location(), 'cross': 0, 'n': 0}
    def tick(dt):
        now = time.time() - st['t0']
        if now < st['next']:
            return
        st['next'] = now + every
        q = pawn.get_actor_location()
        hs = unreal.SystemLibrary.line_trace_multi_for_objects(w, st['last'], q, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [pawn], unreal.DrawDebugTrace.NONE, True)
        hx = ['%s.%s' % (h.to_tuple()[9].get_actor_label(), h.to_tuple()[10].get_name()) for h in hs or [] if h.to_tuple()[10].get_name() != 'PawnBlocker']
        st['cross'] += len(hx); st['n'] += 1
        unreal.log('[LT] WALK %s %s t=%.2f (%.0f,%.0f,%.0f) %s' % (who, tag, now, q.x, q.y, q.z, ('CROSSES %s' % hx) if hx else ''))
        st['last'] = q
        if now >= secs:
            unreal.unregister_slate_post_tick_callback(_wt['h']); _wt['h'] = None
            unreal.log('[LT] WALK %s %s done: %d samples, %d hull crossings' % (who, tag, st['n'], st['cross']))
    if _wt['h']:
        unreal.unregister_slate_post_tick_callback(_wt['h'])
    _wt['h'] = unreal.register_slate_post_tick_callback(tick)


def put_still(who, x, y, z):
    """Server put with the walker's velocity zeroed (a floating walker keeps its drift through a teleport)."""
    pawn = d.server_pawn(who)
    pawn.set_actor_location(unreal.Vector(x, y, z), False, True)
    mc = pawn.get_movement_component()
    try:
        mc.set_editor_property('velocity', unreal.Vector(0, 0, 0))
    except Exception as e:
        unreal.log('[LT] put_still velocity: %s' % e)
    unreal.log('[LT] %s put still at (%.0f, %.0f, %.0f)' % (who, x, y, z))


def nose_spot2():
    """The walker's capsule swept in toward the nose JobPoint from forward and above; returns the touching centre."""
    V = unreal.Vector
    w = d.pc('server').get_world()
    cone = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor) if a.get_actor_label() == 'EVA_ShipExt_NoseCone'][0]
    loc = cone.static_mesh_component.get_socket_location('JobPoint')
    best = None
    for off in (V(0, -250, 150), V(0, -300, 60), V(150, -200, 150)):
        start = loc + off
        h = unreal.SystemLibrary.capsule_trace_single_for_objects(w, start, loc, 34, 88, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [], unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else None
        if t and t[0] and not t[1]:
            c = t[4] if False else t[5] if False else None
            # trace end position = start + (loc - start) * time
            p = t[4]
            dist = (p - loc).length()
            unreal.log('[LT] NOSESPOT2 from %s: stops on %s at (%.0f,%.0f,%.0f), %.0f cm from the JobPoint (%.0f,%.0f,%.0f)' % (off, t[9].get_actor_label(), p.x, p.y, p.z, dist, loc.x, loc.y, loc.z))
            if best is None or dist < best[0]:
                best = (dist, p)
    return best[1] if best else None


def bagpos(tag=''):
    import px
    bs = px.bags(d.pc('server'))
    unreal.log('[LT] BAGS %s %s' % (tag, ' '.join('%s(%.0f,%.0f,%.0f)' % (k, v.get_actor_location().x, v.get_actor_location().y, v.get_actor_location().z) for k, v in sorted(bs.items()))))


def masses():
    w = d.pc('server').get_world()
    r = []
    for k, a in sorted(d.crates(d.pc('server')).items()):
        c = a.get_component_by_class(unreal.PrimitiveComponent) if hasattr(a, 'get_component_by_class') else None
        try:
            r.append('%s %.1f kg sim %s awake %s' % (k, c.get_mass(), c.is_simulating_physics(), c.is_any_rigid_body_awake()))
        except Exception as e:
            r.append('%s ?' % k)
    unreal.log('[LT] MASSES %s' % r)


def rails(names=('EVA_Rail_01', 'EVA_Rail_02', 'EVA_Rail_04', 'EVA_Rail_06')):
    w = d.pc('server').get_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        l = a.get_actor_label() or ''
        if any(l.startswith(n) for n in names):
            sp = a.get_component_by_class(unreal.SplineComponent)
            if not sp:
                unreal.log('[LT] RAIL %s no spline' % l); continue
            n = sp.get_number_of_spline_points()
            pts = [sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD) for i in range(n)]
            unreal.log('[LT] RAIL %s %d pts: %s' % (l, n, ' '.join('(%.0f,%.0f,%.0f)' % (p.x, p.y, p.z) for p in pts)))
