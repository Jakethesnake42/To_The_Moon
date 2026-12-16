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
# Optional "--only <Section>" (e.g. --only PassengerBoarding): still builds the whole kit and saves the .blend, but
# exports FBX and renders previews for that section only, so the other sections' tracked files are not rewritten.
ONLY = argv[argv.index('--only') + 1] if '--only' in argv else None
argv = [a for i, a in enumerate(argv) if a != '--only' and (i == 0 or argv[i - 1] != '--only')]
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
    ('EarthSky', '8ECAE6', 0.5, 0, 0),     # 22: flight deck brief, the course ball's "up" half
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
    import io
    buf = io.StringIO(newline='')
    w = csv.writer(buf)
    w.writerow(['Index', 'Name', 'Hex', 'U', 'V', 'Roughness', 'Metallic', 'Emissive'])
    for i, (n, hx, r, m, e) in enumerate(SW):
        u, v = cell_uv(n)
        w.writerow([i, n, '#' + hx, round(u, 4), round(v, 4), r, m, e])
    csv_path = os.path.join(OUT, 'Textures', 'Palette.csv')
    old = open(csv_path, newline='').read() if os.path.isfile(csv_path) else ''
    if ONLY and old == buf.getvalue():      # partial run and no swatch change: leave the palette files alone
        return col, rma
    for img in (col, rma):
        img.filepath_raw = os.path.join(OUT, 'Textures', img.name + '.png')
        img.file_format = 'PNG'
        img.save()
    with open(csv_path, 'w', newline='') as f:
        f.write(buf.getvalue())
    print('PALETTE written:', len(SW), 'swatches')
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


def merge(dst, src, sw, mat, mat_index=0, planar=False, smooth_angle=40, keep_uv=False):
    """keep_uv: copy the part's own UVs (boolean results whose faces carry their operand's swatch)."""
    suv = src.loops.layers.uv.verify() if keep_uv else None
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
            ld[uvl].uv = ls[suv].uv if (planar or keep_uv) else cu
    src.free()


SECTION = 'Kit'     # set at the top of each section; `--only` filters exports and renders by it


class Asset:
    def __init__(self, name, note='', nocol=False):
        self.name, self.note = name, note
        self.bm = bmesh.new()
        self.cols = []          # (size, matrix)
        self.hulls = []         # point lists: one convex-hull UCX each (cup frustum)
        self.sockets = []       # (name, matrix)
        self.nocol = nocol      # True: export no UCX at all (hats, belts, sign faces)
        self.section = SECTION
        self.mats = [MAT]
        ASSETS[name] = self

    def add(self, part, sw, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, **kw):
        merge(self.bm, part, sw, mat if mat is not None else M(loc, rot), **kw)
        return self

    def col(self, size, loc=(0, 0, 0), rot=(0, 0, 0), mat=None):
        self.cols.append((size, mat if mat is not None else M(loc, rot)))
        return self

    def col_hull(self, pts):
        """Convex-hull UCX from a point list (asset space), for round props that must roll."""
        self.hulls.append(pts)
        return self

    def socket(self, name, loc=(0, 0, 0), rot=(0, 0, 0), mat=None):
        """Static-mesh socket: an empty SOCKET_<name> parented to the mesh (UE's FBX importer turns it into a socket).
        Convention: socket +X points out of the face toward the reader, +Z is up."""
        self.sockets.append((name, mat if mat is not None else M(loc, rot)))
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
        self.tris = sum(len(p.vertices) - 2 for p in me.polygons)
        self.socket_objs = []
        for sname, smat in self.sockets:
            e = bpy.data.objects.new('SOCKET_' + sname, None)
            e.empty_display_type = 'ARROWS'
            e.empty_display_size = 0.1
            EXPORT.objects.link(e)
            e.parent = ob
            e.matrix_world = smat
            self.socket_objs.append(e)
        if not self.cols and not self.hulls and not self.nocol:   # default collision: the bounding box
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
        for j, pts in enumerate(self.hulls):
            b = bmesh.new()
            bmesh.ops.convex_hull(b, input=[b.verts.new(p) for p in pts])
            cm = bpy.data.meshes.new(f'UCX_{self.name}_{len(self.cols) + j:02d}')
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

# ================================================================ 6. PASSENGER BOARDING
# Brief: Docs/Art/PassengerBoarding_Brief.md (milestone 4, stage 7). Numbered 6 here because 5 is the cockpit.
SECTION = 'PassengerBoarding'

# Face frames: local x = reader's right, y = up, z = out of the face.
FACE = {'-Y': R(90, 0, 0), '+Y': R(90, 0, 180), '-X': R(90, 0, -90), '+X': R(90, 0, 90), '+Z': Matrix.Identity(4)}
# Socket frames: +X out of the face (toward the reader), +Z up, so a TextRender on it reads left to right.
SOCK = {'-Y': R(0, 0, -90), '+Y': R(0, 0, 90), '-X': R(0, 0, 180), '+X': Matrix.Identity(4)}
TEXT_FIT = []           # notes when a baked line had to shrink to fit its panel


def bm_text(s, cap_h, max_w=None, res=None):
    """Baked sign text: built-in font, ALL CAPS, letter spacing 1.1, flat in XY (+Z out), centred on the cap line."""
    cu = bpy.data.curves.new('tmp_text', 'FONT')
    cu.body = s.upper()
    cu.align_x = 'CENTER'
    cu.resolution_u = res or (1 if cap_h < 0.08 else 2)     # small lines: half the curve steps (review fix 4)
    cu.size = cap_h / 0.72
    cu.space_character = 1.1
    cu.extrude = 0
    ob = bpy.data.objects.new('tmp_text', cu)
    scene.collection.objects.link(ob)
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bm = bmesh.new()
    bm.from_mesh(me)
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.curves.remove(cu)
    bpy.data.meshes.remove(me)
    xs = [v.co.x for v in bm.verts]
    w = max(xs) - min(xs)
    k = 1.0
    if max_w and w > max_w:
        k = max_w / w
        TEXT_FIT.append(f'"{s}" cap {cap_h} m scaled to {cap_h * k:.3f} m to fit {max_w} m')
    cx = (max(xs) + min(xs)) / 2
    for v in bm.verts:
        v.co.x = (v.co.x - cx) * k
        v.co.y = (v.co.y - cap_h / 2) * k
        v.co.z = 0.0
    bm.normal_update()
    for f in bm.faces:              # all glyph faces face +Z
        if f.normal.z < 0:
            f.normal_flip()
    return bm


def bm_lathe(prof, n=16):
    """Revolve a closed (r, z) profile around Z. Points with r == 0 become poles."""
    bm = bmesh.new()
    rings = []
    for r, z in prof:
        if r < 1e-6:
            rings.append([bm.verts.new((0, 0, z))])
        else:
            rings.append([bm.verts.new((r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), z))
                          for k in range(n)])
    for i in range(len(prof)):
        A, B = rings[i], rings[(i + 1) % len(prof)]
        if len(A) == 1 and len(B) == 1:
            continue
        for k in range(n):
            k2 = (k + 1) % n
            if len(A) == 1:
                bm.faces.new((A[0], B[k], B[k2]))
            elif len(B) == 1:
                bm.faces.new((A[k], A[k2], B[0]))
            else:
                bm.faces.new((A[k], A[k2], B[k2], B[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_band(outer, inner, z0, z1):
    """A strip between two matching 2D polylines, extruded from z0 to z1 (crescents, curved swooshes)."""
    bm = bmesh.new()
    o0 = [bm.verts.new((x, y, z0)) for x, y in outer]; o1 = [bm.verts.new((x, y, z1)) for x, y in outer]
    i0 = [bm.verts.new((x, y, z0)) for x, y in inner]; i1 = [bm.verts.new((x, y, z1)) for x, y in inner]
    for k in range(len(outer) - 1):
        j = k + 1
        for f in ((o1[k], o1[j], i1[j], i1[k]), (o0[k], i0[k], i0[j], o0[j]),
                  (o0[k], o0[j], o1[j], o1[k]), (i0[k], i1[k], i1[j], i0[j])):
            bm.faces.new(f)
    bm.faces.new((o0[0], o1[0], i1[0], i0[0]))
    bm.faces.new((o0[-1], i0[-1], i1[-1], o1[-1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_crescent(cx, cy, r, a0, a1, w, n=10, z0=0.0, z1=0.003):
    """Thin crescent along a circle arc (angles in degrees), thickest (w) in the middle, blunt tips."""
    outer, inner = [], []
    for k in range(n + 1):
        t = k / n
        a = math.radians(a0 + (a1 - a0) * t)
        th = w * (0.15 + 0.85 * math.sin(math.pi * t))
        outer.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        inner.append((cx + (r - th) * math.cos(a), cy + (r - th) * math.sin(a)))
    return bm_band(outer, inner, z0, z1)


def rrect(w, h, r, n=3, cx=0.0, cy=0.0):
    """Convex rounded rectangle polygon."""
    pts = []
    for qx, qy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        ox, oy = cx + qx * (w / 2 - r), cy + qy * (h / 2 - r)
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            pts.append((ox + r * math.cos(a), oy + r * math.sin(a)))
    return pts


def poly_beam(p0, p1, w):
    dx, dy = p1[0] - p0[0], p1[1] - p0[1]
    L = math.hypot(dx, dy)
    nx, ny = -dy / L * w / 2, dx / L * w / 2
    return [(p0[0] - nx, p0[1] - ny), (p1[0] - nx, p1[1] - ny), (p1[0] + nx, p1[1] + ny), (p0[0] + nx, p0[1] + ny)]


def rot2(pts, deg, cx=0.0, cy=0.0):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [(cx + x * c - y * s, cy + x * s + y * c) for x, y in pts]


def starburst(r0, r1, n=8, w0=0.035, w1=0.018, rot=0.0):
    """Blunt rays (trapezoids) round the origin, as 2D polygons."""
    return [rot2([(r0, -w0), (r1, -w1), (r1, w1), (r0, w0)], rot + 360 * i / n) for i in range(n)]


def boomerang(cx, cy, s):
    """Googie boomerang pointing +x: two convex arms meeting at the elbow."""
    return [poly_beam((cx - 0.55 * s, cy + 0.5 * s), (cx + 0.1 * s, cy), 0.22 * s),
            poly_beam((cx + 0.1 * s, cy), (cx - 0.55 * s, cy - 0.5 * s), 0.22 * s)]


def along(p0, p1):
    """Matrix placing a Z-aligned part centred between p0 and p1, its local Z along p1 - p0."""
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    return T(*((p0 + p1) / 2)) @ d.to_track_quat('Z', 'Y').to_matrix().to_4x4(), d.length


def cord(asset, pts, r, sw, n=6):
    for a_, b_ in zip(pts, pts[1:]):
        m, L = along(a_, b_)
        asset.add(bm_cyl(r, L + r, n), sw, mat=m)


def beam(asset, p0, p1, w, t, sw, bev=0.0):
    m, L = along(p0, p1)
    asset.add(bm_box(w, t, L, bev, 2), sw, mat=m)


def flat(asset, polys, sw, frame, z0=0.0, z1=0.003):
    """Flat decal prisms on a face frame (x right, y up, z out)."""
    for pts in polys:
        asset.add(bm_prism(pts, z0, z1), sw, mat=frame)


def text(asset, s, cap, sw, frame, x=0.0, y=0.0, z=0.003, max_w=None, res=None):
    asset.add(bm_text(s, cap, max_w, res), sw, mat=frame @ T(x, y, z))


def badge(asset, r, frame):
    """Placeholder Gibby badge (no gopher face yet): orange ring, cream disc, Ink G, teal swoosh. frame z = out."""
    d = 0.008
    n = 12 if r < 0.1 else 16                   # small badges: 12 segments (review fix 4)
    asset.add(bm_lathe([(0.8 * r, 0), (r, 0), (r, d), (0.8 * r, d)], n), 'ShuttleOrange', mat=frame)
    asset.add(bm_cyl(0.8 * r, 0.006, n), 'HullCream', mat=frame @ T(0, 0, 0.003))
    text(asset, 'G', 0.9 * r, 'Ink', frame, 0, 0.12 * r, 0.0065)
    asset.add(bm_crescent(0, 0.25 * r, 0.7 * r, 212, 328, 0.12 * r, 8, 0, 0.0005), 'CabinTeal',
              mat=frame @ T(0, 0, 0.006))


# ---------------------------------------------------------------- hats (pivot = centre of the inner rim, front +X)
fed = Asset('SM_Pax_Hat_Fedora', 'Passenger hat: fedora, crown pinched at the front. Pivot at the inner rim centre, front +X. No collision.', nocol=True)
fed.add(bm_cyl(0.19, 0.012, 20, bev=0.005, segs=1), 'WalnutVeneer', mat=M((0, 0, 0.006), scale=(1, 0.9, 1)))
crown = bm_cyl(0.105, 0.13, 10, r2=0.09)
for v in crown.verts:
    if v.co.z > 0 and v.co.x > 0:
        v.co.z -= 0.02 * v.co.x / 0.09            # the front pinch
bmesh.ops.triangulate(crown, faces=[f for f in crown.faces if len(f.verts) > 4])
fed.add(crown, 'WalnutVeneer', (0, 0, 0.065))
fed.add(bm_cyl(0.108, 0.028, 10, r2=0.104), 'Ink', (0, 0, 0.026))

pill = Asset('SM_Pax_Hat_Pillbox', 'Passenger hat: pillbox with a bow, tipped back 15 deg. Pivot at the inner rim centre, front +X. No collision.', nocol=True)
PB = R(0, -15, 0)
pill.add(bm_cyl(0.10, 0.08, 20, bev=0.01, segs=1), 'CabinTeal', mat=PB @ T(0, 0, 0.04))
pill.add(bm_cyl(0.1025, 0.016, 20), 'Starlight', mat=PB @ T(0, 0, 0.018))
for a_ in (28, 52):
    pill.add(bm_sphere(0.025, 10, 6), 'Starlight',
             mat=PB @ T(0.104 * math.cos(math.radians(a_)), 0.104 * math.sin(math.radians(a_)), 0.035))

sun = Asset('SM_Pax_Hat_SunHat', 'Passenger hat: huge drooping sun hat with ribbon tails at the back. Pivot at the inner rim centre, front +X. No collision.', nocol=True)
sun.add(bm_lathe([(0.11, 0.012), (0.21, 0.002), (0.30, -0.018), (0.30, -0.03), (0.11, 0.0)], 24), 'Starlight')
sun.add(bm_lathe([(0, 0.088)] + [(0.11 * math.sin(math.radians(a_)), 0.088 * math.cos(math.radians(a_)))
                                 for a_ in (22.5, 45, 67.5, 90)] + [(0, 0.004)], 16), 'Starlight')
sun.add(bm_cyl(0.113, 0.03, 16, r2=0.105), 'SunsetHaze', (0, 0, 0.019))
for sy in (-1, 1):
    sun.add(bm_box(0.012, 0.03, 0.09), 'SunsetHaze', mat=M((-0.118, sy * 0.025, -0.012), (sy * 12, 0, 0)))

bowl = Asset('SM_Pax_Hat_Bowler', 'Passenger hat: bowler, round dome and rolled brim. Pivot at the inner rim centre, front +X. No collision.', nocol=True)
bowl.add(bm_lathe([(0, 0.12)] + [(0.105 * math.sin(math.radians(a_)), 0.12 * math.cos(math.radians(a_)))
                                 for a_ in (22.5, 45, 67.5, 90)] + [(0, 0.006)], 16), 'Regolith', (0, 0, 0.006))
bowl.add(bm_cyl(0.145, 0.01, 16), 'Regolith', (0, 0, 0.005))
bowl.add(bm_torus(0.141, 0.012, 16, 4), 'Regolith', (0, 0, 0.012))
bowl.add(bm_cyl(0.108, 0.025, 16, r2=0.106), 'Ink', (0, 0, 0.0225))

# ---------------------------------------------------------------- cabin seat (pivot floor centre, passenger faces +X)
BELT_Z = 0.62                                   # lap strap height, tuned against the seated mannequin
BELT_X = 0.02
BACK = T(-0.28, 0, 0.46) @ R(0, -12, 0)         # seat back frame: rear-bottom edge, tilted back 12 deg
LAMP = BACK @ T(0.06, 0, 0.732)                 # belt lamp on top of the back

seat = Asset('SM_Cabin_Seat', 'Molded plastic economy seat (golden seat). Passenger faces +X. Pivot at floor centre. Belt state is the sibling mesh SM_Cabin_Seat_BeltOpen / _BeltBuckled.')
for sy in (-1, 1):
    seat.add(bm_box(0.50, 0.06, 0.04, 0.012, 2), 'PanelSlate', (0, sy * 0.22, 0.02))
    for sx in (-1, 1):
        seat.add(bm_cyl(0.025, 0.33, 10), 'ChromeTrim', (sx * 0.19, sy * 0.22, 0.04 + 0.165))
seat.add(bm_box(0.56, 0.54, 0.11, 0.04, 3), 'CabinTeal', (0, 0, 0.415))
seat.add(bm_box(0.50, 0.48, 0.04, 0.02, 2), 'CabinTeal', (0.01, 0, 0.49))
for y in (-0.12, 0.0, 0.12):                    # 60s upholstery pinstripes
    seat.add(bm_box(0.46, 0.012, 0.004), 'Starlight', (0.01, y, 0.5105))
seat.add(bm_box(0.12, 0.54, 0.74, 0.05, 3), 'CabinTeal', mat=BACK @ T(0.06, 0, 0.37))
seat.add(bm_box(0.13, 0.40, 0.20, 0.02, 2), 'HullCream', mat=BACK @ T(0.068, 0, 0.645))   # antimacassar
for sy in (-1, 1):
    seat.add(bm_box(0.48, 0.06, 0.06, 0.02, 2), 'CabinTeal', (0.02, sy * 0.28, 0.66))
    for px in (-0.12, 0.17):
        seat.add(bm_box(0.04, 0.04, 0.17, 0.01, 1), 'CabinTeal', (px, sy * 0.28, 0.555))
    seat.add(bm_box(0.02, 0.064, 0.064, 0.008, 1), 'ChromeTrim', (0.265, sy * 0.28, 0.66))
LBL = BACK @ T(0, 0, 0.60) @ FACE['-X']         # label plate on the rear of the back
flat(seat, [rrect(0.16, 0.10, 0.02)], 'Ink', LBL, 0.0, 0.004)
flat(seat, [rrect(0.148, 0.088, 0.015)], 'HullCream', LBL, 0.004, 0.007)
badge(seat, 0.08, BACK @ T(0, 0, 0.40) @ FACE['-X'])
seat.socket('SitPoint', (-0.03, 0, 0.47))
seat.socket('Label', mat=BACK @ T(-0.008, 0, 0.60) @ SOCK['-X'])
seat.col((0.70, 0.66, 0.47), (-0.07, 0, 0.235))
seat.col((0.12, 0.54, 0.74), mat=BACK @ T(0.06, 0, 0.37))


LAMP_R, LAMP_LIFT = 0.05, 0.02                  # review fix 1: 1.5x dome, lifted clear of the back's top bevel


def belt_lamp(a, sw):
    a.add(bm_cyl(0.018, LAMP_LIFT + 0.01, 10), 'ChromeTrim', mat=LAMP @ T(0, 0, (LAMP_LIFT + 0.01) / 2 - 0.005))
    a.add(bm_cyl(LAMP_R + 0.007, 0.012, 14), 'ChromeTrim', mat=LAMP @ T(0, 0, LAMP_LIFT + 0.006))
    a.add(bm_lathe([(0, LAMP_R)] + [(LAMP_R * math.sin(math.radians(g)), LAMP_R * math.cos(math.radians(g)))
                                    for g in (30, 60, 90)] + [(0, 0)], 14), sw, mat=LAMP @ T(0, 0, LAMP_LIFT + 0.012))


bo = Asset('SM_Cabin_Seat_BeltOpen', 'Seat belt, open: strap halves hang over the pan edges with Hi-Vis tongues; lamp off. Same pivot as SM_Cabin_Seat. No collision.', nocol=True)
for sy in (-1, 1):
    bo.add(bm_box(0.05, 0.035, 0.008), 'PanelSlate', (-0.06, sy * 0.257, 0.474))
    bo.add(bm_box(0.05, 0.008, 0.18), 'PanelSlate', (-0.06, sy * 0.278, 0.385))
    bo.add(bm_box(0.05, 0.014, 0.07, 0.005, 1), 'HiVisYellow', (-0.06, sy * 0.278, 0.26))
belt_lamp(bo, 'PanelSlate')

bb = Asset('SM_Cabin_Seat_BeltBuckled', 'Seat belt, buckled: lap strap at BELT_Z with a round Go Green buckle; lamp lit Go Green. Same pivot as SM_Cabin_Seat. No collision.', nocol=True)
bb.add(bm_box(0.06, 0.46, 0.01), 'PanelSlate', mat=M((BELT_X, 0, BELT_Z), (0, 20, 0)))
for sy in (-1, 1):
    beam(bb, (-0.07, sy * 0.262, 0.47), (BELT_X - 0.005, sy * 0.225, BELT_Z), 0.05, 0.01, 'PanelSlate')
bb.add(bm_cyl(0.045, 0.012, 16, bev=0.003, segs=1), 'GoGreen', mat=M((BELT_X, 0, BELT_Z), (0, 20, 0)) @ T(0, 0, 0.009))
belt_lamp(bb, 'GoGreen_Glow')

# ---------------------------------------------------------------- bags (pivot bottom centre, UCX = the body box)


def bag_body(a, w, d, h, sw, bev, studs=True):
    """Body from z 0.004 to h - 0.002 (tag lies flush at h); recessed Ink studs fill the 4 mm under it."""
    a.add(bm_box(w, d, h - 0.006, bev, 3), sw, (0, 0, 0.004 + (h - 0.006) / 2))
    if studs:
        for sx in (-1, 1):
            for sy in (-1, 1):
                a.add(bm_cyl(0.018, 0.006, 8), 'Ink', (sx * (w / 2 - bev - 0.03), sy * (d / 2 - bev - 0.03), 0.003))
    a.col((w, d, h), (0, 0, h / 2))


def luggage_tag(a, F, cx, cy, half_d, top, bev, end_x, end_z):
    """Starlight card flush on the top face (in frame F, handle side = local +Y), Ink punch hole, chrome cord over the
    rounded edge down to the handle base, SOCKET_Tag facing up (text runs along the card, up toward the handle)."""
    a.add(bm_box(0.15, 0.08, 0.004, 0.002, 1), 'Starlight', mat=F @ T(cx, cy, top - 0.002))
    hx = cx + 0.058
    a.add(bm_cyl(0.008, 0.002, 10), 'Ink', mat=F @ T(hx, cy, top))
    r = 0.004
    yc, zc = half_d - bev, top - 0.002 - bev
    pts = [(hx, cy, top + r * 0.5)]
    for k, g in enumerate((0, 30, 60, 90)):
        x = hx + (end_x - hx) * (k + 1) / 6
        pts.append((x, yc + (bev + r) * math.sin(math.radians(g)), zc + (bev + r) * math.cos(math.radians(g))))
    pts.append((end_x, half_d + r, end_z))
    cord(a, [tuple(F @ Vector(p)) for p in pts], r, 'ChromeTrim')
    a.socket('Tag', mat=F @ T(cx - 0.015, cy, top + 0.001) @ Matrix(((0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 0), (0, 0, 0, 1))))


co = Asset('SM_Bag_CarryOn', "Gopher Spacelines free flight bag, 0.45 x 0.30 x 0.20 m. Loop handle on +Y. Pivot bottom centre. 6 kg (set on the Blueprint).")
W_, D_, H_ = 0.45, 0.30, 0.20
bag_body(co, W_, D_, H_, 'ShuttleOrange', 0.05)
co.add(bm_prism(rrect(W_ + 0.006, D_ + 0.006, 0.053, 4), 0.07, 0.13), 'HullCream')
for side in (-1, 1):
    badge(co, 0.06, T(0, side * (D_ / 2 + 0.003), 0.10) @ FACE['-Y' if side < 0 else '+Y'])
for px in (-0.10, 0.10):                        # loop handle: an arch of three boxes, 1.5x size
    co.add(bm_box(0.03, 0.07, 0.03, 0.008, 1), 'HiVisYellow', (px, D_ / 2 + 0.035, 0.10))
co.add(bm_box(0.23, 0.03, 0.035, 0.01, 2), 'HiVisYellow', (0, D_ / 2 + 0.055, 0.10))
luggage_tag(co, Matrix.Identity(4), -0.06, 0.05, D_ / 2, H_, 0.05, 0.10, 0.115)

sc_ = Asset('SM_Bag_Suitcase', 'Hard-shell suitcase lying flat, 0.70 x 0.45 x 0.25 m. Bar handle on +Y. Pivot bottom centre. 14 kg (set on the Blueprint).')
W_, D_, H_ = 0.70, 0.45, 0.25
bag_body(sc_, W_, D_, H_, 'CabinTeal', 0.03)
sc_.add(bm_prism(rrect(W_ + 0.006, D_ + 0.006, 0.033, 3), H_ / 2 - 0.015, H_ / 2 + 0.015), 'HullCream')
for px in (-0.09, 0.09):
    sc_.add(bm_box(0.03, 0.05, 0.03, 0.008, 1), 'HiVisYellow', (px, D_ / 2 + 0.025, 0.15))
sc_.add(bm_cyl(0.02, 0.21, 12), 'HiVisYellow', (0, D_ / 2 + 0.05, 0.15), (0, 90, 0))
for px in (-0.21, 0.21):
    sc_.add(bm_box(0.05, 0.012, 0.045, 0.004, 1), 'ChromeTrim', (px, D_ / 2 + 0.005, H_ / 2 + 0.005))
for sx in (-1, 1):
    for sy in (-1, 1):
        sc_.add(bm_cyl(0.03, H_ - 0.05, 8), 'ChromeTrim', (sx * (W_ / 2 - 0.025), sy * (D_ / 2 - 0.025), 0.004 + (H_ - 0.006) / 2))
luggage_tag(sc_, Matrix.Identity(4), -0.12, 0.13, D_ / 2, H_, 0.03, 0.09, 0.165)

tr_ = Asset('SM_Bag_Trunk', 'Steamer trunk with a flat lid (stacks), 0.90 x 0.55 x 0.50 m. Hi-Vis bar handles on +/-X, hasp on +Y. Pivot bottom centre. 25 kg (set on the Blueprint).')
W_, D_, H_ = 0.90, 0.55, 0.50
bag_body(tr_, W_, D_, H_, 'WalnutVeneer', 0.02, studs=False)
for bz in (0.16, 0.36):
    tr_.add(bm_prism(rrect(W_ + 0.008, D_ + 0.008, 0.024, 2), bz - 0.025, bz + 0.025), 'PanelSlate')
for sx in (-1, 1):                              # chrome corner caps; the bottom four are the feet
    for sy in (-1, 1):
        for cz in (0.04, H_ - 0.04):
            tr_.add(bm_box(0.08, 0.08, 0.08, 0.01, 1), 'ChromeTrim', (sx * (W_ / 2 - 0.037), sy * (D_ / 2 - 0.037), cz))
tr_.add(bm_box(0.08, 0.012, 0.11, 0.006, 1), 'ChromeTrim', (0, D_ / 2 + 0.004, H_ - 0.075))   # hasp
tr_.add(bm_torus(0.02, 0.006, 10, 4), 'ChromeTrim', (0, D_ / 2 + 0.012, H_ - 0.13), (90, 0, 0))
for side in (-1, 1):                            # crate-style Hi-Vis bar handles
    for py in (-0.12, 0.12):
        tr_.add(bm_box(0.06, 0.04, 0.04, 0.01, 1), 'HiVisYellow', (side * (W_ / 2 + 0.03), py, 0.30))
    tr_.add(bm_cyl(0.022, 0.29, 12), 'HiVisYellow', (side * (W_ / 2 + 0.06), 0, 0.30), (90, 0, 0))
# tag near the +X handle: build in a frame whose +Y is world +X
luggage_tag(tr_, R(0, 0, -90), 0.0, 0.30, W_ / 2, H_, 0.02, -0.12, 0.32)

# ---------------------------------------------------------------- gate (faces -Y, pivot floor centre)
brd = Asset('SM_Gate_DepartureBoard', 'Departure board: three rows of 14 blank flip cards; row text is a TextRender on SOCKET_Row1..3. Face is -Y. Pivot at floor centre.')
FZ = 2.5
brd.add(bm_box(3.0, 0.25, 1.3, 0.03, 2), 'Ink', (0, 0, FZ))
for dz in (-1, 1):
    brd.add(bm_box(3.16, 0.3, 0.08, 0.02, 2), 'ShuttleOrange', (0, 0, FZ + dz * 0.69))
for dx in (-1, 1):
    brd.add(bm_box(0.08, 0.3, 1.46, 0.02, 2), 'ShuttleOrange', (dx * 1.54, 0, FZ))
brd.add(bm_box(2.6, 0.32, 0.3, 0.03, 2), 'HullCream', (0, 0, 3.25))
HF = T(0, -0.16, 3.25) @ FACE['-Y']
text(brd, 'DEPARTURES', 0.16, 'Ink', HF, 0.12, 0.0)
badge(brd, 0.12, HF @ T(-1.12, 0, 0))
for ri, rz in enumerate((2.9, 2.5, 2.1)):
    for i in range(14):
        brd.add(bm_box(0.18, 0.02, 0.28), 'Starlight', (-1.325 + 0.09 + 0.19 * i, -0.135, rz))
    brd.add(bm_box(2.66, 0.024, 0.012), 'Ink', (0, -0.137, rz))          # the flip split line
    brd.socket(f'Row{ri + 1}', (-1.30, -0.15, rz), mat=T(-1.30, -0.15, rz) @ SOCK['-Y'])
for dx in (-1, 1):
    brd.add(bm_cyl(0.05, 1.79, 12), 'ChromeTrim', (dx * 1.0, 0, 0.895))
    brd.add(bm_box(0.4, 0.4, 0.06, 0.02, 2), 'PanelSlate', (dx * 1.0, 0, 0.03))
    brd.col((0.12, 0.12, 1.79), (dx * 1.0, 0, 0.895))
brd.col((3.2, 0.32, 1.65), (0, 0, 1.765 + 0.825))

mat_ = Asset('SM_Gate_BagDropMat', 'BAG DROP floor mat, 2.8 x 1.0 m: where bags wait (not a goal colour). Text reads from -Y. Pivot at floor centre.')
mat_.add(bm_box(2.8, 1.0, 0.02, 0.005, 1), 'CabinTeal', (0, 0, 0.01))
for sy in (-1, 1):
    mat_.add(bm_box(2.76, 0.06, 0.004), 'HullCream', (0, sy * 0.46, 0.0205))
for sx in (-1, 1):
    mat_.add(bm_box(0.06, 0.86, 0.004), 'HullCream', (sx * 1.36, 0, 0.0205))
MT = T(0, 0, 0.02)
text(mat_, 'BAG DROP', 0.16, 'HullCream', MT, 0, -0.23)
text(mat_, 'YOUR LUGGAGE IS IN SAFE HANDS. OURS.', 0.045, 'HullCream', MT, 0, -0.355)
for bx in (-0.47, 0.47):
    flat(mat_, boomerang(bx, 0.17, 0.32), 'HullCream', MT)
mat_.col((2.8, 1.0, 0.02), (0, 0, 0.01))

gs = Asset('SM_Gate_Sign', 'GATE 1 - GOPHER SPACELINES Googie sign on two legs, same on both faces, starburst lamp at the right end. Pivot at floor centre.')
BZ = 2.6
gs.add(bm_box(2.4, 0.12, 0.8, 0.06, 3), 'ShuttleOrange', (0, 0, BZ))
for F in (T(0, -0.06, BZ) @ FACE['-Y'], T(0, 0.06, BZ) @ FACE['+Y']):
    badge(gs, 0.3, F @ T(-0.80, 0, 0))
    text(gs, 'GATE 1', 0.30, 'HullCream', F, 0.25, 0.15)
    text(gs, 'GOPHER SPACELINES', 0.10, 'HullCream', F, 0.25, -0.10)
    if F[1][3] < 0:     # the joke sub-line on the queue (-Y) face only
        text(gs, 'NOW DEPARTING EARTH. EVENTUALLY.', 0.04, 'HullCream', F, 0.25, -0.20)
    gs.add(bm_crescent(0.25, 3.7, 4.0, 259, 281, 0.035, 12), 'CabinTeal', mat=F)
FIN = T(0, 0, 3.0) @ R(90, 0, 0)               # boomerang fin on top, flat in XZ
for pts in ([(-0.62, -0.02), (-0.32, -0.02), (0.08, 0.36), (-0.08, 0.40)],
            [(-0.08, 0.40), (0.08, 0.36), (0.55, 0.20), (0.50, 0.24)]):
    gs.add(bm_prism(pts, -0.02, 0.02), 'HullCream', mat=FIN)
gs.add(bm_cyl(0.02, 0.45, 8), 'ChromeTrim', (0.95, 0, 3.2))
SB = T(0.95, 0, 3.45) @ R(90, 0, 0)
gs.add(bm_sphere(0.07, 12, 6), 'Starlight_Glow', mat=SB)
for pts in starburst(0.05, 0.165, 8, 0.03, 0.04, 22.5):      # review fix 2: shorter, tips 2x wider and flat (paddle rays)
    gs.add(bm_prism(pts, -0.015, 0.015), 'Starlight_Glow', mat=SB)
for dx in (-1, 1):
    gs.add(bm_cyl(0.05, 2.22, 12), 'ChromeTrim', (dx * 0.9, 0, 1.11))
    gs.add(bm_box(0.35, 0.35, 0.06, 0.02, 2), 'PanelSlate', (dx * 0.9, 0, 0.03))
    gs.col((0.1, 0.1, 2.22), (dx * 0.9, 0, 1.11))
gs.col((2.4, 0.12, 0.8), (0, 0, BZ))

pst = Asset('SM_Gate_GibbyPoster', 'Gibby sandwich-board poster on a walnut A-frame, card tilted back 10 deg (a dawdle point). Face is -Y. Pivot at floor centre.')
FC = T(0, 0, 0.55) @ R(-10, 0, 0)               # card frame: bottom edge centre, tilted back
pst.add(bm_box(0.8, 0.03, 1.2, 0.008, 1), 'HullCream', mat=FC @ T(0, 0, 0.6))
PF = FC @ T(0, -0.015, 0.6) @ FACE['-Y']        # face frame, card centre
flat(pst, [rect(-0.392, 0.40, 0.392, 0.592)], 'ShuttleOrange', PF)
text(pst, 'GO-PHER', 0.06, 'HullCream', PF, 0, 0.535, 0.006)
text(pst, 'THE STARS!', 0.06, 'HullCream', PF, 0, 0.445, 0.006)
flat(pst, starburst(0.17, 0.33, 8, 0.05, 0.03, 22.5), 'Starlight', PF @ T(-0.06, 0.06, 0))
badge(pst, 0.22, PF @ T(-0.06, 0.06, 0.003))
RK = PF @ T(0.30, 0.10, 0) @ R(0, 0, 10)        # rocket silhouette swooshing up the right edge
flat(pst, [[(-0.03, -0.12), (0.03, -0.12), (0.03, 0.08), (0.02, 0.125), (0, 0.15), (-0.02, 0.125), (-0.03, 0.08)],
           [(-0.03, -0.05), (-0.065, -0.15), (-0.03, -0.12)], [(0.03, -0.05), (0.03, -0.12), (0.065, -0.15)],
           rect(-0.006, -0.16, 0.006, -0.10)], 'CabinTeal', RK)
pst.add(bm_crescent(0.75, -0.05, 0.62, 150, 205, 0.03, 10), 'CabinTeal', mat=PF)
text(pst, 'LEGROOM SOLD SEPARATELY.', 0.025, 'Ink', PF, 0, -0.42)
text(pst, 'GOPHER SPACELINES', 0.05, 'Ink', PF, 0, -0.52, max_w=0.74)
tape = rot2(rect(-0.14, -0.05, 0.14, 0.05), 45, -0.37, 0.57)
tape = clip(clip(tape, -1, 0, 0.4), 0, 1, 0.6)
flat(pst, [tape], 'Regolith', PF, 0.006, 0.009)
for sx in (-1, 1):                              # A-frame: two front legs, one back leg
    pst.add(bm_box(0.04, 0.03, 1.80, 0.008, 1), 'WalnutVeneer', mat=FC @ T(sx * 0.43, 0.02, 0.335))
top_back = FC @ Vector((0, 0.035, 1.15))
beam(pst, tuple(top_back), (0, 0.72, 0.0), 0.05, 0.03, 'WalnutVeneer', 0.008)
pst.add(bm_cyl(0.012, 0.9, 8), 'ChromeTrim', mat=FC @ T(0, 0.035, 1.15) @ R(0, 90, 0))   # hinge bar
pst.col((0.8, 0.03, 1.2), mat=FC @ T(0, 0, 0.6))
pst.col((0.9, 0.85, 0.5), (0, 0.33, 0.25))

# ---------------------------------------------------------------- cabin luggage rack, seat belt sign
rf = Asset('SM_Cabin_LuggageRack_Floor', 'LUGGAGE drop zone floor plate, 2.0 x 1.5 m: Signal Blue border and diamond (an objective). Aisle side is -Y. Pivot at floor centre.')
rf.add(bm_box(2.0, 1.5, 0.015, 0.004, 1), 'HullCream', (0, 0, 0.0075))
for sy in (-1, 1):
    rf.add(bm_box(1.90, 0.06, 0.004), 'SignalBlue', (0, sy * 0.67, 0.0155))
for sx in (-1, 1):
    rf.add(bm_box(0.06, 1.28, 0.004), 'SignalBlue', (sx * 0.92, 0, 0.0155))
flat(rf, [ngon(0.15, 4)], 'SignalBlue', T(0, 0, 0.015), 0.0, 0.0025)
text(rf, 'LUGGAGE', 0.16, 'Ink', T(0, 0, 0.015), 0, -0.48)
rf.col((2.0, 1.5, 0.015), (0, 0, 0.0075))

rk = Asset('SM_Cabin_LuggageRack_Frame', 'Chrome luggage rack frame, 2.0 x 1.5 x 2.0 m, open on the aisle side (-Y), hanging LUGGAGE sign. Pivot at floor centre.')
PX, PY = 0.97, 0.72
for sx in (-1, 1):
    for sy in (-1, 1):
        rk.add(bm_cyl(0.03, 2.0, 12), 'ChromeTrim', (sx * PX, sy * PY, 1.0))
        rk.add(bm_box(0.12, 0.12, 0.012, 0.004, 1), 'PanelSlate', (sx * PX, sy * PY, 0.006))
        rk.col((0.06, 0.06, 2.0), (sx * PX, sy * PY, 1.0))
for sy in (-1, 1):
    rk.add(bm_cyl(0.025, 2 * PX, 12), 'ChromeTrim', (0, sy * PY, 1.975), (0, 90, 0))
for sx in (-1, 1):
    rk.add(bm_cyl(0.025, 2 * PY, 12), 'ChromeTrim', (sx * PX, 0, 1.975), (90, 0, 0))
    rk.add(bm_cyl(0.025, 2 * PY, 12), 'ChromeTrim', (sx * PX, 0, 0.9), (90, 0, 0))
    rk.col((0.05, 2 * PY, 0.05), (sx * PX, 0, 0.9))
rk.add(bm_cyl(0.025, 2 * PX, 12), 'ChromeTrim', (0, PY, 0.9), (0, 90, 0))
rk.col((2 * PX, 0.05, 0.05), (0, PY, 0.9))
SZ = 1.80
rk.add(bm_box(0.8, 0.03, 0.25, 0.01, 1), 'HullCream', (0, -PY, SZ))
for hx in (-0.3, 0.3):
    rk.add(bm_cyl(0.006, 0.07, 6), 'ChromeTrim', (hx, -PY, SZ + 0.155))
for F in (T(0, -PY - 0.015, SZ) @ FACE['-Y'], T(0, -PY + 0.015, SZ) @ FACE['+Y']):
    flat(rk, [rrect(0.10, 0.07, 0.012, 2, -0.31, -0.015), rrect(0.045, 0.025, 0.008, 2, -0.31, 0.03)], 'Ink', F)
    text(rk, 'LUGGAGE', 0.08, 'Ink', F, 0.02, 0.0, max_w=0.52)
    flat(rk, [ngon(0.045, 4, 0.335, 0.0)], 'SignalBlue', F)

hs = Asset('SM_Cabin_SeatBeltSign', 'FASTEN SEAT BELTS sign housing with chrome bezel. Face (-Y) is the sibling mesh _FaceOn / _FaceOff. Pivot at the centre of the back (mounting) face.')
hs.add(bm_box(1.0, 0.10, 0.30, 0.03, 2), 'PanelSlate', (0, -0.05, 0))
for dz in (-1, 1):
    hs.add(bm_box(0.96, 0.012, 0.02, 0.004, 1), 'ChromeTrim', (0, -0.104, dz * 0.12))
for dx in (-1, 1):
    hs.add(bm_box(0.02, 0.012, 0.26, 0.004, 1), 'ChromeTrim', (dx * 0.47, -0.104, 0))
hs.col((1.0, 0.10, 0.30), (0, -0.05, 0))


def belt_sign_face(name, on):
    a = Asset(name, f'FASTEN SEAT BELTS face, {"lit (Starlight glow, Ink text)" if on else "off (Panel Slate, Station Panel text)"}. Same pivot as SM_Cabin_SeatBeltSign. No collision.', nocol=True)
    plate, ink = ('Starlight_Glow', 'Ink') if on else ('PanelSlate', 'StationPanel')
    a.add(bm_box(0.92, 0.005, 0.22), plate, (0, -0.1025, 0))
    F = T(0, -0.105, 0) @ FACE['-Y']
    for lx in (-0.42, 0.42):
        a.add(bm_cyl(0.034, 0.006, 16), plate, mat=F @ T(lx, 0, 0.003))
        a.add(bm_lathe([(0.034, 0), (0.04, 0), (0.04, 0.006), (0.034, 0.006)], 16), ink, mat=F @ T(lx, 0, 0))
    flat(a, [poly_beam((-0.36, 0.085), (-0.29, -0.03), 0.03), poly_beam((-0.20, 0.085), (-0.27, -0.03), 0.03),
             ngon(0.042, 14, -0.28, -0.045)], ink, F)
    text(a, 'FASTEN', 0.07, ink, F, 0.10, 0.05)
    text(a, 'SEAT BELTS', 0.07, ink, F, 0.10, -0.05, max_w=0.54)


belt_sign_face('SM_Cabin_SeatBeltSign_FaceOn', True)
belt_sign_face('SM_Cabin_SeatBeltSign_FaceOff', False)

# ================================================================ 7. PASSENGER MOODS
# Brief: Docs/Art/PassengerMoods_Brief.md (milestone 4, stage 12). The mood faces and want bubbles are textures from
# build_mood_icons.py (Pillow); this section is the meshes only.
SECTION = 'PassengerMoods'


def bm_lathe_open(prof, n=12):
    """Revolve an open (r, z) polyline around Z (no closing segment, so no hidden caps). r == 0 points are poles."""
    bm = bmesh.new()
    rings = []
    for r, z in prof:
        rings.append([bm.verts.new((0, 0, z))] if r < 1e-6 else
                     [bm.verts.new((r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), z)) for k in range(n)])
    for A, B in zip(rings, rings[1:]):
        for k in range(n):
            k2 = (k + 1) % n
            if len(A) == 1:
                bm.faces.new((A[0], B[k], B[k2]))
            elif len(B) == 1:
                bm.faces.new((A[k], A[k2], B[0]))
            else:
                bm.faces.new((A[k], A[k2], B[k2], B[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_disc(r, n=12):
    """One flat n-gon facing +Z."""
    bm = bmesh.new()
    bm.faces.new([bm.verts.new((r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), 0)) for k in range(n)])
    return bm


def bm_octa(hx, hy, hz):
    """Squashed octahedron (a diamond from every side), half extents hx, hy, hz, centred on the origin."""
    bm = bmesh.new()
    px, nx = bm.verts.new((hx, 0, 0)), bm.verts.new((-hx, 0, 0))
    py, ny = bm.verts.new((0, hy, 0)), bm.verts.new((0, -hy, 0))
    pz, nz = bm.verts.new((0, 0, hz)), bm.verts.new((0, 0, -hz))
    for a_, b_ in ((px, py), (py, nx), (nx, ny), (ny, px)):
        bm.faces.new((a_, b_, pz))
        bm.faces.new((b_, a_, nz))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


# YZ profile (local x -> world Y, local y -> world Z) extruded along world X
YZ_X = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))

# ---------------------------------------------------------------- Gibby Fizz dispenser (pivot floor centre, front -Y)
fz = Asset('SM_Galley_FizzDispenser', 'Gibby Fizz soda fountain on a walnut cabinet, 0.74 x 0.54 x 1.35 m. Front -Y, back against the wall at +Y. Pivot at floor centre. The whole actor is the Use target; the Hi-Vis paddle is the cue. SOCKET_Use on the paddle, SOCKET_CupSpawn on the drip tray.')
fz.add(bm_box(0.66, 0.46, 0.08, 0.01, 1), 'PanelSlate', (0, 0, 0.04))                  # plinth
fz.add(bm_box(0.70, 0.50, 0.82, 0.02, 1), 'WalnutVeneer', (0, 0, 0.49))                # cabinet 0.08..0.90
for sx in (-1, 1):                                                                      # doors, 1 cm proud, 1 cm gap
    fz.add(bm_box(0.32, 0.01, 0.70, 0.004, 1), 'WalnutVeneer', (sx * 0.165, -0.255, 0.49))
    fz.add(bm_cyl(0.02, 0.016, 8), 'ChromeTrim', (sx * 0.035, -0.266, 0.62), (90, 0, 0))
fz.add(bm_box(0.74, 0.54, 0.04, 0.015, 1), 'HullCream', (0, 0, 0.92))                  # counter, top at 0.94
fz.add(bm_box(0.746, 0.008, 0.02), 'ChromeTrim', (0, -0.272, 0.92))                     # chrome edge strip
for sx in (-1, 1):
    fz.add(bm_box(0.008, 0.546, 0.02), 'ChromeTrim', (sx * 0.372, 0, 0.92))
BODY_Y, BODY_F = 0.10, -0.05                                                            # body centre y, front face y
fz.add(bm_box(0.44, 0.30, 0.31, 0.04, 2), 'HullCream', (0, BODY_Y, 1.095))             # fountain body 0.94..1.25
fz.add(bm_prism([(0.15 * math.cos(math.pi * k / 16), 0.10 * math.sin(math.pi * k / 16)) for k in range(17)], -0.22, 0.22),
       'ShuttleOrange', mat=T(0, BODY_Y, 1.25) @ YZ_X)                                 # dome cap, top at 1.35
fz.add(bm_box(0.40, 0.005, 0.09), 'ShuttleOrange', (0, BODY_F - 0.0025, 1.19))          # header plate, top at 1.235
HDR = T(0, BODY_F - 0.005, 1.19) @ FACE['-Y']
text(fz, 'GIBBY FIZZ', 0.05, 'HullCream', HDR, 0, 0, 0.0005, max_w=0.36)
th_ = math.radians(55)                                                                  # badge on the dome front, left
bdg = T(-0.12, BODY_Y - 0.15 * math.sin(th_), 1.25 + 0.10 * math.cos(th_))
badge(fz, 0.06, bdg @ R(-math.degrees(math.atan2(math.cos(th_) / 0.10, math.sin(th_) / 0.15)), 0, 0) @ FACE['-Y'] @ T(0, 0, 0.002))
PH = T(-0.10, BODY_F, 1.06) @ FACE['-Y']                                                # porthole: the promised fizz
fz.add(bm_lathe([(0.066, 0), (0.08, 0), (0.08, 0.012), (0.066, 0.012)], 16), 'ChromeTrim', mat=PH)
fz.add(bm_disc(0.067, 12), 'ShuttleOrange', mat=PH @ T(0, 0, 0.006))
for bx, by, br in ((-0.025, -0.03, 0.015), (0.02, -0.015, 0.011), (-0.005, 0.015, 0.009), (0.03, 0.03, 0.008), (-0.035, 0.025, 0.010)):
    fz.add(bm_disc(br, 6), 'Starlight', mat=PH @ T(bx, by, 0.0068))
fz.add(bm_box(0.19, 0.004, 0.18), 'PanelSlate', (0.10, BODY_F - 0.002, 1.05))          # recess plate 0.96..1.14
fz.add(bm_cyl(0.012, 0.10, 8), 'ChromeTrim', (0.10, BODY_F - 0.05, 1.12), (90, 0, 0))  # nozzle arm
fz.add(bm_cyl(0.015, 0.05, 8), 'ChromeTrim', (0.10, -0.15, 1.095))                      # nozzle, pointing down, tip 1.07
PAD = T(0.10, -0.085, 1.125) @ R(-10, 0, 0)                                             # paddle hinge, bottom swings out
fz.add(bm_box(0.12, 0.03, 0.14, 0.012, 1), 'HiVisYellow', mat=PAD @ T(0, 0, -0.07))
fz.socket('Use', mat=PAD @ T(0, -0.015, -0.07) @ SOCK['-Y'])
fz.add(bm_box(0.24, 0.14, 0.02, 0.004, 1), 'ChromeTrim', (0.10, -0.15, 0.95))           # drip tray
for sy in (-0.045, -0.015, 0.015, 0.045):
    fz.add(bm_box(0.20, 0.01, 0.002), 'Ink', (0.10, -0.15 + sy, 0.9605))
fz.socket('CupSpawn', (0.10, -0.15, 0.96))
TUBE = (0.30, 0.0)                                                                      # cup stack on the +X side
fz.add(bm_lathe([(0.049, 0), (0.055, 0), (0.055, 0.32), (0, 0.32), (0, 0.31), (0.049, 0.31)], 10), 'ChromeTrim',
       (TUBE[0], TUBE[1], 1.00))
fz.add(bm_box(0.03, 0.03, 0.02), 'ChromeTrim', (0.2325, TUBE[1], 1.20))                 # bracket to the body
fz.add(bm_lathe_open([(0.0405, 0.962), (0.0385, 0.975)], 10), 'Starlight', (TUBE[0], TUBE[1], 0))   # bottom cup, upside down
fz.add(bm_lathe_open([(0.0390, 0.975), (0.0375, 0.995)], 10), 'HiVisYellow', (TUBE[0], TUBE[1], 0))
fz.add(bm_lathe_open([(0.0375, 0.995), (0.0360, 1.02)], 10), 'Starlight', (TUBE[0], TUBE[1], 0))
fz.add(bm_torus(0.039, 0.003, 10, 3), 'Starlight', (TUBE[0], TUBE[1], 0.962))
# the cut corners: a taped card on the left door, a taped-over coin slot on the body's left side
CRD = T(-0.165, -0.26, 0.72) @ FACE['-Y']
flat(fz, [rrect(0.24, 0.11, 0.008, 2)], 'HullCream', CRD, 0, 0.002)
text(fz, 'FREE REFRESHMENT*', 0.016, 'Ink', CRD, 0, 0.022, 0.0025, max_w=0.21)
text(fz, '*ONE PER PASSENGER PER LIFETIME', 0.016, 'Ink', CRD, 0, -0.022, 0.0025, max_w=0.21)
for cx_, rot_ in ((-0.11, 35), (0.11, -35)):
    flat(fz, [rot2(rect(-0.035, -0.009, 0.035, 0.009), rot_, cx_, 0.05)], 'Regolith', CRD, 0.002, 0.003)
CS = T(-0.22, BODY_Y, 1.08) @ FACE['-X']
fz.add(bm_disc(0.03, 10), 'ChromeTrim', mat=CS @ T(0, 0, 0.003))
flat(fz, [rect(-0.02, -0.004, 0.02, 0.004)], 'Ink', CS, 0.004, 0.005)
for rot_ in (40, -40):
    flat(fz, [rot2(rect(-0.045, -0.008, 0.045, 0.008), rot_)], 'Regolith', CS, 0.005, 0.0065)
fz.col((0.74, 0.54, 0.98), (0, 0, 0.49))                                                 # cabinet + counter
fz.col((0.44, 0.30, 0.41), (0, BODY_Y, 1.145))                                           # fountain body + dome
fz.col((0.11, 0.11, 0.36), (TUBE[0], TUBE[1], 1.14))                                     # cup tube

# ---------------------------------------------------------------- paper cup (physics prop, pivot bottom centre)
cup = Asset('SM_Galley_Cup', 'Gibby Fizz paper cup, 0.08 m tall: Starlight body, Hi-Vis grab band, orange fizz that stays put when it tumbles. Pivot bottom centre, +Z up. 0.3 kg (set on the Blueprint). UCX: 8-sided frustum hull, so it rolls.')
cup.add(bm_lathe_open([(0, 0), (0.030, 0), (0.040, 0.078), (0.037, 0.078), (0.0362, 0.069)], 12), 'Starlight')
cup.add(bm_lathe_open([(0.0348, 0.03), (0.0374, 0.05)], 12), 'HiVisYellow')              # grab band, 1 mm proud
cup.add(bm_torus(0.0385, 0.003, 12, 3), 'Starlight', (0, 0, 0.079))                      # rolled rim
cup.add(bm_disc(0.0362, 12), 'ShuttleOrange', (0, 0, 0.0695))                            # fizz, 1 cm below the rim
for k in range(3):                                                                      # three bubble bumps
    a_ = math.radians(40 + 120 * k)
    b_ = bmesh.new()
    base = [b_.verts.new((0.004 * math.cos(math.radians(120 * j)), 0.004 * math.sin(math.radians(120 * j)), 0)) for j in range(3)]
    tip = b_.verts.new((0, 0, 0.003))
    for j in range(3):
        b_.faces.new((base[j], base[(j + 1) % 3], tip))
    cup.add(b_, 'Starlight', (0.018 * math.cos(a_), 0.018 * math.sin(a_), 0.0697))
cup.col_hull([(r_ * math.cos(math.pi * k / 4), r_ * math.sin(math.pi * k / 4), z_)
              for r_, z_ in ((0.030, 0.0), (0.040, 0.08)) for k in range(8)])

# ---------------------------------------------------------------- call-button lamp (same pivot as SM_Cabin_Seat)
CALL_X, CALL_Z = -0.49, 1.50        # stalk line (4 cm gap behind the belt lamp's chrome ring) and lens centre
CALL_MOUNT = BACK @ Vector((-0.005, 0, 0.64))                                          # on the rear face of the back


def call_lamp(name, sw, state):
    a = Asset(name, f'Call-button lamp, {state}: chrome reading-lamp stalk from the rear of the seat back, diamond lens at z {CALL_Z} m. Same pivot as SM_Cabin_Seat (add at zero offset). No collision.', nocol=True)
    a.add(bm_box(0.012, 0.06, 0.05, 0.004, 1), 'ChromeTrim', mat=BACK @ T(-0.006, 0, 0.64))   # mounting plate
    m, L = along(tuple(CALL_MOUNT), (CALL_X - 0.012, 0, CALL_MOUNT.z))
    a.add(bm_cyl(0.012, L, 8), 'ChromeTrim', mat=m)                                       # arm back to the stalk
    m, L = along((CALL_X, 0, CALL_MOUNT.z - 0.012), (CALL_X, 0, CALL_Z - 0.09))
    a.add(bm_cyl(0.012, L, 8), 'ChromeTrim', mat=m)                                       # stalk
    a.add(bm_cyl(0.03, 0.03, 10), 'PanelSlate', (CALL_X, 0, CALL_Z - 0.075))              # collar
    a.add(bm_octa(0.04, 0.06, 0.06), sw, (CALL_X, 0, CALL_Z))                            # lens: 0.08 deep x 0.12 x 0.12
    return a


call_lamp('SM_Cabin_Seat_CallLampOff', 'PanelSlate', 'off (Panel Slate lens)')
call_lamp('SM_Cabin_Seat_CallLampOn', 'SignalBlue_Glow', 'on (Signal Blue glow lens)')

# ---------------------------------------------------------------- cockpit SEAT BELTS switch plate and repeater lens
# Frame as the toggle: pivot = plate back centre, +Z out of the panel, +X = up the slope = ON. Text reads with +X up.
bp = Asset('SM_Ctrl_SeatBeltPlate', 'SEAT BELTS label plate for the existing toggle (SM_Ctrl_Toggle_Base at SOCKET_Toggle, arm +X = ON) with the repeater-lens bezel (SOCKET_RepeaterLens). Pivot at the plate back centre, +Z out of the panel. No collision (the console UCX covers it).', nocol=True)
bp.add(bm_prism(rrect(0.24, 0.16, 0.006, 2), 0, 0.004), 'Ink')                          # 4 mm Ink border
bp.add(bm_prism(rrect(0.232, 0.152, 0.004, 2), 0.004, 0.006), 'HullCream')
PLT = T(0, 0, 0.006) @ R(0, 0, -90)                                                     # text frame: x = -Y, up = +X
text(bp, 'SEAT BELTS', 0.018, 'Ink', PLT, 0.023, 0.095, 0.0005, max_w=0.096)
flat(bp, [rect(-0.072, 0.092, -0.0615, 0.098), rect(-0.0495, 0.092, -0.039, 0.098)], 'Ink', PLT, 0, 0.0008)   # belt icon
flat(bp, [ngon(0.0085, 10, -0.0555, 0.095)], 'Ink', PLT, 0, 0.0008)                       # round buckle
# ON / OFF beside the arm's throw line on the reader's right (world y -0.056), so the thrown arm never covers them
text(bp, 'ON', 0.016, 'Ink', PLT, 0.056, 0.058, 0.0005, res=3)          # res 1 turns a small O into a diamond
text(bp, 'OFF', 0.016, 'Ink', PLT, 0.056, -0.058, 0.0005, max_w=0.036, res=3)
LENS_AT = (0.058, 0.055, 0.006)
bp.add(bm_lathe_open([(0.018, 0), (0.018, 0.002), (0.014, 0.002)], 12), 'Ink', LENS_AT)   # repeater bezel
bp.socket('Toggle', (0, 0, 0.006))
bp.socket('RepeaterLens', LENS_AT)

for nm, sw, st in (('SM_Ctrl_IndicatorLens_Off', 'PanelSlate', 'off (Panel Slate)'),
                   ('SM_Ctrl_IndicatorLens_On', 'Starlight_Glow', 'lit (Starlight glow, as the lit seat belt sign)')):
    ln = Asset(nm, f'Generic cockpit repeater lens, {st}: dome r 0.014 m. Pivot at its base centre, +Z out of the panel. No collision.', nocol=True)
    ln.add(bm_lathe_open([(0, 0.014), (0.014 * math.sin(math.radians(45)), 0.014 * math.cos(math.radians(45))), (0.014, 0)], 12), sw)

# ================================================================ 8. FLIGHT DECK
# Brief: Docs/Art/FlightDeck_Brief.md (milestone 4F, stage F1). Deck frame = SM_FlightDeck_Console's pivot (floor
# centre of its footprint): +X toward the nose (the pilot faces +X), +Y = the pilot's left, +Z up. The brief is in cm,
# this script in metres. Panel frames (sockets on the console's slope and hood face, like SM_Ctrl_SeatBeltPlate):
# +Z out of the panel toward the pilot, +X up the panel, +Y = the pilot's left.
SECTION = 'FlightDeck'
BOOL_SOLVERS = [i.identifier for i in bpy.types.BooleanModifier.bl_rna.properties['solver'].enum_items]


def bm_uv(bm, sw):
    """Give every loop the swatch's UV without merge() (boolean operands must stay manifold)."""
    uvl = bm.loops.layers.uv.verify()
    cu = cell_uv(sw)
    for f in bm.faces:
        for l in f.loops:
            l[uvl].uv = cu
    return bm


def bm_xf(bm, mat):
    bmesh.ops.transform(bm, matrix=mat, verts=bm.verts)
    return bm


def bm_profile_y(pts, y0, y1, tri=True):
    """Closed (x, z) profile, convex or not, extruded along Y from y0 to y1. tri: ear-clip the caps."""
    bm = bmesh.new()
    a = [bm.verts.new((x, y0, z)) for x, z in pts]
    b = [bm.verts.new((x, y1, z)) for x, z in pts]
    caps = [bm.faces.new(a), bm.faces.new(b)]
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    if tri:
        bmesh.ops.triangulate(bm, faces=caps, quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_flat_polys(polys, z=0.0):
    """One single-sided face per 2D polygon, all facing +Z (decals on glass, flat cards, ticks)."""
    bm = bmesh.new()
    for pts in polys:
        bm.faces.new([bm.verts.new((x, y, z)) for x, y in pts])
    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0:
            f.normal_flip()
    bm.normal_update()
    return bm


def bm_outward(bm, centre=(0, 0, 0)):
    """Point every face away from centre (open lathes, whose recalc can pick either side)."""
    c = Vector(centre)
    bm.normal_update()
    for f in bm.faces:
        if f.normal.dot(f.calc_center_median() - c) < 0:
            f.normal_flip()
    bm.normal_update()
    return bm


def bm_capsule(r, L, n=12):
    """Capsule along Z, total length L including the hemispherical ends, centred on the origin."""
    h = L / 2 - r
    prof = ([(0, h + r)] + [(r * math.sin(math.radians(g)), h + r * math.cos(math.radians(g))) for g in (30, 60)]
            + [(r, h), (r, -h)] + [(r * math.sin(math.radians(g)), -h - r * math.cos(math.radians(g))) for g in (60, 30)]
            + [(0, -h - r)])
    return bm_lathe(prof, n)


def bm_sweep_yz(path, half_a, half_b, n=8):
    """Tube along a (y, z) polyline in the x = 0 plane, elliptical section: half_a along X, half_b in the plane."""
    bm = bmesh.new()
    rings = []
    for i, p in enumerate(path):
        t = (Vector(path[min(i + 1, len(path) - 1)]) - Vector(path[max(i - 1, 0)])).normalized()
        nb = Vector((-t.y, t.x))
        rings.append([bm.verts.new((half_a * math.cos(2 * math.pi * k / n),
                                    p[0] + half_b * math.sin(2 * math.pi * k / n) * nb.x,
                                    p[1] + half_b * math.sin(2 * math.pi * k / n) * nb.y)) for k in range(n)])
    for A, B in zip(rings, rings[1:]):
        for k in range(n):
            bm.faces.new((A[k], A[(k + 1) % n], B[(k + 1) % n], B[k]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bool_cut(base, cutters):
    """Boolean DIFFERENCE (exact solver) of cutter bmeshes from base. Faces keep their operand's UVs, so a cutter given
    an Ink UV lines its hole in Ink. Consumes the inputs; returns a triangulated bmesh."""
    tmp = []

    def to_obj(b, nm):
        me = bpy.data.meshes.new(nm)
        b.to_mesh(me)
        b.free()
        o = bpy.data.objects.new(nm, me)
        scene.collection.objects.link(o)
        tmp.append(o)
        return o
    ob = to_obj(base, 'tmp_bool')
    for c in cutters:
        md = ob.modifiers.new('cut', 'BOOLEAN')
        md.operation = 'DIFFERENCE'
        md.solver = 'EXACT' if 'EXACT' in BOOL_SOLVERS else BOOL_SOLVERS[0]
        md.object = to_obj(c, 'tmp_cut')
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    out = bmesh.new()
    out.from_mesh(me)
    bpy.data.meshes.remove(me)
    for o in tmp:
        m_ = o.data
        bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.meshes.remove(m_)
    bmesh.ops.triangulate(out, faces=[f for f in out.faces if len(f.verts) > 3], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    return out


def clip_to(poly, pane):
    """Clip a convex polygon to the inside of a convex CCW polygon."""
    for i in range(len(pane)):
        P, Q = pane[i], pane[(i + 1) % len(pane)]
        a_, b_ = Q[1] - P[1], -(Q[0] - P[0])
        poly = clip(poly, a_, b_, a_ * P[0] + b_ * P[1])
        if len(poly) < 3:
            return []
    return poly


def strip2d(c, L, w, d=(0.7071, 0.7071)):
    """Rectangle of length L along unit direction d and width w, centred on c."""
    p = (-d[1], d[0])
    return [(c[0] + sx * d[0] * L / 2 + sy * p[0] * w / 2, c[1] + sx * d[1] * L / 2 + sy * p[1] * w / 2)
            for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


def rtri(s=0.045, rc=0.006, k=3):
    """Rounded triangle (side about s) pointing local +X, centred on the origin."""
    Ri = s / math.sqrt(3) - 2 * rc
    pts = []
    for i in range(3):
        a0 = 120 * i
        for j in range(k):
            a = math.radians(a0 - 60 + 120 * j / (k - 1))
            pts.append((Ri * math.cos(math.radians(a0)) + rc * math.cos(a), Ri * math.sin(math.radians(a0)) + rc * math.sin(a)))
    return pts


# ---------------------------------------------------------------- console frames
FD_S0, FD_S1 = Vector((-0.40, 0.60)), Vector((-0.08, 0.74))    # main slope, (x, z) in the deck frame
FD_H0, FD_H1 = Vector((-0.08, 0.74)), Vector((-0.02, 1.04))    # hood face (leans back 11 deg)
FD_SLEN = (FD_S1 - FD_S0).length
FD_SMID = FD_SLEN / 2                                           # "halfway up the slope"
FD_SA = math.degrees(math.atan2(FD_S1.y - FD_S0.y, FD_S1.x - FD_S0.x))
FD_HA = math.degrees(math.atan2(FD_H1.y - FD_H0.y, FD_H1.x - FD_H0.x))
FD_BALL = Vector((0.06, 0.0, 0.89))                             # course ball centre (socket CourseBall)
FD_RECESS = 0.015                                               # instrument recess depth
# hood-face instruments: socket -> (y, recess radius). The brief's r 0.16 for the ball hole and the radar slot does
# not fit the 0.30 m hood face round z 0.89 (it would cut through the glare shield), so both are r 0.14.
FD_HOOD = {'Dial_Speed': (0.42, 0.13), 'Dial_Fuel': (-0.82, 0.13), 'Slot_HullDial': (0.82, 0.13), 'Slot_Radar': (-0.44, 0.14)}
FD_BALL_HOLE = 0.14


def fd_frame(p0, p1, s, y, lift):
    d = (p1 - p0).normalized()
    p = p0 + d * s + Vector((-d.y, d.x)) * lift
    return T(p.x, y, p.y) @ R(0, -math.degrees(math.atan2(d.y, d.x)), 0)


def fd_slope(s, y, lift=0.0):
    """Panel frame on the main slope: s metres up it from the knee edge, lift out of it."""
    return fd_frame(FD_S0, FD_S1, s, y, lift)


def fd_hood(y, z=0.89, lift=0.0):
    """Panel frame on the hood face at the face point of height z."""
    return fd_frame(FD_H0, FD_H1, (z - FD_H0.y) / (FD_H1.y - FD_H0.y) * (FD_H1 - FD_H0).length, y, lift)


# ---------------------------------------------------------------- 1. pilot seat (pivot floor centre, pilot faces +X)
PS_BACK = T(-0.17, 0, 0.40) @ R(0, -12, 0)      # back frame: rear-bottom edge, tilted back 12 deg
ps = Asset('SM_FlightDeck_PilotSeat', "Captain's chair: orange-cushioned cream bucket seat with egg-chair head wings on a chrome pedestal, 0.72 x 0.74 x 1.28 m, pan top 0.47. Pilot faces +X. Pivot at floor centre; place at the console's SOCKET_PilotSeat.")
ps.add(bm_cyl(0.30, 0.03, 16, bev=0.008, segs=1), 'PanelSlate', (0.03, 0, 0.015))
ps.add(bm_cyl(0.09, 0.34, 12), 'ChromeTrim', (0.03, 0, 0.20))
ps.add(bm_box(0.62, 0.66, 0.08, 0.035, 2), 'HullCream', (0.04, 0, 0.40))            # pan shell, x -0.27..0.35
for sy in (-1, 1):
    ps.add(bm_box(0.50, 0.05, 0.12, 0.02, 2), 'HullCream', (0.07, sy * 0.305, 0.48))  # bucket sides, 12 cm up
ps.add(bm_box(0.37, 0.54, 0.03, 0.012, 2), 'ShuttleOrange', (0.125, 0, 0.455))      # pan cushion, top at 0.47
ps.add(bm_box(0.08, 0.66, 0.62, 0.035, 2), 'HullCream', mat=PS_BACK @ T(0.04, 0, 0.31))
ps.add(bm_box(0.08, 0.72, 0.30, 0.035, 2), 'HullCream', mat=PS_BACK @ T(0.04, 0, 0.75))   # flared head, to 1.28
for sy in (-1, 1):                                                                   # egg-chair wings curl forward
    ps.add(bm_box(0.15, 0.04, 0.30, 0.018, 2), 'HullCream', mat=PS_BACK @ T(0.105, sy * 0.34, 0.75) @ R(0, 0, -sy * 15))
ps.add(bm_box(0.03, 0.58, 0.74, 0.012, 2), 'ShuttleOrange', mat=PS_BACK @ T(0.095, 0, 0.45))
for z_ in (0.36, 0.58):                                                              # tuck seams
    ps.add(bm_box(0.004, 0.56, 0.006), 'Ink', mat=PS_BACK @ T(0.111, 0, z_))
for sy, xc in ((1, 0.22), (-1, 0.12)):          # armrests; the right one (-Y) ends 10 cm short (throttle reach)
    ps.add(bm_box(0.26, 0.07, 0.05, 0.015, 2), 'PanelSlate', (xc, sy * 0.37, 0.65))
    ps.add(bm_cyl(0.012, 0.19, 8), 'ChromeTrim', (xc, sy * 0.37, 0.53))
    ps.add(bm_box(0.04, 0.05, 0.02, 0.005, 1), 'ChromeTrim', (xc, sy * 0.345, 0.45))
ps.add(bm_box(0.015, 0.66, 0.02), 'ChromeTrim', (0.355, 0, 0.43))                    # chrome front edge
badge(ps, 0.06, PS_BACK @ T(0, 0, 0.75) @ FACE['-X'])                                 # for the crew behind
badge(ps, 0.04, PS_BACK @ T(0.08, 0, 0.86) @ FACE['+X'])
# reality: a split taped across the cushion's front edge, and the CAPTAIN / OR WHOEVER card under the rear badge
TP = T(0.27, 0.12, 0.47)
ps.add(bm_flat_polys([rect(-0.004, -0.04, 0.004, 0.04)], 0.0005), 'Ink', mat=TP)
for g in (35, -35):
    ps.add(bm_flat_polys([rot2(rect(-0.06, -0.015, 0.06, 0.015), g)], 0.001 if g > 0 else 0.0015), 'Regolith', mat=TP)
CC = PS_BACK @ T(0, 0, 0.56) @ FACE['-X']
ps.add(bm_flat_polys([rect(-0.06, -0.03, 0.06, 0.03)], 0.001), 'HullCream', mat=CC)
text(ps, 'CAPTAIN', 0.014, 'Ink', CC, 0, 0.011, 0.0015, max_w=0.105, res=2)
text(ps, 'OR WHOEVER', 0.014, 'Ink', CC, 0, -0.012, 0.0015, max_w=0.105, res=2)
for cx_, g in ((-0.06, 20), (0.06, -20)):
    ps.add(bm_flat_polys([rot2(rect(-0.008, -0.02, 0.008, 0.02), g, cx_, 0.0)], 0.002), 'Regolith', mat=CC)
ps.socket('SitPoint', (0.05, 0, 0.47))
ps.socket('PilotEye', (0.18, 0, 1.22))
ps.socket('ExitPoint', (0, 0.80, 0))
ps.col((0.72, 0.74, 0.47), (0, 0, 0.235))
ps.col((0.10, 0.66, 0.90), mat=PS_BACK @ T(0.05, 0, 0.45))

# ---------------------------------------------------------------- 2. console (pivot floor centre of the footprint)
cn = Asset('SM_FlightDeck_Console', 'Low flight-deck console, 2.0 x 0.8 x 1.06 m: walnut knee face with an orange stripe and the GOPHER SPACELINES plaque, walnut main slope, slate hood face with instrument recesses and the course-ball hole, cream glare-shield lip. Pilot at -X. Pivot at floor centre; every control mounts on its sockets.')
body = bm_profile_y([(-0.40, 0.0), (0.40, 0.0), (0.40, 1.04), (-0.02, 1.04), (-0.08, 0.74), (-0.40, 0.60)], -1.0, 1.0, tri=False)
bevel_sharp(body, 0.015, 2)
cuts = [bm_xf(bm_uv(bm_cyl(r_, 0.05, 16), 'Ink'), fd_hood(y_) @ T(0, 0, 0.025 - FD_RECESS)) for y_, r_ in FD_HOOD.values()]
cuts.append(bm_xf(bm_uv(bm_cyl(FD_BALL_HOLE, 0.36, 16), 'Ink'), fd_hood(0) @ T(0, 0, -0.16)))   # ball well, 0.34 deep
cn.add(bool_cut(bm_uv(body, 'PanelSlate'), cuts), None, mat=Matrix.Identity(4), keep_uv=True)
cn.add(bm_box(0.01, 1.80, 0.44, 0.004, 1), 'WalnutVeneer', (-0.405, 0, 0.34))       # knee panel z 0.12..0.56
cn.add(bm_box(0.004, 1.80, 0.05), 'ShuttleOrange', (-0.412, 0, 0.525))              # stripe z 0.50..0.55
cn.add(bm_box(0.32, 1.92, 0.01, 0.003, 1), 'WalnutVeneer', mat=fd_slope(FD_SMID, 0, 0.005))
cn.add(bm_box(0.01, 1.96, 0.01), 'ChromeTrim', mat=fd_hood(0, 0.752, 0.005))        # hood bottom strip
cn.add(bm_box(0.495, 2.0, 0.02, 0.005, 1), 'PanelSlate', (0.1525, 0, 1.05))         # glare shield, top 1.06
cn.add(bm_cyl(0.015, 2.0, 12), 'HullCream', (-0.095, 0, 1.045), (90, 0, 0))         # round-nosed lip, edge x -0.11
PLQ = T(-0.41, 0, 0.30) @ FACE['-X']
cn.add(bm_box(0.30, 0.06, 0.004, 0.0015, 1), 'ChromeTrim', mat=PLQ @ T(0.02, 0, 0.002))
text(cn, 'GOPHER SPACELINES', 0.024, 'Ink', PLQ, 0.02, 0, 0.0045, max_w=0.27, res=2)
badge(cn, 0.035, PLQ @ T(-0.17, 0, 0))
cn.socket('PilotSeat', (-1.08, 0, 0))
cn.socket('YokePivot', (-0.55, 0, 0))
cn.socket('CourseBall', tuple(FD_BALL))
for sk, (y_, r_) in FD_HOOD.items():
    cn.socket(sk, mat=fd_hood(y_) @ T(0, 0, -FD_RECESS))                           # on the recess floor
for sk, s_, y_ in (('Auto', FD_SMID, 0.34), ('Throttle', FD_SMID, -0.36), ('LaunchKey', FD_SMID, 0.88),
                   ('GyroToggle', FD_SMID + 0.08, 0.72), ('SeatBeltPlate', FD_SMID - 0.05, 0.58),
                   ('Spare_1', FD_SMID, -0.66), ('Spare_2', FD_SMID, -0.88)):
    cn.socket(sk, mat=fd_slope(s_, y_, 0.01))                                       # on the walnut panel
# collision: 3 UCX kept 2 cm under every panel surface so the controls stick out of them (Gotchas: old console)
cn.col((0.78, 1.96, 0.58), (0.01, 0, 0.29))
_ns = Vector((-(FD_S1 - FD_S0).normalized().y, (FD_S1 - FD_S0).normalized().x))
_nh = Vector((-(FD_H1 - FD_H0).normalized().y, (FD_H1 - FD_H0).normalized().x))
q0, q1 = FD_S0 - _ns * 0.02, FD_S1 - _ns * 0.02
cn.col_hull([(x_, y_, z_) for x_, z_ in ((q0.x, q0.y), (q1.x, q1.y), (q1.x, 0.58), (q0.x, 0.58)) for y_ in (-0.98, 0.98)])
h0, h1 = FD_H0 - _nh * 0.02, FD_H1 - _nh * 0.02
cn.col_hull([(x_, y_, z_) for x_, z_ in ((h0.x, h0.y), (h1.x, h1.y), (h1.x, 1.06), (0.40, 1.06), (0.40, 0.58), (h0.x, 0.58))
             for y_ in (-0.98, 0.98)])

# ---------------------------------------------------------------- 3. yoke (column pitches on local Y, wheel rolls on local X)
yc = Asset('SM_FlightDeck_YokeColumn', 'Yoke floor column: slate plate, Ink bellows boot, slate tube to a chrome collar at 0.82 and a fork cap. Pivot at the floor boot (console SOCKET_YokePivot); pitch = rotation about local Y, -12 (pulled back) to +10 deg. SOCKET_Wheel at the hub (0, 0, 0.88).')
yc.add(bm_cyl(0.14, 0.02, 16), 'PanelSlate', (0, 0, 0.01))
yc.add(bm_lathe([(0.0, 0.02), (0.10, 0.02), (0.085, 0.0425), (0.095, 0.065), (0.078, 0.0875), (0.085, 0.11),
                 (0.070, 0.1325), (0.074, 0.155), (0.062, 0.1775), (0.06, 0.20), (0.0, 0.20)], 12), 'Ink')
yc.add(bm_cyl(0.035, 0.64, 12), 'PanelSlate', (0, 0, 0.50))
yc.add(bm_cyl(0.042, 0.02, 12), 'ChromeTrim', (0, 0, 0.82))
yc.add(bm_cyl(0.035, 0.05, 12, r2=0.045), 'PanelSlate', (0, 0, 0.855))
yc.socket('Wheel', (0, 0, 0.88))
yc.col((0.20, 0.20, 0.82), (0, 0, 0.41))

yw = Asset('SM_FlightDeck_YokeWheel', "Ram's-horn yoke: chrome hub with a Gibby badge toward the pilot, slate U crossbar, Hi-Vis capsule grips (top at hub + 0.12) with chrome tip domes, Ink thumb button on the left horn. Pivot at the hub centre; roll = rotation about local X, +/-40 deg. No collision.", nocol=True)
yw.add(bm_cyl(0.06, 0.05, 16, bev=0.008, segs=1), 'ChromeTrim', (-0.005, 0, 0), (0, 90, 0))
badge(yw, 0.045, T(-0.0305, 0, 0) @ FACE['-X'])
YOKE_PATH = ([(0.17, 0.11), (0.17, 0.03)]
             + [(0.12 + 0.05 * math.cos(math.radians(g)), 0.03 + 0.05 * math.sin(math.radians(g))) for g in (-22.5, -45, -67.5)]
             + [(0.12, -0.02), (-0.12, -0.02)]
             + [(-0.12 + 0.05 * math.cos(math.radians(g)), 0.03 + 0.05 * math.sin(math.radians(g))) for g in (-112.5, -135, -157.5)]
             + [(-0.17, 0.03), (-0.17, 0.11)])
yw.add(bm_sweep_yz(YOKE_PATH, 0.0175, 0.02, 8), 'PanelSlate')
for sy in (-1, 1):
    yw.add(bm_capsule(0.025, 0.12, 12), 'HiVisYellow', (0, sy * 0.17, 0.06))
    yw.add(bm_lathe([(0, 0.028), (0.028 * math.sin(math.radians(45)), 0.028 * math.cos(math.radians(45))), (0.028, 0), (0, 0)], 12),
           'ChromeTrim', (0, sy * 0.17, 0.112))
yw.add(bm_cyl(0.01, 0.008, 8), 'Ink', (-0.025, 0.17, 0.095), (0, 90, 0))           # thumb button, left horn
yw.socket('Grip_L', (0, 0.17, 0.06))
yw.socket('Grip_R', (0, -0.17, 0.06))

# ---------------------------------------------------------------- 4. throttle (panel frame at console SOCKET_Throttle)
TQ_R, TQ_ZC = 0.30, 0.09 - 0.30                 # housing top: an arc of radius 0.30, 0.09 high at the centre


def tq_z(x, off=0.0):
    return TQ_ZC + math.sqrt(TQ_R ** 2 - x * x) + off


def tq_band(x0, x1, y0, y1, o0, o1, n=8):
    """A strip lying on the housing's arc top, from offset o0 to o1 above it."""
    xs = [x0 + (x1 - x0) * k / n for k in range(n + 1)]
    return bm_profile_y([(x, tq_z(x, o1)) for x in xs] + [(x, tq_z(x, o0)) for x in reversed(xs)], y0, y1)


def tq_frame(x, y, off):
    return T(x, y, tq_z(x, off)) @ R(0, math.degrees(math.asin(x / TQ_R)), 0)


tq = Asset('SM_FlightDeck_ThrottleQuadrant', 'Throttle quadrant: slate housing 0.14 x 0.34 x 0.09 with an arched top, chrome top plates either side of an Ink slot, Go Green (idle 0-15%, Ink dot) and Hazard Red (85-100%, Ink triangle) bands on the +Y edge, IDLE / FULL strip on the +Y side. Pivot at the base centre on the panel (+X up the slope = full). SOCKET_LeverPivot at (0, 0, 0.05).')
hs_ = bm_profile_y([(-0.17, 0.0)] + [(-0.17 + 0.034 * k, tq_z(-0.17 + 0.034 * k)) for k in range(11)] + [(0.17, 0.0)], -0.07, 0.07, tri=False)
bevel_sharp(hs_, 0.012, 2)
tq.add(hs_, 'PanelSlate')
for sy in (-1, 1):
    tq.add(tq_band(-0.16, 0.16, min(sy * 0.03, sy * 0.068), max(sy * 0.03, sy * 0.068), 0.0, 0.004), 'ChromeTrim')
tq.add(tq_band(-0.16, 0.16, -0.03, 0.03, -0.001, 0.001), 'Ink')
tq.add(tq_band(-0.16, -0.112, 0.036, 0.062, 0.004, 0.0055, 3), 'GoGreen')
tq.add(tq_band(0.112, 0.16, 0.036, 0.062, 0.004, 0.0055, 3), 'HazardRed')
tq.add(bm_flat_polys([ngon(0.006, 8)]), 'Ink', mat=tq_frame(-0.136, 0.049, 0.0058))
tq.add(bm_flat_polys([ngon(0.009, 3)]), 'Ink', mat=tq_frame(0.152, 0.049, 0.0058))
tq.add(bm_box(0.30, 0.002, 0.03), 'HullCream', (0, 0.071, 0.025))
LBF = T(0, 0.072, 0.025) @ FACE['+Y']          # reader's right = -X (the pilot's end)
text(tq, 'IDLE', 0.018, 'Ink', LBF, 0.11, 0, 0.0005, res=2)
text(tq, 'FULL', 0.018, 'Ink', LBF, -0.11, 0, 0.0005, res=2)
tq.socket('LeverPivot', (0, 0, 0.05))
tq.col((0.34, 0.14, 0.09), (0, 0, 0.045))

tl = Asset('SM_FlightDeck_ThrottleLever', 'Twin throttle levers, ganged: two chrome shafts 0.04 apart up 0.24 m to a Hi-Vis crossbar grip with chrome end rings. Pivot at the quadrant SOCKET_LeverPivot; throttle = rotation about local Y: idle -30 (toward the pilot), full +30. No collision.', nocol=True)
for sy in (-1, 1):
    tl.add(bm_cyl(0.009, 0.24, 12), 'ChromeTrim', (0, sy * 0.02, 0.12))
    tl.add(bm_cyl(0.024, 0.006, 12), 'ChromeTrim', (0, sy * 0.0575, 0.24), (90, 0, 0))
tl.add(bm_capsule(0.0225, 0.16, 12), 'HiVisYellow', (0, 0, 0.24), (90, 0, 0))

# ---------------------------------------------------------------- 5. AUTO button (panel frame at console SOCKET_Auto)
AUTO_CX = 0.025                                 # collar and cap centre, up the slope from the base centre
ab_ = Asset('SM_FlightDeck_AutoBase', 'AUTO push-button base: slate plinth 0.18 x 0.16, square Hi-Vis collar (0.13 outer, 0.10 inner, 2.5 cm tall) centred 2.5 cm up the slope, AUTOPILOT / (MOSTLY) placard toward the pilot. Pivot at the base centre on the panel. No collision (the console UCX sits under it).', nocol=True)
ab_.add(bm_box(0.18, 0.16, 0.015, 0.005, 2), 'PanelSlate', (0, 0, 0.0075))
for sy in (-1, 1):
    ab_.add(bm_box(0.13, 0.015, 0.025, 0.006, 1), 'HiVisYellow', (AUTO_CX, sy * 0.0575, 0.0275))
    ab_.add(bm_box(0.015, 0.10, 0.025, 0.006, 1), 'HiVisYellow', (AUTO_CX + sy * 0.0575, 0, 0.0275))
ab_.add(bm_box(0.04, 0.15, 0.002), 'HullCream', (-0.062, 0, 0.016))
PLC = T(-0.062, 0, 0.017) @ R(0, 0, -90)        # text frame: x = reader's right (-Y), y = up the slope (+X)
text(ab_, 'AUTOPILOT', 0.016, 'Ink', PLC, 0, 0.007, 0.0005, max_w=0.14, res=2)
text(ab_, '(MOSTLY)', 0.009, 'Ink', PLC, 0, -0.011, 0.0005, res=2)


def auto_cap(name, sw, ink, state):
    a = Asset(name, f'AUTO cap, {state}: soft square cap 0.09 x 0.09 x 0.04 above the plinth with an AUTO legend 2 mm proud on the top (never on the glow). Same pivot as SM_FlightDeck_AutoBase; sinks along local -Z (press 1.5 cm, engaged latched at 1.0 cm). No collision.', nocol=True)
    a.add(bm_box(0.09, 0.09, 0.04, 0.015, 2), sw, (AUTO_CX, 0, 0.035))
    text(a, 'AUTO', 0.024, ink, T(AUTO_CX, 0, 0.057) @ R(0, 0, -90), 0, 0, 0.0, max_w=0.062, res=2)
    return a


# Review 1, fix 1: off is the dark cap (lamp rule: dark off, bright on, also in grey)
auto_cap('SM_FlightDeck_AutoCap_Off', 'PanelSlate', 'HullCream', 'off (Panel Slate, Hull Cream legend)')
auto_cap('SM_FlightDeck_AutoCap_On', 'GoGreen_Glow', 'Ink', 'on (Go Green glow, Ink legend, MI_Palette_Lamp)')

# ---------------------------------------------------------------- 6. course ball (pivot = ball centre, deck axes)
BZ = T(*(fd_hood(0).translation - FD_BALL)) @ R(0, -FD_HA, 0)   # bezel frame in ball space (on the hood face)
cbh = Asset('SM_FlightDeck_CourseBallHousing', 'Course-ball housing: deep Ink cup behind the ball (r 0.155) and a chrome bezel (r 0.15 / 0.13, 2.5 cm) on the hood face, leaning back with it; slate lamp tab at 10 o\'clock with SOCKET_OffCourseLamp. Pivot at the ball centre (console SOCKET_CourseBall, deck axes). No collision (the console UCX covers it).', nocol=True)
cbh.add(bm_lathe([(0, -0.158)] + [(0.158 * math.sin(math.radians(g)), -0.158 * math.cos(math.radians(g))) for g in (22.5, 45, 67.5, 90)]
                 + [(0.155 * math.sin(math.radians(g)), -0.155 * math.cos(math.radians(g))) for g in (90, 67.5, 45, 22.5)] + [(0, -0.155)], 16),
        'Ink', mat=R(0, -FD_HA, 0))
cbh.add(bm_lathe([(0.13, 0.0), (0.15, 0.0), (0.15, 0.015), (0.145, 0.025), (0.13, 0.025)], 16), 'ChromeTrim', mat=BZ)
# the brief puts the lamp on the bezel top, but there the glare-shield lip hides it from PilotEye: 10 o'clock instead
LAMP_AT = BZ @ T(0.165 * math.cos(math.radians(60)), 0.165 * math.sin(math.radians(60)), 0)
cbh.add(bm_box(0.034, 0.034, 0.02, 0.006, 1), 'PanelSlate', mat=LAMP_AT @ T(0, 0, 0.01))
cbh.socket('OffCourseLamp', mat=LAMP_AT @ T(0, 0, 0.02))


def hemi(r, u, v, upper):
    b = bm_sphere(r, u, v)
    bmesh.ops.delete(b, geom=[f for f in b.faces if (f.calc_center_median().z < 0) == upper], context='FACES')
    return b


cb = Asset('SM_FlightDeck_CourseBall', 'Course ball (attitude "8-ball"), r 0.13, UV sphere 24 x 16: Earth Sky upper half, walnut lower half, Ink horizon band, the orange line (Ink-edged) round the vertical XZ great circle, Ink pitch ticks at +/-15..60 on the front and back. Pivot at the sphere centre, authored in deck axes (the pilot sees its -X side); code sets its relative rotation. No collision.', nocol=True)
cb.add(hemi(0.13, 24, 16, True), 'EarthSky')
cb.add(hemi(0.13, 24, 16, False), 'WalnutVeneer')
cb.add(bm_outward(bm_lathe_open([(0.1312, -0.006), (0.1312, 0.006)], 24)), 'Ink')
cb.add(bm_outward(bm_lathe_open([(0.1316, -0.0165), (0.1316, 0.0165)], 24)), 'Ink', rot=(90, 0, 0))
cb.add(bm_outward(bm_lathe_open([(0.1320, -0.0125), (0.1320, 0.0125)], 24)), 'ShuttleOrange', rot=(90, 0, 0))
for side in (-1, 1):                            # -1 = front (the pilot's side), +1 = back
    for lat, L in ((15, 0.02), (30, 0.04), (45, 0.02), (60, 0.04)):
        for sl in (-1, 1):
            n_ = Vector((side * math.cos(math.radians(lat)), 0, sl * math.sin(math.radians(lat))))
            xa = Vector((0, 1, 0)).cross(n_)
            fr = Matrix((xa, (0, 1, 0), n_)).transposed().to_4x4()
            cb.add(bm_flat_polys([rect(-0.002, -L / 2, 0.002, L / 2)]), 'Ink', mat=T(*(n_ * 0.1325)) @ fr)

mk = Asset('SM_FlightDeck_CourseBallMarker', 'Fixed course-ball marker: the gopher (placeholder Gibby G badge, r 0.03) 1 cm in front of the ball centre with two orange Ink-edged wings, held on a chrome arm from the bezel bottom. Pivot at the ball centre (same socket as the ball, zero offset). No collision.', nocol=True)
badge(mk, 0.03, T(-0.141, 0, 0) @ FACE['-X'])   # GIBBY: one-line swap for the real head later (keep it within r 0.03)
for sy in (-1, 1):
    mk.add(bm_box(0.003, 0.058, 0.020), 'Ink', (-0.1435, sy * 0.062, 0))
    mk.add(bm_box(0.002, 0.050, 0.012), 'ShuttleOrange', (-0.1455, sy * 0.062, 0))
_bz_bottom = BZ @ Vector((-0.14, 0, 0.0125))
cord(mk, [tuple(_bz_bottom), (-0.145, 0, -0.028)], 0.004, 'ChromeTrim')

for nm, sw, st in (('SM_FlightDeck_OffCourseLamp_Off', 'PanelSlate', 'off (Panel Slate)'),
                   ('SM_FlightDeck_OffCourseLamp_On', 'HazardRed_Glow', 'on (Hazard Red glow, MI_Palette_Lamp)')):
    ln = Asset(nm, f'OFF COURSE lamp, {st}: rounded triangle lens, 4.5 cm a side, 1.2 cm thick, pointing up the panel (+X). Pivot at the base centre on the housing SOCKET_OffCourseLamp, +Z out. No collision.', nocol=True)
    ln.add(bm_prism(rtri(0.045, 0.006), 0.0, 0.012), sw)

# ---------------------------------------------------------------- 7. dials (12 o'clock = local +X; value angle = 135 - 270 v)


def dial_angle(v):
    return 135 - 270 * v


def dial_face(name, note, bands, legend, icon, ends=False):
    a = Asset(name, note, nocol=True)
    a.add(bm_lathe([(0.096, 0.0), (0.115, 0.0), (0.115, 0.032), (0.109, 0.044), (0.099, 0.044), (0.097, 0.04)], 16), 'ChromeTrim')
    a.add(bm_cyl(0.098, 0.04, 16), 'HullCream', (0, 0, 0.02))
    for v0, v1, sw, shape in bands:
        a.add(bm_sector(0.068, 0.092, dial_angle(v0), dial_angle(v1), max(2, int(round(18 * (v1 - v0)))), 0.04, 0.0425), sw)
        am = math.radians(dial_angle((v0 + v1) / 2))
        poly = ngon(0.0055, 8) if shape == 'dot' else ngon(0.0085, 3, rot=math.degrees(am))
        a.add(bm_flat_polys([poly]), 'Ink', mat=T(0.08 * math.cos(am), 0.08 * math.sin(am), 0.0428))
    for k in range(9):
        am = math.radians(dial_angle(k / 8))
        a.add(bm_box(0.012, 0.003, 0.002), 'Ink', mat=T(0.058 * math.cos(am), 0.058 * math.sin(am), 0.041) @ R(0, 0, math.degrees(am)))
    TF = T(0, 0, 0.0405) @ R(0, 0, -90)           # x = reader's right, y = up (12 o'clock)
    text(a, legend, 0.016, 'Ink', TF, 0, -0.038, 0.0, max_w=0.075, res=2)
    a.add(bm_flat_polys(icon), 'Ink', mat=TF @ T(0, 0.036, 0))
    if ends:
        text(a, 'E', 0.018, 'Ink', TF, -0.035, -0.0606, 0.0, res=2)
        text(a, 'F', 0.018, 'Ink', TF, 0.035, -0.0606, 0.0, res=2)
    a.socket('Needle', (0, 0, 0.05))
    return a


ROCKET_ICON = [rect(-0.011, -0.004, 0.005, 0.004), [(0.005, -0.004), (0.013, 0.0), (0.005, 0.004)],
               [(-0.011, 0.004), (-0.005, 0.004), (-0.012, 0.0125)], [(-0.011, -0.004), (-0.012, -0.0125), (-0.005, -0.004)]]
DROP_ICON = [[(0.0, 0.0125)] + [(0.0075 * math.cos(math.radians(g)), -0.004 + 0.0075 * math.sin(math.radians(g)))
                                for g in range(27, -208, -26)]]
dial_face('SM_FlightDeck_DialFace_Speed', "Speed dial: chrome bezel r 0.115, cream face, 270 deg sweep (empty 7:30, full 4:30), Go Green 0-15% (docking speed, Ink dot) and Hazard Red 80-100% (overspeed, Ink triangle) bands, 9 ticks, SPEED legend, rocket icon. 12 o'clock = local +X. Pivot at the face back centre, +Z out; SOCKET_Needle at (0, 0, 0.05). No collision.",
          [(0.0, 0.15, 'GoGreen', 'dot'), (0.80, 1.0, 'HazardRed', 'tri')], 'SPEED', ROCKET_ICON)
dial_face('SM_FlightDeck_DialFace_Fuel', "Fuel dial: as the speed dial with a Hazard Red 0-20% (low fuel, Ink triangle) band, FUEL legend, E and F at the ends, fuel-drop icon. 12 o'clock = local +X. Pivot at the face back centre, +Z out; SOCKET_Needle at (0, 0, 0.05). No collision.",
          [(0.0, 0.20, 'HazardRed', 'tri')], 'FUEL', DROP_ICON, ends=True)
nd = Asset('SM_FlightDeck_DialNeedle', 'Shared dial needle: Ink tapered blade 8.8 cm along local +X (12 o\'clock at rotation 0), chrome hub cap. Pivot at the hub (face SOCKET_Needle); value = rotation about local +Z, angle = 135 - 270 x value. No collision.', nocol=True)
nd.add(bm_prism([(0.0, -0.008), (0.088, -0.0025), (0.088, 0.0025), (0.0, 0.008)], 0.0, 0.003), 'Ink')
nd.add(bm_cyl(0.014, 0.006, 10), 'ChromeTrim', (0, 0, 0.004))

# ---------------------------------------------------------------- 8. blank plate (F3 / F4 slots)
bk = Asset('SM_FlightDeck_BlankPlate', 'Blank instrument cover for the hull-dial and radar slots: slate plug filling the 1.5 cm recess and a slate flange r 0.135 on the face, four chrome screws, taped INSTRUMENT / ON ORDER card. Pivot at the back centre (recess floor), +Z out, +X up. Radar slot: scale (1.1, 1.1, 1). No collision.', nocol=True)
bk.add(bm_outward(bm_lathe_open([(0.128, 0.0), (0.128, 0.015)], 16)), 'PanelSlate')
bk.add(bm_cyl(0.135, 0.01, 16), 'PanelSlate', (0, 0, 0.02))
for k in range(4):
    g = math.radians(45 + 90 * k)
    bk.add(bm_lathe([(0, 0.004), (0.0042, 0.003), (0.006, 0), (0, 0)], 6), 'ChromeTrim', (0.115 * math.cos(g), 0.115 * math.sin(g), 0.025))
BKC = T(0, 0, 0.025) @ R(0, 0, -86)             # card frame, taped 4 deg askew
bk.add(bm_flat_polys([rect(-0.07, -0.035, 0.07, 0.035)], 0.0005), 'HullCream', mat=BKC)
text(bk, 'INSTRUMENT', 0.014, 'Ink', BKC, 0, 0.011, 0.001, max_w=0.125, res=2)
text(bk, 'ON ORDER', 0.014, 'Ink', BKC, 0, -0.012, 0.001, max_w=0.125, res=2)
for cx_, g in ((-0.07, 15), (0.07, -10)):
    bk.add(bm_flat_polys([rot2(rect(-0.009, -0.022, 0.009, 0.022), g, cx_, 0.0)], 0.0015), 'Regolith', mat=BKC)

# ---------------------------------------------------------------- 9. nose bulkhead (windshield frame)
WS_W, WS_H, WS_R, WS_Z = 2.4, 1.0, 0.2, 1.48    # opening: 2.4 x 1.0, corner r 0.2, z 0.98..1.98
WS_MULL = 0.62
nb = Asset('SM_FlightDeck_NoseBulkhead', 'Nose end wall of the hold (same outline as SM_Hold_Bulkhead, wall X 0..0.15, cabin face at X 0 pointing -X) with the 2.4 x 1.0 m rounded "TV screen" windshield opening (z 0.98..1.98), chrome mullions at Y +/-0.62, chrome frame and rivets, slate reveal, slate dado and orange stripe, tilted board mount above. Pivot at floor centre; place at deck x +0.50.')
wall = bm_xf(bm_prism(region, 0.0, 0.15), YZ_TO_XYZ)
hole = bm_xf(bm_prism(rrect(WS_W, WS_H, WS_R, 6, 0, WS_Z), -0.1, 0.25), YZ_TO_XYZ)
nb.add(bool_cut(bm_uv(wall, 'HullCream'), [bm_uv(hole, 'PanelSlate')]), None, mat=Matrix.Identity(4), keep_uv=True)
nb.add(bm_box(0.02, 4.0, 0.60), 'PanelSlate', (-0.01, 0, 0.30))
nb.add(bm_box(0.02, 4.0, 0.15), 'ShuttleOrange', (-0.01, 0, 0.675))
for sy in (-1, 1):
    nb.add(bm_box(0.15, 0.06, WS_H, 0.01, 1), 'ChromeTrim', (0.075, sy * WS_MULL, WS_Z))
YZ_CABIN = Matrix(((0, 0, -1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))   # (x, y, z) -> (-z, x, y): out of the cabin face
_fo = rrect(WS_W + 0.12, WS_H + 0.12, WS_R + 0.06, 6, 0, WS_Z)
_fi = rrect(WS_W, WS_H, WS_R, 6, 0, WS_Z)
nb.add(bm_band(_fo + _fo[:1], _fi + _fi[:1], 0.0, 0.025), 'ChromeTrim', mat=YZ_CABIN)
BM = T(-0.06, 0, 2.24) @ R(0, -15, 0)           # board mount: tilted 15 deg down toward the cabin
nb.add(bm_box(0.01, 1.24, 0.39, 0.004, 1), 'PanelSlate', mat=BM)
_wb = [BM @ Vector((0.005, y_, z_)) for y_ in (-0.6, 0.6) for z_ in (-0.19, 0.19)]
nb.add(bm_hexa([(0.0, -0.6, _wb[0].z), tuple(_wb[0]), tuple(_wb[1]), (0.0, -0.6, _wb[1].z),
                (0.0, 0.6, _wb[2].z), tuple(_wb[2]), tuple(_wb[3]), (0.0, 0.6, _wb[3].z)]), 'PanelSlate')
for z_ in (WS_Z + WS_H / 2 + 0.03, WS_Z - WS_H / 2 - 0.03):         # 12 rivets along the frame's top and bottom
    for i in range(12):
        nb.add(bm_lathe([(0, 0.008), (0.0071, 0.0057), (0.01, 0), (0, 0)], 6), 'ChromeTrim',
               mat=T(-0.025, -0.99 + 1.98 * i / 11, z_) @ FACE['-X'])
nb.socket('Glass', (0.10, 0, 0))
nb.socket('HullBoard', mat=BM @ T(-0.005, 0, 0) @ R(0, -90, 0))
nb.socket('Reticle', (0.097, 0, 1.22))
for pc in (clip(region, 1, 0, -WS_W / 2), clip(region, -1, 0, -WS_W / 2),
           clip(clip(clip(region, -1, 0, WS_W / 2), 1, 0, WS_W / 2), 0, -1, -(WS_Z + WS_H / 2)),
           clip(clip(clip(region, -1, 0, WS_W / 2), 1, 0, WS_W / 2), 0, 1, WS_Z - WS_H / 2)):
    ys = [p[0] for p in pc]; zs = [p[1] for p in pc]
    nb.col((0.15, max(ys) - min(ys), max(zs) - min(zs)), (0.075, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))
nb.col((0.02, WS_W, WS_H), (0.10, 0, WS_Z))    # fills the opening at the glass plane (the glass has none)

# ---------------------------------------------------------------- 10. windshield glass (own material, M_Windshield_Glass)
MAT_GLASS = bpy.data.materials.new('M_Windshield_Glass')
MAT_GLASS.use_nodes = True
_gn = MAT_GLASS.node_tree
_gb = next(n for n in _gn.nodes if n.type == 'BSDF_PRINCIPLED')
_gb.inputs['Base Color'].default_value = [srgb_to_lin(c) for c in hex_srgb('FFF6D8')] + [1]
_gb.inputs['Roughness'].default_value = 0.2
_vc = _gn.nodes.new('ShaderNodeVertexColor')
_vc.layer_name = 'Col'
_mr = _gn.nodes.new('ShaderNodeMapRange')
_mr.inputs['To Min'].default_value = 0.06
_mr.inputs['To Max'].default_value = 0.30
_gn.links.new(_vc.outputs['Alpha'], _mr.inputs['Value'])
_gn.links.new(_mr.outputs['Result'], _gb.inputs['Alpha'])
for _attr, _val in (('surface_render_method', 'BLENDED'), ('blend_method', 'BLEND')):
    try:
        setattr(MAT_GLASS, _attr, _val)
    except (AttributeError, TypeError):
        pass

GL_F = FACE['-X']                               # glass drawing frame: u = reader's right (-Y), v = up, out = -X
gl = Asset('SM_FlightDeck_WindshieldGlass', 'Windshield glass: three flat single-sided panes filling the opening between frame and mullions, normals toward the cabin, plus cartoon glint strips (vertex alpha 1; 0 elsewhere). Slot 0 = M_Windshield_Glass (translucent). Pivot at floor centre in the glass plane; place at the bulkhead SOCKET_Glass. No collision (the bulkhead has a UCX in the opening).', nocol=True)
gl.mats = [MAT_GLASS]
_pane = rrect(WS_W, WS_H, WS_R, 6, 0, WS_Z)
PANES = [clip(clip(_pane, 1, 0, WS_MULL), -1, 0, WS_MULL), clip(_pane, 1, 0, -WS_MULL), clip(_pane, -1, 0, -WS_MULL)]
gl.add(bm_flat_polys(PANES), None, mat=GL_F)
FD_GLINT0 = len(gl.bm.faces)                    # faces from here on are glints (vertex alpha 1)
_glints = []
for (cu_, cv_), pane in (((-0.45, 1.78), PANES[0]), ((-0.97, 1.75), PANES[1]), ((0.97, 1.75), PANES[2])):
    for L_, w_, off in ((0.35, 0.05, 0.0), (0.25, 0.02, -0.055)):
        c_ = (cu_ + off * -0.7071, cv_ + off * 0.7071)
        poly = clip_to(strip2d(c_, L_, w_), pane)
        if poly:
            _glints.append(poly)
gl.add(bm_flat_polys(_glints, 0.0005), None, mat=GL_F)

# ---------------------------------------------------------------- 11. docking reticle (F7; placed hidden in F1)
RT_F = FACE['-X']
rt = Asset('SM_FlightDeck_DockReticle', 'Docking reticle painted on the glass (F7): orange ring 0.40 across with a hand-painted stroke (1.3-1.7 cm), four outside ticks, 0.4 cm Ink edges, taped LINE UP HERE / (APPROX.) card below-left. Opaque MI_Palette, single-sided toward the cabin. Pivot at the ring centre, deck axes; place at the bulkhead SOCKET_Reticle (3 mm in front of the glass). No collision.', nocol=True)
RT_N, RT_R = 24, 0.20


def rt_ring(edge):
    quads = []
    for k in range(RT_N):
        q = []
        for kk, out in ((k, False), (k, True), (k + 1, True), (k + 1, False)):
            g = 2 * math.pi * kk / RT_N
            w_ = 0.015 + 0.002 * math.sin(3 * g + 1.0) + 0.0005 * math.sin(7 * g)   # 1.3 .. 1.7 cm
            rr = RT_R + (1 if out else -1) * (w_ / 2 + edge)
            q.append((rr * math.cos(g), rr * math.sin(g)))
        quads.append(q)
    return quads


def rt_ticks(edge):
    out = []
    for g in (0, 90, 180, 270):
        r0, r1 = 0.212, 0.312 if g != 270 else 0.235   # the 6 o'clock tick stops 0.5 cm above the sill
        out.append(rot2(rect(r0 - edge, -0.0075 - edge, r1 + edge, 0.0075 + edge), g))
    return out


rt.add(bm_flat_polys(rt_ring(0.004) + rt_ticks(0.004), 0.0), 'Ink', mat=RT_F)
rt.add(bm_flat_polys(rt_ring(0.0) + rt_ticks(0.0), 0.0005), 'ShuttleOrange', mat=RT_F)
RTC = RT_F @ T(-0.36, -0.16, 0)                 # card below-left (reader's left = -u), clear of the sill
rt.add(bm_flat_polys([rect(-0.07, -0.025, 0.07, 0.025)], 0.001), 'HullCream', mat=RTC)
text(rt, 'LINE UP HERE', 0.013, 'Ink', RTC, 0, 0.008, 0.0015, max_w=0.125, res=2)
text(rt, '(APPROX.)', 0.013, 'Ink', RTC, 0, -0.011, 0.0015, max_w=0.125, res=2)
rt.add(bm_flat_polys([rot2(rect(-0.009, -0.02, 0.009, 0.02), -25, 0.065, 0.02)], 0.002), 'Regolith', mat=RTC)

SECTION = 'Kit'

for a in ASSETS.values():
    a.build()

# glass glints: vertex alpha 1 on the glint faces, 0 on the panes (M_Windshield_Glass lerps opacity 0.06 -> 0.30 by it)
_gme = ASSETS['SM_FlightDeck_WindshieldGlass'].obj.data
_ca = _gme.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
for p in _gme.polygons:
    for li in p.loop_indices:
        _ca.data[li].color = (1.0, 1.0, 1.0, 1.0 if p.index >= FD_GLINT0 else 0.0)
_gme.color_attributes.active_color = _ca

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


# passenger boarding: preview-only stand-ins (never exported) and layouts
def pv_mesh(name, parts):
    """A preview-only mesh from (bmesh, swatch, matrix) parts."""
    b = bmesh.new()
    for part, sw, m in parts:
        merge(b, part, sw, m)
    me = bpy.data.meshes.new(name); b.to_mesh(me); b.free(); me.materials.append(MAT)
    o = bpy.data.objects.new(name, me); PREVIEW.objects.link(o)
    return o


def pv_floor(name, sx, sy, loc, sw='StationPanel'):
    return pv_mesh(name, [(bm_box(sx, sy, 0.1), sw, T(loc[0], loc[1], -0.05))])


HAT_Z = 0.045                                   # head centre to hat rim on the r 0.11 stand-in head
SIGN_GLOW = 1.5     # emissive strength for the lit sign face (MI_Palette_Sign in Unreal); 6x washes thin Ink text out
MAT_SIGN = MAT.copy(); MAT_SIGN.name = 'M_Palette_Sign'
next(n for n in MAT_SIGN.node_tree.nodes if n.type == 'MATH').inputs[1].default_value = SIGN_GLOW


def inst_sign_face(name, mat):
    o = inst(name, mat)
    if name.endswith('_FaceOn') or name == 'SM_Cabin_Seat_CallLampOn':     # 1.5x glow keeps the hue (review fix 1)
        o.material_slots[0].link = 'OBJECT'
        o.material_slots[0].material = MAT_SIGN
    return o


def standin(name, base, tint, hat, seated=False):
    """Crude grey-box passenger (preview only, NOT the mannequin): tint is the body MI swatch, hat the hat mesh."""
    if seated:          # base = the seat's pivot; hips on SOCKET_SitPoint
        parts = [(bm_box(0.44, 0.36, 0.10, 0.04), tint, base @ T(0.08, 0, 0.56)),
                 (bm_box(0.12, 0.30, 0.50, 0.04), tint, base @ T(0.33, 0, 0.30)),
                 (bm_cyl(0.17, 0.58, 14, r2=0.15), tint, base @ T(-0.12, 0, 0.80) @ R(0, -12, 0)),
                 (bm_sphere(0.11, 14, 8), tint, base @ T(-0.17, 0, 1.20))]
        head = base @ T(-0.17, 0, 1.20)
    else:
        parts = [(bm_cyl(0.19, 1.05, 14, r2=0.15), tint, base @ T(0, 0, 0.525)),
                 (bm_cyl(0.16, 0.42, 14, r2=0.13), tint, base @ T(0, 0, 1.26)),
                 (bm_sphere(0.11, 14, 8), tint, base @ T(0, 0, 1.62))]
        head = base @ T(0, 0, 1.62)
    pv_mesh(name, parts)
    inst(hat, head @ T(0, 0, HAT_Z))


# fixed default looks (brief's roster table): id -> (body swatch, hat)
ROSTER = [('P-01', 'Regolith', 'SM_Pax_Hat_Pillbox'), ('P-02', 'SunsetHaze', 'SM_Pax_Hat_Fedora'),
          ('P-03', 'PanelSlate', 'SM_Pax_Hat_SunHat'), ('P-04', 'WalnutVeneer', 'SM_Pax_Hat_Bowler'),
          ('P-05', 'WalnutVeneer', 'SM_Pax_Hat_Pillbox'), ('P-06', 'StationPanel', 'SM_Pax_Hat_Bowler')]

SX = 160                                        # the preview sheet area
pv_floor('pv_pax_floor', 40, 50, (SX + 2, 8))
# tile 1: the six roster looks, side on (hat silhouettes), plus the four bare hats in a row
for i, (pid, tint, hat) in enumerate(ROSTER):
    standin('pv_' + pid, T(SX + 0.75 * i, -10, 0), tint, hat)
for i, hat in enumerate(('SM_Pax_Hat_Fedora', 'SM_Pax_Hat_Pillbox', 'SM_Pax_Hat_SunHat', 'SM_Pax_Hat_Bowler')):
    hx = SX + 0.35 + 1.05 * i
    pv_mesh(f'pv_hatstand{i}', [(bm_cyl(0.06, 0.62, 10), 'PanelSlate', T(hx, -11.6, 0.31)),
                                (bm_sphere(0.11, 14, 8), 'StationPanel', T(hx, -11.6, 0.72))])
    inst(hat, T(hx, -11.6, 0.72 + HAT_Z))
pv_mesh('pv_backdrop', [(bm_box(9, 0.1, 4), 'StationPanel', T(SX + 1.9, -8.2, 2.0))])
# tile 2: seats (open, buckled, buckled + seated stand-in), one turned to show its back, both belt sign states
for i, belt in enumerate(('SM_Cabin_Seat_BeltOpen', 'SM_Cabin_Seat_BeltBuckled', 'SM_Cabin_Seat_BeltBuckled')):
    m = T(SX, 0.66 * i, 0)
    inst('SM_Cabin_Seat', m); inst(belt, m)
standin('pv_seated', T(SX, 1.32, 0), 'SunsetHaze', 'SM_Pax_Hat_Fedora', seated=True)
inst('SM_Cabin_Seat', T(SX - 0.3, -0.9, 0) @ R(0, 0, 200)); inst('SM_Cabin_Seat_BeltOpen', T(SX - 0.3, -0.9, 0) @ R(0, 0, 200))
for i, face in enumerate(('SM_Cabin_SeatBeltSign_FaceOn', 'SM_Cabin_SeatBeltSign_FaceOff')):
    m = T(SX - 0.9, 0.0 + 1.15 * i, 1.75) @ R(0, 0, 50)
    inst('SM_Cabin_SeatBeltSign', m); inst_sign_face(face, m)
    pv_mesh(f'pv_signpost{i}', [(bm_cyl(0.03, 1.6, 8), 'PanelSlate', m @ T(0, 0.03, -0.95))])
# tile 3: bags, stacked and side by side
inst('SM_Bag_Trunk', T(SX, 10, 0)); inst('SM_Bag_Suitcase', T(SX + 0.05, 10, 0.5) @ R(0, 0, 4))
inst('SM_Bag_CarryOn', T(SX - 0.02, 10.02, 0.75) @ R(0, 0, -6))
inst('SM_Bag_CarryOn', T(SX + 1.2, 9.6, 0) @ R(0, 0, 200))   # +Y loop handle toward the camera
inst('SM_Bag_Suitcase', T(SX + 1.4, 10.4, 0) @ R(0, 0, -10))
inst('SM_Bag_Trunk', T(SX - 1.3, 10.6, 0) @ R(0, 0, 25))
# tile 4: the gate (home dock) set
GY = 20
inst('SM_Gate_DepartureBoard', T(SX + 0.5, GY + 3.5, 0))
inst('SM_Gate_Sign', T(SX - 3.2, GY + 2.2, 0) @ R(0, 0, 20))
inst('SM_Gate_BagDropMat', T(SX + 0.5, GY + 0.8, 0))
inst('SM_Bag_CarryOn', T(SX - 0.4, GY + 0.95, 0.02) @ R(0, 0, 5)); inst('SM_Bag_Suitcase', T(SX + 0.5, GY + 0.95, 0.02) @ R(0, 0, -4))
inst('SM_Bag_Trunk', T(SX + 1.45, GY + 0.95, 0.02) @ R(0, 0, 3))
inst('SM_Gate_GibbyPoster', T(SX + 3.6, GY + 1.0, 0) @ R(0, 0, 25))
inst('SM_Cabin_LuggageRack_Floor', T(SX + 5.6, GY + 3.2, 0) @ R(0, 0, 10)); inst('SM_Cabin_LuggageRack_Frame', T(SX + 5.6, GY + 3.2, 0) @ R(0, 0, 10))
for i, (pid, tint, hat) in enumerate(ROSTER[:4]):
    standin('pv_gate_' + pid, T(SX - 2.2 + 0.6 * i, GY + 0.2 - 0.3 * (i % 2), 0) @ R(0, 0, 90 + 25 * i), tint, hat)

# cabin mock-up at x = 200: two hold segments and the bulkhead, three rows of two seats, the rack with bags
KX = 200
inst('SM_Hold_Segment', T(KX, 0, 0)); inst('SM_Hold_Segment', T(KX + 4, 0, 0))
inst('SM_Hold_Bulkhead', T(KX + 8, 0, 0)); inst('SM_Hold_DoorLeaf', T(KX + 8.075, 0, 0))
BELTED = [[True, False], [True, True], [False, True]]
SEATED = {(0, 0): ROSTER[0], (1, 0): ROSTER[1], (1, 1): ROSTER[3], (2, 1): ROSTER[2]}
for r_ in range(3):
    for c_, sy in enumerate((-1.30, -0.68)):
        m = T(KX + 3.3 + 0.95 * r_, sy, 0)
        inst('SM_Cabin_Seat', m)
        inst('SM_Cabin_Seat_BeltBuckled' if BELTED[r_][c_] else 'SM_Cabin_Seat_BeltOpen', m)
        if (r_, c_) in SEATED:
            pid, tint, hat = SEATED[(r_, c_)]
            standin(f'pv_cabin_{pid}', m, tint, hat, seated=True)
RKM = T(KX + 6.2, 0.98, 0)
inst('SM_Cabin_LuggageRack_Floor', RKM); inst('SM_Cabin_LuggageRack_Frame', RKM)
inst('SM_Bag_Trunk', RKM @ T(-0.45, 0.35, 0.015)); inst('SM_Bag_Suitcase', RKM @ T(-0.45, 0.35, 0.515) @ R(0, 0, 3))
inst('SM_Bag_CarryOn', RKM @ T(0.55, 0.4, 0.015) @ R(0, 0, -8)); inst('SM_Bag_CarryOn', RKM @ T(0.55, 0.4, 0.215) @ R(0, 0, 6))
inst('SM_Bag_Suitcase', RKM @ T(0.0, -0.45, 0.015) @ R(0, 0, 80))
for i, face in enumerate(('SM_Cabin_SeatBeltSign_FaceOn',)):
    m = T(KX + 7.85, -0.95, 2.45) @ R(0, 0, -90)
    inst('SM_Cabin_SeatBeltSign', m); inst_sign_face(face, m)

# passenger moods preview at x = 240 (four tiles; stand-ins are preview-only, as in section 6)
MX = 240
pv_floor('pv_moods_floor', 30, 40, (MX + 2, 10))
# tile 1: the dispenser from the front, a cup on the tray, against a wall
inst('SM_Galley_FizzDispenser', T(MX, 0, 0)); inst('SM_Galley_Cup', T(MX + 0.10, -0.15, 0.96))
pv_mesh('pv_galley_wall', [(bm_box(3.0, 0.1, 2.0), 'StationPanel', T(MX, 0.35, 1.0))])
# tile 2: the dispenser 3/4, three cups standing and one on its side on the floor, a carry-on for scale
inst('SM_Galley_FizzDispenser', T(MX + 4, 0, 0))
pv_mesh('pv_galley_wall2', [(bm_box(3.0, 0.1, 2.0), 'StationPanel', T(MX + 4, 0.35, 1.0))])
for cx_, cy_, rz_ in ((-0.30, -0.55, 0), (-0.20, -0.62, 30), (-0.25, -0.75, 60)):
    inst('SM_Galley_Cup', T(MX + 4 + cx_, cy_, 0) @ R(0, 0, rz_))
inst('SM_Galley_Cup', T(MX + 4 - 0.02, -0.70, 0.035) @ R(0, 0, 35) @ R(90, 0, 0))
inst('SM_Bag_CarryOn', T(MX + 4 + 0.35, -0.75, 0) @ R(0, 0, -15))
# tile 3: seats with the call lamp off (fedora, the tallest hat) and on (sun hat, the widest brim), and on over an empty seat
for i, (lamp, belt) in enumerate((('SM_Cabin_Seat_CallLampOff', 'SM_Cabin_Seat_BeltBuckled'),
                                  ('SM_Cabin_Seat_CallLampOn', 'SM_Cabin_Seat_BeltBuckled'),
                                  ('SM_Cabin_Seat_CallLampOn', 'SM_Cabin_Seat_BeltOpen'))):
    m = T(MX, 10 + 0.66 * i, 0)
    inst('SM_Cabin_Seat', m); inst(belt, m); inst_sign_face(lamp, m)
standin('pv_moods_seated0', T(MX, 10, 0), 'SunsetHaze', 'SM_Pax_Hat_Fedora', seated=True)
standin('pv_moods_seated1', T(MX, 10.66, 0), 'PanelSlate', 'SM_Pax_Hat_SunHat', seated=True)
# tile 4: the SEAT BELTS plate on a sloped walnut panel, arm OFF + lens off and arm ON + lens lit
SLP = T(MX, 20, 1.0) @ R(0, -35, 0)                     # +X up the slope, +Z toward the pilot at -X
pv_mesh('pv_belt_panel', [(bm_box(0.45, 0.75, 0.04), 'WalnutVeneer', SLP @ T(0, 0.15, -0.02))])
for i, (arm, lens) in enumerate(((-25, 'SM_Ctrl_IndicatorLens_Off'), (25, 'SM_Ctrl_IndicatorLens_On'))):
    m = SLP @ T(0, 0.30 * i, 0)
    inst('SM_Ctrl_SeatBeltPlate', m)
    inst('SM_Ctrl_Toggle_Base', m @ T(0, 0, 0.006)); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.006 + 0.025) @ R(0, arm, 0))
    inst(lens, m @ T(*LENS_AT))

# flight deck preview at x = 280 (section 8): the deck in two hold segments closed by the nose wall, plus test benches
FDX = 280
MAT_LAMP = MAT.copy(); MAT_LAMP.name = 'M_Palette_Lamp'      # MI_Palette_Lamp stand-in: EmissiveStrength 1.0
next(n for n in MAT_LAMP.node_tree.nodes if n.type == 'MATH').inputs[1].default_value = 1.0


def fd_sock(asset, name):
    return dict(ASSETS[asset].sockets)[name]


def inst_lamp(name, mat):
    o = inst(name, mat)
    o.material_slots[0].link = 'OBJECT'
    o.material_slots[0].material = MAT_LAMP
    return o


def inst_state(off_name, on_name, mat, on):
    """Both meshes of a two-state pair at one transform, the other one hidden (as editor-operator will set it up)."""
    o_off, o_on = inst(off_name, mat), inst_lamp(on_name, mat)
    o_off.hide_render, o_on.hide_render = on, not on
    return o_off, o_on


def fd_ball(m, rot=(0, 0, 0), lamp_on=False):
    inst('SM_FlightDeck_CourseBallHousing', m)
    inst('SM_FlightDeck_CourseBall', m @ R(*rot))
    inst('SM_FlightDeck_CourseBallMarker', m)
    return inst_state('SM_FlightDeck_OffCourseLamp_Off', 'SM_FlightDeck_OffCourseLamp_On',
                      m @ fd_sock('SM_FlightDeck_CourseBallHousing', 'OffCourseLamp'), lamp_on)


def fd_dial(m, face, v):
    inst(face, m)
    inst('SM_FlightDeck_DialNeedle', m @ fd_sock(face, 'Needle') @ R(0, 0, dial_angle(v)))


def fd_yoke(m, pitch=0.0, roll=0.0):
    yk = m @ R(0, pitch, 0)
    inst('SM_FlightDeck_YokeColumn', yk)
    inst('SM_FlightDeck_YokeWheel', yk @ fd_sock('SM_FlightDeck_YokeColumn', 'Wheel') @ R(roll, 0, 0))


def fd_throttle(m, a):
    inst('SM_FlightDeck_ThrottleQuadrant', m)
    inst('SM_FlightDeck_ThrottleLever', m @ fd_sock('SM_FlightDeck_ThrottleQuadrant', 'LeverPivot') @ R(0, a, 0))


def fd_auto(m, on):
    inst('SM_FlightDeck_AutoBase', m)
    return inst_state('SM_FlightDeck_AutoCap_Off', 'SM_FlightDeck_AutoCap_On', m @ T(0, 0, -0.01 if on else 0.0), on)


def fd_deck(base, pitch=0.0, roll=0.0, seat=True):
    """The whole deck from the console's sockets (the way editor-operator places it). Returns the two-state pairs."""
    S = lambda n: base @ fd_sock('SM_FlightDeck_Console', n)
    inst('SM_FlightDeck_Console', base)
    if seat:
        inst('SM_FlightDeck_PilotSeat', S('PilotSeat'))
    fd_yoke(S('YokePivot'), pitch, roll)
    lamp = fd_ball(S('CourseBall'))
    fd_dial(S('Dial_Speed'), 'SM_FlightDeck_DialFace_Speed', 0.45)
    fd_dial(S('Dial_Fuel'), 'SM_FlightDeck_DialFace_Fuel', 0.7)
    inst('SM_FlightDeck_BlankPlate', S('Slot_HullDial'))
    inst('SM_FlightDeck_BlankPlate', S('Slot_Radar') @ Matrix.Diagonal((1.1, 1.1, 1.0, 1.0)))
    auto = fd_auto(S('Auto'), False)
    fd_throttle(S('Throttle'), 0.0)
    m = S('LaunchKey')
    inst('SM_Ctrl_LaunchKey_Base', m); inst('SM_Ctrl_LaunchKey', m @ T(0, 0, 0.03) @ R(0, 0, -45))
    m = S('GyroToggle')
    inst('SM_Ctrl_Toggle_Base', m); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.025) @ R(0, 25, 0))
    m = S('SeatBeltPlate')
    inst('SM_Ctrl_SeatBeltPlate', m)
    inst('SM_Ctrl_Toggle_Base', m @ T(0, 0, 0.006)); inst('SM_Ctrl_Toggle_Arm', m @ T(0, 0, 0.006 + 0.025) @ R(0, -25, 0))
    inst('SM_Ctrl_IndicatorLens_Off', m @ T(*LENS_AT))
    return {'auto': auto, 'lamp': lamp}


FDB = T(FDX, 0, 0)
inst('SM_Hold_Segment', T(FDX - 7.5, 0, 0)); inst('SM_Hold_Segment', T(FDX - 3.5, 0, 0))
NBM = T(FDX + 0.5, 0, 0)
inst('SM_FlightDeck_NoseBulkhead', NBM)
inst('SM_FlightDeck_WindshieldGlass', NBM @ fd_sock('SM_FlightDeck_NoseBulkhead', 'Glass'))
FD_RETICLE = inst('SM_FlightDeck_DockReticle', NBM @ fd_sock('SM_FlightDeck_NoseBulkhead', 'Reticle'))
FD_RETICLE.hide_render = True                   # F1: placed hidden
FD_MAIN = fd_deck(FDB)
import random
random.seed(7)
_stars = [(bm_box(0.05, 40, 30), 'DeepSpaceGlass', T(FDX + 9.0, 0, 2.0))]
for _ in range(450):
    s_ = random.uniform(0.02, 0.06)
    _stars.append((bm_box(0.01, s_, s_), 'Starlight_Glow', T(FDX + 8.97, random.uniform(-18, 18), random.uniform(-10, 14))))
pv_mesh('pv_fd_starfield', _stars)
FD_DEPOT = pv_mesh('pv_fd_depot_hull', [(bm_box(0.1, 6.0, 3.0), 'StationPanel', T(FDX + 3.2, 0.4, 1.6)),
                                        (bm_box(0.12, 6.0, 0.08), 'PanelSlate', T(FDX + 3.15, 0.4, 1.0)),
                                        (bm_box(0.12, 6.0, 0.08), 'PanelSlate', T(FDX + 3.15, 0.4, 2.2))])
FD_DEPOT.hide_render = True
# benches (outside the hold, y >= 10)
pv_floor('pv_fd_bench', 16, 50, (FDX, 34))
fd_deck(T(FDX - 6, 50, 0), pitch=-12, seat=False)       # yoke pulled back
fd_deck(T(FDX + 6, 50, 0), pitch=10, seat=False)        # yoke pushed forward: knee clearance
for i, rl in enumerate((-40, 40)):
    fd_yoke(T(FDX, 20 + 0.8 * i, 0), 0, rl)
SLP_ = R(0, -FD_SA, 0)
pv_mesh('pv_fd_thr_plank', [(bm_box(0.42, 1.0, 0.02), 'WalnutVeneer', T(FDX, 24.3, 0.8) @ SLP_ @ T(0, 0, -0.01))])
for i, a_ in enumerate((-30, 0, 30)):                   # idle, cruise, full
    fd_throttle(T(FDX, 24.0 + 0.3 * i, 0.8) @ SLP_, a_)
pv_mesh('pv_fd_auto_plank', [(bm_box(0.30, 0.6, 0.02), 'WalnutVeneer', T(FDX, 28.2, 0.8) @ SLP_ @ T(0, 0, -0.01))])
for i, on_ in enumerate((False, True)):
    fd_auto(T(FDX, 28.32 - 0.24 * i, 0.8) @ SLP_, on_)
for i, rot_ in enumerate(((0, 0, 0), (30, -20, 0), (90, 0, 0))):   # level; nose up 20 + roll 30; rolled 90
    fd_ball(T(FDX, 32.45 - 0.42 * i, 0.9), rot_)
for i, on_ in enumerate((False, True)):
    fd_ball(T(FDX, 36.2 - 0.42 * i, 0.9), (0, 0, 0), on_)
HOODR = R(0, -FD_HA, 0)
for k, (face, y0) in enumerate((('SM_FlightDeck_DialFace_Speed', 40.0), ('SM_FlightDeck_DialFace_Fuel', 44.0))):
    pv_mesh(f'pv_fd_dial_plank{k}', [(bm_box(0.36, 0.9, 0.02), 'PanelSlate', T(FDX, y0, 0.89) @ HOODR @ T(0, 0, -0.01))])
    for i, v_ in enumerate((0.0, 0.5, 1.0)):            # empty, half, full (left to right as the pilot sees them)
        fd_dial(T(FDX, y0 + 0.27 - 0.27 * i, 0.89) @ HOODR, face, v_)

# ================================================================ export FBX

for a in ASSETS.values():
    if ONLY and a.section != ONLY:
        continue
    for o in scene.objects:
        o.select_set(False)
    a.obj.select_set(True)
    for u in a.ucx:
        u.hide_set(False); u.select_set(True)
    for (sname, _), s_ in zip(a.sockets, a.socket_objs):
        # Blender keeps object names unique, so a second SOCKET_Tag would export as 'Tag.001' (stage 7's bags).
        # Give this asset's empties their exact names for its export by moving any holder of the name aside.
        want = 'SOCKET_' + sname
        if s_.name != want:
            holder = bpy.data.objects.get(want)
            if holder is not None:
                holder.name = want + '_parked'
            s_.name = want
        s_.select_set(True)
    bpy.context.view_layer.objects.active = a.obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'FBX', a.name + '.fbx'), use_selection=True,
                             object_types={'MESH', 'EMPTY'}, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                             use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    for u in a.ucx:
        u.hide_set(True)
    print(f'EXPORTED {a.name}: {a.tris} tris, {len(a.ucx)} UCX, sockets {[n for n, _ in a.sockets]}')
for n_ in TEXT_FIT:
    print('TEXT_FIT', n_)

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


for x in (KX + 1.0, KX + 3.0, KX + 5.0, KX + 7.0):     # cabin mock-up lamps (same as the hold preview)
    pl = bpy.data.lights.new(f'CabinLamp{x}', 'POINT'); pl.energy = 260; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
    po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = (x, 0, HOLD_TOP - 0.4)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Source', 'FirstPlayable.blend'))

if not ONLY:
    shot('01_Crates.png', (3.4 - 40, -38.5, 3.2), (3.4 - 40, -30, 0.5), 35)
    shot('02_CargoHold.png', (0.4, 0.6, 1.65), (8, -0.3, 1.0), 18)
    shot('03_StationDock.png', (DX - 9, -11, 7), (DX, 0.5, 0.8), 30)
    shot('04_FuelHose.png', (FX + 1.0, -4.2, 1.9), (FX + 1.2, -0.3, 1.0), 35)
    shot('05_Cockpit.png', (CX - 1.25, -0.25, 1.45), (CX + 0.1, 0, 1.05), 22)


def contact_sheet(tiles, cols, fname, gray_fname):
    """Stitch rendered tiles (same size) into one sheet, plus a luminance-only copy for the value check."""
    import numpy as np
    imgs = [bpy.data.images.load(os.path.join(OUT, 'Renders', t)) for t in tiles]
    tw, th = imgs[0].size
    rows = (len(imgs) + cols - 1) // cols
    sheet = np.zeros((th * rows, tw * cols, 4), dtype=np.float32)
    for n, img in enumerate(imgs):
        a = np.empty(tw * th * 4, dtype=np.float32)
        img.pixels.foreach_get(a)
        oy = (rows - 1 - n // cols) * th                                # Blender rows start at the bottom
        sheet[oy:oy + th, (n % cols) * tw:(n % cols + 1) * tw] = a.reshape(th, tw, 4)
    sheet[..., 3] = 1.0
    lin_ = np.where(sheet[..., :3] <= 0.04045, sheet[..., :3] / 12.92, ((sheet[..., :3] + 0.055) / 1.055) ** 2.4)
    lum = lin_ @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
    v = np.where(lum <= 0.0031308, 12.92 * lum, 1.055 * np.power(lum, 1 / 2.4) - 0.055)
    gray = sheet.copy()
    gray[..., 0] = gray[..., 1] = gray[..., 2] = v
    for name, data in ((fname, sheet), (gray_fname, gray)):
        out_img = bpy.data.images.new(name, tw * cols, th * rows, alpha=False)
        out_img.pixels.foreach_set(data.ravel())
        out_img.filepath_raw = os.path.join(OUT, 'Renders', name)
        out_img.file_format = 'PNG'
        out_img.save()
        print('rendered', name)
    for img in imgs:                            # the tiles are intermediates
        bpy.data.images.remove(img)
    for t in tiles:
        os.remove(os.path.join(OUT, 'Renders', t))


if not ONLY or ONLY == 'PassengerBoarding':
    scene.render.resolution_x, scene.render.resolution_y = 960, 600
    shot('_t1.png', (SX + 1.9, -15.4, 1.45), (SX + 1.9, -10.4, 1.05), 30)
    shot('_t2.png', (SX + 2.4, -1.5, 1.55), (SX - 0.2, 0.55, 0.95), 28)
    shot('_t3.png', (SX + 1.9, 7.0, 1.6), (SX + 0.05, 10.1, 0.45), 32)
    shot('_t4.png', (SX + 1.0, GY - 5.6, 2.3), (SX + 1.0, GY + 1.8, 1.55), 24)
    contact_sheet(['_t1.png', '_t2.png', '_t3.png', '_t4.png'], 2, '06_PassengerBoarding.png', '06_PassengerBoarding_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
    shot('07_CabinMockup.png', (KX + 0.5, 0.45, 1.75), (KX + 7.0, -0.55, 1.0), 18)
if not ONLY or ONLY == 'PassengerMoods':
    scene.render.resolution_x, scene.render.resolution_y = 960, 600
    shot('_m1.png', (MX, -3.3, 0.95), (MX, 0, 0.72), 50)
    shot('_m2.png', (MX + 4 - 1.7, -2.5, 1.45), (MX + 4 - 0.05, -0.3, 0.62), 35)
    shot('_m3.png', (MX - 2.4, 9.0, 1.75), (MX - 0.25, 10.66, 1.15), 32)
    shot('_m4.png', (MX - 0.62, 20.15, 1.42), (MX, 20.15, 1.0), 55)
    contact_sheet(['_m1.png', '_m2.png', '_m3.png', '_m4.png'], 2, '09_PassengerMoods.png', '09_PassengerMoods_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
if not ONLY or ONLY == 'FlightDeck':
    for x_, z_, e_ in ((FDX - 1.5, 3.0, 260), (FDX - 5.5, 3.0, 260), (FDX - 0.7, 2.6, 90)):
        pl = bpy.data.lights.new(f'DeckLamp{x_}', 'POINT'); pl.energy = e_; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = (x_, 0, z_)
    scene.render.resolution_x, scene.render.resolution_y = 800, 500
    E = FDB @ fd_sock('SM_FlightDeck_Console', 'PilotSeat') @ fd_sock('SM_FlightDeck_PilotSeat', 'PilotEye')
    EYE = tuple(E.translation)
    tiles = []

    def fshot(loc, target, lens):
        tiles.append(f'_fd{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens)

    fshot((FDX - 2.7, -1.6, 2.15), (FDX - 0.25, 0.25, 0.85), 20)            # 3/4 overview
    for o in FD_MAIN['auto']:
        o.hide_render = not o.hide_render                                  # AUTO on for the door view
    fshot((FDX - 6.6, -0.7, 1.65), (FDX - 0.5, 0.0, 0.9), 30)               # from the cabin door, about 6 m
    for o in FD_MAIN['auto']:
        o.hide_render = not o.hide_render
    fshot((FDX - 3.2, 1.3, 1.75), (FDX + 0.5, 0.0, 1.55), 24)               # nose wall and windshield frame
    fshot((FDX - 1.5, -0.6, 1.5), (FDX - 0.1, 0.15, 0.88), 24)              # over the pilot's right shoulder
    fshot((FDX - 2.6, 1.0, 1.55), (FDX - 1.1, 0.0, 0.85), 32)               # seat from behind (badge, card)
    fshot((FDX - 0.75, 0.72, 1.4), (FDX - 0.24, 0.72, 0.66), 32)            # left wing: key, gyro, belt plate
    fshot((FDX - 6.5, 51.9, 0.65), (FDX - 6.45, 50, 0.55), 30)             # yoke pulled back -12
    fshot((FDX + 5.5, 51.9, 0.65), (FDX + 5.55, 50, 0.55), 30)             # yoke forward +10 (knee clearance)
    fshot((FDX - 1.7, 20.4, 1.0), (FDX, 20.4, 0.9), 45)                     # roll -40 / +40
    fshot((FDX - 0.95, 25.15, 1.35), (FDX, 24.3, 0.86), 35)                 # throttle idle / cruise / full
    fshot((FDX - 0.62, 28.2, 1.2), (FDX, 28.2, 0.82), 50)                   # AUTO off / on
    fshot((FDX - 1.35, 32.03, 1.40), (FDX, 32.03, 0.9), 35)                 # course ball attitudes
    fshot((FDX - 0.95, 35.99, 1.25), (FDX - 0.04, 35.99, 0.95), 40)         # OFF COURSE lamp off / on
    for y0 in (40.0, 44.0):                                                 # speed, fuel: empty / half / full
        fshot((FDX - 0.9, y0, 0.89 + 0.18), (FDX, y0, 0.89), 35)
    FD_RETICLE.hide_render = False
    fshot(EYE, (FDX + 0.6, 0.15, 1.17), 40)                                 # the reticle, placed (shown for this shot)
    contact_sheet(tiles, 4, '10_FlightDeck.png', '10_FlightDeck_Gray.png')
    # pilot's eye: 90 deg horizontal FOV, 16:9
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    FD_RETICLE.hide_render = True
    eye_tiles = []
    for k, (pitch_, depot) in enumerate(((0, False), (-8, False), (-8, True))):
        FD_DEPOT.hide_render = not depot
        FD_RETICLE.hide_render = not depot                                  # third shot: reticle on the pale hull
        eye_tiles.append(f'_fe{k}.png')
        cam_d.sensor_fit = 'HORIZONTAL'
        tgt = Vector(EYE) + Vector((math.cos(math.radians(pitch_)), 0, math.sin(math.radians(pitch_))))
        cam.location = EYE
        cam.rotation_euler = (tgt - Vector(EYE)).to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(90)
        scene.render.filepath = os.path.join(OUT, 'Renders', eye_tiles[-1])
        bpy.ops.render.render(write_still=True)
    cam_d.sensor_fit = 'AUTO'
    contact_sheet(eye_tiles, 1, '11_FlightDeck_PilotEye.png', '11_FlightDeck_PilotEye_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
print('ASSETS', len(ASSETS))
