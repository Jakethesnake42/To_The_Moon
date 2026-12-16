# Bridge sampler (needs DUR): per-frame client and server pawn speeds (SPD).
import time, cargo_driver as d
st={'t0':time.time(),'r':[]}
def _cb(dt):
    pc=d.pawn('client'); sp=d.server_pawn('client')
    st['r'].append((time.time()-st['t0'], pc.get_velocity().length(), sp.get_velocity().length(), pc.get_editor_property('character_movement').get_editor_property('max_walk_speed')))
    if time.time()-st['t0']>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        R=st['r']; hi=[r for r in R if r[1]>250]
        d.log('SPD client max %.0f server max %.0f; frames >250 cm/s: %d of %d, first at %s; client speeds %s' % (max(r[1] for r in R), max(r[2] for r in R), len(hi), len(R), ['%.2fs %.0f/%.0f' % (r[0],r[1],r[2]) for r in hi[:6]], [round(r[1]) for r in R[::12]]))
st['h']=unreal.register_slate_post_tick_callback(_cb)
