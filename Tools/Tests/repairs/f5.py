"""F5 inside-repairs test helpers (editor-operator), on top of cargo_driver (d) and pf_driver (p). Load with f5_lib.sh
`loadf5`. Everything logs as "LogPython: [F5] ...".
  f5.go(who, 'CabinPort', 110)      server-teleport who in front of that zone's hole, aimed at it (kept)
  f5.grab(who, target)              aim at target (point / actor) then press LMB 0.25 s later (toggle: grab or drop)
  f5.hold_e(who, secs, target=None) aim (optional) then hold E for secs
  f5.snap(tag)                      both worlds: players, tools (loc, hook, held, secured, charge), plates, leaks
"""
import math
import time
import unreal
import cargo_driver as d
import pf_driver as p

ZONES = {'Nose': 'DZ_Nose', 'CabinPort': 'DZ_CabinPort', 'CabinStarboard': 'DZ_CabinStarboard', 'CargoHold': 'DZ_Hold',
         'EngineBay': 'DZ_EngineBay'}
_later = []
_h = [None]


def log(m):
    unreal.log("[F5] " + m)


def _fmt(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def zone_actor(who, zone):
    return p.actor(d.pc(who), ZONES[zone])


def hole(zone, who='server'):
    return zone_actor(who, zone).get_hole_world_transform().translation


def tools(who, cls_name=None):
    res = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.RepairTool):
        if cls_name is None or a.get_class().get_name().startswith(cls_name):
            res.append(a)
    return sorted(res, key=lambda a: a.get_name())


def tool(who, cls_name, i=0):
    return tools(who, cls_name)[i]


def go(who, zone, dist=110.0, side=0.0):
    """Teleport who dist cm in from the hole toward the cabin centre line (nose: aft of it), side cm along the wall."""
    h = hole(zone)
    if zone == 'Nose':
        x, y = h.x + side, h.y + dist
    else:
        sx = 1.0 if h.x > 0 else -1.0
        x, y = h.x - sx * dist, h.y + side
    d.teleport(who, x, y)
    log("%s go %s hole %s stand (%.0f, %.0f)" % (who, zone, _fmt(h), x, y))


def aim(who, target, keep=True):
    if isinstance(target, str) and target in ZONES:
        target = hole(target, who)
    if hasattr(target, 'get_actor_location'):
        o, e = target.get_actor_bounds(False)
        target = o
    if hasattr(target, 'x'):
        target = (target.x, target.y, target.z)
    d.look_at(who, tuple(target), keep=keep)


def _tick(dt):
    now = time.time()
    for e in list(_later):
        if now >= e[0]:
            _later.remove(e)
            try:
                d.key(e[1], e[2], hold=e[3])
            except Exception as ex:
                log("later key failed %s" % ex)


def _install():
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


def press(who, k, hold=0.15, delay=0.25):
    _later.append((time.time() + delay, who, k, hold))
    _install()


def grab(who, target=None):
    if target is not None:
        aim(who, target)
    press(who, 'LeftMouseButton', 0.15)


def hold_e(who, secs, target=None):
    if target is not None:
        aim(who, target)
    press(who, 'E', secs)


def held_by(t):
    try:
        return t.is_held()
    except Exception:
        return '?'


def snap(tag=''):
    lines = ['SNAP %s' % tag]
    for who in sorted(d.pcs()):
        pc = d.pc(who)
        lines.append(' world of %s:' % who)
        for w2 in sorted(d.pcs()):
            try:
                pw = d.pawn(w2) if w2 == who else None
            except Exception:
                pw = None
        for c in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Character):
            ctrl = c.get_controller()
            if c.get_class().get_name().find('Passenger') >= 0:
                continue
            v = c.get_velocity()
            lines.append('  pawn %s at %s v %.0f' % (c.get_name(), _fmt(c.get_actor_location()), math.hypot(v.x, v.y)))
        for t in tools(who):
            extra = ''
            try:
                if t.get_class().get_name().startswith('PatchPlate'):
                    r = t.get_actor_rotation()
                    extra = ' seated=%s square=%s rot(%.1f,%.1f,%.1f)' % (t.is_seated(), t.is_held_square(), r.pitch, r.yaw, r.roll)
            except Exception as ex:
                extra = ' (%s)' % ex
            lines.append('  %-20s %s hook=%s held=%s sec=%s charge=%.1f used=%s lost=%s hidden=%s%s' % (
                t.get_name(), _fmt(t.get_actor_location()), t.is_on_hook(), held_by(t), t.is_secured(), t.get_charge(),
                t.is_used_up(), t.is_lost(), t.get_editor_property('hidden'), extra))
        try:
            leak = unreal.AirLeakComponent.get(pc)
            lz = [z for z in ZONES if leak and leak.is_zone_leaking(getattr(unreal.ShipDamageZone, _enum(z)))]
            lines.append('  leaking: %s' % lz)
        except Exception as ex:
            lines.append('  leaking: ? %s' % ex)
    log('\n'.join(lines))


def _enum(z):
    return {'Nose': 'NOSE', 'CabinPort': 'CABIN_PORT', 'CabinStarboard': 'CABIN_STARBOARD', 'CargoHold': 'CARGO_HOLD',
            'EngineBay': 'ENGINE_BAY'}[z]


def gap(tag=''):
    """Server vs client position gap of every tool and of both players."""
    s, c = d.pc('server'), d.pc('client')
    out = []
    ts, tc = tools('server'), tools('client')
    for a in ts:
        best = min(tc, key=lambda b: (b.get_actor_location() - a.get_actor_location()).length()) if tc else None
        if best:
            out.append('%s gap %.1f' % (a.get_name(), (best.get_actor_location() - a.get_actor_location()).length()))
    for who in ('server', 'client'):
        a = d.server_pawn(who).get_actor_location()
        b = d.pawn(who).get_actor_location() if who == 'client' else a
        if who == 'client':
            out.append('client pawn srv %s cli %s gap %.1f' % (_fmt(a), _fmt(b), (a - b).length()))
    log('GAP %s: %s' % (tag, '; '.join(out)))


_samp = {}


def sample(who_list=('server', 'client'), secs=4.0, every=0.1, tag='S'):
    """Log pawn positions (server world copy and client world copy) every 'every' s for secs."""
    _samp.clear()
    _samp.update(dict(t0=time.time(), t1=time.time() + secs, next=0.0, every=every, tag=tag, who=who_list))
    if '_sh' not in _samp_h:
        _samp_h['_sh'] = unreal.register_slate_post_tick_callback(_stick)


_samp_h = {}


def _stick(dt):
    if not _samp:
        return
    now = time.time()
    if now > _samp['t1']:
        log('SAMPLE %s end' % _samp['tag'])
        _samp.clear()
        return
    if now < _samp['next']:
        return
    _samp['next'] = now + _samp['every']
    parts = []
    try:
        for who in _samp['who']:
            a = d.server_pawn(who).get_actor_location()
            parts.append('%s srv %s' % (who, _fmt(a)))
            if who == 'client':
                b = d.pawn('client').get_actor_location()
                parts.append('cli %s gap %.1f' % (_fmt(b), (a - b).length()))
        log('SAMPLE %s t=%.2f %s' % (_samp['tag'], now - _samp['t0'], ' | '.join(parts)))
    except Exception as ex:
        log('SAMPLE err %s' % ex)
        _samp.clear()


def fire_point(zone, who='server'):
    """Where the server counts foam: wall zones the DadoVent's Fire socket + 26 cm out, engine bay the Panel's Fire socket."""
    a = zone_actor(who, zone)
    want = 'Panel' if zone == 'EngineBay' else 'DadoVent'
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name() == want:
            t = c.get_socket_transform('Fire')
            if zone == 'EngineBay':
                return t.translation
            return t.transform_location(unreal.Vector(26, 0, 0))
    raise RuntimeError('no %s on %s' % (want, zone))


def info(msg):
    log(msg)


def seatcheck(zone, who='server'):
    """Held/loose plates vs the zone's hole: distance and |face . out| (seat needs <= 40 cm and >= cos 30 = 0.87)."""
    t = zone_actor(who, zone).get_hole_world_transform()
    out = t.rotation.rotate_vector(unreal.Vector(1, 0, 0))
    lines = []
    for pl in tools(who, 'PatchPlate'):
        if pl.is_on_hook():
            continue
        dv = pl.get_actor_location() - t.translation
        f = pl.get_actor_forward_vector()
        lines.append('%s dist %.0f face %.2f (plate %s hole %s out %s)' % (pl.get_name(), dv.length(), abs(f.dot(out)),
                     _fmt(pl.get_actor_location()), _fmt(t.translation), '(%.2f,%.2f,%.2f)' % (out.x, out.y, out.z)))
    log('SEAT %s: %s' % (zone, '; '.join(lines) or 'no loose plate'))


_cw = {}


def watch_crate(cid, secs=0.8):
    """Every tick for secs: crate cid z and speed on the server and on the client (for the rail hop)."""
    _cw.clear()
    _cw.update(dict(cid=cid, t0=time.time(), t1=time.time() + secs, peak={'server': -1e9, 'client': -1e9}, z0={}))
    if '_h' not in _cwh:
        _cwh['_h'] = unreal.register_slate_post_tick_callback(_cwtick)


_cwh = {}


def _cwtick(dt):
    if not _cw:
        return
    now = time.time()
    try:
        for who in ('server', 'client'):
            c = p.crate(d.pc(who), _cw['cid'])
            z = c.get_actor_location().z
            _cw['z0'].setdefault(who, z)
            _cw['peak'][who] = max(_cw['peak'][who], z)
    except Exception as ex:
        log('watch err %s' % ex)
        _cw.clear()
        return
    if now > _cw['t1']:
        log('HOP %s: server z0 %.1f peak %.1f (+%.1f) | client z0 %.1f peak %.1f (+%.1f)' % (
            _cw['cid'], _cw['z0']['server'], _cw['peak']['server'], _cw['peak']['server'] - _cw['z0']['server'],
            _cw['z0']['client'], _cw['peak']['client'], _cw['peak']['client'] - _cw['z0']['client']))
        _cw.clear()


def props(who='server'):
    """Log every CargoCrate in who's world: class, label, manifest id, bag id, location."""
    lines = []
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.CargoCrate):
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        mid = str(ci.get_editor_property('ManifestId')) if ci else '-'
        lines.append('%s %s id=%s at %s' % (c.get_class().get_name(), c.get_name(), mid, _fmt(c.get_actor_location())))
    log('PROPS %d\n  %s' % (len(lines), '\n  '.join(lines)))


def put(name_part, x, y, z=60.0, who='server'):
    """Server: reset the first CargoCrate whose class or name contains name_part to (x, y, z)."""
    crates = sorted(unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.CargoCrate), key=lambda c: c.get_name(), reverse=True)
    for c in crates:   # newest first (highest name suffix below 10)
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        mid = str(ci.get_editor_property('ManifestId')) if ci else ''
        if name_part in c.get_class().get_name() or name_part in c.get_name() or name_part == mid:
            c.reset_to_transform(unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1)))
            log('put %s (%s) at (%.0f, %.0f, %.0f)' % (c.get_name(), mid, x, y, z))
            return c
    raise RuntimeError('no crate like %s' % name_part)


def paxlist(who='server'):
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.PassengerCharacter):
        log('PAX %s at %s' % (c.get_name(), _fmt(c.get_actor_location())))
