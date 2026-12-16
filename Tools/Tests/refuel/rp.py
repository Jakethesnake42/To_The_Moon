"""Stage 5/6 (refuel, payout) test helpers on top of cargo_driver / pf_driver (editor-operator).

  @py|import rp; rp.state('tag')                      # refuel state (server + client) and the nozzle on both machines
  @py|import rp; rp.track(20, 0.1, 'tag')             # nozzle on both machines every period: hose distance, gap, held
  @py|import rp; rp.auto_brace('client', 2.0)         # on every SURGE warning (server state) press E on name for hold s
  @py|import rp; rp.auto_brace(None)                  # off
Everything logs as "LogPython: [RP] ...". Hose distance = reel anchor (station's HoseTether) to the nozzle's hose end.
"""
import time
import math
import unreal
import cargo_driver as d

HOSE_END_LOCAL = unreal.Vector(-15, 0, 13)
_ticks = {}
_handle = None


def log(m):
    unreal.log("[RP] " + m)


def refuel(name="server"):
    gs = unreal.GameplayStatics.get_game_state(d.pc(name))
    return gs.get_component_by_class(unreal.RefuelComponent)


def rs(name="server"):
    return refuel(name).get_refuel_state()


def station(name="server"):
    return unreal.GameplayStatics.get_all_actors_of_class(d.pc(name), unreal.FuelPumpStation)[0]


def nozzle(name="server"):
    return d.crates(d.pc(name))["DEPOT_NOZZLE"]


def hose_dist(name="server"):
    n = nozzle(name)
    end = n.get_actor_transform().transform_location(HOSE_END_LOCAL)
    anchor = station(name).get_editor_property("HoseTether").get_world_location()
    return (end - anchor).length()


def _sstate(s):
    return "open %s closed %s tank %.0f/%.0f (%.1f%%) pumped %.0f flow %.0f pump %s handle %s clip %s seated %s holstered %s surge %s surges %d braced %d pops %d spill %.0f bracers %d" % (
        s.open, s.closed, s.tank_litres, s.tank_capacity_litres, 100.0 * s.tank_litres / max(1.0, s.tank_capacity_litres), s.pumped_litres,
        s.flow_litres_per_second, s.pump_on, s.handle_held, s.clipped, s.seated_nozzle is not None, s.nozzle_holstered,
        s.surge_state, s.surges, s.surges_braced, s.pop_outs, s.spilled_litres, len(s.bracers))


def state(tag=""):
    lines = ["STATE %s" % tag]
    for n in ("server", "client"):
        try:
            s = rs(n)
            z = nozzle(n)
            lines.append("  %s: %s | nozzle %s hose %.0f" % (n, _sstate(s), d._fmt(z.get_actor_location()), hose_dist(n)))
        except Exception as e:
            lines.append("  %s: %s" % (n, e))
    log("\n".join(lines))


def _install():
    global _handle
    if _handle is None:
        _handle = unreal.register_slate_post_tick_callback(_tick)


def _tick(dt):
    for k, f in list(_ticks.items()):
        try:
            f()
        except Exception as e:
            log("tick %s error %s" % (k, e))
            _ticks.pop(k, None)


# ---- nozzle track
_tr = {}


def track(seconds=20.0, period=0.1, tag="noz"):
    _tr.clear()
    _tr.update(dict(t0=time.time(), until=time.time() + seconds, next=0.0, period=period, tag=tag, maxgap=0.0,
                    maxd={"server": 0.0, "client": 0.0}, n=0))
    log("NTRACK %s start" % tag)
    _ticks["track"] = _track_tick
    _install()


def _track_tick():
    now = time.time()
    if now < _tr["next"]:
        return
    _tr["next"] = now + _tr["period"]
    a, b = nozzle("server"), nozzle("client")
    la, lb = a.get_actor_location(), b.get_actor_location()
    gap = (la - lb).length()
    ds, dc = hose_dist("server"), hose_dist("client")
    _tr["maxgap"] = max(_tr["maxgap"], gap)
    _tr["maxd"]["server"] = max(_tr["maxd"]["server"], ds)
    _tr["maxd"]["client"] = max(_tr["maxd"]["client"], dc)
    s = rs("server")
    log("NTRK %5.1fs s %s hose %.0f | c %s hose %.0f | gap %.0f | tank %.1f%% seated %s surge %s" % (
        now - _tr["t0"], d._fmt(la), ds, d._fmt(lb), dc, gap, 100.0 * s.tank_litres / max(1.0, s.tank_capacity_litres),
        s.seated_nozzle is not None, s.surge_state))
    if now >= _tr["until"]:
        log("NTRACK END %s maxgap %.1f finalgap %.1f max hose dist server %.0f client %.0f" % (
            _tr["tag"], _tr["maxgap"], gap, _tr["maxd"]["server"], _tr["maxd"]["client"]))
        _ticks.pop("track", None)


# ---- react to surge warnings
_br = {}


def auto_brace(name, hold=2.0, aim_at=None):
    """name None = off. Presses E on name for hold s each time the server's surge state turns to Warning."""
    if name is None:
        _ticks.pop("brace", None)
        log("auto brace off")
        return
    _br.clear()
    _br.update(dict(name=name, hold=hold, last=unreal.RefuelSurgeState.NONE, n=0))
    if aim_at is not None:
        d.look_at(name, aim_at, keep=True)
    _ticks["brace"] = _brace_tick
    _install()
    log("auto brace on: %s holds E %.1f s on each SURGE warning" % (name, hold))


def _brace_tick():
    s = rs("server").surge_state
    if s == unreal.RefuelSurgeState.WARNING and _br["last"] != unreal.RefuelSurgeState.WARNING:
        _br["n"] += 1
        d.key(_br["name"], "E", _br["hold"])
        log("auto brace #%d: %s presses E for %.1f s" % (_br["n"], _br["name"], _br["hold"]))
    _br["last"] = s


# ---- wait for a condition on the server's refuel state, then run code (module globals)
def when(cond, then, timeout=120.0, tag="when"):
    t0 = time.time()

    def f():
        try:
            ok = eval(cond, globals(), {"s": rs("server")})
        except Exception as e:
            log("when %s cond error %s" % (tag, e)); _ticks.pop("when_" + tag, None); return
        if ok:
            _ticks.pop("when_" + tag, None)
            log("WHEN %s met after %.1f s" % (tag, time.time() - t0))
            exec(then, globals())
        elif time.time() - t0 > timeout:
            _ticks.pop("when_" + tag, None)
            log("WHEN %s TIMEOUT" % tag)
    _ticks["when_" + tag] = f
    _install()


# ---- results screen (stage 6)
def results_widgets():
    """(world name, widget) for every live URunResultsWidget."""
    res = []
    for w in unreal.ObjectIterator(unreal.RunResultsWidget):
        try:
            wn = w.get_world().get_name() if w.get_world() else "?"
        except Exception:
            wn = "?"
        res.append((wn, w))
    return res


def screens(tag=""):
    lines = ["SCREENS %s" % tag]
    for wn, w in results_widgets():
        lines.append("  %s %s in viewport %s visible %s" % (wn, w.get_name(), w.is_in_viewport(), w.is_visible()))
    log("\n".join(lines))


def press_continue(name="server", times=1):
    """Broadcast OnClicked on the CONTINUE button of name's results screen (the button's own binding; no OS input)."""
    world = d.pc(name).get_world()
    n = 0
    for b in unreal.ObjectIterator(unreal.Button):
        try:
            if b.get_world() != world:
                continue
            o = b.get_outer()
            owner = None
            while o is not None:
                if isinstance(o, unreal.RunResultsWidget):
                    owner = o
                    break
                o = o.get_outer()
            if owner is None or not b.is_visible():
                continue
            for _ in range(times):
                b.on_clicked.broadcast()
                n += 1
        except Exception as e:
            log("press_continue: %s" % e)
    log("press_continue %s: %d click(s) broadcast" % (name, n))


def holding(name="client"):
    """True if name's own pawn (in name's world) holds something."""
    ch = d.pc(name).get_controlled_pawn()
    g = ch.get_editor_property("Grabber") if ch else None
    return bool(g and g.get_held_grabbable())



def cable(tag=""):
    """Hose cable (ISM made at runtime by UHoseTetherComponent) on every machine: instances, visible, hidden in game."""
    lines = ["CABLE %s" % tag]
    for name in ("server", "client"):
        try:
            st = station(name)
            for c in st.get_components_by_class(unreal.InstancedStaticMeshComponent):
                lines.append("  %s %s instances %d visible %s actor hidden %s first %s" % (
                    name, c.get_name(), c.get_instance_count(), c.is_visible(), st.get_editor_property('bHidden'),
                    c.get_instance_transform(0, True).translation if c.get_instance_count() else None))
        except Exception as e:
            lines.append("  %s error %s" % (name, e))
    log("\n".join(lines))


def tip(tag=""):
    """Depot nozzle spout tip (55,0,8) in world vs the port mouth (DepotSeatPoint) on both machines."""
    lines = ["TIP %s" % tag]
    for name in ("server", "client"):
        n = nozzle(name)
        t = n.get_actor_transform().transform_location(unreal.Vector(55, 0, 8))
        port = [a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(name), unreal.FuelPortSocket)][0]
        sp = port.get_editor_property('DepotSeatPoint').get_world_location()
        lines.append("  %s tip (%.0f, %.0f, %.0f) port mouth (%.0f, %.0f, %.0f) dist %.1f | nozzle (%.0f, %.0f, %.0f) rot %s" % (
            name, t.x, t.y, t.z, sp.x, sp.y, sp.z, (t - sp).length(), n.get_actor_location().x, n.get_actor_location().y,
            n.get_actor_location().z, n.get_actor_rotation()))
    log("\n".join(lines))


def htip(tag=""):
    """Depot nozzle tip vs the holster's tip spot (HolsterSocket x SpoutTipLocal) on the server, plus the angle."""
    st = station("server"); n = nozzle("server")
    tl = st.get_editor_property("NozzleSpoutTipLocal")
    hs = st.get_editor_property("HolsterSocket").get_world_transform()
    a = n.get_actor_transform().transform_location(tl); b = hs.transform_location(tl)
    fa = n.get_actor_forward_vector(); fb = hs.rotation.get_forward_vector() if hasattr(hs.rotation, 'get_forward_vector') else hs.transform_direction(unreal.Vector(1, 0, 0))
    ang = math.degrees(math.acos(max(-1, min(1, fa.dot(fb)))))
    log("HTIP %s tip (%.0f, %.0f, %.0f) holster tip (%.0f, %.0f, %.0f) dist %.1f angle %.1f" % (tag, a.x, a.y, a.z, b.x, b.y, b.z, (a - b).length(), ang))
