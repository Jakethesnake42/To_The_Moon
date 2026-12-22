"""Dome terminal T2 + T3 integration (Docs/DomeTerminal_Plan.md): the art kit and the T3 actors in the open level
(Lvl_CargoRun or Lvl_PassengerRun). editor-operator. Run with bridge_runpy.sh in the editor, not in PIE, after
`import_to_unreal.py --set DomeTerminal`. Re-runnable: it first re-runs t1_place.py (SAVE off: the T1 gray box,
collision proxies and berth changes, rebuilt from scratch), deletes every DTK_* actor (refuses above 40), then swaps the
T1 visuals for the kit. Prints T2 lines. SAVE=False in a wrapper skips the save. Run `editor|RebuildNavigation` after.

What it does (pipeline-artist's placement notes in Art/FirstPlayable/README.md, "Dome terminal T2"):
- Deletes the T1 Destination visuals (DT_Dome_Glass/_Ribs/_Cupola/_Floor/_Pylon, DT_Gangway_Glass/_Hoops, DT_Gate1 +
  label, DT_Dock_Backboard) and hides the T1 tube floor and tube rail visuals (their collision stays: the kit tube draws
  its own floor and handrails).
- DTK_Dome (Destination, dome frame (0, 3200, 35) yaw -90, all NoCollision, Movable): SM_Dome_Floor (root), Glass
  (sort 0), Ribs, Cupola, Pane14, the egg chairs on Chair_1..10 (orange, teal alternating), the arch kit on the Arch_*
  sockets (arch + sign + panel on Concourse / Cargo / Lounge, only the sign on Gate), sputnik lamps on Lamp_1..10.
- DTK_Gangway (Destination, hull frame (0, -400, 35) yaw -90, NoCollision): SM_Gangway_Vault (root, sort 1), Tube
  (sort 1), Gate1, Dock_Backboard.
- DTK_Dome_Lights (Depot): 6 warm unshadowed point lights at the Light socket of lamps 1, 3, 5, 6, 8, 10.
- DTK_Dome_ChairCollision (Depot, hidden): the chairs' own UCX for crew and the NavMesh. The rest of the collision is
  T1's hidden proxies (floor, wall, jambs, pylon, tube floor and rails).
- DTK_FlipBoard (AFlipBoard, Depot, dome frame): BoardMesh = SM_Dome_InfoPylon set here (so the editor shows it; the
  board would load it at BeginPlay anyway), NoCollision (DT_Pylon_Collision blocks). It is the only pylon.
- DTK_HornSpeaker (ADomeHornSpeaker, Depot) at the pylon's Horn socket, bShowMesh off.
- DTK_Pt_* (APassengerAttractionPoint, Depot): a Bench (capacity 1, r 20) 1 m in front of each chair (Review 7: 1.2 m tried, no closer: the arrive tolerance is 50 cm round a spot spread 20 cm) facing the
  chair's way (the lounge benches' convention: the sitter's view); Telescope (2, r 60) at Look_Board and at Look_Pane14
  (the sockets' yaw faces the prop).
- DK_Depot_Station: mesh swapped to SM_Depot_FarModel (the saucer under the dome, one spire: the dome's), no shadow.
  Hiding it does not stick (ShipExteriorRoot re-shows Destination actors), so the mesh is swapped instead.
- Shadows off on the ribs, cupola, glass, lamps and the far model (the spire).
- AR_Sign_Board / _Title / _Sub moved aft of the vault's end wall (Y 645 / 639, board Z 400..530): T1's spot ran
  through the end hoop and sat on GATE 1's plate.
"""
import unreal, math, os

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
SAVE = globals().get('SAVE', True)
HERE = 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/'

# ---- 0. clear our own actors, rebuild T1 (no save)
mine = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith('DTK_')]
if len(mine) > 40:
    raise RuntimeError('T2 refuses: %d DTK_ actors to delete (expected about 18)' % len(mine))
for a in mine:
    eas.destroy_actor(a)
T1OUT = []
g1 = {'unreal': unreal, 'out': T1OUT.append, 'SAVE': False}
exec(compile(open(HERE + 't1_place.py').read(), HERE + 't1_place.py', 'exec'), g1)
L = ['deleted %d old DTK_ actors; T1 rebuilt (%d T1 lines)' % (len(mine), len(T1OUT[0].split('\n')) if T1OUT else 0)]
def log(s):
    L.append(s)

add_comp = g1['add_comp']
V, R = g1['V'], g1['R']
FP = '/Game/Art/FirstPlayable/Meshes/'
DEST_TAGS, DEPOT_TAGS = ['ShipExterior_Space', 'ShipExterior_Destination'], ['ShipExterior_Depot']
DEST_DIR, DEPOT_DIR = 'Exterior/Depot/Dome', 'Depot/Dome'
DC = V(0.0, 3200.0, 35.0)
HF = V(0.0, -400.0, 35.0)
YAW = R(y=-90.0)

def mesh(n):
    m = unreal.load_asset(FP + n)
    if m is None:
        raise RuntimeError('T2: %s not imported (run import_to_unreal.py --set DomeTerminal)' % n)
    return m

acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}

# ---- 1. drop the T1 visuals, hide the tube's gray box
gone = []
for n in ('DT_Dome_Glass', 'DT_Dome_Ribs', 'DT_Dome_Cupola', 'DT_Dome_Floor', 'DT_Dome_Pylon', 'DT_Gangway_Glass',
          'DT_Gangway_Hoops', 'DT_Gate1', 'DT_Gate1_Label', 'DT_Dock_Backboard'):
    if n in acts:
        eas.destroy_actor(acts.pop(n))
        gone.append(n)
for n in ('DT_Tube_Floor', 'DT_Tube_RailL', 'DT_Tube_RailR'):
    c = acts[n].static_mesh_component
    c.set_visibility(False)
    c.set_editor_property('cast_shadow', False)
log('T1 visuals deleted %d (%s); tube floor and rails hidden (collision kept)' % (len(gone), ', '.join(gone)))

def kit(c, m, dest=True, shadow=True, collide=False, hidden=False, sort=None):
    c.set_static_mesh(mesh(m) if isinstance(m, str) else m)
    c.set_mobility(unreal.ComponentMobility.MOVABLE if dest else unreal.ComponentMobility.STATIC)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('cast_shadow', shadow and not hidden)
    if not collide:
        c.set_editor_property('can_ever_affect_navigation', False)
    if hidden:
        c.set_visibility(False)
    if sort is not None:
        c.set_editor_property('translucency_sort_priority', sort)
    return c

def new_actor(label, loc, rot, dest, folder=None, cls=unreal.StaticMeshActor):
    a = eas.spawn_actor_from_class(cls, loc, rot)
    a.set_actor_label(label)
    a.tags = [unreal.Name(t) for t in (DEST_TAGS if dest else DEPOT_TAGS)]
    a.set_folder_path(folder or (DEST_DIR if dest else DEPOT_DIR))
    return a

def child(a, name, m, xf=None, **kw):
    """A kit mesh on actor a at world transform xf (default: the actor's own)."""
    c = add_comp(a, unreal.StaticMeshComponent, name)
    kit(c, m, **kw)
    if xf is not None:
        c.set_world_transform(xf, False, False)
    else:
        c.set_editor_property('relative_location', V(0, 0, 0))
        c.set_editor_property('relative_rotation', R())
    return c

def sock(c, s):
    if not c.does_socket_exist(s):
        raise RuntimeError('T2: socket %s missing on %s' % (s, c.static_mesh.get_name()))
    return c.get_socket_transform(s, unreal.RelativeTransformSpace.RTS_WORLD)

def at(xf, dx=0.0, dz=0.0):
    """World point dx along the transform's +X, dz up."""
    f = xf.rotation.get_axis_x()
    return V(xf.translation.x + f.x * dx, xf.translation.y + f.y * dx, xf.translation.z + dz)

# ---- 2. the dome (Destination)
dome = new_actor('DTK_Dome', DC, YAW, True)
floor = kit(dome.static_mesh_component, 'SM_Dome_Floor')
child(dome, 'Glass', 'SM_Dome_Glass', shadow=False, sort=0)
ribs = child(dome, 'Ribs', 'SM_Dome_Ribs', shadow=False)
child(dome, 'Cupola', 'SM_Dome_Cupola', shadow=False)
child(dome, 'Pane14', 'SM_Dome_Pane14')
chairs = []
for i in range(1, 11):
    xf = sock(floor, 'Chair_%d' % i)
    chairs.append(xf)
    child(dome, 'Chair_%d' % i, 'SM_Dome_EggChair_Orange' if i % 2 else 'SM_Dome_EggChair_Teal', xf)
ARCHES = (('Concourse', 'SM_Dome_Shutter_OpeningSoon'), ('Cargo', 'SM_Dome_Shutter_Customs'), ('Lounge', 'SM_Dome_ArchBack_Lounge'))
for nm, panel in ARCHES:
    xf = sock(floor, 'Arch_' + nm)
    child(dome, 'Arch_' + nm, 'SM_Dome_Arch', xf)
    child(dome, 'Sign_' + nm, 'SM_Dome_ArchSign_' + nm, xf)
    child(dome, 'Panel_' + nm, panel, xf)
child(dome, 'Sign_Gate', 'SM_Dome_ArchSign_Gate', sock(floor, 'Arch_Gate'))
lamps = []
for i in range(1, 11):
    xf = sock(ribs, 'Lamp_%d' % i)
    lc = child(dome, 'Lamp_%d' % i, 'SM_Dome_SputnikLamp', xf, shadow=False)
    lamps.append(sock(lc, 'Light').translation)
log('DTK_Dome: floor, glass (sort 0), ribs, cupola, pane14, 10 chairs, 3 arches + 4 signs + 3 panels, 10 lamps; %d components' % (
    len(dome.get_components_by_class(unreal.StaticMeshComponent))))

# ---- 3. the gangway (Destination, hull frame like DK_Depot_Berth)
gw = new_actor('DTK_Gangway', HF, YAW, True)
kit(gw.static_mesh_component, 'SM_Gangway_Vault', shadow=False, sort=1)
child(gw, 'Tube', 'SM_Gangway_Tube', shadow=False, sort=1)
child(gw, 'Gate1', 'SM_Gangway_Gate1')
child(gw, 'Backboard', 'SM_Dock_Backboard')
for c in gw.get_components_by_class(unreal.StaticMeshComponent):
    o, e, _r = unreal.SystemLibrary.get_component_bounds(c)
    log('  %s %s Y %.0f..%.0f X %.0f..%.0f Z %.0f..%.0f' % (c.get_name(), c.static_mesh.get_name(), o.y - e.y, o.y + e.y, o.x - e.x, o.x + e.x, o.z - e.z, o.z + e.z))

# ---- 4. lights (Depot: only while docked)
la = new_actor('DTK_Dome_Lights', DC, R(), False)
la.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
lit = []
for i in (1, 3, 5, 6, 8, 10):
    p = add_comp(la, unreal.PointLightComponent, 'Light_%d' % i)
    p.set_mobility(unreal.ComponentMobility.MOVABLE)
    p.set_world_location(lamps[i - 1], False, False)
    p.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS)
    p.set_editor_property('intensity', 150.0)
    p.set_editor_property('attenuation_radius', 900.0)
    p.set_editor_property('light_color', unreal.Color(r=255, g=179, b=92, a=255))
    p.set_editor_property('cast_shadows', False)
    lit.append(i)
log('DTK_Dome_Lights: lamps %s, 150 cd, r 900, (255,179,92), no shadows; light Z %.0f' % (lit, lamps[0].z))

# ---- 5. chair collision (Depot, hidden copies with the kit UCX)
cc = new_actor('DTK_Dome_ChairCollision', DC, YAW, False)
cc.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
for i, xf in enumerate(chairs, 1):
    child(cc, 'Chair_%d' % i, 'SM_Dome_EggChair_Orange', xf, dest=False, collide=True, hidden=True)

# ---- 6. T3 actors: the flip board (the pylon), the horn
fb = new_actor('DTK_FlipBoard', DC, YAW, False, cls=unreal.FlipBoard)
bm = fb.get_editor_property('board_mesh')
bm.set_static_mesh(mesh('SM_Dome_InfoPylon'))
bm.set_collision_profile_name('NoCollision')
bm.set_editor_property('can_ever_affect_navigation', False)
horn_at = sock(bm, 'Horn').translation
hs = new_actor('DTK_HornSpeaker', horn_at, YAW, False, cls=unreal.DomeHornSpeaker)
hs.set_editor_property('show_mesh', False)
log('DTK_FlipBoard at (%.0f, %.0f, %.0f) yaw -90, BoardMesh SM_Dome_InfoPylon (NoCollision), use kit %s; DTK_HornSpeaker at (%.0f, %.0f, %.0f) show mesh %s' % (
    DC.x, DC.y, DC.z, fb.get_editor_property('use_kit_pylon_mesh'), horn_at.x, horn_at.y, horn_at.z, hs.get_editor_property('show_mesh')))

# ---- 7. attraction points (Depot)
PT = unreal.PassengerAttractionType
def point(label, loc, yaw, typ, cap, rad):
    p = new_actor(label, V(loc.x, loc.y, DC.z), R(y=yaw), False, folder=DEPOT_DIR + '/Points', cls=unreal.PassengerAttractionPoint)
    p.set_editor_property('type', typ)
    p.set_editor_property('capacity', cap)
    p.set_editor_property('radius_cm', rad)
    return p
for i, xf in enumerate(chairs, 1):
    point('DTK_Pt_Chair_%d' % i, at(xf, 100.0), xf.rotation.rotator().yaw, PT.BENCH, 1, 20.0)
for nm, s in (('Board', 'Look_Board'), ('Pane14', 'Look_Pane14')):
    xf = sock(floor, s)
    p = point('DTK_Pt_' + nm, xf.translation, xf.rotation.rotator().yaw, PT.TELESCOPE, 2, 60.0)
    l = p.get_actor_location()
    log('DTK_Pt_%s at (%.0f, %.0f) yaw %.0f' % (nm, l.x, l.y, xf.rotation.rotator().yaw))
log('attraction points: 10 chairs (Bench 1, r 20, 1 m in front), board + pane14 (Telescope 2, r 60)')

# ---- 8. the far model: one building, one spire
st = acts['DK_Depot_Station']
sc = st.static_mesh_component
sc.set_static_mesh(mesh('SM_Depot_FarModel'))
sc.set_editor_property('override_materials', [])
sc.set_editor_property('cast_shadow', False)
o, e = st.get_actor_bounds(False)
log('DK_Depot_Station -> SM_Depot_FarModel, no shadow; bounds X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f' % (
    o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z))

# ---- 9. the depot sign: T1 left it at Y 609..615, Z 390..520, through the vault's end hoop (Y 590..620) and on GATE 1's
# plate (top Z 394). Aft of the end wall (absolute values): board Y 642..648, Z 400..530, over the tube's roof (Z 387);
# read through the end wall's glass from the deck
for lb, y, z in (('AR_Sign_Board', 645.0, 465.0), ('AR_Sign_Title', 639.0, 490.0), ('AR_Sign_Sub', 639.0, 430.0)):
    a = acts.get(lb)
    if a:
        l = a.get_actor_location()
        a.set_actor_location(V(l.x, y, z), False, False)
        o, e = a.get_actor_bounds(False)
        log('%s Y %.1f..%.1f Z %.0f..%.0f' % (lb, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z))
n = len([a for a in eas.get_all_level_actors() if a.get_actor_label().startswith('DTK_')])
w = unreal.EditorLevelLibrary.get_editor_world()
log('%d DTK_ actors in %s' % (n, w.get_name()))
if SAVE:
    log('saved %s: %s' % (w.get_name(), les.save_current_level()))
out('\n'.join('T2 ' + s for s in L))
