# Stage 13 NavMesh check, in PIE at the depot (the editor world has the home dock platform's collision over the berth):
#   py "import s13_nav; s13_nav.run()"   (shore leave or any depot phase; the Dynamic NavMesh rebuilds after the swap)
# One path from a cabin seat through the inner door, the hold and the rear door, over the berth and through the archway to
# every attraction point and down the corridor; and the spots that must NOT be paths (DELIVERIES pad, behind the pump,
# the F7 arm pockets, the gap between the post and the port arm).
import unreal
import cargo_driver as d

V = unreal.Vector
N = unreal.NavigationSystemV1


def log(m):
    unreal.log('[S13NAV] ' + m)


def run(who='server'):
    pc = d.pc(who)
    w = pc
    seats = sorted((a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor) if a.get_name().startswith('PassengerSeat') or 'Seat' in a.get_class().get_name()), key=lambda a: a.get_name())
    start = V(0, -1900, 40)
    for a in seats:
        if a.get_actor_location().y < -1700:
            l = a.get_actor_location(); start = V(0, l.y - 13, 40); break
    goals = [('inner door', V(0, -1620, 40)), ('hold middle', V(0, -1000, 40)), ('rear door', V(0, -380, 40)), ('berth', V(0, 0, 40)),
             ('archway', V(-410, -20, 40)), ('archway inside', V(-520, -20, 40))]
    for a in sorted(unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PassengerAttractionPoint), key=lambda x: x.get_name()):
        goals.append(('%s %s' % (str(a.get_editor_property('type')).split('.')[-1].split(':')[0], a.get_name()[-2:]), a.get_actor_location()))
    goals.append(('corridor end', V(-515, 1380, 40)))
    bad = 0
    for name, g in goals:
        q = N.project_point_to_navigation(w, g, None, None, V(60, 60, 300))
        if q is None:
            log('%-24s BAD goal off the NavMesh (%.0f,%.0f)' % (name, g.x, g.y)); bad += 1; continue
        p = N.find_path_to_location_synchronously(w, start, q)
        pts = p.path_points if p else []
        ok = bool(pts) and not p.is_partial() and (pts[-1] - q).length() < 50
        bad += 0 if ok else 1
        L = sum((b - a).length() for a, b in zip(pts, pts[1:]))
        log('%-24s %s %2d pts %6.0f cm (goal %.0f,%.0f)' % (name, 'OK ' if ok else 'BAD', len(pts), L, q.x, q.y))
    # must not be walkable
    nogo = [('DELIVERIES pad', V(0, 300, 40)), ('DELIVERIES pad edge', V(-150, 250, 40)), ('behind the pump', V(-395, 585, 40)),
            ('port arm pocket', V(-200, -330, 40)), ('stbd arm pocket', V(200, -330, 40)), ('post / port arm gap', V(-215, -275, 40)),
            ('post / port arm gap 2', V(-240, -250, 40))]
    for name, g in nogo:
        q = N.project_point_to_navigation(w, g, None, None, V(5, 5, 300))
        walk = q is not None
        bad += 1 if walk else 0
        log('nogo %-22s %s' % (name, 'BAD walkable' if walk else 'OK  not on the NavMesh'))
    log('nav bad %d' % bad)


def grid(x0, x1, y0, y1, step=20, who='server', tag=''):
    """ASCII map of the NavMesh: '#' walkable, '.' not; rows are Y (top = smaller Y, toward the ship), columns X."""
    w = d.pc(who)
    marks = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PassengerCharacter):
        l = a.get_actor_location(); marks[(int(round((l.x - x0) / step)), int(round((l.y - y0) / step)))] = 'P'
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ShoreLeavePost):
        l = a.get_actor_location(); marks[(int(round((l.x - x0) / step)), int(round((l.y - y0) / step)))] = 'S'
    log('GRID %s X %d..%d step %d' % (tag, x0, x1, step))
    yi = 0
    y = y0
    while y <= y1:
        row = ''
        xi = 0
        x = x0
        while x <= x1:
            if (xi, yi) in marks:
                row += marks[(xi, yi)]
            else:
                row += '#' if N.project_point_to_navigation(w, V(x, y, 40), None, None, V(step / 2.0, step / 2.0, 300)) is not None else '.'
            x += step; xi += 1
        log('GRID %5d %s' % (y, row))
        y += step; yi += 1


def back(who='server'):
    """Paths from lounge spots back to the cabin (seat cushions and the aisle by them): partial or full, and the end."""
    w = d.pc(who)
    starts = [('telescope 1', V(-1185, -70, 125)), ('bench 1', V(-960, -174, 125)), ('vending 1', V(-575, 380, 125)), ('booth', V(-955, 690, 125)),
              ('archway', V(-450, -20, 125)), ('berth', V(-100, 0, 125)), ('hold', V(0, -800, 125))]
    goals = [('seat 1A cushion', V(-110, -1847, 127)), ('aisle by 1A', V(0, -1847, 40)), ('inner door', V(0, -1620, 40))]   # cabin refit rows
    for sn, s in starts:
        for gn, g in goals:
            p = N.find_path_to_location_synchronously(w, s, g)
            pts = p.path_points if p else []
            e = pts[-1] if pts else None
            log('BACK %-12s -> %-16s %s %2d pts end %s' % (sn, gn, 'PARTIAL' if (p and p.is_partial()) else ('none' if not pts else 'full   '), len(pts),
                '(%.0f,%.0f)' % (e.x, e.y) if e else '-'))


def stands(who='server'):
    """Each seat's stand point: on the NavMesh? path from the lounge (bench 1) and from the hold."""
    w = d.pc(who)
    for s in sorted(unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PassengerSeat), key=lambda a: str(a.get_editor_property('SeatId'))):
        try:
            st = s.get_stand_location()
        except Exception:
            off = s.get_editor_property('StandOffset'); st = s.get_actor_transform().transform_location(off)
        q = N.project_point_to_navigation(w, st, None, None, V(50, 50, 250))
        r = []
        for sn, sp in (('bench1', V(-960, -174, 125)), ('hold', V(0, -800, 125))):
            p = N.find_path_to_location_synchronously(w, sp, st)
            pts = p.path_points if p else []
            r.append('%s %s' % (sn, 'PARTIAL' if (p and p.is_partial()) else ('none' if not pts else 'full')))
        log('STAND %s at (%.0f,%.0f,%.0f) on-nav(50) %s | %s' % (s.get_editor_property('SeatId'), st.x, st.y, st.z, q is not None, ' '.join(r)))
