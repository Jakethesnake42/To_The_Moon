# Neutralise duplicate slate tick callbacks left by importlib.reload of the test drivers. reload rebinds _handle/_h, so
# every reload + install registers one more callback; each old callback keeps its old _tick function object, whose
# globals are the (same) module dict, so N reloads = N calls per frame (walks N x faster, keys/looks repeated).
# The handles are lost, so turn the old function objects into no-ops. Run through bridge_runpy.sh.
import gc, sys, types, unreal
noop = (lambda dt: None).__code__
n = 0
for name in ('cargo_driver', 'pf_driver', 'f2', 'px'):
    m = sys.modules.get(name)
    if not m:
        continue
    keep = {id(getattr(m, a)) for a in ('_tick', '_old_tick') if hasattr(m, a)}
    for o in gc.get_objects():
        if isinstance(o, types.FunctionType) and o.__name__ == '_tick' and o.__globals__ is m.__dict__ and id(o) not in keep:
            o.__code__ = noop; n += 1
out('CLEAN neutralised %d stale _tick functions' % n)
