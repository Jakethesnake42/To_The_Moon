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
    ('GoGreen_Lamp', '1DB07A', 0.5, 0, 1),  # 23: F3 round 2 fix 1, the lit green lamps on MI_Palette_Lamp (hull board
                                            # _Ok, AUTO cap On): the tonemapper lifts GoGreen_Glow's low channel to cyan
]
# APPEND ONLY: every mesh's UVs point at a cell index, so never reorder or remove a swatch.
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
# F3 round 3 fix R3-1: the green cap is the GoGreen_Lamp cell on MI_Palette_Lamp (GoGreen_Glow on MI_Palette 6x lit
# cyan-white with a halo). Shared by the launch-ready, preflight-signed and arrival buttons.
for nm, c in (('SM_Ctrl_Button_Cap_Green', 'GoGreen_Lamp'), ('SM_Ctrl_Button_Cap_HiVis', 'HiVisYellow')):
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
# Collision is a thick block sunk into the floor (top flush with the plate at 0.015, bottom at -0.185), not a
# 1.5 cm plate: a thin plate floating over the hold floor let a bag get squeezed through both (Docs/Gotchas.md).
rf.col((2.0, 1.5, 0.20), (0, 0, -0.085))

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
# F3 round 2 fix 1: the lit cap is the GoGreen_Lamp cell (matches the hull board's _Ok lens on the same deck)
auto_cap('SM_FlightDeck_AutoCap_On', 'GoGreen_Lamp', 'Ink', 'on (Go Green lamp cell GoGreen_Lamp, Ink legend, MI_Palette_Lamp)')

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
    if icon:                                    # the hull dial adds its own (concave) icon after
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

# ================================================================ 9. DAMAGE ZONES
# Brief: Docs/Art/DamageZones_Brief.md (milestone 4F, stage F3), with the design answers in Docs/ShipFlightDamage_Plan.md
# "F3 art calls": the windshield patch exists, junk is an overlay (three separate meshes), no aft board, and the crew
# bolts the popped tie-down back in F5 (so its D-ring stays Hi-Vis). The brief is in cm, this script in metres.
# Mesh swaps plus mesh decals, never deformation: every state is a sibling mesh at its zone's pivot. Damage geometry
# (dents, petals, cracks, flames) is hard-edged and flat-shaded (FLAT); intact parts keep the kit's smoothing.
SECTION = 'DamageZones'
FLAT = {'smooth_angle': 1}
# face frame (x = reader's right, y = up, z = out) -> socket frame (+X out of the face, +Z up, +Y = reader's right)
OUTX = Matrix(((0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 0), (0, 0, 0, 1)))
DZR = __import__('random').Random(31)           # own generator: the jagged shapes are the same on every rebuild
C45 = math.sqrt(0.5)


def ccw(pts):
    n = len(pts)
    a = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))
    return list(pts) if a > 0 else list(reversed(pts))


def poly_area(pts):
    n = len(pts)
    return abs(sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))) / 2


def offset_poly(pts, d):
    """Miter offset of a CCW polygon: d > 0 grows it, d < 0 shrinks it (sharp spikes clamp at 3x d)."""
    n, out = len(pts), []
    for i in range(n):
        p0, p1, p2 = Vector(pts[i - 1]), Vector(pts[i]), Vector(pts[(i + 1) % n])
        e1, e2 = (p1 - p0).normalized(), (p2 - p1).normalized()
        n1, n2 = Vector((e1.y, -e1.x)), Vector((e2.y, -e2.x))
        m = n1 + n2
        m = m.normalized() if m.length > 1e-6 else n1
        out.append(tuple(p1 + m * (d / max(m.dot(n1), 0.34))))
    return out


def bm_extrude(pts, z0, z1, cham=0.0, back=True):
    """Any simple 2D polygon (convex or not) extruded from z0 to z1, caps ear-clipped. cham: a 45 deg chamfer of that
    size round the front (z1) edge only: the kit's bevel on intact plates at a fraction of bevel_sharp's tris.
    back=False leaves out the z0 cap (a face against a wall or seat; never on a boolean operand)."""
    pts = ccw(pts)
    n = len(pts)
    bm = bmesh.new()
    lo = [bm.verts.new((x, y, z0)) for x, y in pts]
    hi = [bm.verts.new((x, y, z1 - cham)) for x, y in pts]
    caps = [bm.faces.new(list(reversed(lo)))] if back else []
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    if cham > 0:
        top = [bm.verts.new((x, y, z1)) for x, y in offset_poly(pts, -cham)]
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((hi[i], hi[j], top[j], top[i]))
        caps.append(bm.faces.new(top))
    else:
        caps.append(bm.faces.new(hi))
    bmesh.ops.triangulate(bm, faces=caps, quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bm.normal_update()
    return bm


def bm_flat_tri(polys, z=0.0):
    """Flat single-sided faces facing +Z from any simple polygons (concave ones ear-clipped)."""
    bm = bm_flat_polys([ccw(p) for p in polys], z)
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    return bm


def flat2(polys):
    """Two-sided flat polygons in XY (front +Z, back -Z): particle meshes seen from any side."""
    bm = bmesh.new()
    for p in polys:
        p = ccw(p)
        bm.faces.new([bm.verts.new((x, y, 0)) for x, y in p])
        bm.faces.new([bm.verts.new((x, y, 0)) for x, y in reversed(p)])
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    bm.normal_update()
    return bm


def bm_tris(polys):
    """Faces from 3D point lists, as given (winding sets the facing)."""
    bm = bmesh.new()
    for p in polys:
        bm.faces.new([bm.verts.new(tuple(q)) for q in p])
    bm.normal_update()
    return bm


def stroke(pts, w, closed=False):
    """Straight-segment stroke: one quad per segment, each run w/2 past its ends so the joints close."""
    segs = list(zip(pts, pts[1:])) + ([(pts[-1], pts[0])] if closed else [])
    out = []
    for a_, b_ in segs:
        d = (Vector(b_) - Vector(a_)).normalized() * (w / 2)
        out.append(poly_beam(tuple(Vector(a_) - d), tuple(Vector(b_) + d), w))
    return out


def arc_pts(cx, cy, r, a0, a1, n):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n)))
            for k in range(n + 1)]


def resample(poly, step):
    """Points every `step` along a closed polyline."""
    pts, out, t = poly + poly[:1], [], 0.0
    for a_, b_ in zip(pts, pts[1:]):
        A, B = Vector(a_), Vector(b_)
        L = (B - A).length
        while t < L:
            out.append(tuple(A + (B - A) * (t / L)))
            t += step
        t -= L
    return out


def text_left(asset, s, cap, sw, frame, x=0.0, y=0.0, z=0.0, max_w=None, res=None):
    """Baked text, left-aligned at x. Returns its width."""
    b = bm_text(s, cap, max_w, res)
    xs = [v.co.x for v in b.verts]
    asset.add(b, sw, mat=frame @ T(x - min(xs), y, z))
    return max(xs) - min(xs)


def tape3d(asset, pts, wdir, w, sw, frame, lift=0.0008):
    """Tape w wide along a 3D polyline (frame coords): one flat quad per segment facing d x wdir, lifted off it."""
    wd, quads = Vector(wdir).normalized(), []
    for a_, b_ in zip(pts, pts[1:]):
        a_, b_ = Vector(a_), Vector(b_)
        d = (b_ - a_).normalized()
        nrm = d.cross(wd).normalized()
        side = nrm.cross(d).normalized() * (w / 2)
        quads.append([p + nrm * lift for p in (a_ - side, b_ - side, b_ + side, a_ + side)])
    asset.add(bm_tris(quads), sw, mat=frame)


def sock_xz(loc, X, Z):
    """Socket matrix from its +X and +Z directions (asset space)."""
    X, Z = Vector(X).normalized(), Vector(Z).normalized()
    m = Matrix((X, Z.cross(X), Z)).transposed().to_4x4()
    m.translation = loc
    return m


# ---------------------------------------------------------------- 1. Hull Status Board (pivot back centre, panel frame)
# Mount: SM_FlightDeck_NoseBulkhead SOCKET_HullBoard: +Z out toward the cabin (tilted 15 deg down), +X up the board,
# +Y = the pilot's left. Face drawing frame HB_F: x = u (the pilot's right = -Y), y = v (up = +X), z out.
HB_F = R(0, 0, -90)
HB_FACE, HB_SEAT = 0.075, 0.081         # Ink face (0.5 cm behind the 8 cm bezel front); lens seat face = socket plane
HB_ZONES = [('Nose', (0.0, 0.114)), ('CabinPort', (-0.065, 0.038)), ('CabinStarboard', (0.065, 0.038)),
            ('Hold', (0.0, -0.036)), ('EngineBay', (0.0, -0.114)), ('ThrusterPort', (-0.34, -0.075)),
            ('ThrusterStarboard', (0.34, -0.075)), ('Antenna', (0.17, 0.105))]
SHIP_FUSE = [(-0.075, -0.138), (0.075, -0.138)] + arc_pts(0, 0.069, 0.075, 0, 180, 8)      # bullet, nose up
SHIP_WINGS = [[(s * 0.075, 0.03), (s * 0.34, -0.05), (s * 0.34, -0.10), (s * 0.075, -0.09)] for s in (-1, 1)]
SHIP_PODS = [rrect(0.06, 0.11, 0.025, 2, s * 0.34, -0.075) for s in (-1, 1)]
# lens marks in cm (u, v), drawn on the lens face: the "!" and the three-tongue flame
EXCL_CM = [[(-0.3, -0.35), (0.3, -0.35), (0.42, 1.3), (-0.42, 1.3)], rect(-0.32, -1.18, 0.32, -0.56)]
FLAME_CM = (arc_pts(0, -0.55, 0.85, 200, 340, 5)
            + [(0.78, 0.05), (0.62, 0.85), (0.30, 0.35), (0.05, 1.45), (-0.27, 0.40), (-0.62, 0.95), (-0.80, 0.05)])
LENS_SW = {'Off': 'Ink',                # art-director review fix 1: a dead bulb at the face's value (was Panel Slate)
            'Ok': 'GoGreen_Lamp',       # F3 round 2 fix 1 (was GoGreen_Glow, which lit up pale cyan in UE)
            'Dent': 'ShuttleOrange_Glow', 'Patch': 'ShuttleOrange_Glow',
           'Hole': 'HazardRed_Glow', 'Fire': 'HazardRed_Glow'}


def bitten(R_, r_, n_main=13, n_bite=4):
    """Circle r R_ with a round bite (r r_) centred on its rim at 45 deg up-right (u+, v+)."""
    al = math.degrees(math.acos(1 - r_ * r_ / (2 * R_ * R_)))
    C = Vector((R_ * C45, R_ * C45))
    pts = arc_pts(0, 0, R_, 45 + al, 405 - al, n_main)           # main rim, CCW from the bite's top edge round to its foot
    p1, p2 = Vector(pts[-1]), Vector(pts[0])
    b1 = math.degrees(math.atan2(p1.y - C.y, p1.x - C.x))
    b2 = math.degrees(math.atan2(p2.y - C.y, p2.x - C.x))
    d = (b2 - b1) % 360
    mid = C + r_ * Vector((math.cos(math.radians(b1 + d / 2)), math.sin(math.radians(b1 + d / 2))))
    if mid.length > R_:                                         # take the bite arc that runs inside the lens
        d -= 360
    return pts + [(C.x + r_ * math.cos(math.radians(b1 + d * k / (n_bite + 1))),
                   C.y + r_ * math.sin(math.radians(b1 + d * k / (n_bite + 1)))) for k in range(1, n_bite + 1)]


def lens_outline(kind, s=1.0):
    if kind == 'Dent':
        return bitten(0.022 * s, 0.010 * s)
    if kind in ('Hole', 'Fire'):
        return rot2(rtri(0.054 * s, 0.004 * s, 3), 90)          # up-pointing triangle, side 5.4, corners r 0.4
    return ngon(0.022 * s, 16)


def lens_marks(kind, s=1.0):
    k = 0.01 * s
    if kind == 'Patch':
        return [strip2d((0, 0), 0.036 * s, 0.006 * s, (C45, C45)), strip2d((0, 0), 0.036 * s, 0.006 * s, (C45, -C45))]
    if kind == 'Hole':
        return [[(x * k, y * k) for x, y in p] for p in EXCL_CM]
    if kind == 'Fire':
        return [[(x * k, (y - 0.1) * k) for x, y in FLAME_CM]]
    return []


hb = Asset('SM_HullBoard', 'Hull Status Board: 1960s light-up mimic board, 1.20 x 0.35 x 0.07 slate housing, chrome bezel, Ink face with the shuttle drawn in a thin Regolith line (nose up, port on the pilot\'s left), a chrome lamp seat per zone with SOCKET_Zone_<Id>, HULL / STATUS header with the G badge, OK / DENT / PATCH / HOLE / FIRE legend, taped PASSENGERS CAN SEE THIS / KEEP SMILING card. Pivot at the back centre; mount at SM_FlightDeck_NoseBulkhead SOCKET_HullBoard (+Z out, +X up, +Y = the pilot\'s left). One UCX box.')
_bo, _bi = rrect(1.20, 0.35, 0.06, 4), rrect(1.15, 0.30, 0.035, 4)
hb.add(bm_extrude(_bo, 0.0, 0.07, back=False), 'PanelSlate', mat=HB_F)
hb.add(bm_band(_bo + _bo[:1], _bi + _bi[:1], 0.07, 0.08), 'ChromeTrim', mat=HB_F)
hb.add(bm_flat_polys([rect(-0.575, -0.15, 0.575, 0.15)], HB_FACE), 'Ink', mat=HB_F)
_ol = (stroke(SHIP_FUSE, 0.006, True) + [q for w_ in SHIP_WINGS for q in stroke(w_, 0.006)]
       + [q for p_ in SHIP_PODS for q in stroke(p_, 0.006, True)] + stroke([(0, -0.06), (0, -0.138)], 0.006)
       + stroke([(0.05, 0.08), (0.15, 0.105)], 0.006) + stroke(arc_pts(0.17, 0.105, 0.036, 120, 240, 4), 0.006))
hb.add(bm_flat_polys(_ol, HB_FACE + 0.002), 'Regolith', mat=HB_F)
badge(hb, 0.035, HB_F @ T(-0.475, 0.085, HB_FACE))   # GIBBY: one-line swap for the real head later
text(hb, 'HULL', 0.032, 'HullCream', HB_F, -0.475, 0.01, HB_FACE + 0.0005, max_w=0.17, res=2)
text(hb, 'STATUS', 0.032, 'HullCream', HB_F, -0.475, -0.05, HB_FACE + 0.0005, max_w=0.17, res=2)
_lg = 0.013 / 0.022                                     # legend symbols 2.6 across
for k_, (kind, word) in enumerate((('Ok', 'OK'), ('Dent', 'DENT'), ('Patch', 'PATCH'), ('Hole', 'HOLE'), ('Fire', 'FIRE'))):
    v_ = 0.11 - 0.055 * k_
    LF = HB_F @ T(0.43, v_, 0)
    # legend dot: the lens's unlit base swatch (GoGreen, ShuttleOrange, HazardRed), never a glow or lamp cell
    hb.add(bm_flat_tri([lens_outline(kind, _lg)], HB_FACE + 0.0005), LENS_SW[kind].split('_')[0], mat=LF)
    if lens_marks(kind, _lg):
        hb.add(bm_flat_tri(lens_marks(kind, _lg), HB_FACE + 0.001), 'Ink', mat=LF)
    w_ = text_left(hb, word, 0.018, 'Regolith', HB_F, 0.465, v_, HB_FACE + 0.0005, res=2)
    if kind in ('Hole', 'Fire'):                        # three short ticks: "this one blinks"
        hb.add(bm_flat_polys([rot2(rect(0.0, -0.0007, 0.006, 0.0007), g, 0.465 + w_ + 0.004, v_)
                              for g in (35, 0, -35)], HB_FACE + 0.0005), 'Regolith', mat=HB_F)
for zid, (u_, v_) in HB_ZONES:                          # lamp seats: slate disc in a chrome ring, 0.6 proud
    hb.add(bm_disc(0.0245, 16), 'PanelSlate', mat=HB_F @ T(u_, v_, HB_FACE + 0.0003))
    hb.add(bm_lathe_open([(0.024, 0.0), (0.0265, 0.006), (0.029, 0.0)], 16), 'ChromeTrim',
           mat=HB_F @ T(u_, v_, HB_FACE))
    hb.socket('Zone_' + zid, mat=T(*(HB_F @ Vector((u_, v_, HB_SEAT)))))   # +Z out, +X up (board axes)
# Reality: the card is three lines, 18 x 6.5 (the brief's 16 x 5 cannot hold its words at cap 1.4)
RC = HB_F @ T(0.485, -0.168, 0.0815) @ R(0, 0, -3)
hb.add(bm_flat_polys([rect(-0.09, -0.0325, 0.09, 0.0325)]), 'HullCream', mat=RC)
for k_, line in enumerate(('PASSENGERS CAN', 'SEE THIS', 'KEEP SMILING')):
    text(hb, line, 0.014, 'Ink', RC, 0, 0.018 - 0.019 * k_, 0.0005, max_w=0.165, res=2)
for cx_, g in ((-0.092, 35), (0.092, -35)):
    hb.add(bm_flat_polys([rot2(rect(-0.007, -0.016, 0.007, 0.016), g, cx_, 0.032)], 0.001), 'Regolith', mat=RC)
hb.col((0.35, 1.20, 0.08), (0, 0, 0.04))

for kind, sw in LENS_SW.items():
    what = {'Off': 'off: Ink circle, a dead bulb at the face value (board unpowered, or the dark half of a blink)',
            'Ok': 'intact or fixed: Go Green lamp circle (GoGreen_Lamp cell), steady', 'Dent': 'dented: Shuttle Orange glow circle with a round bite at 45 deg up-right, steady',
            'Patch': 'patched: Shuttle Orange glow circle with an Ink tape cross 2 mm proud, steady',
            'Hole': 'holed or broken: Hazard Red glow triangle (side 5.4) with an Ink "!", pulses 1 Hz (0.7 s on / 0.3 s _Off)',
            'Fire': 'on fire: Hazard Red glow triangle with an Ink flame, flashes 2.5 Hz (0.2 s on / 0.2 s _Off)'}[kind]
    ln = Asset('SM_HullBoard_Lens_' + kind, f'Hull Status Board lens, {what}. 1.0 thick, 0.3 chamfer; Ink marks are separate proud faces (never glow). Pivot = the lens seat centre at SOCKET_Zone_<Id>, +Z out, +X up.' + ('' if kind == 'Off' else ' MI_Palette_Lamp.') + ' No collision.', nocol=True)
    ln.add(bm_extrude(lens_outline(kind), 0.0, 0.010, cham=0.003, back=False), sw, mat=HB_F)   # back sits on the seat
    for p_ in lens_marks(kind):
        ln.add(bm_extrude(p_, 0.0095, 0.012), 'Ink', mat=HB_F)

# ---------------------------------------------------------------- 2. hull dial (third face of the speed / fuel family)
# F3 round 2 fix 3: at 90 cm the 2.5 cm outline ship (with pods and fin) read as a crossed wrench. The icon is now one
# solid Ink dart: the board's bullet fuselage and delta wings as a single polygon, nose up, no pods or fin, 3.0 tall x
# 3.4 wide, centred 3.6 above the hub (dial_face's icon frame). Points in cm, CCW, bounding box centred on (0, 0).
_DART_FW = 0.55                                         # fuselage half width; nose arc of that radius, top at +1.5
HULL_DART = [(x * 0.01, y * 0.01) for x, y in
             [(_DART_FW, -1.5), (_DART_FW, -1.1), (1.7, -1.4), (1.7, -1.0), (_DART_FW, 0.35)]
             + arc_pts(0, 1.5 - _DART_FW, _DART_FW, 0, 180, 6)
             + [(-_DART_FW, 0.35), (-1.7, -1.0), (-1.7, -1.4), (-_DART_FW, -1.1), (-_DART_FW, -1.5)]]
hdf = dial_face('SM_FlightDeck_DialFace_Hull', "Hull dial: as the speed dial with Hazard Red 0-25% (Ink triangle) and Go Green 85-100% (Ink dot) bands, 9 ticks, HULL under the hub, TOW at the empty end, a solid Ink dart icon (the board's fuselage and delta wings as one polygon, nose up, 3.0 tall x 3.4 wide, 3.6 above the hub). Value = hull integrity (1 = intact); needle angle = 135 - 270 x value (UE yaw -135 + 270 x value). 12 o'clock = local +X. Pivot at the face back centre, +Z out; SOCKET_Needle at (0, 0, 0.05) for the shared SM_FlightDeck_DialNeedle. Mount at console SOCKET_Slot_HullDial (replaces the blank plate). No collision.",
                [(0.0, 0.25, 'HazardRed', 'tri'), (0.85, 1.0, 'GoGreen', 'dot')], 'HULL', [])
hdf.add(bm_flat_tri([HULL_DART]), 'Ink', mat=T(0, 0, 0.0405) @ R(0, 0, -90) @ T(0, 0.036, 0))   # concave: ear-clipped
text(hdf, 'TOW', 0.018, 'Ink', T(0, 0, 0.0405) @ R(0, 0, -90), -0.014, -0.071, 0.0, max_w=0.05, res=2)

# ---------------------------------------------------------------- 3. wall zone panel (cabin port / starboard, hold)
# Wall frame (all five panels and the dado vent): pivot at floor level on the wall's inner face line at the bay centre
# (the porthole's x), +X along the ship, +Y into the cabin, +Z up. The panel is flat on the chord of the hold wall's
# first two 15 deg facets (z 1.40 -> 2.40), 15 deg back from vertical. Panel face frame WP_F: x = reader's right
# (-X), y = up the slope, z = out of the face (into the cabin, tipped 15 deg down); origin on the chord at z 1.40.
_c15, _s15 = math.cos(math.radians(15)), math.sin(math.radians(15))
WP_W = 1.80
WP_H = math.hypot(ARC_R * (1 - math.cos(math.radians(30))), ARC_R * math.sin(math.radians(30)))   # 1.035
WP_F = Matrix(((-1, 0, 0, 0), (0, _s15, _c15, 0), (0, _c15, -_s15, WALL_H), (0, 0, 0, 1)))
WP_T = 0.025                                            # plate thickness: the face plane
WP_HOLE = (0.0, 0.4 * WP_H)                             # hole point, 40% up: wall (0, 0.131, 1.794)
WP_OUT = rrect(WP_W, WP_H, 0.08, 3, 0, WP_H / 2)
WP_SCREWS = [(x_, y_) for y_ in (0.02, WP_H - 0.02) for x_ in (-0.675, -0.225, 0.225, 0.675)] + [(-0.88, WP_H / 2), (0.88, WP_H / 2)]
WP_GONE = [(-0.225, 0.02), (0.225, 0.02)]               # the two screws nearest the dent: popped
WP_CHEEK = [(0.0, WALL_H), (ARC_R * (1 - _c15), WALL_H + ARC_R * _s15), (ARC_R * (1 - math.cos(math.radians(30))), WALL_H + ARC_R * 0.5)]


def wp_base(a, gone=False, plate=None):
    """Plate (or a given plate bmesh, e.g. with the hole cut), slate lip, screws, end cheeks, sockets Hole and Label."""
    if plate is None:
        a.add(bm_extrude(WP_OUT, 0.0, WP_T, cham=0.01, back=False), 'HullCream', mat=WP_F)
    else:
        a.add(plate, None, mat=WP_F, keep_uv=True)
    lo_, li_ = rrect(1.78, WP_H - 0.02, 0.07, 3, 0, WP_H / 2), rrect(1.74, WP_H - 0.06, 0.05, 3, 0, WP_H / 2)
    a.add(bm_band(lo_ + lo_[:1], li_ + li_[:1], WP_T, WP_T + 0.005), 'PanelSlate', mat=WP_F)
    for p_ in WP_SCREWS:
        if gone and p_ in WP_GONE:
            a.add(bm_disc(0.012, 12), 'Ink', mat=WP_F @ T(p_[0], p_[1], WP_T + 0.0052))
        else:
            a.add(bm_lathe_open([(0, 0.005), (0.015, 0)], 12), 'ChromeTrim', mat=WP_F @ T(p_[0], p_[1], WP_T + 0.005))
    for sx in (-1, 1):                                  # end cheeks: close the gap to the faceted wall behind
        a.add(bm_prism(WP_CHEEK, sx * 0.875 - 0.005, sx * 0.875 + 0.005), 'PanelSlate', mat=YZ_X)
    a.socket('Hole', mat=WP_F @ T(WP_HOLE[0], WP_HOLE[1], WP_T) @ OUTX)
    # Label on the reader's LEFT end (wall x +0.72; the brief's -72 is the right end, where a left-aligned label runs off)
    a.socket('Label', mat=WP_F @ T(-0.72, 0.11, WP_T + 0.001) @ OUTX)


_bj = [DZR.uniform(0.92, 1.06) for _ in range(8)]
WP_BULGE = [(WP_HOLE[0] + 0.28 * _bj[k] * math.cos(math.radians(22.5 + 45 * k)),
             WP_HOLE[1] + 0.19 * _bj[k] * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
WP_PEAK = Vector((WP_HOLE[0] - 0.02, WP_HOLE[1] + 0.012, WP_T + 0.05))


def crease(a, pts, w, frame, sw='Ink', lift=0.0015):
    """Flat strip w wide along a 3D polyline lying on a surface (frame coords), its width kept parallel to frame XY."""
    quads = []
    for a_, b_ in zip(pts, pts[1:]):
        a_, b_ = Vector(a_), Vector(b_)
        d = (b_ - a_).normalized()
        side = d.cross(Vector((0, 0, 1))).normalized() * (w / 2)
        q = [a_ - side - d * (w / 2), b_ - side + d * (w / 2), b_ + side + d * (w / 2), a_ + side - d * (w / 2)]
        if (q[1] - q[0]).cross(q[3] - q[0]).z < 0:
            q.reverse()
        quads.append([v + Vector((0, 0, lift)) for v in q])
    a.add(bm_tris(quads), sw, mat=frame)


_mj = [DZR.uniform(0.85, 1.15) for _ in range(8)]


def wp_bulge(a):
    """Dent pushed into the cabin: a crumpled faceted bulge 56 x 38, 5 proud at the peak. Two rings: the outer flank rises
    steeply to a shoulder ring 3.6 proud at 55% (so the flanks catch and lose the light: it reads in grey), then a low
    cone to the peak. F3 round 2 fix 2 (the dent was a faint smudge at 4-6 m in UE): the whole inner cone inside the
    shoulder ring is bare slate (all eight facets, about 31 x 21, a third of the bulge; was two), and the two Ink creases
    are 1.0 wide (was 0.5), each running edge to edge across the bulge. Same tris."""
    b = [Vector((x, y, WP_T)) for x, y in WP_BULGE]
    m = [Vector((WP_PEAK.x + (bk.x - WP_PEAK.x) * 0.55, WP_PEAK.y + (bk.y - WP_PEAK.y) * 0.55, WP_T + 0.036 * _mj[k]))
         for k, bk in enumerate(b)]
    for k in range(8):
        j = (k + 1) % 8
        a.add(bm_tris([[b[k], b[j], m[j]], [b[k], m[j], m[k]]]), 'HullCream', mat=WP_F, **FLAT)
        a.add(bm_tris([[m[k], m[j], WP_PEAK]]), 'PanelSlate', mat=WP_F, **FLAT)
    for i, j in ((0, 4), (2, 6)):                       # bulge edge -> shoulder -> peak -> shoulder -> bulge edge
        crease(a, [b[i], m[i], WP_PEAK, m[j], b[j]], 0.010, WP_F)


_hj = [DZR.uniform(0.9, 1.0) for _ in range(26)]
HOLE_PTS = [(WP_HOLE[0] + 0.25 * (1.0 if k % 2 == 0 else 0.72) * _hj[k] * math.cos(math.pi * k / 13),
             WP_HOLE[1] + 0.15 * (1.0 if k % 2 == 0 else 0.72) * _hj[k] * math.sin(math.pi * k / 13)) for k in range(26)]


def wp_plate_holed():
    """The plate with the jagged 50 x 30 opening cut through; the cut walls are lined in Panel Slate (torn edges)."""
    plate = bm_uv(bm_extrude(WP_OUT, 0.0, WP_T, cham=0.01), 'HullCream')
    return bool_cut(plate, [bm_uv(bm_extrude(HOLE_PTS, -0.01, WP_T + 0.01), 'PanelSlate')])


def wp_hole(a, lift=None):
    """Void, stars, creases and seven petals. lift None = bent into the cabin 6-12 proud; a number = hammered flat."""
    a.add(bm_flat_tri([offset_poly(ccw(HOLE_PTS), 0.004)], 0.0015), 'DeepSpaceGlass', mat=WP_F)
    for sx_, sy_ in ((-0.12, 0.03), (-0.05, -0.06), (0.02, 0.05), (0.08, -0.03), (0.13, 0.045)):
        a.add(bm_flat_polys([rot2(rect(-0.005, -0.005, 0.005, 0.005), 45, WP_HOLE[0] + sx_, WP_HOLE[1] + sy_)], 0.002),
              'Starlight', mat=WP_F)
    for g in (22.5, 202.5, 112.5, 292.5):               # the dent's creases, run out from the torn edge
        c_, s_ = math.cos(math.radians(g)), math.sin(math.radians(g))
        p0 = (WP_HOLE[0] + 0.25 * c_, WP_HOLE[1] + 0.15 * s_)
        p1 = (WP_HOLE[0] + 0.34 * c_, WP_HOLE[1] + 0.22 * s_)
        a.add(bm_extrude(poly_beam(p0, p1, 0.005), WP_T, WP_T + 0.002), 'Ink', mat=WP_F)
    c = Vector((WP_HOLE[0], WP_HOLE[1], WP_T))
    for j, i in enumerate((0, 2, 4, 6, 8, 10, 12)):
        b1, b2 = Vector((*HOLE_PTS[2 * i], WP_T)), Vector((*HOLE_PTS[2 * i + 1], WP_T))
        if lift is None:
            tip = b2 + (c - b2) * 0.30 + Vector((0, 0, 0.06 + 0.06 * ((j * 0.37) % 1.0)))
        else:
            tip = b2 + (c - b2) * 0.45 + Vector((0, 0, lift))
        n_ = (b2 - b1).cross(tip - b1).normalized()
        if n_.z < 0:
            b1, b2 = b2, b1
            n_ = -n_
        th = n_ * 0.003
        prism = bm_tris([[b1, b2, tip], [b1 - th, tip - th, b2 - th], [b1, b1 - th, b2 - th, b2],
                         [b2, b2 - th, tip - th, tip], [tip, tip - th, b1 - th, b1]])
        bmesh.ops.recalc_face_normals(prism, faces=prism.faces)
        a.add(prism, 'PanelSlate', mat=WP_F, **FLAT)                                  # back and torn edges
        a.add(bm_tris([[b + n_ * 0.0003 for b in (b1, b2, tip)]]), 'HullCream', mat=WP_F, **FLAT)   # painted front


WP_PATCH = WP_F @ T(WP_HOLE[0], WP_HOLE[1], WP_T + 0.015) @ R(0, 0, 4)   # patch plate frame: 1.5 off the face, 4 deg


def wp_patch(a, tape=True):
    a.add(bm_extrude(rrect(0.60, 0.60, 0.04, 3), 0.0, 0.012), 'PanelSlate', mat=WP_PATCH)
    for i_, p_ in enumerate(resample(rrect(0.612, 0.612, 0.046, 3), 0.04)):        # weld bead: faceted chrome lumps
        a.add(bm_lathe_open([(0, 0.018), (0.01, 0)], 3), 'ChromeTrim', mat=WP_PATCH @ T(p_[0], p_[1], -0.015) @ R(0, 0, 37 * i_), **FLAT)
    text(a, 'TEMPORARY PATCH', 0.035, 'HullCream', WP_PATCH, 0, 0.03, 0.0125, max_w=0.54, res=2)
    text(a, 'WARRANTY VOID IF HIT', 0.016, 'HullCream', WP_PATCH, 0, -0.025, 0.0125, max_w=0.54, res=2)
    if tape:                                            # the welder ran out: two strips of tape over one corner
        tape3d(a, [(0.19, 0.25, 0.012), (0.30, 0.25, 0.012), (0.325, 0.25, -0.0148), (0.40, 0.25, -0.0148)],
               (0, 1, 0), 0.05, 'Regolith', WP_PATCH)
        tape3d(a, [(0.25, 0.17, 0.012), (0.25, 0.30, 0.012), (0.25, 0.325, -0.0148), (0.25, 0.39, -0.0148)],
               (-1, 0, 0), 0.05, 'Regolith', WP_PATCH)


wi = Asset('SM_Zone_WallPanel_Intact', 'Wall zone panel, intact: flat Hull Cream access plate 1.80 x 1.035 (corner r 0.08, 2.5 cm, 1 cm chamfer) on the chord of the hold wall\'s first two arc facets (z 1.40-2.40, 15 deg back), slate lip, 10 chrome screws, slate end cheeks to the wall. Nothing marks the hole point. Pivot at floor level on the wall\'s inner face at the bay centre; +X along the ship, +Y into the cabin, +Z up. SOCKET_Hole (1.80 m up, +X out of the face), SOCKET_Label (TextRender, Ink cap 4: CABIN PORT / CABIN STBD / HOLD). No collision.', nocol=True)
wp_base(wi)
wd = Asset('SM_Zone_WallPanel_Dented', 'Wall zone panel, dented: the intact panel with a flat-shaded 8-facet bulge 56 x 38, 5 cm proud, round SOCKET_Hole, two 1 cm Ink creases edge to edge over the peak, the whole inner cone (inside the 3.6-proud shoulder ring, 8 facets) bare Panel Slate, the two nearest screws popped (Ink holes). Same pivot and sockets as _Intact. No collision.', nocol=True)
wp_base(wd, gone=True)
wp_bulge(wd)
wh = Asset('SM_Zone_WallPanel_Holed', 'Wall zone panel, holed: the plate torn open (jagged 50 x 30, 13 zigzags, slate torn edges), seven long thin petals bent into the cabin 6-12 cm (cream front, slate back), Deep Space void with five Starlight stars at the plate\'s back, Ink creases, the two screws popped. NS_Hiss at SOCKET_Hole. Same pivot and sockets as _Intact. No collision.', nocol=True)
wp_base(wh, gone=True, plate=wp_plate_holed())
wp_hole(wh)
wpp = Asset('SM_Zone_WallPanel_Patched', 'Wall zone panel, patched from inside: _Holed with the petals hammered back (1.2 cm), under a 0.60 x 0.60 Panel Slate patch plate (1.2 cm, r 0.04) 1.5 cm off the face, turned 4 deg, chrome weld bead (faceted chrome lumps, three-sided, every 4 cm) round it, Hull Cream stencil TEMPORARY PATCH / WARRANTY VOID IF HIT, two Regolith tape strips over its top right corner. Matches the F5 patch prop. The hole, petals and void are left out under the plate (hidden; saves 300 tris). Same pivot and sockets. No collision.', nocol=True)
wp_base(wpp, gone=True)
wp_patch(wpp)
wr = Asset('SM_Zone_WallPanel_Riveted', 'Wall zone panel, fixed (riveted outside): _Patched without the tape, plus 12 chrome rivet tails (r 1.2 x 0.8, 6 segments) through the patch plate on a 0.54 square (the outside plate\'s rivet heads), and a crooked Ink INSPECTED stamp, lower right. Same pivot and sockets. No collision.', nocol=True)
wp_base(wr, gone=True)
wp_patch(wr, tape=False)
for x_ in (-0.27, -0.09, 0.09, 0.27):
    for y_ in (-0.27, -0.09, 0.09, 0.27):
        if abs(x_) > 0.2 or abs(y_) > 0.2:
            wr.add(bm_lathe_open([(0.012, 0.0), (0.012, 0.008), (0, 0.008)], 6), 'ChromeTrim', mat=WP_PATCH @ T(x_, y_, 0.012))   # 6 segs (budget)
ST = WP_PATCH @ T(0.15, -0.20, 0.0125) @ R(0, 0, -6)
wr.add(bm_flat_polys(stroke(rrect(0.12, 0.04, 0.008, 2), 0.003, True), 0.0005), 'Ink', mat=ST)
text(wr, 'INSPECTED', 0.018, 'Ink', ST, 0, 0, 0.0005, max_w=0.105, res=2)
wt = Asset('SM_Zone_WallPanel_Taped', 'Wall zone panel, duct-taped (F5 Should): _Holed with the petals pressed flat (1.2 cm) under five Regolith tape strips 6 cm wide criss-crossed over the opening, one peeling up in a loose 8 cm flap. Same pivot and sockets. No collision.', nocol=True)
wp_base(wt, gone=True, plate=wp_plate_holed())
wp_hole(wt, lift=0.012)
for k_, (g, off) in enumerate(((28, -0.085), (28, 0.0), (28, 0.085), (-32, -0.06), (-32, 0.06))):
    d_, n_ = Vector((math.cos(math.radians(g)), math.sin(math.radians(g)))), Vector((-math.sin(math.radians(g)), math.cos(math.radians(g))))
    P = lambda s, z: tuple(Vector((WP_HOLE[0], WP_HOLE[1])) + n_ * off + d_ * s) + (WP_T + z,)
    z_ = 0.014 + 0.002 * k_                             # later strips ride over the earlier ones
    pts = [P(-0.36, 0.0), P(-0.27, 0.0), P(-0.19, z_), P(0.19, z_), P(0.27, 0.0), P(0.36, 0.0)]
    if k_ == 4:                                         # the peeling one: its last 8 cm curl off the panel
        pts = pts[:-2] + [P(0.24, z_ + 0.01), P(0.28, z_ + 0.05), P(0.27, z_ + 0.09)]
    tape3d(wt, pts, (n_.x, n_.y, 0), 0.06, 'Regolith', WP_F, lift=0.0008 + 0.0004 * k_)

# ---------------------------------------------------------------- dado vent (cabin bays; same pivot as the bay's panel)
DV = T(0, 0, 0.30) @ FACE['+Y']
dv = Asset('SM_Zone_DadoVent', 'Cabin fire source: louvred floor vent in the slate dado under the porthole, chrome rounded frame 0.40 x 0.18 (r 0.03, 2 cm proud), five slate louvres tilted 30 deg down over an Ink back, centred 0.30 up. Same pivot as the bay\'s wall panel (+X along the ship, +Y into the cabin). SOCKET_Fire (NS_Fire_Small, +X out, +Z up), SOCKET_Scorch (wall scorch decal, bottom at z 0.22 so its top stops at 0.82 under the porthole), SOCKET_ScorchFloor (floor decal, +Z up). Present in every state. No collision.', nocol=True)
_vo, _vi = rrect(0.40, 0.18, 0.03, 2), rrect(0.35, 0.13, 0.008, 2)
dv.add(bm_band(_vo + _vo[:1], _vi + _vi[:1], 0.0, 0.02), 'ChromeTrim', mat=DV)
dv.add(bm_flat_polys([rect(-0.18, -0.07, 0.18, 0.07)], 0.001), 'Ink', mat=DV)
for k_ in range(5):
    dv.add(bm_box(0.345, 0.012, 0.003), 'PanelSlate', mat=DV @ T(0, -0.048 + 0.024 * k_, 0.010) @ R(-30, 0, 0))
dv.socket('Fire', mat=T(0, 0.03, 0.30) @ SOCK['+Y'])
dv.socket('Scorch', mat=T(0, 0.0, 0.22) @ SOCK['+Y'])
dv.socket('ScorchFloor', (0, 0.30, 0))

# ---------------------------------------------------------------- popped tie-down (hold, cargo level)
TD_TOP = [(-0.10, -0.035, 0.168), (-0.09, 0.045, 0.172), (0.0, -0.05, 0.183), (0.02, 0.042, 0.178),
          (0.09, -0.025, 0.165), (0.11, 0.03, 0.156)]
_tj = [DZR.uniform(0.9, 1.08) for _ in range(8)]
TD_PTS = [(0.20 * _tj[k] * math.cos(math.radians(45 * k + 10)), 0.15 * _tj[k] * math.sin(math.radians(45 * k + 10)), 0.002)
          for k in range(8)] + TD_TOP
tdp = Asset('SM_Zone_TieDown_Popped', 'Popped tie-down overlay: a buckled slate floor plate (flat-shaded hull 0.40 x 0.30, peak 0.18) over the hold\'s D-ring and rail, two Ink tear lines, torn chrome rail stubs curling up 25 deg at both ends, the Hi-Vis D-ring hanging off the peak (F5 bolts it back with the wrench), two loose chrome bolts. Pivot = the floor D-ring position (the ATieDownPoint), +X along the rail. One convex UCX over the bulge: crates catch on it.')
_tb = bmesh.new()
_hull = bmesh.ops.convex_hull(_tb, input=[_tb.verts.new(p) for p in TD_PTS])
bmesh.ops.delete(_tb, geom=[g for g in _hull['geom_interior'] + _hull['geom_unused'] if isinstance(g, bmesh.types.BMVert)], context='VERTS')
bmesh.ops.recalc_face_normals(_tb, faces=_tb.faces)
_tb.normal_update()
bmesh.ops.delete(_tb, geom=[f for f in _tb.faces if f.normal.z < -0.7], context='FACES_ONLY')
_tear = sorted([e for e in _tb.edges if max(v.co.z for v in e.verts) > 0.12 and min(v.co.z for v in e.verts) < 0.02],
               key=lambda e: -e.calc_length())
_tear = [tuple(tuple(v.co) for v in e.verts) for e in (_tear[0], _tear[len(_tear) // 2])]
tdp.add(_tb, 'PanelSlate', **FLAT)
for p0, p1 in _tear:
    out_ = lambda p: tuple(Vector(p) + (Vector(p) - Vector((0, 0, 0.06))).normalized() * 0.002)
    beam(tdp, out_(p0), out_(p1), 0.006, 0.003, 'Ink')
for sx in (-1, 1):                                      # torn rail ends, sharp cut
    tdp.add(bm_box(0.12, 0.08, 0.03), 'ChromeTrim', mat=T(sx * (0.19 + 0.055 * math.cos(math.radians(25))), 0,
                                                          0.015 + 0.055 * math.sin(math.radians(25))) @ R(0, -25 * sx, 0), **FLAT)
tdp.add(bm_torus(0.06, 0.016, 16, 6), 'HiVisYellow', mat=T(0.04, 0.09, 0.125) @ R(0, 0, 25) @ R(50, 0, 0))
for (bx, by, yaw) in ((0.15, -0.23, 30), (-0.18, 0.21, -50)):
    tdp.add(bm_cyl(0.01, 0.04, 12), 'ChromeTrim', mat=T(bx, by, 0.01) @ R(0, 0, yaw) @ R(0, 90, 0))
    tdp.add(bm_cyl(0.016, 0.008, 6), 'ChromeTrim', mat=T(bx, by, 0.016) @ R(0, 0, yaw) @ T(-0.024, 0, 0) @ R(0, 90, 0))
tdp.col_hull(TD_PTS)

# ---------------------------------------------------------------- 4. engine bay: service panel and junction box
# Panel frame as SM_Hold_Bulkhead: the wall face is local X 0, the panel stands on the -X side, +Y along the wall, +Z
# up. EP = face frame (x = reader's right = -Y, y = up, z = out of the wall = -X).
EP = FACE['-X']
ep = Asset('SM_Zone_EngineBayPanel', 'Engine bay service panel on the aft bulkhead: slate plate 0.70 x 2.00 (r 0.06), 2.1 cm off the wall, 3 cm thick, ENGINE BAY stencil, teal / orange / Ink ribbon cables from a chrome grommet to the junction box and on to the vent, louvred hot vent 0.50 x 0.25 at z 0.22 in a hazard-striped frame, 8 chrome bolts. Pivot on the bulkhead\'s inner face at floor level (local X 0 = wall face, panel on -X, +Y along the wall). Sockets: JunctionBox (box back, +Z out, +X up), Fire (floor in front of the vent, +X up), Scorch (vent), ScorchBox (above the box), ScorchFloor (+Z up). No collision (the bulkhead UCX covers it).', nocol=True)
ep.add(bm_extrude(rrect(0.70, 2.00, 0.06, 3, 0, 1.00), 0.021, 0.051, cham=0.01, back=False), 'PanelSlate', mat=EP)
text(ep, 'ENGINE BAY', 0.06, 'HullCream', EP, 0, 1.85, 0.0545, max_w=0.60, res=2)
for i_, sw_ in enumerate(('CabinTeal', 'ShuttleOrange', 'Ink')):           # 60s ribbon cable runs
    for y0, y1 in ((1.58, 1.75), (0.375, 1.02)):
        ep.add(bm_box(0.038, y1 - y0, 0.004), sw_, mat=EP @ T(-0.04 + 0.04 * i_, (y0 + y1) / 2, 0.053))
ep.add(bm_box(0.16, 0.035, 0.012, 0.003, 1), 'ChromeTrim', mat=EP @ T(0, 1.76, 0.057))   # grommet: the cables go into the bulkhead
ep.add(bm_flat_polys([rect(-0.25, 0.095, 0.25, 0.345)], 0.0515), 'Ink', mat=EP)
for k_ in range(5):
    ep.add(bm_box(0.48, 0.02, 0.003), 'PanelSlate', mat=EP @ T(0, 0.13 + 0.045 * k_, 0.058) @ R(-30, 0, 0))
for b_ in (rect(-0.28, 0.065, 0.28, 0.095), rect(-0.28, 0.345, 0.28, 0.375), rect(-0.28, 0.095, -0.25, 0.345), rect(0.25, 0.095, 0.28, 0.345)):
    ep.add(bm_prism(b_, 0.051, 0.0655), 'Ink', mat=EP)                      # hazard stripe frame: hot machinery
    _st = []
    for k_ in range(-24, 24):
        poly = clip(clip(b_, 1, 1, 0.06 * k_ + 0.03), -1, -1, -0.06 * k_)
        if len(poly) >= 3 and poly_area(poly) > 1e-6:
            _st.append(poly)
    ep.add(bm_flat_polys(_st, 0.066), 'HiVisYellow', mat=EP)
for sx in (-1, 1):
    for y_ in (0.045, 0.70, 1.30, 1.94):
        ep.add(bm_lathe_open([(0, 0.005), (0.015, 0)], 12), 'ChromeTrim', mat=EP @ T(sx * 0.305, y_, 0.051))
ep.socket('JunctionBox', (-0.051, 0, 1.30), (0, -90, 0))
ep.socket('Fire', (-0.30, 0, 0.04), (0, -90, 0))
ep.socket('Scorch', mat=T(-0.051, 0, 0.10) @ SOCK['-X'])
ep.socket('ScorchBox', mat=T(-0.051, 0, 1.40) @ SOCK['-X'])
ep.socket('ScorchFloor', (-0.30, 0, 0.0))

JB_F = R(0, 0, -90)                                     # body drawing frame: x = reader's right (-Y), y = up (+X), z out


def fuse_parts(a, F, tab=True):
    """1.5x cartridge fuse standing out of its seat along F's +Z: chrome caps, cream body, Hi-Vis pull ring."""
    a.add(bm_lathe_open([(0.024, 0.0), (0.024, 0.01)], 12), 'ChromeTrim', mat=F)
    a.add(bm_lathe_open([(0.022, 0.01), (0.022, 0.08)], 12), 'HullCream', mat=F)
    a.add(bm_lathe_open([(0.024, 0.08), (0.024, 0.09), (0, 0.09)], 12), 'ChromeTrim', mat=F)
    if tab:
        a.add(bm_torus(0.018, 0.0035, 10, 3), 'HiVisYellow', mat=F @ T(0, 0, 0.0935))


jb = Asset('SM_Zone_JunctionBox_Body', 'Engine bay junction box: slate rounded box 0.46 W x 0.56 H x 0.16 D (r 0.04), open front with an Ink interior, ribbon cables in top and bottom, walnut fuse block with two dummy fuses and an empty middle seat, two chrome hinge knuckles on the left edge, DO NOT SMACK / (WORKS HALF THE TIME) plate on the top front edge, Hazard Red lightning sticker on the right side. Pivot = back centre (panel SOCKET_JunctionBox), +Z out, +X up. Sockets: Door (hinge line), Fuse (empty seat, +Z out), Sparks (+X out of the box), Smoke (top front seam, +X up). One UCX box.')
_o, _m, _i = rrect(0.46, 0.56, 0.04, 2), rrect(0.445, 0.545, 0.033, 2), rrect(0.43, 0.53, 0.026, 2)
jb.add(bm_extrude(_o, 0.0, 0.008, back=False), 'PanelSlate', mat=JB_F)
jb.add(bm_band(_o + _o[:1], _m + _m[:1], 0.008, 0.16), 'PanelSlate', mat=JB_F)   # 7.5 mm walls
_lq = []                                                # Ink liner: inward-facing quads on the inner walls
for a_, b_ in zip(_m, _m[1:] + _m[:1]):
    _lq.append([JB_F @ Vector((b_[0], b_[1], 0.008)), JB_F @ Vector((a_[0], a_[1], 0.008)),
                JB_F @ Vector((a_[0], a_[1], 0.158)), JB_F @ Vector((b_[0], b_[1], 0.158))])
jb.add(bm_tris(_lq), 'Ink')
jb.add(bm_flat_polys([_i], 0.0085), 'Ink', mat=JB_F)
jb.add(bm_box(0.30, 0.12, 0.03, 0.006, 1), 'WalnutVeneer', mat=JB_F @ T(0, 0, 0.0235))
for x_ in (-0.08, 0.08):
    fuse_parts(jb, JB_F @ T(x_, 0, 0.0385), tab=False)
jb.add(bm_disc(0.026, 12), 'Ink', mat=JB_F @ T(0, 0, 0.0387))
for i_, sw_ in enumerate(('CabinTeal', 'ShuttleOrange', 'Ink')):
    for y0, y1 in ((0.06, 0.265), (-0.265, -0.06)):
        jb.add(bm_flat_polys([rect(-0.044 + 0.03 * i_, y0, -0.016 + 0.03 * i_, y1)], 0.0095), sw_, mat=JB_F)
for y_ in (-0.17, 0.17):
    jb.add(bm_cyl(0.012, 0.07, 8), 'ChromeTrim', mat=JB_F @ T(-0.235, y_, 0.16) @ R(-90, 0, 0))
LBL = JB_F @ T(0, 0.28, 0.16) @ R(-45, 0, 0)            # label plate leaning back on the top front edge
jb.add(bm_box(0.22, 0.07, 0.003, 0.001, 1), 'HullCream', mat=LBL @ T(0, 0.035, -0.0015))
text(jb, 'DO NOT SMACK', 0.018, 'Ink', LBL, 0, 0.047, 0.0002, max_w=0.20, res=2)
text(jb, '(WORKS HALF THE TIME)', 0.011, 'Ink', LBL, 0, 0.02, 0.0002, max_w=0.20, res=2)
SF = JB_F @ T(0.2305, 0.0, 0.08) @ R(0, 90, 0)          # right side face (as the crew faces the box)
jb.add(bm_flat_polys([rot2(rtri(0.07, 0.006), 90)], 0.0), 'HazardRed', mat=SF)
jb.add(bm_flat_tri([[(0.004, 0.017), (-0.007, -0.001), (0.0, -0.001), (-0.005, -0.016), (0.008, 0.003), (0.001, 0.003)]], 0.0005),
       'Ink', mat=SF)
jb.socket('Door', mat=sock_xz((0, 0.23, 0.16), (0, 0, 1), (1, 0, 0)))
jb.socket('Fuse', (0, 0, 0.0385))
jb.socket('Sparks', mat=sock_xz((0, 0, 0.05), (0, 0, 1), (1, 0, 0)))
jb.socket('Smoke', (0.28, 0, 0.16))
jb.col((0.56, 0.46, 0.18), (0, 0, 0.09))

jd = Asset('SM_Zone_JunctionBox_Door', 'Junction box door: slate 0.44 x 0.54 x 0.02 (0.8 cm bevel) with a 1.5x Hi-Vis latch handle on its free edge (F5 opens it). Pivot on the hinge line (body SOCKET_Door): +X out of the box, +Y across the door to the free edge, +Z up the hinge. Open = rotation about local Z, 0-110 deg: Blender -angle, UE yaw +angle (ajar 20, broken 70). No collision.', nocol=True)
jd.add(bm_box(0.02, 0.44, 0.54, 0.008, 1), 'PanelSlate', (0.01, 0.23, 0))
jd.add(bm_box(0.03, 0.03, 0.12, 0.008, 1), 'HiVisYellow', (0.035, 0.405, 0))
jfu = Asset('SM_Zone_JunctionBox_Fuse', 'Junction box fuse (1.5x cartridge): Hull Cream ceramic body r 0.022, chrome caps r 0.024, 9 cm long, Hi-Vis pull ring r 0.018 lying on the outer cap (F5: reseat it with the wrench). Pivot at its seat (body SOCKET_Fuse), +Z out. Seated = 0; popped = 4 cm out along +Z and tilted 20 deg. No collision.', nocol=True)
fuse_parts(jfu, Matrix.Identity(4))

# ---------------------------------------------------------------- 5. windshield overlays (deck axes at bulkhead SOCKET_Glass)
# Drawn in GL_F (u = the pilot's right = -Y, v = up, out = toward the cabin = -X). Cracks are opaque MI_Palette strokes
# 2 mm in front of the glass (Ink edge 0.002, Starlight 0.0025); junk sits outside the glass (negative out).
WS_CLEAR = 0.30                                         # the centre pane's middle 60 cm stays clear of every crack


def crack_path(p0, ang, L, n=3, kink=14):
    pts, a_ = [p0], ang
    for _ in range(n):
        a_ += DZR.uniform(-kink, kink)
        q = pts[-1]
        pts.append((q[0] + L / n * math.cos(math.radians(a_)), q[1] + L / n * math.sin(math.radians(a_))))
    return pts


def add_cracks(a, paths, panes, skip=None):
    """paths: (points, width[, closed]). Starlight strokes with a 0.3 cm Ink edge, clipped to the given panes."""
    for edge, sw, z in ((0.006, 'Ink', 0.002), (0.0, 'Starlight', 0.0025)):
        out = []
        for path in paths:
            pts, w_ = path[0], path[1]
            for q in stroke(pts, w_ + edge, len(path) > 2 and path[2]):
                if skip and all(skip(p) for p in q):
                    continue
                for pane in panes:
                    c_ = clip_to(q, pane)
                    if len(c_) >= 3 and poly_area(c_) > 1e-7:
                        out.append(c_)
        a.add(bm_flat_polys(out, z), sw, mat=GL_F)


# cracked (Nose Dented): left side pane
IC1 = (-0.92, 1.62)
_cr = [(ngon(0.015, 8, *IC1), 0.006, True)]
for k_ in range(8):
    g = 22.5 + 45 * k_ + DZR.uniform(-12, 12)
    L_ = DZR.uniform(0.10, 0.28)
    p0 = (IC1[0] + 0.015 * math.cos(math.radians(g)), IC1[1] + 0.015 * math.sin(math.radians(g)))
    path = crack_path(p0, g, L_)
    _cr.append((path, DZR.uniform(0.006, 0.010)))
    if k_ in (1, 5):                                    # two of them fork once
        _cr.append((crack_path(path[1], g + 35, 0.08, 2), 0.006))
wcr = Asset('SM_Zone_Windshield_Cracked', 'Windshield overlay, cracked (Nose Dented): on the left side pane (+Y), an impact chip ring r 1.5 at (y +0.92, z 1.62) and 8 zigzag Starlight cracks 10-28 cm with 0.3 cm Ink edges, two forking once; opaque MI_Palette 2 mm in front of the glass. Pivot = bulkhead SOCKET_Glass, deck axes. No collision.', nocol=True)
add_cracks(wcr, _cr, [PANES[1]])

# shattered (Nose Holed): right side pane, the web spilling into the centre pane to u +0.32 and no further
IC2 = (0.90, 1.50)
SH_PANES = [PANES[2], clip(PANES[0], -1, 0, -(WS_CLEAR + 0.02))]
_sh = []
for k_ in range(10):
    g = 18 + 36 * k_ + DZR.uniform(-8, 8)
    _sh.append((crack_path((IC2[0] + 0.06 * math.cos(math.radians(g)), IC2[1] + 0.06 * math.sin(math.radians(g))), g, 1.0, 4, 10),
                DZR.uniform(0.006, 0.010)))
for R_ in (0.12, 0.24, 0.38):
    _ring = []
    for k_ in range(20):
        g = 18 * k_ + DZR.uniform(-4, 4)
        rr = R_ * DZR.uniform(0.9, 1.1)
        _ring.append((IC2[0] + rr * math.cos(math.radians(g)), IC2[1] + rr * math.sin(math.radians(g))))
    _sh.append((_ring, 0.006, True))
SH_SHARDS = []
for k_ in range(9):                                     # the opening: a ring of shard triangles pointing in
    g = 40 * k_ + DZR.uniform(-8, 8)
    SH_SHARDS.append([(IC2[0] + 0.062 * math.cos(math.radians(g + s_)), IC2[1] + 0.062 * math.sin(math.radians(g + s_))) for s_ in (-16, 16)]
                     + [(IC2[0] + 0.02 * math.cos(math.radians(g + DZR.uniform(-6, 6))), IC2[1] + 0.02 * math.sin(math.radians(g + DZR.uniform(-6, 6))))])


def shattered(a, skip=None):
    add_cracks(a, _sh, SH_PANES, skip)
    if skip is None:
        a.add(bm_flat_polys([offset_poly(ccw(t_), 0.003) for t_ in SH_SHARDS], 0.002), 'Ink', mat=GL_F)
        a.add(bm_flat_polys(SH_SHARDS, 0.0025), 'Starlight', mat=GL_F)
    a.socket('Hole', mat=GL_F @ T(IC2[0], IC2[1], 0.003) @ OUTX)        # +X toward the cabin, +Z up


wsh = Asset('SM_Zone_Windshield_Shattered', 'Windshield overlay, shattered (Nose Holed): on the right side pane (-Y), a jagged opening r 6 cm at (y -0.90, z 1.50) ringed by 9 Starlight shard triangles pointing in, 10 radial cracks to the pane frame and 3 jagged rings (r 12, 24, 38), the web spilling into the centre pane to y -0.32 and no further. SOCKET_Hole at the opening (+X toward the cabin; NS_Hiss at scale 0.5). Pivot = bulkhead SOCKET_Glass, deck axes. No collision.', nocol=True)
shattered(wsh)
PATCH_R = (IC2[0] - 0.20, IC2[1] - 0.23, IC2[0] + 0.20, IC2[1] + 0.23)
wpw = Asset('SM_Zone_Windshield_Patched', 'Windshield overlay, patched from inside: _Shattered (minus the cracks the plate hides) under a Panel Slate plate 0.40 x 0.46 (r 0.04, 1 cm, 4 mm off the glass) with a Hull Cream TEMPORARY / PATCH stencil, held to the mullion and the frame by four Regolith tape strips that fold over the reveal; two more strips across the cracks at the centre pane\'s right edge. The right pane is blind until the EVA fix. Pivot = bulkhead SOCKET_Glass, deck axes. No collision.', nocol=True)
shattered(wpw, skip=lambda p: PATCH_R[0] + 0.002 < p[0] < PATCH_R[2] - 0.002 and PATCH_R[1] + 0.002 < p[1] < PATCH_R[3] - 0.002)
wpw.add(bm_extrude(rrect(0.40, 0.46, 0.04, 2, *IC2), 0.004, 0.014), 'PanelSlate', mat=GL_F)
text(wpw, 'TEMPORARY', 0.024, 'HullCream', GL_F, IC2[0], IC2[1] + 0.02, 0.0145, max_w=0.34, res=2)
text(wpw, 'PATCH', 0.024, 'HullCream', GL_F, IC2[0], IC2[1] - 0.02, 0.0145, max_w=0.34, res=2)
for v_ in (IC2[1] - 0.13, IC2[1] + 0.13):               # to the frame: glass, over the reveal, onto the chrome
    tape3d(wpw, [(1.05, v_, 0.014), (1.10, v_, 0.014), (1.115, v_, 0.0012), (1.1985, v_, 0.0012), (1.1985, v_, 0.10),
                 (1.1985, v_, 0.1262), (1.25, v_, 0.1262)], (0, 1, 0), 0.05, 'Regolith', GL_F)
    tape3d(wpw, [(0.60, v_, 0.1008), (0.6505, v_, 0.1008), (0.6505, v_, 0.10), (0.6505, v_, 0.0012), (0.685, v_, 0.0012),
                 (0.70, v_, 0.014), (0.75, v_, 0.014)], (0, 1, 0), 0.05, 'Regolith', GL_F)
for (cu_, cv_, g) in ((0.46, 1.36, 28), (0.50, 1.66, -18)):
    d_ = Vector((math.cos(math.radians(g)), math.sin(math.radians(g)), 0))
    tape3d(wpw, [tuple(Vector((cu_, cv_, 0.0032)) - d_ * 0.08), tuple(Vector((cu_, cv_, 0.0032)) + d_ * 0.08)],
           (-d_.y, d_.x, 0), 0.05, 'Regolith', GL_F)

# junk (overlay flag, F6 scrapes the pieces off one by one): on the OUTER face of the glass, out -0.003 .. -0.09
JT = GL_F @ T(-0.05, 1.28, 0) @ R(0, 0, 20)
wjt = Asset('SM_Zone_Junk_Tray', 'Space junk: a Gopher Spacelines in-flight meal tray 0.40 x 0.30 stuck to the outside of the glass at a 20 deg tilt over the pilot\'s sightline (centre y +0.05, z 1.28), open side toward the cabin: Cabin Teal tray, four Hull Cream compartments, G badge r 0.03. Pivot = bulkhead SOCKET_Glass, deck axes. No collision (F6 gives the scrape a Use box).', nocol=True)
_to, _ti = rrect(0.40, 0.30, 0.03, 2), rrect(0.37, 0.27, 0.016, 2)
wjt.add(bm_extrude(_to, -0.022, -0.016), 'CabinTeal', mat=JT)
wjt.add(bm_band(_to + _to[:1], _ti + _ti[:1], -0.016, -0.004), 'CabinTeal', mat=JT)
wjt.add(bm_box(0.37, 0.012, 0.010), 'CabinTeal', mat=JT @ T(0, 0, -0.011))
wjt.add(bm_box(0.012, 0.27, 0.010), 'CabinTeal', mat=JT @ T(0, 0, -0.011))
wjt.add(bm_flat_polys([rect(sx * 0.006, sy * 0.006, sx * 0.185, sy * 0.135) for sx in (-1, 1) for sy in (-1, 1)], -0.0155),
        'HullCream', mat=JT)
badge(wjt, 0.03, JT @ T(0.095, 0.07, -0.0153))           # GIBBY: one-line swap
wjp = Asset('SM_Zone_Junk_Tape', 'Space junk: a tangle of walnut magnetic recording tape (flat ribbon 3 cm, two-sided) in three loose loops from (y -0.40, z 1.80) to (y +0.30, z 1.15) on the outside of the glass, a small empty chrome reel (r 0.06) caught in the middle loop. Pivot = bulkhead SOCKET_Glass, deck axes. No collision.', nocol=True)
_A, _B = Vector((0.40, 1.80)), Vector((-0.30, 1.15))
_d = (_B - _A).normalized()
_n = Vector((-_d.y, _d.x))
_span = (_B - _A).length
_tp = [tuple(_A + _d * (_span * t - 0.09 * math.sin(6 * math.pi * t)) + _n * (0.09 * (1 - math.cos(6 * math.pi * t))))
       for t in [i / 45 for i in range(46)]]
_rib = stroke(_tp, 0.03)
wjp.add(bm_flat_polys(_rib, -0.004), 'WalnutVeneer', mat=GL_F)
wjp.add(bm_flat_polys(_rib, 0.0), 'WalnutVeneer', mat=GL_F @ T(0, 0, -0.005) @ Matrix.Diagonal((1, 1, -1, 1)))   # back, facing out
_rc = _A + _d * (_span * 0.5) + _n * 0.09
_r6, _r15 = ngon(0.06, 12), ngon(0.015, 12)
wjp.add(bm_band(_r6 + _r6[:1], _r15 + _r15[:1], -0.016, -0.009), 'ChromeTrim', mat=GL_F @ T(_rc.x, _rc.y, 0))
wjf = Asset('SM_Zone_Junk_Foil', 'Space junk: a crumpled sheet of Regolith foil about 0.50 x 0.40, 18 big flat facets (two-sided), draped over the left mullion outside the glass (centre y +0.62, z 1.30), clear of the mullion\'s outer face. Pivot = bulkhead SOCKET_Glass, deck axes. No collision.', nocol=True)
_fg = []
for j_ in range(4):
    row = []
    for i_ in range(4):
        u_ = -0.87 + 0.5 * i_ / 3 + DZR.uniform(-0.02, 0.02)
        v_ = 1.10 + 0.40 * j_ / 3 + DZR.uniform(-0.02, 0.02)
        depth = (0.062 + DZR.uniform(0, 0.014)) if i_ in (1, 2) else DZR.uniform(0.012, 0.035)
        row.append(Vector((u_, v_, -depth)))
    _fg.append(row)
_ff = []
for j_ in range(3):
    for i_ in range(3):
        a_, b_, c_, d_ = _fg[j_][i_], _fg[j_][i_ + 1], _fg[j_ + 1][i_ + 1], _fg[j_ + 1][i_]
        _ff += [[a_, b_, c_], [a_, c_, d_]] if (i_ + j_) % 2 == 0 else [[a_, b_, d_], [b_, c_, d_]]
wjf.add(bm_tris(_ff), 'Regolith', mat=GL_F, **FLAT)
wjf.add(bm_tris([list(reversed(f_)) for f_ in _ff]), 'Regolith', mat=GL_F, **FLAT)

# ---------------------------------------------------------------- 6. mesh decals (flat two-tone palette shapes, 2 mm proud)
SCORCH_W = [(-0.16, 0.0), (0.16, 0.0), (0.24, 0.12), (0.25, 0.30), (0.21, 0.48), (0.15, 0.36), (0.10, 0.56), (0.04, 0.40),
            (0.0, 0.60), (-0.05, 0.41), (-0.11, 0.55), (-0.16, 0.37), (-0.22, 0.46), (-0.25, 0.28), (-0.23, 0.11)]
scw = Asset('SM_Decal_Scorch_Wall', 'Mesh decal, wall scorch: a flame-shaped plume 0.50 W x 0.60 H with five pointed tongues, Ink core in a Panel Slate outer band, hard edges, 2 mm proud. Pivot at the bottom centre, +X out of the wall, +Z up. Used above the dado vent and the engine vent, and above the junction box (scale 0.5 while only sparking). No collision.', nocol=True)
scw.add(bm_flat_tri([SCORCH_W], 0.0015), 'PanelSlate', mat=FACE['+X'])
scw.add(bm_flat_tri([[(x * 0.70, 0.06 + (y - 0.06) * 0.76) for x, y in SCORCH_W]], 0.002), 'Ink', mat=FACE['+X'])
_sf = [(0.35 * (1.0 if k % 2 == 0 else 0.84) * DZR.uniform(0.92, 1.05) * math.cos(math.pi * k / 12),
        0.225 * (1.0 if k % 2 == 0 else 0.84) * DZR.uniform(0.92, 1.05) * math.sin(math.pi * k / 12)) for k in range(24)]
sfl = Asset('SM_Decal_Scorch_Floor', 'Mesh decal, floor scorch: a 12-point jagged blob 0.70 x 0.45, Ink core in a Panel Slate band, 2 mm proud. Pivot at the centre, +Z up. Shown under a fire after it goes out. No collision.', nocol=True)
sfl.add(bm_flat_tri([_sf], 0.0015), 'PanelSlate')
sfl.add(bm_flat_tri([[(x * 0.68, y * 0.58) for x, y in _sf]], 0.002), 'Ink')

# ---------------------------------------------------------------- 7. Niagara mesh-particle shapes (pivot centre unless noted)
FX_NOTE = ' Niagara mesh particle, no collision.'
_SPARK = [rot2([(0, -0.0028), (0.015, 0), (0, 0.0028)], 90 * k) for k in range(4)]
for nm, sw in (('SM_FX_Spark', 'Starlight_Glow'), ('SM_FX_Spark_Orange', 'ShuttleOrange_Glow')):
    a_ = Asset(nm, f'Spark: flat four-ray starburst 3 cm across, two-sided, facing +X ({sw}, MI_Palette_Lamp), on an Ink copy of the starburst at 1.4x (4.2 cm), 1 mm behind on -X, so the glow reads on Hull Cream (F3 round 2 fix 5; Ink has no emissive mask, so it stays dark on MI_Palette_Lamp). 16 tris.' + FX_NOTE, nocol=True)
    a_.add(flat2(_SPARK), sw, mat=FACE['+X'], **FLAT)
    a_.add(flat2([[(x * 1.4, y * 1.4) for x, y in p] for p in _SPARK]), 'Ink', mat=T(-0.001, 0, 0) @ FACE['+X'], **FLAT)
for nm, sw in (('SM_FX_Flame_Red', 'HazardRed_Glow'), ('SM_FX_Flame_Orange', 'ShuttleOrange_Glow'), ('SM_FX_Flame_Core', 'Starlight_Glow')):
    a_ = Asset(nm, f'Flame tongue: faceted three-sided spike 8 cm base x 30 cm tall with a slight curl ({sw}, MI_Palette_Lamp). Pivot at the base centre, +Z up.' + FX_NOTE, nocol=True)
    _b0 = [(0.046 * math.cos(math.radians(90 + 120 * k)), 0.046 * math.sin(math.radians(90 + 120 * k)), 0.0) for k in range(3)]
    _b1 = [(0.012 + 0.026 * math.cos(math.radians(115 + 120 * k)), 0.026 * math.sin(math.radians(115 + 120 * k)), 0.15) for k in range(3)]
    _tp_ = (0.035, 0.0, 0.30)
    a_.add(bm_tris([list(reversed(_b0))] + [[_b0[k], _b0[(k + 1) % 3], _b1[(k + 1) % 3], _b1[k]] for k in range(3)]
                   + [[_b1[k], _b1[(k + 1) % 3], _tp_] for k in range(3)]), sw, **FLAT)
for nm, sw in (('SM_FX_Puff', 'PanelSlate'), ('SM_FX_Puff_Light', 'StationPanel')):
    a_ = Asset(nm, f'Smoke puff: icosahedron r 0.10, flat-shaded ({sw}, MI_Palette, lit, never emissive).' + FX_NOTE, nocol=True)
    _ib = bmesh.new()
    bmesh.ops.create_icosphere(_ib, subdivisions=1, radius=0.10)
    a_.add(_ib, sw, **FLAT)
_dm = [(0.125, 0.0), (0.02, 0.0075), (-0.125, 0.0), (0.02, -0.0075)]
for nm, sw in (('SM_FX_Streak', 'Starlight'), ('SM_FX_Streak_Ink', 'Ink')):     # Ink: review fix 2 (reads on cream walls)
    a_ = Asset(nm, f'Whoosh line: a tapered diamond blade 25 cm x 1.5 cm pointed at +X (the front), two crossed planes, two-sided ({sw}, MI_Palette). Velocity-aligned. NS_Hiss uses both: Starlight reads on space, Ink on the cream walls.' + FX_NOTE, nocol=True)
    a_.add(flat2([_dm]), sw)
    a_.add(flat2([_dm]), sw, rot=(90, 0, 0))
a_ = Asset('SM_FX_Shard', 'Paint chip: thin triangle 4 cm a side, 0.5 cm thick (Hull Cream, MI_Palette).' + FX_NOTE, nocol=True)
a_.add(bm_prism(ngon(0.023, 3), -0.0025, 0.0025), 'HullCream', **FLAT)

# ================================================================ 10. HAZARDS, OUTSIDE HULL DAMAGE AND EVA
# Brief: Docs/Art/HazardsEVA_Brief.md (milestone 4F, stages F4-F6), with the design answers in Docs/ShipFlightDamage_Plan.md
# sections 3-6 and Docs/EVA_Plan.md. Three export sections, so each can be rebuilt alone:
#   'Asteroids'     F4: the rocks, a rock-chip particle, the radar scope and the CREW OUTSIDE lamp
#   'HullExterior'  F3/F6 outside: hull zone panels (five states), thruster pod, antenna mast and dish, engine nozzle,
#                   scorch and dent decals, grab rails, the outer hatch
#   'EVA'           F5/F6: the suit pieces, the airlock room set, the tether, and the repair tools
# Same rules as section 9: mesh swaps plus mesh decals, damage geometry FLAT and spiky, intact parts smooth.
HZR = __import__('random').Random(47)           # own generator: rebuilds give the same rocks and dents


def tri_up(pts, up=(0, 0, 1)):
    """A 3D polygon wound so its normal points along `up` (dent bowls and petals that must face out)."""
    a_, b_, c_ = (Vector(p) for p in pts[:3])
    return list(pts) if (b_ - a_).cross(c_ - a_).dot(Vector(up)) >= 0 else list(reversed(pts))


def set_face_uvs(bm, sw_of_face):
    """Per-face swatch: sw_of_face(face) -> swatch name. Use with Asset.add(..., keep_uv=True)."""
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        cu = cell_uv(sw_of_face(f))
        for l in f.loops:
            l[uvl].uv = cu
    return bm


def hull_pts(pts, n_max=48):
    """Points on the convex hull of pts, thinned to n_max by farthest-point sampling (UCX convex pieces stay small)."""
    b = bmesh.new()
    vs = [b.verts.new(p) for p in pts]
    res = bmesh.ops.convex_hull(b, input=vs)
    on = [tuple(v.co) for v in res['geom'] if isinstance(v, bmesh.types.BMVert)]
    b.free()
    if len(on) <= n_max:
        return on
    pick = [max(on, key=lambda p: Vector(p).length)]
    while len(pick) < n_max:
        pick.append(max(on, key=lambda p: min((Vector(p) - Vector(q)).length for q in pick)))
    return pick


def ring_band(r0, r1, z0, z1, n=16):
    """Flat annulus (r0 inner, r1 outer) from z0 to z1, axis Z."""
    return bm_lathe([(r0, z0), (r1, z0), (r1, z1), (r0, z1)], n)


def lens_plate(a, outline, sw, marks=(), t=0.010, ink_z=None):
    """A jewel lens seated on z = 0, +Z out: chamfered outline in sw, Ink marks proud of its face (never glow)."""
    a.add(bm_extrude(outline, 0.0, t, cham=0.003, back=False), sw)
    for p_ in marks:
        a.add(bm_extrude(p_, t - 0.0005, (ink_z or t + 0.002)), 'Ink')


def diamond(r, cx=0.0, cy=0.0):
    return [(cx + r, cy), (cx, cy + r), (cx - r, cy), (cx, cy - r)]


SECTION = 'Asteroids'

# ---------------------------------------------------------------- 1. asteroids (F4). Pivot at the centre, flat facets.
# Built from an icosphere: a few smooth lumps (so no two rocks share a silhouette), then craters as bowls with a
# raised rim. Colour per facet: Regolith with about a quarter Station Panel (the faceted look without a texture),
# crater floors Panel Slate. Rocks are the hazard, so they stay light against Deep Space (value before hue).


def asteroid(name, d, seed, sub, stretch, n_cr, note):
    rng = __import__('random').Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    rdir = lambda: Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized()
    lumps = [(rdir(), rng.uniform(0.10, 0.28)) for _ in range(5)]
    craters = [(rdir(), rng.uniform(0.38, 0.62), rng.uniform(0.10, 0.16)) for _ in range(n_cr)]
    jit = {}
    for v in bm.verts:
        n_ = v.co.normalized()
        r_ = 1.0 + sum(a_ * max(0.0, n_.dot(c_)) ** 3 for c_, a_ in lumps) + rng.uniform(-0.045, 0.045)
        for c_, ang, dep in craters:
            t_ = math.acos(max(-1.0, min(1.0, n_.dot(c_)))) / ang
            if t_ < 1.0:
                r_ -= dep * (1.0 - t_ * t_)
            r_ += 0.35 * dep * max(0.0, 1.0 - abs(t_ - 1.12) / 0.22)
        v.co = Vector((n_.x * stretch[0], n_.y * stretch[1], n_.z * stretch[2])) * r_
    xs, ys, zs = ([v.co[i] for v in bm.verts] for i in range(3))
    c0 = Vector(((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2))
    k = d / max(max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs))
    for v in bm.verts:
        v.co = (v.co - c0) * k

    def sw(f):
        n_ = f.calc_center_median().normalized()
        for c_, ang, dep in craters:
            if math.acos(max(-1.0, min(1.0, n_.dot(c_)))) < 0.72 * ang:
                return 'PanelSlate'
        return 'StationPanel' if rng.random() < 0.27 else 'Regolith'
    set_face_uvs(bm, sw)
    a = Asset(name, note)
    a.col_hull(hull_pts([tuple(v.co) for v in bm.verts]))
    a.add(bm, None, keep_uv=True, **FLAT)
    return a


_AST = ' Pivot at the centre (spin it about any axis). 1 convex UCX (hull of the rock, max 48 points; the craters are inside it, so hits bounce off the rim). Facets: Regolith with a quarter Station Panel, crater floors Panel Slate; flat-shaded.'
asteroid('SM_Asteroid_Large_A', 6.0, 101, 2, (1.0, 0.82, 0.70), 4, 'Asteroid, large (6 m long), lumpy potato with four craters, 320 tris. The one the radar shouts about.' + _AST)
asteroid('SM_Asteroid_Large_B', 6.0, 202, 2, (1.0, 0.95, 0.62), 3, 'Asteroid, large (6 m), flatter tumbling slab with three craters, 320 tris.' + _AST)
asteroid('SM_Asteroid_Medium_A', 2.5, 303, 2, (1.0, 0.85, 0.80), 3, 'Asteroid, medium (2.5 m), 320 tris.' + _AST)
asteroid('SM_Asteroid_Medium_B', 2.5, 404, 2, (1.0, 0.70, 0.66), 2, 'Asteroid, medium (2.5 m), long peanut, 320 tris.' + _AST)
asteroid('SM_Asteroid_Small_A', 1.0, 505, 1, (1.0, 0.85, 0.78), 2, 'Asteroid, small (1 m), 80 tris.' + _AST)
asteroid('SM_Asteroid_Small_B', 1.0, 606, 1, (1.0, 0.72, 0.85), 1, 'Asteroid, small (1 m), 80 tris.' + _AST)
asteroid('SM_Asteroid_Pebble', 0.3, 707, 1, (1.0, 0.8, 0.75), 1, 'Micrometeor pebble (0.3 m) for squalls and the breakup spray, 80 tris; meant for instancing (ISM or Niagara mesh particles).' + _AST)

_chip = Asset('SM_FX_RockChip', 'Rock chip: a flat-shaded tetrahedron 6 cm (Regolith, one Panel Slate face), for hit sprays and breakups. Pivot at the centre.' + ' Niagara mesh-particle shape: never simulates, no collision.', nocol=True)
_cb = bmesh.new()
_cv = [_cb.verts.new(p) for p in ((0.035, 0, -0.01), (-0.02, 0.03, -0.012), (-0.018, -0.028, -0.008), (0.002, 0.002, 0.03))]
for _f in ((0, 1, 2), (0, 1, 3), (1, 2, 3), (2, 0, 3)):
    _cb.faces.new([_cv[i] for i in _f])
bmesh.ops.recalc_face_normals(_cb, faces=_cb.faces)
set_face_uvs(_cb, lambda f: 'PanelSlate' if f.index == 0 else 'Regolith')
_chip.add(_cb, None, keep_uv=True, **FLAT)

# ---------------------------------------------------------------- 2. radar scope (F4), fills console SOCKET_Slot_Radar
# Panel frame: +Z out of the hood face, +X up, +Y = the pilot's left. The slot is an Ink recess r 0.14, 1.5 cm deep;
# the socket sits on the recess floor (as SM_FlightDeck_BlankPlate). Face drawing frame RS_F: x = pilot's right, y = up.
RS_F = R(0, 0, -90)
RS_GLASS_Z, RS_R = 0.021, 0.118           # screen plane (just behind the bezel lip), usable radius
rs = Asset('SM_FlightDeck_RadarScope', 'Radar scope: slate plug filling the r 0.14 x 1.5 cm recess, chrome bezel r 0.152 (lip 1.5 cm proud of the hood face), round Deep Space screen r 0.121 with two Regolith range rings (r 0.04, 0.08), a Regolith cross and a Starlight ship dart at the centre (the ship sits in the middle, ahead is up). Pivot at the back centre (recess floor), +Z out, +X up (ahead). SOCKET_Screen at the screen centre, 2 mm proud: SM_FlightDeck_RadarSweep, SM_FlightDeck_RadarBlip and SM_FlightDeck_RadarStatic all attach here; a blip at range fraction f and bearing b (0 = ahead, + = right) goes at Screen-relative X = 0.112 f cos b, Y = -0.112 f sin b. Mount at console SOCKET_Slot_Radar (replaces the blank plate; no scale). No collision.', nocol=True)
rs.add(bm_cyl(0.138, 0.015, 24), 'PanelSlate', (0, 0, 0.0075))
rs.add(bm_lathe([(0.121, 0.015), (0.152, 0.015), (0.152, 0.024), (0.146, 0.030), (0.127, 0.030), (0.121, 0.026)], 24), 'ChromeTrim')
rs.add(bm_cyl(0.122, 0.006, 24), 'DeepSpaceGlass', (0, 0, RS_GLASS_Z - 0.003))
for r_ in (0.04, 0.08):
    rs.add(ring_band(r_ - 0.0012, r_ + 0.0012, RS_GLASS_Z, RS_GLASS_Z + 0.0004, 24), 'Regolith')
for g in (0, 90):
    rs.add(bm_flat_polys([rot2(rect(-RS_R, -0.0008, RS_R, 0.0008), g)], RS_GLASS_Z + 0.0003), 'Regolith', mat=RS_F)
rs.add(bm_extrude([(0, 0.010), (0.0065, -0.007), (0, -0.003), (-0.0065, -0.007)], RS_GLASS_Z, RS_GLASS_Z + 0.0008), 'Starlight', mat=RS_F)
rs.socket('Screen', loc=(0, 0, RS_GLASS_Z + 0.002))

sweep = Asset('SM_FlightDeck_RadarSweep', 'Radar sweep arm: a Starlight glow blade from the centre to r 0.115 (3 mm wide, along local +X = up the screen at zero), with two thinner Regolith after-image blades trailing 7 and 14 deg behind (clockwise sweep, so they sit counter-clockwise of it). Rotate about local Z: yaw = -360 x t / period (clockwise seen from the pilot), period about 2.5 s. Pivot at the screen centre (scope SOCKET_Screen). MI_Palette (the glow is screen light, it may clip to white). No collision.', nocol=True)
sweep.add(bm_extrude([(0.0, -0.0015), (0.115, -0.0012), (0.115, 0.0012), (0.0, 0.0015)], 0.0, 0.0006), 'Starlight_Glow')
for g, w_ in ((7, 0.0009), (14, 0.0006)):
    sweep.add(bm_extrude(rot2([(0.006, -w_), (0.112, -w_), (0.112, w_), (0.006, w_)], g), 0.0, 0.0004), 'Regolith')

blip = Asset('SM_FlightDeck_RadarBlip', 'Radar blip: a Hazard Red glow rounded triangle 1.8 cm a side (danger = triangle), pointing up the screen, on an Ink backing triangle at 1.4x (the cartoon outline that keeps it readable on the dark screen and in grey). Code places one per hazard in range (see the scope note) and may scale it by rock size (0.7 / 1.0 / 1.4). MI_Palette_Lamp. Pivot at the centre, +Z out. No collision.', nocol=True)
blip.add(bm_extrude(rtri(0.018 * 1.4, 0.003), 0.0, 0.0006), 'Ink')          # rtri points +X = up the screen
blip.add(bm_extrude(rtri(0.018, 0.0025), 0.0, 0.0012), 'HazardRed_Glow')

static = Asset('SM_FlightDeck_RadarStatic', 'Radar static (antenna Broken): 90 short Starlight and Regolith dashes scattered over the screen, plus a Regolith taped card NO SIGNAL / (TRY THE ANTENNA) across the lower half. Code shows it while the Antenna zone is Broken and hides the sweep and blips; spin it by a random multiple of 90 deg every 0.1 s for flicker (the card stays upright: it is a separate part only in shape, so spin only if you accept a turning card, or leave it still). Pivot at the screen centre. No collision.', nocol=True)
_dash = []
for i_ in range(90):
    rr_, aa_ = RS_R * math.sqrt(HZR.random()) * 0.97, HZR.uniform(0, 360)
    cx_, cy_ = rr_ * math.cos(math.radians(aa_)), rr_ * math.sin(math.radians(aa_))
    L_ = HZR.uniform(0.004, 0.011)
    _dash.append((rect(cx_ - L_ / 2, cy_ - 0.0008, cx_ + L_ / 2, cy_ + 0.0008), 'Starlight' if i_ % 3 else 'Regolith'))
for p_, sw_ in _dash:
    static.add(bm_flat_polys([p_], 0.0003), sw_, mat=RS_F)
_card = rrect(0.13, 0.045, 0.004, 2, 0, -0.045)
static.add(bm_extrude(_card, 0.0006, 0.0016), 'Regolith', mat=RS_F @ R(0, 0, -4))
text(static, 'NO SIGNAL', 0.012, 'Ink', RS_F @ R(0, 0, -4), 0, -0.037, 0.0017, max_w=0.115, res=2)
text(static, '(TRY THE ANTENNA)', 0.0065, 'Ink', RS_F @ R(0, 0, -4), 0, -0.056, 0.0017, max_w=0.115, res=2)

# ---------------------------------------------------------------- 3. CREW OUTSIDE lamp (F6), console SOCKET_Spare_1
# Panel frame as the console's slope sockets: +Z out of the panel, +X up the slope, +Y = the pilot's left.
CO_F = R(0, 0, -90)                     # drawing frame: x = pilot's right, y = up the slope
CO_LENS = (0.0, 0.022)
co = Asset('SM_FlightDeck_CrewOutsidePlate', 'CREW OUTSIDE plate: Hull Cream 0.15 x 0.12 plate, 4 mm Ink border, chrome lens bezel (diamond, 6.6 cm across) in the upper half, CREW OUTSIDE / FLY NICE in Ink below. Tells the pilot someone is on the hull: steady Signal Blue (information, diamond), never blinks. Pivot at the plate back centre, +Z out of the panel, +X up the slope; SOCKET_Lens for the _Off / _On lens pair. Mount at console SOCKET_Spare_1. No collision (the console UCX covers it).', nocol=True)
co.add(bm_extrude(rrect(0.15, 0.12, 0.012, 3), 0.0, 0.006, cham=0.0015, back=False), 'HullCream', mat=CO_F)
_ob, _ib = rrect(0.142, 0.112, 0.009, 3), rrect(0.134, 0.104, 0.006, 3)
co.add(bm_band(_ob + _ob[:1], _ib + _ib[:1], 0.006, 0.0068), 'Ink', mat=CO_F)
co.add(bm_band(diamond(0.033, *CO_LENS) + [diamond(0.033, *CO_LENS)[0]], diamond(0.027, *CO_LENS) + [diamond(0.027, *CO_LENS)[0]], 0.006, 0.010), 'ChromeTrim', mat=CO_F)
text(co, 'CREW OUTSIDE', 0.0125, 'Ink', CO_F, 0, -0.025, 0.0062, max_w=0.13, res=2)
text(co, 'FLY NICE', 0.009, 'Ink', CO_F, 0, -0.043, 0.0062, max_w=0.13, res=2)
co.socket('Lens', mat=CO_F @ T(CO_LENS[0], CO_LENS[1], 0.006) @ R(0, 0, 90))

# the spacewalker icon (Ink, on the lens): bubble head ring, body, arms out, a tether curl to the lower left. cm units.
_SW_HEAD = [ngon(0.0062, 10, 0.0, 0.0095), ngon(0.0040, 10, 0.0, 0.0095)]
_SW_BODY = [rrect(0.009, 0.011, 0.002, 2, 0, -0.002), poly_beam((-0.004, 0.001), (-0.011, 0.006), 0.003),
            poly_beam((0.004, 0.001), (0.011, -0.002), 0.003), poly_beam((-0.002, -0.007), (-0.005, -0.015), 0.0032),
            poly_beam((0.002, -0.007), (0.006, -0.014), 0.0032)]
_SW_TETHER = stroke([(-0.0035, -0.004), (-0.010, -0.010), (-0.016, -0.006), (-0.020, -0.013)], 0.0016)
for st_, sw_ in (('Off', 'PanelSlate'), ('On', 'SignalBlue_Glow')):
    ln_ = Asset('SM_FlightDeck_CrewOutsideLamp_' + st_, f'CREW OUTSIDE lens, {st_.lower()}: a diamond 5.4 cm across, 1.0 thick, 0.3 chamfer ({sw_}' + (', MI_Palette_Lamp' if st_ == 'On' else '') + '), with an Ink spacewalker (bubble head, arms out, tether curl) proud of its face. Pivot = the lens seat centre at the plate SOCKET_Lens, +Z out. No collision.', nocol=True)
    ln_.add(bm_extrude(diamond(0.027), 0.0, 0.010, cham=0.003, back=False), sw_, mat=CO_F)
    ln_.add(bm_band(_SW_HEAD[0] + _SW_HEAD[0][:1], _SW_HEAD[1] + _SW_HEAD[1][:1], 0.0095, 0.0115), 'Ink', mat=CO_F)
    for p_ in _SW_BODY + _SW_TETHER:
        ln_.add(bm_extrude(p_, 0.0095, 0.0115), 'Ink', mat=CO_F)


SECTION = 'HullExterior'

# ---------------------------------------------------------------- 4. outer hull zone panels (five states)
# Same wall frame and pivot as the inside zone panel (SM_Zone_WallPanel_*): floor level on the wall's inner face at the
# bay centre, +X along the ship, +Y into the cabin, +Z up. The hull's outer skin is the hold profile 8 cm out (faceted
# every 15 deg, radius 2.08 m). The panel is a flat bolt-on plate on the plane that touches the hull at the 15 deg
# facet line (wall z 1.94) and spans the first two facets (the same two the inside panel covers), so its top and bottom
# edges stand 7 cm off the hull: a slate skirt closes that gap. Face frame HX_F: x = reader's right seen from outside
# (+X along the ship), y = up the plate, z = out of the hull. Origin = the plate's back centre.
HX_W, HX_H, HX_T = 1.80, 2 * 2.08 * math.sin(math.radians(15)), 0.05
HX_F = Matrix(((1, 0, 0, 0), (0, _s15, -_c15, ARC_R - 2.08 * _c15), (0, _c15, _s15, ARC_C + 2.08 * _s15), (0, 0, 0, 1)))
HX_OUT = rrect(HX_W, HX_H, 0.08, 3)
HX_HOLE = (0.0, -0.12)                  # outside hole centre: on the line through the inside panel's hole
HX_PLATE = (0.0, -0.03)                 # replacement plate centre (1.0 x 1.0 fits inside the panel)
HX_RIVETS = [(sx * 0.42, HX_PLATE[1] + sy * 0.42) for sx, sy in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
HX_EDGE_RIVETS = ([(x_ * 0.16, sy * 0.495) for x_ in range(-5, 6) for sy in (-1, 1)] + [(sx * 0.86, 0.0) for sx in (-1, 1)])
HX_GONE = [(-0.16, -0.495), (0.0, -0.495), (0.16, -0.495)]


def rivet_head(a, frame, x, y, z, r=0.012):
    a.add(bm_lathe_open([(0, 0.6 * r), (0.7 * r, 0.45 * r), (r, 0)], 12), 'ChromeTrim', mat=frame @ T(x, y, z))


def hx_base(a, plate=None, gone=False):
    """Plate (or a given plate bmesh with a cut), slate skirt to the hull, orange livery stripe, rivet rows, the stencil."""
    if plate is None:
        a.add(bm_extrude(HX_OUT, 0.0, HX_T, cham=0.012, back=False), 'HullCream', mat=HX_F)
    else:
        a.add(plate, None, mat=HX_F, keep_uv=True)
    sk_o, sk_i = offset_poly(ccw(HX_OUT), -0.002), offset_poly(ccw(HX_OUT), -0.035)
    a.add(bm_band(sk_o + sk_o[:1], sk_i + sk_i[:1], -0.075, 0.0), 'PanelSlate', mat=HX_F)
    a.add(bm_extrude(rect(-0.885, -0.44, 0.885, -0.30), HX_T, HX_T + 0.002), 'ShuttleOrange', mat=HX_F)
    for p_ in HX_EDGE_RIVETS:
        if gone and p_ in HX_GONE:
            a.add(bm_disc(0.010, 10), 'Ink', mat=HX_F @ T(p_[0], p_[1], HX_T + 0.0005))
        else:
            rivet_head(a, HX_F, p_[0], p_[1], HX_T)
    text(a, 'PLEASE DO NOT DENT', 0.032, 'Ink', HX_F, 0.48, 0.34, HX_T + 0.0005, max_w=0.72, res=2)
    a.socket('Hole', mat=HX_F @ T(HX_HOLE[0], HX_HOLE[1], HX_T) @ OUTX)
    a.socket('PlateSnap', mat=HX_F @ T(HX_PLATE[0], HX_PLATE[1], HX_T + 0.001))
    for i_, (x_, y_) in enumerate(HX_RIVETS):
        a.socket(f'Rivet_{i_ + 1}', mat=HX_F @ T(x_, y_, HX_T + 0.021))


def hull_plate(a, frame, handles=True, holes=True):
    """The 1.0 m replacement hull plate (Panel Slate, 2 cm), stencil in Hull Cream. frame z = out, plate back at z 0."""
    a.add(bm_extrude(rrect(1.0, 1.0, 0.03, 3), 0.0, 0.02, cham=0.004), 'PanelSlate', mat=frame)
    if holes:
        for x_, y_ in HX_RIVETS:
            a.add(bm_disc(0.022, 10), 'Ink', mat=frame @ T(x_, y_ - HX_PLATE[1], 0.0202))
    text(a, 'HULL PLATE', 0.075, 'HullCream', frame, 0, 0.04, 0.0202, max_w=0.70, res=2)
    text(a, 'PROPERTY OF GOPHER SPACELINES', 0.030, 'HullCream', frame, 0, -0.08, 0.0202, max_w=0.70, res=2)
    text(a, 'PLEASE RETURN', 0.030, 'HullCream', frame, 0, -0.14, 0.0202, max_w=0.70, res=2)
    if handles:
        for sy in (-1, 1):                         # two Hi-Vis bar handles on the outer face, low on the plate
            for sx in (-1, 1):
                a.add(bm_cyl(0.012, 0.05, 8), 'ChromeTrim', mat=frame @ T(sx * 0.08, sy * 0.30 - 0.12, 0.045))
            a.add(bm_capsule(0.018, 0.22, 10), 'HiVisYellow', mat=frame @ T(0, sy * 0.30 - 0.12, 0.072) @ R(0, 90, 0))


_xj = [HZR.uniform(0.9, 1.08) for _ in range(8)]
HX_BOWL = [(HX_HOLE[0] + 0.30 * _xj[k] * math.cos(math.radians(22.5 + 45 * k)),
            HX_HOLE[1] + 0.21 * _xj[k] * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
HX_PEAK = Vector((HX_HOLE[0] + 0.02, HX_HOLE[1] - 0.012, HX_T - 0.045))
_hxj = [HZR.uniform(0.9, 1.0) for _ in range(26)]
HX_HOLE_PTS = [(HX_HOLE[0] + 0.25 * (1.0 if k % 2 == 0 else 0.70) * _hxj[k] * math.cos(math.pi * k / 13),
                HX_HOLE[1] + 0.15 * (1.0 if k % 2 == 0 else 0.70) * _hxj[k] * math.sin(math.pi * k / 13)) for k in range(26)]


def hx_plate_cut(poly):
    plate = bm_uv(bm_extrude(HX_OUT, 0.0, HX_T, cham=0.012), 'HullCream')
    return bool_cut(plate, [bm_uv(bm_extrude(poly, -0.01, HX_T + 0.01), 'PanelSlate')])


def hx_bowl(a):
    """Dent pushed into the ship: an 8-facet bowl 60 x 42, 4.5 deep, cream flanks to a shoulder ring, bare slate
    inner cone, two Ink creases, four short stress cracks out from the rim. Hard-edged and flat-shaded."""
    b = [Vector((x, y, HX_T)) for x, y in HX_BOWL]
    m = [Vector((HX_PEAK.x + (bk.x - HX_PEAK.x) * 0.55, HX_PEAK.y + (bk.y - HX_PEAK.y) * 0.55, HX_T - 0.030 * _mj[k]))
         for k, bk in enumerate(b)]
    for k in range(8):
        j = (k + 1) % 8
        a.add(bm_tris([tri_up([b[k], b[j], m[j]]), tri_up([b[k], m[j], m[k]])]), 'HullCream', mat=HX_F, **FLAT)
        a.add(bm_tris([tri_up([m[k], m[j], HX_PEAK])]), 'PanelSlate', mat=HX_F, **FLAT)
    for i, j in ((0, 4), (2, 6)):
        crease(a, [b[i], m[i], HX_PEAK, m[j], b[j]], 0.010, HX_F)
    for g in (60, 150, 245, 330):
        c_, s_ = math.cos(math.radians(g)), math.sin(math.radians(g))
        p0 = (HX_HOLE[0] + 0.31 * c_, HX_HOLE[1] + 0.22 * s_)
        p1 = (HX_HOLE[0] + 0.43 * c_, HX_HOLE[1] + 0.30 * s_)
        a.add(bm_extrude(poly_beam(p0, p1, 0.006), HX_T, HX_T + 0.0015), 'Ink', mat=HX_F)


def hx_scorch(a, z):
    """Two-tone burn round the hole: 14 long Ink spikes, 14 shorter Panel Slate ones between them (hard edges)."""
    for k in range(14):
        g = 360 * k / 14 + HZR.uniform(-6, 6)
        for sw_, r0, r1, gw, lift in (('Ink', (0.27, 0.17), (HZR.uniform(0.42, 0.55), HZR.uniform(0.27, 0.36)), 7, 0.0012),
                                      ('PanelSlate', (0.27, 0.17), (0.36, 0.235), 5, 0.0018)):
            gg = g if sw_ == 'Ink' else g + 180 / 14
            pts = [(HX_HOLE[0] + r0[0] * math.cos(math.radians(gg + s * gw)), HX_HOLE[1] + r0[1] * math.sin(math.radians(gg + s * gw)))
                   for s in (-1, 1)]
            pts.append((HX_HOLE[0] + r1[0] * math.cos(math.radians(gg)), HX_HOLE[1] + r1[1] * math.sin(math.radians(gg))))
            a.add(bm_flat_polys([ccw(pts)], z + lift), sw_, mat=HX_F)


def hx_hole(a, patched=False):
    """Seven petals bent INTO the ship 2.5-4.5 cm, the dark cabin (or the inside patch plate) seen through the hole."""
    if patched:
        a.add(bm_extrude(rrect(0.60, 0.60, 0.04, 3, *HX_HOLE), 0.002, 0.008), 'PanelSlate', mat=HX_F)
        for i_, p_ in enumerate(resample(offset_poly(ccw(HX_HOLE_PTS), 0.004), 0.05)):   # the weld bead, seen from behind
            a.add(bm_lathe_open([(0, 0.012), (0.008, 0)], 3), 'ChromeTrim', mat=HX_F @ T(p_[0], p_[1], 0.008) @ R(0, 0, 41 * i_), **FLAT)
    else:
        a.add(bm_flat_tri([offset_poly(ccw(HX_HOLE_PTS), 0.004)], 0.004), 'Ink', mat=HX_F)
    c = Vector((HX_HOLE[0], HX_HOLE[1], HX_T))
    for j, i in enumerate((0, 2, 4, 6, 8, 10, 12)):
        b1, b2 = Vector((*HX_HOLE_PTS[2 * i], HX_T)), Vector((*HX_HOLE_PTS[2 * i + 1], HX_T))
        tip = b2 + (c - b2) * 0.32 - Vector((0, 0, 0.025 + 0.02 * ((j * 0.37) % 1.0)))
        n_ = (b2 - b1).cross(tip - b1).normalized()
        if n_.z < 0:
            b1, b2 = b2, b1
            n_ = -n_
        th = n_ * 0.003
        prism = bm_tris([[b1, b2, tip], [b1 - th, tip - th, b2 - th], [b1, b1 - th, b2 - th, b2],
                         [b2, b2 - th, tip - th, tip], [tip, tip - th, b1 - th, b1]])
        bmesh.ops.recalc_face_normals(prism, faces=prism.faces)
        a.add(prism, 'PanelSlate', mat=HX_F, **FLAT)
        a.add(bm_tris([[b + n_ * 0.0003 for b in (b1, b2, tip)]]), 'HullCream', mat=HX_F, **FLAT)
    hx_scorch(a, HX_T)


_HXN = (' Pivot = the inside zone panel\'s pivot (floor level on the wall\'s inner face at the bay centre; +X along the ship,'
        ' +Y into the cabin, +Z up), so both sides of a zone share one transform. A flat bolt-on plate 1.80 x 1.08, 5 cm'
        ' thick, on the plane touching the hull at the 15 deg facet line (wall z 1.94, 15 deg back from vertical), with a'
        ' 7.5 cm Panel Slate skirt down to the faceted hull. Orange livery stripe, 24 chrome rivets, PLEASE DO NOT DENT'
        ' stencil. Sockets: Hole (+X out of the hull), PlateSnap (where SM_Tool_HullPlate goes, +Z out), Rivet_1..4'
        ' (SM_Tool_Rivet, one per rivet as the job progresses). No collision (the exterior hull mesh has it).')
hxi = Asset('SM_HullExt_Panel_Intact', 'Outer hull zone panel, intact.' + _HXN, nocol=True)
hx_base(hxi)
hxd = Asset('SM_HullExt_Panel_Dented', 'Outer hull zone panel, dented: an 8-facet bowl 60 x 42 pushed 4.5 cm in round the hole point (cream flanks, bare slate inner cone, two Ink creases, four stress cracks), three rivets popped (Ink holes). EVA fix: bang it out with SM_Tool_Mallet.' + _HXN, nocol=True)
hx_base(hxd, plate=hx_plate_cut(HX_BOWL), gone=True)
hx_bowl(hxd)
hxh = Asset('SM_HullExt_Panel_Holed', 'Outer hull zone panel, holed: jagged 50 x 30 hole, seven petals bent into the ship (cream outside, slate torn edges), the dark cabin (Ink) behind, a two-tone scorch star round it (Ink and Panel Slate spikes), three rivets popped. EVA fix after the inside patch: SM_Tool_HullPlate at PlateSnap, then four rivets.' + _HXN, nocol=True)
hx_base(hxh, plate=hx_plate_cut(HX_HOLE_PTS), gone=True)
hx_hole(hxh)
hxp = Asset('SM_HullExt_Panel_Patched', 'Outer hull zone panel, patched from inside: as _Holed, but the back of the slate inside patch plate and its chrome weld bead show through the hole instead of the dark cabin. Still needs the outside plate.' + _HXN, nocol=True)
hx_base(hxp, plate=hx_plate_cut(HX_HOLE_PTS), gone=True)
hx_hole(hxp, patched=True)
hxf = Asset('SM_HullExt_Panel_Fixed', 'Outer hull zone panel, fixed from outside: the intact panel with the 1.0 m slate replacement plate riveted over the old hole, 3 deg off square, four chrome rivet heads at its corners, HULL PLATE / PROPERTY OF GOPHER SPACELINES / PLEASE RETURN in cream. It interrupts the orange livery stripe (the joke: repairs show their history).' + _HXN, nocol=True)
hx_base(hxf)
_hpf = HX_F @ T(HX_PLATE[0], HX_PLATE[1], HX_T) @ R(0, 0, 3)
hull_plate(hxf, _hpf, handles=False, holes=False)
for x_, y_ in HX_RIVETS:
    rivet_head(hxf, _hpf, x_, y_ - HX_PLATE[1], 0.02, r=0.03)

# ---------------------------------------------------------------- 5. mesh decals for the outside (pivot centre, +Z out)
dsc = Asset('SM_HullExt_Decal_Scorch', 'Outside scorch decal (an asteroid hit or a rocket burn that left no hole): an Ink core 30 cm with 12 long Ink spikes to 0.9 m and 12 Panel Slate spikes between them, hard-edged, 2 mm. Pivot at the centre, +Z out of the hull; place it 2 mm proud (flat: keep it on flat-ish hull, under 15 deg of curve across it). No collision.', nocol=True)
dsc.add(bm_extrude(ngon(0.15, 12), 0.0, 0.0012), 'Ink')
for k in range(12):
    g = 30 * k + HZR.uniform(-5, 5)
    dsc.add(bm_extrude(ccw([(0.13 * math.cos(math.radians(g - 13)), 0.13 * math.sin(math.radians(g - 13))),
                            (0.13 * math.cos(math.radians(g + 13)), 0.13 * math.sin(math.radians(g + 13))),
                            (HZR.uniform(0.36, 0.45) * math.cos(math.radians(g)), HZR.uniform(0.36, 0.45) * math.sin(math.radians(g)))]), 0.0, 0.0012), 'Ink')
    g2 = g + 15
    dsc.add(bm_extrude(ccw([(0.12 * math.cos(math.radians(g2 - 8)), 0.12 * math.sin(math.radians(g2 - 8))),
                            (0.12 * math.cos(math.radians(g2 + 8)), 0.12 * math.sin(math.radians(g2 + 8))),
                            (0.27 * math.cos(math.radians(g2)), 0.27 * math.sin(math.radians(g2)))]), 0.0, 0.0020), 'PanelSlate')
dsc.add(bm_extrude(ngon(0.07, 8, rot=11), 0.0, 0.0022), 'PanelSlate')

ddt = Asset('SM_HullExt_Decal_Dent', 'Outside ding decal (small dents, the nose cone after a docking bump): a bare Panel Slate irregular octagon 45 x 32 with two Ink creases and four short Ink stress cracks, 2 mm, hard-edged. Pivot at the centre, +Z out. No collision.', nocol=True)
_dd = [(0.225 * HZR.uniform(0.85, 1.05) * math.cos(math.radians(22.5 + 45 * k)), 0.16 * HZR.uniform(0.85, 1.05) * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
ddt.add(bm_extrude(ccw(_dd), 0.0, 0.0015), 'PanelSlate')
for i, j in ((0, 4), (2, 6)):
    ddt.add(bm_extrude(poly_beam(_dd[i], _dd[j], 0.009), 0.0015, 0.0022), 'Ink')
for k in (1, 3, 5, 7):
    p0 = Vector(_dd[k]); ddt.add(bm_extrude(poly_beam(tuple(p0 * 0.95), tuple(p0 * 1.35), 0.006), 0.0, 0.0022), 'Ink')

# ---------------------------------------------------------------- 6. thruster pod (intact / bent): pivot at the pylon
# base on the hull, +Z out of the hull, +X toward the nose. The pod is symmetric about its XZ plane, so one mesh
# serves both sides: place it with +Z out of that side's hull and +X toward the nose.
PD_KINK = 0.16
PD_BENT = T(0, 0, PD_KINK) @ R(28, 0, 12) @ T(0, 0, -PD_KINK)     # the bent pod: rolled 28 deg, yawed 12, at the kink


def thruster_pod(name, bent, note):
    a = Asset(name, note)
    PF = PD_BENT if bent else Matrix.Identity(4)
    a.add(bm_extrude(rrect(0.56, 0.40, 0.05, 3), 0.0, 0.035, cham=0.008), 'PanelSlate')
    for i_, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        if bent and sx > 0:                         # the two front bolts sheared: Ink holes, slate stubs
            a.add(bm_disc(0.022, 8), 'Ink', (sx * 0.21, sy * 0.13, 0.0355))
            a.add(bm_prism(ngon(0.014, 6), 0.035, 0.045), 'PanelSlate', (sx * 0.21, sy * 0.13, 0), **FLAT)
        else:
            a.add(bm_prism(ngon(0.026, 6), 0.035, 0.065), 'ChromeTrim', (sx * 0.21, sy * 0.13, 0), **FLAT)
        a.socket(f'Bolt_{i_ + 1}', loc=(sx * 0.21, sy * 0.13, 0.065))
    a.add(bm_hexa([(-0.22, -0.07, 0.035), (0.22, -0.07, 0.035), (0.22, 0.07, 0.035), (-0.22, 0.07, 0.035),
                   (-0.21, -0.06, PD_KINK), (0.21, -0.06, PD_KINK), (0.21, 0.06, PD_KINK), (-0.21, 0.06, PD_KINK)]), 'HullCream')
    a.add(bm_hexa([(-0.21, -0.06, PD_KINK), (0.21, -0.06, PD_KINK), (0.21, 0.06, PD_KINK), (-0.21, 0.06, PD_KINK),
                   (-0.27, -0.06, 0.38), (0.12, -0.06, 0.38), (0.12, 0.06, 0.38), (-0.27, 0.06, 0.38)]), 'HullCream', mat=PF)
    a.add(bm_capsule(0.17, 0.95, 14), 'HullCream', mat=PF @ T(0, 0, 0.50) @ R(0, 90, 0))
    a.add(bm_cyl(0.177, 0.07, 14), 'ShuttleOrange', mat=PF @ T(0.14, 0, 0.50) @ R(0, 90, 0))
    a.add(bm_lathe([(0.085, 0.0), (0.105, -0.08), (0.15, -0.20), (0.142, -0.20), (0.097, -0.08), (0.077, 0.0)], 14), 'ChromeTrim',
          mat=PF @ T(-0.43, 0, 0.50) @ R(0, 90, 0))
    a.add(bm_disc(0.08, 10), 'Ink', mat=PF @ T(-0.45, 0, 0.50) @ R(0, -90, 0))
    for d_ in ((0, 1, 0), (0, -1, 0), (0, 0, 1)):     # three RCS cones near the nose
        m_ = PF @ T(0.30, 0.165 * d_[1], 0.50 + 0.165 * d_[2]) @ Vector(d_).to_track_quat('Z', 'X').to_matrix().to_4x4()
        a.add(bm_cyl(0.024, 0.05, 8, r2=0.034), 'ChromeTrim', mat=m_ @ T(0, 0, 0.02))
    for side in (1, -1):                             # PRY HERE tag on both pylon faces (Hi-Vis = use this)
        fr = PF @ T(-0.06, side * 0.0605, 0.27) @ FACE['+Y' if side > 0 else '-Y']
        a.add(bm_extrude(rrect(0.17, 0.05, 0.008, 2), 0.0, 0.0015), 'HiVisYellow', mat=fr)
        a.add(bm_extrude([(-0.02, -0.03), (0.02, -0.03), (0.0, -0.065)], 0.0, 0.0015), 'HiVisYellow', mat=fr)
        text(a, 'PRY HERE', 0.022, 'Ink', fr, 0, 0, 0.0016, max_w=0.15, res=2)
    if bent:                                         # torn collar at the kink: spiky slate shards and two Ink creases
        for k in range(10):
            g = 36 * k + 9
            c_, s_ = math.cos(math.radians(g)), math.sin(math.radians(g))
            base = [(0.215 * c_ - 0.03 * s_, 0.065 * s_ + 0.03 * c_ * 0.3), (0.215 * c_ + 0.03 * s_, 0.065 * s_ - 0.03 * c_ * 0.3)]
            tip = (0.26 * c_, 0.10 * s_, PD_KINK + HZR.uniform(0.03, 0.07))
            a.add(bm_tris([tri_up([(base[0][0], base[0][1], PD_KINK - 0.02), (base[1][0], base[1][1], PD_KINK - 0.02), tip], (c_, s_, 0.3))]),
                  'PanelSlate', **FLAT)
        for y_ in (-1, 1):
            a.add(bm_extrude(poly_beam((-0.2, PD_KINK + 0.01), (0.2, PD_KINK - 0.01), 0.012), 0, 0.003), 'Ink',
                  mat=T(0, y_ * 0.0615, 0) @ FACE['+Y' if y_ > 0 else '-Y'] @ T(0, 0, 0))
    a.socket('Nozzle', mat=PF @ sock_xz((-0.64, 0, 0.50), (-1, 0, 0), (0, 0, 1)))
    a.socket('PryPoint', mat=sock_xz((0.0, 0.07, PD_KINK), (0, 1, 0), (0, 0, 1)))
    a.col((0.44, 0.14, 0.38), (0, 0, 0.19))
    a.col((1.10, 0.36, 0.36), mat=PF @ T(-0.08, 0, 0.50))
    return a


_PDN = (' Pivot at the pylon base on the hull, +Z out of the hull, +X toward the nose (the same mesh serves both sides).'
        ' Slate flange, four chrome bolts (sockets Bolt_1..4, +Z up), cream pylon and pod capsule (r 0.17, 0.95 long),'
        ' orange band, chrome nozzle bell aft (SOCKET_Nozzle, +X along the exhaust: NS_SmokeWisp when Broken), three'
        ' RCS cones, Hi-Vis PRY HERE tags on both pylon faces. SOCKET_PryPoint at the kink (pry bar tip). 2 UCX boxes.')
thruster_pod('SM_HullExt_ThrusterPod_Intact', False, 'Thruster pod, intact.' + _PDN)
thruster_pod('SM_HullExt_ThrusterPod_Bent', True, 'Thruster pod, bent (Broken): the upper pylon and pod rolled 28 deg and yawed 12 at the kink (16 cm up), a torn collar of slate shards and Ink creases there, the two front bolts sheared (Ink holes, slate stubs). EVA fix: pry it back with SM_Tool_PryBar at PryPoint, then the wrench on the bolts; swap to _Intact.' + _PDN)

# ---------------------------------------------------------------- 7. antenna mast and dish
AM_TOP = 1.18
am = Asset('SM_HullExt_AntennaMast', 'Antenna mast: slate flange r 0.18 with four chrome bolts, slate foot, chrome tube r 0.032 to 1.10 m, orange band, slate top collar to 1.18 m. Pivot at the base on the hull, +Z out. SOCKET_Dish at the collar top (+Z up: SM_HullExt_AntennaDish plugs in here with zero offset), SOCKET_Cable on the collar side (+X out) for the safety cable the broken dish hangs from. 1 UCX box.')
am.add(bm_cyl(0.18, 0.04, 16, bev=0.008), 'PanelSlate', (0, 0, 0.02))
for k in range(4):
    am.add(bm_prism(ngon(0.022, 6), 0.04, 0.065), 'ChromeTrim', (0.13 * math.cos(math.radians(45 + 90 * k)), 0.13 * math.sin(math.radians(45 + 90 * k)), 0), **FLAT)
am.add(bm_cyl(0.05, 0.22, 12, r2=0.036), 'PanelSlate', (0, 0, 0.15))
am.add(bm_cyl(0.032, 0.86, 12), 'ChromeTrim', (0, 0, 0.68))
am.add(bm_cyl(0.036, 0.08, 12), 'ShuttleOrange', (0, 0, 0.60))
am.add(bm_cyl(0.06, 0.08, 14, bev=0.01), 'PanelSlate', (0, 0, AM_TOP - 0.04))
am.add(bm_torus(0.02, 0.006, 10, 6), 'HiVisYellow', (0.07, 0, AM_TOP - 0.06), (90, 0, 0))
am.socket('Dish', loc=(0, 0, AM_TOP))
am.socket('Cable', loc=(0.09, 0, AM_TOP - 0.06))
am.col((0.12, 0.12, AM_TOP), (0, 0, AM_TOP / 2))

amt = Asset('SM_HullExt_AntennaMast_Torn', 'Antenna mast overlay, dish torn off (Broken): nine spiky slate shards round the collar top and an Ink socket hole. Show it on top of SM_HullExt_AntennaMast (same pivot) while the dish is off; hide it when the dish is re-seated. No collision.', nocol=True)
amt.add(bm_disc(0.045, 10), 'Ink', (0, 0, AM_TOP + 0.001))
for k in range(9):
    g = 40 * k + HZR.uniform(-8, 8)
    c_, s_ = math.cos(math.radians(g)), math.sin(math.radians(g))
    b0 = Vector((0.058 * math.cos(math.radians(g - 14)), 0.058 * math.sin(math.radians(g - 14)), AM_TOP - 0.01))
    b1 = Vector((0.058 * math.cos(math.radians(g + 14)), 0.058 * math.sin(math.radians(g + 14)), AM_TOP - 0.01))
    tip = Vector((0.075 * c_, 0.075 * s_, AM_TOP + HZR.uniform(0.04, 0.09)))
    nrm = (b1 - b0).cross(tip - b0).normalized()
    th = nrm * 0.004
    pr_ = bm_tris([[b0, b1, tip], [b0 - th, tip - th, b1 - th], [b0, b0 - th, b1 - th, b1], [b1, b1 - th, tip - th, tip], [tip, tip - th, b0 - th, b0]])
    bmesh.ops.recalc_face_normals(pr_, faces=pr_.faces)
    amt.add(pr_, 'PanelSlate', **FLAT)

AD_F = T(0.05, 0, 0.27) @ R(0, 50, 0)            # dish frame: +Z = where the dish looks (forward and up)
AD_R, AD_D, AD_T = 0.45, 0.12, 0.03


def dish_z(r):
    return AD_D * (r / AD_R) ** 2


def antenna_dish(name, bent, note):
    a = Asset(name, note)
    a.add(bm_cyl(0.045, 0.13, 12), 'PanelSlate', (0, 0, 0.065))
    a.add(bm_cyl(0.052, 0.02, 12, bev=0.004), 'ChromeTrim', (0, 0, 0.012))
    a.add(bm_box(0.16, 0.12, 0.08, 0.01), 'PanelSlate', (0.02, 0, 0.17), (0, 25, 0))
    rs_ = [AD_R * k / 6 for k in range(7)]
    bowl = bm_outward(bm_lathe_open([(r, dish_z(r)) for r in rs_], 20), (0, 0, -1.0))
    back = bm_outward(bm_lathe_open([(r, dish_z(r) - AD_T) for r in rs_], 20), (0, 0, 1.0))
    rim = bm_torus(AD_R, 0.016, 20, 6)
    bmesh.ops.translate(rim, verts=rim.verts, vec=(0, 0, AD_D - AD_T / 2))
    parts = [(bowl, 'HullCream'), (back, 'PanelSlate'), (rim, 'ChromeTrim')]
    if bent:                                       # one side folded back and crumpled: flat facets, spiky
        rr = __import__('random').Random(9)
        for b_, _ in parts:
            for v in b_.verts:
                if v.co.x > 0.08:
                    k_ = (v.co.x - 0.08) / (AD_R - 0.08)
                    v.co.z -= 0.30 * k_ ** 1.3 + rr.uniform(-0.012, 0.012) * k_
                    v.co.x -= 0.10 * k_ ** 2
                    v.co.y += rr.uniform(-0.01, 0.01) * k_
    for b_, sw_ in parts:
        a.add(b_, sw_, mat=AD_F, **(FLAT if bent else {}))
    feet = [(0.43 * math.cos(math.radians(g)), 0.43 * math.sin(math.radians(g)), AD_D - 0.005) for g in (180, 60, 300)]
    focus = (0.0, 0.0, 0.30)
    if bent:                                       # the feed snapped off: one strut stub, an Ink end
        cord(a, [tuple(AD_F @ Vector(feet[0])), tuple(AD_F @ Vector((-0.30, 0.0, 0.19)))], 0.008, 'ChromeTrim')
        a.add(bm_disc(0.009, 6), 'Ink', mat=AD_F @ T(-0.30, 0, 0.192))
    else:
        for f_ in feet:
            cord(a, [tuple(AD_F @ Vector(f_)), tuple(AD_F @ Vector(focus))], 0.008, 'ChromeTrim')
        a.add(bm_cyl(0.06, 0.08, 12, r2=0.035), 'ShuttleOrange', mat=AD_F @ T(0, 0, 0.33))
    badge(a, 0.10, AD_F @ T(0, 0, -AD_T - 0.004) @ R(180, 0, 0))
    for sx in (-1, 1):                              # two Hi-Vis carry handles on the back (10 kg, two hands)
        hx_, hz_ = sx * 0.27, dish_z(0.27) - AD_T
        if bent and sx > 0:
            hz_ -= 0.30 * ((0.27 - 0.08) / (AD_R - 0.08)) ** 1.3
            hx_ -= 0.10 * ((0.27 - 0.08) / (AD_R - 0.08)) ** 2
        for sy in (-1, 1):
            a.add(bm_cyl(0.01, 0.07, 8), 'ChromeTrim', mat=AD_F @ T(hx_, sy * 0.07, hz_ - 0.035))
        a.add(bm_capsule(0.016, 0.20, 10), 'HiVisYellow', mat=AD_F @ T(hx_, 0, hz_ - 0.07) @ R(90, 0, 0))
        a.socket('Grip_L' if sx < 0 else 'Grip_R', mat=AD_F @ T(hx_, 0, hz_ - 0.07) @ R(0, 180, 0))
    a.socket('Plug', loc=(0, 0, 0))
    a.socket('Cable', loc=(0.05, 0, 0.06))
    a.col_hull(hull_pts([tuple(AD_F @ Vector((AD_R * math.cos(math.radians(g)), AD_R * math.sin(math.radians(g)), z_)))
                         for g in range(0, 360, 30) for z_ in (AD_D, -AD_T - 0.08)] + [(0, 0, 0)], 32))
    return a


_ADN = (' Pivot at the plug end of the spigot (+Z up the spigot): plugs into the mast SOCKET_Dish with zero offset.'
        ' Dish r 0.45, 12 cm deep, looking forward and up 40 deg; cream inside, slate back with a Gibby badge, chrome'
        ' rim, two Hi-Vis carry handles on the back (sockets Grip_L / Grip_R, +X toward the dish). SOCKET_Cable on the'
        ' spigot for the safety cable (the plan: the broken dish hangs from the mast on a short cable). 1 convex UCX.')
antenna_dish('SM_HullExt_AntennaDish', False, 'Antenna dish (10 kg), intact: three chrome feed struts to an orange feed horn.' + _ADN)
antenna_dish('SM_HullExt_AntennaDish_Bent', True, 'Antenna dish, bent (Broken): one side folded back 30 cm and crumpled (flat facets), the feed horn snapped off (one strut stub, Ink end). Hangs off the mast on its cable; the EVA crew carries it back and re-seats it (swap to the intact dish).' + _ADN)

# ---------------------------------------------------------------- 8. engine nozzle (intact / scorched)
EN_OUT = [(0.42, 0.22), (0.36, 0.32), (0.50, 0.70), (0.76, 1.25), (0.84, 1.40)]
EN_IN = [(0.80, 1.40), (0.72, 1.25), (0.46, 0.70), (0.32, 0.32), (0.38, 0.22)]


def en_r(z):
    for (r0, z0), (r1, z1) in zip(EN_OUT, EN_OUT[1:]):
        if z0 <= z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return EN_OUT[-1][0]


def engine_nozzle(name, scorched, note):
    a = Asset(name, note)
    a.add(bm_cyl(0.72, 0.08, 24, bev=0.015), 'HullCream', (0, 0, 0.04))
    a.add(bm_cyl(0.50, 0.14, 24), 'ShuttleOrange', (0, 0, 0.15))
    a.add(bm_lathe(EN_OUT + EN_IN, 24), 'HullCream')
    a.add(bm_outward(bm_lathe_open([(r - 0.006, z) for r, z in EN_IN[::-1]], 24), (0, 0, -5.0)), 'Ink')   # inner lining, 6 mm in
    a.add(bm_disc(0.36, 16), 'Ink', (0, 0, 0.30))
    a.add(bm_torus(0.82, 0.03, 24, 6), 'ChromeTrim', (0, 0, 1.40))
    a.add(bm_torus(en_r(0.70) + 0.004, 0.014, 24, 6), 'ChromeTrim', (0, 0, 0.70))
    for k in range(8):
        a.add(bm_prism(ngon(0.03, 6), 0.08, 0.11), 'ChromeTrim', (0.62 * math.cos(math.radians(22.5 + 45 * k)), 0.62 * math.sin(math.radians(22.5 + 45 * k)), 0), **FLAT)
    if scorched:                                    # burn tongues licking back from the rim: Ink, with slate between
        for k in range(9):
            g = 40 * k + HZR.uniform(-6, 6)
            for sw_, w_, z_tip, lift in (('Ink', 11, HZR.uniform(0.55, 0.8), 0.004), ('PanelSlate', 6, 1.05, 0.006)):
                gg = g if sw_ == 'Ink' else g + 20
                quads = []
                zs_ = [1.38, 1.15, 0.95, z_tip]
                ws_ = [w_, w_ * 0.75, w_ * 0.45, 0.0]
                pts_l = [(en_r(z) + lift, gg - w) for z, w in zip(zs_, ws_)]
                pts_r = [(en_r(z) + lift, gg + w) for z, w in zip(zs_, ws_)]
                P = lambda r, g_, z: Vector((r * math.cos(math.radians(g_)), r * math.sin(math.radians(g_)), z))
                for i_ in range(3):
                    out_ = Vector((math.cos(math.radians(gg)), math.sin(math.radians(gg)), 0.3))
                    quads.append(tri_up([P(*pts_l[i_], zs_[i_]), P(*pts_r[i_], zs_[i_]), P(*pts_r[i_ + 1], zs_[i_ + 1]), P(*pts_l[i_ + 1], zs_[i_ + 1])], out_)
                                 if i_ < 2 else tri_up([P(*pts_l[i_], zs_[i_]), P(*pts_r[i_], zs_[i_]), P(*pts_l[i_ + 1], zs_[i_ + 1])], out_))
                a.add(bm_tris(quads), sw_, **FLAT)
        a.add(bm_torus(0.82, 0.032, 24, 6), 'Ink', (0, 0, 1.40))       # the rim burnt dark
    a.socket('Exhaust', mat=sock_xz((0, 0, 1.40), (0, 0, 1), (1, 0, 0)))
    a.col_hull([(0.84 * math.cos(math.radians(g)), 0.84 * math.sin(math.radians(g)), z_) for g in range(0, 360, 30) for z_ in (0.0, 1.43)])
    return a


_ENN = (' Pivot at the mount ring centre on the aft hull, +Z along the exhaust (out of the hull). Cream mount ring r 0.72'
        ' with eight chrome bolts, orange collar, cream bell (r 0.36 throat to 0.84 at 1.40 m) lined Ink inside, chrome rim'
        ' and mid band. SOCKET_Exhaust at the rim centre (+X along the exhaust). 1 convex UCX.')
engine_nozzle('SM_HullExt_EngineNozzle_Intact', False, 'Engine nozzle, intact.' + _ENN)
engine_nozzle('SM_HullExt_EngineNozzle_Scorched', True, 'Engine nozzle, scorched (engine bay on fire or holed): nine Ink burn tongues licking back from the rim with Panel Slate ones between, the rim burnt Ink. Outside only, like the plan says.' + _ENN)

# ---------------------------------------------------------------- 9. grab rails (EVA): Hi-Vis with Cabin Teal bands
# Hi-Vis = you can grab this (ArtStyle); the EVA spec's orange-and-teal becomes Hi-Vis-and-teal (design note in the
# brief). Bar r 0.02 (4 cm thick) centred 9 cm off the hull on chrome posts. Pivot at the start of the run on the hull,
# +Z out of the hull, the run along +X.
GR_Z, GR_R = 0.09, 0.02


def gr_run(a, p0, p1):
    p0, p1 = Vector(p0), Vector(p1)
    L = (p1 - p0).length
    d = (p1 - p0) / L
    t, k = 0.0, 0
    while t < L - 1e-6:
        seg = min(0.16 if k % 2 == 0 else 0.04, L - t)
        m, l_ = along(tuple(p0 + d * t), tuple(p0 + d * (t + seg)))
        a.add(bm_cyl(GR_R, l_, 10), 'HiVisYellow' if k % 2 == 0 else 'CabinTeal', mat=m)
        t += seg
        k += 1


def gr_post(a, x, y):
    a.add(bm_extrude(rrect(0.07, 0.05, 0.012, 2, x, y), 0.0, 0.012, cham=0.003), 'PanelSlate')
    a.add(bm_cyl(0.011, GR_Z - 0.012, 8), 'ChromeTrim', (x, y, 0.012 + (GR_Z - 0.012) / 2))


def gr_cap(a, p):
    a.add(bm_sphere(GR_R + 0.004, 10, 6), 'ChromeTrim', p)


def gr_bend(a, c, R_, a0, a1, n=5):
    pts = [(c[0] + R_ * math.cos(math.radians(a0 + (a1 - a0) * k / n)), c[1] + R_ * math.sin(math.radians(a0 + (a1 - a0) * k / n)), GR_Z) for k in range(n + 1)]
    cord(a, pts, GR_R, 'HiVisYellow', 10)


_GRN = ' Bar r 0.02 (4 cm), 9 cm off the hull on chrome posts with slate feet, Hi-Vis with a Cabin Teal band every 20 cm (grab = Hi-Vis), chrome end caps. Pivot at the start of the run on the hull, +Z out of the hull, the run along +X. Snap sockets at each open end: +X points out of the end along the rail, +Z out of the hull, so the next piece snaps on with its own start at zero offset. UCX boxes round the bars (the hand trace hits them).'
grs = Asset('SM_EVA_GrabRail_Straight', 'Grab rail, straight 1.0 m, three posts.' + _GRN)
gr_run(grs, (0, 0, GR_Z), (1.0, 0, GR_Z))
for x_ in (0.1, 0.5, 0.9):
    gr_post(grs, x_, 0)
gr_cap(grs, (0, 0, GR_Z)); gr_cap(grs, (1.0, 0, GR_Z))
grs.socket('Snap_A', mat=sock_xz((0, 0, 0), (-1, 0, 0), (0, 0, 1)))
grs.socket('Snap_B', mat=sock_xz((1.0, 0, 0), (1, 0, 0), (0, 0, 1)))
grs.col((1.04, 0.06, 0.06), (0.5, 0, GR_Z))

grc = Asset('SM_EVA_GrabRail_Corner90', 'Grab rail, 90 deg corner: 0.5 m along +X, a bend of radius 0.10, 0.5 m along +Y (turns left seen from above).' + _GRN)
gr_run(grc, (0, 0, GR_Z), (0.40, 0, GR_Z))
gr_bend(grc, (0.40, 0.10), 0.10, -90, 0)
gr_run(grc, (0.50, 0.10, GR_Z), (0.50, 0.50, GR_Z))
for x_, y_ in ((0.1, 0), (0.5, 0.4)):
    gr_post(grc, x_, y_)
gr_cap(grc, (0, 0, GR_Z)); gr_cap(grc, (0.5, 0.5, GR_Z))
grc.socket('Snap_A', mat=sock_xz((0, 0, 0), (-1, 0, 0), (0, 0, 1)))
grc.socket('Snap_B', mat=sock_xz((0.5, 0.5, 0), (0, 1, 0), (0, 0, 1)))
grc.col((0.50, 0.06, 0.06), (0.23, 0, GR_Z)); grc.col((0.06, 0.48, 0.06), (0.5, 0.27, GR_Z))

grt = Asset('SM_EVA_GrabRail_Tee', 'Grab rail, T junction: 1.0 m along +X with a 0.5 m branch to +Y from its middle, a chrome ball at the joint.' + _GRN)
gr_run(grt, (0, 0, GR_Z), (1.0, 0, GR_Z))
gr_run(grt, (0.5, 0.0, GR_Z), (0.5, 0.5, GR_Z))
grt.add(bm_sphere(0.03, 12, 8), 'ChromeTrim', (0.5, 0, GR_Z))
for x_, y_ in ((0.1, 0), (0.9, 0), (0.5, 0.4)):
    gr_post(grt, x_, y_)
for p_ in ((0, 0, GR_Z), (1.0, 0, GR_Z), (0.5, 0.5, GR_Z)):
    gr_cap(grt, p_)
grt.socket('Snap_A', mat=sock_xz((0, 0, 0), (-1, 0, 0), (0, 0, 1)))
grt.socket('Snap_B', mat=sock_xz((1.0, 0, 0), (1, 0, 0), (0, 0, 1)))
grt.socket('Snap_C', mat=sock_xz((0.5, 0.5, 0), (0, 1, 0), (0, 0, 1)))
grt.col((1.04, 0.06, 0.06), (0.5, 0, GR_Z)); grt.col((0.06, 0.48, 0.06), (0.5, 0.26, GR_Z))

# ---------------------------------------------------------------- 10. hatch wheel and the outer hatch
hw = Asset('SM_Airlock_HatchWheel', 'Hatch wheel (both airlock doors): Hi-Vis rim r 0.17 (2 cm tube), three slate spokes, chrome hub. Spins on local Z while the door unlocks (about 2 turns). Pivot at the hub back centre, +Z out of the door. No collision (the door has it).', nocol=True)
hw.add(bm_torus(0.17, 0.02, 24, 8), 'HiVisYellow', (0, 0, 0.06))
for k in range(3):
    hw.add(bm_box(0.15, 0.022, 0.018, 0.005), 'PanelSlate', mat=R(0, 0, 90 + 120 * k) @ T(0.085, 0, 0.06))
hw.add(bm_cyl(0.045, 0.06, 14, bev=0.008), 'ChromeTrim', (0, 0, 0.03))
hw.add(bm_cyl(0.022, 0.012, 12), 'ShuttleOrange', (0, 0, 0.065))

ohf = Asset('SM_Airlock_OuterHatchFrame', 'Outer airlock hatch frame, set in the hull: slate ring r 0.55-0.80 (15 cm into the hull, 5 cm proud), chrome lip, a hazard-stripe ring of 20 Hi-Vis and Ink blocks on its face (moving machinery), slate hinge block on +X, a cream AIRLOCK / KNOCK FIRST placard below. Pivot at the opening centre in the hull plane, +Z out of the hull, +X toward the hinge. SOCKET_Hinge (leaf pivot), SOCKET_TetherAnchor (beside the hatch, for SM_Airlock_TetherAnchor mounted outside). 4 UCX boxes round the opening.')
ohf.add(bm_lathe([(0.55, -0.15), (0.80, -0.15), (0.80, 0.03), (0.77, 0.05), (0.58, 0.05), (0.55, 0.03)], 28), 'PanelSlate')
ohf.add(bm_torus(0.565, 0.022, 28, 6), 'ChromeTrim', (0, 0, 0.05))
for k in range(20):
    ohf.add(bm_sector(0.61, 0.75, 18 * k, 18 * (k + 1), 2, 0.05, 0.053), 'HiVisYellow' if k % 2 == 0 else 'Ink')
ohf.add(bm_box(0.12, 0.30, 0.10, 0.015), 'PanelSlate', (0.84, 0, 0.05))
_plq = T(0, -0.98, 0.004)
ohf.add(bm_extrude(rrect(0.46, 0.15, 0.02, 3), 0.0, 0.006, cham=0.002), 'HullCream', mat=_plq)
text(ohf, 'AIRLOCK', 0.045, 'Ink', _plq, 0, 0.025, 0.0062, max_w=0.42, res=2)
text(ohf, 'KNOCK FIRST', 0.024, 'Ink', _plq, 0, -0.035, 0.0062, max_w=0.42, res=2)
ohf.socket('Hinge', loc=(0.68, 0, 0.08))
ohf.socket('TetherAnchor', mat=sock_xz((-0.98, 0.0, 0.0), (0, 0, 1), (0, 1, 0)))
for k in range(4):
    ohf.col((0.26, 1.6, 0.2), mat=R(0, 0, 90 * k) @ T(0.675, 0, -0.05))

ohl = Asset('SM_Airlock_OuterHatchLeaf', 'Outer airlock hatch leaf: domed cream disc r 0.56 with an orange ring, a small chrome porthole, a slate hinge arm. Pivot ON the hinge axis (frame SOCKET_Hinge), the disc centre at local (-0.68, 0, 0); swings open about local Y (0 = shut, +110 = open, outward). SOCKET_Wheel_Out (+Z out) and SOCKET_Wheel_In (+Z into the ship) for SM_Airlock_HatchWheel on both faces. 1 UCX box.')
LF = T(-0.68, 0, -0.08)
ohl.add(bm_lathe([(0, 0.11), (0.30, 0.10), (0.48, 0.075), (0.56, 0.045), (0.56, -0.02), (0, -0.02)], 28), 'HullCream', mat=LF)
ohl.add(bm_torus(0.44, 0.014, 28, 6), 'ShuttleOrange', mat=LF @ T(0, 0, 0.068))
ohl.add(bm_torus(0.075, 0.016, 14, 6), 'ChromeTrim', mat=LF @ T(0.0, 0.29, 0.10) @ R(-12, 0, 0))
ohl.add(bm_cyl(0.068, 0.012, 14), 'DeepSpaceGlass', mat=LF @ T(0.0, 0.29, 0.096) @ R(-12, 0, 0))
ohl.add(bm_box(0.24, 0.20, 0.05, 0.012), 'PanelSlate', (-0.06, 0, 0.0))
ohl.socket('Wheel_Out', mat=LF @ T(0, 0, 0.11))
ohl.socket('Wheel_In', mat=LF @ T(0, 0, -0.02) @ R(180, 0, 0))
ohl.col((1.12, 1.12, 0.13), mat=LF @ T(0, 0, 0.045))


SECTION = 'EVA'


def tube3d(pts, r, n=6, closed=False):
    """A tube of radius r along a 3D polyline (rotation-minimising frames). closed: joins the last ring to the first."""
    P = [Vector(p) for p in pts]
    bm = bmesh.new()
    rings, prev_u = [], None
    for i, p in enumerate(P):
        if closed:
            t = (P[(i + 1) % len(P)] - P[i - 1]).normalized()
        else:
            t = (P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]).normalized()
        if prev_u is None:
            u = t.cross(Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))).normalized()
        else:
            u = (prev_u - t * prev_u.dot(t)).normalized()
        w = t.cross(u)
        prev_u = u
        rings.append([bm.verts.new(p + (u * math.cos(2 * math.pi * k / n) + w * math.sin(2 * math.pi * k / n)) * r) for k in range(n)])
    pairs = list(zip(rings, rings[1:])) + ([(rings[-1], rings[0])] if closed else [])
    for A, B in pairs:
        for k in range(n):
            bm.faces.new((A[k], A[(k + 1) % n], B[(k + 1) % n], B[k]))
    if not closed:
        bm.faces.new(rings[0])
        bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def along_x(x0, x1, y=0.0, z=0.0):
    """Matrix for a Z-aligned part (bm_cyl, bm_capsule) laid along +X from x0 to x1."""
    return T((x0 + x1) / 2, y, z) @ R(0, 90, 0)


FY = FACE['-Y']             # wall props: face toward -Y, x = reader's right (+X), y = up (+Z), z = out (-Y)
PANEL_UP = R(0, 0, 90)      # face frame -> panel-frame socket (+Z out of the face, +X up), as the console sockets

# ---------------------------------------------------------------- 11. EVA suit pieces (attach to the crew mannequin)
# The suit body is the mannequin with a Shuttle Orange MI (see the brief); these are the hard parts. Helmet: pivot at
# the neck-ring centre, +X = where the face looks, +Z up. Tune the socket offset on the head bone once by eye.
hm = Asset('SM_EVA_Helmet', 'EVA helmet hard parts: cream collar ring (r 0.17), slate neck seal, two chrome ear discs with Cabin Teal caps (the 60s radio discs), a chrome whip antenna with a Starlight ball on the left disc. The glass is SM_EVA_HelmetBubble (same pivot). Pivot at the neck-ring centre, +X = face forward, +Z up; attach to the head bone (or neck_02) with NoCollision. No collision.', nocol=True)
hm.add(bm_torus(0.17, 0.035, 24, 8), 'HullCream')
hm.add(bm_cyl(0.15, 0.04, 20), 'PanelSlate', (0, 0, -0.03))
for s_ in (-1, 1):
    hm.add(bm_cyl(0.065, 0.035, 16, bev=0.006), 'ChromeTrim', mat=T(0, s_ * 0.195, 0.20) @ R(90, 0, 0))
    hm.add(bm_cyl(0.045, 0.040, 14, bev=0.004), 'CabinTeal', mat=T(0, s_ * 0.198, 0.20) @ R(90, 0, 0))
cord(hm, [(-0.01, 0.205, 0.255), (-0.035, 0.215, 0.43)], 0.005, 'ChromeTrim')
hm.add(bm_sphere(0.016, 10, 6), 'Starlight', (-0.035, 0.215, 0.435))

HB_PROF = [(0.165, 0.03), (0.19, 0.09), (0.20, 0.17), (0.20, 0.26), (0.18, 0.35), (0.14, 0.42), (0.08, 0.46), (0, 0.475)]
hbub = Asset('SM_EVA_HelmetBubble', 'EVA helmet glass: the tall egg bubble (r 0.20, 0.47 tall above the collar), single-sided outward, plus two cartoon glint strips on the upper left (vertex alpha 1; 0 on the bubble). Slot 0 = M_Windshield_Glass (the windshield\'s translucent material: Starlight, opacity 0.06 -> 0.30 by vertex alpha). Same pivot as SM_EVA_Helmet. No collision.', nocol=True)
hbub.mats = [MAT_GLASS]
hbub.add(bm_outward(bm_lathe_open(HB_PROF, 20), (0, 0, 0.22)), 'Starlight')
EVA_GLINT0 = len(hbub.bm.faces)


def bub_r(z):
    for (r0, z0), (r1, z1) in zip(HB_PROF, HB_PROF[1:]):
        if z0 <= z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return 0.0


for az, z0, z1, w in ((52, 0.24, 0.40, 4.5), (64, 0.30, 0.37, 2.5)):
    zs_ = [z0 + (z1 - z0) * k / 4 for k in range(5)]
    P_ = lambda z, a_: Vector(((bub_r(z) + 0.003) * math.cos(math.radians(a_)), (bub_r(z) + 0.003) * math.sin(math.radians(a_)), z))
    quads = [tri_up([P_(zs_[k], az - w), P_(zs_[k], az + w), P_(zs_[k + 1], az + w), P_(zs_[k + 1], az - w)],
                    (math.cos(math.radians(az)), math.sin(math.radians(az)), 0)) for k in range(4)]
    hbub.add(bm_tris(quads), 'Starlight')

PLAYER_BANDS = [(1, 'CabinTeal'), (2, 'SunsetHaze'), (3, 'EarthSky'), (4, 'WalnutVeneer')]
for n_, sw_ in PLAYER_BANDS:
    bd = Asset(f'SM_EVA_HelmetBand_{n_}', f'Player {n_} helmet band: a {sw_} ring on top of the collar with {n_} Ink pip{"s" if n_ > 1 else ""} at the front (never colour alone: the pips tell players apart in grey). Same pivot as SM_EVA_Helmet; show the one for the wearer\'s player slot. No collision.', nocol=True)
    bd.add(ring_band(0.148, 0.192, 0.030, 0.038, 24), sw_)
    for k in range(n_):
        g = (k - (n_ - 1) / 2) * 11
        bd.add(bm_disc(0.009, 10), 'Ink', (0.17 * math.cos(math.radians(g)), 0.17 * math.sin(math.radians(g)), 0.0385))

bp = Asset('SM_EVA_Backpack', 'EVA backpack: slate frame, twin cream air tanks with chrome bands, an orange core housing with a Gibby badge and O2 (MOSTLY), four chrome puff nozzles at the corners, a Hi-Vis tether ring on top. Pivot at the back-contact centre, the pack extends to -X (behind the wearer), +Z up; attach to spine_05. Sockets Puff_1..4 (+X along each nozzle\'s thrust, for the puff FX) and Tether (where the tether line clips on). No collision.', nocol=True)
bp.add(bm_box(0.06, 0.38, 0.52, 0.015), 'PanelSlate', (-0.03, 0, 0))
for s_ in (-1, 1):
    bp.add(bm_capsule(0.085, 0.50, 14), 'HullCream', (-0.14, s_ * 0.11, 0))
    for z_ in (-0.12, 0.12):
        bp.add(bm_torus(0.087, 0.008, 14, 6), 'ChromeTrim', (-0.14, s_ * 0.11, z_))
bp.add(bm_box(0.10, 0.10, 0.40, 0.02), 'ShuttleOrange', (-0.17, 0, 0))
badge(bp, 0.045, T(-0.221, 0, 0.09) @ FACE['-X'])
text(bp, 'O2', 0.03, 'Ink', T(-0.221, 0, 0) @ FACE['-X'], 0, -0.02, 0.0005, max_w=0.09, res=2)
text(bp, '(MOSTLY)', 0.012, 'Ink', T(-0.221, 0, 0) @ FACE['-X'], 0, -0.055, 0.0005, max_w=0.09, res=2)
for i_, (sy, sz) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
    d_ = Vector((0, sy, sz)).normalized()
    p_ = Vector((-0.12, sy * 0.19, sz * 0.25))
    m_ = T(*p_) @ d_.to_track_quat('Z', 'X').to_matrix().to_4x4()
    bp.add(bm_cyl(0.016, 0.045, 8, r2=0.028), 'ChromeTrim', mat=m_ @ T(0, 0, 0.0225))
    bp.socket(f'Puff_{i_ + 1}', mat=sock_xz(tuple(p_ + d_ * 0.045), tuple(d_), (1, 0, 0)))
bp.add(bm_torus(0.03, 0.008, 12, 6), 'HiVisYellow', (-0.14, 0, 0.29), (90, 0, 0))
bp.socket('Tether', loc=(-0.14, 0, 0.32))

cb = Asset('SM_EVA_ChestBox', 'EVA chest box: cream box 24 x 15 cm with an O2 dial (cream face, Hazard Red empty band with an Ink triangle, Ink needle), a Go Green AIR OK lamp (circle) and a big Hi-Vis PUFF button. Pivot at the back-contact centre, extends to +X (in front of the chest), +Z up; attach to spine_05. MI_Palette_Lamp (only the lamp cell glows). No collision.', nocol=True)
cb.add(bm_box(0.08, 0.24, 0.15, 0.015), 'HullCream', (0.04, 0, 0))
CBF = T(0.0805, 0, 0) @ FACE['+X']
cb.add(bm_cyl(0.042, 0.01, 16), 'ChromeTrim', mat=CBF @ T(-0.055, 0.005, 0.004))
cb.add(bm_cyl(0.034, 0.012, 16), 'HullCream', mat=CBF @ T(-0.055, 0.005, 0.005))
cb.add(bm_sector(0.022, 0.032, 180, 225, 4, 0.011, 0.0118), 'HazardRed', mat=CBF @ T(-0.055, 0.005, 0))
cb.add(bm_extrude(rot2(rtri(0.010, 0.0015), 90), 0.011, 0.0118), 'Ink', mat=CBF @ T(-0.083, -0.022, 0))
cb.add(bm_extrude(poly_beam((0, 0), (0.024, 0.014), 0.003), 0.0115, 0.0125), 'Ink', mat=CBF @ T(-0.055, 0.005, 0))
cb.add(bm_cyl(0.017, 0.012, 14), 'ChromeTrim', mat=CBF @ T(0.03, 0.035, 0.004))
cb.add(bm_lathe([(0, 0.0), (0.012, 0.0), (0.012, 0.004), (0.008, 0.008), (0, 0.009)], 14), 'GoGreen_Lamp', mat=CBF @ T(0.03, 0.035, 0.008))
cb.add(bm_cyl(0.03, 0.012, 16), 'PanelSlate', mat=CBF @ T(0.06, -0.02, 0.004))
cb.add(bm_cyl(0.025, 0.02, 16, bev=0.005), 'HiVisYellow', mat=CBF @ T(0.06, -0.02, 0.016))
text(cb, 'AIR OK', 0.009, 'Ink', CBF, 0.03, 0.06, 0.0002, max_w=0.06, res=2)
text(cb, 'PUFF', 0.011, 'Ink', CBF, 0.06, -0.06, 0.0002, max_w=0.06, res=2)

bl = Asset('SM_EVA_Belt', 'EVA utility belt: slate oval band (0.34 x 0.29 m) with a chrome buckle and an orange centre, three Hi-Vis D-ring clips (left, right, back) where tool lanyards hang. Pivot at the waist centre, +X forward, +Z up; attach to pelvis. Sockets ToolClip_L / _R / _Back at the clips (+Z down the clip). No collision.', nocol=True)
bl.add(ring_band(0.155, 0.17, -0.03, 0.03, 24), 'PanelSlate', mat=M(scale=(0.85, 1, 1)))
bl.add(bm_box(0.02, 0.09, 0.065, 0.006), 'ChromeTrim', (0.145, 0, 0))
bl.add(bm_box(0.012, 0.05, 0.035, 0.004), 'ShuttleOrange', (0.155, 0, 0))
for nm_, p_, rz in (('L', (0.0, 0.172, -0.05), 0), ('R', (0.0, -0.172, -0.05), 0), ('Back', (-0.147, 0.0, -0.05), 90)):
    bl.add(bm_torus(0.022, 0.006, 12, 6), 'HiVisYellow', mat=T(*p_) @ R(0, 0, rz) @ R(0, 90, 0) @ R(0, 0, 0))
    bl.socket('ToolClip_' + nm_, mat=T(p_[0], p_[1], p_[2] - 0.022) @ R(180, 0, 0))

_hel = [(0.02 + 0.30 * k / 48, 0.012 * math.cos(2 * math.pi * k / 8), 0.012 * math.sin(2 * math.pi * k / 8)) for k in range(49)]
ly = Asset('SM_EVA_ToolLanyard', 'Tool lanyard: a Cabin Teal coiled cord (six turns, 0.30 m) with chrome snap hooks at both ends. Pivot at the belt end, the cord along +X; stretch it by scaling X (the coil reads fine to about 3x). Sockets Belt (x 0) and Tool (x 0.34) for the two ends. No collision.', nocol=True)
ly.add(tube3d(_hel, 0.004, 5), 'CabinTeal')
for x_ in (0.0, 0.34):
    ly.add(bm_torus(0.012, 0.004, 10, 5), 'ChromeTrim', (x_ + (0.0 if x_ == 0 else 0.0), 0, 0), (90, 0, 0))
cord(ly, [(0.012, 0, 0), (0.02, 0, 0)], 0.004, 'ChromeTrim')
cord(ly, [(0.32, 0, 0), (0.328, 0, 0)], 0.004, 'ChromeTrim')
ly.socket('Belt', loc=(0, 0, 0)); ly.socket('Tool', loc=(0.34, 0, 0))

# ---------------------------------------------------------------- 12. tether line, clip and anchor
ts = Asset('SM_EVA_TetherSegment', 'Tether line, 1 m: Starlight rope r 0.012 with Ink bands every 0.5 m (reads on space and on the cream hull). Pivot at the start, along +X: for a spline mesh or a cable component\'s mesh. No collision.', nocol=True)
for x0, x1, sw_ in ((0.0, 0.03, 'Ink'), (0.03, 0.50, 'Starlight'), (0.50, 0.53, 'Ink'), (0.53, 1.0, 'Starlight')):
    ts.add(bm_cyl(0.012, x1 - x0, 8), sw_, mat=along_x(x0, x1))

_cl = [(0.0, 0, 0.0)] + [(0.02 + 0.035 * math.sin(math.radians(a_)), 0, 0.032 * math.cos(math.radians(a_))) for a_ in range(0, 181, 30)]
tc = Asset('SM_EVA_TetherClip', 'Tether clip: a 1.5x chrome carabiner 0.13 m long with a Hi-Vis gate (you clip this on: Hi-Vis = use it). Pivot at the rope eye, the clip along +X. SOCKET_Hook at the far end (what it clips to). No collision.', nocol=True)
_D = [(0.0, 0, 0.022), (0.08, 0, 0.032), (0.115, 0, 0.018), (0.125, 0, 0.0), (0.115, 0, -0.018), (0.08, 0, -0.032), (0.0, 0, -0.022), (-0.012, 0, 0.0)]
tc.add(tube3d(_D[2:] + _D[:1], 0.0075, 8), 'ChromeTrim')
tc.add(tube3d([(0.0, 0, 0.022), (0.09, 0, 0.03)], 0.0068, 8), 'HiVisYellow')
tc.add(bm_torus(0.012, 0.004, 10, 5), 'ChromeTrim', (-0.014, 0, 0), (90, 0, 0))
tc.socket('Hook', loc=(0.125, 0, 0))

ta = Asset('SM_Airlock_TetherAnchor', 'Tether anchor (outside, beside the outer hatch, or inside the airlock): slate plate 0.20 x 0.26 with four chrome screws, a cream CLIP IN label, a Hi-Vis D-ring hanging from a slate eye. Pivot at the plate back centre, face -Y (x = reader\'s right, z up). SOCKET_Clip at the ring bottom. 1 UCX box.')
ta.add(bm_extrude(rrect(0.20, 0.26, 0.02, 3), 0.0, 0.02, cham=0.004), 'PanelSlate', mat=FY)
for x_, y_ in ((-0.075, 0.105), (0.075, 0.105), (-0.075, -0.105), (0.075, -0.105)):
    ta.add(bm_lathe_open([(0, 0.004), (0.011, 0)], 10), 'ChromeTrim', mat=FY @ T(x_, y_, 0.02))
ta.add(bm_extrude(rrect(0.15, 0.05, 0.006, 2, 0, 0.065), 0.02, 0.023), 'HullCream', mat=FY)
text(ta, 'CLIP IN', 0.026, 'Ink', FY, 0, 0.065, 0.0232, max_w=0.13, res=2)
ta.add(bm_box(0.05, 0.03, 0.04, 0.008), 'PanelSlate', mat=FY @ T(0, 0.0, 0.035))
ta.add(bm_torus(0.045, 0.010, 16, 6), 'HiVisYellow', mat=FY @ T(0, -0.045, 0.05) @ R(90, 0, 0) @ R(0, 0, 0))
ta.socket('Clip', mat=FY @ T(0, -0.09, 0.05) @ R(-90, 0, 0))
ta.col((0.20, 0.06, 0.28), (0, -0.03, 0))

# ---------------------------------------------------------------- 13. airlock room set (inside the ship)
# Wall props face -Y: pivot at floor centre (doors, racks, lockers) or back centre (panels, reels) on the wall plane.
AIF_OPEN = rrect(0.92, 1.96, 0.30, 4, 0, 1.13)
aif = Asset('SM_Airlock_InnerDoorFrame', 'Inner airlock door frame (in a bulkhead): slate frame 1.40 x 2.30, 26 cm deep, round-cornered opening 0.92 x 1.96, chrome trim, hazard-striped sill (Hi-Vis and Ink at 45 deg: moving machinery), teal AIRLOCK / MIND THE VACUUM header with an orange stripe. Pivot at the floor centre in the wall plane, face -Y (the cabin side; the airlock is +Y). SOCKET_Leaf (bottom centre of the leaf, +X = slide direction). 3 UCX boxes round the opening.')
_slab = bm_uv(bm_extrude(rrect(1.40, 2.30, 0.10, 3, 0, 1.15), -0.20, 0.06, cham=0.015), 'PanelSlate')
aif.add(bool_cut(_slab, [bm_uv(bm_extrude(AIF_OPEN, -0.3, 0.2), 'PanelSlate')]), None, mat=FY, keep_uv=True)
_to, _ti = offset_poly(ccw(AIF_OPEN), 0.035), offset_poly(ccw(AIF_OPEN), 0.005)
aif.add(bm_band(_to + _to[:1], _ti + _ti[:1], 0.06, 0.07), 'ChromeTrim', mat=FY)
_sill = rect(-0.62, 0.02, 0.62, 0.13)
aif.add(bm_extrude(_sill, 0.06, 0.0615), 'HiVisYellow', mat=FY)
for k in range(-8, 9):
    st_ = clip_to(strip2d((k * 0.10, 0.075), 0.40, 0.05), ccw(_sill))
    if len(st_) >= 3:
        aif.add(bm_extrude(st_, 0.0615, 0.0625), 'Ink', mat=FY)
_hd = rrect(1.10, 0.26, 0.04, 3, 0, 2.47)
aif.add(bm_extrude(_hd, 0.0, 0.05, cham=0.008), 'CabinTeal', mat=FY)
aif.add(bm_extrude(rect(-0.53, 2.355, 0.53, 2.375), 0.05, 0.052), 'ShuttleOrange', mat=FY)
text(aif, 'AIRLOCK', 0.10, 'HullCream', FY, 0, 2.50, 0.0505, max_w=1.0, res=2)
text(aif, 'MIND THE VACUUM', 0.032, 'HullCream', FY, 0, 2.40, 0.0505, max_w=1.0, res=2)
aif.socket('Leaf', loc=(0, -0.02, 0.15))
aif.col((0.24, 0.26, 2.30), (-0.58, 0.07, 1.15)); aif.col((0.24, 0.26, 2.30), (0.58, 0.07, 1.15))
aif.col((0.92, 0.26, 0.19), (0, 0.07, 2.205))

ail = Asset('SM_Airlock_InnerDoorLeaf', 'Inner airlock door leaf: cream round-cornered slab 0.96 x 2.00 x 8 cm with an orange band, a chrome porthole (Deep Space glass both sides) and hatch-wheel sockets on both faces. Pivot at the bottom centre (frame SOCKET_Leaf); slides 1.0 m along +X into the wall when open. SOCKET_Wheel_Cabin (+Z out of the -Y face) and SOCKET_Wheel_Lock (+Z out of the +Y face). 1 UCX box.')
ail.add(bm_extrude(rrect(0.96, 2.00, 0.30, 4, 0, 1.0), -0.04, 0.04, cham=0.012), 'HullCream', mat=FY)
for s_ in (-1, 1):
    fr_ = FY if s_ > 0 else FY @ R(0, 180, 0)
    ail.add(bm_extrude(rect(-0.47, 0.92, 0.47, 0.99), 0.0395, 0.042), 'ShuttleOrange', mat=fr_)
    ail.add(bm_torus(0.14, 0.022, 18, 6), 'ChromeTrim', mat=fr_ @ T(0, 1.55, 0.04))
    ail.add(bm_cyl(0.125, 0.01, 18), 'DeepSpaceGlass', mat=fr_ @ T(0, 1.55, 0.037))
ail.socket('Wheel_Cabin', mat=FY @ T(0, 1.05, 0.04))
ail.socket('Wheel_Lock', mat=FY @ R(0, 180, 0) @ T(0, 1.05, 0.04))
ail.col((0.96, 0.08, 2.0), (0, 0, 1.0))

cp = Asset('SM_Airlock_CyclePanel', 'Airlock CYCLE panel (beside the inner door, inside): cream face 0.36 x 0.56 in a slate frame, teal AIRLOCK header, three lamp seats with Ink labels SEALED / CYCLING / OPEN, a seat for the big CYCLE button, and CHECK FOR CREW BEFORE CYCLING. Separate from the later Express Disembarkation lever. Pivot at the back centre, face -Y. Sockets (panel frame: +Z out of the face, +X up): Lamp_Sealed, Lamp_Cycling, Lamp_Open (the lens pairs below) and CycleButton (SM_Ctrl_Button_Base + SM_Ctrl_Button_Cap_HiVis). No collision.', nocol=True)
cp.add(bm_extrude(rrect(0.40, 0.60, 0.03, 3), 0.0, 0.03, cham=0.006), 'PanelSlate', mat=FY)
cp.add(bm_extrude(rrect(0.36, 0.56, 0.02, 3), 0.03, 0.034), 'HullCream', mat=FY)
cp.add(bm_extrude(rrect(0.36, 0.075, 0.02, 3, 0, 0.2425), 0.034, 0.036), 'CabinTeal', mat=FY)
text(cp, 'AIRLOCK', 0.032, 'HullCream', FY, 0, 0.243, 0.0362, max_w=0.32, res=2)
CP_LAMPS = [('Sealed', 'SEALED', 0.14), ('Cycling', 'CYCLING', 0.04), ('Open', 'OPEN', -0.06)]
for key, lab, y_ in CP_LAMPS:
    cp.add(ring_band(0.031, 0.040, 0.034, 0.040, 16), 'ChromeTrim', mat=FY @ T(-0.10, y_, 0))
    text_left(cp, lab, 0.030, 'Ink', FY, -0.045, y_, 0.0342, max_w=0.20, res=2)
    cp.socket('Lamp_' + key, mat=FY @ T(-0.10, y_, 0.036) @ PANEL_UP)
cp.add(ring_band(0.045, 0.055, 0.034, 0.039, 16), 'PanelSlate', mat=FY @ T(-0.06, -0.165, 0))
text_left(cp, 'CYCLE', 0.026, 'Ink', FY, 0.005, -0.165, 0.0342, max_w=0.16, res=2)
cp.socket('CycleButton', mat=FY @ T(-0.06, -0.165, 0.034) @ PANEL_UP)
text(cp, 'CHECK FOR CREW', 0.0145, 'Ink', FY, 0, -0.235, 0.0342, max_w=0.32, res=2)
text(cp, 'BEFORE CYCLING', 0.0145, 'Ink', FY, 0, -0.258, 0.0342, max_w=0.32, res=2)

_CHECK = [poly_beam((-0.012, 0.0), (-0.003, -0.009), 0.006), poly_beam((-0.003, -0.009), (0.013, 0.010), 0.006)]
_EXCL = [[(x * 0.012, y * 0.012 - 0.004) for x, y in p] for p in EXCL_CM]
AL_LENS = {
    'Sealed': (ngon(0.027, 16), [_CHECK], 'GoGreen_Lamp', 'PanelSlate', 'a Go Green lamp circle (both doors shut, safe) with an Ink check mark, steady'),
    'Cycling': (diamond(0.032), [[rect(-0.013, -0.0025, 0.013, 0.0025)], [rect(-0.0025, -0.013, 0.0025, 0.013)]], 'SignalBlue_Glow', 'PanelSlate', 'a Signal Blue diamond (information: pumping, wait) with an Ink plus, steady (the pump sound does the rest)'),
    'Open': (rot2(rtri(0.062, 0.006), 90), [_EXCL], 'HazardRed_Glow', 'Ink', 'a Hazard Red triangle (danger: the outer hatch is open) with an Ink "!", pulses 1 Hz; its off state is Ink (the blinking-red rule)'),
}
for key, (outline, marks, on_sw, off_sw, what) in AL_LENS.items():
    for st_, sw_ in (('Off', off_sw), ('On', on_sw)):
        ln_ = Asset(f'SM_Airlock_Lamp_{key}_{st_}', f'Airlock {key.upper()} lens, {st_.lower()}: {what}. {sw_}' + (' on MI_Palette_Lamp' if st_ == 'On' else '') + '. 1.0 thick, 0.3 chamfer, Ink marks proud (never glow). Pivot = the lens seat centre at the panel socket, +Z out, +X up. No collision.', nocol=True)
        ln_.add(bm_extrude(outline, 0.0, 0.010, cham=0.003, back=False), sw_, mat=CO_F)
        for grp in marks:
            for p_ in grp:
                ln_.add(bm_extrude(p_, 0.0095, 0.012), 'Ink', mat=CO_F)

tr = Asset('SM_Airlock_TetherReel', 'Tether reel housing (inside the airlock, by the outer hatch): slate box 0.44 x 0.44 x 0.22 with a chrome guide roller on top and a cream TETHER / WIND ME label under the drum. Pivot at the back centre, face -Y. SOCKET_Drum (+Z out of the face) for SM_Airlock_TetherReelDrum; SOCKET_LineOut on the roller (+X up, where the line leaves). 1 UCX box.')
tr.add(bm_extrude(rrect(0.44, 0.44, 0.05, 3), 0.0, 0.22, cham=0.012), 'PanelSlate', mat=FY)
tr.add(bm_cyl(0.025, 0.12, 12), 'ChromeTrim', mat=FY @ T(0, 0.245, 0.15) @ R(0, 90, 0))
tr.add(bm_box(0.03, 0.04, 0.1), 'PanelSlate', mat=FY @ T(-0.07, 0.235, 0.15))
tr.add(bm_box(0.03, 0.04, 0.1), 'PanelSlate', mat=FY @ T(0.07, 0.235, 0.15))
tr.add(bm_extrude(rrect(0.24, 0.042, 0.006, 2, 0, -0.193), 0.22, 0.223), 'HullCream', mat=FY)
text(tr, 'TETHER - WIND ME', 0.017, 'Ink', FY, 0, -0.193, 0.2232, max_w=0.22, res=2)
tr.socket('Drum', mat=FY @ T(0, 0.01, 0.22))
tr.socket('LineOut', mat=FY @ T(0, 0.27, 0.15) @ PANEL_UP)
tr.col((0.44, 0.22, 0.44), (0, -0.11, 0))

trd = Asset('SM_Airlock_TetherReelDrum', 'Tether reel drum: orange flanges r 0.17, Starlight rope wound on a cream core, a chrome crank arm with a Hi-Vis handle (crank it to reel a drifting friend in). Spins on local Z (+Z out of the housing face). Pivot at the hub on the housing face (SOCKET_Drum). SOCKET_Handle at the crank grip. No collision (the housing has it).', nocol=True)
trd.add(bm_cyl(0.05, 0.12, 14), 'HullCream', (0, 0, 0.06))
trd.add(bm_cyl(0.115, 0.08, 20), 'Starlight', (0, 0, 0.06))
for z_ in (0.012, 0.108):
    trd.add(bm_cyl(0.17, 0.016, 24, bev=0.004), 'ShuttleOrange', (0, 0, z_))
trd.add(bm_cyl(0.035, 0.03, 12), 'ChromeTrim', (0, 0, 0.13))
trd.add(bm_box(0.14, 0.03, 0.015, 0.006), 'ChromeTrim', (0.065, 0, 0.14))
trd.add(bm_capsule(0.016, 0.10, 10), 'HiVisYellow', (0.125, 0, 0.19))
trd.socket('Handle', loc=(0.125, 0, 0.19))

PR_SLOTS = [-0.065, -0.135, -0.205, -0.275]
prk = Asset('SM_Airlock_PlateRack', 'Hull plate rack (airlock): slate trough 1.15 x 0.34 with chrome dividers, slate back to 1.40 m, a teal HULL PLATES / TAKE ONE. RETURN NONE. sign on top. Holds four SM_Tool_HullPlate (1 m, 6 kg) on edge. Pivot at the floor centre against the wall, face -Y. Sockets Plate_1..4: the plate pivot (its back centre) with +Z toward the cabin and +X along the rack. UCX: trough, back, ten divider posts.')
prk.add(bm_box(1.15, 0.34, 0.12, 0.012), 'PanelSlate', (0, -0.17, 0.06))
prk.add(bm_box(1.15, 0.04, 1.40, 0.012), 'PanelSlate', (0, -0.02, 0.70))
for yb in (-0.03, -0.10, -0.17, -0.24, -0.31):
    for sx in (-1, 1):
        prk.add(bm_cyl(0.01, 0.33, 8), 'ChromeTrim', (sx * 0.53, yb, 0.285))
        prk.col((0.02, 0.02, 0.33), (sx * 0.53, yb, 0.285))
_ps = FY @ T(0, 1.30, 0.04)
prk.add(bm_extrude(rrect(1.15, 0.22, 0.03, 3), 0.0, 0.03, cham=0.006), 'CabinTeal', mat=_ps)
text(prk, 'HULL PLATES', 0.075, 'HullCream', _ps, 0, 0.035, 0.0302, max_w=1.0, res=2)
text(prk, 'TAKE ONE. RETURN NONE.', 0.030, 'HullCream', _ps, 0, -0.055, 0.0302, max_w=1.0, res=2)
for i_, y_ in enumerate(PR_SLOTS):
    prk.socket(f'Plate_{i_ + 1}', mat=sock_xz((0, y_ + 0.01, 0.62), (1, 0, 0), (0, -1, 0)))
prk.col((1.15, 0.34, 0.12), (0, -0.17, 0.06)); prk.col((1.15, 0.04, 1.40), (0, -0.02, 0.70))

slk = Asset('SM_Airlock_SuitLocker', 'EVA suit locker (holds 2 suits): slate cabinet 1.30 x 0.62 x 2.10, open front, cream back panels, a slate divider, a helmet shelf at 1.72 m, chrome hooks, teal EVA SUITS / ONE SIZE FITS MOST header. Pivot at the floor centre against the wall, face -Y. Sockets: Suit_1 / Suit_2 (hook: hang the suited stand-in or the backpack), Helmet_1 / Helmet_2 (on the shelf: helmet pivot, +X facing out). 8 UCX boxes.')
for size, loc in (((1.30, 0.03, 2.10), (0, -0.015, 1.05)), ((0.04, 0.62, 2.10), (-0.63, -0.31, 1.05)), ((0.04, 0.62, 2.10), (0.63, -0.31, 1.05)),
                  ((1.30, 0.62, 0.06), (0, -0.31, 2.07)), ((1.30, 0.62, 0.10), (0, -0.31, 0.05)), ((0.03, 0.58, 1.94), (0, -0.30, 1.07)),
                  ((0.60, 0.50, 0.03), (-0.315, -0.28, 1.72)), ((0.60, 0.50, 0.03), (0.315, -0.28, 1.72))):
    slk.add(bm_box(*size, 0.008), 'PanelSlate', loc)
    slk.col(size, loc)
for sx in (-1, 1):
    slk.add(bm_box(0.58, 0.01, 1.94), 'HullCream', (sx * 0.31, -0.036, 1.07))
    slk.add(bm_cyl(0.012, 0.16, 8), 'ChromeTrim', mat=T(sx * 0.315, -0.12, 1.60) @ R(90, 0, 0))
    slk.add(bm_sphere(0.018, 8, 6), 'ChromeTrim', (sx * 0.315, -0.20, 1.61))
    slk.socket(f'Suit_{1 if sx < 0 else 2}', mat=sock_xz((sx * 0.315, -0.20, 1.60), (0, -1, 0), (0, 0, 1)))
    slk.socket(f'Helmet_{1 if sx < 0 else 2}', mat=sock_xz((sx * 0.315, -0.30, 1.775), (0, -1, 0), (0, 0, 1)))
_lh = FY @ T(0, 2.22, 0.62)
slk.add(bm_extrude(rrect(1.30, 0.22, 0.03, 3), -0.02, 0.03, cham=0.006), 'CabinTeal', mat=_lh)
slk.add(bm_extrude(rect(-0.62, -0.085, 0.62, -0.07), 0.03, 0.032), 'ShuttleOrange', mat=_lh)
text(slk, 'EVA SUITS', 0.08, 'HullCream', _lh, 0, 0.03, 0.0302, max_w=1.1, res=2)
text(slk, 'ONE SIZE FITS MOST', 0.028, 'HullCream', _lh, 0, -0.04, 0.0302, max_w=1.1, res=2)

# ---------------------------------------------------------------- 14. repair tools. Pivot at the grip (hand socket),
# +X toward the working end, +Z up. Shown about 1.3-1.5x real size (ArtStyle: hands and tools are always on screen).
# Every outside tool has a chrome lanyard ring (SOCKET_Lanyard) for SM_EVA_ToolLanyard.
_TN = ' Pivot at the grip centre (attach to the hand socket), +X toward the working end, +Z up.'
wr = Asset('SM_Tool_Wrench', 'Wrench (1 kg), 0.42 m: chrome open jaw at +X, a closed ring at the back end (the lanyard goes through it), a Hi-Vis rubber grip. Sockets Tip (jaw), Lanyard (ring).' + _TN + ' 1 UCX box.')
wr.add(bm_box(0.27, 0.032, 0.012, 0.004), 'ChromeTrim', (0.035, 0, 0))
wr.add(bm_box(0.13, 0.042, 0.024, 0.009), 'HiVisYellow', (-0.02, 0, 0))
wr.add(bm_sector(0.024, 0.052, 40, 320, 10, -0.007, 0.007), 'ChromeTrim', (0.205, 0, 0), **FLAT)
wr.add(ring_band(0.017, 0.034, -0.006, 0.006, 12), 'ChromeTrim', (-0.135, 0, 0))
wr.socket('Tip', loc=(0.23, 0, 0)); wr.socket('Lanyard', loc=(-0.135, 0, 0))
wr.col((0.42, 0.10, 0.02), (0.04, 0, 0))

ml = Asset('SM_Tool_Mallet', 'Hull mallet (2 kg), 0.45 m: walnut handle, Hi-Vis grip, a fat Cabin Teal rubber head with chrome faces (axis Z: hit with the -Z face), a chrome lanyard ring at the butt. For banging dents out from outside. Sockets Tip (the -Z face, +X out of it), Lanyard.' + _TN + ' 2 UCX boxes.')
ml.add(bm_cyl(0.016, 0.42, 10), 'WalnutVeneer', mat=along_x(-0.11, 0.31))
ml.add(bm_cyl(0.021, 0.15, 10, bev=0.005), 'HiVisYellow', mat=along_x(-0.10, 0.05))
ml.add(bm_cyl(0.062, 0.17, 16, bev=0.012), 'CabinTeal', (0.33, 0, 0))
for s_ in (-1, 1):
    ml.add(bm_cyl(0.064, 0.012, 16, bev=0.003), 'ChromeTrim', (0.33, 0, s_ * 0.088))
ml.add(bm_torus(0.016, 0.005, 10, 5), 'ChromeTrim', (-0.125, 0, 0), (90, 0, 0))
ml.socket('Tip', mat=sock_xz((0.33, 0, -0.095), (0, 0, -1), (1, 0, 0))); ml.socket('Lanyard', loc=(-0.125, 0, 0))
ml.col((0.42, 0.04, 0.04), (0.10, 0, 0)); ml.col((0.13, 0.13, 0.19), (0.33, 0, 0))

pb = Asset('SM_Tool_PryBar', 'Pry bar (3 kg), 0.9 m: chrome hex bar, a split claw bent up 35 deg at +X (Ink slot), a flat chisel end at the back, a long Hi-Vis grip, a chrome lanyard ring. For bending a thruster pod back (tip at the pod\'s PryPoint). Sockets Tip (claw), Lanyard.' + _TN + ' 2 UCX boxes.')
pb.add(bm_prism(ngon(0.017, 6), -0.25, 0.55), 'ChromeTrim', mat=R(0, 90, 0), **FLAT)
pb.add(bm_cyl(0.024, 0.20, 8, bev=0.006), 'HiVisYellow', mat=along_x(-0.20, 0.0))
_cd = Vector((math.cos(math.radians(35)), 0, math.sin(math.radians(35))))
_c0 = Vector((0.55, 0, 0))
pb.add(bm_prism(ngon(0.017, 6), 0.0, 0.10), 'ChromeTrim', mat=T(*_c0) @ _cd.to_track_quat('Z', 'Y').to_matrix().to_4x4(), **FLAT)
_ct = _c0 + _cd * 0.10
for sy in (-1, 1):
    pb.add(bm_hexa([(0, sy * 0.004, -0.012), (0, sy * 0.024, -0.012), (0, sy * 0.024, 0.012), (0, sy * 0.004, 0.012),
                    (0.08, sy * 0.006, -0.002), (0.08, sy * 0.016, -0.002), (0.08, sy * 0.016, 0.002), (0.08, sy * 0.006, 0.002)]),
           'ChromeTrim', mat=T(*_ct) @ R(0, -35, 0), **FLAT)
pb.add(bm_box(0.06, 0.008, 0.02), 'Ink', mat=T(*_ct) @ R(0, -35, 0) @ T(0.03, 0, 0))
pb.add(bm_hexa([(-0.25, -0.017, -0.015), (-0.25, 0.017, -0.015), (-0.25, 0.017, 0.015), (-0.25, -0.017, 0.015),
                (-0.32, -0.02, -0.003), (-0.32, 0.02, -0.003), (-0.32, 0.02, 0.003), (-0.32, -0.02, 0.003)]), 'ChromeTrim', **FLAT)
pb.add(bm_torus(0.016, 0.005, 10, 5), 'ChromeTrim', (-0.22, 0, -0.03), (0, 0, 0))
pb.socket('Tip', mat=T(*(_ct + Vector((0.08 * math.cos(math.radians(35)), 0, 0.08 * math.sin(math.radians(35)))))) @ R(0, -35, 0))
pb.socket('Lanyard', loc=(-0.22, 0, -0.03))
pb.col((0.84, 0.05, 0.05), (0.15, 0, 0)); pb.col((0.16, 0.06, 0.06), mat=T(*(_c0 + _cd * 0.09)) @ R(0, -35, 0))

scr = Asset('SM_Tool_Scraper', 'Windshield scraper (1 kg), long handle 0.95 m: chrome pole, Hi-Vis grip, an orange blade head 0.36 wide with an Ink rubber edge at +X and SCRAPE-O-MATIC on top, a chrome lanyard ring. For scraping junk off the windshield from outside. Sockets Tip (the blade edge centre, +X out of it), Lanyard.' + _TN + ' 2 UCX boxes.')
scr.add(bm_cyl(0.015, 0.88, 10), 'ChromeTrim', mat=along_x(-0.25, 0.63))
scr.add(bm_cyl(0.021, 0.20, 10, bev=0.005), 'HiVisYellow', mat=along_x(-0.22, -0.02))
scr.add(bm_box(0.07, 0.36, 0.05, 0.012), 'ShuttleOrange', (0.655, 0, 0))
scr.add(bm_box(0.018, 0.34, 0.014, 0.004), 'Ink', (0.698, 0, -0.012))
text(scr, 'SCRAPE-O-MATIC', 0.020, 'Ink', T(0.655, 0, 0.0252) @ R(0, 0, 90), 0, 0, 0, max_w=0.32, res=2)
scr.add(bm_torus(0.016, 0.005, 10, 5), 'ChromeTrim', (-0.265, 0, 0), (90, 0, 0))
scr.socket('Tip', loc=(0.707, 0, -0.012)); scr.socket('Lanyard', loc=(-0.265, 0, 0))
scr.col((0.90, 0.04, 0.04), (0.19, 0, 0)); scr.col((0.08, 0.36, 0.06), (0.66, 0, 0))

rg = Asset('SM_Tool_RivetGun', 'Rivet gun (battery, no cable): cream body, orange battery under a Hi-Vis grip, Ink trigger, a slate rivet magazine on top, chrome nozzle at +X, a chrome lanyard ring under the battery. Sockets Tip (the nozzle, +X out), Lanyard.' + _TN + ' 1 convex UCX.')
rg.add(bm_box(0.045, 0.036, 0.12, 0.012), 'HiVisYellow', mat=T(-0.005, 0, -0.045) @ R(0, -15, 0))
rg.add(bm_capsule(0.042, 0.27, 14), 'HullCream', mat=along_x(-0.075, 0.195, 0, 0.045))
rg.add(bm_box(0.10, 0.055, 0.05, 0.012), 'ShuttleOrange', (-0.03, 0, -0.125))
rg.add(bm_box(0.102, 0.057, 0.008), 'Ink', (-0.03, 0, -0.112))
rg.add(bm_box(0.015, 0.012, 0.03, 0.004), 'Ink', (0.035, 0, -0.012))
rg.add(bm_cyl(0.013, 0.14, 10), 'PanelSlate', mat=along_x(-0.01, 0.13, 0, 0.093))
rg.add(bm_cyl(0.022, 0.06, 12, r2=0.012), 'ChromeTrim', mat=along_x(0.185, 0.245, 0, 0.045))
rg.add(bm_torus(0.012, 0.004, 10, 5), 'ChromeTrim', (-0.075, 0, -0.155), (90, 0, 0))
rg.socket('Tip', loc=(0.25, 0, 0.045)); rg.socket('Lanyard', loc=(-0.075, 0, -0.155))
rg.col_hull([(x_, y_, z_) for x_ in (-0.09, 0.25) for y_ in (-0.045, 0.045) for z_ in (-0.155, 0.10)])

rv = Asset('SM_Tool_Rivet', 'Hull rivet: chrome dome head r 0.03 and a 4 cm shank. Shown at a hull panel\'s or plate\'s Rivet_1..4 socket as the rivet job progresses. Pivot under the head (the plate surface), +Z out. No collision.', nocol=True)
rv.add(bm_lathe_open([(0, 0.018), (0.021, 0.0135), (0.03, 0)], 12), 'ChromeTrim')
rv.add(bm_cyl(0.01, 0.04, 8), 'ChromeTrim', (0, 0, -0.02))

hp = Asset('SM_Tool_HullPlate', 'Replacement hull plate (6 kg), 1.0 x 1.0 x 2 cm: Panel Slate, four Ink rivet holes at the corners, two Hi-Vis bar handles on the outer face, HULL PLATE / PROPERTY OF GOPHER SPACELINES / PLEASE RETURN in cream. Pivot at the back centre, +Z = the outer face (hull panel SOCKET_PlateSnap puts it in place). Sockets Rivet_1..4 (on the holes, +Z out), Grip_L / Grip_R (handles). 1 UCX box.')
hull_plate(hp, Matrix.Identity(4))
for i_, (x_, y_) in enumerate(HX_RIVETS):
    hp.socket(f'Rivet_{i_ + 1}', loc=(x_, y_ - HX_PLATE[1], 0.0205))
hp.socket('Grip_L', loc=(0, 0.18, 0.072)); hp.socket('Grip_R', loc=(0, -0.42, 0.072))
hp.col((1.0, 1.0, 0.02), (0, 0, 0.01))

pp = Asset('SM_Tool_PatchPlate', 'Inside patch plate (4 kg), 0.60 x 0.60 x 1.2 cm, the same plate the patched wall shows: Panel Slate, TEMPORARY PATCH / WARRANTY VOID IF HIT in cream, two Hi-Vis handles (above and below the text), four Ink magnet pads on the back (solo stick mode). Pivot at the back centre, +Z = the face toward the crew. Sockets Grip_Top / Grip_Bottom. 1 UCX box.')
pp.add(bm_extrude(rrect(0.60, 0.60, 0.04, 3), 0.0, 0.012, cham=0.003), 'PanelSlate')
text(pp, 'TEMPORARY PATCH', 0.035, 'HullCream', Matrix.Identity(4), 0, 0.03, 0.0125, max_w=0.54, res=2)
text(pp, 'WARRANTY VOID IF HIT', 0.016, 'HullCream', Matrix.Identity(4), 0, -0.025, 0.0125, max_w=0.54, res=2)
for s_ in (-1, 1):
    for sx in (-1, 1):
        pp.add(bm_cyl(0.01, 0.04, 8), 'ChromeTrim', (sx * 0.07, s_ * 0.20, 0.03))
    pp.add(bm_capsule(0.016, 0.19, 10), 'HiVisYellow', mat=T(0, s_ * 0.20, 0.055) @ R(0, 90, 0))
    pp.socket('Grip_Top' if s_ > 0 else 'Grip_Bottom', loc=(0, s_ * 0.20, 0.055))
for x_, y_ in ((-0.24, -0.24), (0.24, -0.24), (0.24, 0.24), (-0.24, 0.24)):
    pp.add(bm_cyl(0.035, 0.006, 12), 'Ink', (x_, y_, -0.003))
pp.col((0.60, 0.60, 0.02), (0, 0, 0.005))

wt = Asset('SM_Tool_Welder', 'Patch welder torch (3 kg with its tank): slate barrel, orange shroud, chrome tip bent 20 deg down, Hi-Vis grip, Ink trigger, an Ink cable boot at the back. Sockets Tip (the torch tip, +X along the flame: NS_Sparks), Cable (back of the boot, +X backward: the hose to SM_Tool_WelderTank).' + _TN + ' 1 convex UCX.')
wt.add(bm_box(0.045, 0.036, 0.11, 0.012), 'HiVisYellow', mat=T(-0.005, 0, -0.04) @ R(0, -12, 0))
wt.add(bm_cyl(0.025, 0.20, 12), 'PanelSlate', mat=along_x(0.0, 0.20, 0, 0.04))
wt.add(bm_cyl(0.032, 0.06, 12, r2=0.022), 'ShuttleOrange', mat=along_x(0.20, 0.26, 0, 0.04))
_wd = Vector((math.cos(math.radians(20)), 0, -math.sin(math.radians(20))))
cord(wt, [(0.25, 0, 0.04), tuple(Vector((0.25, 0, 0.04)) + _wd * 0.07)], 0.008, 'ChromeTrim', 8)
wt.add(bm_box(0.015, 0.012, 0.028, 0.004), 'Ink', (0.03, 0, -0.008))
wt.add(bm_cyl(0.019, 0.05, 10), 'Ink', mat=along_x(-0.05, 0.0, 0, 0.04))
wt.socket('Tip', mat=sock_xz(tuple(Vector((0.25, 0, 0.04)) + _wd * 0.075), tuple(_wd), (0, 0, 1)))
wt.socket('Cable', mat=sock_xz((-0.05, 0, 0.04), (-1, 0, 0), (0, 0, 1)))
wt.col_hull([(x_, y_, z_) for x_ in (-0.06, 0.33) for y_ in (-0.035, 0.035) for z_ in (-0.10, 0.075)])

wk = Asset('SM_Tool_WelderTank', 'Welder gas tank: orange cylinder r 0.11, 0.45 m with a domed top, slate foot ring, chrome valve and a cream gauge, a Hi-Vis carry arch, a cream SPARKY / WELDING GAS label. Pivot at the bottom centre, +Z up (it can roll: convex UCX). Sockets Cable (valve top: the hose to SM_Tool_Welder), Grip (the arch).')
wk.add(bm_lathe([(0, 0.0), (0.10, 0.0), (0.11, 0.02), (0.11, 0.36), (0.09, 0.42), (0.04, 0.45), (0, 0.45)], 18), 'ShuttleOrange')
wk.add(bm_torus(0.106, 0.012, 18, 6), 'PanelSlate', (0, 0, 0.012))
wk.add(bm_cyl(0.022, 0.06, 10), 'ChromeTrim', (0, 0, 0.475))
wk.add(bm_cyl(0.03, 0.012, 14), 'ChromeTrim', mat=T(0.03, 0, 0.495) @ R(0, 90, 0))
wk.add(bm_cyl(0.024, 0.014, 14), 'HullCream', mat=T(0.032, 0, 0.495) @ R(0, 90, 0))
cord(wk, [(0, -0.075, 0.40), (0, -0.065, 0.53), (0, 0.065, 0.53), (0, 0.075, 0.40)], 0.012, 'HiVisYellow', 8)
_wl = T(0.104, 0, 0.22) @ FACE['+X']
wk.add(bm_extrude(rrect(0.10, 0.11, 0.01, 2), 0.0, 0.004), 'HullCream', mat=_wl)
text(wk, 'SPARKY', 0.022, 'Ink', _wl, 0, 0.02, 0.0042, max_w=0.09, res=2)
text(wk, 'WELDING GAS', 0.0095, 'Ink', _wl, 0, -0.022, 0.0042, max_w=0.09, res=2)
wk.socket('Cable', loc=(0, 0, 0.505)); wk.socket('Grip', loc=(0, 0, 0.53))
wk.col_hull([(0.11 * math.cos(math.radians(g)), 0.11 * math.sin(math.radians(g)), z_) for g in range(0, 360, 30) for z_ in (0.0, 0.42)] + [(0, 0, 0.54)])

ex = Asset('SM_Tool_Extinguisher', 'Fire extinguisher (6 kg): Shuttle Orange body (orange, not red: Hazard Red only means danger), chrome valve head, Hi-Vis squeeze lever over a slate handle, an Ink hose to a chrome horn clipped on the side, a cream label with a Hazard Red triangle, an Ink flame and FIRE. Pivot at the bottom centre, +Z up (rolls: convex UCX). Sockets Grip (the handle), Nozzle (the horn mouth, +X along the spray; recoil pushes the other way).')
ex.add(bm_lathe([(0, 0.0), (0.08, 0.0), (0.09, 0.02), (0.09, 0.40), (0.07, 0.46), (0.03, 0.48), (0, 0.48)], 18), 'ShuttleOrange')
ex.add(bm_torus(0.087, 0.01, 18, 6), 'PanelSlate', (0, 0, 0.012))
ex.add(bm_cyl(0.03, 0.07, 12), 'ChromeTrim', (0, 0, 0.51))
ex.add(bm_box(0.13, 0.03, 0.014, 0.005), 'PanelSlate', mat=T(-0.045, 0, 0.535))
ex.add(bm_box(0.14, 0.034, 0.016, 0.006), 'HiVisYellow', mat=T(-0.045, 0, 0.565) @ R(0, -8, 0))
cord(ex, [(0.03, 0, 0.53), (0.07, 0.03, 0.56), (0.105, 0.07, 0.45), (0.10, 0.08, 0.30)], 0.011, 'Ink', 8)
ex.add(bm_cyl(0.016, 0.07, 10, r2=0.032), 'ChromeTrim', mat=T(0.10, 0.08, 0.27) @ R(180, 0, 0))
_el = T(0.088, -0.02, 0.24) @ R(0, 0, -12) @ FACE['+X']
ex.add(bm_extrude(rrect(0.075, 0.13, 0.008, 2), 0.0, 0.004), 'HullCream', mat=_el)
ex.add(bm_extrude(rot2(rtri(0.06, 0.005), 90), 0.004, 0.0048), 'HazardRed', mat=_el @ T(0, 0.025, 0))
ex.add(bm_extrude([(x * 0.012, y * 0.012 + 0.017) for x, y in FLAME_CM], 0.0048, 0.0054), 'Ink', mat=_el)
text(ex, 'FIRE', 0.016, 'Ink', _el, 0, -0.035, 0.0042, max_w=0.065, res=2)
ex.socket('Grip', loc=(-0.045, 0, 0.55)); ex.socket('Nozzle', mat=sock_xz((0.10, 0.08, 0.235), (0, 0, -1), (1, 0, 0)))
ex.col_hull([(0.09 * math.cos(math.radians(g)), 0.09 * math.sin(math.radians(g)), z_) for g in range(0, 360, 30) for z_ in (0.0, 0.42)] + [(0, 0, 0.55)])

dt = Asset('SM_Tool_DuctTape', 'Duct tape roll (the quick, weak patch): Regolith tape 15 cm across, 5 cm wide, a cream core, a short tail hanging off. Pivot at the centre, axis Z (rolls: convex UCX). SOCKET_Grip at the centre.')
dt.add(bm_lathe([(0.045, -0.025), (0.075, -0.025), (0.075, 0.025), (0.045, 0.025)], 18), 'Regolith')
dt.add(bm_lathe([(0.040, -0.025), (0.045, -0.025), (0.045, 0.025), (0.040, 0.025)], 18), 'HullCream')
_tg = math.radians(-35)
_t0 = Vector((0.075 * math.cos(_tg), 0.075 * math.sin(_tg), 0))
_tt = Vector((math.cos(_tg - math.pi / 2), math.sin(_tg - math.pi / 2), 0))
dt.add(bm_box(0.002, 0.07, 0.05), 'Regolith', mat=T(*(_t0 + _tt * 0.035 + Vector((math.cos(_tg), math.sin(_tg), 0)) * 0.002)) @ R(0, 0, math.degrees(_tg)))
dt.socket('Grip', loc=(0, 0, 0))
dt.col_hull([(0.075 * math.cos(math.radians(g)), 0.075 * math.sin(math.radians(g)), z_) for g in range(0, 360, 30) for z_ in (-0.025, 0.025)])

# repair kit locker: a shadow board (Ink outlines of each tool behind its hook: you can see what is missing)
RK_W, RK_D, RK_H = 1.20, 0.32, 1.70
rk = Asset('SM_Tool_RepairKitLocker', 'Repair kit locker (inside): slate cabinet 1.20 x 0.32 x 1.70, open front, a cream pegboard with Ink tool outlines behind each hook (a shadow board: you can see what is missing), a bottom shelf for the tank, the extinguisher and the patch plate, a teal REPAIR KIT header and a taped RETURN TOOLS (PLEASE) card. Pivot at the floor centre against the wall, face -Y. Sockets (attach each tool with zero offset): Wrench, Mallet, Welder, DuctTape on the board (+X down, +Z out of the board); Extinguisher, WelderTank (on the shelf, +Z up); PatchPlate (standing on the shelf, +Z toward the cabin). 6 UCX boxes.')
for size, loc in (((RK_W, 0.03, RK_H), (0, -0.015, RK_H / 2)), ((0.04, RK_D, RK_H), (-RK_W / 2 + 0.02, -RK_D / 2, RK_H / 2)),
                  ((0.04, RK_D, RK_H), (RK_W / 2 - 0.02, -RK_D / 2, RK_H / 2)), ((RK_W, RK_D, 0.05), (0, -RK_D / 2, RK_H - 0.025)),
                  ((RK_W, RK_D, 0.08), (0, -RK_D / 2, 0.04)), ((RK_W - 0.08, RK_D - 0.03, 0.025), (0, -RK_D / 2 - 0.015, 0.70))):
    rk.add(bm_box(*size, 0.008), 'PanelSlate', loc)
    rk.col(size, loc)
RKB = FY @ T(0, 0, 0.031)
rk.add(bm_extrude(rect(-0.56, 0.72, 0.56, 1.66), 0.0, 0.004), 'HullCream', mat=RKB)
for i_ in range(15):                                    # pegboard holes (a few Ink dots in a grid)
    for j_ in range(7):
        rk.add(bm_disc(0.006, 6), 'Ink', mat=RKB @ T(-0.49 + i_ * 0.07, 0.78 + j_ * 0.13, 0.0042))
RK_HOOKS = {'Wrench': (-0.40, 1.40), 'Mallet': (-0.13, 1.40), 'Welder': (0.14, 1.40), 'DuctTape': (0.40, 1.42)}
_SIL = {                                                # outlines of each tool hanging from its grip (y = up)
    'Wrench': [rect(-0.021, -0.20, 0.021, 0.12), ngon(0.055, 10, 0, -0.205), ngon(0.038, 10, 0, 0.135)],
    'Mallet': [rect(-0.022, -0.31, 0.022, 0.12), ngon(0.068, 12, 0, -0.33)],
    'Welder': [rect(-0.03, -0.33, 0.03, 0.05), rot2(rect(-0.022, -0.02, 0.022, 0.10), 78, 0.0, 0.0)],
    'DuctTape': [ngon(0.082, 14, 0, 0)],
}
for key, (hx_, hy_) in RK_HOOKS.items():
    for p_ in _SIL[key]:
        rk.add(bm_extrude([(x + hx_, y + hy_) for x, y in ccw(p_)], 0.0045, 0.0055), 'Ink', mat=RKB)
    rk.add(bm_cyl(0.008, 0.08, 8), 'ChromeTrim', mat=RKB @ T(hx_, hy_, 0.045))
    rk.socket(key, mat=sock_xz(tuple(RKB @ Vector((hx_, hy_, 0.085))), (0, 0, -1), (0, -1, 0)))
rk.socket('Extinguisher', loc=(0.38, -0.17, 0.08)); rk.socket('WelderTank', loc=(0.08, -0.17, 0.08))
rk.socket('PatchPlate', mat=sock_xz((-0.30, -0.08, 0.385), (1, 0, 0), (0, -1, 0)))
_rh = FY @ T(0, RK_H + 0.12, RK_D)
rk.add(bm_extrude(rrect(RK_W, 0.22, 0.03, 3), -0.02, 0.03, cham=0.006), 'CabinTeal', mat=_rh)
rk.add(bm_extrude(rect(-RK_W / 2 + 0.02, -0.085, RK_W / 2 - 0.02, -0.07), 0.03, 0.032), 'ShuttleOrange', mat=_rh)
text(rk, 'REPAIR KIT', 0.085, 'HullCream', _rh, 0, 0.025, 0.0302, max_w=1.05, res=2)
_rc = T(RK_W / 2 + 0.001, -0.16, 1.30) @ FACE['+X'] @ R(0, 0, 5)
rk.add(bm_extrude(rrect(0.22, 0.10, 0.006, 2), 0.0, 0.002), 'Regolith', mat=_rc)
text(rk, 'RETURN TOOLS', 0.022, 'Ink', _rc, 0, 0.015, 0.0022, max_w=0.20, res=2)
text(rk, '(PLEASE)', 0.018, 'Ink', _rc, 0, -0.022, 0.0022, max_w=0.20, res=2)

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

# helmet bubble glints: the same vertex-alpha trick as the windshield
_hme = ASSETS['SM_EVA_HelmetBubble'].obj.data
_hca = _hme.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
for p in _hme.polygons:
    for li in p.loop_indices:
        _hca.data[li].color = (1.0, 1.0, 1.0, 1.0 if p.index >= EVA_GLINT0 else 0.0)
_hme.color_attributes.active_color = _hca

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

# damage zones preview at x = 320 (section 9): a hold run with the six wall-panel states, engine bay benches, a cabin
# fire bay, frozen effect stills built from the particle meshes, Hull Status Board benches; plus board, hull dial and
# windshield overlays on the flight deck preview, hidden except in section 9's own shots.
DZX = 320
FXR = __import__('random').Random(5)
HBS = dict(ASSETS['SM_HullBoard'].sockets)
BUSY = {'Nose': 'Ok', 'CabinPort': 'Hole', 'CabinStarboard': 'Dent', 'Hold': 'Patch', 'EngineBay': 'Fire',
        'ThrusterPort': 'Ok', 'ThrusterStarboard': 'Dent', 'Antenna': 'Ok'}
BUSY_OFF = {k: ('Off' if v in ('Hole', 'Fire') else v) for k, v in BUSY.items()}   # the dark half of the blink


def sk(asset, name):
    return dict(ASSETS[asset].sockets)[name]


def toward(p, target):
    """Matrix at p whose +X points at target (camera-facing sparks, velocity-aligned streaks)."""
    m = (Vector(target) - Vector(p)).to_track_quat('X', 'Z').to_matrix().to_4x4()
    m.translation = p
    return m


def scl(s):
    return Matrix.Diagonal((s, s, s, 1.0))


def hb_place(m, states):
    objs = [inst('SM_HullBoard', m)]
    for zid, _ in HB_ZONES:
        st = states.get(zid, 'Ok')
        objs.append((inst if st == 'Off' else inst_lamp)('SM_HullBoard_Lens_' + st, m @ HBS['Zone_' + zid]))
    return objs


def fx_sparks(S, n, cam, rng=FXR):
    """Frozen NS_Sparks burst: n sparks on ballistic arcs out of S's +X (60 deg cone), facing cam, plus the flash."""
    R3, o = S.to_3x3(), S.translation
    for _ in range(n):
        th, ph = math.radians(rng.uniform(0, 30)), rng.uniform(0, 2 * math.pi)
        d = R3 @ Vector((math.cos(th), math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph)))
        t = rng.uniform(0.03, 0.3)
        p = o + d * rng.uniform(1.5, 4.0) * t + Vector((0, 0, -4.9 * t * t))
        inst_lamp('SM_FX_Spark' if rng.random() < 0.7 else 'SM_FX_Spark_Orange',
                  toward(p, cam) @ R(rng.uniform(0, 90), 0, 0) @ scl(max(0.25, 1 - t / 0.45)))
    inst_lamp('SM_FX_Spark', toward(o + R3 @ Vector((0.02, 0, 0)), cam) @ R(22, 0, 0) @ scl(4))


def fx_fire(c, rng=FXR, n=20, puffs=5):
    """Frozen NS_Fire_Small: flames on a disc r 0.22 round c (core in the middle, red round the edge), puffs above."""
    c = Vector(c)
    for _ in range(n):
        u = rng.random()
        kind = 'Core' if u < 0.2 else ('Red' if u < 0.5 else 'Orange')
        r = rng.uniform(0, 0.08) if kind == 'Core' else (rng.uniform(0.13, 0.22) if kind == 'Red' else rng.uniform(0.04, 0.2))
        a, age = rng.uniform(0, 2 * math.pi), rng.random()
        s = (0.6 + 2 * age) if age < 0.3 else 1.2 * (1 - age) / 0.7
        z = age * rng.uniform(0.25, 0.5)
        inst_lamp('SM_FX_Flame_' + kind, T(c.x + r * math.cos(a), c.y + r * math.sin(a), c.z + z) @ R(0, 0, rng.uniform(0, 360)) @ scl(max(s, 0.15)))
    for k in range(puffs):
        age = (k + rng.uniform(0.2, 0.8)) / puffs
        inst('SM_FX_Puff', T(c.x + rng.uniform(-0.08, 0.08), c.y + rng.uniform(-0.08, 0.08), c.z + 0.5 + 0.9 * age)
             @ R(rng.uniform(0, 90), rng.uniform(0, 90), 0) @ scl((1 + 2 * age) * (1 if age < 0.85 else (1 - age) / 0.15)))


def fx_hiss(S, scale=1.0, rng=FXR, n=14):
    """Frozen NS_Hiss: streaks born on a ring r 0.5-0.7 40 cm in front of the hole, flying into it, shrinking."""
    R3, o = S.to_3x3(), S.translation
    X, Y, Z = R3.col[0], R3.col[1], R3.col[2]
    for _ in range(n):
        ph, rr, f = rng.uniform(0, 2 * math.pi), rng.uniform(0.5, 0.7) * scale, rng.uniform(0.0, 0.85)
        q = o + X * 0.4 * scale + (Y * math.cos(ph) + Z * math.sin(ph)) * rr
        p = q.lerp(o, f)
        inst(rng.choice(('SM_FX_Streak', 'SM_FX_Streak_Ink')), toward(p, o) @ R(rng.uniform(0, 90), 0, 0) @ scl(scale * (1 - f)))
    for _ in range(2):
        ph, f = rng.uniform(0, 2 * math.pi), rng.uniform(0.2, 0.7)
        q = o + X * 0.3 * scale + (Y * math.cos(ph) + Z * math.sin(ph)) * 0.4 * scale
        inst('SM_FX_Puff_Light', T(*q.lerp(o, f)) @ scl(0.3 * scale))


def fx_wisp(S, rng=FXR, n=6):
    """Frozen NS_SmokeWisp: puffs rising from S (+X up) with a slow sideways drift, growing r 4 -> 15."""
    R3, o = S.to_3x3(), S.translation
    for k in range(n):
        age = (k + rng.uniform(0.1, 0.9)) / n
        p = o + R3.col[0] * (0.45 * age) + R3.col[1] * (0.08 * math.sin(3 * age)) + Vector((0, 0, 0.03))
        inst('SM_FX_Puff' if rng.random() < 0.7 else 'SM_FX_Puff_Light',
             T(*p) @ R(rng.uniform(0, 90), rng.uniform(0, 90), 0) @ scl(0.4 + 1.1 * age))


# tile row: three hold segments (six bays) with the wall panel in its six states on the -Y (port-like) wall
for i in range(3):
    inst('SM_Hold_Segment', T(DZX + 4 * i, 0, 0))
inst('SM_Hold_Bulkhead', T(DZX + 12, 0, 0)); inst('SM_Hold_DoorLeaf', T(DZX + 12.075, 0, 0))
WALL_STATES = ['Intact', 'Dented', 'Holed', 'Patched', 'Riveted', 'Taped']
DZ_LABELS = ['CABIN PORT', 'HOLD', 'CABIN PORT', 'CABIN STBD', 'HOLD', 'CABIN PORT']
for k, st in enumerate(WALL_STATES):
    m = T(DZX + 1 + 2 * k, -2.0, 0)
    inst('SM_Zone_WallPanel_' + st, m)
    inst('SM_Zone_DadoVent', m)
    _lb = bm_text(DZ_LABELS[k], 0.04, None, 2)                   # preview of the Label TextRender (Ink, cap 4)
    _x0 = min(v.co.x for v in _lb.verts)
    pv_mesh(f'pv_dz_label{k}', [(_lb, 'Ink', m @ sk('SM_Zone_WallPanel_' + st, 'Label') @ OUTX.inverted() @ T(-_x0, 0.02, 0))])
for k, x_ in enumerate((2.6, 3.3)):                             # seat backs and a two-crate stack for the 6 m check
    inst('SM_Cabin_Seat', T(DZX + x_, -1.0, 0))
    inst('SM_Cabin_Seat', T(DZX + 8.6 + 0.7 * k, -1.0, 0))
inst('SM_Crate_Standard', T(DZX + 5.9, -1.0, 0)); inst('SM_Crate_Standard', T(DZX + 5.9, -1.0, 0.9) @ R(0, 0, 8))
inst('SM_Crate_Small', T(DZX + 0.95, -1.35, 0) @ R(0, 0, 20))
inst('SM_Zone_TieDown_Popped', T(DZX + 0.5, -0.8, 0))           # on segment 1's first D-ring
DZ_HOLE3 = T(DZX + 5, -2.0, 0) @ sk('SM_Zone_WallPanel_Holed', 'Hole')
fx_hiss(DZ_HOLE3)

# engine bay benches at x = DZX + 30: a backdrop wall (face at EBX, ship side -X) with three panels: shut / ajar,
# sparking slow, small scorch / open, fuse out, sparks fast, wisp, full scorch; a second wall: on fire / after (fixed)
EBX = DZX + 30
for y_ in (0.0, 6.0):
    pv_mesh(f'pv_dz_bulk{y_}', [(bm_box(0.15, 4.6, 2.6), 'HullCream', T(EBX + 0.075, y_, 1.3)),
                                (bm_box(0.02, 4.6, 0.6), 'PanelSlate', T(EBX - 0.01, y_, 0.3)),
                                (bm_box(0.02, 4.6, 0.15), 'ShuttleOrange', T(EBX - 0.01, y_, 0.675))])
pv_floor('pv_dz_floor', 8, 26, (EBX - 2, 6), 'PanelSlate')


def engine_bay(y_, door, popped, scorch_box=0.0, vent_scorch=False, floor_scorch=False):
    pb = T(EBX, y_, 0)
    inst('SM_Zone_EngineBayPanel', pb)
    box = pb @ sk('SM_Zone_EngineBayPanel', 'JunctionBox')
    inst('SM_Zone_JunctionBox_Body', box)
    inst('SM_Zone_JunctionBox_Door', box @ sk('SM_Zone_JunctionBox_Body', 'Door') @ R(0, 0, -door))
    inst('SM_Zone_JunctionBox_Fuse', box @ sk('SM_Zone_JunctionBox_Body', 'Fuse') @ (T(0, 0, 0.04) @ R(20, 0, 0) if popped else Matrix.Identity(4)))
    if scorch_box:
        inst('SM_Decal_Scorch_Wall', pb @ sk('SM_Zone_EngineBayPanel', 'ScorchBox') @ scl(scorch_box))
    if vent_scorch:
        inst('SM_Decal_Scorch_Wall', pb @ sk('SM_Zone_EngineBayPanel', 'Scorch'))
    if floor_scorch:
        inst('SM_Decal_Scorch_Floor', pb @ sk('SM_Zone_EngineBayPanel', 'ScorchFloor'))
    return pb, box


EB_CAM = (EBX - 3.4, 0.0, 1.35)
engine_bay(-1.3, 0, False)
_pb, _bx = engine_bay(0.0, 20, False, scorch_box=0.5)
fx_sparks(_bx @ sk('SM_Zone_JunctionBox_Body', 'Sparks'), 7, EB_CAM)
_pb, _bx = engine_bay(1.3, 70, True, scorch_box=1.0)
fx_sparks(_bx @ sk('SM_Zone_JunctionBox_Body', 'Sparks'), 14, EB_CAM)
fx_wisp(_bx @ sk('SM_Zone_JunctionBox_Body', 'Smoke'))
_pb, _bx = engine_bay(5.3, 70, True, scorch_box=1.0, vent_scorch=True)
fx_fire((_pb @ sk('SM_Zone_EngineBayPanel', 'Fire')).translation)
fx_sparks(_bx @ sk('SM_Zone_JunctionBox_Body', 'Sparks'), 12, (EBX - 3.0, 6.0, 1.3))
engine_bay(6.7, 0, False, scorch_box=1.0, vent_scorch=True, floor_scorch=True)

# cabin fire bay at x = DZX + 16: one segment, a burning dado vent and the same bay after the fire (both scorches)
CFX = DZX + 16
inst('SM_Hold_Segment', T(CFX, 0, 0))
for k in range(2):
    m = T(CFX + 1 + 2 * k, -2.0, 0)
    inst('SM_Zone_WallPanel_Intact', m); inst('SM_Zone_DadoVent', m)
_vf = T(CFX + 1, -2.0, 0) @ sk('SM_Zone_DadoVent', 'Fire')
fx_fire(_vf.translation + _vf.to_3x3().col[0] * 0.20)           # disc pushed 20 cm out of the wall (see README)
inst('SM_Decal_Scorch_Wall', T(CFX + 3, -2.0, 0) @ sk('SM_Zone_DadoVent', 'Scorch'))
inst('SM_Decal_Scorch_Floor', T(CFX + 3, -2.0, 0) @ sk('SM_Zone_DadoVent', 'ScorchFloor'))

# particle mesh lineup (2x) on a plank at (DZX + 30, 14)
pv_mesh('pv_dz_fxplank', [(bm_box(0.5, 2.4, 0.04), 'StationPanel', T(DZX + 30, 14.9, 0.78)),
                          (bm_box(0.1, 3.0, 1.6), 'PanelSlate', T(DZX + 30.6, 14.9, 1.0))])
for k, nm in enumerate(('SM_FX_Spark', 'SM_FX_Spark_Orange', 'SM_FX_Flame_Red', 'SM_FX_Flame_Orange', 'SM_FX_Flame_Core',
                        'SM_FX_Puff', 'SM_FX_Puff_Light', 'SM_FX_Streak', 'SM_FX_Streak_Ink', 'SM_FX_Shard')):
    p_ = Vector((DZX + 30, 14.0 + 0.21 * k, 0.8))
    if 'Flame' in nm:
        m = T(*p_) @ scl(1.5)
    elif 'Puff' in nm:
        m = T(*(p_ + Vector((0, 0, 0.12)))) @ scl(1.0)
    elif 'Streak' in nm:
        m = T(*(p_ + Vector((0, 0, 0.12)))) @ R(0, 0, 90) @ R(0, -40, 0) @ scl(0.7)
    elif 'Spark' in nm:                         # glow side (+X) toward the bench camera; the Ink backing shows as a rim
        m = T(*(p_ + Vector((0, 0, 0.08)))) @ R(0, 0, 150) @ scl(3.0)
    else:
        m = T(*(p_ + Vector((0, 0, 0.08)))) @ R(0, 0, -90) @ scl(3.0)
    (inst_lamp if ('Spark' in nm or 'Flame' in nm) else inst)(nm, m)

# Hull Status Board benches at x = DZX + 40 (boards face -Y, +X up): all OK, busy on, busy off, the six-lens bench
BBX = DZX + 40
HB_FACING = sock_xz((0, 0, 0), (0, 0, 1), (0, -1, 0))
pv_mesh('pv_dz_boardwall', [(bm_box(9.0, 0.1, 3.0), 'HullCream', T(BBX + 3.5, 0.06, 1.5))])
hb_place(T(BBX, 0, 1.4) @ HB_FACING, {})
hb_place(T(BBX + 2, 0, 1.4) @ HB_FACING, BUSY)
hb_place(T(BBX + 4, 0, 1.4) @ HB_FACING, BUSY_OFF)
LB = T(BBX + 6, 0, 1.4) @ HB_FACING
pv_mesh('pv_dz_lensbench', [(bm_box(0.14, 0.56, 0.075), 'PanelSlate', LB @ T(0, 0, 0.0375))]
        + [(bm_disc(0.0245, 16), 'PanelSlate', LB @ T(0, 0.2 - 0.08 * k, 0.0753)) for k in range(6)]
        + [(bm_lathe_open([(0.024, 0.0), (0.0265, 0.006), (0.029, 0.0)], 16), 'ChromeTrim', LB @ T(0, 0.2 - 0.08 * k, 0.075)) for k in range(6)])
for k, st in enumerate(('Off', 'Ok', 'Dent', 'Patch', 'Hole', 'Fire')):    # left to right as the reader sees them
    (inst if st == 'Off' else inst_lamp)('SM_HullBoard_Lens_' + st, LB @ T(0, 0.2 - 0.08 * k, HB_SEAT))
pv_mesh('pv_dz_dial_plank', [(bm_box(0.36, 0.9, 0.02), 'PanelSlate', T(FDX, 48.0, 0.89) @ HOODR @ T(0, 0, -0.01))])
for i, v_ in enumerate((0.0, 0.5, 1.0)):
    fd_dial(T(FDX, 48.0 + 0.27 - 0.27 * i, 0.89) @ HOODR, 'SM_FlightDeck_DialFace_Hull', v_)

# on the flight deck preview (hidden until section 9's shots): the board with busy on / off lens sets, the hull dial
# in its slot, and the windshield overlays
_HBM = NBM @ fd_sock('SM_FlightDeck_NoseBulkhead', 'HullBoard')
DZ_FD = {'board': [inst('SM_HullBoard', _HBM)], 'on': [], 'off': []}
for zid, _ in HB_ZONES:
    for key, states in (('on', BUSY), ('off', BUSY_OFF)):
        st = states[zid]
        DZ_FD[key].append((inst if st == 'Off' else inst_lamp)('SM_HullBoard_Lens_' + st, _HBM @ HBS['Zone_' + zid]))
_HDM = FDB @ fd_sock('SM_FlightDeck_Console', 'Slot_HullDial')
DZ_FD['dial'] = [inst('SM_FlightDeck_DialFace_Hull', _HDM),
                 inst('SM_FlightDeck_DialNeedle', _HDM @ fd_sock('SM_FlightDeck_DialFace_Hull', 'Needle') @ R(0, 0, dial_angle(0.62)))]
DZ_FD['blank'] = [o for o in PREVIEW.objects if o.name.startswith('SM_FlightDeck_BlankPlate_pv')
                  and (o.matrix_world.translation - _HDM.translation).length < 1e-4]
_GLM = NBM @ fd_sock('SM_FlightDeck_NoseBulkhead', 'Glass')
for nm in ('Cracked', 'Shattered', 'Patched'):
    DZ_FD[nm] = [inst('SM_Zone_Windshield_' + nm, _GLM)]
DZ_FD['Junk'] = [inst(n_, _GLM) for n_ in ('SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil')]
for key_, objs in DZ_FD.items():
    for o in objs:
        o.hide_render = key_ != 'blank'                 # the F1 renders stay as they were

# hazards, outside hull and EVA (section 10) preview layouts: preview-only slabs and grey-box stand-ins, never exported
AX, HXX, VX = 420, 460, 500
# --- asteroids: a lineup floating in space, close-ups, the radar scope and the CREW OUTSIDE lamp on two consoles
for nm, x_, z_, rot_ in (('SM_Asteroid_Large_A', 0.0, 3.5, (10, 20, 30)), ('SM_Asteroid_Large_B', 7.5, 3.5, (40, -10, 75)),
                         ('SM_Asteroid_Medium_A', 12.4, 3.0, (0, 30, 0)), ('SM_Asteroid_Medium_B', 15.6, 3.0, (60, 0, 20)),
                         ('SM_Asteroid_Small_A', 18.0, 3.0, (0, 0, 40)), ('SM_Asteroid_Small_B', 19.5, 3.0, (30, 50, 0)),
                         ('SM_Asteroid_Pebble', 20.6, 3.0, (0, 0, 0))):
    inst(nm, T(AX + x_, 0, z_) @ R(*rot_))
for k in range(12):
    inst('SM_FX_RockChip', T(AX + 21.4 + 0.09 * (k % 4), 0.0, 2.85 + 0.09 * (k // 4)) @ R(30 * k, 17 * k, 11 * k) @ scl(1.0))
for i_, (statics, lamp_on) in enumerate(((False, False), (True, True))):
    cb_ = T(AX + 40 + 4 * i_, 0, 0)
    inst('SM_FlightDeck_Console', cb_)
    rs_m = cb_ @ fd_sock('SM_FlightDeck_Console', 'Slot_Radar')
    inst('SM_FlightDeck_RadarScope', rs_m)
    scr_m = rs_m @ sk('SM_FlightDeck_RadarScope', 'Screen')
    if statics:
        inst('SM_FlightDeck_RadarStatic', scr_m)
    else:
        inst('SM_FlightDeck_RadarSweep', scr_m @ R(0, 0, -50))
        for f_, b_, s_ in ((0.75, 20, 1.4), (0.45, -60, 1.0), (0.9, -100, 0.7), (0.3, 150, 1.0)):
            inst_lamp('SM_FlightDeck_RadarBlip', scr_m @ T(0.112 * f_ * math.cos(math.radians(b_)), -0.112 * f_ * math.sin(math.radians(b_)), 0.0005) @ scl(s_))
    for nm_ in ('Dial_Speed', 'Dial_Fuel'):
        inst('SM_FlightDeck_DialFace_Speed' if nm_ == 'Dial_Speed' else 'SM_FlightDeck_DialFace_Fuel', cb_ @ fd_sock('SM_FlightDeck_Console', nm_))
    inst('SM_FlightDeck_DialFace_Hull', cb_ @ fd_sock('SM_FlightDeck_Console', 'Slot_HullDial'))
    inst('SM_FlightDeck_CourseBallHousing', cb_ @ fd_sock('SM_FlightDeck_Console', 'CourseBall'))
    inst('SM_FlightDeck_CourseBall', cb_ @ fd_sock('SM_FlightDeck_Console', 'CourseBall'))
    co_m = cb_ @ fd_sock('SM_FlightDeck_Console', 'Spare_1')
    inst('SM_FlightDeck_CrewOutsidePlate', co_m)
    inst_state('SM_FlightDeck_CrewOutsideLamp_Off', 'SM_FlightDeck_CrewOutsideLamp_On', co_m @ sk('SM_FlightDeck_CrewOutsidePlate', 'Lens'), lamp_on)
pv_floor('pv_ast_console_floor', 12, 6, (AX + 42, 0), 'CabinTeal')

# --- outside hull: three hold segments seen from outside (port side), five zone panel states in a row
for k in range(3):
    inst('SM_Hold_Segment', T(HXX + 4 * k, 0, 0))
HX_STATES = ['Intact', 'Dented', 'Holed', 'Patched', 'Fixed']
for k, st_ in enumerate(HX_STATES):
    inst('SM_HullExt_Panel_' + st_, T(HXX + 1 + 2 * k, -2.0, 0))
# the sixth bay: the hull plate in place mid-job (two rivets in) over a patched panel
inst('SM_HullExt_Panel_Patched', T(HXX + 11, -2.0, 0))
_snap = T(HXX + 11, -2.0, 0) @ sk('SM_HullExt_Panel_Patched', 'PlateSnap')
inst('SM_Tool_HullPlate', _snap)
for r_ in ('Rivet_1', 'Rivet_2'):
    inst('SM_Tool_Rivet', _snap @ sk('SM_Tool_HullPlate', r_))
# a rail run along the hull under the panels (on the flat wall, z 0.6, +Z out of the hull = -Y)
_rail_frame = lambda x: T(x, -2.08, 0.62) @ R(90, 0, 0)
for k in range(5):
    inst('SM_EVA_GrabRail_Straight', _rail_frame(HXX + 0.5 + k))
inst('SM_EVA_GrabRail_Tee', _rail_frame(HXX + 5.5))
inst('SM_EVA_GrabRail_Straight', _rail_frame(HXX + 6.5)); inst('SM_EVA_GrabRail_Straight', _rail_frame(HXX + 7.5))
# props on a cream "hull" slab
HS = HXX + 20
pv_mesh('pv_hull_slab', [(bm_box(16, 6, 0.1), 'HullCream', T(HS + 6, 0, -0.05))])
inst('SM_HullExt_ThrusterPod_Intact', T(HS, 0, 0) @ R(0, 0, 0))
inst('SM_HullExt_ThrusterPod_Bent', T(HS + 1.6, 0, 0))
inst('SM_HullExt_Decal_Scorch', T(HS + 1.6, -0.9, 0.002))
inst('SM_HullExt_AntennaMast', T(HS + 4.0, 0, 0))
inst('SM_HullExt_AntennaDish', T(HS + 4.0, 0, 0) @ sk('SM_HullExt_AntennaMast', 'Dish'))
inst('SM_HullExt_AntennaMast', T(HS + 5.6, 0, 0)); inst('SM_HullExt_AntennaMast_Torn', T(HS + 5.6, 0, 0))
_dh = T(HS + 5.95, 0.15, 0.35) @ R(115, 10, 60)
inst('SM_HullExt_AntennaDish_Bent', _dh)
_c0 = T(HS + 5.6, 0, 0) @ sk('SM_HullExt_AntennaMast', 'Cable'); _c1 = _dh @ sk('SM_HullExt_AntennaDish_Bent', 'Cable')
_cm, _cl = along(tuple(_c0.translation), tuple(_c1.translation))
pv_mesh('pv_dish_cable', [(bm_cyl(0.006, _cl, 6), 'Ink', _cm)])
inst('SM_HullExt_EngineNozzle_Intact', T(HS + 8.0, 0, 0))
inst('SM_HullExt_EngineNozzle_Scorched', T(HS + 10.2, 0, 0))
inst('SM_Airlock_OuterHatchFrame', T(HS + 12.8, 0.6, 0))
inst('SM_Airlock_OuterHatchLeaf', T(HS + 12.8, 0.6, 0) @ sk('SM_Airlock_OuterHatchFrame', 'Hinge'))
inst('SM_Airlock_HatchWheel', T(HS + 12.8, 0.6, 0) @ sk('SM_Airlock_OuterHatchFrame', 'Hinge') @ sk('SM_Airlock_OuterHatchLeaf', 'Wheel_Out'))
_oh2 = T(HS + 14.8, 0.6, 0)
inst('SM_Airlock_OuterHatchFrame', _oh2)
_lf2 = _oh2 @ sk('SM_Airlock_OuterHatchFrame', 'Hinge') @ R(0, 110, 0)
inst('SM_Airlock_OuterHatchLeaf', _lf2); inst('SM_Airlock_HatchWheel', _lf2 @ sk('SM_Airlock_OuterHatchLeaf', 'Wheel_Out'))
inst('SM_Airlock_HatchWheel', _lf2 @ sk('SM_Airlock_OuterHatchLeaf', 'Wheel_In'))
inst('SM_Airlock_TetherAnchor', _oh2 @ sk('SM_Airlock_OuterHatchFrame', 'TetherAnchor'))
inst('SM_EVA_TetherClip', _oh2 @ sk('SM_Airlock_OuterHatchFrame', 'TetherAnchor') @ sk('SM_Airlock_TetherAnchor', 'Clip') @ R(0, 0, 0))
# rail kit and decals bench
inst('SM_EVA_GrabRail_Straight', T(HS - 0.5, -2.2, 0)); inst('SM_EVA_GrabRail_Corner90', T(HS + 0.8, -2.2, 0))
inst('SM_EVA_GrabRail_Tee', T(HS + 1.6, -2.2, 0)); inst('SM_HullExt_Decal_Dent', T(HS + 3.2, -2.0, 0.002))
inst('SM_HullExt_Decal_Scorch', T(HS + 4.3, -2.0, 0.002))


# --- EVA: suited stand-ins, the helmets, the airlock room, the tools
def crew_standin(name, base, band, tool=None):
    """Grey-box crew in the suit (preview only, NOT the mannequin): Shuttle Orange body, Sunset Haze head in the bubble."""
    pv_mesh(name, [(bm_cyl(0.19, 1.0, 14, r2=0.16), 'ShuttleOrange', base @ T(0, 0, 0.50)),
                   (bm_cyl(0.17, 0.42, 14, r2=0.15), 'ShuttleOrange', base @ T(0, 0, 1.21)),
                   (bm_box(0.10, 0.36, 0.06, 0.02), 'CabinTeal', base @ T(0, 0, 1.40)),
                   (bm_sphere(0.12, 14, 8), 'SunsetHaze', base @ T(0.0, 0, 1.62)),
                   (bm_sphere(0.022, 8, 6), 'Ink', base @ T(0.105, 0.045, 1.65)), (bm_sphere(0.022, 8, 6), 'Ink', base @ T(0.105, -0.045, 1.65))])
    hm_ = base @ T(0, 0, 1.43)
    inst('SM_EVA_Helmet', hm_); inst('SM_EVA_HelmetBubble', hm_); inst(f'SM_EVA_HelmetBand_{band}', hm_)
    inst('SM_EVA_Backpack', base @ T(-0.17, 0, 1.20)); inst_lamp('SM_EVA_ChestBox', base @ T(0.165, 0, 1.22))
    bt_ = base @ T(0, 0, 0.92)
    inst('SM_EVA_Belt', bt_)
    if tool:
        cl_ = bt_ @ sk('SM_EVA_Belt', 'ToolClip_R')
        inst('SM_EVA_ToolLanyard', cl_ @ R(0, 90, 0) @ M(scale=(0.9, 1, 1)))
        inst(tool, cl_ @ T(0, 0, 0.32) @ sk(tool, 'Lanyard').inverted() @ R(0, 0, 0))
    return base


pv_floor('pv_eva_floor', 40, 30, (VX + 10, 8), 'StationPanel')
crew_standin('pv_crew1', T(VX, 0, 0) @ R(0, 0, -150), 1, 'SM_Tool_Wrench')
crew_standin('pv_crew2', T(VX + 1.4, 0.4, 0) @ R(0, 0, 90), 2)
for k in range(4):
    hm_ = T(VX + 3.0 + 0.55 * k, 0, 1.0)
    inst('SM_EVA_Helmet', hm_); inst('SM_EVA_HelmetBubble', hm_); inst(f'SM_EVA_HelmetBand_{k + 1}', hm_)
    pv_mesh(f'pv_helmet_stand{k}', [(bm_cyl(0.05, 1.0, 10), 'PanelSlate', T(VX + 3.0 + 0.55 * k, 0, 0.5))])
# airlock room: a slate back wall at y +0.0 facing -Y with the inner door, cycle panel, reel; plate rack and locker
AW = VX + 10
pv_mesh('pv_airlock_wall', [(bm_box(9, 0.2, 3.2), 'HullCream', T(AW + 2.5, 0.1, 1.6))])
inst('SM_Airlock_InnerDoorFrame', T(AW, 0, 0))
_lf = T(AW, 0, 0) @ sk('SM_Airlock_InnerDoorFrame', 'Leaf')
inst('SM_Airlock_InnerDoorLeaf', _lf); inst('SM_Airlock_HatchWheel', _lf @ sk('SM_Airlock_InnerDoorLeaf', 'Wheel_Cabin'))
for i_, lit in enumerate(('Sealed', 'Cycling', 'Open')):
    cp_m = T(AW + 1.05 + 0.5 * i_, 0, 1.35)
    inst('SM_Airlock_CyclePanel', cp_m)
    for key in ('Sealed', 'Cycling', 'Open'):
        inst_state(f'SM_Airlock_Lamp_{key}_Off', f'SM_Airlock_Lamp_{key}_On', cp_m @ sk('SM_Airlock_CyclePanel', 'Lamp_' + key), key == lit)
    bt_m = cp_m @ sk('SM_Airlock_CyclePanel', 'CycleButton')
    inst('SM_Ctrl_Button_Base', bt_m); inst('SM_Ctrl_Button_Cap_HiVis', bt_m @ T(0, 0, 0.012))
_rl = T(AW + 2.8, 0, 1.2)
inst('SM_Airlock_TetherReel', _rl); inst('SM_Airlock_TetherReelDrum', _rl @ sk('SM_Airlock_TetherReel', 'Drum') @ R(0, 0, 30))
inst('SM_Airlock_TetherAnchor', T(AW + 2.8, 0, 0.7))
inst('SM_Airlock_PlateRack', T(AW + 4.3, 0, 0))
for k in range(4):
    inst('SM_Tool_HullPlate', T(AW + 4.3, 0, 0) @ sk('SM_Airlock_PlateRack', f'Plate_{k + 1}'))
inst('SM_Airlock_SuitLocker', T(AW + 6.3, 0, 0))
for k in (1, 2):
    sl_ = T(AW + 6.3, 0, 0)
    inst('SM_EVA_Helmet', sl_ @ sk('SM_Airlock_SuitLocker', f'Helmet_{k}')); inst('SM_EVA_HelmetBubble', sl_ @ sk('SM_Airlock_SuitLocker', f'Helmet_{k}'))
    inst(f'SM_EVA_HelmetBand_{k}', sl_ @ sk('SM_Airlock_SuitLocker', f'Helmet_{k}'))
    inst('SM_EVA_Backpack', sl_ @ sk('SM_Airlock_SuitLocker', f'Suit_{k}') @ T(0.20, 0, -0.30) @ R(0, 0, 180))
# tools bench: a walnut table, the tools laid out, and the repair kit locker full
TB = VX + 24
pv_mesh('pv_tool_table', [(bm_box(3.4, 1.4, 0.06, 0.01), 'WalnutVeneer', T(TB + 1.4, 0, 0.75)),
                          (bm_box(3.3, 1.3, 0.72), 'PanelSlate', T(TB + 1.4, 0, 0.36))])
TT = 0.78
for nm, x_, y_, rot_, z_ in (('SM_Tool_Wrench', 0.0, -0.45, (90, 0, 20), 0.0), ('SM_Tool_Mallet', 0.0, 0.0, (90, 0, -10), 0.0),
                             ('SM_Tool_PryBar', 0.6, 0.42, (90, 0, 5), 0.0), ('SM_Tool_Scraper', 1.05, -0.5, (90, 0, 0), 0.0),
                             ('SM_Tool_RivetGun', 0.75, -0.05, (0, 0, -30), 0.155), ('SM_Tool_Welder', 1.45, 0.1, (0, 0, 200), 0.11),
                             ('SM_Tool_DuctTape', 1.95, -0.35, (0, 0, 0), 0.025), ('SM_Tool_Rivet', 2.2, -0.3, (0, 0, 0), 0.0),
                             ('SM_Tool_WelderTank', 2.15, 0.25, (0, 0, -60), 0.0), ('SM_Tool_Extinguisher', 2.65, -0.1, (0, 0, -70), 0.0),
                             ('SM_Tool_PatchPlate', 3.0, 0.4, (70, 0, -90), 0.31), ('SM_EVA_ToolLanyard', 1.75, 0.45, (0, 0, 10), 0.01),
                             ('SM_EVA_TetherClip', 2.0, 0.5, (90, 0, 0), 0.01)):
    inst(nm, T(TB + x_, y_, TT + z_) @ R(*rot_))
for k in range(3):
    inst('SM_EVA_TetherSegment', T(TB + 0.3 + k, 0.62, TT + 0.012))
RKX = TB + 5.0
pv_mesh('pv_rk_wall', [(bm_box(3.0, 0.2, 2.6), 'HullCream', T(RKX, 0.1, 1.3))])
inst('SM_Tool_RepairKitLocker', T(RKX, 0, 0))
for key in ('Wrench', 'Mallet', 'Welder', 'DuctTape', 'Extinguisher', 'WelderTank', 'PatchPlate'):
    if key == 'Welder':
        continue                                # one tool out on a job: its outline shows
    inst('SM_Tool_' + key, T(RKX, 0, 0) @ sk('SM_Tool_RepairKitLocker', key))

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
if not ONLY or ONLY == 'DamageZones':
    def plamp(name, loc, e=260):
        pl = bpy.data.lights.new(name, 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc

    for x_ in range(6):
        plamp(f'DZLamp{x_}', (DZX + 1 + 2 * x_, 0, HOLD_TOP - 0.4))
    for x_ in (1.0, 3.0):
        plamp(f'DZFireLamp{x_}', (CFX + x_, 0, HOLD_TOP - 0.4))
    for y_ in (-1.3, 0.0, 1.3, 6.0, 14.9):
        plamp(f'DZBayLamp{y_}', (EBX - 1.6, y_, 2.5), 160)
    for x_ in (0, 2, 4, 6):
        plamp(f'DZBoardLamp{x_}', (BBX + x_, -1.5, 2.2), 60)
    plamp('DZDialLamp', (FDX - 0.6, 48.0, 1.5), 40)
    if ONLY:                                            # the deck lamps the FlightDeck branch makes
        for x_, z_, e_ in ((FDX - 1.5, 3.0, 260), (FDX - 5.5, 3.0, 260), (FDX - 0.7, 2.6, 90)):
            plamp(f'DeckLamp{x_}', (x_, 0, z_), e_)
    E = FDB @ fd_sock('SM_FlightDeck_Console', 'PilotSeat') @ fd_sock('SM_FlightDeck_PilotSeat', 'PilotEye')
    EYE = Vector(E.translation)

    def show(keys, on=True):
        for k_ in keys:
            for o in DZ_FD[k_]:
                o.hide_render = not on

    def eye_shot(fname, pitch_, fov=90):
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.location = EYE
        tgt = EYE + Vector((math.cos(math.radians(pitch_)), 0, math.sin(math.radians(pitch_))))
        cam.rotation_euler = (tgt - EYE).to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(fov)
        scene.render.filepath = os.path.join(OUT, 'Renders', fname)
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'

    # 12: wall panels, engine bay, cabin fire, effects
    scene.render.resolution_x, scene.render.resolution_y = 800, 500
    tiles = []

    def dshot(loc, target, lens):
        tiles.append(f'_dz{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens)

    hole = lambda k: (T(DZX + 1 + 2 * k, -2.0, 0) @ sk('SM_Zone_WallPanel_Intact', 'Hole')).translation
    dshot((DZX + 3.0, 1.85, 1.45), (DZX + 3.0, -2.0, 1.45), 18)            # bays 1-3 from across the hold (4 m)
    dshot((DZX + 9.0, 1.85, 1.45), (DZX + 9.0, -2.0, 1.45), 18)            # bays 4-6
    dshot(tuple(hole(2) + Vector((-0.95, 1.0, -0.15))), tuple(hole(2)), 30)    # holed, 45 deg, with the hiss
    dshot(tuple(hole(1) + Vector((-0.85, 1.05, -0.35))), tuple(hole(1)), 30)    # dented, 45 deg from below
    dshot(tuple(hole(3) + Vector((0.55, 1.2, -0.2))), tuple(hole(3)), 30)      # patched
    dshot(tuple(hole(4) + Vector((0.45, 1.15, -0.25))), tuple(hole(4)), 32)     # riveted
    dshot((DZX + 1.6, 0.0, 0.95), (DZX + 0.5, -0.8, 0.08), 35)               # popped tie-down
    dshot(EB_CAM, (EBX, 0.0, 1.0), 22)                                       # shut / ajar + sparks / open + fuse out
    dshot((EBX - 1.05, 0.75, 1.55), (EBX - 0.1, 1.3, 1.3), 35)               # the open box close up
    dshot((EBX - 3.2, 6.0, 1.3), (EBX, 6.0, 0.8), 24)                        # engine bay fire / after
    dshot((CFX + 2.0, 1.2, 1.35), (CFX + 2.0, -1.95, 0.55), 22)              # cabin vent fire / after
    dshot((DZX + 28.6, 14.92, 1.1), (DZX + 30.0, 14.92, 0.92), 26)           # particle meshes
    contact_sheet(tiles, 4, '12_DamageZones.png', '12_DamageZones_Gray.png')

    # 13: Hull Status Board
    tiles = []
    dshot((BBX, -1.9, 1.4), (BBX, 0, 1.4), 50)                              # all OK
    dshot((BBX + 2, -1.9, 1.4), (BBX + 2, 0, 1.4), 50)                      # busy board, blink on
    dshot((BBX + 4, -1.9, 1.4), (BBX + 4, 0, 1.4), 50)                      # busy board, blink off
    dshot((BBX + 6, -0.9, 1.4), (BBX + 6, 0, 1.4), 50)                     # lens bench: off ok dent patch hole fire
    show(('board', 'on', 'dial'))
    show(('blank',), False)
    tiles.append('_dz04.png'); eye_shot(tiles[-1], 20)                      # pilot's eye looking up 20 deg
    hbw = (_HBM @ Vector((0, 0, 0.04)))
    dshot((FDX - 4.5, 0.6, 1.6), tuple(hbw), 22)                            # from the cabin, about 5 m
    show(('on',), False); show(('off',))
    dshot((FDX - 4.5, 0.6, 1.6), tuple(hbw), 22)                            # the same, blink off
    show(('off',), False)
    dshot((FDX - 0.9, 48.0, 1.07), (FDX, 48.0, 0.89), 35)                  # hull dial empty / half / full
    contact_sheet(tiles, 4, '13_HullBoard.png', '13_HullBoard_Gray.png')

    # 14: windshield overlays from the pilot's eye (90 deg FOV, 16:9, 8 deg down), starfield row and depot row
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    tiles = []
    for depot in (False, True):
        FD_DEPOT.hide_render = not depot
        for nm in ('Cracked', 'Shattered', 'Patched', 'Junk'):
            show((nm,))
            tiles.append(f'_dz{len(tiles):02d}.png'); eye_shot(tiles[-1], -8)
            show((nm,), False)
    FD_DEPOT.hide_render = True
    show(('board', 'dial'), False); show(('blank',))
    contact_sheet(tiles, 4, '14_Windshield_Damage.png', '14_Windshield_Damage_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
for _sec in ('Asteroids', 'HullExterior', 'EVA'):
    if ONLY and ONLY != _sec:
        continue

    def plamp10(name, loc, e=260):
        pl = bpy.data.lights.new(name, 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = loc

    def face_cam(m, dist, lift=0.0):
        """Camera on a socket's +Z axis, dist away, looking back at it (panel instruments)."""
        p0 = m.translation
        z = (m.to_3x3() @ Vector((0, 0, 1))).normalized()
        xa = (m.to_3x3() @ Vector((1, 0, 0))).normalized()
        return tuple(p0 + z * dist + xa * lift), tuple(p0)

    scene.render.resolution_x, scene.render.resolution_y = 800, 500
    tiles = []

    def tshot(loc, target, lens):
        tiles.append(f'_hz{len(tiles):02d}.png')
        shot(tiles[-1], loc, target, lens)

    if _sec == 'Asteroids':
        for x_ in (AX + 40, AX + 44):
            plamp10(f'HZDeckLamp{x_}', (x_ - 1.0, 0, 2.2), 120)
        tshot((AX + 10.8, -26, 4.6), (AX + 10.8, 0, 3.2), 35)                  # the lineup, 6 m to 0.3 m
        tshot((AX - 1.0, -9.5, 5.5), (AX, 0, 3.5), 35)                         # large A
        tshot((AX + 16.8, -6.5, 3.8), (AX + 16.8, 0, 3.0), 35)                 # medium and small
        tshot((AX + 21.0, -1.7, 3.1), (AX + 21.1, 0, 2.95), 50)                # pebble and rock chips
        for i_ in range(2):
            cb_ = T(AX + 40 + 4 * i_, 0, 0)
            tshot(*face_cam(cb_ @ fd_sock('SM_FlightDeck_Console', 'Slot_Radar'), 0.55), 35)     # scope: sweep / static
        for i_ in range(2):
            cb_ = T(AX + 40 + 4 * i_, 0, 0)
            tshot(*face_cam(cb_ @ fd_sock('SM_FlightDeck_Console', 'Spare_1'), 0.40), 35)        # CREW OUTSIDE off / on
        contact_sheet(tiles, 4, '15_Asteroids_Radar.png', '15_Asteroids_Radar_Gray.png')
    elif _sec == 'HullExterior':
        for x_ in range(0, 12, 3):
            plamp10(f'HXLamp{x_}', (HXX + x_ + 1, -5.0, 3.2), 110)
        for x_ in range(0, 16, 4):
            plamp10(f'HSLamp{x_}', (HS + x_, -3.0, 3.0), 110)
        hole_ = lambda k: (T(HXX + 1 + 2 * k, -2.0, 0) @ sk('SM_HullExt_Panel_Intact', 'Hole')).translation
        tshot((HXX + 6, -8.0, 2.2), (HXX + 6, -2, 1.3), 20)                    # five states from outside
        for k in (1, 2, 3, 4):
            tshot(tuple(hole_(k) + Vector((0.9, -1.7, 0.1))), tuple(hole_(k)), 30)
        tshot((HS + 0.8, -2.7, 1.3), (HS + 0.8, 0, 0.35), 35)                   # thruster pods
        tshot((HS + 4.8, -3.6, 1.5), (HS + 4.8, 0, 0.75), 35)                   # antenna: intact / torn + bent dish
        tshot((HS + 9.1, -5.8, 2.7), (HS + 9.1, 0, 0.8), 35)                    # engine nozzle: intact / scorched
        tshot((HS + 13.8, -3.3, 3.0), (HS + 13.8, 0.3, 0.1), 30)                # outer hatch shut / open + anchor
        tshot((HS + 1.9, -4.7, 1.7), (HS + 1.9, -2.1, 0.05), 35)                # rail kit and decals
        contact_sheet(tiles, 5, '16_HullExterior.png', '16_HullExterior_Gray.png')
    else:
        for x_, y_ in ((VX, -2.5), (VX + 3.8, -2.5), (AW + 1.5, -2.5), (AW + 5.5, -2.5), (TB + 1.4, -1.5), (RKX, -2.0)):
            plamp10(f'EVALamp{x_}', (x_, y_, 2.8), 300)
        tshot((VX - 1.6, -1.5, 1.65), (VX + 0.5, 0.15, 1.2), 32)               # suited crew, front 3/4
        tshot((VX + 1.4, -0.95, 1.5), (VX + 1.4, 0.4, 1.25), 40)               # the backpack
        tshot((VX + 3.8, -2.3, 1.45), (VX + 3.8, 0, 1.2), 40)                  # player bands 1-4
        tshot((AW + 1.6, -4.6, 1.7), (AW + 1.6, 0, 1.2), 28)                   # airlock: door, panels, reel
        tshot((AW + 1.55, -1.35, 1.4), (AW + 1.55, 0, 1.33), 35)               # cycle panel: sealed / cycling / open
        tshot((AW + 5.3, -4.9, 1.7), (AW + 5.3, 0, 1.1), 28)                   # plate rack, suit locker
        tshot((TB + 1.4, -2.4, 2.35), (TB + 1.4, 0, 0.8), 28)                  # the tools
        tshot((RKX, -3.4, 1.4), (RKX, 0, 1.0), 30)                             # repair kit locker
        contact_sheet(tiles, 4, '17_EVA_Airlock_Tools.png', '17_EVA_Airlock_Tools_Gray.png')
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
print('ASSETS', len(ASSETS))
