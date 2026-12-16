"""F2 felt-motion test helpers (PIE, through the bridge). editor-operator.

  f2.sample(seconds, period, tag)   log every period: crates (server pos, speed, awake, client gap), players (both
                                    worlds), camera roll on both machines, frame time; ends with a SUMMARY line.
  f2.stop()                         stop a running sample.
Everything logs as "LogPython: [F2] ...". The tick handle lives on sys (reload-proof, Docs/Gotchas.md).
"""
import math
import sys
import time

import unreal
import cargo_driver as d
import pf_driver as p


def log(msg):
    unreal.log("[F2] " + msg)


def _f(v):
    return "(%.0f,%.0f,%.0f)" % (v.x, v.y, v.z)


def _ids(ctx):
    out = []
    for c in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.CargoCrate):
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        if ci:
            out.append(str(ci.get_editor_property("ManifestId")))
    return sorted(out)


def _crates(ctx):
    res = {}
    for c in unreal.GameplayStatics.get_all_actors_of_class(ctx, unreal.CargoCrate):
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        if ci:
            res[str(ci.get_editor_property("ManifestId"))] = c
    return res


def _cups(ctx):
    cls = getattr(unreal, "PaperCup", None)
    if not cls:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(ctx, cls))


def _prim(a):
    r = a.get_editor_property("root_component")
    return r if isinstance(r, unreal.PrimitiveComponent) else a.get_component_by_class(unreal.PrimitiveComponent)


def _camroll(name):
    pc = d.pc(name)
    cr = pc.player_camera_manager.get_camera_rotation()
    rr = pc.get_control_rotation()
    return cr.roll - rr.roll, cr.roll


S = {}


def sample(seconds=10.0, period=0.5, tag="s", ids=None, cups=True, grav=False):
    s = d.pc("server")
    c = d.pc("client")
    sc, cc = _crates(s), _crates(c)
    ids = [i for i in (ids or sorted(sc)) if i in sc]
    hidden = [i for i in ids if sc[i].get_editor_property("hidden")]
    ids = [i for i in ids if i not in hidden]
    S.clear()
    S.update(dict(t0=time.time(), until=time.time() + seconds, next=0.0, period=period, ids=ids, tag=tag,
                  start={i: sc[i].get_actor_location() for i in ids}, maxgap={i: 0.0 for i in ids},
                  maxspd={i: 0.0 for i in ids}, awake={i: 0 for i in ids}, n=0, dts=[], cams={"server": 0.0, "client": 0.0},
                  camabs={"server": 0.0, "client": 0.0}, cups=cups, grav=grav,
                  cupstart={x.get_name(): x.get_actor_location() for x in _cups(s)},
                  pstart={n: d.server_pawn(n).get_actor_location() for n in ("server", "client")}))
    log("SAMPLE %s start %.0fs ids %s (hidden %s) cups %d" % (tag, seconds, ids, hidden, len(S["cupstart"])))
    _install()


def stop():
    S.clear()


LOOK = {}


def mouse_look(name, yaw_per_frame=1.5, seconds=0.6, pitch_per_frame=0.0):
    """Feed look input through APlayerController::AddYawInput/AddPitchInput every frame (the mouse look path, so the
    camera manager's ProcessViewRotation runs on it). Logs the view rotation before and after."""
    pc = d.pc(name)
    r = pc.player_camera_manager.get_camera_rotation()
    LOOK[name] = dict(until=time.time() + seconds, y=yaw_per_frame, p=pitch_per_frame, r0=r)
    log("LOOK %s start cam(P%.0f Y%.0f R%.0f) ctrl %s" % (name, r.pitch, r.yaw, r.roll, pc.get_control_rotation()))
    _install()


def _look_tick():
    now = time.time()
    for name, L in list(LOOK.items()):
        pc = d.pc(name)
        if now > L["until"]:
            r = pc.player_camera_manager.get_camera_rotation()
            log("LOOK %s end cam(P%.0f Y%.0f R%.0f) ctrl %s (start P%.0f Y%.0f R%.0f)" % (
                name, r.pitch, r.yaw, r.roll, pc.get_control_rotation(), L["r0"].pitch, L["r0"].yaw, L["r0"].roll))
            LOOK.pop(name)
            continue
        pc.add_yaw_input(L["y"])
        if L["p"]:
            pc.add_pitch_input(L["p"])


def _tick(dt):
    if LOOK:
        try:
            _look_tick()
        except Exception as e:
            log("look error %s" % e)
            LOOK.clear()
    if not S:
        return
    S["dts"].append(dt)
    now = time.time()
    if now < S["next"]:
        return
    S["next"] = now + S["period"]
    try:
        _step(now)
    except Exception as e:
        log("sample error %s" % e)
        S.clear()


def _step(now):
    s, c = d.pc("server"), d.pc("client")
    sc, cc = _crates(s), _crates(c)
    parts = []
    for i in S["ids"]:
        a, b = sc[i], cc.get(i)
        la = a.get_actor_location()
        v = a.get_velocity()
        spd = math.hypot(v.x, v.y)
        pr = _prim(a)
        awake = pr.is_any_rigid_body_awake() if pr else False
        gap = (la - b.get_actor_location()).length() if b else -1
        S["maxgap"][i] = max(S["maxgap"][i], gap)
        S["maxspd"][i] = max(S["maxspd"][i], spd)
        S["awake"][i] += 1 if awake else 0
        sec = a.is_secured() if hasattr(a, "is_secured") else "?"
        parts.append("%s %s v%.0f %s%s g%.0f" % (i, _f(la), spd, "A" if awake else "z", "S" if sec is True else "", gap))
    S["n"] += 1
    cams = []
    for n in ("server", "client"):
        rel, ab = _camroll(n)
        S["cams"][n] = max(S["cams"][n], abs(rel))
        S["camabs"][n] = max(S["camabs"][n], abs(ab))
        cams.append("%s%+.1f/%+.1f" % (n[0], rel, ab))
    pl = []
    for n in ("server", "client"):
        sp = d.server_pawn(n)
        lp = d.pawn(n)
        vs = sp.get_velocity()
        extra = ""
        if S.get("grav"):
            try:
                gs = sp.get_editor_property("character_movement").get_gravity_direction()
                gl = lp.get_editor_property("character_movement").get_gravity_direction()
                cr = d.pc(n).player_camera_manager.get_camera_rotation()
                cu = cr.get_up_vector() if hasattr(cr, "get_up_vector") else unreal.MathLibrary.get_up_vector(cr)
                fw = unreal.MathLibrary.get_forward_vector(cr)
                ax = unreal.Vector(0, -1, 0)   # ship nose (roll axis) in Lvl_CargoRun / Lvl_PassengerRun
                side = unreal.Vector(gl.y * ax.z - gl.z * ax.y, gl.z * ax.x - gl.x * ax.z, gl.x * ax.y - gl.y * ax.x)
                gyaw = math.degrees(math.atan2(fw.x * side.x + fw.y * side.y + fw.z * side.z, fw.x * ax.x + fw.y * ax.y + fw.z * ax.z))
                gpitch = math.degrees(math.asin(max(-1.0, min(1.0, -(fw.x * gl.x + fw.y * gl.y + fw.z * gl.z)))))
                extra = " gview(Y%.0f P%.0f)" % (gyaw, gpitch)
                extra += " grav s%s c%s camUp.grav %.2f cam(P%.0f Y%.0f R%.0f) mode %s" % (
                    "(%.2f,%.2f,%.2f)" % (gs.x, gs.y, gs.z), "(%.2f,%.2f,%.2f)" % (gl.x, gl.y, gl.z),
                    -(cu.x * gl.x + cu.y * gl.y + cu.z * gl.z), cr.pitch, cr.yaw, cr.roll,
                    str(lp.get_editor_property("character_movement").movement_mode).split(".")[-1][:8])
            except Exception as e:
                extra = " grav err %s" % e
        pl.append("%s srv%s v(%.0f,%.0f,%.0f) loc%s gap%.0f%s" % (n[0], _f(sp.get_actor_location()), vs.x, vs.y, vs.z,
                                                         _f(lp.get_actor_location()), (sp.get_actor_location() - lp.get_actor_location()).length(), extra))
    dts = S["dts"]
    ft = "dt avg %.1f max %.1f ms" % (1000 * sum(dts) / max(len(dts), 1), 1000 * max(dts or [0]))
    S.setdefault("alldts", []).extend(dts)
    S["dts"] = []
    cup = ""
    if S["cups"] and S["cupstart"]:
        cs = _cups(s)
        cup = " | cups " + " ".join("%s%s" % (x.get_name()[-4:], _f(x.get_actor_location())) for x in cs)
    log("SMP %s %5.1fs cam(rel/abs) %s | %s | %s | %s%s" % (S["tag"], now - S["t0"], " ".join(cams), ft, " | ".join(parts), " | ".join(pl), cup))
    if now >= S["until"]:
        summ = []
        for i in S["ids"]:
            a, b = sc[i], cc.get(i)
            la = a.get_actor_location()
            st = S["start"][i]
            fin = (la - b.get_actor_location()).length() if b else -1
            summ.append("%s travel %.0f (dx %+.0f dy %+.0f) maxspd %.0f awake %d/%d maxgap %.1f finalgap %.1f" % (
                i, (la - st).length(), la.x - st.x, la.y - st.y, S["maxspd"][i], S["awake"][i], S["n"], S["maxgap"][i], fin))
        for n in ("server", "client"):
            sp = d.server_pawn(n).get_actor_location()
            st = S["pstart"][n]
            summ.append("player %s moved (dx %+.0f dy %+.0f)" % (n, sp.x - st.x, sp.y - st.y))
        if S["cupstart"]:
            for x in _cups(s):
                st = S["cupstart"].get(x.get_name())
                if st:
                    l = x.get_actor_location()
                    summ.append("cup %s moved (dx %+.0f dy %+.0f dz %+.0f)" % (x.get_name()[-6:], l.x - st.x, l.y - st.y, l.z - st.z))
        a = S["alldts"]
        a.sort()
        summ.append("frame dt avg %.1f ms p95 %.1f max %.1f (%d frames)" % (
            1000 * sum(a) / max(len(a), 1), 1000 * a[int(len(a) * 0.95)] if a else 0, 1000 * (a[-1] if a else 0), len(a)))
        log("SUMMARY %s cam roll max rel s %.1f c %.1f abs s %.1f c %.1f\n  %s" % (
            S["tag"], S["cams"]["server"], S["cams"]["client"], S["camabs"]["server"], S["camabs"]["client"], "\n  ".join(summ)))
        S.clear()


def _install():
    h = getattr(sys, "_f2_handle", None)
    if h is not None:
        try:
            unreal.unregister_slate_post_tick_callback(h)
        except Exception:
            pass
    sys._f2_handle = unreal.register_slate_post_tick_callback(_tick)


def view(name, x, y, z, pitch=0.0):
    """Aim player name's view at a world point."""
    d.look_at(name, (x, y, z), keep=False)


def secure(cid, on):
    """Server: strap (True) / unstrap (False) crate cid directly (test shortcut, bypasses the tie-down)."""
    p.crate(d.pc("server"), cid).set_secured(bool(on))
    log("%s secured %s" % (cid, on))
