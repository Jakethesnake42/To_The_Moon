# R3: map floor height around a point with downward traces (server world) to plan long walks. Logs "[R3] FLOOR".
import unreal
import cargo_driver as d

def grid(cx, cy, r=2200, step=200, z0=400, z1=-200):
    w = d.pc('server').get_world()
    rows = []
    for y in range(int(cy + r), int(cy - r) - 1, -step):
        row = []
        for x in range(int(cx - r), int(cx + r) + 1, step):
            hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1),
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            if hit:
                t = hit.to_tuple()
                z = t[4].z if hasattr(t[4], 'z') else 0
                row.append('%4d' % int(z))
            else:
                row.append('   .')
        rows.append('y%5d ' % y + ''.join(row))
    unreal.log('[R3] FLOOR x from %d step %d\n' % (cx - r, step) + '\n'.join(rows))
