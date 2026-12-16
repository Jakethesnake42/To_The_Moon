w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
L = []
for x, y in globals().get('PTS', [(-150, 400), (0, 380), (200, 420), (-150, 300), (0, -1000), (-40, -1000), (-60, -1000)]):
    hs = unreal.SystemLibrary.line_trace_multi(w, unreal.Vector(x, y, 400), unreal.Vector(x, y, -50), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    L.append('%s: %s' % ((x, y), [(h.to_tuple()[9].get_actor_label() if h.to_tuple()[9] else None, round(h.to_tuple()[4].z)) for h in (hs or [])]))
    hs = unreal.SystemLibrary.sphere_trace_multi(w, unreal.Vector(x, y, 130), unreal.Vector(x, y, 131), 34, unreal.TraceTypeQuery.TRACE_TYPE_QUERY2, False, [], unreal.DrawDebugTrace.NONE, True)
    L.append('   overlap r34 z130 (camera ch): %s' % [h.to_tuple()[9].get_actor_label() if h.to_tuple()[9] else h.to_tuple()[10] for h in (hs or [])])
w = None
out('\n'.join(L))
