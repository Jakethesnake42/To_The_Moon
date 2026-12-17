"""Ship layout test helpers (editor-operator). Logs as "LogPython: [LT] ...". Load: @py|import sys; sys.path.insert(0, '.../layout'); import lt
  lt.lamps(tag)    both worlds: the console's DOORS & AIR lamps (REAR open, INNER sealed, HOLD vented, LOOSE) and both CYCLE
                   panels' lamp meshes, ON = the lit lens mesh
  lt.track(tag)    server: every crate, the cart, the extinguishers (location)
"""
import unreal
import cargo_driver as d


def log(m):
    unreal.log("[LT] " + m)


def _world(who):
    return d.pc(who).get_world()


def _actor(who, label):
    for a in unreal.GameplayStatics.get_all_actors_of_class(_world(who), unreal.Actor):
        if a.get_actor_label() == label:
            return a
    return None


def _mesh(c):
    m = c.static_mesh if hasattr(c, 'static_mesh') else None
    return m.get_name() if m else '-'


def lamps(tag=''):
    for who in ('server', 'client'):
        con = _actor(who, 'FD_Console')
        row = []
        for n in ('DoorLampRear', 'DoorLampInner', 'DoorLampHold', 'DoorLampLoose'):
            cs = [c for c in con.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == n] if con else []
            row.append('%s=%s' % (n[8:], _mesh(cs[0]).replace('SM_Airlock_Lens_', '') if cs else '?'))
        pan = []
        for lbl in ('EVA_CyclePanel_Hold', 'EVA_CyclePanel_Room'):
            a = _actor(who, lbl)
            if a:
                ms = sorted((c.get_name(), _mesh(c)) for c in a.get_components_by_class(unreal.StaticMeshComponent) if 'LampMesh' in c.get_name())
                pan.append('%s[%s]' % (lbl[15:], ' '.join('%s=%s' % (n[-1], m.replace('SM_Airlock_Lens_', '')) for n, m in ms)))
        log('LAMPS %s %s: console %s | %s' % (tag, who, ' '.join(row), ' '.join(pan)))


def track(tag=''):
    w = _world('server')
    cs = d.crates(d.pc('server'))
    ex = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor) if 'Extinguisher' in a.get_class().get_name()]
    f = lambda v: '(%.0f,%.0f,%.0f)' % (v.x, v.y, v.z)
    log('TRACK %s %s | %s' % (tag, ' '.join('%s%s' % (k, f(v.get_actor_location())) for k, v in sorted(cs.items())),
                              ' '.join('%s%s' % (e.get_name()[-6:], f(e.get_actor_location())) for e in ex)))


def cone_off():
    """PIE only (transient): the nose cone's convex collision fills the cockpit (Docs/Gotchas.md); let pawns, the Use
    trace and cameras through it on both machines so the cockpit can be tested until the mesh is fixed."""
    for who in ('server', 'client'):
        for a in unreal.GameplayStatics.get_all_actors_of_class(_world(who), unreal.StaticMeshActor):
            if a.get_actor_label() == 'EVA_ShipExt_NoseCone':
                c = a.static_mesh_component
                for ch in (unreal.CollisionChannel.ECC_PAWN, unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionChannel.ECC_CAMERA):
                    c.set_collision_response_to_channel(ch, unreal.CollisionResponseType.ECR_IGNORE)
                log('cone_off %s: pawn %s' % (who, c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)))


def cable(machine, walker='client', tag=''):
    """B1 evidence: on <machine>'s world, the spacewalker's tether cable instances (EvaTetherCable + EvaTetherCableNear),
    in order, and every static hull piece the line between consecutive instance centres passes through (simple collision,
    WorldStatic). Logs [LT] CABLE lines."""
    w = _world(machine)
    pawns = [p for p in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character)]
    srv = d.server_pawn(walker)
    me = None
    for p in pawns:
        if p.player_state and srv.player_state and p.player_state.get_player_name() == srv.player_state.get_player_name():
            me = p
    if not me:
        log('CABLE %s: walker not found' % machine); return
    pts, chains = [], []
    for c in me.get_components_by_class(unreal.InstancedStaticMeshComponent):
        n = c.get_instance_count()
        ch = []
        for i in range(n):
            t = c.get_instance_transform(i, True)
            pts.append((c.get_name(), t.translation)); ch.append(t.translation)
        chains.append((c.get_name(), c.is_visible(), ch))
    log('CABLE %s %s: walker at (%.0f,%.0f,%.0f), %d segment(s) in %s: %s' % (machine, tag, me.get_actor_location().x, me.get_actor_location().y, me.get_actor_location().z, len(pts),
        ['%s%s:%d' % (n, '' if v else '(hidden)', len(ch)) for n, v, ch in chains],
        ' | '.join(' '.join('(%.0f,%.0f,%.0f)' % (p.x, p.y, p.z) for p in ch) for n, v, ch in chains)))
    # crossings inside each visible chain, plus the join from one visible chain's end to the next one's start; the
    # exterior volume's PawnBlocker (a pawn-only box over the door) is not hull
    vis = [ch for n, v, ch in chains if v and ch and 'Hook' not in n]
    seq = []
    for k, ch in enumerate(vis):
        seq += list(zip(ch, ch[1:]))
        if k + 1 < len(vis):
            seq.append((ch[-1], vis[k + 1][0]))
    hits = []
    for a, b in seq:
        hs = unreal.SystemLibrary.line_trace_multi_for_objects(w, a, b, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [me], unreal.DrawDebugTrace.NONE, True)
        for h in hs or []:
            t = h.to_tuple()
            if t[10].get_name() == 'PawnBlocker':
                continue
            hits.append('%s.%s@(%.0f,%.0f,%.0f)%s' % (t[9].get_actor_label() or t[9].get_name(), t[10].get_name(), t[4].x, t[4].y, t[4].z, ' START-IN' if t[1] else ''))
    length = sum((b - a).length() for a, b in seq) / 100.0
    log('CABLE %s %s: hull crossings %d %s; drawn length %.1f m' % (machine, tag, len(hits), hits[:12], length))
