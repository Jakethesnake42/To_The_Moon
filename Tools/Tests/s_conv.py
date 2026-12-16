# Bridge sampler (needs DUR, TAG, KEYS): when each crate rests on the server and when the client copy agrees within 5 cm (CONV).
import time, cargo_driver as d
st={'t0':time.time(),'r':{}}
def _cb(dt):
    now=time.time()-st['t0']
    try:
        s=d.crates(d.pc('server')); c=d.crates(d.pc('client'))
        for k in KEYS:
            st['r'].setdefault(k,[]).append((now, s[k].get_velocity().length(), s[k].get_physics_angular_velocity_in_degrees() .length() if hasattr(s[k],'get_physics_angular_velocity_in_degrees') else 0.0, (s[k].get_actor_location()-c[k].get_actor_location()).length()))
    except Exception as e:
        pass
    if now>DUR:
        unreal.unregister_slate_post_tick_callback(st['h'])
        parts=[]
        for k,R in st['r'].items():
            vmax=max(x[1] for x in R)
            if vmax<5: parts.append('%s untouched (gap max %.1f)' % (k,max(x[3] for x in R))); continue
            # start of final rest (server lin speed < 5)
            tr=None
            for x in R:
                if x[1]>=5: tr=None
                elif tr is None: tr=x[0]
            ta=None
            for x in R:
                if x[3]>5: ta=None
                elif ta is None: ta=x[0]
            after=[x[3] for x in R if tr is not None and x[0]>=tr]
            late=[x[3] for x in R if tr is not None and x[0]>=tr+2.0]
            parts.append('%s moved (vmax %.0f) rest@%s agree@%s => %s | gap at rest %.1f, max after rest %.1f, max after rest+2s %.1f, end %.1f' % (k,vmax,
                '%.2f'%tr if tr is not None else 'never','%.2f'%ta if ta is not None else 'never',
                ('agree %.2f s after rest' % (ta-tr)) if (tr is not None and ta is not None) else 'n/a',
                after[0] if after else -1, max(after) if after else -1, max(late) if late else -1, R[-1][3]) + ' trace ' + ' '.join('%.1f:%.0f/%.0f' % (x[0],x[1],x[3]) for x in R[::12]))
        d.log('CONV %s | %s' % (TAG,' ; '.join(parts)))
st['h']=unreal.register_slate_post_tick_callback(_cb)
