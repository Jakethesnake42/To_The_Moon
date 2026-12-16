# Bridge sampler (needs DUR, TAG): log when the held Heavy stalls while its holder keeps walking (STALL).
import time, cargo_driver as d
st={'t0':time.time(),'mv':0.0,'done':False}
def _cb(dt):
    c=d.crates(d.pc('server'))['C-04']; v=c.get_velocity().length(); hv=d.server_pawn('client').get_velocity().length()
    if v>100: st['mv']+=dt
    if not st['done'] and st['mv']>0.3 and v<15 and hv>100:
        st['done']=True; l=c.get_actor_location(); d.log('STALL %s at t=%.2f crate (%.0f,%.0f) v %.0f holder v %.0f' % (TAG,time.time()-st['t0'],l.x,l.y,v,hv))
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        if not st['done']: d.log('STALL %s none (crate never stalled while holder moved)' % TAG)
st['h']=unreal.register_slate_post_tick_callback(_cb)
