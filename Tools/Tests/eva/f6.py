"""F6a EVA test helpers (editor-operator), on top of cargo_driver (d), pf_driver (p) and f5. Load with eva_lib.sh `loadf6`.
Everything logs as "LogPython: [F6] ...".
  f6.zone(who, label, part=None)    world point of an EVA actor's Use box (part: a component name fragment, e.g. 'Crank')
  f6.aim(who, label, part=None)     look at it (kept)
  f6.use(who, label, secs, part)    aim, then hold E for secs
  f6.st(tag)                        both worlds: every crew pawn's mode, position, speed
  f6.mon(secs, every, tag)          st() every 'every' s for secs, plus mode-change lines
"""
import math
import time
import unreal
import cargo_driver as d
import pf_driver as p
import f5

MODES = {0: 'None', 1: 'Walking', 2: 'NavWalking', 3: 'Falling', 4: 'Swimming', 5: 'Flying', 6: 'Custom'}


def log(m):
    unreal.log("[F6] " + m)


def _fmt(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def act(who, label):
    return p.actor(d.pc(who), label)


def zone(who, label, part=None):
    a = act(who, label)
    boxes = a.get_components_by_class(unreal.BoxComponent)
    if part:
        boxes = [b for b in boxes if part.lower() in b.get_name().lower()] or boxes
    if boxes:
        return boxes[0].get_world_location()
    o, e = a.get_actor_bounds(False)
    return o


def aim(who, label, part=None, keep=True):
    z = zone(who, label, part)
    d.look_at(who, (z.x, z.y, z.z), keep=keep)
    return z


def use(who, label, secs, part=None):
    aim(who, label, part)
    f5.press(who, 'E', secs)


def mode(c):
    m = c.character_movement
    mm = int(m.movement_mode.value) if hasattr(m.movement_mode, 'value') else int(m.movement_mode)
    s = MODES.get(mm, str(mm))
    if s == 'Custom':
        s = 'Custom%d' % m.custom_movement_mode
    return s


def crew(who):
    res = []
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Character):
        if c.get_class().get_name().find('Passenger') >= 0:
            continue
        res.append(c)
    return sorted(res, key=lambda c: c.get_name())


def st(tag=''):
    lines = ['ST %s' % tag]
    for who in sorted(d.pcs()):
        mine = d.pawn(who)
        for c in crew(who):
            v = c.get_velocity()
            lines.append('  [%s world] %s%s %s at %s v %.0f' % (who, c.get_name(), ' (me)' if c == mine else '', mode(c),
                                                             _fmt(c.get_actor_location()), v.length()))
    for l in lines:
        log(l)


_mon = {}
_mon_h = {}


def mon(secs=10.0, every=0.5, tag='M'):
    """Log the client pawn in both worlds every 'every' s (mode, position, speed, gap between the worlds)."""
    _mon.clear()
    _mon.update(dict(t1=time.time() + secs, next=0.0, every=every, tag=tag, last={}))
    if 'h' not in _mon_h:
        _mon_h['h'] = unreal.register_slate_post_tick_callback(_mtick)


def _mtick(dt):
    if not _mon:
        return
    now = time.time()
    if now > _mon['t1']:
        log('MON %s end' % _mon['tag'])
        _mon.clear()
        return
    try:
        out = []
        for name in ('client', 'server'):
            a = d.server_pawn(name)
            b = d.pawn(name) if name == 'client' else None
            ma = mode(a)
            key = name
            if _mon['last'].get(key) != ma:
                log('MON %s %s server-world mode %s at %s' % (_mon['tag'], name, ma, _fmt(a.get_actor_location())))
                _mon['last'][key] = ma
            if b is not None:
                mb = mode(b)
                if _mon['last'].get('cw') != mb:
                    log('MON %s client own-world mode %s at %s' % (_mon['tag'], mb, _fmt(b.get_actor_location())))
                    _mon['last']['cw'] = mb
            if now >= _mon['next']:
                gap = (a.get_actor_location() - b.get_actor_location()).length() if b is not None else 0.0
                out.append('%s %s %s v %.0f%s' % (name, ma, _fmt(a.get_actor_location()), a.get_velocity().length(),
                                                 ' gap %.0f' % gap if b is not None else ''))
        # the host's view of the client from the host world, and the client's view of the host (remote copies)
        if now >= _mon['next']:
            try:
                rc = [c for c in crew('client') if c != d.pawn('client')]
                if rc:
                    out.append('host-on-client %s %s' % (mode(rc[0]), _fmt(rc[0].get_actor_location())))
            except Exception:
                pass
            _mon['next'] = now + _mon['every']
            log('MON %s | %s' % (_mon['tag'], ' | '.join(out)))
    except Exception as ex:
        log('MON error %s' % ex)
        _mon.clear()


def dist_hatch(who='client'):
    a = d.server_pawn(who).get_actor_location()
    h = act('server', 'EVA_Airlock')
    for c in h.get_components_by_class(unreal.StaticMeshComponent):
        if c.static_mesh and c.static_mesh.get_name() == 'SM_Airlock_OuterHatch_Frame':
            hp = c.get_socket_location('HatchPlane')
            log('%s to hatch plane %.0f cm (pawn %s)' % (who, (a - hp).length(), _fmt(a)))
            return (a - hp).length()


def put_pawn(who, x, y, z):
    """Server teleport with a z (cargo_driver.teleport pins z 133)."""
    d.server_pawn(who).set_actor_location(unreal.Vector(x, y, z), False, True)
    log('%s put at (%.0f, %.0f, %.0f)' % (who, x, y, z))


def comps(who, label):
    a = act(who, label)
    for c in a.get_components_by_class(unreal.SceneComponent):
        vis = c.is_visible() if hasattr(c, 'is_visible') else '?'
        mesh = ''
        if isinstance(c, unreal.StaticMeshComponent) and c.static_mesh:
            mesh = c.static_mesh.get_name()
        log('  %s %s %s vis=%s %s' % (label, c.get_name(), mesh, vis, _fmt(c.get_world_location())))
