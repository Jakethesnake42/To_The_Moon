"""Earth launch fix pass: PPV_FieldExposure blend-weight watch on both PIE machines (art Review 2 M1 hook, 7c93bc2).
watch(secs) logs [E1X] lines: the weight on server and client once a second, and every frame while either is between
0 and 1 (the ease), with each world's real time. weights() logs both now."""
import unreal, time, builtins
import cargo_driver as d

def log(s):
    unreal.log('[E1X] ' + s)

def _vol(who):
    for a in unreal.GameplayStatics.get_all_actors_with_tag(d.pc(who), 'PPV_FieldExposure'):
        return a
    return None

def weight(who):
    v = _vol(who)
    return v.blend_weight if v else -1.0

def weights(tag=''):
    log('W %s server %.3f client %.3f' % (tag, weight('server'), weight('client')))

_S = {}

def _tick(dt_unused):
    if not _S or _S.get('done'):
        return
    try:
        ws = unreal.GameplayStatics.get_real_time_seconds(d.pc('server'))
        wc = unreal.GameplayStatics.get_real_time_seconds(d.pc('client'))
        if abs(ws - _S['lastws']) < 1e-6:
            return
        _S['lastws'] = ws
        a, b = weight('server'), weight('client')
        now = time.time()
        easing = (0.0 < a < 1.0) or (0.0 < b < 1.0)
        if easing or (a, b) != _S['prev'] or now >= _S['next']:
            if easing or (a, b) != _S['prev']:
                log('F ws %.3f wc %.3f | S %.3f C %.3f' % (ws, wc, a, b))
            else:
                log('ROW %.0f s | S %.3f C %.3f' % (now - _S['t0'], a, b))
                _S['next'] = now + _S['every']
            _S['prev'] = (a, b)
        if now - _S['t0'] > _S['secs']:
            stop(); log('END')
    except Exception as e:
        log('ERR %s' % e); stop()

def watch(secs=120.0, every=5.0):
    stop()
    _S.update(t0=time.time(), secs=secs, every=every, next=0.0, prev=(None, None), lastws=-1.0, done=False)
    builtins._e1x_h = unreal.register_slate_post_tick_callback(_tick)
    log('WATCH start %.0f s' % secs)

def stop():
    h = getattr(builtins, '_e1x_h', None)
    if h is not None:
        unreal.unregister_slate_post_tick_callback(h)
        builtins._e1x_h = None
    _S['done'] = True
