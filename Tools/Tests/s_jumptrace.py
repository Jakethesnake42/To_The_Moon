# Bridge sampler (needs DUR, KEY): per-frame client/server pawn Y/Z and crate KEY pose on both sides, e.g. during a jump onto it (JTR).
import time, cargo_driver as d
st={'t0':time.time(),'r':[]}
def _cb(dt):
    try:
        a=d.pawn('client').get_actor_location(); b=d.server_pawn('client').get_actor_location()
        c=d.crates(d.pc('client'))[KEY]; s=d.crates(d.pc('server'))[KEY]; cl=c.get_actor_location(); sl=s.get_actor_location(); cr=c.get_actor_rotation(); sr=s.get_actor_rotation()
        st['r'].append('%.2f P c(%.0f,%.0f) s(%.0f,%.0f) | %s c(%.0f,%.0f p%.0f r%.0f) s(%.0f,%.0f p%.0f r%.0f)' % (time.time()-st['t0'],a.y,a.z,b.y,b.z,KEY,cl.y,cl.z,cr.pitch,cr.roll,sl.y,sl.z,sr.pitch,sr.roll))
    except Exception as e: st['r'].append(str(e)[:50])
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h']); d.log('JTR '+' || '.join(st['r'][::3]))
st['h']=unreal.register_slate_post_tick_callback(_cb)
