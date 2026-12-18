# F6a / ship layout check: every outside job point within 29 m of tether path from a D-ring (Docs/ShipLayout_Plan.md
# 19.7, the cabin refit: 32 m line on the 28 m ship; it was 27 m of a 30 m line, and F6a 22 m of a 25 m line).
# Path = D-ring -> hatch plane centre (the rear door ring's DoorPlane socket; F6a's outer hatch frame as a fallback) ->
# along the placed AGrabRail splines (hops between rails closer than 35 cm) -> straight to the job point. The nearer
# D-ring wins. Run in the editor: Tools/Tests/bridge_runpy.sh Tools/Tests/eva/eva_reach.py 120
import heapq, math
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}


def sock_world(label, socket):
    c = acts[label].static_mesh_component
    return c.get_socket_location(socket) if c.does_socket_exist(socket) else None


def d(a, b):
    return math.sqrt((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2)


# samples every 10 cm along each rail
nodes, edges = [], {}
rails = sorted([a for l, a in acts.items() if l.startswith('EVA_Rail_')], key=lambda a: a.get_actor_label())
per = []
for r in rails:
    sp = r.get_editor_property('spline')
    L = sp.get_spline_length()
    n = max(2, int(L / 10) + 1)
    idx = []
    for k in range(n):
        p = sp.get_location_at_distance_along_spline(L * k / (n - 1), unreal.SplineCoordinateSpace.WORLD)
        nodes.append(p)
        idx.append(len(nodes) - 1)
    per.append((r.get_actor_label(), idx))
    for a, b in zip(idx, idx[1:]):
        w = d(nodes[a], nodes[b])
        edges.setdefault(a, []).append((b, w)); edges.setdefault(b, []).append((a, w))
for i, (la, ia) in enumerate(per):
    for lb, ib in per[i + 1:]:
        for a in ia:
            for b in ib:
                w = d(nodes[a], nodes[b])
                if w < 35.0:
                    edges.setdefault(a, []).append((b, w)); edges.setdefault(b, []).append((a, w))

drings = [acts[l].get_actor_location() for l in sorted(acts) if l.startswith('EVA_DRing_')]
hl = None
for l, a in acts.items():
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        m = c.static_mesh.get_name() if c.static_mesh else ''
        if m == 'SM_ShipExt_RearDoorRing' and c.does_socket_exist('DoorPlane'):
            hl = c.get_socket_location('DoorPlane')
        elif m == 'SM_Airlock_OuterHatch_Frame' and hl is None and c.does_socket_exist('HatchPlane'):
            hl = c.get_socket_location('HatchPlane')
if hl is None or not drings:
    raise RuntimeError('no hatch plane socket (SM_ShipExt_RearDoorRing.DoorPlane) or no EVA_DRing_* actor')
start = len(nodes)
nodes.append(hl)
base = min(d(r, hl) for r in drings)
for i in range(start):
    w = d(hl, nodes[i])
    if w < 200:
        edges.setdefault(start, []).append((i, w))
dist = {start: base}
pq = [(base, start)]
while pq:
    c, u = heapq.heappop(pq)
    if c > dist.get(u, 1e18):
        continue
    for v, w in edges.get(u, []):
        if c + w < dist.get(v, 1e18):
            dist[v] = c + w
            heapq.heappush(pq, (c + w, v))
out('D-ring -> hatch plane %.0f cm; rails %d, samples %d, reached %d' % (base, len(rails), start, len(dist)))
jobs = []
for l in acts:
    if not l.startswith('EVA_'):
        continue
    a = acts[l]
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    for s in ('JobPoint', 'PlateSeat_Out', 'Grab', 'Dent'):
        p = sock_world(l, s)
        if p is not None:
            jobs.append(('%s.%s' % (l[4:], s), p))
worst = 0
for name, p in sorted(jobs):
    # along the rails to the rail point nearest the job, then the reach from there (the walker's real route)
    best = min(((dist[i] + d(nodes[i], p), d(nodes[i], p)) for i in dist if i != start), key=lambda t: t[1])
    worst = max(worst, best[0])
    out('%-34s path %6.0f cm (last reach %4.0f cm) %s' % (name, best[0], best[1], 'OK' if best[0] <= 2900 else 'OVER 29 m'))
out('worst %.0f cm' % worst)
