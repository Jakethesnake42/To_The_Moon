# Load Lvl_PassengerRun and probe the hold walls (line traces) for placement.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if 'PassengerRun' not in w.get_name():
    w = None
    les.load_level('/Game/Maps/Test/Lvl_PassengerRun')
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
L = ['world ' + w.get_name()]
def tr(a, b):
    h = unreal.SystemLibrary.line_trace_single(w, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    if h is None: return None
    t = h.to_tuple()
    return (t[4], t[9].get_actor_label() if t[9] else None) if t[0] else None
V = unreal.Vector
for y in (-600, -1000, -1200):
    for z in (40, 100, 140, 180, 220, 260, 300):
        r1 = tr(V(0, y, z), V(-400, y, z)); r2 = tr(V(0, y, z), V(400, y, z))
        L.append('y %d z %d  -X %s  +X %s' % (y, z, r1[0].x if r1 else None, r2[0].x if r2 else None))
for x, y in ((0, -700), (0, -1000), (0, 200), (0, -300)):
    r = tr(V(x, y, 300), V(x, y, -100)); L.append('floor at %d %d: %s' % (x, y, r))
r = tr(V(0, -1000, 150), V(0, -2000, 150)); L.append('nose wall y %s' % (r,))
r = tr(V(0, -1000, 150), V(0, 0, 150)); L.append('dock wall y %s' % (r,))
r = tr(V(0, -1000, 100), V(0, -1000, 600)); L.append('ceiling %s' % (r,))
w = None
out('\n'.join(L))
