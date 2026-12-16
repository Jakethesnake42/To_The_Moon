# Bridge sampler (needs DUR, TAG): highest pawn Z of the client player on the client and on the server during a run (ZMAX).
import time, cargo_driver as d
st={'t0':time.time(),'c':0.0,'s':0.0}
def _cb(dt):
    try:
        st['c']=max(st['c'],d.pawn('client').get_actor_location().z); st['s']=max(st['s'],d.server_pawn('client').get_actor_location().z)
    except Exception: pass
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h']); d.log('ZMAX %s client-side %.0f server-side %.0f' % (TAG,st['c'],st['s']))
st['h']=unreal.register_slate_post_tick_callback(_cb)
