# ASCII map of the navmesh (x across, y down) for a region: '#' nav, '.' none.
w = globals().get('WORLD') or unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
X0, X1, Y0, Y1, S = globals().get('BOX', (-500, 500, -1600, 500, 25))
rows = []
for y in range(Y1, Y0 - 1, -S):
    line = ''
    for x in range(X0, X1 + 1, S):
        r = unreal.NavigationSystemV1.project_point_to_navigation(w, unreal.Vector(x, y, 125), None, None, unreal.Vector(2, 2, 150))
        line += '#' if r else '.'
    rows.append('%6d %s' % (y, line))
w = None
open('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/px_navgrid.txt', 'w').write('x %d..%d step %d\n' % (X0, X1, S) + '\n'.join(rows))
out('grid done')
