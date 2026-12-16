# Bridge driver (needs X, Y0, JY, TY): walk the client from y=Y0 toward (X, TY) at half speed and press jump once when it crosses y=JY (JUMPAT).
import time, cargo_driver as d
st={'done':False,'t0':time.time()}
d.set_view('client',-10,270); d.walk('client',X,TY,timeout=3.0,speed=0.5); d._movers['client']['look']=None
def _cb(dt):
    y=d.pawn('client').get_actor_location().y
    if not st['done'] and y<JY:
        st['done']=True; d.key('client','SpaceBar',hold=0.3); d.log('JUMPAT jumped at y %.0f' % y)
    if st['done'] or time.time()-st['t0']>3.0: unreal.unregister_slate_post_tick_callback(st['h'])
st['h']=unreal.register_slate_post_tick_callback(_cb)
