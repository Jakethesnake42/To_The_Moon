# Nav coverage at the flight deck (Lvl_PassengerRun): cockpit doorway point, dawdle point, path from the gate.
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
L = []
for name, p in (('cockpit point', (0, -1320)), ('cockpit dawdle', (125, -1465)), ('seat exit', (-80, -1442)), ('aisle row1', (0, -1150)), ('crew quarters', (-90, -1335))):
    r = unreal.NavigationSystemV1.project_point_to_navigation(w, unreal.Vector(p[0], p[1], 125), None, None, unreal.Vector(30, 30, 150))
    L.append('%s %s -> %s' % (name, p, r))
for a, b in (((-150, 100), (0, -1320)), ((-150, 100), (125, -1465))):
    path = unreal.NavigationSystemV1.find_path_to_location_synchronously(w, unreal.Vector(a[0], a[1], 125), unreal.Vector(b[0], b[1], 125))
    pts = path.get_editor_property('path_points') if path else []
    L.append('path %s -> %s: %d pts, partial %s, len %.0f' % (a, b, len(pts), path.is_partial() if path else None, path.get_path_length() if path else -1))
out('\n'.join(L))
