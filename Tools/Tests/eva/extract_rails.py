"""Run with Blender's Python (background, factory settings; it never touches an open Blender):
  "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Tools/Tests/eva/extract_rails.py
Execs Art/FirstPlayable/build_eva.py with stubs and records eva_rails(): each run's rail-axis points and normals (the
points AGrabRail's spline needs), its end hoops, and the T junctions, in Unreal HF cm (+X nose, +Y starboard; the
Blender build has +Y = port, so Y is flipped). Writes Tools/Tests/eva/rails_hf.json for eva_place.py."""
import json, math, os, sys
from mathutils import Vector, Matrix

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon'
SRC = ROOT + '/Art/FirstPlayable/build_eva.py'


class Stub:
    def __init__(self, *a, **k): pass
    def __call__(self, *a, **k): return Stub()
    def __getattr__(self, n): return Stub()
    def __matmul__(self, o): return Stub()
    def __rmatmul__(self, o): return Stub()
    def __mul__(self, o): return Stub()
    def __add__(self, o): return Stub()
    def __iter__(self): return iter(())
    def __getitem__(self, k): return Stub()


class G(dict):
    def __missing__(self, k):
        if k in __builtins__.__dict__ if hasattr(__builtins__, '__dict__') else k in __builtins__:
            raise KeyError(k)
        return Stub()


g = G(Vector=Vector, Matrix=Matrix, math=math, __name__='eva', __builtins__=__builtins__,
      HL=4.0, HW=4.0, WALL_H=1.4, ARC_C=1.4, ARC_R=2.0, ARC_N=12)   # build_first_playable.py constants
src = open(SRC, encoding='utf-8').read()
exec(compile(src, SRC, 'exec'), g)

RUNS, TJ = [], []


def ue(v):
    return [round(v[0] * 100, 3), round(-v[1] * 100, 3), round(v[2] * 100, 3)]


def rail_run(name, pts, hoop_end=False, hoop_start=False, start_dir=None, track_off=0.002):
    Q = []
    for e in pts:
        p, n_ = Vector(e[0]), Vector(e[1]).normalized()
        q = p if len(e) > 2 and e[2] else p + n_ * g['RAIL_Z']
        if Q and (q - Q[-1][0]).length < 1e-4:
            continue
        Q.append((q, n_))
    RUNS.append({'name': name, 'pts': [ue(q) for q, _ in Q], 'up': [ue(n) for _, n in Q],
                 'hoop_start': hoop_start, 'hoop_end': hoop_end,
                 'start_dir': ue(Vector(start_dir)) if start_dir is not None else None})
    return 0.0


def tjunction(p, n_, through, branch):
    X = Vector(through) - n_ * Vector(through).dot(n_)
    if n_.cross(X.normalized()).dot(Vector(branch)) < 0:
        X = -X
    TJ.append({'p': ue(p), 'n': ue(n_), 'through': ue(X.normalized()), 'branch': ue(Vector(branch).normalized())})


g['rail_run'] = rail_run
g['tjunction'] = tjunction
g['eva_rails']()
json.dump({'runs': RUNS, 'tj': TJ}, open(ROOT + '/Tools/Tests/eva/rails_hf.json', 'w'), indent=1)
print('EXTRACT runs %d tj %d' % (len(RUNS), len(TJ)))
for r in RUNS:
    L = sum((Vector(b) - Vector(a)).length for a, b in zip(r['pts'], r['pts'][1:]))
    print('EXTRACT %-22s pts %3d len %7.1f cm' % (r['name'], len(r['pts']), L))
