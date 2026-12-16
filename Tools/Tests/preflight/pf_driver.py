"""Pre-flight (stage 3) test helpers on top of cargo_driver (editor-operator).

  @py|import pf_driver as p; p.go('client', 'PF_Check_Gyro')          # teleport in front of a control and aim at it
  @py|import pf_driver as p; p.use('client', 'PF_Check_Gyro', 0.2)    # same, then press E (hold seconds)
  @py|import pf_driver as p; p.state('tag')                          # log both worlds: checklist, controls, crates
Actors are found by their editor label (PF_* in Lvl_CargoRun). Everything logs as "LogPython: [PF] ...".
"""
import math
import time
import unreal
import cargo_driver as d

_cache = {}


def log(msg):
    unreal.log("[PF] " + msg)


def actor(ctx, label):
    key = (ctx.get_world().get_path_name(), label)
    a = _cache.get(key)
    try:
        if a is not None and a.get_actor_label() == label:
            return a
    except Exception:
        pass
    for x in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.Actor):
        if x.get_actor_label() == label:
            _cache[key] = x
            return x
    raise RuntimeError("no actor labelled %s" % label)


def aim_point(ctx, label):
    a = actor(ctx, label)
    uz = a.get_component_by_class(unreal.BoxComponent)
    return uz.get_world_location() if uz else a.get_actor_location()


def stand_for(label, a, dist):
    """Where to stand for a control: dist cm out along its +Z (wall controls) or toward the hold centre line (floor)."""
    loc = a.get_actor_location()
    up = a.get_actor_up_vector()
    if up.z > 0.9:   # floor-mounted (tie-down): stand on the centre-line side
        sx = -1.0 if loc.x > 0 else 1.0
        return loc.x + sx * dist, loc.y
    return loc.x + up.x * dist, loc.y + up.y * dist


def go(name, label, dist=95.0):
    host = d.pc("server")
    a = actor(host, label)
    x, y = stand_for(label, a, dist)
    d.teleport(name, x, y)


def aim(name, label):
    pt = aim_point(d.pc(name), label)
    d.look_at(name, (pt.x, pt.y, pt.z), keep=True)


def use(name, label, hold=0.2):
    """Aim, then press E 0.25 s later: the Use trace reads last frame's camera, so a press in the same frame as the
    aim change hits whatever the player looked at before."""
    aim(name, label)
    _later.append((time.time() + 0.25, name, hold))
    _install()


_later = []
_h = [None]


def _tick(dt):
    now = time.time()
    for e in list(_later):
        if now >= e[0]:
            _later.remove(e)
            d.key(e[1], "E", hold=e[2])


def _install():
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)


def release_aim(name):
    d.stop(name)


def _item_line(it):
    return "%s signed=%s by=%s trueWhenSigned=%s trueAtSnap=%s outcome=%s cons=%s" % (
        str(it.item).split(".")[-1].split(":")[0], it.signed, it.signer_name or "-", it.true_when_signed,
        it.true_at_snapshot, str(it.outcome).split(".")[-1].split(":")[0], str(it.consequence).split(".")[-1].split(":")[0])


def checklist(ctx):
    gs = unreal.GameplayStatics.get_game_state(ctx)
    comp = gs.get_component_by_class(unreal.PreflightChecklistComponent)
    return comp.get_checklist() if comp else None


def state(tag=""):
    lines = ["STATE %s" % tag]
    for name, pc in sorted(d.pcs().items()):
        lines.append(" world of %s:" % name)
        cl = checklist(pc)
        if cl:
            lines.append("  checklist open=%s snapshot=%s signed=%d" % (cl.open, cl.snapshot_taken, sum(1 for i in cl.items if i.signed)))
            for it in cl.items:
                lines.append("   " + _item_line(it))
        try:
            door = actor(pc, "PF_HoldDoor")
            lines.append("  door leaf rel %s" % d._fmt(door.get_editor_property("LeafMesh").get_editor_property("relative_location")))
            for lab in ("PF_GyroToggle", "PF_DoorLatch", "PF_CartBay", "PF_LaunchKey"):
                mm = actor(pc, lab).get_editor_property("MovingMesh")
                r = mm.get_editor_property("relative_rotation")
                lines.append("  %s moving rot p%.0f y%.0f r%.0f" % (lab, r.pitch, r.yaw, r.roll))
            bands = []
            for s in ("L", "R"):
                for i in (1, 2, 3):
                    t = actor(pc, "PF_TieDown_%s%d" % (s, i))
                    bands.append("%s%d:%s" % (s, i, "BAND" if t.get_editor_property("BandTop").is_visible() else "-"))
            lines.append("  tie-downs " + " ".join(bands))
        except Exception as e:
            lines.append("  (controls: %s)" % e)
        for c in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.CargoCrate):
            ci = c.get_component_by_class(unreal.CargoItemComponent)
            cid = str(ci.get_editor_property("ManifestId")) if ci else c.get_name()
            r = c.get_actor_rotation()
            lines.append("  %s at %s rot %.0f/%.0f/%.0f secured %s sim %s held %s hidden %s" % (
                cid, d._fmt(c.get_actor_location()), r.pitch, r.yaw, r.roll, c.is_secured(),
                c.get_editor_property("CrateMesh").is_simulating_physics(), c.is_held(), c.get_editor_property("hidden")))
    log("\n".join(lines))


def crate(ctx, cid):
    for c in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.CargoCrate):
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        if ci and str(ci.get_editor_property("ManifestId")) == cid:
            return c
    raise RuntimeError("no crate %s" % cid)


def place(cid, x, y, yaw=0.0, z=36.0):
    """Server: reset crate cid to (x, y, z) (replicates as a reset snap)."""
    c = crate(d.pc("server"), cid)
    c.reset_to_transform(unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw), unreal.Vector(1, 1, 1)))
    log("placed %s at (%.0f, %.0f, %.0f)" % (cid, x, y, z))


def compare(ids=("C-01", "C-02", "C-03", "CART", "NOZZLE"), tag=""):
    """Server vs client position/rotation gap per crate."""
    s, c = d.pc("server"), d.pc("client")
    out = []
    for cid in ids:
        try:
            a, b = crate(s, cid), crate(c, cid)
        except Exception:
            continue
        dl = (a.get_actor_location() - b.get_actor_location()).length()
        ra, rb = a.get_actor_rotation().quaternion(), b.get_actor_rotation().quaternion()
        dot = abs(ra.x * rb.x + ra.y * rb.y + ra.z * rb.z + ra.w * rb.w)
        ang = math.degrees(2 * math.acos(min(1.0, dot)))
        out.append("%s gap %.1f cm %.1f deg (srv %s cli %s)" % (cid, dl, ang, d._fmt(a.get_actor_location()), d._fmt(b.get_actor_location())))
    log("COMPARE %s\n  %s" % (tag, "\n  ".join(out)))


def use_pt(name, pt, hold=0.2):
    d.look_at(name, tuple(pt), keep=True)
    _later.append((time.time() + 0.25, name, hold))
    _install()


def hud(name):
    """Log the HUD lines this player's machine would draw (checklist / results line builders)."""
    pc = d.pc(name)
    log("HUD %s: checklist='%s' results='%s'" % (name, unreal.PreflightChecklistComponent.build_checklist_line(pc) if hasattr(unreal.PreflightChecklistComponent, 'build_checklist_line') else '?', ''))


def probe(name, reach=250.0):
    """Log what this player's view trace (Visibility, like the Use trace) hits right now."""
    pc = d.pc(name)
    pw = pc.get_controlled_pawn()
    cam = pc.player_camera_manager
    start = cam.get_camera_location()
    fwd = cam.get_camera_rotation().get_forward_vector()
    end = start + fwd * reach
    hit = unreal.SystemLibrary.line_trace_single(pc, start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [pw], unreal.DrawDebugTrace.NONE, True)
    if hit:
        h = hit.to_tuple()
        a, c, loc = None, None, None
        for x in h:
            if isinstance(x, unreal.Actor) and a is None: a = x
            if isinstance(x, unreal.PrimitiveComponent) and c is None: c = x
        log("PROBE %s eye %s -> hit %s / %s" % (name, d._fmt(start), a.get_actor_label() if a else None, c.get_name() if c else None))
    else:
        log("PROBE %s eye %s -> nothing within %.0f" % (name, d._fmt(start), reach))


def kick(cid, vx, vy, vz=0.0):
    """Server: Kick crate cid by a velocity change (cm/s)."""
    crate(d.pc("server"), cid).kick(unreal.Vector(vx, vy, vz))
    log("kicked %s by (%.0f, %.0f, %.0f)" % (cid, vx, vy, vz))


_track = {}


def _vol(ctx):
    v = unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.ShipInteriorVolume)
    return v[0] if v else None


def _camoff(name):
    pc = d.pc(name)
    cr, rr = pc.player_camera_manager.get_camera_rotation(), pc.get_control_rotation()
    return (cr.pitch - rr.pitch, (cr.yaw - rr.yaw + 180) % 360 - 180, cr.roll - rr.roll)


def track(seconds=16.0, period=0.5, ids=("C-01", "C-02", "C-03", "CART"), tag="track"):
    """Log every period: per crate server position, tilt and client gap; shake/draft flags and camera offsets on both
    machines. Ends with a summary line (max gap, final gap, travel per crate)."""
    s, c = d.pc("server"), d.pc("client")
    start = {}
    for cid in ids:
        try:
            start[cid] = crate(s, cid).get_actor_location()
        except Exception:
            pass
    _track.clear()
    _track.update(dict(t0=time.time(), until=time.time() + seconds, next=0.0, period=period, ids=[i for i in start],
                       start=start, maxgap={i: 0.0 for i in start}, maxtilt={i: 0.0 for i in start}, tag=tag,
                       cam={"server": 0.0, "client": 0.0}))
    log("TRACK %s start %s" % (tag, " ".join("%s%s" % (i, d._fmt(p)) for i, p in start.items())))
    _install()
    global _tick_inner
    _tick_inner = _track_tick


def _track_tick():
    if not _track:
        return
    now = time.time()
    if now < _track["next"]:
        return
    _track["next"] = now + _track["period"]
    s, c = d.pc("server"), d.pc("client")
    parts = []
    for cid in _track["ids"]:
        a, b = crate(s, cid), crate(c, cid)
        la, lb = a.get_actor_location(), b.get_actor_location()
        gap = (la - lb).length()
        r = a.get_actor_rotation()
        tilt = max(abs(r.pitch), abs(r.roll))
        _track["maxgap"][cid] = max(_track["maxgap"][cid], gap)
        _track["maxtilt"][cid] = max(_track["maxtilt"][cid], tilt)
        parts.append("%s %s g%.0f t%.0f" % (cid, d._fmt(la), gap, tilt))
    vs, vc = _vol(s), _vol(c)
    cams = []
    for n in ("server", "client"):
        o = _camoff(n)
        m = max(abs(o[0]), abs(o[1]), abs(o[2]))
        _track["cam"][n] = max(_track["cam"][n], m)
        cams.append("%s %.2f" % (n[0], m))
    log("TRK %5.1fs shake s%d c%d draft s%d c%d cam %s | %s" % (
        now - _track["t0"], vs.is_shaking(), vc.is_shaking(), vs.is_drafting(), vc.is_drafting(), " ".join(cams), " | ".join(parts)))
    if now >= _track["until"]:
        summ = []
        for cid in _track["ids"]:
            a, b = crate(s, cid), crate(c, cid)
            fin = (a.get_actor_location() - b.get_actor_location()).length()
            trav = (a.get_actor_location() - _track["start"][cid]).length()
            dy = a.get_actor_location().y - _track["start"][cid].y
            summ.append("%s travel %.0f (dy %+.0f) maxgap %.1f finalgap %.1f maxtilt %.0f" % (cid, trav, dy, _track["maxgap"][cid], fin, _track["maxtilt"][cid]))
        log("TRACK END %s cam max s %.2f c %.2f\n  %s" % (_track["tag"], _track["cam"]["server"], _track["cam"]["client"], "\n  ".join(summ)))
        _track.clear()


_tick_inner = None
_old_tick = _tick


def _tick(dt):  # noqa: F811 (wraps the press scheduler)
    _old_tick(dt)
    if _tick_inner:
        try:
            _tick_inner()
        except Exception as e:
            log("track error %s" % e)
            _track.clear()
