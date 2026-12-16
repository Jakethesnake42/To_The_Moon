# Bridge sampler (needs DUR, TAG): solo Heavy drag speeds, handle distance, pitch/roll, server-client gap (DRAG2).
import time, math, cargo_driver as d
st={'t0':time.time(),'r':[]}
def _cb(dt):
    try:
        c=d.crates(d.pc('server'))['C-04']; p=d.server_pawn('client')
        pts=c.get_editor_property('Grabbable').get_editor_property('grab_points'); t=c.get_actor_transform()
        hp=[t.transform_location(x) for x in pts]; pl=p.get_actor_location()
        dist=min(math.hypot(h.x-pl.x,h.y-pl.y) for h in hp)
        r=c.get_actor_rotation(); kc=d.crates(d.pc('client'))['C-04']
        st['r'].append((time.time()-st['t0'], c.get_velocity().length(), p.get_velocity().length(), dist, abs(r.pitch), abs(r.roll), (kc.get_actor_location()-c.get_actor_location()).length()))
    except Exception as e:
        pass
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        R=st['r']; mov=[x for x in R if x[2]>150]
        d.log('DRAG2 %s frames %d moving %d | crate v mean %.0f (holder %.0f) | dist start %.0f max %.0f mean-moving %.0f end %.0f | max pitch %.1f roll %.1f | srv-cli crate gap max %.0f end %.0f | trace %s' % (TAG, len(R), len(mov),
            sum(x[1] for x in mov)/max(1,len(mov)), sum(x[2] for x in mov)/max(1,len(mov)), R[0][3], max(x[3] for x in R), sum(x[3] for x in mov)/max(1,len(mov)), R[-1][3],
            max(x[4] for x in R), max(x[5] for x in R), max(x[6] for x in R), R[-1][6], ' '.join('%.1f:%.0f/%.0f/%.0f' % (x[0],x[1],x[2],x[3]) for x in R[::25])))
st['h']=unreal.register_slate_post_tick_callback(_cb)
