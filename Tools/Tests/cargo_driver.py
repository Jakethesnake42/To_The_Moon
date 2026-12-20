"""Cargo boarding test driver (editor-operator). Drives PIE players without OS input.

Load it through the PIE console bridge (pie_console_bridge.py must already be running):
  @py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests'); import cargo_driver as d; d.install()
Then call functions with @py lines, e.g.
  @py|import cargo_driver as d; d.look_at('client', 'C-02'); d.key('client', 'LeftMouseButton')
  @py|import cargo_driver as d; d.walk('server', -50, -900, look='forward')
  @py|import cargo_driver as d; d.dump()

How input is driven (all through the real input path, so Server RPCs leave the client normally):
- Keys: Enhanced Input's `Input.+key <Key>` / `Input.-key <Key>` console commands, run on the player's own PIE world
  (they force the key's value each tick in that world's first local player, e.g. LeftMouseButton = IA_Grab).
- Aim: PlayerController.SetControlRotation on the owning machine (the client sends it to the server with its moves).
- Walk: Pawn.AddMovementInput every frame from a Slate post-tick callback until the target is reached.
Everything the driver does is logged as "LogPython: [Drive] ...".
"""
import math
import time

import unreal

import pie_console_bridge as bridge

_movers = {}   # name -> dict(target, look, until, speed)
_keys = []     # (release_time, name, key)
_lookers = {}  # name -> (point or crate id) kept aimed every frame
_handle = [None]
_turns = {}    # name -> (yaw0, yaw1, pitch, t0, t1)


def log(msg):
    unreal.log("[Drive] " + msg)


_pcs_cache = {"t": 0.0, "pcs": {}}


def pcs():
    """The local PIE player controllers, cached for 0.2 s. bridge._local_pie_pcs() walks every UObject
    (unreal.ObjectIterator), about 2.5 ms a call; a keep=True looker calls it several times a frame, which cost about
    10 ms a frame with two lookers (F6b round 4: outside 24 ms vs 14 ms game thread, all of it this harness)."""
    now = time.time()
    c = _pcs_cache
    if now - c["t"] > 0.2 or not c["pcs"] or not all(unreal.SystemLibrary.is_valid(p) for p in c["pcs"].values()):
        c["pcs"] = bridge._local_pie_pcs()
        c["t"] = now
    elif not bridge.pie_running():
        c["pcs"] = {}
        c["t"] = 0.0
    return c["pcs"]


def pc(name):
    p = pcs().get(name)
    if p is None:
        raise RuntimeError("no PIE player '%s' (have %s)" % (name, sorted(pcs())))
    return p


def pawn(name):
    return pc(name).get_controlled_pawn()


def crates(world_ctx):
    """manifest id -> crate actor in world_ctx's world."""
    res = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(world_ctx, unreal.CargoCrate):
        ci = a.get_component_by_class(unreal.CargoItemComponent)
        if ci:
            k = str(ci.get_editor_property("ManifestId"))
            # Stage 14d: the three oversize items share O-01; keep the one in play (not hidden by the ground crew)
            if k in res and a.get_editor_property("bHidden") and not res[k].get_editor_property("bHidden"):
                continue
            res[k] = a
    return res


def _point(name, target):
    """target: crate id ('C-02', optionally 'C-04@0' / 'C-04@1' for a heavy handle), actor label 'button', or (x,y,z)."""
    if isinstance(target, (tuple, list)):
        return unreal.Vector(*target)
    p = pc(name)
    if target == "button":
        b = unreal.GameplayStatics.get_all_actors_of_class(p, unreal.LaunchReadyButton)[0]
        return b.get_actor_location()
    cid, _, idx = str(target).partition("@")
    c = crates(p)[cid]
    if idx:
        g = c.get_editor_property("Grabbable")
        pts = g.get_editor_property("grab_points")
        return c.get_actor_transform().transform_location(pts[int(idx)])
    o, e = c.get_actor_bounds(False)
    return o


def _eye(name):
    pw = pawn(name)
    cam = pw.get_component_by_class(unreal.CameraComponent)
    return cam.get_world_location() if cam else pw.get_actor_location()


def look_at(name, target, keep=False):
    """Aim player at a target point now (and every frame if keep)."""
    pt = _point(name, target)
    rot = unreal.MathLibrary.find_look_at_rotation(_eye(name), pt)
    pc(name).set_control_rotation(rot)
    if keep:
        _lookers[name] = target
    else:
        _lookers.pop(name, None)
    log("%s look_at %s -> pitch %.1f yaw %.1f" % (name, target, rot.pitch, rot.yaw))


def turn(name, yaw, seconds=0.6, pitch=None):
    """Turn player's view smoothly to yaw (degrees) over seconds, like a mouse turn."""
    _lookers.pop(name, None)
    r = pc(name).get_control_rotation()
    y0 = r.yaw
    d = (yaw - y0 + 180.0) % 360.0 - 180.0
    _turns[name] = (y0, y0 + d, r.pitch if pitch is None else pitch, time.time(), time.time() + seconds)
    log("%s turn yaw %.0f -> %.0f over %.1fs" % (name, y0, y0 + d, seconds))


def set_view(name, pitch, yaw):
    _lookers.pop(name, None)
    pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
    log("%s view pitch %.1f yaw %.1f" % (name, pitch, yaw))


def key(name, k, hold=0.15):
    """Press key k on player name's machine for hold seconds (Input.+key / Input.-key)."""
    p = pc(name)
    unreal.SystemLibrary.execute_console_command(p, "Input.+key %s" % k, p)
    _keys.append((time.time() + hold, name, k))
    log("%s key down %s (%.2fs)" % (name, k, hold))


def walk(name, x, y, look=None, speed=1.0, timeout=20.0, backwards=False):
    """Walk player toward (x, y). look: None (keep view), 'forward' (face travel), or a target kept aimed."""
    _movers[name] = dict(target=(x, y), look=look, until=time.time() + timeout, speed=speed, t0=time.time(),
                         start=pawn(name).get_actor_location(), backwards=backwards)
    log("%s walk to (%.0f, %.0f) from %s" % (name, x, y, _fmt(pawn(name).get_actor_location())))


def server_pawn(name):
    """The server world's copy of player name's pawn (host: its own pawn; client: the remote-controlled one)."""
    host = pc("server")
    if name == "server":
        return host.get_controlled_pawn()
    others = [c for c in unreal.GameplayStatics.get_all_actors_of_class(host, unreal.Character) if c != host.get_controlled_pawn() and c.get_controller() is not None and c.get_controller().get_class().get_name().find('PlayerController') >= 0]  # crew only (passengers are Characters too)
    return others[int(name[6:] or 1) - 1]


def teleport(name, x, y, yaw=None):
    """Server-side teleport (clients get a position correction). Feet on the dock deck (z 35)."""
    pw = server_pawn(name)
    pw.set_actor_location(unreal.Vector(x, y, 133), False, True)
    if yaw is not None:
        pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    log("%s teleported to (%.0f, %.0f)" % (name, x, y))


def to_handle(name, crate_id, idx, dist=95.0):
    """Server-teleport player name to stand dist cm out from grab point idx along the crate's long axis, facing it."""
    host = pc("server")
    c = crates(host)[crate_id]
    pts = c.get_editor_property("Grabbable").get_editor_property("grab_points")
    t = c.get_actor_transform()
    hp = t.transform_location(pts[idx])
    ctr = t.transform_location(unreal.Vector(0, pts[idx].y, pts[idx].z))
    dx, dy = hp.x - ctr.x, hp.y - ctr.y
    L = max(math.hypot(dx, dy), 1.0)
    x, y = hp.x + dx / L * dist, hp.y + dy / L * dist
    teleport(name, x, y, math.degrees(math.atan2(-dy, -dx)))


def near_handle(name, crate_id):
    """Index of the grab point on crate_id nearest to player name (server view)."""
    c = crates(pc("server"))[crate_id]
    pts = c.get_editor_property("Grabbable").get_editor_property("grab_points")
    t = c.get_actor_transform()
    me = server_pawn(name).get_actor_location()
    ds = [(t.transform_location(p) - me).length() for p in pts]
    return ds.index(min(ds))


def stop(name=None):
    for n in ([name] if name else list(_movers)):
        _movers.pop(n, None)
    _lookers.clear() if name is None else _lookers.pop(name, None)


def _fmt(v):
    return "(%.0f, %.0f, %.0f)" % (v.x, v.y, v.z)


def _tick(dt):
    now = time.time()
    for rel in list(_keys):
        if now >= rel[0]:
            _keys.remove(rel)
            try:
                p = pc(rel[1])
                unreal.SystemLibrary.execute_console_command(p, "Input.-key %s" % rel[2], p)
                log("%s key up %s" % (rel[1], rel[2]))
            except Exception as e:
                log("key up failed %s" % e)
    for name, (y0, y1, pt, t0, t1) in list(_turns.items()):
        a = min(1.0, (now - t0) / max(t1 - t0, 0.01))
        try:
            pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=pt, yaw=y0 + (y1 - y0) * a))
        except Exception:
            a = 1.0
        if a >= 1.0:
            _turns.pop(name, None)
    for name, tgt in list(_lookers.items()):
        try:
            pc(name).set_control_rotation(unreal.MathLibrary.find_look_at_rotation(_eye(name), _point(name, tgt)))
        except Exception:
            _lookers.pop(name, None)
    for name, m in list(_movers.items()):
        try:
            pw = pawn(name)
        except Exception:
            _movers.pop(name, None)
            continue
        loc = pw.get_actor_location()
        dx, dy = m["target"][0] - loc.x, m["target"][1] - loc.y
        dist = math.hypot(dx, dy)
        if dist < 30 or now > m["until"]:
            el = now - m["t0"]
            moved = math.hypot(loc.x - m["start"].x, loc.y - m["start"].y)
            log("%s walk %s at %s after %.2fs, avg %.0f cm/s, peak %.0f cm/s, MaxWalkSpeed %.0f" % (
                name, "ARRIVED" if dist < 30 else "TIMEOUT", _fmt(loc), el, moved / max(el, 0.01), m.get("vmax", 0),
                pw.get_editor_property("character_movement").get_editor_property("max_walk_speed")))
            _movers.pop(name)
            continue
        v = pw.get_velocity()
        m["vmax"] = max(m.get("vmax", 0.0), math.hypot(v.x, v.y))
        d = unreal.Vector(dx / dist, dy / dist, 0)
        if m["look"] == "forward":
            yaw = math.degrees(math.atan2(dy, dx)) + (180 if m["backwards"] else 0)
            r = pc(name).get_control_rotation()
            pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=r.pitch, yaw=yaw))
        elif m["look"] is not None:
            pc(name).set_control_rotation(unreal.MathLibrary.find_look_at_rotation(_eye(name), _point(name, m["look"])))
        pw.add_movement_input(d, m["speed"] * max(0.2, min(1.0, dist / 150.0)), True)


def dump(tag=""):
    """Log every PIE world's view: players (pos, speed, holding) and crates (pos, holders)."""
    lines = ["DUMP %s" % tag]
    for name, p in sorted(pcs().items()):
        lines.append(" world of %s:" % name)
        for ch in unreal.GameplayStatics.get_all_actors_of_class(p, unreal.Character):
            g = ch.get_editor_property("Grabber")
            held = g.get_held_grabbable() if g else None
            cm = ch.get_editor_property("character_movement")
            v = ch.get_velocity()
            lines.append("  %s at %s vel %.0f max %.0f holding %s jumpblocked %s" % (
                ch.get_name(), _fmt(ch.get_actor_location()), math.hypot(v.x, v.y),
                cm.get_editor_property("max_walk_speed"),
                held.get_owner().get_name() if held else None, g.is_jump_blocked() if g else None))
        for cid, c in sorted(crates(p).items()):
            g = c.get_editor_property("Grabbable")
            lines.append("  %s %s at %s rot %.0f/%.0f/%.0f holders %d lifted %s hidden %s" % (
                cid, c.get_name(), _fmt(c.get_actor_location()), c.get_actor_rotation().pitch, c.get_actor_rotation().yaw,
                c.get_actor_rotation().roll, g.get_num_holders(), g.is_lifted(), c.is_hidden_ed() if False else c.get_editor_property("hidden")))
    log("\n".join(lines))


def install():
    if _handle[0] is None:
        _handle[0] = unreal.register_slate_post_tick_callback(_tick)
    log("driver installed")
