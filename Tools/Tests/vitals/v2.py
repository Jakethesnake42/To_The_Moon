# Stage 17 V2 PIE helpers (editor-operator). grab(): remember the crew pawns in both worlds by player name (they stay
# valid when a body loses its controller). sample(tag, secs): every frame, write a CSV row to Saved/Shots/Vitals2/data/
# <tag>.csv: time, the client pawn on the server (S) and on the client (C), the host on both, the client camera, the
# capsule half height, the client mesh head bone and whether the mesh simulates. stats(tag) logs the summary.
import unreal, time, os, math
import cargo_driver as d
OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2/data'
P = {}
_s = {'h': None}
def _log(s): unreal.log('[V2] ' + s)
def _crew(world_ctx):
    res = {}
    for c in unreal.GameplayStatics.get_all_actors_of_class(world_ctx, unreal.Character):
        ps = c.player_state
        if ps and c.get_component_by_class(unreal.CrewVitalsComponent):
            res[ps.get_player_name()] = c
    return res
def grab():
    s = _crew(d.pc('server')); c = _crew(d.pc('client'))
    hn = d.pc('server').player_state.get_player_name(); cn = d.pc('client').player_state.get_player_name()
    P.update(hn=hn, cn=cn, Sc=s.get(cn), Sh=s.get(hn), Cc=c.get(cn), Ch=c.get(hn))
    _log('grab host %s client %s | S %s %s | C %s %s' % (hn, cn, P['Sc'], P['Sh'], P['Cc'], P['Ch']))
def _v(a):
    if a is None: return 'nan,nan,nan'
    l = a.get_actor_location(); return '%.1f,%.1f,%.1f' % (l.x, l.y, l.z)
def _head(a):
    try:
        m = a.get_component_by_class(unreal.SkeletalMeshComponent)
        h = m.get_socket_location('head'); return '%.1f,%.1f,%.1f,%d' % (h.x, h.y, h.z, 1 if m.is_simulating_physics('pelvis') else 0)
    except Exception:
        return 'nan,nan,nan,0'
def _tick(dt):
    st = _s
    t = time.time() - st['t0']
    if t > st['secs']:
        unreal.unregister_slate_post_tick_callback(st['h']); st['h'] = None; st['f'].close()
        _log('sample %s done: %d rows' % (st['tag'], st['n'])); return
    try:
        cam = d.pc('client').player_camera_manager
        cl = cam.get_camera_location(); cr = cam.get_camera_rotation()
        hh = P['Cc'].capsule_component.get_scaled_capsule_half_height() if P['Cc'] else 0
        row = '%.4f,%s,%s,%s,%s,%.1f,%.1f,%.1f,%.2f,%.2f,%.1f,%s\n' % (t, _v(P['Sc']), _v(P['Cc']), _v(P['Sh']), _v(P['Ch']),
              cl.x, cl.y, cl.z, cr.pitch, cr.yaw, hh, _head(P['Cc']))
        st['f'].write(row); st['n'] += 1
    except Exception as e:
        st['err'] = str(e)
def sample(tag, secs):
    os.makedirs(OUT, exist_ok=True)
    if _s['h'] is not None:
        unreal.unregister_slate_post_tick_callback(_s['h']); _s['f'].close()
    f = open('%s/%s.csv' % (OUT, tag), 'w')
    f.write('t,scx,scy,scz,ccx,ccy,ccz,shx,shy,shz,chx,chy,chz,camx,camy,camz,campitch,camyaw,halfh,headx,heady,headz,sim\n')
    _s.update(tag=tag, secs=secs, t0=time.time(), f=f, n=0, h=unreal.register_slate_post_tick_callback(_tick))
    _log('sample %s for %.1f s (log line t0)' % (tag, secs))
def pos(tag=''):
    _log('POS %s client S(%s) C(%s) host S(%s) C(%s)' % (tag, _v(P['Sc']), _v(P['Cc']), _v(P['Sh']), _v(P['Ch'])))
def rack():
    for w in ('server', 'client'):
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.Actor):
            n = a.get_class().get_name()
            if 'SpareAirRack' in n or 'AirCanister' in n:
                l = a.get_actor_location(); _log('RACK %s %s (%s) at (%.0f,%.0f,%.0f)' % (w, a.get_name(), n, l.x, l.y, l.z))
def look_body(who='server', dz=-10.0):
    # aim who at the client body (its server copy), dz from the actor point
    l = P['Sc'].get_actor_location()
    d.look_at(who, (l.x, l.y, l.z + dz))
def gap(tag=''):
    a = P['Sh'].get_actor_location(); b = P['Sc'].get_actor_location()
    _log('GAP %s host-body %.0f cm (body z %.0f)' % (tag, (a - b).length(), b.z))
def cans(tag=''):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Actor):
        if 'AirCanister' in a.get_class().get_name():
            l = a.get_actor_location()
            try: e = a.is_empty()
            except Exception: e = '?'
            _log('CAN %s %s at (%.0f,%.0f,%.0f) empty %s' % (tag, a.get_name(), l.x, l.y, l.z, e))
def crew_all(tag=''):
    for n, c in _crew(d.pc('server')).items():
        l = c.get_actor_location(); _log('CREW %s %s at (%.0f,%.0f,%.0f) half %.0f' % (tag, n, l.x, l.y, l.z, c.capsule_component.get_scaled_capsule_half_height()))
def awake(tag=''):
    out = []
    for k in ('Sc', 'Cc'):
        c = P.get(k)
        if c:
            m = c.mesh
            out.append('%s sim %s awake %s' % (k, m.is_simulating_physics(), m.is_any_rigid_body_awake()))
    _log('AWAKE %s %s' % (tag, ' | '.join(out)))
def awake_name(name='BP_FirstPersonCharacter_C_1', tag=''):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character):
        if a.get_name() == name:
            m = a.mesh; l = a.get_actor_location()
            _log('AWAKE %s %s sim %s awake %s at (%.0f,%.0f,%.0f)' % (tag, name, m.is_simulating_physics(), m.is_any_rigid_body_awake(), l.x, l.y, l.z))
def pelvis(name='BP_FirstPersonCharacter_C_1', tag=''):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character):
        if a.get_name() == name:
            m = a.mesh
            v = m.get_physics_linear_velocity('pelvis'); cv = a.get_velocity()
            bad = []
            for b in ('pelvis','spine_03','head','hand_l','hand_r','foot_l','foot_r','lowerarm_l','calf_r'):
                bv = m.get_physics_linear_velocity(b)
                bad.append('%s %.1f' % (b, bv.length()))
            _log('PELVIS %s capsule v %.1f | %s | awake %s' % (tag, cv.length(), ', '.join(bad), m.is_any_rigid_body_awake()))
def comps(label):
    a = [x for x in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Actor) if x.get_actor_label() == label][0]
    for c in a.get_components_by_class(unreal.PrimitiveComponent):
        o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
        _log('COMP %s %s %s vis %s c (%.0f,%.0f,%.0f) e (%.0f,%.0f,%.0f)' % (label, c.get_name(), c.get_class().get_name(), c.is_visible(), o.x, o.y, o.z, e.x, e.y, e.z))
