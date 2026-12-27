"""Switch-on round, check 5 (editor-operator): knocked-out bodies and respawn in 2-3 player PIE.

  import s5_body as s5
  s5.watch('tag', 'client', 6.0[, 'BP_FirstPersonCharacter_C_1'])   # every ~0.1 s: the body of PIE player 'client' (matched by player name) on every
                                   # machine: pelvis and capsule; and that player's own camera. Logs "S5 <tag> ..." lines.
  s5.summary('tag')                # after the watch: per machine the final pelvis, the spread between machines, the
                                   # biggest camera step between samples on the owner and the capsule's last 1 s move.
"""
import time
import builtins
import unreal
import cargo_driver as d

if not hasattr(builtins, '_s5'):
    builtins._s5 = {'h': None}
S = builtins._s5


def log(m):
    unreal.log('[S5] ' + m)


def _name(who):
    ps = d.pc(who).get_editor_property('player_state')
    return ps.get_player_name() if ps else None


def body_on(machine, pname):
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
        ps = c.get_editor_property('player_state')
        if ps and ps.get_player_name() == pname:
            return c
    return None


def _pelvis(c):
    try:
        m = c.get_editor_property('mesh')
        return m.get_socket_location('pelvis')
    except Exception:
        return None


def _tick(dt):
    now = time.time()
    if now - S['last'] < 0.1:
        return
    S['last'] = now
    t = now - S['t0']
    for m in S['machines']:
        try:
            if S.get('sname'):
                import v5
                c = v5.body(m, S['sname'])
            else:
                c = body_on(m, S['pname'])
        except Exception:
            continue
        if not c:
            S['rows'].append((t, m, None, None, None))
            continue
        p = _pelvis(c)
        a = c.get_actor_location()
        cam = None
        if m == S['owner']:
            try:
                cam = d.pc(m).player_camera_manager.get_camera_location()
            except Exception:
                cam = None
        S['rows'].append((t, m, p, a, cam))
        log('%s %.2f %s pelvis %s cap %s cam %s' % (S['tag'], t, m,
            ('(%.0f,%.0f,%.0f)' % (p.x, p.y, p.z)) if p else '-', '(%.0f,%.0f,%.0f)' % (a.x, a.y, a.z),
            ('(%.0f,%.0f,%.0f)' % (cam.x, cam.y, cam.z)) if cam else '-'))
    if t > S['secs']:
        unreal.unregister_slate_post_tick_callback(S['h'])
        S['h'] = None
        log('%s done' % S['tag'])
        summary(S['tag'])


def watch(tag, who, secs=6.0, sname=None):
    """sname: the body's SERVER actor name (BP_FirstPersonCharacter_C_<n>), for a body nobody possesses (a death
    unpossesses after 2 s); matched on the other machines by v5.body (player state, else the nearest crew character)."""
    if S.get('h'):
        unreal.unregister_slate_post_tick_callback(S['h'])
    S.update({'tag': tag, 'owner': who, 'pname': _name(who), 'sname': sname, 'secs': secs, 't0': time.time(), 'last': 0.0, 'rows': [],
              'machines': [m for m in sorted(d.pcs())]})
    log('%s watch %s (%s) on %s for %.0f s' % (tag, who, S['pname'], S['machines'], secs))
    S['h'] = unreal.register_slate_post_tick_callback(_tick)


def summary(tag):
    rows = S.get('rows', [])
    last = {}
    for r in rows:
        if r[2] is not None:
            last[r[1]] = r
    ends = {m: r[2] for m, r in last.items()}
    for m, p in sorted(ends.items()):
        log('%s END %s pelvis (%.0f,%.0f,%.0f)' % (tag, m, p.x, p.y, p.z))
    ms = sorted(ends)
    spread = 0.0
    for i in range(len(ms)):
        for j in range(i + 1, len(ms)):
            spread = max(spread, (ends[ms[i]] - ends[ms[j]]).length())
    log('%s SPREAD end pelvis between machines %.0f cm' % (tag, spread))
    own = [r for r in rows if r[1] == S['owner'] and r[4] is not None]
    step, at = 0.0, 0.0
    for a, b in zip(own, own[1:]):
        s = (b[4] - a[4]).length()
        if s > step:
            step, at = s, b[0]
    log('%s CAMSTEP owner biggest camera step %.0f cm at %.2f s' % (tag, step, at))
    for m in ms:
        mine = [r for r in rows if r[1] == m and r[3] is not None]
        tail = [r for r in mine if r[0] > mine[-1][0] - 1.0] if mine else []
        if len(tail) > 1:
            log('%s MOVE %s capsule last 1 s %.0f cm' % (tag, m, (tail[-1][3] - tail[0][3]).length()))
