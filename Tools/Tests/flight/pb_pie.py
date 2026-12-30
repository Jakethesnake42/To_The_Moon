"""Pillbox P1 two-player PIE probes (editor-operator, 27 Dec 2026). PIE bridge, cargo_driver as d.
  import pb_pie as pb
  pb.snap('tag')                 # per machine: parts shown, cap/hatch shown + cap collision, ladder mesh, bubble yaw,
                                 # barrel pitch, the seat's occupant, the collar tab; "PB <tag> <machine> ..."
  pb.watch('tag', secs)          # every frame on each machine: bubble yaw and barrel pitch; logs the biggest per-frame
                                 # step in deg/s and the 0/360 crossings ("PBW <tag> <machine> ...")
  pb.cord_point(who)             # the pull cord's Use zone centre in that machine's world
"""
import time, builtins
import unreal
import cargo_driver as d

def log(m):
    unreal.log('[PB] ' + m)

def turret(who):
    t = unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.PillboxTurret)
    return t[0] if t else None

def _comp(t, name):
    for c in t.get_components_by_class(unreal.SceneComponent):
        if c.get_name() == name:
            return c
    return None

def _mesh_actor(who, meshname):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.StaticMeshActor):
        sm = a.static_mesh_component.static_mesh
        if sm and sm.get_name() == meshname:
            return a
    return None

def cord_point(who='server'):
    t = turret(who)
    c = _comp(t, 'CordUseZone')
    return c.get_world_location()

def yaw_pitch(t):
    b = _comp(t, 'BubbleMesh')
    br = _comp(t, 'BarrelLeft')
    tr = t.get_actor_rotation().yaw
    y = (b.get_world_rotation().yaw - tr) % 360.0
    p = br.get_editor_property('relative_rotation').pitch if br else 0.0
    return y, p

def snap(tag):
    for who in sorted(d.pcs()):
        t = turret(who)
        if not t:
            log('%s %s no turret' % (tag, who)); continue
        vis = [n for n in ('CollarMesh', 'BubbleMesh', 'BarrelLeft', 'BarrelRight', 'LadderMesh', 'RepeaterBar', 'SafeLamp')
               if _comp(t, n) and _comp(t, n).is_visible()]
        cap = _mesh_actor(who, 'SM_ShipExt_PillboxCap')
        hatch = _mesh_actor(who, 'SM_Cabin_CeilingHatch')
        capv = (not cap.get_editor_property('hidden')) if cap else None
        capc = str(cap.static_mesh_component.get_collision_enabled()).split('.')[-1] if cap else None
        hv = (not hatch.get_editor_property('hidden')) if hatch else None
        lad = _comp(t, 'LadderMesh')
        ladm = lad.static_mesh.get_name() if lad and lad.static_mesh else None
        y, p = yaw_pitch(t)
        seat = None
        for s in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.PillboxGunnerSeat):
            seat = s
        occ = None
        if seat:
            for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Character):
                ps = c.get_editor_property('player_state')
                if ps and c.get_attach_parent_actor() == seat:
                    occ = ps.get_player_name()
        log('%s %s shown %s cap vis %s col %s hatch vis %s ladder %s yaw %.1f pitch %.1f seat %s attached %s' % (
            tag, who, vis, capv, capc, hv, ladm, y, p, seat.get_name() if seat else None, occ))

S = getattr(builtins, '_pbw', None) or {}
builtins._pbw = S

def _tick(dt):
    now = time.time()
    for who in S['m']:
        try:
            t = turret(who)
            y, p = yaw_pitch(t)
        except Exception:
            continue
        st = S['st'][who]
        if st['y'] is not None:
            dy = (y - st['y'] + 540.0) % 360.0 - 180.0
            if abs(y - st['y']) > 180.0:
                st['wraps'] += 1
            rate = abs(dy) / max(now - st['t'], 1e-3)
            st['max'] = max(st['max'], rate)
            st['n'] += 1
            st['big'] += 1 if abs(dy) > 10.0 else 0
            st['minp'] = min(st['minp'], p); st['maxp'] = max(st['maxp'], p)
        st['y'], st['t'] = y, now
        st['hist'].append((now, y))
        while len(st['hist']) > 2 and now - st['hist'][1][0] >= 0.1:
            st['hist'].pop(0)
        if now - st['hist'][0][0] >= 0.1:
            t0, y0 = st['hist'][0]
            st['win'] = max(st['win'], abs((y - y0 + 540.0) % 360.0 - 180.0) / (now - t0))
    if now - S['t0'] > S['secs']:
        unreal.unregister_slate_post_tick_callback(S['h']); S['h'] = None
        for who in S['m']:
            st = S['st'][who]
            log('W %s %s frames %d top %.0f deg/s (0.1 s window %.0f), steps >10 deg %d, wraps %d, pitch %.1f..%.1f, end yaw %.1f' % (
                S['tag'], who, st['n'], st['max'], st['win'], st['big'], st['wraps'], st['minp'], st['maxp'], st['y'] or -1))

def watch(tag, secs=5.0):
    if S.get('h'):
        unreal.unregister_slate_post_tick_callback(S['h'])
    S.update({'tag': tag, 'secs': secs, 't0': time.time(), 'm': sorted(d.pcs()),
              'st': {w: {'y': None, 't': 0, 'max': 0.0, 'n': 0, 'big': 0, 'wraps': 0, 'minp': 999.0, 'maxp': -999.0, 'hist': [], 'win': 0.0} for w in d.pcs()}})
    S['h'] = unreal.register_slate_post_tick_callback(_tick)

# ---- frame time (the whole PIE process: every window renders each frame) ----
F = getattr(builtins, '_pbf', None) or {}
builtins._pbf = F

def _ftick(dt):
    F['d'].append(dt)
    if time.time() - F['t0'] > F['secs']:
        unreal.unregister_slate_post_tick_callback(F['h']); F['h'] = None
        v = sorted(F['d']); n = len(v)
        log('FT %s frames %d avg %.2f ms p50 %.2f p95 %.2f max %.2f' % (F['tag'], n, 1000 * sum(v) / n, 1000 * v[n // 2], 1000 * v[int(n * 0.95)], 1000 * v[-1]))

def frametime(tag, secs=5.0):
    if F.get('h'):
        unreal.unregister_slate_post_tick_callback(F['h'])
    F.update({'tag': tag, 'secs': secs, 't0': time.time(), 'd': []})
    F['h'] = unreal.register_slate_post_tick_callback(_ftick)
