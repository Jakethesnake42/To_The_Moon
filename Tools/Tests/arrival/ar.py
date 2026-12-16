# Stage 4 (arrival and unload) test helpers for the PIE bridge (editor-operator). Import after pf_setup.sh:
#   import ar; ar.watch_phase('ARRIVAL', "ar.track_dock(15)")
# Logs with the prefix [AR] so Tools/Tests/arrival/ar_log.sh picks them up.
import time
import unreal
import cargo_driver as d
import pf_driver as p


def log(m):
    unreal.log("[AR] " + m)


def director(name="server"):
    gs = unreal.GameplayStatics.get_game_state(d.pc(name))
    return gs.get_component_by_class(unreal.MissionDirectorComponent) if gs else None


def phase(name="server"):
    dc = director(name)
    return str(dc.get_current_phase()).split('.')[-1].split(':')[0] if dc else '?'


def ph(tag=""):
    log("PHASE %s server %s client %s" % (tag, phase("server"), phase("client")))


_w = {}


def watch_phase(target, code, timeout=180.0):
    """Server: when the phase name contains target (e.g. 'ARRIVAL'), exec code (in this module's namespace) once."""
    _w.clear()
    _w.update(target=target.upper(), code=code, until=time.time() + timeout, t0=time.time())
    _install()
    log("watching for phase %s" % target)


def _watch_tick():
    if not _w:
        return
    if time.time() > _w["until"]:
        log("watch for %s timed out" % _w["target"]); _w.clear(); return
    cur = phase("server")
    if _w["target"] in cur.upper():
        code = _w["code"]; t = time.time() - _w["t0"]
        _w.clear()
        log("phase %s reached after %.1f s: %s" % (cur, t, code))
        exec(code, globals())


def track_dock(seconds=15.0, period=0.1, ids=("C-01", "C-02", "C-03", "C-04", "CART"), tag="dock"):
    """pf_driver.track over the docking: per crate server position, tilt, client gap and camera offsets."""
    p.track(seconds, period, ids=ids, tag=tag)


_installed = [False]


def _tick(dt):
    try:
        _watch_tick()
    except Exception as e:
        log("watch error %s" % e); _w.clear()
    try:
        _samp_tick()
    except Exception as e:
        log("sample error %s" % e); _s.clear()


def _install():
    if not _installed[0]:
        unreal.register_slate_post_tick_callback(_tick)
        _installed[0] = True


# --- crate condition / delivery read-outs from both worlds
def cond(tag=""):
    out = []
    for n in ("server", "client"):
        parts = []
        for cid, a in sorted(d.crates(d.pc(n)).items()):
            ci = a.get_component_by_class(unreal.CargoItemComponent)
            m = a.get_component_by_class(unreal.StaticMeshComponent)
            mat = m.get_material(0).get_name() if m and m.get_material(0) else None
            parts.append("%s %s %s" % (cid, d._fmt(a.get_actor_location()), mat))
        out.append("%s: %s" % (n, " | ".join(parts)))
    log("COND %s\n  %s" % (tag, "\n  ".join(out)))


# --- crate impact sampler: peak speed per crate (server) for a window, to read what a drop/throw really did
_s = {}


def sample(ids=("C-01", "C-02", "C-03", "C-04"), seconds=3.0, tag=""):
    s = d.pc("server")
    _s.clear()
    _s.update(ids=list(ids), until=time.time() + seconds, tag=tag, peak={i: 0.0 for i in ids}, minz={i: 1e9 for i in ids})
    _install()


def _samp_tick():
    if not _s:
        return
    s = d.pc("server")
    cs = d.crates(s)
    for cid in _s["ids"]:
        a = cs.get(cid)
        if not a:
            continue
        v = a.get_velocity().length()
        _s["peak"][cid] = max(_s["peak"][cid], v)
        _s["minz"][cid] = min(_s["minz"][cid], a.get_actor_location().z)
    if time.time() > _s["until"]:
        log("SAMPLE %s peak speed %s" % (_s["tag"], " ".join("%s %.0f" % (i, _s["peak"][i]) for i in _s["ids"])))
        _s.clear()


# --- routes: walk a player through waypoints (cargo_driver.walk each leg), then run code
_routes = {}


def route(name, points, then=None, pitch=None):
    """Walk name through [(x, y), ...] facing travel; exec `then` (module namespace) on arrival at the last point."""
    _routes[name] = dict(pts=list(points), then=then, pitch=pitch, t0=time.time())
    _next_leg(name)
    _install()


def _next_leg(name):
    r = _routes[name]
    x, y = r["pts"].pop(0)
    if r["pitch"] is not None:
        c = d.pc(name).get_control_rotation()
        d.pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=r["pitch"], yaw=c.yaw))
    d.walk(name, x, y, look="forward", timeout=15.0)


def _route_tick():
    for name in list(_routes):
        if name in d._movers:
            continue
        r = _routes[name]
        if r["pts"]:
            _next_leg(name)
        else:
            _routes.pop(name)
            log("%s route done after %.1f s at %s" % (name, time.time() - r["t0"], d._fmt(d.pawn(name).get_actor_location())))
            if r["then"]:
                exec(r["then"], globals())


_old_tick_ar = _tick


def _tick(dt):  # noqa: F811
    _old_tick_ar(dt)
    try:
        _route_tick()
    except Exception as e:
        log("route error %s" % e); _routes.clear()


def approach(name, cid, dist=110.0):
    """Server-teleport name dist cm on the door side (+Y) of crate cid, looking at it."""
    a = d.crates(d.pc("server"))[cid]
    l = a.get_actor_location()
    d.teleport(name, l.x, l.y + dist, -90)
    d.look_at(name, cid)


def set_down(name, pitch=-65.0):
    """Look at the floor, then (0.4 s later via the key scheduler of the next call) drop with Grab."""
    c = d.pc(name).get_control_rotation()
    d.pc(name).set_control_rotation(unreal.Rotator(roll=0, pitch=pitch, yaw=c.yaw))
    log("%s looks down (pitch %.0f) to set down" % (name, pitch))


# --- held crate jitter on the holder's screen: the crate's offset from the holder's camera, frame to frame
_j = {}


def held_jitter(name, cid, seconds=12.0, tag=""):
    _j.clear()
    _j.update(name=name, cid=cid, until=time.time() + seconds, tag=tag, last=None, n=0, maxstep=0.0, sumstep=0.0,
              steps_over5=0, t0=time.time(), maxt=0.0)
    _install()
    log("JITTER %s start: %s holding %s" % (tag, name, cid))


def _jit_tick():
    if not _j:
        return
    pc = d.pc(_j["name"])
    cam = pc.player_camera_manager
    a = d.crates(pc)[_j["cid"]]
    rel = unreal.MathLibrary.inverse_transform_location(
        unreal.Transform(cam.get_camera_location(), cam.get_camera_rotation(), unreal.Vector(1, 1, 1)), a.get_actor_location())
    if _j["last"] is not None:
        step = (rel - _j["last"]).length()
        _j["n"] += 1; _j["sumstep"] += step
        if step > _j["maxstep"]:
            _j["maxstep"] = step; _j["maxt"] = time.time() - _j["t0"]
        if step > 5.0:
            _j["steps_over5"] += 1
    _j["last"] = rel
    if time.time() > _j["until"]:
        log("JITTER END %s %s/%s: frames %d, mean step %.2f cm, max step %.1f cm at %.1f s, steps > 5 cm: %d, final offset %s" % (
            _j["tag"], _j["name"], _j["cid"], _j["n"], _j["sumstep"] / max(_j["n"], 1), _j["maxstep"], _j["maxt"], _j["steps_over5"], d._fmt(rel)))
        _j.clear()


_old_tick_ar2 = _tick


def _tick(dt):  # noqa: F811
    _old_tick_ar2(dt)
    try:
        _jit_tick()
    except Exception as e:
        log("jitter error %s" % e); _j.clear()
