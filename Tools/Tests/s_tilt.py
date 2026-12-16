# Bridge sampler: max tilt of the Heavy on the server during a co-lift (TILT).
import time, cargo_driver as d
st = {'t0': time.time(), 'mx': 0.0, 'n': 0, 'up': 0}
def _cb(dt):
    c = d.crates(d.pc('server')).get('C-04')
    r = c.get_actor_rotation(); up = c.get_actor_up_vector().z
    tilt = max(abs(r.roll), abs(r.pitch)); st['mx'] = max(st['mx'], tilt); st['n'] += 1; st['up'] = min(st['up'] or 1.0, up)
    if time.time() - st['t0'] > 5.0:
        unreal.unregister_slate_post_tick_callback(st['h'])
        d.log('TILT C-04 server: max |pitch/roll| %.1f deg, min up.z %.3f over %d frames' % (st['mx'], st['up'], st['n']))
st['h'] = unreal.register_slate_post_tick_callback(_cb)
