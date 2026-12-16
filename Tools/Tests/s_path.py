# Bridge driver (needs WP list of (x,y)): walk the client through waypoints, facing each one (PATH).
import math, cargo_driver as d
st={'i':0}
def _cb(dt):
    p=d.pawn('client').get_actor_location(); x,y=WP[st['i']]
    if 'client' not in d._movers or math.hypot(p.x-x,p.y-y)<60:
        st['i']+=1
        if st['i']>=len(WP):
            unreal.unregister_slate_post_tick_callback(st['h']); d.log('PATH done at (%.0f,%.0f)' % (p.x,p.y)); return
        x,y=WP[st['i']]; d.walk('client',x,y,timeout=6); d._movers['client']['look']=None
        d.set_view('client',-15,math.degrees(math.atan2(y-p.y,x-p.x)))
x,y=WP[0]; d.walk('client',x,y,timeout=6); d._movers['client']['look']=None
p=d.pawn('client').get_actor_location(); d.set_view('client',-15,math.degrees(math.atan2(y-p.y,x-p.x)))
st['h']=unreal.register_slate_post_tick_callback(_cb)
