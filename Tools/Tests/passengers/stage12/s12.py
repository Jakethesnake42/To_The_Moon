"""Stage 12 (moods) test helpers on top of cargo_driver / pf_driver / px (editor-operator).
Everything logs as "LogPython: [S12] ...". Load with: import s12 (after px_lib.sh's loadpx)."""
import math
import time
import unreal
import cargo_driver as d
import pf_driver as p
import px


def log(msg):
    unreal.log("[S12] " + msg)


def _f(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def _tex(comp):
    try:
        if not comp:
            return 'nocomp'
        els = comp.get_editor_property('elements')
        m = els[0].get_editor_property('material') if els else None
        vis = '' if comp.is_visible() and not comp.get_editor_property('hidden_in_game') else '(hidden)'
        if isinstance(m, unreal.MaterialInstance):
            t = m.get_texture_parameter_value('Icon')
            return vis + (t.get_name() if t else m.get_name())
        return vis + (m.get_name() if m else 'nomat')
    except Exception as e:
        return 'err:%s' % e


def _txt(comp):
    if not comp or not comp.is_visible():
        return ''
    return str(comp.get_editor_property('text')).replace('\n', ' / ')


def mood(tag='', ids=None):
    """Both worlds: per passenger the face icon texture, want icon, band text, speech line, attach parent."""
    lines = ['MOOD %s' % tag]
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
        except Exception:
            continue
        lines.append(' %s:' % name)
        for pid, a in sorted(px.pax(pc).items()):
            if ids and pid not in ids:
                continue
            par = a.get_attach_parent_actor()
            mi, wi = a.get_editor_property('MoodIcon'), a.get_editor_property('WantIcon')
            mesh = a.get_editor_property('Mesh')
            lines.append('  %s %s face=%s want=%s text=[%s] speech=[%s] on=%s meshZ=%.0f' % (
                pid, _f(a.get_actor_location()), _tex(mi), _tex(wi), _txt(a.get_editor_property('MoodText')),
                _txt(a.get_editor_property('SpeechText')), par.get_actor_label() if par else None,
                mesh.get_world_location().z if mesh else 0))
    log('\n'.join(lines))


def cups(tag=''):
    lines = ['CUPS %s' % tag]
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
        except Exception:
            continue
        cs = unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.PaperCup)
        lines.append(' %s: %d cups' % (name, len(cs)))
        for c in cs:
            m = c.get_editor_property('CrateMesh')
            v = m.get_physics_linear_velocity()
            lines.append('  %s at %s v %.0f sim %s' % (c.get_name(), _f(c.get_actor_location()), v.length(), m.is_simulating_physics()))
    log('\n'.join(lines))


def lamps(tag=''):
    lines = ['LAMPS %s' % tag]
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
        except Exception:
            continue
        row = []
        for sid, s in sorted(px.seats(pc).items()):
            l = s.get_editor_property('CallLamp')
            row.append('%s=%s' % (sid, l.static_mesh.get_name().replace('SM_Cabin_Seat_CallLamp', '') if l and l.static_mesh else None))
        lines.append(' %s: %s' % (name, ' '.join(row)))
    log('\n'.join(lines))


def switch(tag=''):
    lines = ['SWITCH %s' % tag]
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
        except Exception:
            continue
        for s in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.SeatBeltSignSwitch):
            mm, rl = s.get_editor_property('MovingMesh'), s.get_editor_property('RepeaterLamp')
            lines.append(' %s: arm pitch %.0f repeater %s' % (name, mm.relative_rotation.pitch, rl.static_mesh.get_name() if rl.static_mesh else None))
        for sg in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.SeatBeltSign):
            comps = [c for c in sg.get_components_by_class(unreal.StaticMeshComponent) if c.is_visible() and c.static_mesh]
            lines.append(' %s sign: %s' % (name, ','.join(c.static_mesh.get_name() for c in comps)))
    log('\n'.join(lines))


def use_pax(name, pid, hold=0.6, dz=20.0):
    """Aim at passenger pid (kept aimed at its current spot) and press E for hold s, 0.25 s later."""
    a = px.pax(d.pc(name))[pid]
    l = a.get_actor_location()
    d.look_at(name, (l.x, l.y, l.z + dz), keep=True)
    p._later.append((time.time() + 0.25, name, hold))
    p._install()
    log('%s use %s for %.2fs' % (name, pid, hold))


def use_at(name, label, hold=0.2):
    p.use(name, label, hold)


# ---- held cup jitter: cup position in the holder's view frame, every frame, on the holder's machine and the server
_j = {}   # stays empty: callbacks registered by older loads of this module read it and do nothing
_cj = {}
_jh = [None]


def cupjit(name, seconds=4.0, tag=''):
    _cj.clear()
    _cj.update(dict(name=name, until=time.time() + seconds, tag=tag, rows={'own': [], 'server': []}, gap=[]))
    # One callback across module reloads: an old one would keep running the old code on the new globals
    import sys
    old = getattr(sys, '_s12_jtick_handle', None)
    if old is not None:
        unreal.unregister_slate_post_tick_callback(old)
    sys._s12_jtick_handle = unreal.register_slate_post_tick_callback(_jtick)
    log('CUPJIT %s start %s %.1fs' % (tag, name, seconds))


def _rel(pc, pawn, cup):
    cam = pc.player_camera_manager if pc else None
    t = pawn.get_actor_transform() if not cam else unreal.Transform(cam.get_camera_location(), cam.get_camera_rotation(), unreal.Vector(1, 1, 1))
    return t.inverse_transform_location(cup.get_actor_location())


def _jtick(dt):
    if not _cj:
        return
    try:
        name = _cj['name']
        own = d.pc(name)
        sv = d.pc('server')
        oc = unreal.GameplayStatics.get_all_actors_of_class(own, unreal.PaperCup)
        sc = unreal.GameplayStatics.get_all_actors_of_class(sv, unreal.PaperCup)
        opawn = own.get_controlled_pawn()
        spawn = d.server_pawn(name)
        def nearest(cs, pw, key):
            # lock onto the cup nearest the holder at the first sample (a dropped cup nearby must not take over)
            if key not in _cj:
                c = min(cs, key=lambda c: (c.get_actor_location() - pw.get_actor_location()).length()) if cs else None
                _cj[key] = c.get_name() if c else None
            return next((c for c in cs if c.get_name() == _cj[key]), None)
        co, cs_ = nearest(oc, opawn, 'own_cup'), nearest(sc, spawn, 'srv_cup')
        if co:
            _cj['rows']['own'].append(_rel(own, opawn, co))
        if cs_:
            _cj['rows']['server'].append(_rel(None if name != 'server' else sv, spawn, cs_))
        if co and cs_:
            _cj['gap'].append((co.get_actor_location() - cs_.get_actor_location()).length())
    except Exception as e:
        log('cupjit err %s' % e)
    if time.time() >= _cj['until']:
        lines = ['CUPJIT %s done (%s, cup %s)' % (_cj['tag'], _cj['name'], _cj.get('own_cup'))]
        for k, rows in _cj['rows'].items():
            if len(rows) < 3:
                lines.append('  %s: %d samples' % (k, len(rows))); continue
            steps = [(rows[i] - rows[i - 1]).length() for i in range(1, len(rows))]
            acc = [(rows[i] - rows[i - 1] * 2 + rows[i - 2]).length() for i in range(2, len(rows))]
            mean = sum(steps) / len(steps)
            big = [i for i, st in enumerate(steps) if st > 3.0]
            lines.append('  %s: n %d rel first %s last %s | frame step mean %.2f max %.2f cm (frames > 3 cm: %d, at %s) | 2nd diff max %.2f cm' % (
                k, len(rows), _f(rows[0]), _f(rows[-1]), mean, max(steps), len(big), big[:8], max(acc)))
        if _cj['gap']:
            g = _cj['gap']
            lines.append('  server-vs-own cup gap: mean %.1f max %.1f cm' % (sum(g) / len(g), max(g)))
        log('\n'.join(lines))
        _cj.clear()


def icon_bright(v):
    """Test only: set Brightness on every passenger icon MID in both worlds."""
    n = 0
    for name in ('server', 'client'):
        for a in px.pax(d.pc(name)).values():
            for c in (a.get_editor_property('MoodIcon'), a.get_editor_property('WantIcon')):
                for e in c.get_editor_property('elements'):
                    m = e.get_editor_property('material')
                    if isinstance(m, unreal.MaterialInstanceDynamic):
                        m.set_scalar_parameter_value('Brightness', v); n += 1
    log('icon brightness %.2f on %d MIDs' % (v, n))
