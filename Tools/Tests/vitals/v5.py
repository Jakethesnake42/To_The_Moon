"""Stage 17 V5 editor round helpers (editor-operator). Editor-world Niagara check for NS_DizzyStars, placement and
physics-asset helpers. Import from the bridge: import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import v5"""
import unreal

NS = '/Game/Art/FirstPlayable/FX/NS_DizzyStars'


def log(s):
    unreal.log('[V5] ' + s)


def ed_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def stars_spawn(z=9500.0):
    w = ed_world()
    c = unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, unreal.load_asset(NS), unreal.Vector(0, 0, z),
                                                               unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), True, True)
    log('STARS_SPAWN %s active %s' % (c.get_name() if c else None, c.is_active() if c else None))


def ed_fx_clear():
    w = ed_world(); n = 0
    for c in unreal.ObjectIterator(unreal.NiagaraComponent):
        try:
            if c.get_world() == w and (c.get_owner() is None or isinstance(c.get_owner(), unreal.WorldSettings)):
                c.deactivate(); c.destroy_component(c); n += 1
        except Exception:
            pass
    log('ED_FX_CLEAR %d' % n)


def load_map(path):
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(path)
    log('MAP ' + ed_world().get_path_name())


def racks():
    """Every placed ASpareAirRack: transform, the art mesh's component transform, its sockets and the hooked tools."""
    w = ed_world()
    out = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        if 'SpareAirRack' not in a.get_class().get_name():
            continue
        out.append(a)
        log('RACK %s at %s rot %s' % (a.get_name(), a.get_actor_location(), a.get_actor_rotation()))
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.get_editor_property('static_mesh')
            log('  COMP %s mesh %s rel %s %s scale %s vis %s world %s' % (c.get_name(), m.get_name() if m else None,
                c.get_editor_property('relative_location'), c.get_editor_property('relative_rotation'),
                c.get_editor_property('relative_scale3d'), c.is_visible(), c.get_world_location()))
    return out


def mesh_info(path='/Game/Art/FirstPlayable/Meshes/SM_SpareAirRack'):
    m = unreal.load_asset(path)
    b = m.get_bounding_box()
    log('MESH %s bounds min %s max %s' % (m.get_name(), b.min, b.max))
    for n in ('Bay_0', 'Bay_1', 'Bay_2', 'Tag'):
        s = m.find_socket(n)
        if s:
            log('  SOCKET %s at %s rot %s' % (n, s.relative_location, s.relative_rotation))


def wall(x0, y, zs, x1, ignore=None):
    """Trace from (x0,y,z) to (x1,y,z) for each z in the editor world: hit point, normal and actor (the hold wall's tangent)."""
    w = ed_world()
    ig = [ignore] if ignore else []
    for z in zs:
        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x0, y, z), unreal.Vector(x1, y, z),
                                                   unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ig,
                                                   unreal.DrawDebugTrace.NONE, True)
        if h:
            t = h.to_tuple()
            log('WALL z %.0f hit %s normal %s actor %s comp %s' % (z, t[4], t[7], t[9].get_name() if t[9] else None,
                                                                 t[10].get_name() if t[10] else None))
        else:
            log('WALL z %.0f no hit' % z)


def rack(name):
    for a in unreal.GameplayStatics.get_all_actors_of_class(ed_world(), unreal.Actor):
        if a.get_name() == name:
            return a


def move_rack(name, x, y, z, pitch, yaw, roll):
    """Move a placed rack and force the map save (a Python move alone doesn't dirty the map, Gotchas 25 Dec)."""
    a = rack(name)
    a.modify()
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), False, True)
    ok = unreal.EditorLoadingAndSavingUtils.save_packages([ed_world().get_outermost()], False)
    log('MOVED %s to %s %s saved %s' % (name, a.get_actor_location(), a.get_actor_rotation(), ok))


HINGES = ('calf_l', 'calf_r', 'lowerarm_l', 'lowerarm_r')


def crew_pa():
    """The crew character mesh's physics asset (BP_FirstPersonCharacter's third-person mesh)."""
    bp = unreal.load_object(None, '/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C')
    cdo = unreal.get_default_object(bp)
    m = cdo.get_editor_property('mesh')
    sk = m.get_editor_property('skeletal_mesh_asset') if hasattr(m, 'get_skeletal_mesh_asset') else m.get_editor_property('skeletal_mesh')
    pa = m.get_editor_property('physics_asset_override') or sk.get_editor_property('physics_asset')
    log('CREWPA mesh %s pa %s' % (sk.get_path_name(), pa.get_path_name()))
    return pa


def hinge_templates(pa):
    out = {}
    for t in unreal.ObjectIterator(unreal.PhysicsConstraintTemplate):
        if t.get_outer() == pa:
            ci = t.get_editor_property('default_instance')
            b1 = str(ci.get_editor_property('constraint_bone1'))
            if b1 in HINGES:
                out[b1] = t
    return out


def hinge_dump(pa=None):
    pa = pa or crew_pa()
    for b, t in sorted(hinge_templates(pa).items()):
        ci = t.get_editor_property('default_instance')
        pr = ci.get_editor_property('profile_instance')
        cone = pr.get_editor_property('cone_limit'); tw = pr.get_editor_property('twist_limit')
        log('HINGE %s parent %s swing1 %s %.0f swing2 %s %.0f twist %s %.0f offset %s' % (
            b, ci.get_editor_property('constraint_bone2'),
            cone.get_editor_property('swing1_motion'), cone.get_editor_property('swing1_limit_degrees'),
            cone.get_editor_property('swing2_motion'), cone.get_editor_property('swing2_limit_degrees'),
            tw.get_editor_property('twist_motion'), tw.get_editor_property('twist_limit_degrees'),
            ci.get_editor_property('angular_rotation_offset')))


def pa_subobjects(path='/Game/Characters/Mannequins/Rigs/PA_Mannequin.PA_Mannequin'):
    pa = unreal.load_asset(path)
    n = 0
    for o in unreal.ObjectIterator(unreal.Object):
        try:
            if o.get_outer() == pa and 'Constraint' in o.get_class().get_name():
                log('PASUB %s' % o.get_path_name()); n += 1
        except Exception:
            pass
    log('PASUB count %d' % n)


# PA_Mannequin hinge frames (from the asset, ObjectTools get_properties DefaultInstance): child pri1/sec1 in the child bone's
# space, parent pri2/sec2 in the parent bone's space. Twist (about pri) is the bend axis on all four.
HFRAMES = {
    'calf_l': ('thigh_l', (0, 0, 1), (-1, 0, 0), (0, 0, 1), (-0.42, -0.91, 0)),
    'calf_r': ('thigh_r', (0.18, 0.05, 0.98), (0.98, 0.03, -0.19), (0.05, 0, 1), (0.38, 0.92, -0.02)),
    'lowerarm_l': ('upperarm_l', (0.06, -0.11, 0.99), (1, 0.02, -0.06), (0.11, -0.05, 0.99), (0.01, 1, 0.05)),
    'lowerarm_r': ('upperarm_r', (0, 0, -1), (-1, 0, 0), (0, 0, -1), (-0.36, -0.93, 0)),
}


def _v(t):
    return unreal.Vector(*t)


def twist_deg(mesh, child):
    """The hinge's twist angle (deg) of child against its parent in the constraint frames, as Chaos measures it (sec1 vs sec2)."""
    import math
    par, p1, s1, p2, s2 = HFRAMES[child]
    tc = mesh.get_socket_transform(child, unreal.RelativeTransformSpace.RTS_WORLD)
    tp = mesh.get_socket_transform(par, unreal.RelativeTransformSpace.RTS_WORLD)
    P = unreal.MathLibrary.transform_direction(tp, _v(p2)).normal()
    A = unreal.MathLibrary.transform_direction(tc, _v(s1))
    B = unreal.MathLibrary.transform_direction(tp, _v(s2))
    A = (A - P * A.dot(P)).normal(); B = (B - P * B.dot(P)).normal()
    return math.degrees(math.atan2(B.cross(A).dot(P), A.dot(B)))


def hinge_angles(pawn, tag=''):
    m = pawn.get_editor_property('mesh')
    log('HANGLES %s %s %s' % (tag, pawn.get_name(), ' '.join('%s %.1f' % (b, twist_deg(m, b)) for b in HFRAMES)))


class _RefMesh:
    """Duck-types get_socket_transform from the skeleton's reference pose (component space), for twist_deg."""
    def __init__(self, skel='/Game/Characters/Mannequins/Meshes/SK_Mannequin'):
        self.pose = unreal.AnimPoseExtensions.get_reference_pose(unreal.load_asset(skel))

    def get_socket_transform(self, bone, space):
        return unreal.AnimPoseExtensions.get_bone_pose(self.pose, bone, unreal.AnimPoseSpaces.WORLD)


def ref_angles():
    m = _RefMesh()
    log('HANGLES ref %s' % ' '.join('%s %.1f' % (b, twist_deg(m, b)) for b in HFRAMES))


class _AnimMesh(_RefMesh):
    def __init__(self, seq, t):
        a = unreal.load_asset(seq)
        self.pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(a, t, unreal.AnimPoseEvaluationOptions())


def anim_angles(seq, n=8):
    a = unreal.load_asset(seq)
    L = a.get_editor_property('sequence_length') if hasattr(a, 'sequence_length') else unreal.AnimationLibrary.get_sequence_length(a)
    for i in range(n):
        t = L * i / n
        m = _AnimMesh(seq, t)
        log('HANGLES %s t %.2f %s' % (a.get_name(), t, ' '.join('%s %.1f' % (b, twist_deg(m, b)) for b in HFRAMES)))


def hinge_stress(pawn, secs=4.0, kick=600.0, tag='stress'):
    """Kick the limp body's calves, feet, forearms and hands every 0.4 s in random directions (velocity change, cm/s) and
    log each hinge's min and max twist (deg) over every frame: the ragdoll's real one-way range."""
    import builtins, random, time
    m = pawn.get_editor_property('mesh')
    rng = {b: [999.0, -999.0] for b in HFRAMES}
    st = {'t0': time.time(), 'next': 0.0, 'n': 0}
    old = getattr(builtins, '_v5_stress', None)
    if old:
        unreal.unregister_slate_post_tick_callback(old)

    def tick(dt):
        t = time.time() - st['t0']
        if t >= st['next']:
            st['next'] += 0.4
            for b in ('foot_l', 'foot_r', 'hand_l', 'hand_r', 'calf_l', 'calf_r'):
                v = unreal.Vector(random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-0.3, 1)).normal() * kick
                m.add_impulse(v, b, True)
        for b in HFRAMES:
            a = twist_deg(m, b); r = rng[b]; r[0] = min(r[0], a); r[1] = max(r[1], a)
        st['n'] += 1
        if t > secs:
            unreal.unregister_slate_post_tick_callback(builtins._v5_stress); builtins._v5_stress = None
            log('HSTRESS %s %s frames %d %s' % (tag, pawn.get_name(), st['n'], ' '.join('%s %.1f..%.1f' % (b, r[0], r[1]) for b, r in rng.items())))
    builtins._v5_stress = unreal.register_slate_post_tick_callback(tick)


def body(machine, name):
    """A crew character by its SERVER actor name, in that machine's PIE world (a dead body has no controller). Replicated
    actor names differ between machines, so on a client this is the crew character nearest the server copy."""
    import cargo_driver as d
    srv = None
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character):
        if c.get_name() == name:
            srv = c
    if machine == 'server' or not srv:
        return srv
    sps = srv.get_editor_property('player_state')
    if sps:
        for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
            cps = c.get_editor_property('player_state')
            if cps and cps.get_player_name() == sps.get_player_name():
                return c
    # no player state (a body whose player left): the crew character nearest the server copy (can pick the wrong one under lag)
    loc = srv.get_actor_location()
    best = None
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
        if 'FirstPerson' in c.get_class().get_name() and (best is None or (c.get_actor_location() - loc).length() < (best.get_actor_location() - loc).length()):
            best = c
    return best


def wavewatch(tag, secs=4.0, every=3, machines=('server', 'client')):
    """au.Debug.ListWaves on each machine's own world every `every` frames for `secs` s: one-shots (no AudioComponent)
    show in the log between 'WAVES <tag> <machine> t' and 'Total:'. Parse with wave_parse.py."""
    import builtins, time, cargo_driver as d
    old = getattr(builtins, '_v5_waves', None)
    if old:
        unreal.unregister_slate_post_tick_callback(old)
    st = {'t0': time.time(), 'f': 0}

    def tick(dt):
        st['f'] += 1
        t = time.time() - st['t0']
        if st['f'] % every == 0:
            for m in machines:
                try:
                    w = d.pc(m).get_world()
                except Exception:
                    continue
                unreal.log('WAVES %s %s %.2f' % (tag, m, t))
                unreal.SystemLibrary.execute_console_command(w, 'au.Debug.ListWaves')
        if t > secs:
            unreal.unregister_slate_post_tick_callback(builtins._v5_waves); builtins._v5_waves = None
            unreal.log('WAVES %s done' % tag)
    builtins._v5_waves = unreal.register_slate_post_tick_callback(tick)


BONES = ('pelvis', 'spine_05', 'head', 'hand_l', 'hand_r', 'foot_l', 'foot_r', 'lowerarm_l', 'calf_r')


def settle(tag, name, secs=5.0, machines=('server', 'client')):
    """Every frame, each listed bone of body `name` on each machine: speed (cm/s). Writes <OUT>/<tag>_<machine>.csv
    (t, max bone speed, pelvis z, hand z avg, actor speed) and logs settle time (max speed < 8 cm/s for good), the largest
    speed after it (a twitch), and the closest hand/foot to the torso axis (limbs through the torso)."""
    import builtins, time, csv, math, os
    out = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals5/data'
    os.makedirs(out, exist_ok=True)
    old = getattr(builtins, '_v5_settle', None)
    if old:
        unreal.unregister_slate_post_tick_callback(old)
    st = {'t0': time.time(), 'prev': {}, 'rows': {m: [] for m in machines}}

    def tick(dt):
        t = time.time() - st['t0']
        for mch in machines:
            b = body(mch, name)
            if not b:
                continue
            m = b.get_editor_property('mesh')
            pos = {bn: m.get_socket_location(bn) for bn in BONES}
            pv = st['prev'].get(mch)
            if pv and dt > 0:
                sp = max((pos[bn] - pv[1][bn]).length() / max(t - pv[0], 1e-3) for bn in BONES)
                pel, sp5 = pos['pelvis'], pos['spine_05']
                ax = (sp5 - pel).normal(); L = (sp5 - pel).length()
                near = 999.0
                for bn in ('hand_l', 'hand_r', 'foot_l', 'foot_r'):
                    v = pos[bn] - pel; s = max(0.0, min(L, v.dot(ax))); near = min(near, (v - ax * s).length())
                st['rows'][mch].append((round(t, 3), round(sp, 1), round(pel.z, 1), round((pos['hand_l'].z + pos['hand_r'].z) / 2, 1), round(near, 1)))
            st['prev'][mch] = (t, pos)
        if t > secs:
            unreal.unregister_slate_post_tick_callback(builtins._v5_settle); builtins._v5_settle = None
            for mch, rows in st['rows'].items():
                with open('%s/%s_%s.csv' % (out, tag, mch), 'w', newline='') as f:
                    w = csv.writer(f); w.writerow(['t', 'maxspeed', 'pelvis_z', 'hand_z', 'limb_to_torso']); w.writerows(rows)
                setl = None
                for i in range(len(rows)):
                    if all(r[1] < 8.0 for r in rows[i:]):
                        setl = rows[i][0]; break
                after = max([r[1] for r in rows if setl is not None and r[0] > setl] or [0])
                twitch = max([r[1] for r in rows if r[0] > 1.5] or [0])
                log('SETTLE %s %s frames %d settled(<8cm/s for good) at %s s | max after 1.5 s %.1f cm/s | min limb-to-torso %.1f cm | pelvis z %.1f..%.1f hand z %.1f..%.1f' % (
                    tag, mch, len(rows), setl, twitch, min(r[4] for r in rows), min(r[2] for r in rows), max(r[2] for r in rows),
                    min(r[3] for r in rows), max(r[3] for r in rows)))
    builtins._v5_settle = unreal.register_slate_post_tick_callback(tick)


def arm_angles(machine, name, tag=''):
    """Each upper arm's angle from the torso's down direction (0 = hanging at the side, 90 = straight out), and the body's speed."""
    import math
    b = body(machine, name); m = b.get_editor_property('mesh')
    pel, sp = m.get_socket_location('pelvis'), m.get_socket_location('spine_05')
    down = (pel - sp).normal()
    out = []
    for s in ('l', 'r'):
        u = (m.get_socket_location('lowerarm_' + s) - m.get_socket_location('upperarm_' + s)).normal()
        out.append('%s %.0f' % (s, math.degrees(math.acos(max(-1, min(1, u.dot(down)))))))
    v = b.get_velocity()
    log('ARMS %s %s %s at %s speed %.1f cm/s' % (tag, machine, ' '.join(out), b.get_actor_location(), v.length()))


def cans(machine='server'):
    import cargo_driver as d
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Actor):
        if 'AirCanister' in a.get_class().get_name():
            l = a.get_actor_location()
            log('CAN %s %s at (%.0f,%.0f,%.0f)' % (machine, a.get_name(), l.x, l.y, l.z))


def aimtrace(machine='server', body_name='BP_FirstPersonCharacter_C_1'):
    # replicate TTMVitalsView::FindAimedCrew's sight test from the host's camera to the limp body's pelvis
    import cargo_driver as d
    pc = d.pc(machine); h = pc.get_controlled_pawn(); b = body(machine, body_name)
    cam = pc.player_camera_manager
    vl = cam.get_camera_location(); vr = cam.get_camera_rotation()
    pel = b.get_editor_property('mesh').get_socket_location('pelvis')
    fwd = vr.get_forward_vector(); to = pel - vl; along = to.dot(fwd)
    perp = (to - fwd * along).length()
    held = [a for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor) if 'AirCanister' in a.get_class().get_name()]
    hit = unreal.SystemLibrary.line_trace_single(pc, vl, pel, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [h, b] + held,
                                                 unreal.DrawDebugTrace.NONE, True)
    t = hit.to_tuple() if hit else None
    log('AIMTRACE cam %s pel %s dist %.0f along %.0f perp %.0f cap %.0f' % (vl, pel, to.length(), along, perp, b.capsule_component.get_scaled_capsule_radius()))
    if t:
        log('AIMTRACE blocked=%s actor %s comp %s at %s' % (t[0], t[9].get_name() if t[9] else None, t[10].get_name() if t[10] else None, t[4]))


def emptytag(machine='server', can='AirCanisterTool_0'):
    import cargo_driver as d
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Actor):
        if 'AirCanister' in a.get_class().get_name() and (machine != 'server' or a.get_name() == can):
            for c in list(a.get_components_by_class(unreal.TextRenderComponent)) + [x for x in a.get_components_by_class(unreal.StaticMeshComponent) if 'Tag' in x.get_name()]:
                l = c.get_world_location(); f = c.get_forward_vector()
                log('ETAG %s %s %s visible %s hiddenInGame %s at (%.0f,%.0f,%.0f) fwd (%.2f,%.2f,%.2f)' % (machine, a.get_name(), c.get_name(),
                    c.is_visible(), c.get_editor_property('hidden_in_game'), l.x, l.y, l.z, f.x, f.y, f.z))


def can_parts(machine='server', can='AirCanisterTool_0'):
    import cargo_driver as d
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Actor):
        if a.get_name() == can:
            for c in a.get_components_by_class(unreal.StaticMeshComponent):
                o, e, r = unreal.SystemLibrary.get_component_bounds(c)
                m = c.static_mesh
                log('PART %s %s mesh %s vis %s origin (%.1f,%.1f,%.1f) extent (%.1f,%.1f,%.1f) scale %s' % (machine, c.get_name(),
                    m.get_name() if m else None, c.is_visible(), o.x, o.y, o.z, e.x, e.y, e.z, c.get_world_scale()))


def aimdist(machine='server', pitches=(-2, -5, -8, -12, -18, -25), yaws=(-90, 90, 0, 180)):
    # distance from machine's camera to the first Visibility hit for each view (for the heckle 5 m / 20 m spots)
    import cargo_driver as d
    pc = d.pc(machine); h = pc.get_controlled_pawn(); cam = pc.player_camera_manager.get_camera_location()
    for y in yaws:
        row = []
        for p in pitches:
            f = unreal.Rotator(roll=0, pitch=p, yaw=y).get_forward_vector()
            hit = unreal.SystemLibrary.line_trace_single(pc, cam, cam + f * 5000, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [h],
                                                         unreal.DrawDebugTrace.NONE, True)
            t = hit.to_tuple() if hit else None
            row.append('p%d:%s' % (p, ('%.0f' % ((t[4] - cam).length())) if t and t[0] else '-'))
        log('AIMDIST %s yaw %d %s' % (machine, y, ' '.join(row)))


def crew_list(machine='server'):
    import cargo_driver as d
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
        if 'FirstPerson' in a.get_class().get_name():
            l = a.get_actor_location(); ps = a.get_editor_property('player_state')
            log('CREW %s %s ps %s at (%.0f,%.0f,%.0f)' % (machine, a.get_name(), ps.get_player_name() if ps else None, l.x, l.y, l.z))


def hood(machine='server'):
    import cargo_driver as d
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Character):
        if 'FirstPerson' not in a.get_class().get_name():
            continue
        ps = a.get_editor_property('player_state')
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if m and ('Hood' in m.get_name() or 'Ring' in m.get_name() or 'Float' in m.get_name()):
                l = c.get_world_location()
                log('HOOD %s %s (%s) %s mesh %s vis %s at (%.0f,%.0f,%.0f)' % (machine, a.get_name(), ps.get_player_name() if ps else None,
                    c.get_name(), m.get_name(), c.is_visible(), l.x, l.y, l.z))


def stars_height(machine='server', name='BP_FirstPersonCharacter_C_1'):
    # the NS_DizzyStars component(s) in machine's world vs the body's head bone and its mesh top (helmet top)
    import cargo_driver as d
    b = body(machine, name); m = b.get_editor_property('mesh')
    head = m.get_socket_location('head')
    o, e, r = unreal.SystemLibrary.get_component_bounds(m)
    for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.Actor):
        for nc in c.get_components_by_class(unreal.NiagaraComponent):
            a = nc.get_asset()
            if a and 'DizzyStars' in a.get_name():
                l = nc.get_world_location()
                log('STARSH %s comp (%.1f,%.1f,%.1f) head (%.1f,%.1f,%.1f) comp-head z %.1f | owner %s attach %s' % (machine, l.x, l.y, l.z,
                    head.x, head.y, head.z, l.z - head.z, c.get_name(), nc.get_attach_socket_name()))


def helmet_top(machine='server', name='BP_FirstPersonCharacter_C_1'):
    # world-up distance from the head bone to the first surface of the body's mesh straight above it (complex trace)
    b = body(machine, name); m = b.get_editor_property('mesh')
    h = m.get_socket_location('head')
    for cx in (True, False):
        r = m.line_trace_component(h + unreal.Vector(0, 0, 80), h - unreal.Vector(0, 0, 5), cx, False, False)
        log('HELMET %s complex %s -> %s' % (machine, cx, r))


def carried_vis(tag='', name='BP_FirstPersonCharacter_C_1'):
    # the body's (server name) mesh visibility on each machine, and whether it is being carried
    out = []
    for mch in ('server', 'client', 'client2'):
        try:
            b = body(mch, name)
        except Exception:
            continue
        if b:
            m = b.get_editor_property('mesh')
            out.append('%s vis %s' % (mch, m.is_visible()))
    log('CVIS %s %s' % (tag, ' | '.join(out)))


def fx_spawn_dump(path, z=9500.0, delay_frames=6):
    # spawn a Niagara system in the editor world, then fx.DumpParticleData after a few ticks (short bursts)
    import builtins
    w = ed_world()
    c = unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, unreal.load_asset(path), unreal.Vector(0, 0, z),
                                                               unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1), True, True)
    st = {'f': 0}

    def tick(dt):
        st['f'] += 1
        if st['f'] in (delay_frames, delay_frames * 4):
            unreal.SystemLibrary.execute_console_command(w, 'fx.DumpParticleData 1')
            log('FXDUMP frame %d' % st['f'])
        if st['f'] > delay_frames * 4:
            unreal.unregister_slate_post_tick_callback(builtins._v5_fxd)
    builtins._v5_fxd = unreal.register_slate_post_tick_callback(tick)
    log('FXSPAWN %s %s' % (path, c.get_name() if c else None))


def survey(pat='Board|Gate|Queue|Bag|Pallet|Terminal|HomeDock|Ship|Hull|Cockpit|Lectern|Shutter|Lever|Decor|PlayerStart|Deck|Fence|Rail|Entrance|Glare|Dash|HullVision|Seat|Door', world=None):
    import re
    w = world or ed_world()
    rx = re.compile(pat, re.I)
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        n = a.get_actor_label() if hasattr(a, 'get_actor_label') else a.get_name()
        cn = a.get_class().get_name()
        if rx.search(n) or rx.search(cn):
            l = a.get_actor_location(); r = a.get_actor_rotation()
            par = a.get_attach_parent_actor()
            o, e = a.get_actor_bounds(False)
            log('SURV %-34s %-30s at (%.0f,%.0f,%.0f) yaw %.0f ext (%.0f,%.0f,%.0f) parent %s' % (n[:34], cn[:30], l.x, l.y, l.z, r.yaw,
                e.x, e.y, e.z, par.get_actor_label() if par else '-'))


def survey_box(x0, x1, y0, y1, z0=-100, z1=600, skip='EVA_|HC_|DZ_|FD_|SL_'):
    import re
    w = ed_world(); sk = re.compile(skip)
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        l = a.get_actor_location()
        n = a.get_actor_label()
        if x0 <= l.x <= x1 and y0 <= l.y <= y1 and z0 <= l.z <= z1 and not sk.match(n):
            o, e = a.get_actor_bounds(False); r = a.get_actor_rotation()
            log('BOX %-34s %-26s at (%.0f,%.0f,%.0f) yaw %.0f centre (%.0f,%.0f,%.0f) ext (%.0f,%.0f,%.0f)' % (n[:34], a.get_class().get_name()[:26],
                l.x, l.y, l.z, r.yaw, o.x, o.y, o.z, e.x, e.y, e.z))


def actor_mesh(label):
    w = ed_world()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        if a.get_actor_label() == label:
            for c in a.get_components_by_class(unreal.StaticMeshComponent):
                m = c.static_mesh
                if not m:
                    continue
                b = m.get_bounding_box()
                log('AMESH %s comp %s mesh %s box min %s max %s xf %s' % (label, c.get_name(), m.get_name(), b.min, b.max, c.get_world_transform()))
                for s in [x for x in dir(m) if 'socket' in x.lower()][:0]:
                    pass
                for n in ['Board', 'DepartureBoard', 'Entrance', 'Gate', 'Queue', 'BagDrop', 'Lectern', 'Lever', 'Shutter', 'Canopy']:
                    s = m.find_socket(n)
                    if s:
                        log('AMESH socket %s rel %s rot %s' % (n, s.relative_location, s.relative_rotation))


def text_owners(x0=-1500, x1=1500, y0=-450, y1=2000):
    w = ed_world(); seen = set()
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        for c in a.get_components_by_class(unreal.TextRenderComponent):
            l = c.get_world_location()
            if x0 <= l.x <= x1 and y0 <= l.y <= y1 and a.get_actor_label() not in seen:
                seen.add(a.get_actor_label())
                al = a.get_actor_location()
                log('TXT %s (%s) actor at (%.0f,%.0f,%.0f) yaw %.0f text comp at (%.0f,%.0f,%.0f)' % (a.get_actor_label(), a.get_class().get_name(),
                    al.x, al.y, al.z, a.get_actor_rotation().yaw, l.x, l.y, l.z))


def pie_server_world():
    import cargo_driver as d
    return d.pc('server').get_world()


def pie_box(x0, x1, y0, y1, z0=-100, z1=700, skip='EVA_|HC_|DZ_|FD_|SL_|E2_|E5_|AR_|DK_|LG_|DT_|DTK_'):
    import re
    w = pie_server_world(); sk = re.compile(skip)
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        l = a.get_actor_location(); n = a.get_name()
        try:
            n = a.get_actor_label()
        except Exception:
            pass
        if x0 <= l.x <= x1 and y0 <= l.y <= y1 and z0 <= l.z <= z1 and not sk.match(n):
            o, e = a.get_actor_bounds(False)
            log('PBOX %-34s %-26s at (%.0f,%.0f,%.0f) yaw %.0f centre (%.0f,%.0f,%.0f) ext (%.0f,%.0f,%.0f) hid %s' % (n[:34], a.get_class().get_name()[:26],
                l.x, l.y, l.z, a.get_actor_rotation().yaw, o.x, o.y, o.z, e.x, e.y, e.z, a.get_editor_property('hidden')))


def ed_trace(a, b, world=None):
    w = world or ed_world()
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                               True, [], unreal.DrawDebugTrace.NONE, True)
    if h is None:
        return None
    t = h.to_tuple()
    if not t[0]:
        return None
    loc = t[4]; act = t[9]; comp = t[10]
    return (round(loc.x, 1), round(loc.y, 1), round(loc.z, 1), act.get_actor_label() if act else None, comp.get_name() if comp else None)


def glare_map():
    for x in range(-170, 1, 10):
        row = []
        for y in range(-2840, -2749, 10):
            r = ed_trace((x, y, 260), (x, y, 60))
            row.append('%s:%s' % (y, ('%.0f' % r[2] + ('' if r[3] == 'FD_Console' else '*' + str(r[3])[:6])) if r else '-'))
        log('GLARE x %d  %s' % (x, ' '.join(row)))


def wall_y(x, z, y0=-2600, y1=-2300):
    r = ed_trace((x, y0, z), (x, y1, z))
    log('WALL x %s z %s -> %s' % (x, z, r))


def edge_scan(y, z=90, x0=-400, x1=400, step=10, world=None):
    out = []
    for x in range(x0, x1 + 1, step):
        r = ed_trace((x, y - 150, z), (x, y + 150, z), world)
        out.append('%d:%s' % (x, ('%.0f%s' % (r[1], '' if r[3] in ('E2_GateDeck',) else '*' + str(r[3])[:10])) if r else '-'))
    log('EDGE y %s z %s  %s' % (y, z, ' '.join(out)))
