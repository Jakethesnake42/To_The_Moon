"""Builds the first-playable (cargo run) placeholder kit for To the Moon in Blender, headless.

Run:
  "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup \
      --python Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable

Writes into the output folder:
  Textures/T_Palette_BaseColor.png   palette swatches (sRGB), one 16 px cell per swatch
  Textures/T_Palette_RMA.png         same cells: R roughness, G metallic, B emissive mask (linear)
  Textures/Palette.csv               swatch index, name, hex, UV centre, roughness, metal, emissive
  FBX/SM_*.fbx                       one mesh per asset, metres, UCX_ collision included
  Source/FirstPlayable.blend         the whole kit plus preview layouts
  Renders/*.png                      preview shots

Style rules come from Docs/ArtStyle.md: palette only (UVs point at swatch cells), roughness bands
0.8/0.5/0.2, smooth-shaded bevels on manufactured things, reserved colours only for their meaning
(Hi-Vis = grab/press, Hazard Red = danger, Go Green = ready, Signal Blue = objective).
"""
import bpy, bmesh, math, os, sys, csv
from mathutils import Vector, Matrix, Euler

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else os.path.dirname(__file__))
for d in ('FBX', 'Textures', 'Renders', 'Source'):
    os.makedirs(os.path.join(OUT, d), exist_ok=True)

# ---------------------------------------------------------------- scene reset
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

# ---------------------------------------------------------------- palette
# name, hex, roughness, metallic, emissive
SW = [
    ('HullCream', 'F4EAD5', 0.5, 0, 0), ('PanelSlate', '4A5266', 0.5, 0, 0),
    ('ShuttleOrange', 'FF7A2F', 0.5, 0, 0), ('CabinTeal', '1F7A8C', 0.5, 0, 0),
    ('Ink', '1B1B1F', 0.8, 0, 0), ('ChromeTrim', 'C9D1D9', 0.2, 1, 0),
    ('WalnutVeneer', '8B5A3C', 0.5, 0, 0), ('HazardRed', 'E63946', 0.5, 0, 0),
    ('HiVisYellow', 'FFC93C', 0.5, 0, 0), ('GoGreen', '2EC4B6', 0.5, 0, 0),
    ('SignalBlue', '3A86FF', 0.5, 0, 0), ('SunsetHaze', 'FFB4A2', 0.5, 0, 0),
    ('Starlight', 'FFF6D8', 0.8, 0, 0), ('StationPanel', 'D9D4C7', 0.8, 0, 0),
    ('DeepSpaceGlass', '14172E', 0.2, 0, 0), ('Regolith', 'BFC0C9', 0.8, 0, 0),
    ('HazardRed_Glow', 'E63946', 0.5, 0, 1), ('HiVis_Glow', 'FFC93C', 0.5, 0, 1),
    ('GoGreen_Glow', '2EC4B6', 0.5, 0, 1), ('SignalBlue_Glow', '3A86FF', 0.5, 0, 1),
    ('Starlight_Glow', 'FFF6D8', 0.5, 0, 1), ('ShuttleOrange_Glow', 'FF7A2F', 0.5, 0, 1),
]
IDX = {s[0]: i for i, s in enumerate(SW)}
COLS, ROWS, CELL = 8, 4, 16


def hex_srgb(h):
    return [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def cell_uv(name):
    i = IDX[name]
    col, row = i % COLS, i // COLS
    return ((col + 0.5) / COLS, (row + 0.5) / ROWS)


def make_palette():
    W, H = COLS * CELL, ROWS * CELL
    col = bpy.data.images.new('T_Palette_BaseColor', W, H, alpha=False)
    rma = bpy.data.images.new('T_Palette_RMA', W, H, alpha=False)
    rma.colorspace_settings.name = 'Non-Color'
    pc = [0.0] * (W * H * 4)
    pr = [0.0] * (W * H * 4)
    for i, (n, hx, r, m, e) in enumerate(SW):
        c = hex_srgb(hx)
        cx, cy = (i % COLS) * CELL, (i // COLS) * CELL
        for y in range(cy, cy + CELL):
            for x in range(cx, cx + CELL):
                k = (y * W + x) * 4
                pc[k:k + 4] = [c[0], c[1], c[2], 1.0]
                pr[k:k + 4] = [r, m, e, 1.0]
    col.pixels = pc
    rma.pixels = pr
    for img in (col, rma):
        img.filepath_raw = os.path.join(OUT, 'Textures', img.name + '.png')
        img.file_format = 'PNG'
        img.save()
    with open(os.path.join(OUT, 'Textures', 'Palette.csv'), 'w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Index', 'Name', 'Hex', 'U', 'V', 'Roughness', 'Metallic', 'Emissive'])
        for i, (n, hx, r, m, e) in enumerate(SW):
            u, v = cell_uv(n)
            w.writerow([i, n, '#' + hx, round(u, 4), round(v, 4), r, m, e])
    return col, rma


IMG_COL, IMG_RMA = make_palette()


def make_materials():
    m = bpy.data.materials.new('M_Palette')
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    tc = nt.nodes.new('ShaderNodeTexImage'); tc.image = IMG_COL; tc.interpolation = 'Closest'
    tr = nt.nodes.new('ShaderNodeTexImage'); tr.image = IMG_RMA; tr.interpolation = 'Closest'
    sep = nt.nodes.new('ShaderNodeSeparateColor')
    mul = nt.nodes.new('ShaderNodeMath'); mul.operation = 'MULTIPLY'; mul.inputs[1].default_value = 6.0
    nt.links.new(tc.outputs['Color'], bsdf.inputs['Base Color'])
    nt.links.new(tr.outputs['Color'], sep.inputs['Color'])
    nt.links.new(sep.outputs[0], bsdf.inputs['Roughness'])
    nt.links.new(sep.outputs[1], bsdf.inputs['Metallic'])
    nt.links.new(tc.outputs['Color'], bsdf.inputs['Emission Color'])
    nt.links.new(sep.outputs[2], mul.inputs[0])
    nt.links.new(mul.outputs[0], bsdf.inputs['Emission Strength'])

    s = bpy.data.materials.new('M_CRT_Screen')
    s.use_nodes = True
    b2 = next(n for n in s.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    lin = [srgb_to_lin(c) for c in hex_srgb('14172E')] + [1]
    b2.inputs['Base Color'].default_value = lin
    b2.inputs['Roughness'].default_value = 0.2
    b2.inputs['Emission Color'].default_value = [srgb_to_lin(c) for c in hex_srgb('2EC4B6')] + [1]
    b2.inputs['Emission Strength'].default_value = 0.6
    return m, s


MAT, MAT_SCREEN = make_materials()

# ---------------------------------------------------------------- math helpers


def R(rx=0, ry=0, rz=0):
    return Euler((math.radians(rx), math.radians(ry), math.radians(rz)), 'XYZ').to_matrix().to_4x4()


def T(x=0, y=0, z=0):
    return Matrix.Translation((x, y, z))


def M(loc=(0, 0, 0), rot=(0, 0, 0), scale=None):
    m = T(*loc) @ R(*rot)
    if scale:
        m = m @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1))
    return m


# ---------------------------------------------------------------- primitive builders (each returns a bmesh)


def bevel_sharp(bm, off, segs=3):
    bm.normal_update()
    edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(60)]
    if edges and off > 0:
        bmesh.ops.bevel(bm, geom=edges, offset=off, segments=segs, profile=0.5,
                        affect='EDGES', clamp_overlap=True)


def bm_box(sx, sy, sz, bev=0.0, segs=3):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x *= sx; v.co.y *= sy; v.co.z *= sz
    if bev > 0:
        bevel_sharp(bm, min(bev, 0.45 * min(sx, sy, sz)), segs)
    return bm


def bm_cyl(r, h, n=16, r2=None, bev=0.0, segs=2):
    """Cylinder/cone along Z, centred on the origin."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=n, radius1=r,
                          radius2=r if r2 is None else r2, depth=h)
    if bev > 0:
        bevel_sharp(bm, min(bev, 0.45 * min(r, h)), segs)
    return bm


def bm_sphere(r, u=16, v=8):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=u, v_segments=v, radius=r)
    return bm


def bm_torus(R_, r, nu=24, nv=10):
    """Ring in the XY plane (axis Z)."""
    bm = bmesh.new()
    grid = []
    for i in range(nu):
        a = 2 * math.pi * i / nu
        row = []
        for j in range(nv):
            b = 2 * math.pi * j / nv
            rr = R_ + r * math.cos(b)
            row.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), r * math.sin(b))))
        grid.append(row)
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((grid[i][j], grid[(i + 1) % nu][j], grid[(i + 1) % nu][(j + 1) % nv], grid[i][(j + 1) % nv]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_prism(pts, z0, z1):
    """Convex 2D polygon in XY, extruded from z0 to z1."""
    bm = bmesh.new()
    lo = [bm.verts.new((x, y, z0)) for x, y in pts]
    hi = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(lo)
    bm.faces.new(hi)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_hexa(v8):
    """8 corners: a0 b0 c0 d0 (one end) a1 b1 c1 d1 (other end)."""
    bm = bmesh.new()
    v = [bm.verts.new(p) for p in v8]
    for f in ((0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
        bm.faces.new([v[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_sector(rin, rout, a0, a1, n, z0, z1):
    """Annular sector (dial colour zone) in XY, angles in degrees."""
    bm = bmesh.new()
    rings = []
    for k in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * k / n)
        c, s = math.cos(a), math.sin(a)
        rings.append([bm.verts.new((r * c, r * s, z)) for r, z in ((rin, z0), (rout, z0), (rout, z1), (rin, z1))])
    for k in range(n):
        A, B = rings[k], rings[k + 1]
        for q in range(4):
            bm.faces.new((A[q], A[(q + 1) % 4], B[(q + 1) % 4], B[q]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def ngon(r, n=8, cx=0, cy=0, sx=1.0, rot=0.0):
    return [(cx + sx * r * math.cos(math.radians(rot + 360 * i / n)), cy + r * math.sin(math.radians(rot + 360 * i / n)))
            for i in range(n)]


def rect(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def clip(poly, a, b, c):
    """Keep the part of a convex polygon where a*x + b*y <= c."""
    out = []
    n = len(poly)
    for i in range(n):
        P, Q = poly[i], poly[(i + 1) % n]
        fp = a * P[0] + b * P[1] - c
        fq = a * Q[0] + b * Q[1] - c
        if fp <= 1e-9:
            out.append(P)
        if (fp < -1e-9 and fq > 1e-9) or (fq < -1e-9 and fp > 1e-9):
            t = fp / (fp - fq)
            out.append((P[0] + t * (Q[0] - P[0]), P[1] + t * (Q[1] - P[1])))
    ded = []
    for p in out:
        if not ded or (abs(p[0] - ded[-1][0]) > 1e-6 or abs(p[1] - ded[-1][1]) > 1e-6):
            ded.append(p)
    if len(ded) > 1 and abs(ded[0][0] - ded[-1][0]) < 1e-6 and abs(ded[0][1] - ded[-1][1]) < 1e-6:
        ded.pop()
    return ded


# ---------------------------------------------------------------- asset container

EXPORT = bpy.data.collections.new('Export')
scene.collection.children.link(EXPORT)
PREVIEW = bpy.data.collections.new('Preview')
scene.collection.children.link(PREVIEW)
ASSETS = {}


def merge(dst, src, sw, mat, mat_index=0, planar=False, smooth_angle=40):
    suv = None
    if planar:
        suv = src.loops.layers.uv.verify()
        xs = [v.co.x for v in src.verts]; ys = [v.co.y for v in src.verts]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        for f in src.faces:
            for l in f.loops:
                l[suv].uv = ((l.vert.co.x - x0) / (x1 - x0), (l.vert.co.y - y0) / (y1 - y0))
    bmesh.ops.transform(src, matrix=mat, verts=src.verts)
    if mat.determinant() < 0:
        bmesh.ops.reverse_faces(src, faces=src.faces)
    src.normal_update()
    sharp = [e for e in src.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(smooth_angle)]
    if sharp:
        bmesh.ops.split_edges(src, edges=sharp)
    uvl = dst.loops.layers.uv.verify()
    cu = cell_uv(sw) if sw else (0.5, 0.5)
    vmap = {v: dst.verts.new(v.co) for v in src.verts}
    for f in src.faces:
        nf = dst.faces.new([vmap[v] for v in f.verts])
        nf.smooth = True
        nf.material_index = mat_index
        for ls, ld in zip(f.loops, nf.loops):
            ld[uvl].uv = ls[suv].uv if planar else cu
    src.free()


class Asset:
    def __init__(self, name, note=''):
        self.name, self.note = name, note
        self.bm = bmesh.new()
        self.cols = []          # (size, matrix)
        self.mats = [MAT]
        ASSETS[name] = self

    def add(self, part, sw, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, **kw):
        merge(self.bm, part, sw, mat if mat is not None else M(loc, rot), **kw)
        return self

    def col(self, size, loc=(0, 0, 0), rot=(0, 0, 0), mat=None):
        self.cols.append((size, mat if mat is not None else M(loc, rot)))
        return self

    def build(self):
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(m)
        ob = bpy.data.objects.new(self.name, me)
        EXPORT.objects.link(ob)
        ob.hide_render = True
        self.obj = ob
        if not self.cols:   # default collision: the bounding box
            xs = [v.co.x for v in me.vertices]; ys = [v.co.y for v in me.vertices]; zs = [v.co.z for v in me.vertices]
            self.cols.append(((max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs)),
                              T((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2)))
        self.ucx = []
        for i, (size, mat) in enumerate(self.cols):
            b = bm_box(*size)
            bmesh.ops.transform(b, matrix=mat, verts=b.verts)
            cm = bpy.data.meshes.new(f'UCX_{self.name}_{i:02d}')
            b.to_mesh(cm); b.free()
            co = bpy.data.objects.new(cm.name, cm)
            EXPORT.objects.link(co)
            co.display_type = 'WIRE'
            co.hide_render = True
            co.hide_set(True)
            self.ucx.append(co)
        return ob


# ================================================================ 1. CARGO CRATES

def icon_shapes(kind, s):
    """List of (polygon, swatch, depth) for a cargo icon of size s, centred on the origin."""
    sc = lambda pts: [(x * s, y * s) for x, y in pts]
    if kind == 'standard':      # isometric box: three rhombi with gaps
        top = [(0, 0.5), (0.433, 0.25), (0, 0), (-0.433, 0.25)]
        left = [(-0.433, 0.25), (0, 0), (0, -0.5), (-0.433, -0.25)]
        right = [(0.433, 0.25), (0.433, -0.25), (0, -0.5), (0, 0)]
        out = []
        for poly in (top, left, right):
            cx = sum(p[0] for p in poly) / 4; cy = sum(p[1] for p in poly) / 4
            out.append((sc([(cx + (x - cx) * 0.86, cy + (y - cy) * 0.86) for x, y in poly]), 'Ink', 0.012))
        return out
    if kind == 'fragile':       # wine glass
        bowl = [(-0.3, 0.45), (0.3, 0.45)] + [(0.3 * math.cos(math.radians(a)), 0.25 + 0.3 * math.sin(math.radians(a)))
                                             for a in range(0, -181, -20)]
        return [(sc(bowl), 'Ink', 0.012), (sc(rect(-0.045, -0.36, 0.045, 0.0)), 'Ink', 0.012),
                (sc(rect(-0.22, -0.46, 0.22, -0.36)), 'Ink', 0.012)]
    if kind == 'heavy':         # weight
        return [(sc([(-0.42, -0.45), (0.42, -0.45), (0.28, 0.2), (-0.28, 0.2)]), 'Ink', 0.012),
                (sc(rect(-0.2, 0.34, 0.2, 0.44)), 'Ink', 0.012),
                (sc(rect(-0.2, 0.15, -0.11, 0.44)), 'Ink', 0.012),
                (sc(rect(0.11, 0.15, 0.2, 0.44)), 'Ink', 0.012)]
    if kind == 'live':          # paw
        out = [(sc(ngon(0.24, 10, 0, -0.17, sx=1.2)), 'CabinTeal', 0.012)]
        for cx, cy in ((-0.33, 0.1), (-0.12, 0.3), (0.12, 0.3), (0.33, 0.1)):
            out.append((sc(ngon(0.1, 8, cx, cy)), 'CabinTeal', 0.012))
        return out
    if kind == 'hazard':        # warning triangle with an exclamation mark
        return [(sc([(-0.52, -0.42), (0.52, -0.42), (0, 0.48)]), 'HazardRed', 0.012),
                (sc(rect(-0.045, -0.1, 0.045, 0.22)), 'Ink', 0.016),
                (sc(rect(-0.045, -0.3, 0.045, -0.2)), 'Ink', 0.016)]
    return []


BAND = {'standard': 'CabinTeal', 'fragile': 'SunsetHaze', 'heavy': 'PanelSlate', 'live': 'CabinTeal'}


def crate(name, w, d, h, kind, note):
    a = Asset(name, note)
    skid = 0.06
    a.add(bm_box(w, d, h - skid, 0.04), 'HullCream', (0, 0, skid + (h - skid) / 2))
    for sy in (-1, 1):
        a.add(bm_box(w * 0.96, 0.1, skid + 0.01, 0.015), 'PanelSlate', (0, sy * (d / 2 - 0.14), skid / 2))
    bz, bh = h * 0.66, h * 0.2
    if kind == 'hazard':
        for axis in ('x', 'y'):
            length = (w if axis == 'x' else d) + 0.024
            n = max(4, int(round(length / 0.13)))
            sw_ = length / n
            for side in (-1, 1):
                for i in range(n):
                    c = 'HiVisYellow' if i % 2 == 0 else 'Ink'
                    t = -length / 2 + sw_ * (i + 0.5)
                    if axis == 'x':
                        a.add(bm_box(sw_, 0.012, bh), c, (t, side * (d / 2 + 0.006), bz))
                    else:
                        a.add(bm_box(0.012, sw_, bh), c, (side * (w / 2 + 0.006), t, bz))
    else:
        a.add(bm_box(w + 0.024, d + 0.024, bh, 0.008), BAND[kind], (0, 0, bz))
        if kind == 'live':      # Starlight pinstripes and air vents
            for dz in (-1, 1):
                a.add(bm_box(w + 0.03, d + 0.03, 0.025), 'Starlight', (0, 0, bz + dz * bh * 0.32))
            for side in (-1, 1):
                for vz in (0.84, 0.91):
                    a.add(bm_box(0.012, d * 0.55, 0.03, 0.005), 'Ink', (side * (w / 2 + 0.002), 0, h * vz))
    if kind == 'heavy':         # chunky corner caps
        for sx in (-1, 1):
            for sy in (-1, 1):
                for z in (skid + 0.07, h - 0.07):
                    a.add(bm_box(0.16, 0.16, 0.16, 0.025), 'PanelSlate', (sx * (w / 2 - 0.06), sy * (d / 2 - 0.06), z))
    # Hi-Vis grab handles on +/-X (1.5x real size, per the art guide)
    hz = h * 0.36
    hw = min(0.34, d * 0.55)
    for side in (-1, 1):
        for py in (-hw / 2, hw / 2):
            a.add(bm_box(0.08, 0.045, 0.045, 0.01), 'HiVisYellow', (side * (w / 2 + 0.035), py, hz))
        a.add(bm_cyl(0.024, hw + 0.045, 12), 'HiVisYellow', (side * (w / 2 + 0.075), 0, hz), (90, 0, 0))
    # icons on +/-Y
    s = min(w, h) * 0.34
    for side in (-1, 1):
        rot = (90, 0, 0) if side == -1 else (90, 0, 180)
        for pts, sw, dep in icon_shapes(kind, s):
            a.add(bm_prism(pts, -0.004, dep), sw, mat=M((0, side * d / 2, h * 0.33), rot))
    a.col((w, d, h), (0, 0, h / 2))
    return a


crate('SM_Crate_Standard', 0.9, 0.9, 0.9, 'standard', 'Standard cargo. Teal band, box icon.')
crate('SM_Crate_Small', 0.5, 0.5, 0.5, 'standard', 'Small standard cargo, one-person carry.')
crate('SM_Crate_Fragile', 0.7, 0.7, 0.7, 'fragile', 'Fragile cargo. Sunset Haze band, wine-glass icon.')
crate('SM_Crate_Heavy', 1.4, 1.0, 1.0, 'heavy', 'Heavy cargo. Slate band and corner caps, weight icon. Two-person lift.')
crate('SM_Crate_Live', 0.9, 0.8, 0.8, 'live', 'Live/perishable cargo. Teal band with Starlight pinstripes, vents, paw icon.')
crate('SM_Crate_Hazard', 0.8, 0.8, 0.9, 'hazard', 'Hazardous cargo. Hazard-stripe band, red warning triangle.')

# ================================================================ 2. CARGO HOLD

HL, HW, WALL_H = 4.0, 4.0, 1.4            # segment length (X), inner width (Y), straight wall height
ARC_C, ARC_R, ARC_N = WALL_H, HW / 2, 12  # arc centre height, radius, segments
HOLD_TOP = ARC_C + ARC_R


def hold_path():
    pts = [((-2, 0), (-1, 0)), ((-2, 0.6), (-1, 0)), ((-2, 0.75), (-1, 0)), ((-2, WALL_H), (-1, 0))]
    for k in range(1, ARC_N + 1):
        a = math.radians(180 - 180 * k / ARC_N)
        pts.append(((ARC_R * math.cos(a), ARC_C + ARC_R * math.sin(a)), (math.cos(a), math.sin(a))))
    pts += [((2, 0.75), (1, 0)), ((2, 0.6), (1, 0)), ((2, 0), (1, 0))]
    cols = ['PanelSlate', 'ShuttleOrange', 'HullCream'] + ['HullCream'] * ARC_N + ['HullCream', 'ShuttleOrange', 'PanelSlate']
    return pts, cols


def shell_strips(asset, x0, x1, off_in, off_out, colours):
    pts, cols = hold_path()
    for i in range(len(pts) - 1):
        (p, n), (q, m) = pts[i], pts[i + 1]
        ip = (p[0] - n[0] * off_in, p[1] - n[1] * off_in); iq = (q[0] - m[0] * off_in, q[1] - m[1] * off_in)
        op = (p[0] + n[0] * off_out, p[1] + n[1] * off_out); oq = (q[0] + m[0] * off_out, q[1] + m[1] * off_out)
        v8 = [(x0, ip[0], ip[1]), (x0, iq[0], iq[1]), (x0, oq[0], oq[1]), (x0, op[0], op[1]),
              (x1, ip[0], ip[1]), (x1, iq[0], iq[1]), (x1, oq[0], oq[1]), (x1, op[0], op[1])]
        asset.add(bm_hexa(v8), colours or cols[i])


hold = Asset('SM_Hold_Segment', 'Modular cargo-hold tunnel, 4 m long along +X, tiles end to end. Pivot at floor centre of the -X end.')
shell_strips(hold, 0, HL, 0.0, 0.08, None)                                  # walls and ceiling panels
for xa, xb in ((0, 0.075), (HL / 2 - 0.075, HL / 2 + 0.075), (HL - 0.075, HL)):
    shell_strips(hold, xa, xb, 0.12, 0.01, 'PanelSlate')                    # ribs
hold.add(bm_box(HL, HW + 0.16, 0.15), 'PanelSlate', (HL / 2, 0, -0.075))   # floor
for y in (-1.6, 1.6):                                                       # bay edge lines
    hold.add(bm_box(HL, 0.06, 0.006), 'Starlight', (HL / 2, y, 0.003))
for x in (0.25, HL - 0.25):
    hold.add(bm_box(0.06, 3.2, 0.006), 'Starlight', (x, 0, 0.003))
for y in (-0.8, 0.8):                                                       # tie-down rails and D-rings
    hold.add(bm_box(HL, 0.08, 0.03, 0.008), 'ChromeTrim', (HL / 2, y, 0.015))
    for x in (0.5, 1.5, 2.5, 3.5):
        hold.add(bm_torus(0.06, 0.016, 16, 8), 'HiVisYellow', (x, y, 0.085), (90, 0, 0))
        hold.add(bm_box(0.05, 0.1, 0.03, 0.01), 'PanelSlate', (x, y, 0.035))
for side in (-1, 1):                                                        # portholes
    for x in (1.0, 3.0):
        hold.add(bm_torus(0.23, 0.045, 16, 8), 'ChromeTrim', (x, side * 1.975, 1.1), (90, 0, 0))
        hold.add(bm_cyl(0.215, 0.02, 16), 'DeepSpaceGlass', (x, side * 1.99, 1.1), (90, 0, 0))
for x in (1.0, 3.0):                                                        # dome lights
    hold.add(bm_cyl(0.23, 0.04, 16, bev=0.01), 'ChromeTrim', (x, 0, HOLD_TOP - 0.02))
    hold.add(bm_sphere(0.18, 16, 8), 'Starlight_Glow', mat=M((x, 0, HOLD_TOP - 0.03), scale=(1, 1, 0.55)))
hold.col((HL, HW + 0.16, 0.15), (HL / 2, 0, -0.075))
for side in (-1, 1):
    hold.col((HL, 0.1, WALL_H), (HL / 2, side * (HW / 2 + 0.05), WALL_H / 2))
for k in range(4):                                                          # arc approximated by 4 slabs
    a0, a1 = 180 - 45 * k, 180 - 45 * (k + 1)
    am = math.radians((a0 + a1) / 2)
    chord = 2 * ARC_R * math.sin(math.radians(22.5))
    hold.col((HL, chord + 0.05, 0.1),
             mat=T(HL / 2, (ARC_R + 0.05) * math.cos(am), ARC_C + (ARC_R + 0.05) * math.sin(am)) @ R(math.degrees(am) - 90, 0, 0))

# bulkhead end wall with a door opening
YZ_TO_XYZ = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # local (x,y,z) -> world (z,x,y)
region = [(-2, 0), (-2, WALL_H)] + [(ARC_R * math.cos(math.radians(180 - 180 * k / ARC_N)),
                                     ARC_C + ARC_R * math.sin(math.radians(180 - 180 * k / ARC_N))) for k in range(1, ARC_N + 1)] + [(2, 0)]
DOOR_W, DOOR_H = 1.8, 2.3
bulk = Asset('SM_Hold_Bulkhead', 'End wall for the hold with a door opening (1.8 x 2.3 m). Pivot at floor centre, wall spans X 0..0.15.')
pieces = [clip(region, 1, 0, -DOOR_W / 2), clip(region, -1, 0, -DOOR_W / 2),
          clip(clip(clip(region, -1, 0, DOOR_W / 2), 1, 0, DOOR_W / 2), 0, -1, -DOOR_H)]
for pc in pieces:
    bulk.add(bm_prism(pc, 0.0, 0.15), 'HullCream', mat=YZ_TO_XYZ)
    ys = [p[0] for p in pc]; zs = [p[1] for p in pc]
    bulk.col((0.15, max(ys) - min(ys), max(zs) - min(zs)), (0.075, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))
for side in (-1, 1):
    bulk.add(bm_box(0.02, 2 - DOOR_W / 2 - 0.15, 0.15), 'ShuttleOrange', (-0.01, side * (DOOR_W / 2 + 0.15 + (2 - DOOR_W / 2 - 0.15) / 2), 0.675))
    bulk.add(bm_box(0.02, 2 - DOOR_W / 2 - 0.15, 0.6), 'PanelSlate', (-0.01, side * (DOOR_W / 2 + 0.15 + (2 - DOOR_W / 2 - 0.15) / 2), 0.3))
    bulk.add(bm_box(0.25, 0.15, DOOR_H + 0.15, 0.02), 'PanelSlate', (0.075, side * (DOOR_W / 2 + 0.075), (DOOR_H + 0.15) / 2))
bulk.add(bm_box(0.25, DOOR_W + 0.3, 0.15, 0.02), 'PanelSlate', (0.075, 0, DOOR_H + 0.075))
n = 10
for i in range(n):                                                          # hazard stripes on the header (moving machinery)
    bulk.add(bm_box(0.012, (DOOR_W + 0.3) / n, 0.13), 'HiVisYellow' if i % 2 == 0 else 'Ink',
             (-0.056, -(DOOR_W + 0.3) / 2 + (DOOR_W + 0.3) / n * (i + 0.5), DOOR_H + 0.075))
bulk.add(bm_box(0.06, 0.16, 0.26, 0.015), 'PanelSlate', (-0.03, -(DOOR_W / 2 + 0.4), 1.2))       # door button
bulk.add(bm_cyl(0.045, 0.04, 16, bev=0.008), 'HiVisYellow', (-0.07, -(DOOR_W / 2 + 0.4), 1.24), (0, 90, 0))
bulk.add(bm_cyl(0.02, 0.02, 12), 'GoGreen_Glow', (-0.065, -(DOOR_W / 2 + 0.4), 1.13), (0, 90, 0))

leaf = Asset('SM_Hold_DoorLeaf', 'Sliding door leaf for the bulkhead. Pivot at bottom centre; slide along Y.')
leaf.add(bm_box(0.08, DOOR_W - 0.02, DOOR_H - 0.01, 0.02), 'HullCream', (0, 0, (DOOR_H - 0.01) / 2))
for sx in (-1, 1):
    leaf.add(bm_box(0.01, DOOR_W - 0.06, 0.15), 'ShuttleOrange', (sx * 0.042, 0, 0.675))
leaf.add(bm_cyl(0.2, 0.1, 16, bev=0.012), 'ChromeTrim', (0, 0, 1.65), (0, 90, 0))
leaf.add(bm_cyl(0.15, 0.104, 16), 'DeepSpaceGlass', (0, 0, 1.65), (0, 90, 0))
leaf.add(bm_cyl(0.03, 0.7, 12), 'HiVisYellow', (-0.11, 0.68, 1.1))
for z in (0.8, 1.4):
    leaf.add(bm_box(0.08, 0.04, 0.04, 0.01), 'HiVisYellow', (-0.07, 0.68, z))

# ================================================================ 3. ORBITAL STATION DOCK

dock = Asset('SM_Dock_Platform', "Gibby's Orbital Depot cargo dock, 10 x 8 m. Ship side is -Y (docking collar). Pivot at deck-top centre.")
dock.add(bm_box(10, 8, 0.3, 0.04), 'PanelSlate', (0, 0, -0.2))
for ix in range(5):
    for iy in range(4):
        dock.add(bm_box(1.96, 1.96, 0.06, 0.015), 'StationPanel', (-4 + 2 * ix, -3 + 2 * iy, -0.03))
for x in (-3.0, 0.0, 3.0):                                                  # unload bays: Signal Blue = objective
    for dx, dy, sx, sy in ((0, 1.1, 2.26, 0.06), (0, -1.1, 2.26, 0.06), (1.1, 0, 0.06, 2.26), (-1.1, 0, 0.06, 2.26)):
        dock.add(bm_box(sx, sy, 0.006), 'SignalBlue', (x + dx, 1.6 + dy, 0.003))
    dock.add(bm_box(0.34, 0.34, 0.006), 'SignalBlue', (x, 1.6, 0.003), (0, 0, 45))
dock.add(bm_box(10, 0.07, 0.07), 'SignalBlue_Glow', (0, 4.0, -0.06))       # edge lights
for sx in (-1, 1):
    dock.add(bm_box(0.07, 8, 0.07), 'SignalBlue_Glow', (sx * 5.0, 0, -0.06))
for i in range(12):                                                         # hazard plates at the gangway
    dock.add(bm_box(0.2, 0.3, 0.006), 'HiVisYellow' if i % 2 == 0 else 'Ink', (-1.2 + 0.2 * (i + 0.5), -3.82, 0.003))
dock.add(bm_torus(1.4, 0.15, 32, 10), 'ChromeTrim', (0, -3.95, 1.58), (90, 0, 0))  # docking collar
dock.add(bm_torus(1.26, 0.07, 32, 8), 'ShuttleOrange', (0, -3.95, 1.58), (90, 0, 0))
for sx in (-1, 1):
    dock.add(bm_box(0.3, 0.4, 0.5, 0.04), 'PanelSlate', (sx * 1.0, -3.95, 0.25))
    dock.col((0.4, 0.4, 3.2), (sx * 1.45, -3.95, 1.6))


def rail(a, p0, p1, z, r):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    ang = math.degrees(math.atan2(d.y, d.x))
    a.add(bm_cyl(r, d.length, 12), 'ChromeTrim', mat=T((p0.x + p1.x) / 2, (p0.y + p1.y) / 2, z) @ R(0, 0, ang) @ R(0, 90, 0))


for p0, p1 in (((-4.9, 3.9), (4.9, 3.9)), ((-4.9, -3.9), (-4.9, 3.9)), ((4.9, -3.9), (4.9, 3.9))):
    rail(dock, p0, p1, 1.1, 0.04)
    rail(dock, p0, p1, 0.55, 0.025)
    L = (Vector(p1) - Vector(p0)).length
    k = int(L / 2) + 1
    for i in range(k):
        p = Vector(p0).lerp(Vector(p1), i / (k - 1))
        dock.add(bm_cyl(0.035, 1.1, 12), 'ChromeTrim', (p.x, p.y, 0.55))
    dock.col(((abs(p1[0] - p0[0]) or 0.1) + 0.1, (abs(p1[1] - p0[1]) or 0.1) + 0.1, 1.2),
             ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2, 0.6))
# Googie pylon with a starburst at the back corner
PY = T(4.2, 3.3, 0) @ R(-12, 0, 0)
dock.add(bm_box(0.9, 0.9, 0.2, 0.04), 'PanelSlate', (4.2, 3.3, 0.1))
dock.add(bm_cyl(0.32, 5.0, 4, r2=0.14), 'ShuttleOrange', mat=PY @ T(0, 0, 2.6) @ R(0, 0, 45))
dock.add(bm_sphere(0.22, 12, 6), 'Starlight_Glow', mat=PY @ T(0, 0, 5.25))
for i in range(8):
    dock.add(bm_cyl(0.06, 0.8, 6, r2=0.008), 'Starlight_Glow', mat=PY @ T(0, 0, 5.25) @ R(0, 45 * i, 0) @ T(0, 0, 0.5))
for sy in (-1, 1):
    dock.add(bm_cyl(0.05, 0.55, 6, r2=0.008), 'Starlight_Glow', mat=PY @ T(0, 0, 5.25) @ R(90 * sy, 0, 0) @ T(0, 0, 0.36))
dock.col((10, 8, 0.36), (0, 0, -0.18))
dock.col((0.6, 0.6, 5.0), mat=PY @ T(0, 0, 2.5))

clock = Asset('SM_Dock_Clock', 'Flip-board dock clock on two legs. Face is -Y. Digit cards are blank Starlight plates for a text/material swap. Pivot at floor centre.')
clock.add(bm_box(2.4, 0.25, 0.9, 0.03), 'Ink', (0, 0, 2.6))
for dz in (-1, 1):
    clock.add(bm_box(2.56, 0.3, 0.08, 0.02), 'ShuttleOrange', (0, 0, 2.6 + dz * 0.49))
for dx in (-1, 1):
    clock.add(bm_box(0.08, 0.3, 1.06, 0.02), 'ShuttleOrange', (dx * 1.24, 0, 2.6))
clock.add(bm_box(2.0, 0.27, 0.24, 0.03), 'HullCream', (0, 0, 3.2))
for i, x in enumerate((-0.8, -0.32, 0.32, 0.8)):
    clock.add(bm_box(0.4, 0.02, 0.6, 0.01), 'Starlight', (x, -0.13, 2.6))
    clock.add(bm_box(0.42, 0.024, 0.012), 'Ink', (x, -0.135, 2.6))         # the flip split line
for z in (2.48, 2.72):
    clock.add(bm_cyl(0.035, 0.02, 10), 'Starlight', (0, -0.13, z), (90, 0, 0))
for dx in (-1, 1):
    clock.add(bm_cyl(0.05, 2.15, 12), 'ChromeTrim', (dx * 0.9, 0, 1.075))
    clock.add(bm_box(0.4, 0.4, 0.06, 0.02), 'PanelSlate', (dx * 0.9, 0, 0.03))

# ================================================================ 4. FUEL HOSE KIT

pump = Asset('SM_Fuel_Pump', 'Station fuel cabinet with hose reel and holster. Front is -Y. Pivot at floor centre.')
pump.add(bm_box(1.0, 0.6, 1.7, 0.12), 'ShuttleOrange', (0, 0, 0.85))
pump.add(bm_box(0.8, 0.04, 0.9, 0.05), 'HullCream', (0, -0.3, 0.95))
pump.add(bm_cyl(0.2, 0.05, 16, bev=0.01), 'ChromeTrim', (0, -0.33, 1.15), (90, 0, 0))   # big gauge
pump.add(bm_cyl(0.17, 0.02, 16), 'HullCream', (0, -0.355, 1.15), (90, 0, 0))
pump.add(bm_sector(0.1, 0.165, 200, 280, 6, 0, 0.006), 'HazardRed', mat=M((0, -0.366, 1.15), (90, 0, 0)))
pump.add(bm_sector(0.1, 0.165, 280, 330, 4, 0, 0.006), 'HiVisYellow', mat=M((0, -0.366, 1.15), (90, 0, 0)))
pump.add(bm_sector(0.1, 0.165, 330, 400, 6, 0, 0.006), 'GoGreen', mat=M((0, -0.366, 1.15), (90, 0, 0)))
pump.add(bm_box(0.025, 0.012, 0.15), 'Ink', mat=M((0, -0.372, 1.15), (0, -30, 0)) @ T(0, 0, 0.06))
pump.add(bm_cyl(0.3, 0.08, 20, bev=0.02), 'ChromeTrim', (0.54, 0, 1.0), (0, 90, 0))     # hose reel
pump.add(bm_cyl(0.2, 0.2, 20), 'Ink', (0.62, 0, 1.0), (0, 90, 0))
pump.add(bm_cyl(0.3, 0.04, 20, bev=0.01), 'ChromeTrim', (0.74, 0, 1.0), (0, 90, 0))
pump.add(bm_box(0.1, 0.18, 0.08, 0.02), 'HiVisYellow', (-0.3, -0.38, 0.62))             # nozzle holster
pump.add(bm_box(1.15, 0.7, 0.08, 0.03), 'PanelSlate', (0, 0, 1.74))                    # cap
pump.add(bm_box(0.7, 0.08, 0.2, 0.03), 'ShuttleOrange_Glow', (0, -0.05, 1.9), (0, 6, 0))  # lit FUEL sign blank
pump.col((1.0, 0.6, 1.7), (0, 0, 0.85))

noz = Asset('SM_Fuel_Nozzle', 'Pistol fuel nozzle (1.5x real size). Pivot at the grip; spout points +X; hose attaches at -X.')
noz.add(bm_cyl(0.042, 0.2, 12, bev=0.01), 'HiVisYellow', (0, 0, 0), (0, 15, 0))         # grip
noz.add(bm_box(0.3, 0.1, 0.12, 0.035), 'ShuttleOrange', (0.08, 0, 0.13))
noz.add(bm_cyl(0.028, 0.34, 12, bev=0.006), 'ChromeTrim', (0.38, 0, 0.11), (0, 100, 0))
noz.add(bm_cyl(0.04, 0.05, 12, bev=0.008), 'ChromeTrim', (0.24, 0, 0.12), (0, 100, 0))
noz.add(bm_box(0.18, 0.035, 0.025, 0.008), 'PanelSlate', (0.08, 0, -0.06))              # trigger guard
noz.add(bm_box(0.03, 0.035, 0.12, 0.008), 'PanelSlate', (0.16, 0, 0.01))
noz.add(bm_box(0.04, 0.04, 0.09, 0.012), 'HazardRed', (0.08, 0, 0.03), (0, -15, 0))     # trigger
noz.add(bm_cyl(0.055, 0.1, 12, bev=0.01), 'Ink', (-0.1, 0, 0.13), (0, 90, 0))           # hose collar

hose = Asset('SM_Fuel_HoseSegment', 'One metre of hose along +X for a spline mesh or cable. Pivot at the start (X=0).')
hose.add(bm_cyl(0.05, 1.0, 12), 'Ink', (0.5, 0, 0), (0, 90, 0))
hose.add(bm_cyl(0.056, 0.06, 12), 'HiVisYellow', (0.5, 0, 0), (0, 90, 0))

port = Asset('SM_Fuel_ShipPort', 'Fuel receptacle on the ship hull. Faces +X out of the hull; ring lamp is Go Green when connected. Pivot at the hull surface.')
port.add(bm_box(0.04, 0.6, 0.6, 0.02), 'PanelSlate', (0.02, 0, 0))
port.add(bm_cyl(0.22, 0.06, 20, bev=0.012), 'ChromeTrim', (0.06, 0, 0), (0, 90, 0))
port.add(bm_torus(0.17, 0.02, 24, 6), 'GoGreen_Glow', (0.095, 0, 0), (0, 90, 0))
port.add(bm_cyl(0.09, 0.1, 16, bev=0.01), 'Ink', (0.08, 0, 0), (0, 90, 0))
for i in range(8):                                                          # hazard chevrons round the plate edge
    a = 45 * i
    port.add(bm_box(0.012, 0.1, 0.04), 'HiVisYellow' if i % 2 == 0 else 'Ink',
             mat=T(0.045, 0, 0) @ R(a, 0, 0) @ T(0, 0, 0.26))

# ================================================================ 5. COCKPIT CONSOLE AND CONTROLS

XZ = R(90, 0, 0)            # 2D (x, z) profile in local XY -> world XZ, extruded along Y
cons = Asset('SM_Cockpit_Console', 'Central console stack (ref 16). Pilot sits at -X. Pivot at floor centre.')
profile = [(-0.4, 0.0), (0.4, 0.0), (0.4, 1.25), (0.15, 1.25), (-0.4, 0.8)]
cons.add(bm_prism(profile, -0.7, 0.7), 'PanelSlate', mat=XZ)
SLOPE_A = math.degrees(math.atan2(0.45, 0.55))
SL0, SDIR, SN = Vector((-0.4, 0.8)), Vector((0.55, 0.45)).normalized(), Vector((-0.45, 0.55)).normalized()


def slope_mat(s, y, lift=0.03):
    p = SL0 + SDIR * s + SN * lift
    return T(p.x, y, p.y) @ R(0, -SLOPE_A, 0)


cons.add(bm_box(0.64, 1.3, 0.03, 0.01), 'WalnutVeneer', mat=slope_mat(0.355, 0, 0.015))
cons.add(bm_box(0.28, 1.44, 0.04, 0.012), 'HullCream', (0.275, 0, 1.27))
cons.add(bm_box(0.25, 1.4, 0.42, 0.03), 'PanelSlate', (0.275, 0, 1.46))      # instrument hood
cons.add(bm_box(0.27, 1.46, 0.05, 0.015), 'HullCream', (0.275, 0, 1.69))
cons.add(bm_box(0.02, 1.42, 0.03), 'ChromeTrim', (0.15, 0, 1.25))
cons.add(bm_box(0.02, 1.42, 0.04), 'ChromeTrim', (-0.41, 0, 0.1))
cons.add(bm_box(0.012, 1.0, 0.5, 0.02), 'WalnutVeneer', (-0.406, 0, 0.45))
cons.add(bm_box(0.015, 1.0, 0.05), 'ShuttleOrange', (-0.412, 0, 0.62))
cons.col((0.8, 1.4, 1.25), (0, 0, 0.625))

# --- moving controls: each a separate mesh with its pivot at the hinge/mount, local +Z out of the panel
lb = Asset('SM_Ctrl_Lever_Base', 'Throttle slot plate. Lever travels along local X.')
lb.add(bm_box(0.4, 0.16, 0.05, 0.015), 'PanelSlate', (0, 0, 0.025))
lb.add(bm_box(0.32, 0.035, 0.01), 'Ink', (0, 0, 0.051))
for i, c in enumerate(('HazardRed', 'HiVisYellow', 'GoGreen')):
    lb.add(bm_box(0.08, 0.02, 0.006), c, (-0.11 + 0.11 * i, 0.06, 0.052))
lv = Asset('SM_Ctrl_Lever_Handle', 'Throttle lever. Pivot at the hinge; rotate around local Y (about +/-30 deg).')
lv.add(bm_cyl(0.018, 0.32, 12), 'ChromeTrim', (0, 0, 0.16))
lv.add(bm_cyl(0.04, 0.13, 12, bev=0.018), 'HiVisYellow', (0, 0, 0.34), (90, 0, 0))

tb = Asset('SM_Ctrl_Toggle_Base', 'Toggle switch plate with a chrome bezel.')
tb.add(bm_box(0.09, 0.07, 0.015, 0.006), 'PanelSlate', (0, 0, 0.0075))
tb.add(bm_cyl(0.026, 0.014, 16, bev=0.004), 'ChromeTrim', (0, 0, 0.02))
ta = Asset('SM_Ctrl_Toggle_Arm', 'Toggle bat. Pivot at the base; flip around local Y (+/-25 deg).')
ta.add(bm_cyl(0.011, 0.09, 10, r2=0.016), 'ChromeTrim', (0, 0, 0.045))
ta.add(bm_sphere(0.02, 12, 6), 'HiVisYellow', (0, 0, 0.095))

bb = Asset('SM_Ctrl_Button_Base', 'Push-button chrome ring.')
bb.add(bm_cyl(0.055, 0.02, 16, bev=0.005), 'ChromeTrim', (0, 0, 0.01))
for nm, c in (('SM_Ctrl_Button_Cap_Green', 'GoGreen_Glow'), ('SM_Ctrl_Button_Cap_HiVis', 'HiVisYellow')):
    bc = Asset(nm, 'Button cap. Pivot at the base; sinks along local -Z (about 1.5 cm).')
    bc.add(bm_cyl(0.042, 0.035, 16, bev=0.01), c, (0, 0, 0.0175))
ab = Asset('SM_Ctrl_Abort_Base', 'Abort button collar with hazard stripes.')
ab.add(bm_cyl(0.1, 0.02, 24, bev=0.005), 'Ink', (0, 0, 0.01))
for i in range(12):
    if i % 2 == 0:
        ab.add(bm_sector(0.075, 0.1, 30 * i, 30 * i + 30, 3, 0, 0.022), 'HiVisYellow')
ac = Asset('SM_Ctrl_Abort_Cap', 'Big red abort mushroom. Pivot at the base; sinks along local -Z.')
ac.add(bm_cyl(0.03, 0.04, 12), 'ChromeTrim', (0, 0, 0.02))
ac.add(bm_cyl(0.075, 0.03, 20, bev=0.012), 'HazardRed', (0, 0, 0.05))
ac.add(bm_sphere(0.07, 20, 8), 'HazardRed', mat=M((0, 0, 0.065), scale=(1, 1, 0.45)))

df = Asset('SM_Ctrl_Dial_Face', 'Analog dial, colour zones red/yellow/green. Needle mounts at the centre.')
df.add(bm_cyl(0.115, 0.04, 24, bev=0.01), 'ChromeTrim', (0, 0, 0.02))
df.add(bm_cyl(0.098, 0.01, 24), 'HullCream', (0, 0, 0.041))
for a0, a1, c in ((200, 260, 'HazardRed'), (260, 300, 'HiVisYellow'), (300, 400, 'GoGreen')):
    df.add(bm_sector(0.068, 0.092, -a0 + 90 + 180, -a1 + 90 + 180, 6, 0.046, 0.05), c)
for k in range(9):
    a = math.radians(225 - 270 * k / 8)
    df.add(bm_box(0.008, 0.02, 0.006), 'Ink', mat=T(0.058 * math.cos(a), 0.058 * math.sin(a), 0.049) @ R(0, 0, math.degrees(a) + 90))
dn = Asset('SM_Ctrl_Dial_Needle', 'Dial needle. Pivot at the centre; rotate around local Z.')
dn.add(bm_prism([(-0.008, -0.015), (0.008, -0.015), (0.0025, 0.088), (-0.0025, 0.088)], 0, 0.006), 'Ink')
dn.add(bm_cyl(0.014, 0.012, 12), 'ChromeTrim', (0, 0, 0.006))

kb = Asset('SM_Ctrl_LaunchKey_Base', 'Launch key barrel.')
kb.add(bm_cyl(0.05, 0.03, 16, bev=0.008), 'ChromeTrim', (0, 0, 0.015))
kb.add(bm_box(0.008, 0.035, 0.004), 'Ink', (0, 0, 0.031))
for i, c in enumerate(('Ink', 'GoGreen')):
    kb.add(bm_box(0.02, 0.012, 0.004), c, mat=T(0, 0, 0.031) @ R(0, 0, -45 + 90 * i) @ T(0, 0.065, 0))
kk = Asset('SM_Ctrl_LaunchKey', 'The launch key. Pivot at the barrel; turn around local Z (90 deg).')
kk.add(bm_box(0.008, 0.024, 0.05), 'ChromeTrim', (0, 0, 0.025))
kk.add(bm_cyl(0.045, 0.016, 16, bev=0.005), 'HiVisYellow', (0, 0, 0.085), (0, 90, 0))

sb = Asset('SM_Ctrl_Stick_Base', 'Flight stick boot (floor mounted).')
sb.add(bm_cyl(0.13, 0.04, 16, bev=0.01), 'PanelSlate', (0, 0, 0.02))
sb.add(bm_cyl(0.1, 0.1, 12, r2=0.045), 'Ink', (0, 0, 0.09))
st = Asset('SM_Ctrl_Stick', 'Flight stick. Pivot at the boot; tilts around local X and Y.')
st.add(bm_cyl(0.022, 0.42, 12), 'ChromeTrim', (0, 0, 0.21))
st.add(bm_cyl(0.042, 0.16, 12, bev=0.015), 'HiVisYellow', (0, 0, 0.47))
st.add(bm_sphere(0.05, 12, 6), 'HiVisYellow', (0, 0, 0.56))
st.add(bm_cyl(0.016, 0.02, 10), 'HazardRed', (0.0, -0.035, 0.57), (90, 0, 0))

crt = Asset('SM_Ctrl_CRT', 'Round-cornered CRT monitor. Screen uses material slot 1 (M_CRT_Screen) with 0-1 UVs for a render target. Faces +Z.')
crt.mats.append(MAT_SCREEN)
crt.add(bm_box(0.4, 0.32, 0.1, 0.04), 'PanelSlate', (0, 0, 0.05))
crt.add(bm_box(0.34, 0.26, 0.02, 0.05), None, (0, 0, 0.1), mat_index=1, planar=True)
crt.add(bm_box(0.36, 0.28, 0.012, 0.004), 'ChromeTrim', (0, 0, 0.096))
for i, c in enumerate(('GoGreen_Glow', 'HiVis_Glow', 'HazardRed_Glow')):
    crt.add(bm_cyl(0.012, 0.012, 10), c, (-0.1 + 0.1 * i, -0.145, 0.1))

for a in ASSETS.values():
    a.build()

# ================================================================ preview layouts


def inst(name, mat):
    o = bpy.data.objects.new(name + '_pv', ASSETS[name].obj.data)
    PREVIEW.objects.link(o)
    o.matrix_world = mat
    return o


# crates lineup at y = -30
for i, (nm, x) in enumerate((('SM_Crate_Standard', 0), ('SM_Crate_Small', 1.0), ('SM_Crate_Fragile', 2.0), ('SM_Crate_Heavy', 3.5),
                              ('SM_Crate_Live', 5.1), ('SM_Crate_Hazard', 6.3))):
    inst(nm, T(x - 40, -30, 0))
inst('SM_Crate_Small', T(3.4 - 40, -30, 1.0) @ R(0, 0, 20))
lineup_floor = bpy.data.meshes.new('pv_floor')
fb = bm_box(40, 40, 0.1); bmesh.ops.transform(fb, matrix=T(3 - 40, -30, -0.05), verts=fb.verts)
fl_mesh = bpy.data.meshes.new('pv_floor'); uvb = bmesh.new()
merge(uvb, fb, 'StationPanel', Matrix.Identity(4)); uvb.to_mesh(fl_mesh); uvb.free(); fl_mesh.materials.append(MAT)
fl = bpy.data.objects.new('pv_floor', fl_mesh); PREVIEW.objects.link(fl)

# hold: two segments and the bulkhead, crates strapped inside
inst('SM_Hold_Segment', T(0, 0, 0)); inst('SM_Hold_Segment', T(4, 0, 0))
inst('SM_Hold_Bulkhead', T(8, 0, 0)); inst('SM_Hold_DoorLeaf', T(8.075, 0, 0))
inst('SM_Crate_Standard', T(5.6, -1.0, 0)); inst('SM_Crate_Heavy', T(5.4, 1.0, 0) @ R(0, 0, 90))
inst('SM_Crate_Fragile', T(5.6, -1.0, 0.9) @ R(0, 0, 12)); inst('SM_Crate_Hazard', T(3.2, 1.2, 0) @ R(0, 0, -8))
inst('SM_Crate_Small', T(3.0, -1.3, 0) @ R(0, 0, 30))

# dock at x = 40
DX = 40
inst('SM_Dock_Platform', T(DX, 0, 0)); inst('SM_Dock_Clock', T(DX + 2.0, 3.4, 0))
inst('SM_Fuel_Pump', T(DX - 4.0, 3.2, 0))
for nm, x in (('SM_Crate_Standard', -3), ('SM_Crate_Live', 0), ('SM_Crate_Hazard', 3)):
    inst(nm, T(DX + x, 1.6, 0) @ R(0, 0, 6))
inst('SM_Crate_Heavy', T(DX - 1.5, -1.5, 0) @ R(0, 0, -15))

# fuel kit close-up at x = 80
FX = 80
inst('SM_Fuel_Pump', T(FX, 0, 0))
inst('SM_Fuel_ShipPort', T(FX + 2.6, -1.0, 1.0) @ R(0, 0, 180))
inst('SM_Fuel_Nozzle', T(FX + 1.6, -1.0, 1.0) @ R(0, 0, 0))
P0, P1, P2 = Vector((FX + 0.62, -0.25, 0.95)), Vector((FX + 1.0, -1.2, -0.1)), Vector((FX + 1.45, -1.0, 1.13))
pts = [P0.lerp(P1, t).lerp(P1.lerp(P2, t), t) for t in [i / 10 for i in range(11)]]
for a_, b_ in zip(pts, pts[1:]):
    d_ = b_ - a_
    inst('SM_Fuel_HoseSegment', T(*a_) @ d_.to_track_quat('X', 'Z').to_matrix().to_4x4() @ Matrix.Diagonal((d_.length, 1, 1, 1)))

# cockpit at x = 120
CX = 120
inst('SM_Cockpit_Console', T(CX, 0, 0))
inst('SM_Ctrl_Lever_Base', T(CX, 0, 0) @ slope_mat(0.3, 0.42))
inst('SM_Ctrl_Lever_Handle', T(CX, 0, 0) @ slope_mat(0.3, 0.42) @ T(0, 0, 0.05) @ R(0, -20, 0))
for i in range(6):
    m = T(CX, 0, 0) @ slope_mat(0.52, -0.55 + 0.1 * i)
    inst('SM_Ctrl_Toggle_Base', m); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.025) @ R(0, 25 if i % 2 else -25, 0))
for i, cap in enumerate(('SM_Ctrl_Button_Cap_Green', 'SM_Ctrl_Button_Cap_Green', 'SM_Ctrl_Button_Cap_HiVis')):
    m = T(CX, 0, 0) @ slope_mat(0.18, -0.5 + 0.14 * i)
    inst('SM_Ctrl_Button_Base', m); inst(cap, m @ T(0, 0, 0.012))
m = T(CX, 0, 0) @ slope_mat(0.5, 0.15)
inst('SM_Ctrl_Abort_Base', m); inst('SM_Ctrl_Abort_Cap', m @ T(0, 0, 0.012))
m = T(CX, 0, 0) @ slope_mat(0.16, 0.12)
inst('SM_Ctrl_LaunchKey_Base', m); inst('SM_Ctrl_LaunchKey', m @ T(0, 0, 0.03) @ R(0, 0, -45))
for y in (-0.55, -0.3, 0.3, 0.55):
    m = T(CX + 0.15, y, 1.46) @ R(0, -90, 0)
    inst('SM_Ctrl_Dial_Face', m); inst('SM_Ctrl_Dial_Needle', m @ T(0, 0, 0.05) @ R(0, 0, 40 * y))
inst('SM_Ctrl_CRT', T(CX + 0.15, 0, 1.46) @ R(0, -90, 0) @ R(0, 0, 90))
inst('SM_Ctrl_Stick_Base', T(CX - 0.85, -0.4, 0)); inst('SM_Ctrl_Stick', T(CX - 0.85, -0.4, 0.06) @ R(0, -8, 0))
cf = bm_box(6, 6, 0.1); cm_ = bpy.data.meshes.new('pv_cockpit_floor'); ub = bmesh.new()
merge(ub, cf, 'CabinTeal', T(CX - 1, 0, -0.05)); ub.to_mesh(cm_); ub.free(); cm_.materials.append(MAT)
PREVIEW.objects.link(bpy.data.objects.new('pv_cockpit_floor', cm_))

# ================================================================ export FBX

for a in ASSETS.values():
    for o in scene.objects:
        o.select_set(False)
    a.obj.select_set(True)
    for u in a.ucx:
        u.hide_set(False); u.select_set(True)
    bpy.context.view_layer.objects.active = a.obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'FBX', a.name + '.fbx'), use_selection=True,
                             object_types={'MESH'}, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                             use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    for u in a.ucx:
        u.hide_set(True)

# ================================================================ render setup


def lin(hx):
    return [srgb_to_lin(c) for c in hex_srgb(hx)] + [1.0]


for eng in ('BLENDER_EEVEE_NEXT', 'BLENDER_EEVEE', 'CYCLES'):
    try:
        scene.render.engine = eng
        break
    except TypeError:
        continue
if scene.render.engine == 'CYCLES':
    scene.cycles.samples = 64
try:
    scene.view_settings.view_transform = 'Standard'
except TypeError:
    pass
scene.render.resolution_x, scene.render.resolution_y = 1600, 900
scene.render.image_settings.file_format = 'PNG'

world = bpy.data.worlds.new('W_Preview'); scene.world = world; world.use_nodes = True
wn = world.node_tree; wn.nodes.clear()
out = wn.nodes.new('ShaderNodeOutputWorld')
bg_cam = wn.nodes.new('ShaderNodeBackground'); bg_cam.inputs['Color'].default_value = lin('14172E')
bg_amb = wn.nodes.new('ShaderNodeBackground'); bg_amb.inputs['Color'].default_value = lin('8ECAE6'); bg_amb.inputs['Strength'].default_value = 0.7
lp = wn.nodes.new('ShaderNodeLightPath'); mix = wn.nodes.new('ShaderNodeMixShader')
wn.links.new(lp.outputs['Is Camera Ray'], mix.inputs[0])
wn.links.new(bg_amb.outputs[0], mix.inputs[1]); wn.links.new(bg_cam.outputs[0], mix.inputs[2])
wn.links.new(mix.outputs[0], out.inputs['Surface'])

sun_d = bpy.data.lights.new('Sun', 'SUN'); sun_d.energy = 3.5; sun_d.color = lin('FFF6D8')[:3]
sun = bpy.data.objects.new('Sun', sun_d); scene.collection.objects.link(sun)
sun.rotation_euler = Euler((math.radians(50), math.radians(10), math.radians(-35)), 'XYZ')
for x in (1.0, 3.0, 5.0, 7.0):
    pl = bpy.data.lights.new(f'HoldLamp{x}', 'POINT'); pl.energy = 260; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
    po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = (x, 0, HOLD_TOP - 0.4)

cam_d = bpy.data.cameras.new('Cam'); cam = bpy.data.objects.new('Cam', cam_d); scene.collection.objects.link(cam); scene.camera = cam


def shot(fname, loc, target, lens=35):
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam_d.lens = lens
    scene.render.filepath = os.path.join(OUT, 'Renders', fname)
    bpy.ops.render.render(write_still=True)
    print('rendered', fname)


bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Source', 'FirstPlayable.blend'))

shot('01_Crates.png', (3.4 - 40, -38.5, 3.2), (3.4 - 40, -30, 0.5), 35)
shot('02_CargoHold.png', (0.4, 0.6, 1.65), (8, -0.3, 1.0), 18)
shot('03_StationDock.png', (DX - 9, -11, 7), (DX, 0.5, 0.8), 30)
shot('04_FuelHose.png', (FX + 1.0, -4.2, 1.9), (FX + 1.2, -0.3, 1.0), 35)
shot('05_Cockpit.png', (CX - 1.25, -0.25, 1.45), (CX + 0.1, 0, 1.05), 22)
print('ASSETS', len(ASSETS))
