"""F3 R3-1 check: every SM_Ctrl_Button_Cap_Green in the PIE world (ReadyButton, preflight check buttons, arrival button),
its material and its projected viewport point, for the lamp reading. Load through the bridge after f3v/f3r3:
  @py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx'); import importlib, f3_r31; importlib.reload(f3_r31)
Writes 'R31 ...' lines to the outbox and the last projection to OUT."""
import json
import unreal
import pie_console_bridge as bridge
import f3v

OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/FXBuild/f3_r31_proj.json'


def _pc():
    return bridge._local_pie_pcs()['server']


def caps(all_meshes=False):
    """[(actor, component)] for visible components showing the green cap (or every Cap mesh with all_meshes)."""
    r = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(_pc(), unreal.Actor):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if m and (m.get_name() == 'SM_Ctrl_Button_Cap_Green' or (all_meshes and 'Button_Cap' in m.get_name())):
                r.append((a, c))
    return r


def list_caps(all_meshes=True):
    for a, c in caps(all_meshes):
        l = c.get_world_location()
        bridge._out('R31 cap %s (%s) comp %s mesh %s mat0 %s vis %s at (%.1f, %.1f, %.1f)' % (
            a.get_actor_label(), a.get_class().get_name(), c.get_name(), c.static_mesh.get_name(),
            c.get_material(0).get_name() if c.get_material(0) else None, c.is_visible(), l.x, l.y, l.z))


def top(c):
    """The cap's lit top: bounds centre plus 1.4 cm along the component's up (the mesh is 3.6 cm tall)."""
    o, e, r = unreal.SystemLibrary.get_component_bounds(c)
    return o + c.get_up_vector() * 1.4


def project():
    pc = _pc()
    vs = pc.get_viewport_size()
    res = {'viewport': list(vs) if isinstance(vs, tuple) else [vs.x, vs.y], 'pts': {}, 'dist': {}}
    cam = pc.player_camera_manager.get_camera_location()
    for a, c in caps():
        if not c.is_visible():
            continue
        w = top(c)
        sp = unreal.GameplayStatics.project_world_to_screen(pc, w, False)
        if isinstance(sp, tuple):
            sp = ([x for x in sp if isinstance(x, unreal.Vector2D)] or [None])[0]
        if sp is None:  # behind the camera
            continue
        n = a.get_actor_label()
        res['pts'][n] = [sp.x, sp.y]
        res['dist'][n] = (w - cam).length()
    json.dump(res, open(OUT, 'w'))
    bridge._out('R31 proj %s' % json.dumps(res))


def look_at_cap(label, dist=120.0, dz=10.0):
    """Camera dist cm out along the cap's up (the way the button faces), dz higher, looking at the cap."""
    for a, c in caps():
        if a.get_actor_label() == label:
            t = top(c)
            p = t + c.get_up_vector() * dist + unreal.Vector(0, 0, dz)
            f3v.cam(p.x, p.y, p.z, look=(t.x, t.y, t.z))
            return
    bridge._out('R31 no green cap on %s' % label)
