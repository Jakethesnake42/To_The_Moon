# Ship layout check (passenger level): the NavMesh path from the gate to the cabin aisle by each seat row, the cockpit
# door and the Gibby Fizz, through the rear door, the hold and bulkhead A's 100 cm inner door. Pass 'rebuild' first:
#   bridge_runpy.sh layout_nav.py (it rebuilds; run it twice, the build is async) . Run in the editor through the bridge.
import unreal
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
A = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
N = unreal.NavigationSystemV1
start = A['PX_PassengerSpawn_0'].get_actor_location()
V = unreal.Vector
goals = [('hold middle', V(0, -1000, 40)), ('cabin by bulkhead A', V(0, -1680, 40))]
goals += [('aisle by ' + l, V(0, A[l].get_actor_location().y - 13, 40)) for l in sorted(x for x in A if x.startswith('PX_Seat_'))]
goals += [('cockpit door dawdle', A['PX_Dawdle_CockpitDoor'].get_actor_location()), ('porthole dawdle', A['PX_Dawdle_Porthole'].get_actor_location()),
          ('fizz front', V(110, -1680, 40))]
bad = 0
for name, g in goals:
    q = N.project_point_to_navigation(world, g, None, None, V(60, 60, 300))
    if q is None:
        out('%-26s BAD goal off the NavMesh %s' % (name, g)); bad += 1; continue
    p = N.find_path_to_location_synchronously(world, start, q)
    pts = p.path_points if p else []
    ok = bool(pts) and not p.is_partial() and (pts[-1] - q).length() < 50
    bad += 0 if ok else 1
    L = sum((b - a).length() for a, b in zip(pts, pts[1:]))
    door = [round(x.x) for x in pts if -1700 < x.y < -1540]
    out('%-26s %s %2d pts %6.0f cm, near the inner door at x %s' % (name, 'OK ' if ok else 'BAD', len(pts), L, door))
out('nav paths bad %d' % bad)
