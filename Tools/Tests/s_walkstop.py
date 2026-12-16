# Bridge sampler (needs DUR, TAG): per stop of the holder, crate speed, settle time and closest approach (WS).
import time, math, cargo_driver as d
st={'t0':time.time(),'moving':False,'stops':[],'cur':None,'pmax':0.0}
def _cb(dt):
    try:
        c=d.crates(d.pc('server'))['C-04']; p=d.server_pawn('client')
        pts=c.get_editor_property('Grabbable').get_editor_property('grab_points'); t=c.get_actor_transform()
        pl=p.get_actor_location(); dist=min(math.hypot(h.x-pl.x,h.y-pl.y) for h in [t.transform_location(x) for x in pts])
        cv=c.get_velocity().length(); hv=p.get_velocity().length(); r=c.get_actor_rotation()
        st['pmax']=max(st['pmax'],abs(r.pitch),abs(r.roll))
    except Exception: return
    now=time.time()-st['t0']
    if hv>150: st['moving']=True
    if st['moving'] and hv<10 and st['cur'] is None:
        st['moving']=False; st['cur']={'t':now,'cv0':cv,'d0':dist,'dmin':dist,'stop':None}
    if st['cur'] is not None:
        s=st['cur']; s['dmin']=min(s['dmin'],dist)
        if s['stop'] is None and cv<10: s['stop']=now-s['t']
        if hv>150 or now-s['t']>1.3:
            st['stops'].append(s); st['cur']=None
    if now>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        d.log('WS %s stops %d | %s | max pitch/roll %.1f' % (TAG,len(st['stops']),' ; '.join('crate v at stop %.0f, settled in %s s, dist %.0f -> min %.0f' % (s['cv0'], '%.2f'%s['stop'] if s['stop'] is not None else '>1.3', s['d0'], s['dmin']) for s in st['stops']), st['pmax']))
st['h']=unreal.register_slate_post_tick_callback(_cb)
