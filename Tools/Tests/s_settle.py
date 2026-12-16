# Bridge script (needs TAG): crate rest/sleep state on server and client (SETTLE).
import cargo_driver as d
rows=[]
for w in ('server','client'):
    for k,c in sorted(d.crates(d.pc(w)).items()):
        p=c.get_actor_location(); v=c.get_velocity(); r=c.get_actor_rotation()
        pc_=c.get_component_by_class(unreal.PrimitiveComponent)
        o,e=c.get_actor_bounds(True)
        rows.append('%s %s pos(%.0f,%.0f,%.1f) bottom %.1f vel %.1f rot %.0f/%.0f/%.0f awake %s' % (w,k,p.x,p.y,p.z,o.z-e.z,v.length(),r.pitch,r.yaw,r.roll, pc_.is_any_rigid_body_awake()))
out('SETTLE '+TAG+'\n'+'\n'.join(rows))
