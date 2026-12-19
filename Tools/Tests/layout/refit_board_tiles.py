# PIE: list EVA_SuitColourBoard's mesh components per machine (name, mesh, material, world scale), the card material
# and each tile's / mat's size, so "your colour biggest, worn smallest, free between" can be read from the log.
import unreal
import cargo_driver as d


def tiles(tag=''):
    for m in ('server', 'client'):
        for b in unreal.GameplayStatics.get_all_actors_of_class(d.pc(m), unreal.EvaSuitColourBoard):
            rows = []
            for c in b.get_components_by_class(unreal.StaticMeshComponent):
                if not c.is_visible():
                    continue
                mat = c.get_material(0)
                s = c.get_world_scale()
                rows.append('%s:%s:%s:%.3fx%.3f' % (c.get_name(), c.static_mesh.get_name() if c.static_mesh else '-',
                                                   mat.get_name() if mat else '-', s.y, s.z))
            d.log('[BT] %s %s %s' % (tag, m, ' | '.join(rows)))
