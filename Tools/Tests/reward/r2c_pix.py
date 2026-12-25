"""R2 recheck item 10: what a pixel of a PIE window shows. pix(machine, [(x, y), ...]) deprojects each viewport pixel,
traces (complex) and logs "[R2C] PIX (x,y) <actor label or name> / <component> mat <material> at (x,y,z)"."""
import unreal
import cargo_driver as d


def pix(machine, pts):
    pc = d.pc(machine)
    w = pc.get_world()
    pawn = pc.get_controlled_pawn()
    for sx, sy in pts:
        r = unreal.GameplayStatics.deproject_screen_to_world(pc, unreal.Vector2D(sx, sy))
        ok, o, dr = r if len(r) == 3 else (True, r[0], r[1])
        hit = unreal.SystemLibrary.line_trace_single(w, o + dr * 50.0, o + dr * 30000.0, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True,
                                                     [pawn], unreal.DrawDebugTrace.NONE, True)
        t = hit.to_tuple() if hit else None
        if not t or not t[0]:
            unreal.log('[R2C] PIX (%d,%d) miss (sky)' % (sx, sy))
            continue
        a, c = t[9], t[10]
        mat = '-'
        try:
            mat = c.get_material(0).get_name()
        except Exception:
            pass
        unreal.log('[R2C] PIX (%d,%d) %s / %s mesh %s mat %s at (%.0f,%.0f,%.0f)' % (
            sx, sy, a.get_name() if a else '-', c.get_name() if c else '-',
            c.static_mesh.get_name() if c and hasattr(c, 'static_mesh') and c.static_mesh else '-', mat, t[4].x, t[4].y, t[4].z))
