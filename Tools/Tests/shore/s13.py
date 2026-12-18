# Stage 13 test helpers (PIE bridge): import s13 (Tools/Tests/shore on sys.path). Docs/PassengerExtras_Plan.md section 3.
import unreal
import cargo_driver as d


def log(m):
    unreal.log('[S13] ' + m)


def vis(who='server', tag=''):
    """The lounge and berth meshes on this machine: H hidden / v shown, C collision on."""
    pc = d.pc(who)
    r = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.StaticMeshActor):
        m = a.static_mesh_component.static_mesh
        n = m.get_name() if m else ''
        if 'Lounge' in n or 'Depot_Berth' in n or n.startswith('SM_Dock_Platform'):
            r.append('%s:%s%s%s' % (n[3:], 'H' if a.get_editor_property('hidden') else 'v', 'C' if a.get_actor_enable_collision() else '',
                                    '' if a.static_mesh_component.is_visible() else '(inv)'))
    for cls in (unreal.ShoreLeavePost, unreal.LoungeShutter):
        for a in unreal.GameplayStatics.get_all_actors_of_class(pc, cls):
            r.append('%s:%s%s' % (a.get_name(), 'H' if a.get_editor_property('hidden') else 'v', 'C' if a.get_actor_enable_collision() else ''))
    log('VIS %s %s | %s' % (tag, who, ' '.join(sorted(r))))


def paxpos(who='server', tag=''):
    pc = d.pc(who)
    r = []
    for a in sorted(unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.PassengerCharacter), key=lambda x: x.get_name()):
        l = a.get_actor_location()
        r.append('%s (%.0f,%.0f,%.0f)' % (a.get_name()[-6:], l.x, l.y, l.z))
    log('PAXPOS %s %s | %s' % (tag, who, ' | '.join(r)))


def pax(who, idx):
    pc = d.pc(who)
    ps = sorted(unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.PassengerCharacter), key=lambda x: x.get_name())
    return ps[idx] if idx < len(ps) else None


def lights(who='server', sput=None, wash=None, sky=None, sun=None, tag=''):
    """PIE only: scale the lounge lights on this machine (absolute intensities) and optionally the sky / sun; logs them."""
    pc = d.pc(who)
    r = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.PointLight):
        l = a.get_actor_label()
        c = a.point_light_component
        if l.startswith('LG_Light_Sputnik') and sput is not None:
            c.set_intensity(sput)
        if l.startswith('LG_Light_Wash') and wash is not None:
            c.set_intensity(wash)
        r.append('%s %.0f' % (l, c.intensity))
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.SkyLight):
        if sky is not None:
            a.light_component.set_intensity(sky)
        r.append('sky %.2f' % a.light_component.intensity)
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.DirectionalLight):
        if sun is not None:
            a.light_component.set_intensity(sun)
        r.append('sun %.2f' % a.light_component.intensity)
    log('LIGHTS %s %s | %s' % (tag, who, ' | '.join(r)))


def trace(who, a, b, tag=''):
    """Line trace (Visibility) a->b on this machine; logs the hit actor and point."""
    pc = d.pc(who)
    h = unreal.SystemLibrary.line_trace_single(pc, unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    if h:
        t = h.to_tuple()
        log('TRACE %s %s->%s hit %s at (%.0f,%.0f,%.0f)' % (tag, a, b, t[9].get_actor_label() if t[9] else None, t[4].x, t[4].y, t[4].z))
    else:
        log('TRACE %s %s->%s clear' % (tag, a, b))


def label_actor(who, label):
    pc = d.pc(who)
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor):
        if a.get_actor_label() == label:
            return a


_tk = {}


def _tk_tick(dt):
    import time
    if not _tk or time.time() > _tk['until']:
        if _tk.get('h') is not None:
            unreal.unregister_slate_post_tick_callback(_tk['h'])
            log('LEADTRACK %s done, max gap %.0f' % (_tk['tag'], _tk['max']))
            _tk.clear()
        return
    if time.time() < _tk['next']:
        return
    _tk['next'] = time.time() + _tk['period']
    try:
        import px
        a = px.pax(d.pc('server'))[_tk['pid']]
        c = d.server_pawn(_tk['who']).get_actor_location()
        l = a.get_actor_location()
        g = ((l.x - c.x) ** 2 + (l.y - c.y) ** 2) ** 0.5
        _tk['max'] = max(_tk['max'], g)
        log('LT %s pax (%.0f,%.0f) crew (%.0f,%.0f) gap %.0f' % (_tk['tag'], l.x, l.y, c.x, c.y, g))
    except Exception as e:
        log('LT err %s' % e)


def leadtrack(pid, who='server', seconds=15.0, period=0.25, tag='lead'):
    """Log the server-side gap between a passenger and a crew member every period s (the lead / carry test)."""
    import time
    if _tk.get('h') is not None:
        unreal.unregister_slate_post_tick_callback(_tk['h'])
    _tk.clear()
    _tk.update(dict(pid=pid, who=who, until=time.time() + seconds, period=period, next=0.0, tag=tag, max=0.0))
    _tk['h'] = unreal.register_slate_post_tick_callback(_tk_tick)


def press_button(who, text):
    """Fire OnClicked on this machine's UMG button whose first child text contains `text` (results FULL STATEMENT)."""
    n = 0
    for w in unreal.WidgetBlueprintLibrary.get_all_widgets_of_class(d.pc(who), unreal.Button, False):
        t = ''
        try:
            c = w.get_child_at(0)
            t = str(c.get_text()) if c and hasattr(c, 'get_text') else ''
        except Exception as e:
            t = 'err %s' % e
        log('BTN %s [%s]' % (who, t))
        if text in t:
            w.on_clicked.broadcast(); n += 1
    log('BTN %s pressed %d' % (who, n))


_pt = {}


def _pt_tick(dt):
    import time
    if not _pt or time.time() > _pt['until']:
        if _pt.get('h') is not None:
            unreal.unregister_slate_post_tick_callback(_pt['h'])
            log('PAXTRACK %s done' % _pt['tag'])
            _pt.clear()
        return
    if time.time() < _pt['next']:
        return
    _pt['next'] = time.time() + _pt['period']
    try:
        import px
        r = []
        for pid, a in sorted(px.pax(d.pc('server')).items()):
            l = a.get_actor_location(); v = a.get_velocity()
            r.append('%s (%.0f,%.0f) v%.0f' % (pid, l.x, l.y, (v.x ** 2 + v.y ** 2) ** 0.5))
        log('PT %s %.1f | %s' % (_pt['tag'], time.time() - _pt['t0'], ' | '.join(r)))
    except Exception as e:
        log('PT err %s' % e)


def paxtrack(seconds=10.0, period=0.5, tag='pt'):
    import time
    if _pt.get('h') is not None:
        unreal.unregister_slate_post_tick_callback(_pt['h'])
    _pt.clear()
    _pt.update(dict(until=time.time() + seconds, period=period, next=0.0, tag=tag, t0=time.time()))
    _pt['h'] = unreal.register_slate_post_tick_callback(_pt_tick)
