"""R3 editor round helpers (editor-operator). Logs as "LogPython: [R3] ...".

  import r3; r3.info()             # port ring mesh + material, station warning material/Hz, hose length, clamp counts (both machines)
  import r3; r3.lamp_watch(30)     # every change of the port ring lamp and pump pressure lamp material, both machines, with time
  import r3; r3.lamp_watch(0)      # stop
State lives on builtins (a module reload must not orphan the slate tick; see Docs/Gotchas.md).
"""
import builtins
import time
import unreal
import cargo_driver as d

if not hasattr(builtins, '_r3_state'):
    builtins._r3_state = {'h': None, 'until': 0.0, 't0': 0.0, 'last': {}, 'fn': None}
_S = builtins._r3_state


def log(m):
    unreal.log('[R3] ' + m)


def _one(name, cls):
    a = unreal.GameplayStatics.get_all_actors_of_class(d.pc(name), cls)
    return a[0] if a else None


def port(name='server'):
    return _one(name, unreal.FuelPortSocket)


def station(name='server'):
    return _one(name, unreal.FuelPumpStation)


def _mat(comp):
    m = comp.get_material(0) if comp else None
    return m.get_name() if m else None


def info(tag=''):
    lines = ['INFO %s' % tag]
    for n in ('server', 'client'):
        try:
            p, s = port(n), station(n)
            rl = p.get_editor_property('RingLamp')
            sm = rl.get_editor_property('static_mesh')
            w = s.get_editor_property('LampAmberMaterial')
            ht = s.get_editor_property('HoseTether')
            gs = unreal.GameplayStatics.get_game_state(d.pc(n))
            st = gs.get_component_by_class(unreal.RefuelComponent).get_refuel_state()
            lines.append('  %s: ring %s rel %s mat %s | station warning %s %.1f Hz | hose max %.0f | open %s seated %s surge %s surges %d unbraced %d clamp holds %d pops %d' % (
                n, sm.get_name() if sm else None, rl.get_editor_property('relative_location'), _mat(rl),
                w.get_name() if w else None, s.get_editor_property('WarningBlinkHz'),
                ht.get_editor_property('MaxLengthCm') if ht else -1, st.open, st.seated_nozzle is not None, st.surge_state,
                st.surges, st.unbraced_surges, st.clamp_holds, st.pop_outs))
        except Exception as e:
            lines.append('  %s: %s' % (n, e))
    log('\n'.join(lines))


def _watch(dt):
    now = time.time()
    if now > _S['until']:
        log('LAMP watch end')
        unreal.unregister_slate_post_tick_callback(_S['h'])
        _S['h'] = None
        return
    for n in ('server', 'client'):
        try:
            p, s = port(n), station(n)
            for k, c in (('ring', p.get_editor_property('RingLamp')), ('pump', s.get_editor_property('PressureLamp'))):
                m = _mat(c)
                key = n + k
                if _S['last'].get(key) != m:
                    _S['last'][key] = m
                    log('LAMP %6.3f %s %s %s' % (now - _S['t0'], n, k, m))
        except Exception:
            pass


def lamp_watch(seconds=30.0):
    if _S['h'] is not None:
        unreal.unregister_slate_post_tick_callback(_S['h'])
        _S['h'] = None
    if seconds <= 0:
        return
    _S['until'] = time.time() + seconds
    _S['t0'] = time.time()
    _S['last'] = {}
    _S['h'] = unreal.register_slate_post_tick_callback(_watch)
    log('LAMP watch start %.0f s' % seconds)


# ---- ratchet dip watch: the strap cue (sound + 18 deg dip) is one unreliable multicast, so a dip on a machine means
# the cue (and its sound) arrived there.
if not hasattr(builtins, '_r3_dip'):
    builtins._r3_dip = {'h': None, 'until': 0.0, 't0': 0.0, 'in': {}}
_D = builtins._r3_dip


def _dip_tick(dt):
    now = time.time()
    if now > _D['until']:
        log('DIP watch end')
        unreal.unregister_slate_post_tick_callback(_D['h'])
        _D['h'] = None
        return
    for n in ('server', 'client'):
        try:
            for p in unreal.GameplayStatics.get_all_actors_of_class(d.pc(n), unreal.TieDownPoint):
                pitch = p.get_editor_property('RatchetMesh').get_editor_property('relative_rotation').pitch
                k = n + p.get_name()
                dipping = abs(pitch) > 1.0
                if dipping and not _D['in'].get(k):
                    log('DIP %6.3f %s %s pitch %.1f' % (now - _D['t0'], n, p.get_name(), pitch))
                _D['in'][k] = dipping
        except Exception:
            pass


def dip_watch(seconds=30.0):
    if _D['h'] is not None:
        unreal.unregister_slate_post_tick_callback(_D['h'])
        _D['h'] = None
    if seconds <= 0:
        return
    _D['until'] = time.time() + seconds
    _D['t0'] = time.time()
    _D['in'] = {}
    _D['h'] = unreal.register_slate_post_tick_callback(_dip_tick)
    log('DIP watch start %.0f s' % seconds)


def crate_at(cid):
    c = d.crates(d.pc('server'))[cid]
    v = c.get_actor_location()
    log('CRATE %s at (%.0f,%.0f,%.0f)' % (cid, v.x, v.y, v.z))


# ---- Wish Book: local buttons only (Next, Prev, Close, ShipTab, CabinTab). ORDER/RETURN/CANCEL send RPCs: use the
# console commands WishBookOrder/Return/Cancel on that machine instead (Docs/Gotchas.md).
def book(machine, button):
    import r2
    if button not in ('Next', 'Prev', 'Close', 'ShipTab', 'CabinTab'):
        log('BOOK %s: %s refused here (RPC; use the console command)' % (machine, button))
        return
    w = r2.widget(machine)
    if not w:
        log('BOOK %s: not open' % machine)
        return
    w.call_method('Handle%sClicked' % button)
    log('BOOK %s pressed %s' % (machine, button))


# ---- fit-out puffs: logs each NS_FitOutPuff Niagara component as it appears, with its world (server/client) and place
if not hasattr(builtins, '_r3_puff'):
    builtins._r3_puff = {'h': None, 'until': 0.0, 't0': 0.0, 'seen': set()}
_P = builtins._r3_puff


def _wname(w):
    for n in ('server', 'client'):
        try:
            if d.pc(n).get_world() == w:
                return n
        except Exception:
            pass
    return str(w.get_name()) if w else '?'


def _puff_tick(dt):
    now = time.time()
    if now > _P['until']:
        log('PUFF watch end (%d seen)' % len(_P['seen']))
        unreal.unregister_slate_post_tick_callback(_P['h'])
        _P['h'] = None
        return
    for c in unreal.ObjectIterator(unreal.NiagaraComponent):
        try:
            a = c.get_editor_property('asset')   # get_asset() returns None from Python
            if not a or a.get_name() != 'NS_FitOutPuff':
                continue
            k = c.get_path_name()
            if k in _P['seen']:
                continue
            _P['seen'].add(k)
            v = c.get_component_location()
            log('PUFF %6.3f %s at (%.0f,%.0f,%.0f)' % (now - _P['t0'], _wname(c.get_world()), v.x, v.y, v.z))
        except Exception:
            pass


def puff_watch(seconds=20.0):
    if _P['h'] is not None:
        unreal.unregister_slate_post_tick_callback(_P['h'])
        _P['h'] = None
    if seconds <= 0:
        return
    _P['until'] = time.time() + seconds
    _P['t0'] = time.time()
    _P['seen'] = set(c.get_path_name() for c in unreal.ObjectIterator(unreal.NiagaraComponent))
    _P['h'] = unreal.register_slate_post_tick_callback(_puff_tick)
    log('PUFF watch start %.0f s' % seconds)


# ---- departure board pages: logs every change of each TextRender on the board, both machines, with time
if not hasattr(builtins, '_r3_board'):
    builtins._r3_board = {'h': None, 'until': 0.0, 't0': 0.0, 'last': {}}
_B = builtins._r3_board


def _board(n):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(n), unreal.Actor):
        if 'DepartureBoard' in a.get_name():
            return a
    return None


def _board_tick(dt):
    now = time.time()
    if now > _B['until']:
        log('BOARD watch end')
        unreal.unregister_slate_post_tick_callback(_B['h'])
        _B['h'] = None
        return
    for n in ('server', 'client'):
        try:
            b = _board(n)
            for c in b.get_components_by_class(unreal.TextRenderComponent):
                t = str(c.get_editor_property('text')).replace('\n', ' | ')
                k = n + c.get_name()
                if _B['last'].get(k) != t:
                    _B['last'][k] = t
                    log('BOARD %6.3f %s %s: %s' % (now - _B['t0'], n, c.get_name(), t))
        except Exception:
            pass


def board_watch(seconds=12.0):
    if _B['h'] is not None:
        unreal.unregister_slate_post_tick_callback(_B['h'])
        _B['h'] = None
    if seconds <= 0:
        return
    _B['until'] = time.time() + seconds
    _B['t0'] = time.time()
    _B['last'] = {}
    _B['h'] = unreal.register_slate_post_tick_callback(_board_tick)
    log('BOARD watch start %.0f s' % seconds)
