"""F6e-1 Gibby Jets test helpers (2P PIE, the client is the spacewalker). Import with the F6 set (cargo_driver as d).

track(secs, every, tag): logs the client's pawn on its own machine (the predicted copy) and on the server (what the host
sees), position, speed and the gap between them, then a summary line: max speed on each copy, the largest per-sample
step change (jerk) seen on the host's copy (a rubber band shows as a jump), and the end positions.
"""
import time
import unreal
import cargo_driver as d

_trk = {}
_h = [None]


def log(m):
    unreal.log('[F6E] %s' % m)


def _f(v):
    return '(%.1f, %.1f, %.1f)' % (v.x, v.y, v.z)


def loc(who='client'):
    """(local copy location, server copy location)."""
    return d.pawn(who).get_actor_location(), d.server_pawn(who).get_actor_location()


def put(who, x, y, z, yaw=None, pitch=0.0):
    """Server teleport with a z, zero velocity, optional view."""
    p = d.server_pawn(who)
    p.set_actor_location(unreal.Vector(x, y, z), False, True)
    mc = p.get_component_by_class(unreal.CharacterMovementComponent)
    if mc:
        mc.set_editor_property('velocity', unreal.Vector(0, 0, 0))
    if yaw is not None:
        d.set_view(who, pitch, yaw)
    log('%s put at (%.0f, %.0f, %.0f)' % (who, x, y, z))


def view(who, pitch, yaw):
    d.set_view(who, pitch, yaw)
    log('%s view pitch %.0f yaw %.0f' % (who, pitch, yaw))


def track(secs=6.0, every=0.1, tag='T', who='client', quiet=False):
    lp, sp = loc(who)
    _trk[tag] = dict(who=who, until=time.time() + secs, every=every, next=0.0, last=None, lastv=None, n=0,
                     maxl=0.0, maxs=0.0, maxgap=0.0, maxjerk=0.0, start=(lp, sp), quiet=quiet, t0=time.time())
    _install()
    log('%s TRACK start %s local %s server %s' % (tag, who, _f(lp), _f(sp)))


def _tick(dt):
    now = time.time()
    for tag, t in list(_trk.items()):
        if now < t['next']:
            continue
        t['next'] = now + t['every']
        try:
            lpw = d.pawn(t['who'])
            spw = d.server_pawn(t['who'])
        except Exception as e:
            log('%s TRACK lost: %s' % (tag, e))
            _trk.pop(tag)
            continue
        lp, sp = lpw.get_actor_location(), spw.get_actor_location()
        lv, sv = lpw.get_velocity().length(), spw.get_velocity().length()
        gap = (lp - sp).length()
        t['maxl'] = max(t['maxl'], lv)
        t['maxs'] = max(t['maxs'], sv)
        t['maxgap'] = max(t['maxgap'], gap)
        # jerk on the host's copy: how far the step differs from the last step (a smooth glide keeps it small)
        if t['last'] is not None and t['lastv'] is not None:
            step = sp - t['last']
            jerk = (step - t['lastv']).length()
            t['maxjerk'] = max(t['maxjerk'], jerk)
            t['lastv'] = step
        elif t['last'] is not None:
            t['lastv'] = sp - t['last']
        t['last'] = sp
        t['n'] += 1
        if not t['quiet']:
            log('%s %.2f local %s %.0f | server %s %.0f | gap %.1f' % (tag, now - t['t0'], _f(lp), lv, _f(sp), sv, gap))
        if now >= t['until']:
            log('%s TRACK end: n %d | max speed local %.1f server %.1f | max gap %.1f | max host step change %.1f cm | '
                'end local %s server %s | moved local %.1f server %.1f' % (
                    tag, t['n'], t['maxl'], t['maxs'], t['maxgap'], t['maxjerk'], _f(lp), _f(sp),
                    (lp - t['start'][0]).length(), (sp - t['start'][1]).length()))
            _trk.pop(tag)


def _install():
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


_ref = {}


def ref(who='client', tag='R'):
    """Remember who's position on both copies (snap() reports the offset from here)."""
    _ref[tag] = loc(who)
    log('%s REF %s local %s server %s' % (tag, who, _f(_ref[tag][0]), _f(_ref[tag][1])))


def snap(tag='R', what='', who='client'):
    lp, sp = loc(who)
    r = _ref.get(tag)
    lv, sv = d.pawn(who).get_velocity().length(), d.server_pawn(who).get_velocity().length()
    log('%s SNAP %s | off ref local %.1f server %.1f cm | speed local %.1f server %.1f | gap %.1f' % (
        tag, what, (lp - r[0]).length() if r else -1, (sp - r[1]).length() if r else -1, lv, sv, (lp - sp).length()))
