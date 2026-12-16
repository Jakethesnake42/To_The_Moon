"""F1 flight deck test helpers (PIE, through the bridge)."""
import unreal, cargo_driver as d, pf_driver as p

def nav(ctx):
    return unreal.ShipNavComponent.get(ctx)

def navline(tag=''):
    for who in ('server', 'client', 'client2'):
        try:
            pc = d.pc(who)
        except Exception:
            continue
        if not pc:
            continue
        n = nav(pc)
        if not n:
            d.log('NAV %s %s: none' % (tag, who)); continue
        a = n.get_attitude(); lane = n.get_lane_offset_m()
        d.log('NAV %s %s: mode %s auto %s pilot %s spd %.1f thr %.2f lever %.2f att(P%.2f Y%.2f R%.2f) lane(%.1f,%.1f) wall %s dist %.1f fuel %.1f' % (
            tag, who, n.get_nav_mode(), n.is_autopilot_on(), n.get_pilot_pawn().get_name() if n.get_pilot_pawn() else None,
            n.get_speed_ms(), n.get_throttle(), n.get_throttle_lever(), a.pitch, a.yaw, a.roll, lane.x, lane.y, n.is_in_lane_wall(), n.get_distance_to_arrival_m(), n.get_fuel_percent()))

def _console(ctx):
    for a in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.FlightDeckConsole):
        return a

def _v(v):
    return '(%.2f,%.2f,%.2f)' % (v.x, v.y, v.z)

def parts(tag=''):
    """Moving parts per machine, in the deck frame (deck +X = toward the nose, +Y = pilot's right, +Z up).
    Yoke column/lever: where the top (+Z) points; wheel: where its up axis points (clockwise as the pilot sees = +Y);
    needles and course ball: their axes."""
    for who in ('server', 'client'):
        try:
            pc = d.pc(who)
        except Exception:
            continue
        c = _console(pc)
        if not c:
            continue
        inv = c.get_actor_transform()
        def loc_dir(comp, which):
            v = {'up': comp.get_up_vector(), 'fwd': comp.get_forward_vector(), 'right': comp.get_right_vector()}[which]
            return unreal.MathLibrary.inverse_transform_direction(inv, v)
        names = {x.get_name(): x for x in c.get_components_by_class(unreal.SceneComponent)}
        out = []
        for n, w in (('YokeColumn', 'up'), ('YokeWheel', 'up'), ('ThrottleLever', 'up'), ('SpeedNeedle', 'up'), ('SpeedNeedle', 'fwd'),
                     ('FuelNeedle', 'up'), ('CourseBall', 'up'), ('CourseBall', 'fwd'), ('OffCourseLamp', 'up')):
            if n in names:
                out.append('%s.%s %s' % (n, w, _v(loc_dir(names[n], w))))
        lamp = names.get('OffCourseLamp')
        out.append('lampmesh %s' % (lamp.static_mesh.get_name() if lamp and lamp.static_mesh else None))
        d.log('PARTS %s %s: %s' % (tag, who, ' | '.join(out)))

def screen(who, label_or_point):
    """Log where a world point (or an actor/component label) falls in who's viewport, as fractions of the viewport."""
    pc = d.pc(who)
    if isinstance(label_or_point, str):
        pt = p.aim_point(pc, label_or_point)
    else:
        pt = unreal.Vector(*label_or_point)
    r = unreal.GameplayStatics.project_world_to_screen(pc, pt, False)
    ok, s = (r if isinstance(r, tuple) else (True, r))
    vx, vy = pc.get_viewport_size()
    d.log('SCREEN %s %s ok %s px (%.1f,%.1f) of (%d,%d) frac (%.4f,%.4f)' % (who, label_or_point, ok, s.x, s.y, vx, vy, s.x / max(vx, 1), s.y / max(vy, 1)))

def comp_point(who, comp_name):
    pc = d.pc(who)
    c = _console(pc)
    for x in c.get_components_by_class(unreal.SceneComponent):
        if x.get_name() == comp_name:
            o, e, r = unreal.SystemLibrary.get_component_bounds(x)
            return (o.x, o.y, o.z)

def auto_cap_point(who):
    pc = d.pc(who)
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.AutopilotButton):
        best = None
        for x in a.get_components_by_class(unreal.StaticMeshComponent):
            if x.static_mesh and 'AutoCap' in x.static_mesh.get_name():
                o, e, r = unreal.SystemLibrary.get_component_bounds(x)
                best = (o.x, o.y, o.z + e.z * 0.6)
                d.log('AUTOCAP %s mesh %s centre (%.1f,%.1f,%.1f)' % (who, x.static_mesh.get_name(), o.x, o.y, o.z))
        return best

def station(tag=''):
    for who in ('server', 'client'):
        try:
            x = p.actor(d.pc(who), 'NAV_DepotStation')
        except Exception as e:
            d.log('STATION %s %s: %s' % (tag, who, e)); continue
        l = x.get_actor_location(); s = x.get_actor_scale3d()
        d.log('STATION %s %s hidden %s loc (%.0f,%.0f,%.0f) scale %.2f' % (tag, who, x.get_editor_property('hidden'), l.x, l.y, l.z, s.x))

def call_lamps(who='client'):
    pts = []
    pc = d.pc(who)
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.static_mesh and c.static_mesh.get_name() == 'SM_Cabin_Seat_CallLampOn' and c.is_visible():
                o, e, r = unreal.SystemLibrary.get_component_bounds(c)
                mats = [m.get_name() if m else None for m in c.get_materials()]
                d.log('CALLLAMP %s %s centre (%.1f,%.1f,%.1f) ext (%.1f,%.1f,%.1f) mats %s' % (who, a.get_actor_label(), o.x, o.y, o.z, e.x, e.y, e.z, mats))
                pts.append((o.x, o.y, o.z))
    return pts
