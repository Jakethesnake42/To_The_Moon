"""Measures the passenger mannequin's torso for SM_Stowaway_CoatTop (build_stage8.py, COAT_TOP_PROFILE).

Reads the reference-pose FBX from export_manny_fbx.py (Epic content: keep it out of git), keeps the vertices skinned
mostly to the torso bones (pelvis, spine_01..05, clavicles, neck_01; the arms and head are left out) and, at each level,
prints the torso's extent along 16 directions round the level's centre. Character-local frame as in the stage 8
previews: Blender metres, the character faces +X, +Y its left, Z up from the floor.

  blender -b --factory-startup --python measure_manny_torso.py -- <Manny_Simple.fbx>

Paste the printed COAT_TOP_PROFILE into build_stage8.py.
"""
import math
import sys

import bpy
from mathutils import Matrix

fbx = sys.argv[sys.argv.index('--') + 1]
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.import_scene.fbx(filepath=fbx)
me = next(o for o in bpy.data.objects if o.type == 'MESH')
M = Matrix.Rotation(math.radians(90), 4, 'Z') @ me.matrix_world
TORSO = {'pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'clavicle_l', 'clavicle_r', 'neck_01'}
gname = {g.index: g.name for g in me.vertex_groups}
pts = []
for v in me.data.vertices:
    if not v.groups:
        continue
    best = max(v.groups, key=lambda g: g.weight)
    if gname.get(best.group) in TORSO:
        pts.append(M @ v.co)
print(f'MEASURE torso vertices {len(pts)} of {len(me.data.vertices)}')
LEVELS = (1.01, 1.09, 1.17, 1.25, 1.33, 1.40, 1.455, 1.495, 1.525, 1.55)   # m above the floor (UE component Z / 100)
N = 16
rows = []
for z in LEVELS:
    sl = [p for p in pts if abs(p.z - z) < 0.012]
    xs = [p.x for p in sl]
    cx = (max(xs) + min(xs)) / 2
    h = []
    for k in range(N):
        t = 2 * math.pi * k / N
        ux, uy = math.cos(t), math.sin(t)
        h.append(max((p.x - cx) * ux + p.y * uy for p in sl))
    rows.append((z, cx, h))
    print(f'MEASURE z {z:.3f}: {len(sl)} verts, depth {min(xs):.3f}..{max(xs):.3f}, '
          f'width {min(p.y for p in sl):.3f}..{max(p.y for p in sl):.3f}')
print('COAT_TOP_PROFILE = (   # (z, depth centre x, extent along 16 directions from +X, CCW), m; measure_manny_torso.py')
for z, cx, h in rows:
    print(f'    ({z:.3f}, {cx:.4f}, (' + ', '.join(f'{v:.4f}' for v in h) + ')),')
print(')')
