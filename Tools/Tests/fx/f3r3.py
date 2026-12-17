"""F3 round 3 visual checks on the LIVE zone actors (no scratch level): camera parks, the pilot eye, the board lens and
AUTO lamp projections for the lamp pass test, and the "aisle method" move of the CabinPort wall actor in the PIE world
(standalone; nothing is saved). Load through the bridge:
  @py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx'); import importlib, f3r3; importlib.reload(f3r3)
Uses f3v.cam for the camera. Every function writes one 'F3R3 ...' line to the outbox."""
import json
import unreal
import pie_console_bridge as bridge
import f3v

OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/FXBuild/f3r3_proj.json'


def _pc():
    return bridge._local_pie_pcs()['server']


def _all(cls):
    return unreal.GameplayStatics.get_all_actors_of_class(_pc(), cls)


def label(lab):
    for a in _all(unreal.Actor):
        if a.get_actor_label() == lab:
            return a


def comp(actor, name):
    for c in actor.get_components_by_class(unreal.SceneComponent):
        if c.get_name() == name:
            return c


def eye_loc():
    seat = _all(unreal.PilotSeat)[0]
    e = comp(seat, 'PilotEye')
    return e.get_world_location(), e.get_world_rotation()


def board_centre():
    b = _all(unreal.HullStatusBoard)[0]
    o, ext, r = unreal.SystemLibrary.get_component_bounds(comp(b, 'Board'))
    return o


def eye(look='board', dz=0.0):
    """Camera at the pilot seat's PilotEye, looking at the board (or 'fwd' = the eye's own rotation, or (x,y,z))."""
    l, r = eye_loc()
    if look == 'board':
        o = board_centre()
        f3v.cam(l.x, l.y, l.z + dz, look=(o.x, o.y, o.z))
    elif look == 'fwd':
        f3v.cam(l.x, l.y, l.z + dz, pitch=r.pitch, yaw=r.yaw)
    else:
        f3v.cam(l.x, l.y, l.z + dz, look=look)
    bridge._out('F3R3 eye (%.1f, %.1f, %.1f) rot P%.1f Y%.1f' % (l.x, l.y, l.z, r.pitch, r.yaw))


def from_board(dist, dz=-60.0):
    """Camera dist cm aft of the board along the aisle (cabin view), looking at the board."""
    o = board_centre()
    b = _all(unreal.HullStatusBoard)[0]
    f = b.get_actor_forward_vector()
    # the board faces aft into the cabin; step out along whichever horizontal axis points to the cabin (+Y)
    c = unreal.Vector(o.x, o.y + dist, o.z + dz)
    f3v.cam(c.x, c.y, c.z, look=(o.x, o.y, o.z))
    bridge._out('F3R3 from_board %.0f: board (%.1f, %.1f, %.1f) fwd (%.2f, %.2f, %.2f)' % (dist, o.x, o.y, o.z, f.x, f.y, f.z))


def lamp_points():
    """Project every board lens and the AUTO cap to the viewport; write OUT for the lamp check."""
    pc = _pc()
    pts = {}
    b = _all(unreal.HullStatusBoard)[0]
    for c in b.get_components_by_class(unreal.StaticMeshComponent):
        if c.get_name().startswith('Lens_') and c.is_visible() and c.static_mesh:
            o, e, r = unreal.SystemLibrary.get_component_bounds(c)
            pts['%s_%s' % (c.get_name()[5:], c.static_mesh.get_name().replace('SM_HullBoard_Lens_', ''))] = o
    for a in _all(unreal.AutopilotButton):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.static_mesh and 'AutoCap' in c.static_mesh.get_name() and c.is_visible():
                o, e, r = unreal.SystemLibrary.get_component_bounds(c)
                pts['AUTO_' + c.static_mesh.get_name().replace('SM_FlightDeck_AutoCap_', '')] = unreal.Vector(o.x, o.y, o.z + e.z * 0.6)
    vs = pc.get_viewport_size()
    res = {'viewport': list(vs) if isinstance(vs, tuple) else [vs.x, vs.y], 'pts': {}, 'dist': {}}
    cam = pc.player_camera_manager.get_camera_location()
    for n, w in pts.items():
        sp = unreal.GameplayStatics.project_world_to_screen(pc, w, False)
        if isinstance(sp, tuple):
            sp = [x for x in sp if isinstance(x, unreal.Vector2D)][0]
        res['pts'][n] = [sp.x, sp.y]
        res['dist'][n] = (w - cam).length()
    json.dump(res, open(OUT, 'w'))
    bridge._out('F3R3 lamps %s' % json.dumps(res))


_home = {}


def move_zone(lab, x, y, z, yaw):
    """Move a live zone actor (server/standalone world) to (x, y, z, yaw); home(lab) puts it back."""
    a = label(lab)
    if lab not in _home:
        _home[lab] = a.get_actor_transform()
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw), False, True)
    bridge._out('F3R3 moved %s to (%.0f, %.0f, %.0f) yaw %.0f' % (lab, x, y, z, yaw))


def home(lab):
    t = _home.pop(lab, None)
    if t:
        label(lab).set_actor_location_and_rotation(t.translation, t.rotation.rotator(), False, True)
    bridge._out('F3R3 home %s' % lab)


def hide(labels, on=True):
    for l in labels:
        a = label(l)
        if a:
            a.set_actor_hidden_in_game(on)
    bridge._out('F3R3 hide %s %s' % (on, labels))


def where(lab, comp_name=None):
    a = label(lab)
    c = comp(a, comp_name) if comp_name else None
    l = c.get_world_location() if c else a.get_actor_location()
    bridge._out('F3R3 where %s %s (%.1f, %.1f, %.1f)' % (lab, comp_name, l.x, l.y, l.z))


def auto_point():
    for a in _all(unreal.AutopilotButton):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.static_mesh and 'AutoCap' in c.static_mesh.get_name() and c.is_visible():
                o, e, r = unreal.SystemLibrary.get_component_bounds(c)
                return unreal.Vector(o.x, o.y, o.z + e.z * 0.6)


def eye_both(w=0.5, dz=0.0):
    """PilotEye camera aimed between the board centre (w=0) and the AUTO cap (w=1), so both lamps are in frame."""
    l, r = eye_loc()
    o, a = board_centre(), auto_point()
    t = o + (a - o) * w
    f3v.cam(l.x, l.y, l.z + dz, look=(t.x, t.y, t.z))
    bridge._out('F3R3 eye_both w %.2f board (%.1f, %.1f, %.1f) auto (%.1f, %.1f, %.1f)' % (w, o.x, o.y, o.z, a.x, a.y, a.z))


def hide_near(x, y, r, on=True, cls_name='PassengerSeat'):
    """Hide (or show) every actor of class cls_name within r cm (2D) of (x, y): clears seats out of a camera's way
    (PIE only, never saved)."""
    cls = getattr(unreal, cls_name)
    n = []
    for a in _all(cls):
        l = a.get_actor_location()
        if (l.x - x) ** 2 + (l.y - y) ** 2 <= r * r:
            a.set_actor_hidden_in_game(on)
            for c in a.get_components_by_class(unreal.PrimitiveComponent):
                c.set_visibility(not on, True)
            n.append(a.get_actor_label())
    bridge._out('F3R3 hide_near %s %s: %s' % (cls_name, on, n))
