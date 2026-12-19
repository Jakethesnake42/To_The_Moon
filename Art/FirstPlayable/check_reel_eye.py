"""Review 2 check: a wall reel seen from the operator eye (165 cm, 70 cm out from the wall).
blender -b --factory-startup --python reel_eye.py -- <fbx dir> <out dir> <axle height cm>
Imports the reel parts, puts the body pivot on a wall (x = 0 plane, the wall facing +X) at the axle height, the needle
on the Needle socket at 60 % line out, renders from the eye straight in front and 30 cm to the side, and measures the
dial bezel's on-screen ellipse (short / long axis)."""
import bpy, sys, math, os
from mathutils import Vector, Matrix
from bpy_extras.object_utils import world_to_camera_view

fdir, out, axle = sys.argv[sys.argv.index('--') + 1:][:3]
axle = float(axle) / 100
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def imp(name):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(fdir, name + '.fbx'))
    new = [o for o in bpy.data.objects if o not in before]
    socks = {o.name.replace('SOCKET_', '').split('.')[0]: o for o in new if o.name.startswith('SOCKET_')}
    for o in new:
        if o.name.startswith('UCX_'):
            bpy.data.objects.remove(o)
    mesh = [o for o in bpy.data.objects if o in new and o.type == 'MESH' and not o.name.startswith('UCX_')][0]
    return mesh, socks


body, bs = imp('SM_TetherReel_Body')


def fix_images():
    tdir = os.path.join(os.path.dirname(os.path.normpath(fdir)), 'Textures')
    for im in bpy.data.images:
        fp = bpy.path.abspath(im.filepath)
        if not os.path.exists(fp):
            bn = os.path.basename(fp); cand = os.path.join(tdir, bn if bn.lower().endswith('.png') else bn + '.png')
            if os.path.exists(cand):
                im.filepath = cand; im.reload(); print('EYE texture', os.path.basename(cand))
            else:
                print('EYE missing texture', fp)
base = Matrix.Translation((0, 0, axle))
body.matrix_world = base @ body.matrix_world
bpy.context.view_layer.update()
print('EYE sockets', sorted(bs))
for nm in ('SM_TetherReel_Drum', 'SM_TetherReel_Crank', 'SM_TetherReel_Lever'):
    m, _ = imp(nm)
    if nm == 'SM_TetherReel_Crank':
        m.matrix_world = bs['Crank'].matrix_world @ m.matrix_world
    elif nm == 'SM_TetherReel_Lever':
        m.matrix_world = bs['Lever'].matrix_world @ Matrix.Rotation(math.radians(-40), 4, 'Y') @ m.matrix_world
    else:
        m.matrix_world = base @ m.matrix_world
nd, _ = imp('SM_TetherReel_Needle')
NS = bs['Needle'].matrix_world.copy()
NS_n = NS.normalized()
nd.matrix_world = Matrix.Translation(NS.translation) @ NS_n.to_3x3().to_4x4() @ Matrix.Rotation(math.radians(135 - 270 * 0.4), 4, 'Z') @ nd.matrix_world
bpy.context.view_layer.update()
nz = (NS_n.to_3x3() @ Vector((0, 0, 1))).normalized()
up = (NS_n.to_3x3() @ Vector((1, 0, 0))).normalized()
c = NS.translation
print(f'EYE needle socket world (cm) ({c.x * 100:.1f}, {c.y * 100:.1f}, {c.z * 100:.1f}); face normal {tuple(round(v, 3) for v in nz)}; '
      f'12 o\'clock {tuple(round(v, 3) for v in up)}; elevation {math.degrees(math.asin(nz.z)):.1f} deg')

fix_images()
# the wall, a floor, light
bpy.ops.mesh.primitive_plane_add(size=4, location=(-0.001, 0, 1.5), rotation=(0, math.radians(90), 0))
bpy.ops.mesh.primitive_plane_add(size=4, location=(1.0, 0, 0))
mat = bpy.data.materials.new('wall'); mat.use_nodes = True
mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.85, 0.85, 0.78, 1)
for o in bpy.context.scene.objects:
    if o.type == 'MESH' and o.name.startswith('Plane'):
        o.data.materials.append(mat)
for eng in ('BLENDER_EEVEE_NEXT', 'BLENDER_EEVEE', 'CYCLES'):
    try:
        scene.render.engine = eng
        break
    except TypeError:
        continue
w = bpy.data.worlds.new('W'); scene.world = w; w.use_nodes = True
w.node_tree.nodes['Background'].inputs[0].default_value = (0.55, 0.6, 0.65, 1)
w.node_tree.nodes['Background'].inputs[1].default_value = 0.8
pd = bpy.data.lights.new('P', 'POINT'); pd.energy = 150; pd.shadow_soft_size = 0.5
pl = bpy.data.objects.new('P', pd); scene.collection.objects.link(pl); pl.location = (1.2, 0.4, 2.4)
scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
try:
    scene.view_settings.view_transform = 'Standard'
except TypeError:
    pass
cd = bpy.data.cameras.new('C'); cd.lens = 24          # about a 74 deg horizontal FOV, like the game's first person view
cam = bpy.data.objects.new('C', cd); scene.collection.objects.link(cam); scene.camera = cam
# the bezel circle (r 10.5) in the face plane
side = nz.cross(up)
ring = [c + (up * math.cos(t) + side * math.sin(t)) * 0.105 for t in [2 * math.pi * k / 72 for k in range(72)]]
for tag, dy, ex in (('front', 0.0, 0.70), ('side30', 0.30, 0.70), ('lifering_aisle', 0.0, 1.56)):
    eye = Vector((ex, dy, 1.65))
    look = c
    cam.location = eye
    cam.rotation_euler = (look - eye).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.view_layer.update()
    px = [world_to_camera_view(scene, cam, p) for p in ring]
    pts = [(p.x * 1920, p.y * 1080) for p in px]
    best = (0, 0)
    lo = 1e9
    for k in range(36):
        a = math.pi * k / 36
        d = Vector((math.cos(a), math.sin(a)))
        proj = [d.x * x + d.y * y for x, y in pts]
        ext = max(proj) - min(proj)
        best = max(best, (ext, k))
        lo = min(lo, ext)
    v = (c - eye).normalized()
    print(f'EYE {tag}: eye (cm) ({eye.x * 100:.0f}, {eye.y * 100:.0f}, {eye.z * 100:.0f}); view angle off the face normal '
          f'{math.degrees(math.acos(max(-1, min(1, -v.dot(nz))))):.1f} deg; bezel on screen {best[0]:.0f} x {lo:.0f} px; short / long {lo / best[0]:.2f}')
    scene.render.filepath = os.path.join(out, f'reel_eye_{tag}.png')
    bpy.ops.render.render(write_still=True)
    # a close crop around the dial for the report
    cx = sum(x for x, _ in pts) / len(pts); cy = sum(y for _, y in pts) / len(pts)
    print(f'EYE {tag} dial centre px ({cx:.0f}, {1080 - cy:.0f})')
print('EYE DONE')
