"""F6e-3 PIE helpers (import after cargo_driver as d): what each machine shows and plays for the Gibby Jets.
The FX component logs nothing, so this reads it from outside: the Niagara components on the backpack's Jet_* sockets
(active or not) and every playing AudioComponent in each PIE world (sound, volume x, pitch x, 2D or 3D). One-shots that
have no component (PlaySound2D / PlaySoundAtLocation: the empty click, the valve ticks and ding) are not seen here: use
`au.DumpActiveSounds` (one shared audio device for all PIE windows, so it counts instances, not machines).
  f6e3.snap(tag)            one line per machine
  f6e3.watch(tag, n)        a line per machine whenever it changes, for n editor frames
  f6e3.valve_parts(who)     the valve's components (mesh, socket, hidden) on that machine
"""
import unreal
import cargo_driver as d

def log(s):
    unreal.log('[F6E3] ' + s)

MACHINES = ('server', 'client')

def walker(machine, who='client'):
    """The spacewalker's character as `machine` sees it."""
    return d.pawn(who) if machine == who else d.server_pawn(who)

def backpack(ch):
    for c in ch.get_components_by_class(unreal.StaticMeshComponent):
        m = c.get_editor_property('static_mesh')
        if m and m.get_name() == 'SM_Suit_Backpack':
            return c
    return None

def nozzles(ch):
    bp = backpack(ch)
    if not bp:
        return 'no backpack'
    on, off = [], []
    for c in bp.get_children_components(False):
        if isinstance(c, unreal.NiagaraComponent):
            sysn = c.get_asset().get_name() if c.get_asset() else '?'
            tag = '%s/%s' % (str(c.get_attach_socket_name()).replace('Jet_', ''), 'J' if sysn == 'NS_GibbyJet' else 'C')
            (on if c.is_active() else off).append(tag)
    vis = 'vis' if bp.is_visible() else 'HIDDEN'
    return 'pack %s owner-no-see %s | on [%s] off %d' % (vis, bp.get_editor_property('owner_no_see'), ' '.join(sorted(on)), len(off))

def sounds(world):
    out = []
    for a in unreal.ObjectIterator(unreal.AudioComponent):
        try:
            if a.get_world() != world or not a.is_playing():
                continue
            s = a.get_editor_property('sound')
            if not s or not any(s.get_name().startswith(k) for k in ('SFX_Jet', 'SFX_Valve', 'SFX_Full')):
                continue
            sp = '3D' if a.get_attach_parent() else '2D'
            lp = ' LP%.0f' % a.get_editor_property('low_pass_filter_frequency') if a.get_editor_property('enable_low_pass_filter') else ''
            out.append('%s v%.2f p%.2f %s%s' % (s.get_name().replace('SFX_', ''), a.get_editor_property('volume_multiplier'),
                                             a.get_editor_property('pitch_multiplier'), sp, lp))
        except Exception:
            pass
    return out

def line(machine, who='client'):
    ch = walker(machine, who)
    return '%s: %s | snd [%s]' % (machine, nozzles(ch), ', '.join(sorted(sounds(ch.get_world()))))

def snap(tag='', who='client'):
    for m in MACHINES:
        log('%s SNAP %s' % (tag, line(m, who)))

_w = {'h': None, 'left': 0, 'tag': '', 'who': 'client', 'last': {}, 'n': 0}

def _tick(dt):
    if _w['left'] <= 0:
        return
    _w['left'] -= 1
    _w['n'] += 1
    for m in MACHINES:
        try:
            s = line(m, _w['who'])
        except Exception as e:
            s = '%s: ERR %s' % (m, e)
        if _w['last'].get(m) != s:
            _w['last'][m] = s
            log('%s W f%d %s' % (_w['tag'], _w['n'], s))
    if _w['left'] == 0:
        log('%s W END' % _w['tag'])

def watch(tag, n=120, who='client'):
    if _w['h'] is None:
        _w['h'] = unreal.register_slate_post_tick_callback(_tick)
    _w.update(left=n, tag=tag, who=who, last={}, n=0)

def valve_parts(who='server'):
    w = d.pawn(who).get_world()
    vs = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.load_class(None, '/Script/ToTheMoon.EvaJetTopUpValve'))
    for v in vs:
        parts = []
        for c in v.get_components_by_class(unreal.SceneComponent):
            m = ''
            if isinstance(c, unreal.StaticMeshComponent):
                sm = c.get_editor_property('static_mesh')
                m = sm.get_name() if sm else 'none'
            elif isinstance(c, unreal.TextRenderComponent):
                m = 'text'
            parts.append('%s(%s%s%s)' % (c.get_name(), m, ' @' + str(c.get_attach_socket_name()) if str(c.get_attach_socket_name()) != 'None' else '',
                                         '' if c.is_visible() and not c.get_editor_property('hidden_in_game') else ' HIDDEN'))
        log('VALVE %s %s at %s: %s' % (who, v.get_name(), v.get_actor_location(), ' '.join(parts)))

def vis(tag=''):
    """Each machine's nozzle components (socket, active, visible, owner-no-see) and the playing jet loop's low-pass."""
    for m in MACHINES:
        bp = backpack(walker(m))
        log('%s VIS %s: %s' % (tag, m, ' '.join('%s:%s%s%s' % (str(c.get_attach_socket_name()).replace('Jet_', ''),
            'act' if c.is_active() else 'off', '' if c.is_visible() else ' INVIS',
            ' ownerNoSee' if c.get_editor_property('owner_no_see') else '')
            for c in bp.get_children_components(False) if isinstance(c, unreal.NiagaraComponent))))
    for a in unreal.ObjectIterator(unreal.AudioComponent):
        s = a.get_editor_property('sound')
        if s and s.get_name().startswith('SFX_Jet') and a.is_playing():
            log('%s LOOP %s %s parent %s lowpass %s %.0f Hz' % (tag, s.get_name(), a.get_world().get_name(), a.get_attach_parent().get_name() if a.get_attach_parent() else None,
                a.get_editor_property('enable_low_pass_filter'), a.get_editor_property('low_pass_filter_frequency')))

def sockets(machine='client', who='client'):
    """Each Jet_* socket: position in the actor's frame (fwd, right, up cm) and the socket X axis in that frame."""
    ch = walker(machine, who)
    bp = backpack(ch)
    t = ch.get_actor_transform()
    cam = d.pc(who).player_camera_manager.get_camera_location() if machine == who else None
    for n in ('Fwd_L', 'Fwd_R', 'Aft_L', 'Aft_R', 'Down_L', 'Up_L'):
        s = 'Jet_' + n
        p = t.inverse_transform_location(bp.get_socket_location(s))
        x = t.inverse_transform_direction(unreal.MathLibrary.get_forward_vector(bp.get_socket_rotation(s)))
        log('SOCK %s %s: at (%.0f, %.0f, %.0f) X (%.2f, %.2f, %.2f)' % (machine, n, p.x, p.y, p.z, x.x, x.y, x.z))
    if cam:
        c = t.inverse_transform_location(cam)
        log('SOCK %s camera at (%.0f, %.0f, %.0f)' % (machine, c.x, c.y, c.z))

# --- au.DumpActiveSounds every frame (one-shots with no component; one device for all PIE windows) ---
_dw = {'h': None, 'left': 0, 'tag': ''}

def _dtick(dt):
    if _dw['left'] <= 0:
        return
    _dw['left'] -= 1
    log('%s DUMP' % _dw['tag'])
    unreal.SystemLibrary.execute_console_command(d.pawn('server').get_world(), 'au.DumpActiveSounds')

def dumpwatch(tag, n=40):
    if _dw['h'] is None:
        _dw['h'] = unreal.register_slate_post_tick_callback(_dtick)
    _dw.update(left=n, tag=tag)

# --- editor frame time (both PIE worlds tick in the one editor frame) ---
_ft = {'h': None, 'left': 0, 'tag': '', 'dts': []}

def _ftick(dt):
    if _ft['left'] <= 0:
        return
    _ft['left'] -= 1
    _ft['dts'].append(dt)
    if _ft['left'] == 0:
        s = sorted(_ft['dts'])
        n = len(s)
        log('%s FRAMES n %d avg %.2f ms p50 %.2f p95 %.2f max %.2f' % (_ft['tag'], n, 1000 * sum(s) / n, 1000 * s[n // 2],
            1000 * s[int(n * 0.95)], 1000 * s[-1]))

def frametime(tag, n=300):
    if _ft['h'] is None:
        _ft['h'] = unreal.register_slate_post_tick_callback(_ftick)
    _ft.update(left=n, tag=tag, dts=[])

def ed_fx_clear():
    """Destroy every Niagara component spawned into the EDITOR world (spawn_system_at_location leaves looping ones
    alive; a save or recompile with them alive crashed the VectorVM once)."""
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    n = 0
    for c in unreal.ObjectIterator(unreal.NiagaraComponent):
        try:
            if c.get_world() == w and (c.get_owner() is None or isinstance(c.get_owner(), unreal.WorldSettings)):
                c.deactivate(); c.destroy_component(c); n += 1
        except Exception:
            pass
    log('ED_FX_CLEAR %d' % n)

def ed_fx_spawn():
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    j = unreal.load_asset('/Game/Art/FirstPlayable/FX/NS_GibbyJet')
    c = unreal.load_asset('/Game/Art/FirstPlayable/FX/NS_GibbyJetCutOut')
    unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, j, unreal.Vector(0, 0, 8000), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), True, True)
    b = unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, j, unreal.Vector(0, 0, 8500), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), False, True)
    b.set_variable_float('Thin', 1.0)
    b.activate(True)
    unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, c, unreal.Vector(0, 0, 9000), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), True, True)
    log('ED_FX_SPAWN')
