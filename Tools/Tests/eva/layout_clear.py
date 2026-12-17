# Ship layout check: world bounds of the exterior pieces against the dock, pad and depot berth geometry (AABB overlap).
# Run in the editor: Tools/Tests/bridge_runpy.sh <abs path>/layout_clear.py 120
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
A = {a.get_actor_label(): a for a in eas.get_all_level_actors()}


def box(a):
    o, e = a.get_actor_bounds(True)
    return (o.x - e.x, o.y - e.y, o.z - e.z), (o.x + e.x, o.y + e.y, o.z + e.z)


ship = [l for l in A if l.startswith('EVA_ShipExt_') or l.startswith('EVA_Pod_') or l.startswith('SL_')]
for l in sorted(ship):
    lo, hi = box(A[l])
    out('%-28s x %7.1f..%7.1f  y %7.1f..%7.1f  z %6.1f..%6.1f' % (l, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]))
env = [l for l in A if isinstance(A[l], unreal.StaticMeshActor) and not (l.startswith('EVA_') or l.startswith('SL_'))
       and not any(s in l for s in ('Starfield', 'Planet', 'DepotStation', 'FD_', 'F5_'))]
for s in sorted(ship):
    slo, shi = box(A[s])
    for l in sorted(env):
        lo, hi = box(A[l])
        ov = [min(shi[k], hi[k]) - max(slo[k], lo[k]) for k in range(3)]
        if all(v > 0 for v in ov):
            out('OVERLAP %-26s with %-22s by (%.0f, %.0f, %.0f) cm  env z %.1f..%.1f' % (s, l, ov[0], ov[1], ov[2], lo[2], hi[2]))
