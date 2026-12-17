"""F3 visual check helpers in PIE (standalone or the host window): drive the F3X_* scratch actors placed by
f3_place.py and park the player's camera. Load through the bridge:
  @py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx'); import importlib, f3v; importlib.reload(f3v)
Every function writes one 'F3V ...' line to the outbox."""
import json
import unreal
import pie_console_bridge as bridge

OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/FXBuild/f3v_last.json'


def _pc():
    return bridge._local_pie_pcs()['server']


def _actors():
    return {a.get_actor_label(): a for a in unreal.GameplayStatics.get_all_actors_of_class(_pc(), unreal.Actor)
            if a.get_actor_label().startswith('F3X_')}


def show(labels, on=True):
    acts = _actors()
    for l in labels:
        acts[l].set_actor_hidden_in_game(not on)
    bridge._out('F3V show %s %s' % (on, labels))


def wall(state, hiss=None, fire=False):
    acts = _actors()
    for l, a in acts.items():
        if l.startswith('F3X_Wall_'):
            a.set_actor_hidden_in_game(l != 'F3X_Wall_' + state)
    acts['F3X_Hiss'].set_actor_hidden_in_game(not (state == 'Holed' if hiss is None else hiss))
    acts['F3X_Fire'].set_actor_hidden_in_game(not fire)
    bridge._out('F3V wall %s hiss %s fire %s' % (state, state == 'Holed' if hiss is None else hiss, fire))


def blink(on):
    """Blink frame: on = Hole/Fire lit, off = those two lenses show _Off."""
    acts = _actors()
    for z, st in (('CabinPort', 'Hole'), ('EngineBay', 'Fire')):
        acts['F3X_Lens_%s_%s' % (z, st)].set_actor_hidden_in_game(not on)
        acts['F3X_Lens_%s_Off' % z].set_actor_hidden_in_game(on)
    bridge._out('F3V blink %s' % on)


def door(yaw):
    acts = _actors()
    body = acts['F3X_JB_Body'].static_mesh_component
    t = body.get_socket_transform('Door', unreal.RelativeTransformSpace.RTS_WORLD)
    r = unreal.MathLibrary.compose_rotators(unreal.Rotator(roll=0, pitch=0, yaw=yaw), t.rotation.rotator())
    acts['F3X_JB_Door'].set_actor_location_and_rotation(t.translation, r, False, True)
    bridge._out('F3V door %s' % yaw)


def hitburst():
    nc = _actors()['F3X_HitBurst'].get_component_by_class(unreal.NiagaraComponent)
    nc.activate(True)
    bridge._out('F3V hitburst fired')


def cam(x, y, z, look=None, pitch=None, yaw=None):
    """Park the camera at (x, y, z): no collision, flying, then aim at look (x, y, z) or pitch/yaw."""
    pc = _pc()
    pw = pc.get_controlled_pawn()
    pw.set_actor_enable_collision(False)
    cmc = pw.get_component_by_class(unreal.CharacterMovementComponent)
    if cmc:
        cmc.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        cmc.stop_movement_immediately()
    c = pw.get_component_by_class(unreal.CameraComponent)
    off = c.get_world_location() - pw.get_actor_location()
    pw.set_actor_location(unreal.Vector(x, y, z) - off, False, True)
    if look is not None:
        rot = unreal.MathLibrary.find_look_at_rotation(unreal.Vector(x, y, z), unreal.Vector(*look))
    else:
        rot = unreal.Rotator(roll=0, pitch=pitch or 0.0, yaw=yaw if yaw is not None else 0.0)
    pc.set_control_rotation(rot)
    bridge._out('F3V cam (%.0f, %.0f, %.0f) pitch %.1f yaw %.1f' % (x, y, z, rot.pitch, rot.yaw))


def project(points):
    """points: {name: label or (x,y,z)}; writes viewport pixel positions + viewport size to OUT."""
    pc = _pc()
    acts = _actors()
    vs = pc.get_viewport_size()
    res = {'viewport': [vs[0], vs[1]] if isinstance(vs, tuple) else [vs.x, vs.y], 'cam': None, 'pts': {}}
    pw = pc.get_controlled_pawn()
    c = pw.get_component_by_class(unreal.CameraComponent)
    res['cam'] = [c.get_world_location().x, c.get_world_location().y, c.get_world_location().z]
    for n, p in points.items():
        if isinstance(p, str):
            a = acts[p]
            o, e = a.get_actor_bounds(False)
            w = o
        else:
            w = unreal.Vector(*p)
        sp = unreal.GameplayStatics.project_world_to_screen(pc, w, False)
        if isinstance(sp, tuple):
            sp = [x for x in sp if isinstance(x, unreal.Vector2D)][0]
        res['pts'][n] = [sp.x, sp.y]
    json.dump(res, open(OUT, 'w'))
    bridge._out('F3V project %s' % json.dumps(res))


def lens_points():
    """The lit/off lens labels of the busy board, for project()."""
    return {l[len('F3X_Lens_'):]: l for l in _actors() if l.startswith('F3X_Lens_')}


WALL = unreal.Transform(unreal.Vector(-200, -1100, 35), unreal.Rotator(roll=0, pitch=0, yaw=90), unreal.Vector(1, 1, 1))
_home = {}


def move_wall(x, y, z, yaw):
    """Move the whole wall stack (states, vent, label, hiss, fire) so the wall root sits at (x, y, z, yaw).
    The cabin is only ~3.8 m wide, so the 6 m readability shot stands the stack in the aisle facing aft."""
    acts = _actors()
    new = unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw), unreal.Vector(1, 1, 1))
    inv = WALL.inverse()
    for l, a in acts.items():
        if l.startswith('F3X_Wall_') or l in ('F3X_DadoVent', 'F3X_Label', 'F3X_Hiss', 'F3X_Fire'):
            if l not in _home:
                _home[l] = a.get_actor_transform()
            rel = _home[l] * inv
            t = rel * new
            a.set_actor_location_and_rotation(t.translation, t.rotation.rotator(), False, True)
    bridge._out('F3V wall moved to (%.0f, %.0f, %.0f) yaw %.0f' % (x, y, z, yaw))


def aim(label, dist, yaw_off=35.0, dz=20.0, at_dz=0.0):
    """Camera dist cm from actor label along its forward turned by yaw_off, dz above it, looking at it (+at_dz)."""
    a = _actors()[label]
    p = a.get_actor_location()
    r = a.get_actor_rotation()
    f = unreal.MathLibrary.get_forward_vector(unreal.Rotator(roll=0, pitch=0, yaw=r.yaw + yaw_off))
    c = p + f * dist + unreal.Vector(0, 0, dz)
    cam(c.x, c.y, c.z, look=(p.x, p.y, p.z + at_dz))
    cam(c.x, c.y, c.z, look=(p.x, p.y, p.z + at_dz))
    bridge._out('F3V aim %s at (%.0f, %.0f, %.0f) yaw %.0f' % (label, p.x, p.y, p.z, r.yaw))


def status():
    acts = _actors()
    for l in ('F3X_Sparks', 'F3X_Wisp', 'F3X_Fire', 'F3X_Hiss', 'F3X_HitBurst'):
        nc = acts[l].get_component_by_class(unreal.NiagaraComponent)
        bridge._out('F3V nc %s active %s asset %s loc %s hidden %s' % (
            l, nc.is_active(), nc.get_asset().get_name() if nc.get_asset() else None, acts[l].get_actor_location(),
            acts[l].get_editor_property('hidden')))
    for a in unreal.GameplayStatics.get_all_actors_of_class(_pc(), unreal.Actor):
        p = a.get_actor_location()
        if abs(p.y + 415) < 60 and 60 < p.x < 260 and not a.get_actor_label().startswith('F3X_'):
            bridge._out('F3V near engine bay: %s %s %s' % (a.get_actor_label(), a.get_class().get_name(), p))


def place(label, x, y, z, yaw=0.0, pitch=0.0):
    _actors()[label].set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw), False, True)
    bridge._out('F3V place %s (%.0f, %.0f, %.0f) yaw %.0f pitch %.0f' % (label, x, y, z, yaw, pitch))


def particles(label, emitter, values=('Lifetime', 'NormalizedAge')):
    """Debug-only particle dump (positions + a few float attributes) of one emitter of a placed system."""
    nc = _actors()[label].get_component_by_class(unreal.NiagaraComponent)
    pos = nc.get_niagara_particle_positions_debug_only(emitter)
    msg = 'F3V particles %s/%s n=%d pos=%s' % (label, emitter, len(pos), [(round(p.x), round(p.y), round(p.z)) for p in pos[:8]])
    for v in values:
        try:
            vals = nc.get_niagara_particle_values_debug_only(emitter, v)
            msg += ' %s=%s' % (v, [round(x, 3) for x in vals[:8]])
        except Exception as e:
            msg += ' %s=ERR %s' % (v, e)
    bridge._out(msg)
