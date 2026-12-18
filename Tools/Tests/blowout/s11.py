"""Stage 11 test helpers (editor-operator), on top of cargo_driver (d), f5, f6 and px. Load with s11_lib.sh `loads11`.
Everything logs as "LogPython: [S11] ...".
  s11.at(who, label, dist)       server-teleport `who` dist cm in front of a BO_/EVA_ actor (along its +X), facing it
  s11.hold(who, label, secs, part)  aim at the actor's Use box and hold E (f6.use)
  s11.ring(who)                  the LifeRing actor in who's world
  s11.st(tag)                    crew (both worlds) and passengers (server): position, mode, outside
  s11.mon(secs, every, tag)      st() every `every` s
"""
import math
import time
import unreal
import cargo_driver as d
import f5
import f6
import px


def log(m):
    unreal.log("[S11] " + m)


def _f(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def act(who, label):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
        if a.get_actor_label() == label:
            return a
    return None


def at(who, label, dist=70.0, side=0.0):
    a = act('server', label)
    l, f = a.get_actor_location(), a.get_actor_forward_vector()
    r = unreal.Vector(-f.y, f.x, 0)
    x, y = l.x + f.x * dist + r.x * side, l.y + f.y * dist + r.y * side
    d.teleport(who, x, y, math.degrees(math.atan2(-f.y, -f.x)))
    log("%s at %s: (%.0f, %.0f)" % (who, label, x, y))


def hold(who, label, secs, part=None):
    f6.use(who, label, secs, part)
    log("%s holds E on %s %.1fs" % (who, label, secs))


def ring(who='server'):
    r = unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.LifeRing)
    return r[0] if r else None


def aim_ring(who):
    r = ring(who)
    l = r.get_actor_location()
    d.look_at(who, (l.x, l.y, l.z), keep=False)


def ringpos(tag=''):
    out = []
    for w in sorted(d.pcs()):
        r = ring(w)
        if r:
            v = r.get_velocity()
            out.append('%s %s v %.0f' % (w, _f(r.get_actor_location()), v.length()))
    log("RING %s %s" % (tag, ' | '.join(out)))


def _outside(ch):
    for c in ch.get_components_by_class(unreal.ActorComponent):
        if c.get_class().get_name() == 'OutsideStateComponent':
            try:
                return 'OUT' if c.is_outside() else 'in'
            except Exception:
                return '?'
    return '-'


def st(tag=''):
    lines = ['ST %s' % tag]
    for w in sorted(d.pcs()):
        for ch in sorted(f6.crew(w), key=lambda c: c.get_name()):
            v = ch.get_velocity()
            lines.append('  %s: crew %s %s v %.0f %s %s' % (w, ch.get_name()[-12:], _f(ch.get_actor_location()), v.length(), f6.mode(ch), _outside(ch)))
    for pid, a in sorted(px.pax(d.pc('server')).items()):
        v = a.get_velocity()
        lines.append('  server: %s %s v %.0f %s' % (pid, _f(a.get_actor_location()), v.length(), _outside(a)))
    log('\n'.join(lines))


_m = {}
_h = [None]


def mon(secs=10.0, every=0.5, tag='M', ring_too=False):
    _m.clear()
    _m.update(dict(until=time.time() + secs, every=every, next=0.0, tag=tag, ring=ring_too))
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


def _tick(dt):
    if not _m or time.time() < _m['next']:
        return
    _m['next'] = time.time() + _m['every']
    try:
        st(_m['tag'])
        if _m['ring']:
            ringpos(_m['tag'])
    except Exception as e:
        log('mon error %s' % e)
    if time.time() >= _m['until']:
        _m.clear()
