"""F3 damage-zone PIE test probes (through the bridge; see f3t_lib.sh).

snap(tag): one [F3] SNAP line per machine with the replicated damage state and what that machine's zone actors, board,
console needle and effects actually show, so host and client can be compared line by line.
bursts_on(): counts NS_HitBurst components spawned per PIE world (one [F3] BURST line each); bursts() prints totals.
"""
import sys
import unreal
import pie_console_bridge as bridge

Z = unreal.ShipDamageZone
ZONES = [('Nose', Z.NOSE), ('CabinPort', Z.CABIN_PORT), ('CabinStarboard', Z.CABIN_STARBOARD), ('CargoHold', Z.CARGO_HOLD),
         ('EngineBay', Z.ENGINE_BAY), ('ThrusterLeft', Z.THRUSTER_LEFT), ('ThrusterRight', Z.THRUSTER_RIGHT),
         ('Antenna', Z.ANTENNA)]


def log(msg):
    unreal.log('[F3] ' + msg)


def _st(e):
    return str(e).split('.')[-1].split(':')[0].replace('ShipZoneState', '').strip('<> ')


def _mesh(c):
    try:
        m = c.static_mesh
        return m.get_name().replace('SM_', '') if m else '-'
    except Exception:
        return '?'


def _fx(actor):
    res = []
    for nc in actor.get_components_by_class(unreal.NiagaraComponent):
        a = nc.get_asset()
        res.append('%s%s' % (a.get_name().replace('NS_', '') if a else '?', '+' if nc.is_active() else '-'))
    return res


def _prop(actor, name):
    try:
        return actor.get_editor_property(name)
    except Exception:
        return None


def machine(name, pc):
    dmg = unreal.ShipDamageComponent.get(pc)
    if not dmg:
        return '%s: no damage component' % name
    parts = ['hull %d towed %s frozen %s' % (dmg.get_hull_integrity(), dmg.is_towed(), dmg.is_bill_frozen())]
    zs = []
    for zn, ze in ZONES:
        s = dmg.get_zone_state(ze)
        f = ''
        if s.on_fire: f += 'F'
        if s.scorched: f += 's'
        j = ' j%d' % s.junk_mask if s.junk_mask else ''
        zs.append('%s=%s%s(w%s,#%d)%s' % (zn, _st(s.state), ('+' + f) if f else '', _st(s.worst_state)[:3], s.hit_serial, j))
    parts.append(' '.join(zs))
    vis = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.ShipDamageZoneActor):
        lab = a.get_class().get_name()
        zn = _st(a.get_zone())
        shown = []
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.is_visible() and c.static_mesh:
                extra = ''
                if c.get_name() == 'JunctionDoor':
                    extra = '@%.0f' % c.get_relative_transform().rotation.rotator().yaw
                if c.get_name() == 'Fuse':
                    extra = '@z%.1f' % c.get_relative_transform().translation.z
                if c.get_name() == 'BoxScorch':
                    extra = '@x%.1f' % c.get_relative_transform().scale3d.x
                if c.get_name() == 'Panel' and 'Wall' in lab:
                    extra = ':' + _mesh(c).replace('Zone_WallPanel_', '')
                if c.get_name() == 'PoppedTieDown':
                    extra = '@%s' % c.get_collision_profile_name()
                shown.append(c.get_name() + extra)
        vis.append('%s{%s fx:%s}' % (zn, ','.join(shown), ','.join(_fx(a))))
    parts.append(' '.join(vis))
    for b in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.HullStatusBoard):
        lenses = []
        for c in b.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_name().startswith('Lens_'):
                lenses.append('%s:%s' % (c.get_name()[5:], _mesh(c).replace('HullBoard_Lens_', '')))
        parts.append('board ' + ' '.join(lenses))
    for con in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.FlightDeckConsole):
        for c in con.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_name() == 'HullNeedle':
                parts.append('needle yaw %.1f vis %s' % (c.get_relative_transform().rotation.rotator().yaw, c.is_visible()))
            if c.get_name() == 'HullSlotPlate':
                parts.append('dial %s' % _mesh(c))
    return '%s: %s' % (name, ' | '.join(parts))


def snap(tag=''):
    for name, pc in sorted(bridge._local_pie_pcs().items()):
        log('SNAP %s %s' % (tag, machine(name, pc)))


def status(tag=''):
    """Short line per machine: hull, towed, frozen and every zone state."""
    for name, pc in sorted(bridge._local_pie_pcs().items()):
        dmg = unreal.ShipDamageComponent.get(pc)
        if not dmg:
            continue
        zs = []
        for zn, ze in ZONES:
            s = dmg.get_zone_state(ze)
            zs.append('%s=%s%s' % (zn, _st(s.state), '+F' if s.on_fire else ''))
        log('STAT %s %s: hull %d towed %s frozen %s %s' % (tag, name, dmg.get_hull_integrity(), dmg.is_towed(), dmg.is_bill_frozen(), ' '.join(zs)))


# ---- hit burst counter ----
BURSTS = {}
_SEEN = set()


def _world_key(path):
    if 'UEDPIE_' not in path:
        return None
    idx = int(path.split('UEDPIE_')[1].split('_')[0])
    return 'server' if idx == 0 else ('client' if idx == 1 else 'client%d' % idx)


def _burst_tick(dt):
    try:
        if not bridge._local_pie_pcs():
            return
        for nc in unreal.ObjectIterator(unreal.NiagaraComponent):
            p = nc.get_path_name()
            if p in _SEEN:
                continue
            a = nc.get_asset()
            if not a or a.get_name() != 'NS_HitBurst':
                continue
            k = _world_key(p)
            if not k:
                continue
            _SEEN.add(p)
            BURSTS[k] = BURSTS.get(k, 0) + 1
            loc = nc.get_world_location()
            log('BURST %s #%d at (%.0f,%.0f,%.0f)' % (k, BURSTS[k], loc.x, loc.y, loc.z))
    except Exception as e:  # never let a stale world kill the editor tick
        log('burst tick error %s' % e)


def bursts_on():
    bursts_off()
    BURSTS.clear()
    sys._f3_handle = unreal.register_slate_post_tick_callback(_burst_tick)
    log('burst counter on')


def bursts_off():
    h = getattr(sys, '_f3_handle', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        sys._f3_handle = None


def bursts(tag=''):
    log('BURSTS %s %s' % (tag, dict(sorted(BURSTS.items()))))


# ---- crate watch (popped tie-down) ----
_W = {}


def _crate(pc, cid):
    for c in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.CargoCrate):
        ci = c.get_component_by_class(unreal.CargoItemComponent)
        if ci and str(ci.get_editor_property('ManifestId')) == cid:
            return c


def _watch_tick(dt):
    try:
        import time
        if not _W or time.time() > _W['until']:
            if _W:
                for who, (mx, c) in _W['max'].items():
                    l = c.get_actor_location()
                    log('WATCH %s %s %s: peak %.0f cm/s, end (%.0f,%.0f,%.0f), tilt P%.0f R%.0f' % (_W['tag'], _W['cid'], who, mx, l.x, l.y, l.z, c.get_actor_rotation().pitch, c.get_actor_rotation().roll))
                _W.clear()
            return
        for who, (mx, c) in list(_W['max'].items()):
            v = c.get_velocity().length()
            if v > mx:
                _W['max'][who] = (v, c)
    except Exception as e:
        log('watch error %s' % e); _W.clear()


def watch(cid, seconds=4.0, tag=''):
    import time
    _W.clear()
    _W.update({'cid': cid, 'tag': tag, 'until': time.time() + seconds,
               'max': {who: (0.0, _crate(pc, cid)) for who, pc in bridge._local_pie_pcs().items()}})
    if getattr(sys, '_f3w_handle', None) is None:
        sys._f3w_handle = unreal.register_slate_post_tick_callback(_watch_tick)


def watch_off():
    h = getattr(sys, '_f3w_handle', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        sys._f3w_handle = None


def fxloc(system='NS_Fire_Small', who='server'):
    """World location of every live NiagaraComponent of this system in one PIE world, with its owner."""
    pc = bridge._local_pie_pcs()[who]
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor):
        for c in a.get_components_by_class(unreal.NiagaraComponent):
            asset = c.get_asset()
            if asset and asset.get_name() == system:
                l = c.get_world_location(); f = c.get_forward_vector()
                log('FX %s %s on %s: at (%.1f,%.1f,%.1f) fwd (%.2f,%.2f,%.2f) active %s' % (
                    system, who, a.get_actor_label() if hasattr(a, 'get_actor_label') else a.get_name(), l.x, l.y, l.z, f.x, f.y, f.z, c.is_active()))
