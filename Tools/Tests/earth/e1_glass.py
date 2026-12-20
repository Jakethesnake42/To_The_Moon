"""Fix pass M1 helper: hide or show every mesh component using M_Windshield_Glass in both PIE worlds (shots only)."""
import unreal
import cargo_driver as d

def glass(visible, tag=''):
    n = 0
    for who in ('server', 'client'):
        for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
            for c in a.get_components_by_class(unreal.MeshComponent):
                mats = [m for m in c.get_materials() if m]
                if any('Windshield_Glass' in m.get_path_name() for m in mats):
                    c.set_visibility(visible, False); n += 1
                    if who == 'server' and not tag:
                        unreal.log('[E1G] %s.%s %s' % (a.get_actor_label() if hasattr(a, 'get_actor_label') else a.get_name(), c.get_name(), [m.get_name() for m in mats]))
    unreal.log('[E1G] glass visible %s on %d component(s)' % (visible, n))
