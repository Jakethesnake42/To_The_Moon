# Bridge sampler (needs TAG): over 4 s, max tilt of the Small crate C-01 on client and server, min/max client pawn Z, then the client pawn's end position on both sides (JSMALL).
import time, cargo_driver as d
st={'t0':time.time(),'cr':0.0,'sr':0.0,'zc':0.0,'zmin':999.0}
def _cb(dt):
    try:
        c=d.crates(d.pc('client'))['C-01'].get_actor_rotation(); s=d.crates(d.pc('server'))['C-01'].get_actor_rotation()
        st['cr']=max(st['cr'],abs(c.roll),abs(c.pitch)); st['sr']=max(st['sr'],abs(s.roll),abs(s.pitch)); z=d.pawn('client').get_actor_location().z; st['zc']=max(st['zc'],z); st['zmin']=min(st['zmin'],z)
    except Exception: pass
    if time.time()-st['t0']>4.0:
        unreal.unregister_slate_post_tick_callback(st['h']); a=d.pawn('client').get_actor_location(); b=d.server_pawn('client').get_actor_location()
        d.log('JSMALL %s max tilt client copy %.1f server %.1f | client Z max %.0f min %.0f | end pawn client (%.0f,%.0f,%.0f) server (%.0f,%.0f,%.0f)' % (TAG,st['cr'],st['sr'],st['zc'],st['zmin'],a.x,a.y,a.z,b.x,b.y,b.z))
st['h']=unreal.register_slate_post_tick_callback(_cb)
