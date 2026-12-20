"""Stage 9 (the walk-up ticket offer and Express Disembarkation) PIE probes, both machines. Logs lines tagged [S9].

panel(tag)       the lever panel per machine: location, attach parent/socket, guard / lever / needle angles, INTERLOCK mesh
watch(secs, per) samples the guard and lever pitch on both machines (peaks and a trace every per s)
book(tag)        the ticket book and the punch per machine: location, holder, distance to the board's Home_ sockets
hats(tag)        every passenger's HatMesh per machine: attach parent, socket (HatTop while the bubble is on)
"""
import time
import unreal

import cargo_driver as d
import s8

_all, _comp, _f = s8._all, s8._comp, s8._f


def log(m):
    d.log('[S9] ' + m)


def _rot(c):
    r = c.relative_rotation
    return 'P%.0f Y%.0f R%.0f' % (r.pitch, r.yaw, r.roll)


def panel(tag=''):
    for m in ('server', 'client'):
        for a in _all(m, unreal.ExpressDisembarkationLever):
            g, lv, nd, il = (_comp(a, n) for n in ('GuardHinge', 'LeverPivot', 'NeedleMesh', 'InterlockMesh'))
            nf = _comp(a, 'NeedleFrame')
            par = a.get_attach_parent_actor()
            log('PANEL %s %s: at %s yaw %.0f on %s.%s | guard %s | lever %s | needle %s / frame %s | interlock %s vis %s' % (
                tag, m, _f(a.get_actor_location()), a.get_actor_rotation().yaw, par.get_name() if par else None,
                a.root_component.get_attach_socket_name(), _rot(g) if g else '-', _rot(lv) if lv else '-',
                _rot(nd) if nd else '-', _rot(nf) if nf else '-',
                il.static_mesh.get_name() if il and il.static_mesh else None, il.is_visible() if il else None))


_w = {}
_wh = [None]


def watch(secs=4.0, per=0.25, tag='W'):
    _w.clear()
    _w.update(dict(until=time.time() + secs, nxt=0.0, per=per, tag=tag, t0=time.time(),
                   peak={m: [0.0, 0.0] for m in ('server', 'client')}))
    if _wh[0] is None:
        _wh[0] = s8._reg(_watch_tick)
    log('WATCH %s sampling %.1fs' % (tag, secs))


def _watch_tick(dt):
    if not _w:
        return
    now = time.time()
    r = []
    for m in ('server', 'client'):
        try:
            for a in _all(m, unreal.ExpressDisembarkationLever):
                g, lv = _comp(a, 'GuardHinge'), _comp(a, 'LeverPivot')
                pk = _w['peak'][m]
                pk[0] = max(pk[0], abs(g.relative_rotation.pitch))
                pk[1] = max(pk[1], abs(lv.relative_rotation.pitch))
                il = _comp(a, 'InterlockMesh')
                ilm = (il.static_mesh.get_name().replace('SM_Express_Interlock_', '') if il.static_mesh else '-') if il else '?'
                r.append('%s guard %s lever %s lamp %s%s' % (m, _rot(g), _rot(lv), ilm, '' if (il and il.is_visible()) else ' (hidden)'))
                key = (m, ilm, il.is_visible() if il else None)
                if _w.get('lamp_' + m) != key:
                    _w['lamp_' + m] = key
                    _w.setdefault('lamps', []).append('%.2f %s %s' % (now - _w['t0'], m, ilm))
        except Exception as e:
            r.append('%s err %s' % (m, e))
    if now >= _w['nxt']:
        _w['nxt'] = now + _w['per']
        log('W %s %.2f | %s' % (_w['tag'], now - _w['t0'], ' | '.join(r)))
    if now > _w['until']:
        log('WATCH %s peaks: server guard %.1f lever %.1f | client guard %.1f lever %.1f' % (
            _w['tag'], _w['peak']['server'][0], _w['peak']['server'][1], _w['peak']['client'][0], _w['peak']['client'][1]))
        log('WATCH %s lamp changes: %s' % (_w['tag'], ' | '.join(_w.get('lamps', [])[:40])))
        _w.clear()


def _sock_world(board, socket):
    for c in board.get_components_by_class(unreal.StaticMeshComponent):
        if c.static_mesh and c.does_socket_exist(socket):
            return c.get_socket_location(socket)
    return None


def book(tag=''):
    for m in ('server', 'client'):
        boards = _all(m, unreal.PursersHookBoard)
        bd = boards[0] if boards else None
        hb = _sock_world(bd, 'Home_TicketBook') if bd else None
        hp = _sock_world(bd, 'Home_Punch') if bd else None
        if bd:
            vis = ['%s:%s' % (c.get_name(), c.static_mesh.get_name()) for c in bd.get_components_by_class(unreal.StaticMeshComponent)
                   if c.static_mesh and c.is_visible()]
            log('BOARD %s %s: %s visible %s' % (tag, m, _f(bd.get_actor_location()), vis))
        for cls, home, nm in ((unreal.WalkUpTicketBook, hb, 'BOOK'), (unreal.TicketPunch, hp, 'PUNCH')):
            for a in _all(m, cls):
                l = a.get_actor_location()
                par = a.get_attach_parent_actor()
                log('%s %s %s: %s at %s on %s | %.1f cm from the board socket' % (
                    nm, tag, m, a.get_name(), _f(l), par.get_name() if par else None,
                    (l - home).length() if home else -1))


def hats(tag=''):
    for m in ('server', 'client'):
        for a in _all(m, unreal.PassengerCharacter):
            h = _comp(a, 'HatMesh')
            if not h:
                continue
            p = h.get_attach_parent()
            log('HAT %s %s %s: parent %s socket %s vis %s mesh %s' % (
                tag, m, a.get_name(), p.get_name() if p else None, h.get_attach_socket_name(), h.is_visible(),
                h.static_mesh.get_name() if h.static_mesh else None))


_b = {}
_bh = [None]


def _pass_loc(a):
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name() == 'PassProp' and c.is_visible() and c.static_mesh:
            return c.get_world_location()
    return None


def _props(a):
    """The stowaway's beat props: (wad visible, wad world loc, pass mesh or '-', hat world Z, mood icon texture)."""
    wad, wl, pas, hz = False, None, '-', 0.0
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        m = c.static_mesh
        if m and m.get_name() == 'SM_Stowaway_CashWad':
            wad, wl = c.is_visible(), c.get_world_location()
        if c.get_name() == 'PassProp' and c.is_visible() and m:
            pas = m.get_name()
        if c.get_name() == 'HatMesh':
            hz = c.get_world_location().z
    return wad, wl, pas, hz


def beats(secs=6.0, tag='B'):
    """Every frame for secs, both machines: logs each change of the newest stowaway's wad / pass / hat lift (> 3 cm)."""
    _b.clear()
    _b.update(dict(until=time.time() + secs, t0=time.time(), tag=tag, last={}, hat0={}))
    if _bh[0] is None:
        _bh[0] = s8._reg(_beats_tick)
    log('BEATS %s sampling %.1fs' % (tag, secs))


def _beats_tick(dt):
    if not _b:
        return
    now = time.time()
    for m in ('server', 'client'):
        try:
            a = s8._stow(m)
            if not a:
                continue
            wad, wl, pas, hz = _props(a)
            h0 = _b['hat0'].setdefault(m, hz)
            lift = hz - h0 > 3.0
            pl = _pass_loc(a)
            # where the wad / pass sit in the stowaway's own frame (fwd, right, up from the actor), to 10 cm
            rel = ''
            for nm, wloc, vis in (('wad', wl, wad), ('pass', pl, pas != '-')):
                if vis and wloc is not None:
                    dv = wloc - a.get_actor_location()
                    f, r = a.get_actor_forward_vector(), a.get_actor_right_vector()
                    rel += ' %s fwd %+.0f right %+.0f up %+.0f' % (nm, round(dv.dot(f) / 10) * 10, round(dv.dot(r) / 10) * 10,
                                                                   round(dv.z / 10) * 10)
            st = (wad, pas, lift, rel)
            if _b['last'].get(m) != st:
                _b['last'][m] = st
                hand = ''
                if wl is not None:
                    hand = ' wad at %s (%.0f cm from the actor, Z %+.0f)' % (_f(wl), (wl - a.get_actor_location()).length(),
                                                                             wl.z - a.get_actor_location().z)
                log('BEAT %s %.2f %s: wad %s pass %s hat lifted %s (%+.1f)%s |%s' % (_b['tag'], now - _b['t0'], m, wad, pas, lift,
                                                                                   hz - h0, hand, rel))
        except Exception as e:
            log('BEAT err %s' % e)
    if now > _b['until']:
        log('BEATS %s done' % _b['tag'])
        _b.clear()


def front_cam(who='client', dist=95.0, side=0.0, look_dz=-45.0):
    """Teleport player who dist cm in front of the newest stowaway (along its forward vector, side cm to its right) and
    look at its lap (actor Z + look_dz): the hat lift, the cash wad and the pass read from there."""
    a = s8._stow('server')
    l, f, r = a.get_actor_location(), a.get_actor_forward_vector(), a.get_actor_right_vector()
    x, y = l.x + f.x * dist + r.x * side, l.y + f.y * dist + r.y * side
    import math
    yaw = math.degrees(math.atan2(l.y - y, l.x - x))
    d.teleport(who, x, y, yaw)
    d.look_at(who, (l.x, l.y, l.z + look_dz), True)
    log('FRONTCAM %s at (%.0f,%.0f) facing %.0f, stowaway at %s fwd (%.2f,%.2f)' % (who, x, y, yaw, _f(l), f.x, f.y))


def book_holder(tag=''):
    """Logs BOOKHELD <player>|board|loose: the server's book against each pawn and the board socket."""
    bs = _all('server', unreal.WalkUpTicketBook)
    if not bs:
        log('BOOKHELD %s none' % tag)
        return
    b = bs[0].get_actor_location()
    best, bd = None, 1e9
    for who in ('server', 'client'):
        p = d.pawn(who).get_actor_location()
        dd = (b - p).length()
        if dd < bd:
            best, bd = who, dd
    bd_ = _all('server', unreal.PursersHookBoard)
    hb = _sock_world(bd_[0], 'Home_TicketBook') if bd_ else None
    if hb is not None and (b - hb).length() < 5.0:
        log('BOOKHELD %s board' % tag)
    elif bd < 150.0:
        log('BOOKHELD %s %s (%.0f cm)' % (tag, best, bd))
    else:
        log('BOOKHELD %s loose at %s' % (tag, _f(b)))


def beside(who, dx=None, dy=65.0):
    """Teleport player who into the aisle (X 0) dy cm aft of the newest stowaway, aimed at its chest."""
    l = s8._stow('server').get_actor_location()
    import math
    x, y = (0.0 if dx is None else l.x + dx), l.y + dy
    d.teleport(who, x, y, math.degrees(math.atan2(l.y - y, l.x - x)))
    s8.aim_stow(who, 15, True)
    log('BESIDE %s at (%.0f,%.0f), stowaway at %s' % (who, x, y, _f(l)))


def look_stow(who, x, y, dz=30.0):
    """Teleport player who to (x, y), looking at the newest stowaway (its own machine's copy), and log where it is."""
    l = s8._stow('server' if who == 'server' else 'client').get_actor_location()
    import math
    d.teleport(who, x, y, math.degrees(math.atan2(l.y - y, l.x - x)))
    d.look_at(who, (l.x, l.y, l.z + dz), True)
    log('LOOKSTOW %s from (%.0f,%.0f) at stowaway %s (%.0f cm)' % (who, x, y, _f(l), math.hypot(l.x - x, l.y - y)))


def items(tag=''):
    """Every manifest item (crates C-, bags L-) on the server: location, and whether the hold's X/Y box has it."""
    for cid, a in sorted(d.crates(d.pc('server')).items()):
        l = a.get_actor_location()
        where = 'hold' if (-230 < l.x < 230 and -1610 < l.y < -400) else ('cabin' if l.y < -1610 else 'outside/aft')
        log('ITEM %s %s %s at %s (%s)' % (tag, cid, a.get_name(), _f(l), where))


def goto_item(who, cid, dist=95.0, from_y=None):
    """Teleport player who dist cm from item cid on the aisle side (X toward 0, or from_y), aimed at it (kept)."""
    import math
    a = d.crates(d.pc('server'))[cid]
    l = a.get_actor_location()
    if from_y is not None:
        x, y = l.x, from_y
    else:
        dx = -1.0 if l.x > 0 else 1.0
        x, y = l.x + dx * dist, l.y
    d.teleport(who, x, y, math.degrees(math.atan2(l.y - y, l.x - x)))
    d.look_at(who, cid, True)
    log('GOTO %s -> %s at %s from (%.0f,%.0f)' % (who, cid, _f(l), x, y))


_cw = {}
_cwh = [None]


def cwatch(cid, secs=6.0, tag='CW'):
    """Every frame for secs: crate cid on the server and the client. Logs both positions every 0.25 s, then the summary:
    the largest server-client gap, and the largest one-frame jump of the client copy against the server's at that frame
    (a snap shows as a client jump much bigger than the server's own move)."""
    _cw.clear()
    _cw.update(dict(cid=cid, until=time.time() + secs, t0=time.time(), tag=tag, last=None, next=0.0, gap=0.0, jump=(0.0, 0.0, 0.0),
                    gone=None, live=(0.0, 0.0, 0.0)))
    if _cwh[0] is None:
        _cwh[0] = s8._reg(_cw_tick)
    log('CWATCH %s %s sampling %.1fs' % (tag, cid, secs))


def _cw_tick(dt):
    if not _cw:
        return
    now = time.time()
    try:
        s = d.crates(d.pc('server')).get(_cw['cid'])
        c = d.crates(d.pc('client')).get(_cw['cid'])
        if s is None or c is None:
            if _cw['gone'] is None:
                _cw['gone'] = now - _cw['t0']
                log('CW %s %.2f %s gone (server %s client %s)' % (_cw['tag'], _cw['gone'], _cw['cid'], s is not None, c is not None))
        else:
            sl, cl = s.get_actor_location(), c.get_actor_location()
            gap = (sl - cl).length()
            _cw['gap'] = max(_cw['gap'], gap)
            if _cw['last'] is not None:
                ps, pc_ = _cw['last']
                sj, cj = (sl - ps).length(), (cl - pc_).length()
                if cj - sj > _cw['jump'][0] - _cw['jump'][1] or cj > _cw['jump'][0]:
                    if cj > _cw['jump'][0]:
                        _cw['jump'] = (cj, sj, now - _cw['t0'])
                # The same, only while the server copy is aboard (a lost body is hidden and parked: the client's snap to the
                # parking spot is not a smoothing jump)
                if not s.get_editor_property('bHidden') and cj > _cw['live'][0]:
                    _cw['live'] = (cj, sj, now - _cw['t0'])
            _cw['last'] = (sl, cl)
            if now >= _cw['next']:
                _cw['next'] = now + 0.25
                log('CW %s %.2f server %s client %s gap %.0f' % (_cw['tag'], now - _cw['t0'], _f(sl), _f(cl), gap))
    except Exception as e:
        log('CW err %s' % e)
    if now > _cw['until']:
        j = _cw['jump']
        lv = _cw['live']
        log('CWATCH %s done: max gap %.0f cm | biggest client one-frame move %.0f cm (server moved %.0f that frame) at %.2f s | gone at %s'
            ' | while aboard: biggest client one-frame move %.0f cm (server moved %.0f) at %.2f s'
            % (_cw['tag'], _cw['gap'], j[0], j[1], j[2], ('%.2f s' % _cw['gone']) if _cw['gone'] is not None else 'never', lv[0], lv[1], lv[2]))
        _cw.clear()
