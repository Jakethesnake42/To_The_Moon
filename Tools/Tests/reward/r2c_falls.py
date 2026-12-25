"""R2 recheck item 7 (editor-operator): how a killed crew body comes to rest, on the host and the client.

  import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward'); import r2c_falls as rf

rf.names() logs "[RF] NAMES host <server body> <player> client <server body> <player>".
rf.watch(tag, body, secs) samples the body (by its SERVER actor name) every frame on both machines and logs, per machine:
  - "[RF] POSE <tag> <machine> t=<s> <back|side|FACE-DOWN|upright> fz=<chest normal z> pelvis=<cm above the floor>" at
    0.5, 1.0, 1.5, 2.0, 3.0 s and at the end,
  - "[RF] FLIP <tag> <machine> t=<s> fz <a> -> <b>" when the chest normal swings over 0.9 within 0.3 s after 0.8 s (a visible roll),
  - "[RF] SHOVE <tag> <machine> t=<s> v=<cm/s>" for a pelvis speed jump over 150 cm/s after 0.6 s (a visible shove),
  - "[RF] SUM <tag> <machine> end <class> fz pelvis rest_at vmax_after1.5 flips shoves" at the end: rest_at is the time
    from which the pelvis moves under 8 cm/s and the chest normal stays within 0.15 of its end value.
The chest normal is cross(clavicle_l -> clavicle_r, pelvis -> neck_01): z > 0.6 lies on its back, < -0.6 face down.
"""
import math
import time

import builtins

import unreal
import cargo_driver as d

# The watch state lives on builtins, so a module reload never orphans a registered tick. (_st is a quiet dummy for a
# tick an older copy of this file orphaned: it looks a body up by a name that never exists and never ends.)
if not hasattr(builtins, '_rf_state2'):
    builtins._rf_state2 = {}
_S = builtins._rf_state2
_st = {'t0': time.time(), 'secs': 1e12, 'name': '-none-', 'tag': 'orphan',
       'm': {m: dict(prev=None, pt=0.0, cls=None, since=0.0, moving=0.0, flips=[], shoves=[], marks=set(), last=None, lastv=0.0)
             for m in ('server', 'client')}}


def _log(s):
    unreal.log('[RF] ' + s)


def _body(machine, name):
    srv = None
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character):
        if c.get_name() == name:
            srv = c
    if machine == 'server' or not srv:
        return srv
    sps = srv.get_editor_property('player_state')
    best, bd = None, 1e9
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
        cps = c.get_editor_property('player_state')
        if sps and cps and cps.get_player_name() == sps.get_player_name():
            return c
        if c.get_class() == srv.get_class():
            dd = (c.get_actor_location() - srv.get_actor_location()).length()
            if dd < bd:
                best, bd = c, dd
    return best


def names():
    out = []
    for m in ('server', 'client'):
        p = d.pc(m)
        pawn = p.get_controlled_pawn()
        nm = p.player_state.get_player_name() if p.player_state else '?'
        srv_name = '?'
        if pawn:
            for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character):
                ps = c.get_editor_property('player_state')
                if ps and ps.get_player_name() == nm:
                    srv_name = c.get_name()
        out.append('%s %s %s' % ('host' if m == 'server' else 'client', srv_name, nm))
    _log('NAMES ' + ' '.join(out))


def _sub(a, b):
    return (a.x - b.x, a.y - b.y, a.z - b.z)


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _norm(a):
    n = math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) or 1.0
    return (a[0] / n, a[1] / n, a[2] / n)


def _floor(world, at, ignore):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(at.x, at.y, at.z + 5), unreal.Vector(at.x, at.y, at.z - 300),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [ignore], unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    return hit.to_tuple()[4].z


def pose(machine, name):
    b = _body(machine, name)
    if not b:
        return None
    m = b.get_editor_property('mesh')
    pel = m.get_socket_location('pelvis')
    neck = m.get_socket_location('neck_01')
    cl, cr = m.get_socket_location('clavicle_l'), m.get_socket_location('clavicle_r')
    up = _norm(_sub(neck, pel))
    right = _norm(_sub(cr, cl))
    fwd = _norm(_cross(right, up))
    fz = fwd[2]
    fl = _floor(m.get_world(), pel, b)
    h = pel.z - fl if fl is not None else -1.0
    if up[2] > 0.7:
        cls = 'upright'
    elif fz > 0.6:
        cls = 'back'
    elif fz < -0.6:
        cls = 'FACE-DOWN'
    else:
        cls = 'side'
    return cls, fz, h, pel


def _tick2(dt):
    t = time.time() - _S['t0']
    for mch in ('server', 'client'):
        s = _S['m'][mch]
        try:
            r = pose(mch, _S['name'])
        except Exception:
            r = None
        if not r:
            continue
        cls, fz, h, pel = r
        v = 0.0
        if s['prev'] is not None and t - s['pt'] > 0:
            v = math.sqrt(sum(x * x for x in _sub(pel, s['prev']))) / (t - s['pt'])
        s['prev'], s['pt'] = pel, t
        s['hist'].append((t, fz, v, cls, h))
        # a visible flip: the chest normal swings more than 0.9 within 0.3 s, after the first 0.8 s
        if t > 0.8:
            old = [f for (tt, f, _, _, _) in s['hist'] if t - 0.3 <= tt < t - 0.25]
            if old and abs(fz - old[0]) > 0.9 and t - s['lastflip'] > 0.5:
                s['lastflip'] = t
                s['flips'].append('%.2f %.2f->%.2f' % (t, old[0], fz))
                _log('FLIP %s %s t=%.2f fz %.2f -> %.2f' % (_S['tag'], mch, t, old[0], fz))
        if t > 0.6 and v > 150.0 and s['lastv'] < 60.0:
            s['shoves'].append('%.2f %.0f' % (t, v))
            _log('SHOVE %s %s t=%.2f v=%.0f' % (_S['tag'], mch, t, v))
        s['lastv'] = v
        for mk in (0.5, 1.0, 1.5, 2.0, 3.0):
            if mk not in s['marks'] and t >= mk:
                s['marks'].add(mk)
                _log('POSE %s %s t=%.1f %s fz=%.2f pelvis=%.0f' % (_S['tag'], mch, mk, cls, fz, h))
    if t > _S['secs']:
        unreal.unregister_slate_post_tick_callback(_S['h'])
        _S['h'] = None
        for mch in ('server', 'client'):
            s = _S['m'][mch]
            if not s['hist']:
                _log('SUM %s %s no body' % (_S['tag'], mch))
                continue
            tE, fE, vE, cE, hE = s['hist'][-1]
            # at rest: from here on the pelvis moves under 8 cm/s and the chest normal stays within 0.15 of its end value
            rest = 0.0
            for (tt, f, vv, c, hh) in s['hist']:
                if vv >= 8.0 or abs(f - fE) > 0.15:
                    rest = tt
            after = [(f, vv) for (tt, f, vv, c, hh) in s['hist'] if tt >= 1.5]
            vmax = max((vv for f, vv in after), default=0.0)
            _log('SUM %s %s end %s fz=%.2f pelvis=%.0f rest_at=%.2f vmax_after1.5=%.0f flips=[%s] shoves=[%s]' % (
                _S['tag'], mch, cE, fE, hE, rest, vmax, ', '.join(s['flips']), ', '.join(s['shoves'])))


def watch(tag, name, secs=4.0):
    if _S.get('h'):
        unreal.unregister_slate_post_tick_callback(_S['h'])
    _S.clear()
    _S.update(t0=time.time(), tag=tag, name=name, secs=secs,
               m={m: dict(prev=None, pt=0.0, hist=[], flips=[], shoves=[], marks=set(), lastv=0.0, lastflip=-9.0)
                  for m in ('server', 'client')})
    _S['h'] = unreal.register_slate_post_tick_callback(_tick2)
    _log('WATCH %s %s %.1fs' % (tag, name, secs))
