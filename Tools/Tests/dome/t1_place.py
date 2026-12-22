"""Dome terminal T1: the gray box (Docs/DomeTerminal_Plan.md "Build stages" T1) in the open level (Lvl_CargoRun or
Lvl_PassengerRun). editor-operator. Run with bridge_runpy.sh in the editor, not in PIE. Re-runnable: deletes every actor
labelled DT_* first (refuses above 40), then re-spawns them; the few existing berth pieces it changes are set to absolute
values, so a second run changes nothing. Prints T1 lines. SAVE=False in a wrapper skips the save.

Where it sits (editor-operator's call, 20 Dec 2026; the plan's (0, 2110) spot clashes):
- The plan puts the dome centre at world (0, 2110, 35). There it overlaps the Starview Lounge's service corridor
  (LG_Corridor_Collision, X -610..-420, Y 860..1476) and the Googie saucer of SM_Depot_Station (drawn at the depot too,
  centre about (1460, 1270), r about 6 m). Sliding starboard (the plan's fix) runs into the saucer, so the dome slides
  straight back instead: centre (0, 3200, 35), r 15 m, 12.75 m high (0.85). It clears the corridor by 2.7 m and the
  saucer by about 3 m. GATE 1 stays in the middle of the far rail and a straight 4 m glass tube (Y 605..1714) leads
  from it into the dome, so from GATE 1 the pylon is dead ahead.

Two groups, the same split the existing depot uses (DK_* visuals in the Destination layer, AR_*/DK_Block_* collision
tagged ShipExterior_Depot):
- Destination layer (tags ShipExterior_Space + ShipExterior_Destination, folder Exterior/Depot/Dome, Movable, no
  collision): drawn on the approach, in the back-in and docked. DT_Dome_Glass (43 panes + the top cap, glass,
  translucency sort 0), DT_Dome_Ribs (ISM), DT_Dome_Cupola (slate drum, orange spire, starburst ball), DT_Dome_Floor
  (cream disc, Cabin Teal ring r 6-8.5 m), DT_Dome_Pylon (walnut base, column, flip-board box, orange atom),
  DT_Gangway_Glass (barrel vault over the berth deck Y -185..605 + the tube, sort 1: in front of the dome),
  DT_Gangway_Hoops (ISM), DT_Gate1 (orange posts and lintel) + DT_Gate1_Label, DT_Dock_Backboard (Panel Slate disc 2.4 m,
  1 m behind the standoff target: the DOCK camera rule).
- Depot (tag ShipExterior_Depot, folder Depot/Dome, collision only while docked): DT_Tube_Floor, DT_Tube_RailL/R (to Y 1790, past the dome wall),
  DT_Rail_Far_R, the hidden proxies DT_Dome_FloorCollision, DT_Dome_WallCollision (ISM: 15 wall boxes, the gate pane left open, 2 jambs
  closing it to the tube rails),
  DT_Pylon_Collision, and the Depot backdrop DT_Depot_Earth (SM_Origin_Earth x6, r 60 m, ahead and right of GATE 1).
- DT_NavMeshBounds_Dome (folder Nav, untagged, like PX_NavMeshBounds_Lounge). Run `editor|RebuildNavigation` after.

Existing pieces it changes (absolute values):
- AR_Rail_Far (was X -410..410): now the port part X -410..-200; DT_Rail_Far_R is X 200..410. The middle 4 m is GATE 1.
- AR_Sign_Board / AR_Sign_Title / AR_Sign_Sub: raised 190 cm (board Z 390..520) to sit on GATE 1's lintel (its bottom
  was at Z 200, 1.65 m over the deck, in the way of the gate).
- AR_Depot_Starfield (was centre (0, -1000, 200), r 50 m): centre (0, 1000, 200), r 250 m, so the dome and the Earth
  are inside it.
"""
import unreal, math

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
ML = unreal.MathLibrary
SAVE = globals().get('SAVE', True)
L = []
def log(s):
    L.append(s)

def V(x, y, z): return unreal.Vector(x, y, z)
def R(p=0.0, y=0.0, r=0.0): return unreal.Rotator(roll=r, pitch=p, yaw=y)

# ---- layout (world cm; floor top Z 35 = the deck and the hold floor)
FZ = 35.0
DC = V(0.0, 3200.0, FZ)        # dome centre on the floor
DR, DH = 1500.0, 1275.0        # radius, height (0.85)
GATE_X = 200.0                 # GATE 1: X -200..200 in the far rail
RAIL_Y = 605.0                 # far rail centre line (Y 600..610)
TUBE_END = DC.y - math.sqrt(DR * DR - 205.0 ** 2)   # where the tube's rail line meets the dome floor's edge (Y 1714)
RAIL_END = 1790.0              # the tube rails run on past the dome wall (Y 1758 at X +-205) to close the gap to the jambs
VAULT_Y0, VAULT_Y1 = -185.0, RAIL_Y                 # just behind the gantry (pylons Y -230..-190) to the far rail
VAULT_W, VAULT_H = 410.0, 520.0                     # half width (the rails' outer faces), height over the deck
TUBE_W, TUBE_H = 240.0, 330.0
EARTH_LOC, EARTH_SCALE = V(9000.0, 14200.0, -2300.0), 6.0

CUBE, CYL, SPH, CONE = ('/Engine/BasicShapes/' + n for n in ('Cube', 'Cylinder', 'Sphere', 'Cone'))
FP = '/Game/Art/FirstPlayable/'
GLASS = unreal.load_asset(FP + 'Materials/M_Windshield_Glass')
GRAY = unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial')
TEAL, ORANGE = unreal.load_asset('/Game/Arrival/MI_Depot_Teal'), unreal.load_asset('/Game/Arrival/MI_Depot_Orange')
SLATE, WALNUT = unreal.load_asset(FP + 'Materials/MI_Pax_PanelSlate'), unreal.load_asset(FP + 'Materials/MI_Pax_WalnutVeneer')
DEST_TAGS, DEPOT_TAGS = ['ShipExterior_Space', 'ShipExterior_Destination'], ['ShipExterior_Depot']
DEST_DIR, DEPOT_DIR = 'Exterior/Depot/Dome', 'Depot/Dome'

# ---- clear our own actors
acts = eas.get_all_level_actors()
mine = [a for a in acts if a.get_actor_label().startswith('DT_')]
if len(mine) > 40:
    raise RuntimeError('T1 refuses: %d DT_ actors to delete (expected about 25)' % len(mine))
for a in mine:
    eas.destroy_actor(a)
log('deleted %d old DT_ actors' % len(mine))
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
for need in ('AR_Rail_Far', 'AR_Depot_Starfield', 'DK_Depot_Berth'):
    if need not in acts:
        raise RuntimeError('T1: %s missing in this level' % need)

def add_comp(actor, cls, name):
    h, fail = sds.add_new_subobject(unreal.AddNewSubobjectParams(
        parent_handle=sds.k2_gather_subobject_data_for_instance(actor)[0], new_class=cls, blueprint_context=None))
    sds.rename_subobject(h, unreal.Text(name))
    return SDL.get_object(SDL.get_data(h))

def setup(c, dest, mesh=None, mat=None, shadow=True, collide=False, hidden=False, sort=None):
    if mesh is not None:
        c.set_static_mesh(unreal.load_asset(mesh) if isinstance(mesh, str) else mesh)
    if mat is not None:
        for i in range(max(1, c.get_num_materials())):
            c.set_material(i, mat)
    c.set_mobility(unreal.ComponentMobility.MOVABLE if dest else unreal.ComponentMobility.STATIC)
    # a profile, not set_collision_enabled (ar_build_level: the BlockAll preset comes back on load otherwise)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('cast_shadow', shadow and not hidden)
    if not collide:
        c.set_editor_property('can_ever_affect_navigation', False)
    if hidden:
        c.set_visibility(False)
    if sort is not None:
        c.set_editor_property('translucency_sort_priority', sort)
    return c

def actor(label, loc, dest, rot=None):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot or R())
    a.set_actor_label(label)
    a.tags = [unreal.Name(t) for t in (DEST_TAGS if dest else DEPOT_TAGS)]
    a.set_folder_path(DEST_DIR if dest else DEPOT_DIR)
    a.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE if dest else unreal.ComponentMobility.STATIC)
    return a

def place(c, base, loc, rot, size):
    """Engine shape (100 cm, centred) at world loc with world size, relative to the actor at base (no rotation)."""
    c.set_editor_property('relative_location', V(loc.x - base.x, loc.y - base.y, loc.z - base.z))
    c.set_editor_property('relative_rotation', rot)
    c.set_editor_property('relative_scale3d', V(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))

def part(a, name, mesh, mat, loc, rot, size, dest, **kw):
    c = add_comp(a, unreal.StaticMeshComponent, name)
    setup(c, dest, mesh, mat, **kw)
    place(c, a.get_actor_location(), loc, rot, size)
    return c

def ism(a, name, mat, dest, **kw):
    c = add_comp(a, unreal.InstancedStaticMeshComponent, name)
    return setup(c, dest, CUBE, mat, **kw)

def inst(c, base, loc, rot, size):
    c.add_instance(unreal.Transform(V(loc.x - base.x, loc.y - base.y, loc.z - base.z), rot,
                                     V(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)))

def beam(c, base, p0, p1, t):
    """A square rib of side t from p0 to p1 (ISM instance)."""
    d = p1 - p0
    n = d.length()
    inst(c, base, (p0 + p1) * 0.5, ML.make_rot_from_x(d), (n, t, t))

def sub(a, b): return V(a.x - b.x, a.y - b.y, a.z - b.z)

# ---- 1. the dome shell (Destination)
def P(th, ph):
    return V(DC.x + DR * math.cos(ph) * math.cos(th), DC.y + DR * math.cos(ph) * math.sin(th), DC.z + DH * math.sin(ph))
BANDS = ((0.0, 22.5, 16), (22.5, 45.0, 16), (45.0, 67.5, 12))
GATE_TH = -90.0                # the tube enters from -Y
glass = actor('DT_Dome_Glass', DC, True)
setup(glass.static_mesh_component, True, None, None, shadow=False)
cap_r = DR * math.cos(math.radians(67.5))
cap_z = DC.z + DH * math.sin(math.radians(67.5))
part(glass, 'Cap', CYL, GLASS, V(DC.x, DC.y, cap_z), R(), (cap_r * 2, cap_r * 2, 4), True, shadow=False, sort=0)
ribs = actor('DT_Dome_Ribs', DC, True)
setup(ribs.static_mesh_component, True, None, None, shadow=False)
rib = ism(ribs, 'Ribs', GRAY, True)
panes = 0
for b, (p0d, p1d, n) in enumerate(BANDS):
    p0, p1 = math.radians(p0d), math.radians(p1d)
    step = 360.0 / n
    for i in range(n):
        thc = GATE_TH + i * step
        t0, t1 = math.radians(thc - step / 2), math.radians(thc + step / 2)
        gate_pane = b == 0 and i == 0
        q00, q10, q01, q11 = P(t0, p0), P(t1, p0), P(t0, p1), P(t1, p1)
        if not gate_pane:
            c = add_comp(glass, unreal.StaticMeshComponent, 'Pane_%d_%02d' % (b, i))
            setup(c, True, CUBE, GLASS, shadow=False, sort=0)
            mb, mt = (q00 + q10) * 0.5, (q01 + q11) * 0.5
            xa = sub(q10, q00)
            w = (xa.length() + sub(q11, q01).length()) * 0.5
            h = sub(mt, mb).length()
            c.set_editor_property('relative_location', sub((mb + mt) * 0.5, DC))
            c.set_editor_property('relative_rotation', ML.make_rot_from_xy(xa, sub(mt, mb)))
            c.set_editor_property('relative_scale3d', V(w / 100.0, h / 100.0, 0.02))
            panes += 1
            if b == 0:
                beam(rib, DC, q00, q10, 14)                     # the floor ring (not across the gate)
        beam(rib, DC, q00, q01, 14)                             # meridian
        beam(rib, DC, q01, q11, 14)                             # the band's top ring (the gate's lintel too)
log('dome: %d panes + cap r %.0f at Z %.0f, %d ribs' % (panes, cap_r, cap_z, rib.get_instance_count()))

TOP = DC.z + DH
cup = actor('DT_Dome_Cupola', V(DC.x, DC.y, TOP), True)
setup(cup.static_mesh_component, True, None, None)
part(cup, 'Drum', CYL, SLATE, V(DC.x, DC.y, TOP + 30), R(), (600, 600, 140), True)            # Z 1240..1380
part(cup, 'Spire', CONE, ORANGE, V(DC.x, DC.y, TOP + 100 + 450), R(), (80, 80, 900), True)    # 9 m
part(cup, 'Starburst', SPH, GRAY, V(DC.x, DC.y, TOP + 100 + 900), R(), (120, 120, 120), True, shadow=False)

floor = actor('DT_Dome_Floor', DC, True)
setup(floor.static_mesh_component, True, None, None)
part(floor, 'Disc', CYL, GRAY, V(DC.x, DC.y, FZ - 10), R(), (DR * 2, DR * 2, 20), True)     # Z 15..35
part(floor, 'TealRing', CYL, TEAL, V(DC.x, DC.y, FZ + 0.25), R(), (1700, 1700, 0.5), True, shadow=False)   # r 8.5 m
part(floor, 'Inner', CYL, GRAY, V(DC.x, DC.y, FZ + 0.75), R(), (1200, 1200, 0.5), True, shadow=False)     # r 6 m

pyl = actor('DT_Dome_Pylon', DC, True)
setup(pyl.static_mesh_component, True, None, None)
part(pyl, 'Base', CYL, WALNUT, V(DC.x, DC.y, FZ + 50), R(), (240, 240, 100), True)            # Z 35..135
part(pyl, 'Column', CYL, GRAY, V(DC.x, DC.y, FZ + 285), R(), (60, 60, 370), True)            # to Z 505
part(pyl, 'FlipBoard', CUBE, SLATE, V(DC.x, DC.y, FZ + 290), R(), (200, 200, 120), True)      # Z 265..385 (head height plus a bit)
part(pyl, 'Atom', SPH, ORANGE, V(DC.x, DC.y, FZ + 560), R(), (100, 100, 100), True)
log('pylon: base r 120 (Z 35-135), column to Z 505, flip board Z 265-385, atom Z 595')

# ---- 2. the gangway: barrel vault over the deck and the tube to the dome (Destination)
def arc(hw, hh, n=8):
    return [(hw * math.cos(math.pi * k / n), FZ + hh * math.sin(math.pi * k / n)) for k in range(n + 1)]
gw = actor('DT_Gangway_Glass', V(0, (VAULT_Y0 + VAULT_Y1) * 0.5, FZ), True)
setup(gw.static_mesh_component, True, None, None, shadow=False)
hoops_a = actor('DT_Gangway_Hoops', V(0, (VAULT_Y0 + VAULT_Y1) * 0.5, FZ), True)
setup(hoops_a.static_mesh_component, True, None, None, shadow=False)
hoop = ism(hoops_a, 'Hoops', GRAY, True)
GB, HB = gw.get_actor_location(), hoops_a.get_actor_location()
strips = 0
for seg, (y0, y1, hw, hh, hoop_ys) in enumerate(((VAULT_Y0, VAULT_Y1, VAULT_W, VAULT_H, (VAULT_Y0, 165.0, 465.0, VAULT_Y1)),
                                                  (VAULT_Y1, TUBE_END, TUBE_W, TUBE_H, (905.0, 1205.0, 1505.0, TUBE_END)))):
    pts = arc(hw, hh)
    for k in range(len(pts) - 1):
        (xa, za), (xb, zb) = pts[k], pts[k + 1]
        c = add_comp(gw, unreal.StaticMeshComponent, 'Strip_%d_%d' % (seg, k))
        setup(c, True, CUBE, GLASS, shadow=False, sort=1)
        tx = V(xb - xa, 0, zb - za)
        place(c, GB, V((xa + xb) * 0.5, (y0 + y1) * 0.5, (za + zb) * 0.5), ML.make_rot_from_xy(tx, V(0, 1, 0)),
              (tx.length(), y1 - y0, 2.0))
        strips += 1
        for hy in hoop_ys:
            beam(hoop, HB, V(xa, hy, za), V(xb, hy, zb), 16)
log('gangway: %d glass strips (vault Y %.0f..%.0f half width %.0f top Z %.0f; tube Y %.0f..%.0f top Z %.0f), %d hoop pieces' % (
    strips, VAULT_Y0, VAULT_Y1, VAULT_W, FZ + VAULT_H, VAULT_Y1, TUBE_END, FZ + TUBE_H, hoop.get_instance_count()))

# ---- 3. GATE 1 (Destination visual; the opening itself is the rail change below)
g1 = actor('DT_Gate1', V(0, RAIL_Y, FZ + 150), True)
setup(g1.static_mesh_component, True, None, None)
for nm, loc, size in (('PostL', V(-GATE_X - 15, RAIL_Y, FZ + 150), (30, 30, 300)), ('PostR', V(GATE_X + 15, RAIL_Y, FZ + 150), (30, 30, 300)),
                      ('Lintel', V(0, RAIL_Y, FZ + 320), (490, 30, 40))):
    part(g1, nm, CUBE, ORANGE, loc, R(), size, True)
lab = eas.spawn_actor_from_class(unreal.TextRenderActor, V(0, RAIL_Y - 17, FZ + 320), R(y=-90))
lab.set_actor_label('DT_Gate1_Label'); lab.tags = [unreal.Name(t) for t in DEST_TAGS]; lab.set_folder_path(DEST_DIR)
tr = lab.text_render
tr.set_mobility(unreal.ComponentMobility.MOVABLE)
tr.set_editor_property('text', 'GATE 1'); tr.set_editor_property('world_size', 30.0)
tr.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
tr.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
tr.set_editor_property('text_render_color', unreal.Color(r=255, g=255, b=255, a=255))
lab.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)

# ---- 4. the DOCK camera backboard: 2.4 m Panel Slate disc 1 m behind the standoff target (Destination, moves with the berth)
tgt = acts['DK_Depot_Berth'].static_mesh_component.get_socket_location('Target')
bb = actor('DT_Dock_Backboard', V(tgt.x, tgt.y + 100.0 + 2.5, tgt.z), True, R(r=90))
setup(bb.static_mesh_component, True, CYL, SLATE)
bb.set_actor_scale3d(V(2.4, 2.4, 0.05))
log('backboard: target socket (%.0f, %.1f, %.0f); disc front face Y %.1f, r 120' % (tgt.x, tgt.y, tgt.z, tgt.y + 100.0))

# ---- 5. Depot: walkable tube, rails, the far rail opening, collision proxies, the backdrop
tf = actor('DT_Tube_Floor', V(0, (RAIL_Y + DC.y - DR + 100) * 0.5, FZ - 10), False)
setup(tf.static_mesh_component, False, CUBE, TEAL, collide=True)
tf.set_actor_scale3d(V(4.0, (DC.y - DR + 100 - RAIL_Y) / 100.0, 0.2))          # X -200..200, Y 605..1800, Z 25..35
for nm, x in (('DT_Tube_RailL', -205.0), ('DT_Tube_RailR', 205.0)):
    r_ = actor(nm, V(x, (RAIL_Y + 5 + RAIL_END) * 0.5, FZ + 50), False)
    setup(r_.static_mesh_component, False, CUBE, ORANGE, collide=True)
    r_.set_actor_scale3d(V(0.1, (RAIL_END - RAIL_Y - 5) / 100.0, 1.0))
rf = acts['AR_Rail_Far']
rf.set_actor_location(V(-305.0, RAIL_Y, FZ + 50), False, False); rf.set_actor_scale3d(V(2.1, 0.1, 1.0))   # was X -410..410 (scale 8.2)
rr = actor('DT_Rail_Far_R', V(305.0, RAIL_Y, FZ + 50), False)
setup(rr.static_mesh_component, False, CUBE, ORANGE, collide=True)
rr.set_actor_scale3d(V(2.1, 0.1, 1.0))
moved = []
for nm, z in (('AR_Sign_Board', 455.0), ('AR_Sign_Title', 480.0), ('AR_Sign_Sub', 420.0)):   # +190 (were 265, 290, 230)
    a = acts.get(nm)
    if a:
        l = a.get_actor_location()
        a.set_actor_location(V(l.x, l.y, z), False, False)
        moved.append(nm)
log('far rail: AR_Rail_Far X -410..-200, DT_Rail_Far_R X 200..410; raised %s' % moved)

fc = actor('DT_Dome_FloorCollision', V(DC.x, DC.y, FZ - 10), False)
setup(fc.static_mesh_component, False, CYL, GRAY, collide=True, hidden=True)
fc.set_actor_scale3d(V(DR * 2 / 100.0, DR * 2 / 100.0, 0.2))
wc = actor('DT_Dome_WallCollision', DC, False)
setup(wc.static_mesh_component, False, None, None, hidden=True)
wall = ism(wc, 'Wall', GRAY, False, collide=True, hidden=True)
for i in range(1, 16):
    th = math.radians(GATE_TH + i * 22.5)
    rr_ = DR * math.cos(math.radians(11.25)) - 15
    loc = V(DC.x + rr_ * math.cos(th), DC.y + rr_ * math.sin(th), FZ + 150)
    inst(wall, DC, loc, R(y=GATE_TH + i * 22.5 + 90), (2 * DR * math.sin(math.radians(11.25)) + 20, 20, 300))
# the gate jambs: close the wall from the open pane's edges (X +-284, Y 1772) in to the tube rails (X +-205). Without
# them a crew member sliding along the wall stepped out past the rail ends and off the floor's edge (t1_cargo.sh, 20 Dec)
for sx in (-1.0, 1.0):
    inst(wall, DC, V(sx * 250.0, 1770.0, FZ + 150), R(), (110, 40, 300))
pc = actor('DT_Pylon_Collision', V(DC.x, DC.y, FZ + 150), False)
setup(pc.static_mesh_component, False, CYL, GRAY, collide=True, hidden=True)
pc.set_actor_scale3d(V(2.4, 2.4, 3.0))
earth = actor('DT_Depot_Earth', EARTH_LOC, False)
setup(earth.static_mesh_component, False, FP + 'Meshes/SM_Origin_Earth', unreal.load_asset(FP + 'Materials/MI_Planet_Earth'), shadow=False)
earth.set_actor_scale3d(V(EARTH_SCALE, EARTH_SCALE, EARTH_SCALE))
sf = acts['AR_Depot_Starfield']
sf.set_actor_location(V(0, 1000, 200), False, False); sf.set_actor_scale3d(V(500, 500, 500))
log('backdrop: Earth r %.0f m at %s (from GATE 1: %.0f m); AR_Depot_Starfield r 250 m at (0, 1000, 200)' % (
    10 * EARTH_SCALE, EARTH_LOC, (EARTH_LOC - V(0, RAIL_Y, 200)).length() / 100.0))

nb = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, V(0, 2675, 150), R())
nb.set_actor_label('DT_NavMeshBounds_Dome'); nb.set_folder_path('Nav')
nb.set_actor_scale3d(V(16.0, 21.25, 1.7))                                    # X +-1600, Y 550..4800, Z -20..320

# ---- report
for a in eas.get_all_level_actors():
    lb = a.get_actor_label()
    if lb.startswith('DT_') or lb in ('AR_Rail_Far', 'AR_Sign_Board', 'AR_Depot_Starfield'):
        o, e = a.get_actor_bounds(False)
        log('%s %s folder %s tags %s | ctr (%.0f, %.0f, %.0f) ext (%.0f, %.0f, %.0f)' % (lb, a.get_class().get_name(), a.get_folder_path(),
            [str(t) for t in a.tags], o.x, o.y, o.z, e.x, e.y, e.z))
w = unreal.EditorLevelLibrary.get_editor_world()
if SAVE:
    log('saved %s: %s' % (w.get_name(), les.save_current_level()))
out('\n'.join('T1 ' + s for s in L))
