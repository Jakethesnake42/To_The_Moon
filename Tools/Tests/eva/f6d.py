# F6d test helpers (PIE, through the bridge: `import f6d`). Suit colours (UEvaCrewLookComponent) and the hull camera.
#   look_line(machine, who): what `who`'s pawn shows on `machine` ('server' / 'client'): body and arms materials, the
#     Crew* parts (visible, material per slot) and every other static mesh slot named PlayerColour / PlayerTrim /
#     TetherPair / UniformBand / UniformPiping.
#   cam_line(machine): the monitor's state on that machine (EvaStatus's hull cam line, plus the capture component).
import unreal
import cargo_driver as d

SLOTS = ('PlayerColour', 'PlayerTrim', 'TetherPair', 'UniformBand', 'UniformPiping')


def log(m):
    unreal.log('[F6D] ' + m)


def crew(machine):
    pc = d.pc(machine)
    return [c for c in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Character)
            if c.get_component_by_class(unreal.EvaCrewLookComponent) and c.get_editor_property('player_state')]


def copy(machine, who):
    """who's pawn in machine's world."""
    if machine == who:
        return d.pawn(who)
    if machine == 'server':
        return d.server_pawn(who)
    mine = d.pawn(machine)
    others = [c for c in crew(machine) if c != mine]
    return others[0] if others else None


def _mname(m):
    return m.get_name() if m else 'None'


def look_line(machine, who):
    p = copy(machine, who)
    if p is None:
        return '%s on %s: no pawn' % (who, machine)
    bits = []
    for sk in p.get_components_by_class(unreal.SkeletalMeshComponent):
        mats = sorted(set(_mname(m) for m in sk.get_materials()))
        bits.append('%s[%s]' % (sk.get_name().replace(' ', ''), ','.join(mats)))
    parts = []
    slots = []
    for c in p.get_components_by_class(unreal.StaticMeshComponent):
        n = c.get_name()
        mesh = c.get_editor_property('static_mesh')
        if mesh is None:
            continue
        names = [str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
        here = ['%s=%s' % (s, _mname(c.get_material(i))) for i, s in enumerate(names) if s in SLOTS]
        if n.startswith('Crew'):
            parts.append('%s%s(%s)' % (n[4:], '' if c.is_visible() else '-hidden', ' '.join(here)))
        elif here:
            slots.append('%s:%s%s(%s)' % (n, mesh.get_name(), '' if c.is_visible() else '-hidden', ' '.join(here)))
    for ism in p.get_components_by_class(unreal.InstancedStaticMeshComponent):
        mesh = ism.get_editor_property('static_mesh')
        if mesh:
            slots.append('ISM %s:%s x%d (%s)' % (ism.get_name(), mesh.get_name(), ism.get_instance_count(),
                                                 ' '.join(_mname(ism.get_material(i)) for i in range(ism.get_num_materials()))))
    return '%s on %s: %s | parts %s | slots %s' % (who, machine, ' '.join(bits), ' '.join(parts), ' '.join(slots))


def looks(tag=''):
    for m in ('server', 'client'):
        for w in ('server', 'client'):
            log('%s LOOK %s' % (tag, look_line(m, w)))


def monitor(machine):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.HullCamMonitor):
        return a
    return None


def selector(machine):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.HullCamSelector):
        return a
    return None


def cam_line(machine):
    m = monitor(machine)
    if m is None:
        return '%s: no monitor' % machine
    cap = m.get_component_by_class(unreal.SceneCaptureComponent2D)
    return '%s: capture every-frame %s on-move %s at %s rot %s' % (
        machine, cap.get_editor_property('capture_every_frame'),
        cap.get_editor_property('capture_on_movement'), cap.get_world_location(), cap.get_world_rotation())


def wall_scan(side=-1, y0=-2230, y1=-2660, step=10, zs=(60, 100, 150), machine='server'):
    """Jake's cockpit walls: at each Y from the bulkhead to the nose, sweep the player's capsule (radius 34, half height
    96, from the centre line toward side -1 port / +1 starboard) and line-trace the visible (complex) wall at a few
    heights. Logs where the capsule stops, the visible wall, and the gap between the capsule's edge and the nearest
    visible wall: about 0 = you touch the wall, > 5 cm = an invisible wall in front of it. Only the cockpit shell counts
    (seats, console and the rest are ignored)."""
    pc = d.pc(machine)
    w = pc.get_world()
    shell = [a for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.StaticMeshActor)
             if a.get_actor_label() in ('SL_CockpitShell',) or (a.static_mesh_component.get_editor_property('static_mesh') and
                 a.static_mesh_component.get_editor_property('static_mesh').get_name() == 'SM_Ship_CockpitShell')]
    if not shell:
        log('WALL no cockpit shell'); return
    sh = shell[0]
    ign = [a for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor) if a != sh]
    OT = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]
    cap_r, cap_h = 34.0, 96.0
    p = d.pawn(machine)
    caps = p.get_component_by_class(unreal.CapsuleComponent)
    if caps:
        cap_r, cap_h = caps.get_unscaled_capsule_radius(), caps.get_unscaled_capsule_half_height()
    rows = []
    y = y0
    worst = 0.0
    while y >= y1:
        s = unreal.Vector(0, y, 35 + cap_h + 2)
        e = unreal.Vector(side * 400, y, 35 + cap_h + 2)
        h = unreal.SystemLibrary.capsule_trace_single_for_objects(w, s, e, cap_r, cap_h, OT, False, ign, unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else (False,)
        stop = abs(t[4].x) if t[0] else None   # capsule centre where it stops on the collision hulls (t[4] = location)
        hc = unreal.SystemLibrary.capsule_trace_single_for_objects(w, s, e, cap_r, cap_h, OT, True, ign, unreal.DrawDebugTrace.NONE, True)
        tc = hc.to_tuple() if hc else (False,)
        cstop = abs(tc[4].x) if tc[0] else None   # ... and where it would stop on the visible (complex) triangles
        vis = []
        for z in zs:
            lh = unreal.SystemLibrary.line_trace_single_for_objects(w, unreal.Vector(0, y, z), unreal.Vector(side * 400, y, z), OT, True, ign,
                                                                   unreal.DrawDebugTrace.NONE, True)
            lt = lh.to_tuple() if lh else (False,)
            vis.append(abs(lt[4].x) if lt[0] else None)
        vmin = min(v for v in vis if v is not None) if any(v is not None for v in vis) else None
        gap = (cstop - stop) if (stop is not None and cstop is not None) else None   # > 0: stopped short of the visible wall
        if gap is not None:
            worst = max(worst, gap)
        rows.append('y %d capsule stops %s (visible-wall stop %s) | visible at z %s: %s | gap %s' % (y, '%.1f' % stop if stop else '-', '%.1f' % cstop if cstop else '-', '/'.join(str(z) for z in zs),
                    '/'.join('%.1f' % v if v else '-' for v in vis), '%.1f' % gap if gap is not None else '-'))
        y -= step
    for r in rows:
        log('WALL %s %s' % ('port' if side < 0 else 'stbd', r))
    log('WALL %s worst gap %.1f cm (capsule r %.0f hh %.0f)' % ('port' if side < 0 else 'stbd', worst, cap_r, cap_h))


def wall_profile(y, machine='server', z0=40, z1=235, dz=15):
    """Simple (collision hull) vs visible (complex) wall X on both sides at world Y y, every dz cm of height."""
    pc = d.pc(machine)
    w = pc.get_world()
    sh = [a for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.StaticMeshActor)
          if a.static_mesh_component.get_editor_property('static_mesh') and
          a.static_mesh_component.get_editor_property('static_mesh').get_name() == 'SM_Ship_CockpitShell'][0]
    ign = [a for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor) if a != sh]
    OT = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]
    for z in range(z0, z1 + 1, dz):
        row = []
        for side in (-1, 1):
            for cx in (False, True):
                h = unreal.SystemLibrary.line_trace_single_for_objects(w, unreal.Vector(0, y, z), unreal.Vector(side * 400, y, z), OT, cx, ign,
                                                                      unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else (False,)
                row.append('%.1f' % abs(t[4].x) if t[0] else '-')
        log('PROFILE y %d z %d port hull %s visible %s | stbd hull %s visible %s' % (y, z, row[0], row[1], row[2], row[3]))


def _short(n):
    return n.replace('MI_SuitTrim_', 't:').replace('MI_Suit_', '').replace('MI_Manny_0', 'Manny').replace('_New', '')


def brief_line(machine, who):
    """Compact: body/arms materials, visible Crew parts with their first slot colour, uniform band, tether colour."""
    p = copy(machine, who)
    if p is None:
        return '%s@%s none' % (who, machine)
    sk = {c.get_name().replace(' ', ''): sorted(set(_short(_mname(m)) for m in c.get_materials())) for c in p.get_components_by_class(unreal.SkeletalMeshComponent)}
    vis, hid = [], []
    band = teth = ''
    for c in p.get_components_by_class(unreal.StaticMeshComponent):
        n = c.get_name()
        mesh = c.get_editor_property('static_mesh')
        if not mesh:
            continue
        names = [str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
        if n.startswith('Crew'):
            tag = n[4:] + '=' + '/'.join(_short(_mname(c.get_material(i))) for i, s in enumerate(names) if s in SLOTS)
            (vis if c.is_visible() else hid).append(tag)
        elif 'PlayerColour' in names and c.is_visible():
            teth += ' %s:%s=%s' % (n, mesh.get_name()[3:], '/'.join(_short(_mname(c.get_material(i))) for i, s in enumerate(names) if s in SLOTS))
    for ism in p.get_components_by_class(unreal.InstancedStaticMeshComponent):
        if ism.get_instance_count() and 'Tether_Segment' in str(ism.get_editor_property('static_mesh').get_name()):
            teth += ' %s x%d=%s' % (ism.get_name(), ism.get_instance_count(), '/'.join(_short(_mname(ism.get_material(i))) for i in range(1, ism.get_num_materials())))
    return '%s@%s body %s arms %s | shown %s | hidden %d |%s' % (who, machine, ','.join(sk.get('CharacterMesh0', [])), ','.join(sk.get('FirstPersonMesh', [])),
                                                        ' '.join(vis), len(hid), teth)


def briefs(tag=''):
    for m in ('server', 'client'):
        for w in ('server', 'client'):
            log('%s BRIEF %s' % (tag, brief_line(m, w)))


import time
CH = {0: 'AUTO', 1: 'DOOR', 2: 'TAIL', 3: 'PORT', 4: 'STBD'}


def cam_state(machine):
    """(knob channel param on the screen, PowerOn, Roll, the camera the capture sits at, its distance)."""
    m = monitor(machine)
    if m is None:
        return None
    mesh = [c for c in m.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'MonitorMesh']
    ch = po = ro = -1.0
    if mesh:
        mat = mesh[0].get_material(1)
        if isinstance(mat, unreal.MaterialInstanceDynamic):
            ch = mat.get_scalar_parameter_value('Channel')
            po = mat.get_scalar_parameter_value('PowerOn')
            ro = mat.get_scalar_parameter_value('Roll')
    cap = m.get_component_by_class(unreal.SceneCaptureComponent2D)
    at, best = '-', 1e9
    if cap:
        cl = cap.get_world_location()
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.HullCamMount):
            dd = (a.get_actor_location() - cl).length()
            if dd < best:
                best, at = dd, a.get_actor_label() or a.get_name()
    return ch, po, ro, at, best


_cm = {}
_cm_h = {}


def cam_mon(secs=20.0, every=0.5, tag='CAM', who='client'):
    """Every 'every' s: on both machines the screen's Channel / PowerOn / Roll and the camera the capture sits at; and
    where `who` is (server world). Logs a line when anything changes, plus a heartbeat every 2 s."""
    _cm.clear()
    _cm.update(dict(t1=time.time() + secs, next=0.0, every=every, tag=tag, who=who, last=None, beat=0.0))
    if 'h' not in _cm_h:
        _cm_h['h'] = unreal.register_slate_post_tick_callback(_cmtick)


def _cmtick(dt):
    if not _cm:
        return
    now = time.time()
    if now > _cm['t1']:
        log('CAMMON %s end' % _cm['tag'])
        _cm.clear()
        return
    if now < _cm['next']:
        return
    _cm['next'] = now + _cm['every']
    try:
        parts = []
        key = []
        for m in ('server', 'client'):
            s = cam_state(m)
            if s is None:
                parts.append('%s none' % m)
                continue
            ch, po, ro, at, dist = s
            parts.append('%s ch %s power %.2f roll %.2f cap@%s' % (m, CH.get(int(round(ch)), ch), po, ro, at.replace('HC_Cam_', '')))
            key.append((int(round(ch)), round(po, 1) > 0.5, at))
        p = d.server_pawn(_cm['who']).get_actor_location()
        line = '%s | %s at (%.0f,%.0f,%.0f)' % (' | '.join(parts), _cm['who'], p.x, p.y, p.z)
        if key != _cm['last'] or now - _cm['beat'] > 2.0:
            log('CAMMON %s %s%s' % (_cm['tag'], '* ' if key != _cm['last'] else '  ', line))
            _cm['last'] = key
            _cm['beat'] = now
    except Exception as ex:
        log('CAMMON error %s' % ex)
        _cm.clear()


def knob(machine):
    """The selector's knob (MovingMesh) relative yaw/pitch/roll on this machine."""
    s = selector(machine)
    if s is None:
        return 'none'
    for c in s.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name() == 'MovingMesh':
            r = c.get_editor_property('relative_rotation')
            return '(%.0f,%.0f,%.0f)' % (r.pitch, r.yaw, r.roll)
    return 'no MovingMesh'


def knobs(tag=''):
    log('%s KNOB server %s | client %s | screen server %s client %s' % (tag, knob('server'), knob('client'),
        str(cam_state('server')[:3]), str(cam_state('client')[:3])))


def feed_png(machine, name, folder='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6d/feed'):
    """Export this machine's Hull-O-Vision render target (the raw feed, before the CRT screen material) to
    <folder>/<name>.png (export_render_target writes HDR targets as .hdr; logs what it wrote)."""
    m = monitor(machine)
    if m is None:
        log('FEED %s: no monitor' % machine); return
    caps = m.get_components_by_class(unreal.SceneCaptureComponent2D)
    rt = caps[0].get_editor_property('texture_target') if caps else None
    if rt is None:
        log('FEED %s: no render target' % machine); return
    unreal.RenderingLibrary.export_render_target(m, rt, folder, name)
    log('FEED %s -> %s/%s (%dx%d, format %s, exposure %.2f)' % (machine, folder, name, rt.size_x, rt.size_y,
        rt.get_editor_property('render_target_format'), m.get_editor_property('feed_exposure_bias')))
