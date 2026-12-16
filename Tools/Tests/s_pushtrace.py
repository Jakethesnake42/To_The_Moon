# Bridge sampler (needs DUR, KEY): per-frame client/server pawn and crate KEY positions while the client pushes it; logs client-copy yank-backs >40 cm (ZJUMP) and the frames around the highest pawn Z (ZTR).
import time, cargo_driver as d
st={'t0':time.time(),'r':[],'py':None,'j':[]}
def _cb(dt):
    try:
        p=d.pawn('client'); sp=d.server_pawn('client'); c=d.crates(d.pc('client'))[KEY]; l=p.get_actor_location(); sl=sp.get_actor_location(); cl=c.get_actor_location(); r=c.get_actor_rotation(); sc=d.crates(d.pc('server'))[KEY].get_actor_location()
        m=p.get_editor_property('character_movement'); 
        
        if st['py'] is not None and cl.y-st['py']>40: st['j'].append('%.2f %.0f->%.0f (srv %.0f)' % (time.time()-st['t0'],st['py'],cl.y,sc.y))
        st['py']=cl.y
        st['r'].append('%.2f c(%.0f,%.0f,%.0f) s(%.0f,%.0f,%.0f) v%.0f vz%.0f mode%s crate(%.0f,%.0f,%.0f p%.0f r%.0f) srvcrate y%.0f' % (time.time()-st['t0'],l.x,l.y,l.z,sl.x,sl.y,sl.z,p.get_velocity().length(),p.get_velocity().z,str(m.movement_mode).split('.')[-1][:6],cl.x,cl.y,cl.z,r.pitch,r.roll,sc.y))
    except Exception as e: st['r'].append(str(e)[:60])
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        R=st['r']; import re
        zs=[max([float(v) for v in re.findall(r'[cs]\(-?\d+,-?\d+,(-?\d+)\)',x)] or [0]) for x in R]
        k=max(range(len(R)),key=lambda i:zs[i]) if max(zs)>140 else len(R)-1
        d.log('ZJUMP %s %s' % (KEY, st['j'] or 'none')); d.log('ZTR first-high frame %d of %d: %s' % (k,len(R),' || '.join(R[max(0,k-80):k+4:3])))
st['h']=unreal.register_slate_post_tick_callback(_cb)
