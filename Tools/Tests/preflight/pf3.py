# Stage 3 retest helpers (editor-operator): pawn sampler for the pawn-wall trust sweep.
import time, unreal
import cargo_driver as d
_s = {}
_h = [None]

def _log(m):
    unreal.log("[PF3] " + m)

def _tick(dt):
    if not _s:
        return
    now = time.time()
    if now < _s["next"]:
        return
    _s["next"] = now + _s["period"]
    for who in _s["names"]:
        for side in ("server", who):
            try:
                pw = d.server_pawn(who) if side == "server" else d.pawn(who)
                y = pw.get_actor_location().y
                z = pw.get_actor_location().z
                k = (who, side)
                _s["maxy"][k] = max(_s["maxy"].get(k, -1e9), y)
                _s["minz"][k] = min(_s["minz"].get(k, 1e9), z)
            except Exception as e:
                pass
    if now >= _s["until"]:
        _log("PAWNS END %s: " % _s["tag"] + " | ".join("%s on %s max y %.0f min z %.0f" % (k[0], k[1], v, _s["minz"][k]) for k, v in sorted(_s["maxy"].items())))
        _s.clear()

def sample(names=("client",), seconds=10.0, period=0.05, tag=""):
    _s.clear(); _s.update(names=names, period=period, until=time.time() + seconds, next=0, maxy={}, minz={}, tag=tag)
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)
    _log("PAWNS sampling %s for %.0f s (%s)" % (names, seconds, tag))

def ring_dist(cid, ring_label):
    """Log the cargo-centre-to-ring distance the strap check uses (crate bounds centre vs ring actor location)."""
    import pf_driver as p
    s = d.pc("server")
    c = p.crate(s, cid)
    o, e = c.get_actor_bounds(False)
    r = p.actor(s, ring_label).get_actor_location()
    dist = (o - r).length()
    v = c.get_velocity().length() if hasattr(c, "get_velocity") else -1
    _log("RING %s centre (%.0f, %.0f, %.0f) to %s (%.0f, %.0f, %.0f): %.0f cm, speed %.0f cm/s" % (cid, o.x, o.y, o.z, ring_label, r.x, r.y, r.z, dist, v))
    return dist

_w = {}
def _wtick(dt):
    if not _w:
        return
    now = time.time()
    if now > _w["until"]:
        _log("STRAPWATCH timeout"); _w.clear(); return
    if "pressed" not in _w:
        dist = ring_dist_q(_w["cid"], _w["ring"])
        if dist >= _w["at"]:
            _w["pressed"] = now
            d.key(_w["name"], "E", hold=_w["hold"])
            _log("STRAPWATCH pressed E at %.0f cm" % dist)
    elif now - _w["pressed"] >= _w["report"]:
        ring_dist(_w["cid"], _w["ring"]); _w.clear()

def ring_dist_q(cid, ring_label):
    import pf_driver as p
    s = d.pc("server")
    o, e = p.crate(s, cid).get_actor_bounds(False)
    return (o - p.actor(s, ring_label).get_actor_location()).length()

def strap_when(name, cid, ring_label, at_cm, hold=1.9, report=1.55, timeout=15.0):
    """Keep name aimed at the ring; press E (held) once the crate centre is at_cm from it; log the distance at completion."""
    import pf_driver as p
    p.aim(name, ring_label)
    _w.clear(); _w.update(name=name, cid=cid, ring=ring_label, at=at_cm, hold=hold, report=report, until=time.time() + timeout)
    if _h[0] is None:
        _h[0] = unreal.register_slate_post_tick_callback(_tick)
    unreal.register_slate_post_tick_callback(_wtick) if not _w.get("reg") else None
    _log("STRAPWATCH armed %s %s at %.0f cm" % (cid, ring_label, at_cm))
