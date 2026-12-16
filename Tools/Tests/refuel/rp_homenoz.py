import sys
sys.path.insert(0, 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests')
import cargo_driver as d
r = []
for n in ('server', 'client'):
    a = d.crates(d.pc(n))['NOZZLE']
    c = a.get_component_by_class(unreal.StaticMeshComponent)
    r.append('%s hidden %s actorcoll %s comp %s sim %s profile %s' % (n, a.get_editor_property('bHidden'), a.get_actor_enable_collision(), c.get_collision_enabled(), c.is_simulating_physics(), c.get_collision_profile_name()))
out('HOMENOZ ' + ' | '.join(r))
