# Set the level's RecastNavMesh to Dynamic generation, report nav coverage at key points, save the map.
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
L = []
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.RecastNavMesh):
        a.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
        L.append('%s runtime %s' % (a.get_actor_label(), a.get_editor_property('runtime_generation')))
        a.set_folder_path('Nav')
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if globals().get('REBUILD', True): unreal.SystemLibrary.execute_console_command(w, 'RebuildNavigation')
nav = unreal.NavigationSystemV1.get_navigation_system(w)
for name, p in (('queue0', (-150, 100)), ('mat', (150, 300)), ('doorway', (0, -408)), ('aisle row2', (0, -1050)), ('stand 2A', (-35, -1050)), ('stand 2B', (35, -1050)), ('rack front', (0, -600)), ('cockpit dawdle', (60, -1530)), ('porthole dawdle', (-150, -800)), ('poster dawdle', (-330, 300)), ('depot berth', (0, 300))):
    r = unreal.NavigationSystemV1.project_point_to_navigation(w, unreal.Vector(p[0], p[1], 125), None, None, unreal.Vector(30, 30, 150))
    L.append('%s %s -> %s' % (name, p, r))
for a, b in (((-150, 100), (-35, -1050)), ((-150, 400), (35, -1150)), ((-150, 100), (60, -1530))):
    path = unreal.NavigationSystemV1.find_path_to_location_synchronously(w, unreal.Vector(a[0], a[1], 125), unreal.Vector(b[0], b[1], 125))
    pts = path.get_editor_property('path_points') if path else []
    L.append('path %s -> %s: %d pts, partial %s, len %.0f' % (a, b, len(pts), path.is_partial() if path else None, path.get_path_length() if path else -1))
w = None
out('\n'.join(L))
