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

def packyaw(tag):
    """Pack world yaw minus actor yaw for the client's character, as seen on each machine."""
    for m in MACHINES:
        ch = walker(m)
        bp = backpack(ch)
        a = ch.get_actor_rotation().yaw
        p = bp.get_world_rotation().yaw
        dlt = (p - a + 180.0) % 360.0 - 180.0
        log('%s PACKYAW %s: actor %.1f pack %.1f delta %.1f move %s' % (tag, m, a, p, dlt, ch.get_editor_property('character_movement').get_editor_property('movement_mode')))

def fitcam(view='above', dist=80.0):
    """Put the host's camera on the client's backpack: 'above' = behind and above, 'side' = to the pack's right,
    'sideL' = to its left. Uses the server's copy of the client. Camera = pawn + 64 cm."""
    s = d.server_pawn('client')
    bp = backpack(s)
    p = bp.get_world_location()
    f = bp.get_forward_vector(); r = bp.get_right_vector(); u = bp.get_up_vector()
    if view == 'above':
        c = p - f * dist + u * dist * 0.8
    elif view == 'top':
        c = p + unreal.Vector(0, 0, dist * 1.2) - f * 15.0
    elif view == 'back':
        c = p - f * dist
    elif view == 'side':
        c = p + r * dist
    else:
        c = p - r * dist
    d.teleport('server', c.x, c.y, c.z - 64)
    log('FITCAM %s pack (%.0f, %.0f, %.0f) cam (%.0f, %.0f, %.0f)' % (view, p.x, p.y, p.z, c.x, c.y, c.z))

def fitlook():
    bp = backpack(d.server_pawn('client'))
    p = bp.get_world_location()
    d.look_at('server', (p.x, p.y, p.z))

def fitcap(view, name, dist=110.0, who_world='server'):
    """Free-camera shot of the client's pack from a SceneCapture2D in one PIE world (no player camera in the way).
    view: top (straight down), above (behind and above), side (pack's right), sideL (pack's left), back (level, behind).
    Writes Saved/Shots/F6e3/<name>.png."""
    s = d.server_pawn('client') if who_world == 'server' else d.pawn('client')
    w = s.get_world()
    bp = backpack(s)
    p = bp.get_world_location()
    f = bp.get_forward_vector(); r = bp.get_right_vector(); u = bp.get_up_vector()
    c = {'top': p + unreal.Vector(0, 0, dist) - f * 2.0, 'above': p - f * dist + u * dist * 0.8,
         'side': p + r * dist, 'sideL': p - r * dist, 'back': p - f * dist}[view]
    rot = unreal.MathLibrary.find_look_at_rotation(c, p)
    xf = unreal.Transform(c, rot, unreal.Vector(1, 1, 1))
    cap = unreal.GameplayStatics.begin_deferred_actor_spawn_from_class(w, unreal.SceneCapture2D, xf)
    cap = unreal.GameplayStatics.finish_spawning_actor(cap, xf)
    sc = cap.get_editor_property('capture_component2d')
    rt = unreal.RenderingLibrary.create_render_target2d(w, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    sc.set_editor_property('texture_target', rt)
    sc.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_TONE_CURVE_HDR)
    sc.set_editor_property('fov_angle', 60.0)
    sc.set_editor_property('capture_every_frame', False)
    sc.capture_scene()
    unreal.RenderingLibrary.export_render_target(w, rt, 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6e3', name + '.png')
    cap.destroy_actor()
    log('FITCAP %s %s pack (%.0f, %.0f, %.0f) cam (%.0f, %.0f, %.0f)' % (name, view, p.x, p.y, p.z, c.x, c.y, c.z))

def hostpack(show):
    """Show or hide the host's own backpack (and its children) in the host's world, so fit shots see past it."""
    bp = backpack(d.pawn('server'))
    if bp:
        bp.set_visibility(bool(show), True)
    log('HOSTPACK %s %s' % (show, bp is not None))

def torsofit(tag, machine='server'):
    """Pack yaw vs the torso: the shoulder line (upperarm_l -> upperarm_r) yaw, the pack's parent bone yaw, and the
    fore/aft offset of the pack's left and right edges (+-half width along the pack's right vector) from the plane of
    the shoulders, which shows how far one edge sinks and the other stands off."""
    ch = walker(machine)
    bp = backpack(ch)
    m = bp.get_attach_parent()
    sock = bp.get_attach_socket_name()
    bone = m.get_socket_bone_name(sock)
    def yaw(v):
        return unreal.MathLibrary.atan2(v.y, v.x) * 57.29578
    l = m.get_socket_location('upperarm_l'); r = m.get_socket_location('upperarm_r')
    sh = r - l                                   # shoulder line, left to right
    sh_yaw = yaw(sh)
    pr = bp.get_right_vector()
    pr_yaw = yaw(pr)
    by = m.get_socket_rotation(bone).yaw
    a = ch.get_actor_rotation().yaw
    # fore/aft of pack edges relative to the torso plane: project (edge - pack centre) on the torso back normal
    n = unreal.Vector(-sh.y, sh.x, 0.0); n = n * (1.0 / max(n.length(), 0.001))   # torso forward (sign checked below)
    if n.dot(ch.get_actor_forward_vector()) < 0:
        n = n * -1.0
    p = bp.get_world_location()
    offs = []
    for hw in (20.0, 32.0):
        el = p - pr * hw; er = p + pr * hw
        offs.append('hw%.0f L %+.1f R %+.1f' % (hw, (el - p).dot(n), (er - p).dot(n)))
    d_ = (pr_yaw - sh_yaw + 180.0) % 360.0 - 180.0
    log('%s TORSO %s: actor %.1f bone %s %.1f shoulders %.1f packRight %.1f pack-vs-shoulders %+.1f | edge fore(+)/aft(-) vs torso: %s' % (
        tag, machine, a, bone, by, sh_yaw, pr_yaw, d_, ', '.join(offs)))

def tetherend(tag):
    """Distance from the client's pack TetherPoint socket to the nearest cable / hook instance on each machine."""
    for m in MACHINES:
        ch = walker(m)
        bp = backpack(ch)
        tp = bp.get_socket_location('TetherPoint')
        best = []
        for c in ch.get_components_by_class(unreal.InstancedStaticMeshComponent):
            n = c.get_instance_count()
            dmin, at = 1e9, None
            for i in range(n):
                p = c.get_instance_transform(i, True).translation
                dd = (p - tp).length()
                if dd < dmin:
                    dmin, at = dd, p
            if n:
                best.append('%s n%d nearest %.1f cm' % (c.get_name(), n, dmin))
        log('%s TETHEREND %s: TetherPoint (%.0f, %.0f, %.0f) | %s' % (tag, m, tp.x, tp.y, tp.z, ' ; '.join(best)))

def allfx(tag):
    """Every Niagara component on the client's character, per machine: parent, active, visible, owner-only, world yaw/pitch."""
    for m in MACHINES:
        ch = walker(m)
        a = ch.get_actor_rotation().yaw
        parts = []
        for c in ch.get_components_by_class(unreal.NiagaraComponent):
            par = c.get_attach_parent()
            r = c.get_world_rotation()
            parts.append('%s<%s:%s>%s%s%s y%+.0f p%+.0f' % (c.get_name()[-14:], par.get_name() if par else None, c.get_attach_socket_name(),
                ' act' if c.is_active() else ' off', '' if c.is_visible() else ' INVIS',
                ' ownerOnly' if c.get_editor_property('only_owner_see') else (' ownerNoSee' if c.get_editor_property('owner_no_see') else ''),
                (r.yaw - a + 180.0) % 360.0 - 180.0, r.pitch))
        log('%s ALLFX %s actor %.0f: %s' % (tag, m, a, ' | '.join(parts)))

def hostshot(view, cy=-250.0, cz=200.0, dist=150.0):
    """Suited host floating outside: put the client still at (0, cy, cz) facing +Y (yaw 90), and the host at 'back'
    (behind it, toward the door) or 'side' (on the client's right, +X... client right is -X at yaw 90) looking at it."""
    import usetrace as u
    if view == 'back':
        hp = (0.0, cy - dist, cz + 5.0)
    elif view == 'side':
        hp = (-dist, cy, cz + 5.0)
    else:
        hp = (dist, cy, cz + 5.0)
    u.put_still('server', hp[0], hp[1], hp[2] - 64.0)
    u.put_still('client', 0.0, cy, cz)
    d.set_view('client', 0, 90)
    log('HOSTSHOT %s host %s client (0, %.0f, %.0f)' % (view, hp, cy, cz))

def hostlook():
    c = d.server_pawn('client').get_actor_location()
    d.look_at('server', (c.x, c.y, c.z + 25))

# --- timed key script on one machine: [(t, '+'|'-'), ...] relative to start, run from a tick callback ---
_ks = {'h': None, 'steps': [], 't0': 0.0, 'who': 'client', 'k': 'E'}

def _kstick(dt):
    import time
    while _ks['steps'] and time.time() - _ks['t0'] >= _ks['steps'][0][0]:
        t, s = _ks['steps'].pop(0)
        p = d.pc(_ks['who'])
        unreal.SystemLibrary.execute_console_command(p, 'Input.%skey %s' % (s, _ks['k']), p)
        log('KEYSCRIPT %s %s%s at %.3f s' % (_ks['who'], s, _ks['k'], time.time() - _ks['t0']))

def keyscript(who, k, steps):
    """steps: list of (seconds, '+' or '-'), e.g. [(0, '+'), (0.6, '-'), (0.68, '+'), (1.6, '-')]."""
    import time
    if _ks['h'] is None:
        _ks['h'] = unreal.register_slate_post_tick_callback(_kstick)
    _ks.update(steps=sorted(steps), t0=time.time(), who=who, k=k)
