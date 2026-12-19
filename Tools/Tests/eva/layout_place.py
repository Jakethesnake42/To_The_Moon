# Ship layout rebuild (Docs/ShipLayout_Plan.md, Art/FirstPlayable/README.md "Ship layout" placement map,
# Docs/Art/ShipLayout_Brief.md section 13). Run in the editor on a ship level (Lvl_CargoRun, Lvl_PassengerRun):
#   Tools/Tests/bridge_runpy.sh Tools/Tests/eva/layout_place.py 300
# Idempotent: the shell (SL_*), the exterior meshes (EVA_* static mesh actors) and the rails (EVA_Rail_*) are deleted and
# placed again; the gameplay actors (airlock, controls, reels, D-rings, lockers, zones, console, seats, door) are found by
# label and moved, or spawned when missing. Retired pieces (old hold segments and bulkheads, side airlock room, blister,
# nose, nozzle, nose bulkhead) are deleted. Does not save.
# F6b: thruster pods are AEvaThrusterPod actors, the dish an AEvaAntennaMount, the tool board an AEvaToolBoard; every zone
# actor's OuterJob is snapped onto its exterior socket (DZ_ThrusterLeft / _Right / DZ_Antenna are AShipPartZoneActor).
# HF (hull frame, cm, +X nose, +Y starboard, floor = 0) -> world: (HF Y, -400 - HF X, HF Z + 35), yaw -90.
# Cabin refit C3 (Docs/ShipLayout_Plan.md section 19, 18 Dec): the cabin runs HF 1230..2000 (new windowless service bay
# 1900, SM_Ship_CabinSegment_Solid at 1800); bulkhead B, the cockpit and the nose cone are 200 further forward (NOSE_DX).
import csv, math
import unreal

ROOT = 'C:/Users/Mulli/Projects/To_the_Moon'
KIT = '/Game/Art/FirstPlayable/Meshes/'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
V = unreal.Vector
ML = unreal.MathLibrary
LOG = []


def R(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def TF(loc=(0, 0, 0), rot=None, scale=(1, 1, 1)):
    return unreal.Transform(V(*loc), rot or R(), V(*scale))


def compose(child, parent):
    return ML.compose_transforms(child, parent)


def rzx(z, x):
    return ML.make_rot_from_zx(V(*z), V(*x))


HF = TF((0, -400, 35), R(yaw=-90))
WC_DOOR_YAW = -80.0          # stage 8: AToiletCubicle DoorOpenYawDeg (the sign that swings the bifold into the aisle)
RACK_SPOT = (133, -950, 40)   # stage 8: PX_StowawayRackSpot: the nav point nearest the rack's back forward corner (agent radius)
RACK_CASE_YAW = 180.0        # stage 8: OpenCaseOffset yaw: 180, at 0 the open case lay X 133..213, through the rack's back wall (X 177)
NOSE_DX = 200.0   # cabin refit: everything from bulkhead B forward (the cone and cockpit meshes keep their old frame)


def at_hf(x, y, z, rot=None, scale=(1, 1, 1)):
    return compose(TF((x, y, z), rot, scale), HF)


def mesh(n):
    m = unreal.load_asset(KIT + n)
    if m is None:
        raise RuntimeError('missing mesh ' + n)
    return m


def sock(meshname, s):
    so = mesh(meshname).find_socket(s)
    if so is None:
        raise RuntimeError('no socket %s on %s' % (s, meshname))
    return TF((so.relative_location.x, so.relative_location.y, so.relative_location.z), so.relative_rotation)


def on(meshname, s, parent):
    return compose(sock(meshname, s), parent)


def acts():
    return {a.get_actor_label(): a for a in eas.get_all_level_actors()}


def finish(a, label, folder, world):
    a.set_actor_label(label)
    a.set_folder_path(folder)
    a.set_actor_transform(world, False, False)
    return a


def place_mesh(name, world, label, folder):
    a = eas.spawn_actor_from_object(mesh(name), world.translation, world.rotation.rotator())
    a.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    LOG.append('mesh %-30s %s' % (label, name))
    return finish(a, label, folder, world)


def get_or_spawn(cls, label, folder, world):
    a = acts().get(label)
    if a is None or not isinstance(a, cls):
        if a is not None:
            eas.destroy_actor(a)
        a = eas.spawn_actor_from_class(cls, world.translation, world.rotation.rotator())
        LOG.append('spawned %s (%s)' % (label, cls.__name__))
    else:
        LOG.append('moved   %s' % label)
    return finish(a, label, folder, world)


def move(label, world, folder=None):
    a = acts().get(label)
    if a is None:
        LOG.append('MISSING %s (not moved)' % label)
        return None
    a.set_actor_transform(world, False, False)
    if folder:
        a.set_folder_path(folder)
    LOG.append('moved   %s' % label)
    return a


# ---- 1. clear: my previous run, and the retired pieces
RETIRED = ('Hold_Segment_1', 'Hold_Segment_2', 'Hold_Segment_3', 'Hold_Bulkhead_Dock', 'FD_NoseBulkhead',
           'EVA_Airlock_Room')
gone = []
for l, a in acts().items():
    mine = l.startswith('SL_') or l.startswith('EVA_Rail_') or (l.startswith('EVA_') and isinstance(a, unreal.StaticMeshActor))
    if mine or l in RETIRED:
        gone.append(l)
if len(gone) > 60:
    raise RuntimeError('would delete %d actors: stop and report' % len(gone))
for l in gone:
    eas.destroy_actor(acts()[l])
LOG.append('deleted %d: %s' % (len(gone), ', '.join(sorted(gone))))

# ---- 2. the shell
for i, x in enumerate((0, 400, 800)):
    place_mesh('SM_Ship_HoldSegment', at_hf(x, 0, 0), 'SL_HoldSegment_%d' % (i + 1), 'Ship/Hold')
place_mesh('SM_Ship_AftBulkhead', TF((0, -415, 35), R(yaw=90)), 'SL_AftBulkhead', 'Ship/Hold')
bA = place_mesh('SM_Ship_BulkheadA', at_hf(1200, 0, 0), 'SL_BulkheadA', 'Ship/Cabin').get_actor_transform()
place_mesh('SM_Ship_CabinSegment', at_hf(1200, 0, 0), 'SL_CabinSegment', 'Ship/Cabin')
for i, x in enumerate((1400, 1600)):
    place_mesh('SM_Ship_CabinSegment_Twin', at_hf(x, 0, 0), 'SL_CabinTwin_%d' % (i + 1), 'Ship/Cabin')
place_mesh('SM_Ship_CabinSegment_Solid', at_hf(1800, 0, 0), 'SL_CabinSolid', 'Ship/Cabin')   # refit: bay 1900, the service bay
bB = place_mesh('SM_Ship_BulkheadB', at_hf(1800 + NOSE_DX, 0, 0), 'SL_BulkheadB', 'Ship/Cabin').get_actor_transform()
place_mesh('SM_Cabin_CeilingHatch', at_hf(1500, 0, 342, R(roll=180)), 'SL_CeilingHatch', 'Ship/Cabin')
shell_a = place_mesh('SM_Ship_CockpitShell', at_hf(1815 + NOSE_DX, 0, 0), 'SL_CockpitShell', 'Ship/Cockpit')
# Cockpit door sill (Jake, 18 Dec): the cabin floor ends at HF 1800, the cockpit shell's at 1815 and bulkhead B's doorway
# has no floor, so a 15 cm slot showed through to space. A 16 cm slice of the cabin segment (same palette floor, strip and
# teal edges; its walls and ceiling sit inside bulkhead B, its skin under EVA_ShipExt_Hull) fills HF 1799.5-1815.5, 1 mm low
# so it never z-fights the floors it overlaps.
place_mesh('SM_Ship_CabinSegment_Twin', at_hf(1799.5 + NOSE_DX, 0, -0.1, None, (0.08, 1, 1)), 'SL_CockpitDoorSill', 'Ship/Cabin')
shell = shell_a.get_actor_transform()
mount_a = place_mesh('SM_HullBoard_RoofMount', on('SM_Ship_CockpitShell', 'BoardMount', shell), 'SL_BoardRoofMount', 'Ship/Cockpit')
glass = on('SM_Ship_CockpitShell', 'Glass', shell)
console_w = on('SM_Ship_CockpitShell', 'Console', shell)

# ---- 3. the exterior (EVA_ labels: eva_reach.py reads them)
for n in ('SM_ShipExt_Hull', 'SM_ShipExt_Wing', 'SM_ShipExt_RearDoorRing'):
    place_mesh(n, HF, 'EVA_' + n[3:], 'Exterior')
CONE = at_hf(NOSE_DX, 0, 0)   # refit: the cone actor 200 forward; its socket children (5 NOSE, job point, plate seat) follow
place_mesh('SM_ShipExt_NoseCone', CONE, 'EVA_ShipExt_NoseCone', 'Exterior')
# refit: a Gibby roundel on each flank of the windowless bay 1900 (SL_: not an EVA_ reach obstacle; no collision)
for sk_ in ('Roundel_Port', 'Roundel_Stbd'):
    place_mesh('SM_ShipExt_Roundel', on('SM_ShipExt_Hull', sk_, HF), 'SL_' + sk_, 'Exterior')
ring = acts()['EVA_ShipExt_RearDoorRing']
place_mesh('SM_ShipExt_Fin', at_hf(0, 0, 10), 'EVA_ShipExt_Fin', 'Exterior')
mast_a = place_mesh('SM_ShipExt_AntennaMast', at_hf(450, 0, 370), 'EVA_ShipExt_AntennaMast', 'Exterior')
mast = mast_a.get_actor_transform()
# F6b: the dish is AEvaAntennaMount's (it spawns the replicated dish on the mast's DishSeat, torn off on a 3 m cable when the
# Antenna zone is Broken); no static dish any more
mount = get_or_spawn(unreal.EvaAntennaMount, 'EVA_AntennaMount', 'Exterior', mast)
mount.set_editor_property('mast_actor', mast_a)
for c in mount.get_components_by_class(unreal.HoseTetherComponent):
    c.set_editor_property('hose_mesh', mesh('SM_Antenna_CableSegment'))   # 1 m along +X, pivot at the start, 2.6 cm thick
    c.set_editor_property('hose_mesh_length_cm', 100.0)
    c.set_editor_property('hose_mesh_thickness_cm', 2.6)
    c.set_editor_property('hose_thickness_cm', 2.6)
mount.set_actor_transform(mast, False, False)
place_mesh('SM_ShipExt_PillboxCap', at_hf(1500, 0, 370), 'EVA_ShipExt_PillboxCap', 'Exterior')
# F6b: one AEvaThrusterPod a side (root, bendable tip and letter) instead of the three static meshes
pods = {}
for side, letter, y, sy, zone in (('Port', 'P', -310, 1, unreal.ShipDamageZone.THRUSTER_LEFT),
                                  ('Starboard', 'S', 310, -1, unreal.ShipDamageZone.THRUSTER_RIGHT)):
    root = at_hf(183, y, 66.5, None, (1, sy, 1))   # README placement fix: world (-+310, -583, 101.5), pod X -2..238
    pod = get_or_spawn(unreal.EvaThrusterPod, 'EVA_Pod_' + side, 'Exterior', root)
    pod.set_editor_property('zone', zone)
    pod.set_editor_property('mirror_letter', sy < 0)
    pod.set_editor_property('letter_mesh', mesh('SM_ThrusterPod_Letter_' + letter))
    # The class default (0,1,0) bends the tip UP (tip bounds centre +28 cm in PIE, 17 Dec); (0,-1,0) droops it down
    # (-23 cm), as the header says. Both pods: the starboard pod's scale Y -1 mirrors it the same way.
    pod.set_editor_property('bend_axis', unreal.Vector(0, -1, 0))
    pod.set_actor_transform(root, False, False)
    pods[side] = pod
for k in ('CabinPort', 'CabinStarboard', 'Hold'):
    w = on('SM_ShipExt_Hull', 'Zone_%s_Out' % k, HF)
    a = place_mesh('SM_ZoneOut_Plate_Intact', w, 'EVA_ZonePlate_' + k, 'Exterior')
    LOG.append('   %s plate +Z %s' % (k, a.get_actor_up_vector()))
place_mesh('SM_ZoneOut_Plate_Intact_Flat', at_hf(-10, 158, 120, rzx((-1, 0, 0), (0, 0, 1))), 'EVA_ZonePlate_EngineBay', 'Exterior')

# F6d: the four hull cameras (Hull-O-Vision channels). Each is spawned on its socket and then snaps itself (Snap To Hull,
# again at BeginPlay): 1 DOOR on the boom at the fin's trailing edge, 2 TAIL at the fin tip, 3 PORT / 4 STBD at the wing
# tips. HC_AIM is the per-channel aim tweak on top of the socket (AHullCamMount::AimOffset; pitch, yaw, roll), tuned by
# editor-operator from feed shots (Tools/Tests/eva/f6d_feeds.py).
HC_AIM = {1: (8, 0, 0), 2: (0, 0, 0), 3: (0, 0, 0), 4: (0, 5, 0)}   # 1 DOOR up 8: the door in the lower middle third; 4 STBD 5 deg less inboard (18 Dec)
fin_w = at_hf(0, 0, 10)
HC = ((1, 'DOOR', unreal.HullCamChannel.DOOR, on('SM_ShipExt_Fin', 'HullCamBoom', fin_w)),
      (2, 'TAIL', unreal.HullCamChannel.TAIL, on('SM_ShipExt_Fin', 'HullCam_Tail', fin_w)),
      (3, 'PORT', unreal.HullCamChannel.PORT, on('SM_ShipExt_Wing', 'HullCam_Port', HF)),
      (4, 'STBD', unreal.HullCamChannel.STBD, on('SM_ShipExt_Wing', 'HullCam_Stbd', HF)))
for n, name, ch, w in HC:
    cam = get_or_spawn(unreal.HullCamMount, 'HC_Cam_%d_%s' % (n, name), 'Exterior', w)
    cam.set_editor_property('channel', ch)
    cam.set_editor_property('aim_offset', R(*HC_AIM[n]))
    cam.call_method('SnapToHull')
    LOG.append('   HC_Cam_%d_%s (SnapToHull) -> %s aim %s' % (n, name, cam.get_actor_location(), HC_AIM[n]))

# ---- 4. the cockpit
console = move('FD_Console', console_w, 'Ship/Cockpit')
move('FD_WindshieldGlass', glass, 'Ship/Cockpit')
ret = move('FD_DockReticle', glass, 'Ship/Cockpit')
if ret:
    ret.set_actor_hidden_in_game(True)
    ret.set_is_temporarily_hidden_in_editor(False)
copilot = get_or_spawn(unreal.CopilotSeat, 'FD_CopilotSeat', 'Ship/Cockpit', on('SM_FlightDeck_Console', 'CopilotSeat', console_w))
console.set_editor_property('linked_copilot_seat', copilot)
console.call_method('SnapLinkedActors')
move('PF_LaunchKey', on('SM_FlightDeck_Console', 'LaunchKey', console_w), 'Preflight')
move('PF_GyroToggle', on('SM_FlightDeck_Console', 'GyroToggle', console_w), 'Preflight')
move('PF_Check_Gyro', compose(TF((-41.2, -106, 40), R(pitch=-90, yaw=180)), console_w), 'Preflight')
lamp = get_or_spawn(unreal.EvaCrewOutsideLamp, 'EVA_CrewOutsideLamp', 'Airlock', TF((0, -2500 - NOSE_DX, 150)))
if lamp:
    lamp.call_method('SnapToConsole')
    LOG.append('moved   EVA_CrewOutsideLamp (SnapToConsole) -> %s' % lamp.get_actor_location())
# F6d: the Hull-O-Vision monitor and its channel knob snap to the console's HullCamMonitor / HullCamSelector sockets
# (SnapToConsole; they re-snap at BeginPlay too). The aim tweaks and the knob's detent direction are set further down.
for cls, label in ((unreal.HullCamMonitor, 'FD_HullCamMonitor'), (unreal.HullCamSelector, 'FD_HullCamSelector')):
    a = get_or_spawn(cls, label, 'Ship/Cockpit', compose(TF((-40, 140, 60)), console_w))
    a.call_method('SnapToConsole')
    LOG.append('   %s (SnapToConsole) -> %s' % (label, a.get_actor_location()))
# The PA horn (Jake, 18 Dec: it floated 44 cm off the curved cockpit wall at its pre-redesign spot): its backplate (mesh
# +X out of the plate) goes flush on the shell's starboard wall at world y -2330, z 230, the horn along the wall's normal
# into the room. The wall is found by a trace against SL_CockpitShell; the fallback is the measured hit (194.5 cm, normal
# (-0.98, 0, -0.2)).
def wall_mount(start, end, actor, fallback):
    h = unreal.SystemLibrary.line_trace_single(actor.get_world(), V(*start), V(*end), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                               True, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else (False,)
    if t[0] and t[9] and (t[9] == actor or t[9].get_owner() == actor):   # t[9] is the hit actor
        p, n = t[4], t[7]
    else:
        p, n = V(*fallback[0]), V(*fallback[1])
        LOG.append('wall_mount: no hit on %s, fallback' % actor.get_actor_label())
    n = n.normal()
    return TF((p.x + n.x * 0.3, p.y + n.y * 0.3, p.z + n.z * 0.3), ML.make_rot_from_xz(n, V(0, 0, 1)))
move('FD_Klaxon', wall_mount((0, -2330 - NOSE_DX, 230), (400, -2330 - NOSE_DX, 230), shell_a, ((194.5, -2330 - NOSE_DX, 230), (-0.98, 0, -0.2))), 'Ship/Cockpit')
pp = move('FD_CockpitExposure', TF((0, -2445 - NOSE_DX, 205), None, (2.0, 2.35, 1.7)), 'Ship/Cockpit')
nose = acts().get('DZ_Nose')
if nose:
    nose.set_editor_property('mount_actor', shell_a)
    nose.set_editor_property('mount_socket', 'Glass')
    nose.call_method('SnapToMount')
    LOG.append('moved   DZ_Nose (SnapToMount Glass) -> %s' % nose.get_actor_location())
board = acts().get('DZ_HullBoard')
if board:
    board.set_editor_property('mount_actor', mount_a)
    board.call_method('SnapToMount')
    LOG.append('moved   DZ_HullBoard (SnapToMount) -> %s' % board.get_actor_location())

# ---- 5. bulkhead B: cockpit door, FORE extinguisher, crew quarters
get_or_spawn(unreal.CockpitDoor, 'FD_CockpitDoor', 'Ship/Cabin', on('SM_Ship_BulkheadB', 'DoorLeaf', bB))
move('F5_Ext_AFT', TF((200, -565, 35), R(yaw=-90)), 'Ship/Hold')            # starboard bay 100 (the port side is the EVA wall)
move('F5_Ext_FWD', compose(TF((0, -120, 0), R(yaw=-90)), bB), 'Ship/Cabin')     # floor below Fore_Extinguisher, -Y into the cabin
cq = on('SM_Ship_BulkheadB', 'CrewQuarters', bB)
move('PF_CrewQuarters', TF((cq.translation.x, cq.translation.y, 135), R(yaw=90)), 'Preflight')

# ---- 6. cabin walls: repair locker, suit locker, damage zones
# refit (plan 19.3): the port wall of the windowless bay 1900, world (-200, -2300, 35) yaw 90, facing the cabin; the
# welder and the SHIP POWER outlet on its aft end
move('F5_RepairLocker', at_hf(1900, -200, 0, R(yaw=180)), 'Ship/Cabin')
for label, x, y, yaw in (('DZ_Hold', 1100, -200, 180), ('DZ_CabinPort', 1500, -200, 180), ('DZ_CabinStarboard', 1700, 200, 0)):
    move(label, at_hf(x, y, 10, R(yaw=yaw)), 'Ship/Zones')
# F6b: the zone actors with no inside art (thrusters, antenna), then every zone's outside job point on its exterior socket
for label, zone, at in (('DZ_ThrusterLeft', unreal.ShipDamageZone.THRUSTER_LEFT, pods['Port'].get_actor_location()),
                        ('DZ_ThrusterRight', unreal.ShipDamageZone.THRUSTER_RIGHT, pods['Starboard'].get_actor_location()),
                        ('DZ_Antenna', unreal.ShipDamageZone.ANTENNA, mast.translation)):
    pz = get_or_spawn(unreal.ShipPartZoneActor, label, 'Ship/Zones', TF((at.x, at.y, at.z)))
    pz.set_editor_property('zone', zone)
ex = acts()
JOBS = (   # zone actor, mount actor, socket, socket +Z out of the hull (else +X)
    ('DZ_CabinPort', 'EVA_ShipExt_Hull', 'Zone_CabinPort_Out', True),
    ('DZ_CabinStarboard', 'EVA_ShipExt_Hull', 'Zone_CabinStarboard_Out', True),
    ('DZ_Hold', 'EVA_ShipExt_Hull', 'Zone_Hold_Out', True),
    ('DZ_EngineBay', 'EVA_ZonePlate_EngineBay', 'JobPoint', True),   # the hull has no Zone_EngineBay_Out: the aft plate's JobPoint
    ('DZ_Nose', 'EVA_ShipExt_NoseCone', 'JobPoint', True),
    ('DZ_ThrusterLeft', 'EVA_Pod_Port', 'JobPoint', False),          # on the tip's inboard side, +X out of the pod
    ('DZ_ThrusterRight', 'EVA_Pod_Starboard', 'JobPoint', False),
    ('DZ_Antenna', 'EVA_ShipExt_AntennaMast', 'DishSeat', True),
)
for zl, ml, so, zout in JOBS:
    z, m = ex.get(zl), ex.get(ml)
    if z is None or m is None:
        LOG.append('MISSING outer job %s on %s' % (zl, ml))
        continue
    z.set_editor_property('outer_job_mount_actor', m)
    z.set_editor_property('outer_job_mount_socket', so)
    z.set_editor_property('outer_job_socket_z_out', zout)
    if zl == 'DZ_Nose':
        # The windshield junk sits 108 cm either side of the cone's JobPoint (tray X -58, tape 6, foil 50): with the
        # default 60 cm half-width the Use trace never reaches the tray. The box's Y runs along the glass (world X).
        z.set_editor_property('outer_use_extent', unreal.Vector(30, 125, 60))
    z.call_method('SnapOuterJobToMount')
    oj = z.get_editor_property('outer_job')
    LOG.append('   %s outer job on %s.%s at %s +X %s' % (zl, ml, so, oj.get_world_location(), oj.get_forward_vector()))
hz = acts().get('DZ_Hold')
if hz:   # the popped tie-down on the port tie-down at world (-80, -1250, 35)
    hz.set_editor_property('tie_down_relative', ML.make_relative_transform(TF((-80, -1250, 35), R(yaw=90)), hz.get_actor_transform()))
    LOG.append('   DZ_Hold tie-down relative %s' % hz.get_editor_property('tie_down_relative').translation)

# ---- 7. the airlock (the hold is the airlock; bulkhead A's inner door)
frame = on('SM_Ship_BulkheadA', 'InnerDoor', bA)
art_rel = TF((-150, -20, 0), R(yaw=90))
airlock = get_or_spawn(unreal.EvaAirlock, 'EVA_Airlock', 'Airlock', compose(ML.invert_transform(art_rel), frame))
door = acts()['PF_HoldDoor']
airlock.set_editor_property('outer_door', door)
airlock.set_editor_property('rear_door_ring', ring)
airlock.set_actor_transform(airlock.get_actor_transform(), False, False)
LOG.append('   EVA_Airlock at %s yaw %.1f, +X %s' % (airlock.get_actor_location(), airlock.get_actor_rotation().yaw, airlock.get_actor_forward_vector()))
down = (0, 0, -1)
fz = frame.rotation.rotator()
ctl = {}
for label, role, sp in (('EVA_Wheel_Hold', unreal.EvaAirlockControlRole.INNER_WHEEL, 'UsePoint_Hold'),
                        ('EVA_Wheel_Room', unreal.EvaAirlockControlRole.INNER_WHEEL, 'UsePoint_Room')):
    s = sock('SM_Airlock_InnerDoor_Frame', sp)
    zl = (0, 1, 0) if sp.endswith('Hold') else (0, -1, 0)
    w = compose(TF((s.translation.x, s.translation.y, s.translation.z), rzx(zl, down)), frame)
    ctl[label] = (get_or_spawn(unreal.EvaAirlockControl, label, 'Airlock', w), role)
# CYCLE: the hold one on the port wall by the rear door (HF X 40, aft of the bay-100 porthole, 133 up), the twin on bulkhead A's CyclePanel socket
ctl['EVA_CyclePanel_Hold'] = (get_or_spawn(unreal.EvaAirlockControl, 'EVA_CyclePanel_Hold', 'Airlock',
                                           TF((-200, -440, 168), rzx((1, 0, 0), down))), unreal.EvaAirlockControlRole.CYCLE_PANEL)
cp = on('SM_Ship_BulkheadA', 'CyclePanel', bA)
cf = cp.rotation.rotator().get_forward_vector()
ctl['EVA_CyclePanel_Room'] = (get_or_spawn(unreal.EvaAirlockControl, 'EVA_CyclePanel_Room', 'Airlock',
                                           TF((cp.translation.x, cp.translation.y, cp.translation.z), rzx((cf.x, cf.y, cf.z), down))),
                              unreal.EvaAirlockControlRole.CYCLE_PANEL)
for label, (a, role) in ctl.items():
    a.set_editor_property('control_role', role)
    a.set_editor_property('airlock', airlock)
    a.set_actor_transform(a.get_actor_transform(), False, False)
get_or_spawn(unreal.EvaHullPlateRack, 'EVA_HullPlateRack', 'Airlock', TF((-200, -600, 35), R(yaw=0)))
# F6b: the outside tool board, port wall between the bay-300 and bay-500 portholes (the flat wall there is Y -742..-863, the
# rings Z 110-180), on the segment joint rib (X -188): pivot = bottom centre, +X into the hold, bottom 70 cm off the floor.
# Y -801: a straight-on shot showed the 120.4 cm board 2.2 cm clear of the bay-300 ring and 0.6 cm into the bay-500 ring
# at -802.5; -801 leaves about 0.8 cm each side (all the room there is; a visible gap needs a narrower board)
get_or_spawn(unreal.EvaToolBoard, 'EVA_ToolBoard', 'Airlock', TF((-187, -801.0, 105), R(yaw=0)))
# refit (plan 19, calls after C1): 5 cm forward, HF 1330, so reel 1's crank clears the locker by 4.5 cm
locker = get_or_spawn(unreal.EvaSuitLocker, 'EVA_SuitLocker', 'Airlock', at_hf(1330, -200, 0, R(yaw=90)))   # world yaw 0, +X out of the port wall
# F6d: the suit colour board (pivot on the wall, +X out, 50 x 36 cm about the pivot). Round 4 (Jake, 18 Dec 2026): on the
# cabin port wall above EVA_SuitLocker (was on the hold side of bulkhead A), at locker-local (2, 0, 172): world about
# (-198, -1730, 207). The wall there leans in 7.5 deg (traced normal (0.99, 0, -0.13)), so the board is mounted flush on
# the traced wall rather than at the locker's upright rotation (upright, its top would sit 4.5 cm inside the wall). Its
# bottom edge (about Z 187) is 10 cm over the cabinet's top by the wall (Z 174-177 at Y -1755..-1705) and 16 cm over the
# locker's Use box (Z 171), so the two prompts never fight. Wall clear: no porthole ring or rib between Y -1760 and -1700.
lt = locker.get_actor_transform()
bp = ML.transform_location(lt, V(2, 0, 172))
bo = ML.transform_location(lt, V(-400, 0, 172))
cab = acts().get('SL_CabinSegment')
old_board = acts().get('EVA_SuitColourBoard')
if old_board:   # out of the trace's way on a re-run (the trace must hit the cabin wall, not the board itself)
    old_board.set_actor_location(V(0, 0, -5000), False, False)
get_or_spawn(unreal.EvaSuitColourBoard, 'EVA_SuitColourBoard', 'Airlock',
             wall_mount((bp.x + 198, bp.y, bp.z), (bo.x, bo.y, bo.z), cab, ((bp.x, bp.y, bp.z), (1, 0, 0))))
for n, x, yaw in ((1, -88, 0), (2, 88, 180)):
    clip = get_or_spawn(unreal.EvaTetherClipPoint, 'EVA_DRing_%d' % n, 'Airlock', TF((x, -430, 170), R(yaw=yaw)))
    mw = on('SM_Ship_BulkheadA', 'Reel_%d' % n, bA)
    place_mesh('SM_TetherReel_WallMount', mw, 'SL_ReelMount_%d' % n, 'Airlock')
    reel = get_or_spawn(unreal.EvaTetherReel, 'EVA_Reel_%d' % n, 'Airlock', on('SM_TetherReel_WallMount', 'Reel', mw))
    reel.set_editor_property('reel_number', n)
    reel.set_editor_property('mount_locker', None)
    reel.set_editor_property('clip_point', clip)
    # refit (plan 19.4): both reels in the Fore pose, dial tilted to the cabin (reel 1's class default is the mirrored Aft body)
    reel.set_editor_property('body_aft_mesh_asset', mesh('SM_TetherReel_Body'))
    clip.set_editor_property('reel', reel)
    reel.set_actor_transform(reel.get_actor_transform(), False, False)

# ---- 7b. the fuel port (FUEL HOSE check), 18 Dec. The dock's chrome docking ring (Dock_Platform mesh) stands 10 cm
# proud of the aft face with its tube at |X| 104..152 from Z 100 to 300, and hid the port at X 120 behind it. Starboard
# of the ring the aft face (X 152..212) is all EVA_ZonePlate_EngineBay (X 107..209, Z 94..216, the engine bay outside
# job at (158, Z 155)), so the port goes on the port side of the ring instead: the flat aft face X -216..-153, centred
# X -184, Z 185 (1.5 m above the deck), 1 cm clear of the ring tube and 2 cm of the hull edge, nearer the depot pump
# (port side of the dock). It covers the NOW WITH AIRLOCK starburst on the RearDoorRing mesh. No room for the check
# button beside it, so the button goes right under it (Z 132). Port: X out of the hull (yaw 90), the 13 cm base from Y
# -400 to -387. Button: its Z out of the hull (pitch -90, yaw 90), the base on the hull face (Y -390). The home nozzle
# sits plugged in on NozzleSocket (port X+60, Z-11), as MissionStart puts it.
FP_X, FP_Z = -184.0, 185.0
move('PF_FuelPort', TF((FP_X, -400.0, FP_Z), R(yaw=90)))
move('PF_Check_Hose', TF((FP_X, -390.0, 132.0), R(pitch=-90, yaw=90)))
move('PF_FuelNozzle', TF((FP_X, -340.0, FP_Z - 11.0), R(yaw=-90)))

# ---- 8. volumes and roots
iv = acts().get('PF_ShipInteriorVolume')
if iv:
    iv.set_actor_transform(TF((0, -1650, 200), R(yaw=90)), False, False)   # top Z 365, under the 372-385 ceiling: the
    # loose body guard's 'cabin floor' rescue traces down from the top, and from above the ceiling it lands on the roof
    for c in iv.get_components_by_class(unreal.BoxComponent):
        c.set_box_extent(V(1250, 215, 165))
    LOG.append('   PF_ShipInteriorVolume (0,-1650,200) extent (1250,215,165): world Y -400..-2900')
move('NAV_ExteriorRoot', at_hf(1500, 0, 185), None)   # HF (1500, 0, 185), X arrow to the nose
ev = acts().get('PF_ShipExteriorVolume')
if ev:
    ev.set_editor_property('door', door)
    LOG.append('   PF_ShipExteriorVolume +X %s door %s' % (ev.get_actor_forward_vector(), door.get_actor_label()))

# refit: the galley, starboard bay 1900 aft half. Both levels (the same ship; the cargo level had none until round 2)
fz = get_or_spawn(unreal.GibbyFizzDispenser, 'PX_GibbyFizz', 'Ship/Cabin', TF((165, -2245, 35), R(yaw=180)))
fz.modify()
if not fz.get_editor_property('cup_class'):
    fz.set_editor_property('cup_class', unreal.BlueprintEditorLibrary.generated_class(unreal.load_asset('/Game/Passengers/BP_PaperCup')))
fzb = fz.get_editor_property('body_mesh')
if not fzb.static_mesh:
    fzb.set_static_mesh(mesh('SM_Galley_FizzDispenser'))

# ---- 8b. passenger level only (Docs/ShipLayout_Plan.md section 1 "Cabin", section 17): the cabin props
if 'PX_Seat_1A' in acts():
    # seat rows at bay centre +-50 (HF 1550 / 1650 / 1750), x +-100. The 2.06 x 1.56 m luggage rack does not fit on the
    # cabin's port wall forward of the EVA corner (section 17) beside the port seats: it closes the aisle (NavMesh check).
    # Its home is the hold (ShipLayout_Plan section 18): starboard wall, centred on the HF 500 porthole so its posts sit on
    # the HF 400/600 ribs (ribs reach x 181 at the frame top, so x 102 is as near the wall as it goes). The forward end
    # (HF 950-1150) is the cart bay and the Cart check button. It cannot clear the x 80 tie-down rail (wall to rail is
    # 120 cm, the rack is 156 deep), so it stands 3.5 cm up and its floor plate bridges the 3 cm rail.
    # refit (plan 19.2): 150 cm pitch, rows at HF 1450 / 1600 / 1750, x +-110 (86 cm aisle); stand points on the aisle
    # centre line 25 cm nose-ward of the seat: A (port) seats (25, +110, 0), B seats (25, -110, 0) (seat local, yaw -90)
    for label, x, hx in (('PX_Seat_1A', -110, 1450), ('PX_Seat_1B', 110, 1450), ('PX_Seat_2A', -110, 1600),
                         ('PX_Seat_2B', 110, 1600), ('PX_Seat_3A', -110, 1750), ('PX_Seat_3B', 110, 1750)):
        st = move(label, TF((x, -400 - hx, 35), R(yaw=-90)), 'Ship/Cabin/Seats')
        if st:
            st.modify()
            st.set_editor_property('stand_offset', V(25, 110 if x < 0 else -110, 0))
            sw_ = compose(TF((25, 110 if x < 0 else -110, 0)), st.get_actor_transform()).translation
            LOG.append('   %s stand point world (%.0f, %.0f)' % (label, sw_.x, sw_.y))
    for label in ('PX_LuggageRack_Floor', 'PX_LuggageRack_Frame'):
        move(label, TF((102, -900, 38.5), R(yaw=90)), 'Ship/Hold')
    move('PX_LuggageRack_Hold', TF((102, -900, 139.5)), 'Ship/Hold')
    rh = acts().get('PX_LuggageRack_Hold')
    if rh:   # HoldVolume bLuggageRack (section 18): bags on the rack are secured; the main hold volume stays off
        rh.modify()
        rh.set_editor_property('luggage_rack', True)
        o, e = rh.get_actor_bounds(False)
        LOG.append('   PX_LuggageRack_Hold luggage_rack %s box (%.0f,%.0f,%.0f) +- (%.0f,%.0f,%.0f)' % (rh.get_editor_property('luggage_rack'), o.x, o.y, o.z, e.x, e.y, e.z))
    # Stage 8: the stowaway's rack hiding spot (AStowawayRackSpot): the rack floor (Z 40) at its back forward corner, +X
    # toward the aisle (world -X), on the NavMesh (the nav edge is 15 cm in from the corner); the stowaway's 34 cm capsule
    # is 10 cm clear of the frame's back (X 177) and 16 cm clear of its forward end (Y -1000).
    # Inside EVA_Airlock's RoomBox (X +-200, Y -1600..-413), so an EVA CYCLE out sees it.
    rs = get_or_spawn(unreal.StowawayRackSpot, 'PX_StowawayRackSpot', 'Ship/Hold', TF(RACK_SPOT, R(yaw=180)))
    rs.set_editor_property('open_case_offset', TF((0, 0, 0), R(yaw=RACK_CASE_YAW)))
    rs.set_actor_transform(TF(RACK_SPOT, R(yaw=180)), False, False)
    move('PX_Dawdle_Porthole', TF((130, -1765, 125)), 'Ship/Cabin')             # starboard bay 1300 porthole
    move('PX_Dawdle_CockpitDoor', TF((-50, -2165 - NOSE_DX, 125)), 'Ship/Cabin')          # at the cockpit door, cabin side
    move('PX_CockpitPoint', TF((0, -2154 - NOSE_DX, 125), R(yaw=90)), 'Ship/Cabin')       # 45 cm aft of the cockpit door, as built
    move('PX_SeatBeltSign', TF((0, -2170 - NOSE_DX, 300)), 'Ship/Cabin')
    move('PX_SeatBeltSwitch', on('SM_FlightDeck_Console', 'SeatBeltPlate', console_w), 'Ship/Cockpit')
    # refit: the port wall there is the repair board now; on bulkhead B's cabin face above the FORE extinguisher, facing aft
    move('PF_Check_SeatBelts', TF((-110, -2385, 150), R(pitch=-90, yaw=90)), 'Ship/Cabin')
    nb = acts().get('PX_NavMeshBounds')
    if nb:
        sc = nb.get_actor_scale3d()
        o, e = nb.get_actor_bounds(False)
        nb.set_actor_location(V(0, -960, 150), False, False)          # refit: to Y -2450 (bulkhead B)
        nb.set_actor_scale3d(V(sc.x, sc.y * 1490.0 / e.y, sc.z))
        o, e = nb.get_actor_bounds(False)
        LOG.append('   PX_NavMeshBounds Y %.0f..%.0f' % (o.y - e.y, o.y + e.y))

# ---- 9. rails from ShipLayout_Rails.csv (11 runs), fittings from build_ship.py sl_rails()
RUNS = {}
for row in csv.DictReader(open(ROOT + '/Art/FirstPlayable/ShipLayout_Rails.csv')):
    RUNS.setdefault(row['run'], []).append(row)


def unit(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return [c / l for c in v]


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def dist(a, b):
    return math.sqrt(dot(sub(a, b), sub(a, b)))


runs = {}
for name, rows in RUNS.items():
    pts, ups = [], []
    for r in sorted(rows, key=lambda r: int(r['index'])):
        p = [float(r['hf_x']), float(r['hf_y']), float(r['hf_z'])]
        u = unit([float(r['up_x']), float(r['up_y']), float(r['up_z'])])
        q = p if r['axis'] == '1' else [p[k] + u[k] * 12.5 for k in range(3)]
        if pts and dist(q, pts[-1]) < 0.01:
            continue
        pts.append(q)
        ups.append(u)
    runs[name] = {'pts': pts, 'up': ups, 'fit': [], 'trim': [0.0, 0.0]}
HOOPS = {'door arch and edge drops': (True, True), 'arch leg port': (False, True), 'arch leg starboard': (False, True),
         'spine': (False, True)}
# (host run, branch run, branch end 0 = start / 1 = end)
TJS = [('door arch and edge drops', 'arch leg port', 0), ('door arch and edge drops', 'arch leg starboard', 0),
       ('door arch and edge drops', 'flank port', 0), ('door arch and edge drops', 'flank starboard', 0),
       ('flank port', 'cross-over', 0), ('flank starboard', 'cross-over', 1), ('cross-over', 'spine', 0),
       ('cone ring', 'flank port', 1), ('cone ring', 'flank starboard', 1),
       ('windshield top', 'spur port', 1), ('windshield top', 'spur starboard', 1)]
FP = unreal.GrabRailFittingPiece
FA = unreal.GrabRailFittingAnchor


def closest(pts, p):
    best, acc = None, 0.0
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        d = sub(b, a)
        L = math.sqrt(dot(d, d))
        t = max(0.0, min(1.0, dot(sub(p, a), d) / (L * L)))
        q = [a[k] + d[k] * t for k in range(3)]
        g = dist(p, q)
        if best is None or g < best[1]:
            best = (acc + L * t, g, unit(d), i)
        acc += L
    return best, acc


for name, (hs, he) in HOOPS.items():
    if hs:
        runs[name]['fit'].append((FP.END_HOOP, FA.START, 0.0, False))
    if he:
        runs[name]['fit'].append((FP.END_HOOP, FA.END, 0.0, False))
for host, br, end in TJS:
    bp = runs[br]['pts']
    p = bp[0] if end == 0 else bp[-1]
    nxt = bp[1] if end == 0 else bp[-2]
    (d, gap, tan, i), L = closest(runs[host]['pts'], p)
    right = cross(runs[host]['up'][i], tan)
    brd = unit(sub(nxt, p))
    d = min(max(d, 0.0), L)
    runs[host]['fit'].append((FP.T_JUNCTION, FA.DISTANCE, d, dot(right, brd) < 0))
    for o, ro in runs.items():
        if o == host:
            continue
        for k, q in ((0, ro['pts'][0]), (1, ro['pts'][-1])):
            if dist(q, p) < 8.0:
                ro['trim'][k] = 30.0
    LOG.append('T %-26s on %-26s at %6.1f / %6.1f cm, gap %.1f cm' % (br, host, d, L, gap))

for k, (name, r) in enumerate(runs.items()):
    label = 'EVA_Rail_%02d_%s' % (k + 1, name.replace(' ', ''))
    a = eas.spawn_actor_from_class(unreal.GrabRail, HF.translation, HF.rotation.rotator())
    finish(a, label, 'Exterior/Rails', HF)
    sp = a.get_editor_property('spline')
    sp.clear_spline_points(False)
    for p in r['pts']:
        sp.add_spline_point(V(*p), unreal.SplineCoordinateSpace.LOCAL, False)
    for i, u in enumerate(r['up']):
        sp.set_spline_point_type(i, unreal.SplinePointType.LINEAR, False)
        sp.set_up_vector_at_spline_point(i, V(*u), unreal.SplineCoordinateSpace.LOCAL, False)
    sp.update_spline()
    try:
        sp.set_editor_property('spline_has_been_edited', True)
    except Exception as e:
        LOG.append('bSplineHasBeenEdited: %s' % e)
    fits = []
    for piece, anchor, d, other in r['fit']:
        f = unreal.GrabRailFitting()
        f.set_editor_property('piece', piece)
        f.set_editor_property('anchor', anchor)
        f.set_editor_property('distance_cm', d)
        f.set_editor_property('other_side', other)
        fits.append(f)
    a.set_editor_property('tube_trim_start_cm', r['trim'][0])
    a.set_editor_property('tube_trim_end_cm', r['trim'][1])
    a.set_editor_property('fittings', fits)
    a.set_actor_transform(HF, False, False)
    LOG.append('%s: %d pts, %.1f cm, %d fittings, trim %s' % (label, sp.get_number_of_spline_points(), sp.get_spline_length(),
                                                              len(fits), r['trim']))

# ---- 8. F7 docking (Docs/ShipFlightDamage_Plan.md "Level setup for editor-operator"; Docs/Art/Docking_Brief.md)
# 8a. the docking station on bulkhead A's Stage9 socket, the cabin face left of the CYCLE panel (Jake's spot), +X into the
# cabin; the panel mesh is the station's own seat mesh, its needles, stick, lever, tiles and strikes snap to its sockets.
get_or_spawn(unreal.DockingStation, 'DK_DockingStation', 'Ship/Cabin', on('SM_Ship_BulkheadA', 'Stage9', bA))
# 8b. the DOCK camera above the rear door: HF (-10, 0, 342), yaw 180 (no hull socket, so no SnapToHull)
dcam = get_or_spawn(unreal.HullCamMount, 'HC_Cam_5_DOCK', 'Exterior', at_hf(-10, 0, 342, R(yaw=180)))
dcam.set_editor_property('channel', unreal.HullCamChannel.DOCK)
LOG.append('   HC_Cam_5_DOCK -> %s' % dcam.get_actor_location())
# 8c. the cockpit DOCKING STN repeater beside the AUTO cap. The pedestal (deck X -45..-100, y +-12, top sloping 72 -> 66)
# is full beside the cap itself (AUTO plinth y +-8 from X -97 to -79; the seats' inner armrests 3 cm off its sides hide the
# side faces there), so the 10 x 4.5 tile lies on the top's free strip on the copilot side of the throttle quadrant
# (quadrant y -11..+3, X -80..-45), 14 cm forward of the cap: centre deck (-66, 7.8), lens +Z on the 5.7 deg slope's
# normal, legend up (+X) toward the copilot side so it reads from the pilot's seat across the pedestal.
DK_LAMP = TF((-66, 7.8, 69.7), rzx((-0.1, 0, 1), (0, 1, 0)))
get_or_spawn(unreal.DockStnLamp, 'FD_DockStnLamp', 'Ship/Cockpit', compose(DK_LAMP, console_w))

# 8d. the depot, drawn by the exterior root (destination layer) where it stands when the ship is docked tail-first:
# SM_Depot_Berth and SM_Depot_Station at the ship exterior transform (HF origin), the berth's parts on its sockets
# (lights on, latches latched, wave-off beacons off). Movable, NoCollision, tags ShipExterior_Space + _Destination (as
# NAV_DepotStation was; the placeholder cube is retired). The approach gate: ShipExterior_Gate + _Space, 80 m out.
for l, a in acts().items():
    if l.startswith('DK_Depot_') or l.startswith('DK_Gate') or l.startswith('DK_Block_') or l == 'NAV_DepotStation':
        eas.destroy_actor(a)
        LOG.append('deleted %s' % l)


def scenery(name, world, label, tags, folder='Exterior/Depot'):
    a = eas.spawn_actor_from_object(mesh(name), world.translation, world.rotation.rotator())
    finish(a, label, folder, world)
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_collision_profile_name('NoCollision')
    c.set_cast_shadow(False)
    a.set_actor_enable_collision(False)
    a.tags = [unreal.Name(t) for t in tags]
    LOG.append('mesh %-30s %s %s' % (label, name, tags))
    return a


DEST = ('ShipExterior_Space', 'ShipExterior_Destination')
scenery('SM_Depot_Berth', HF, 'DK_Depot_Berth', DEST)
scenery('SM_Depot_Station', HF, 'DK_Depot_Station', DEST)
for s, m in (('Lights', 'SM_Depot_BerthLights_On'), ('Latch_L', 'SM_Depot_Latch'), ('Latch_R', 'SM_Depot_Latch'),
             ('WaveOff_L', 'SM_Depot_WaveOffBeacon_Off'), ('WaveOff_R', 'SM_Depot_WaveOffBeacon_Off')):
    scenery(m, on('SM_Depot_Berth', s, HF), 'DK_Depot_%s' % s, DEST)
xroot = acts()['NAV_ExteriorRoot'].get_actor_location()
scenery('SM_Depot_ApproachGate', TF((xroot.x, xroot.y - 8000, xroot.z), R(yaw=90)), 'DK_Gate', ('ShipExterior_Gate', 'ShipExterior_Space'))

# 8e. the walking collision at the dock: the moving copy above is NoCollision and is drawn at the docked pose while
# docked, so the static copy is only physics' eight BlockingVolumes (no second set of meshes, which would z-fight it),
# tagged ShipExterior_Depot so they block only while the depot is out (the launch sequence switches their collision).
# World centre, half extents (cm; the 200 cm brush is scaled by half / 100), yaw.
BLOCKS = (('PylonL', (300, -210, 307.5), (20, 20, 272.5), 0), ('PylonR', (-300, -210, 307.5), (20, 20, 272.5), 0),
          ('LowerArmL', (198, -281.75, 55), (118, 5, 14), 35.96), ('LowerArmR', (-198, -281.75, 55), (118, 5, 14), 144.04),
          ('UpperArmL', (197, -281.75, 235), (118, 6, 16), 36.26), ('UpperArmR', (-197, -281.75, 235), (118, 6, 16), 143.74),
          ('CollarWallL', (101, -365.5, 151), (7, 21, 132), 0), ('CollarWallR', (-101, -365.5, 151), (7, 21, 132), 0))
for n, c, h, yaw in BLOCKS:
    v = eas.spawn_actor_from_class(unreal.BlockingVolume, V(*c), R(yaw=yaw))
    finish(v, 'DK_Block_' + n, 'Depot/Berth', TF(c, R(yaw=yaw), (h[0] / 100.0, h[1] / 100.0, h[2] / 100.0)))
    v.tags = [unreal.Name('ShipExterior_Depot')]
    o, e = v.get_actor_bounds(False)
    LOG.append('block %-12s centre %s ext (%.0f, %.0f, %.0f)' % (n, c, e.x, e.y, e.z))

# 8f. the home dock: Dock_Platform stands where the berth does, so it is home-only (ShipExterior_Dock)
dp = acts().get('Dock_Platform')
if dp:
    t = [str(x) for x in dp.tags]
    LOG.append('Dock_Platform tags %s' % t)

# 8g. the starfield must enclose the berth in the back-in (F7 retest, 18 Dec). The Far layer turns about the exterior
# root, so a sphere centred 9 m ahead of the root swings 9 m aft after the turnaround; at 50 m radius its aft wall then
# stood 26 m behind the DOCK camera and hid the berth (35 m out at the back-in start) from the feed. Centred on the root
# and 75 m in radius (scale 150 of the engine Sphere) it encloses the berth and the station in every attitude.
star = acts().get('PF_Starfield')
xroot = acts().get('NAV_ExteriorRoot')
if star and xroot:
    star.set_actor_location(xroot.get_actor_location(), False, False)
    star.set_actor_scale3d(unreal.Vector(150, 150, 150))
    LOG.append('PF_Starfield -> %s scale 150 (centred on NAV_ExteriorRoot)' % star.get_actor_location())

# ---- 9. F7a (Docs/ShipFlightDamage_Plan.md "F7a build notes: gameplay-coder side")
# 9a. the fifth hull camera, 5 NOSE, in its chrome pod under the nose cone: spawned on SM_ShipExt_NoseCone's HullCam_Nose
# socket (added by Tools/Tests/eva/f7a_nose_socket.py), then Snap To Hull (again at BeginPlay).
ncam = get_or_spawn(unreal.HullCamMount, 'HC_Cam_5_NOSE', 'Exterior', on('SM_ShipExt_NoseCone', 'HullCam_Nose', CONE))
ncam.set_editor_property('channel', unreal.HullCamChannel.NOSE)
ncam.call_method('SnapToHull')
LOG.append('   HC_Cam_5_NOSE (SnapToHull) -> %s' % ncam.get_actor_location())
# 9b. the cough's light dip (UFlyDamageFeedbackSubsystem) dims the lights tagged CabinLight: tag every non-static point,
# spot or rect light inside the hull's box (world X -220..220, Y -2900..-380 since the refit, Z 0..450) that is not on a pawn, the depot,
# the berth, the airlock or a belt sign. (18 Dec: neither test level has any such light; the dome lights are mesh only.)
SKIP = ('DK_', 'EVA_Airlock', 'Belt', 'Depot', 'Berth')
ntag = 0
for l, a in acts().items():
    if isinstance(a, unreal.Pawn) or any(s in l for s in SKIP):
        continue
    for c in a.get_components_by_class(unreal.LightComponent):
        if not isinstance(c, (unreal.PointLightComponent, unreal.SpotLightComponent, unreal.RectLightComponent)):
            continue
        p = c.get_world_location()
        if c.mobility != unreal.ComponentMobility.STATIC and -220 <= p.x <= 220 and -2900 <= p.y <= -380 and 0 <= p.z <= 450:
            if 'CabinLight' not in [str(t) for t in a.tags]:
                a.tags = list(a.tags) + [unreal.Name('CabinLight')]
            ntag += 1
            LOG.append('   CabinLight %s (%s)' % (l, c.get_name()))
            break
LOG.append('CabinLight lights tagged: %d' % ntag)
# 9c. the channel knob: back to the class default detents (6 entries since F7a's 5 NOSE)
sel = acts().get('FD_HullCamSelector')
if sel:
    d = unreal.get_default_object(unreal.HullCamSelector).get_editor_property('detent_yaw_deg')
    sel.set_editor_property('detent_yaw_deg', list(d))
    LOG.append('FD_HullCamSelector detents -> %s' % list(sel.get_editor_property('detent_yaw_deg')))


# ---- 10. Stage 13: Gibby's Starview Lounge, the shore leave post (Docs/PassengerExtras_Plan.md section 3;
# Docs/Art/Brief_Stage13_Lounge.md "Placement", "Attraction points", "NavMesh and walkways"). Depot scenery in both levels.
# 10a. the port rail is cut for the archway: AR_Rail_Left keeps world Y 150..600, AR_Rail_Left_Fwd is Y -400..-190.
DEPOT = 'ShipExterior_Depot'
LG = 'Depot/Lounge'
rail = acts().get('AR_Rail_Left')
if rail:
    fwd = acts().get('AR_Rail_Left_Fwd')
    if fwd is None:
        fwd = eas.duplicate_actor(rail)
        fwd.set_actor_label('AR_Rail_Left_Fwd')
    sm = rail.static_mesh_component.static_mesh
    half_unit = sm.get_bounding_box().max.y  # half length at scale 1 (centred cube)
    for a, y0, y1 in ((rail, 150.0, 600.0), (fwd, -400.0, -190.0)):
        sc = a.get_actor_scale3d()
        a.set_actor_scale3d(V(sc.x, (y1 - y0) / 2.0 / half_unit, sc.z))
        loc = a.get_actor_location()
        a.set_actor_location(V(loc.x, (y0 + y1) / 2.0, loc.z), False, False)
        o, e = a.get_actor_bounds(False)
        LOG.append('rail %-18s Y %.0f..%.0f' % (a.get_actor_label(), o.y - e.y, o.y + e.y))

# 10b. clear my previous lounge run (static meshes, lights, sounds, nav modifiers, approach copies); game actors are moved
gone = [l for l, a in acts().items() if (l.startswith('LG_') and not isinstance(a, (unreal.PassengerAttractionPoint,
        unreal.LoungeShutter, unreal.LoungeCorridorLamp, unreal.PostProcessVolume))) or l.startswith('DK_Lounge_')]
if len(gone) > 50:
    raise RuntimeError('lounge: would delete %d actors: stop and report' % len(gone))
for l in gone:
    eas.destroy_actor(acts()[l])
LOG.append('lounge: deleted %d' % len(gone))


def lounge(name, world, label, tags=(DEPOT,), visible=True):
    a = place_mesh(name, world, label, LG)
    a.tags = [unreal.Name(t) for t in tags]
    if not visible:
        a.static_mesh_component.set_visibility(False)
    return a


# 10c. the set at the ship exterior transform. The berth's own drawing is the moving destination copy (shown from the
# approach to departure, at the docked pose while docked) over invisible static collision, so the lounge does the same
# for the parts seen from outside: the exterior shell, the archway and the corridor are moving NoCollision copies
# (DK_Lounge_*, ShipExterior_Space + _Destination); the archway and the corridor also get an invisible static copy for
# collision and the NavMesh (two visible copies at the same pose would z-fight). The interior shell, window card and
# glass are static depot meshes (only seen from inside).
lounge('SM_Lounge_Shell_Interior', HF, 'LG_Shell_Interior')
lounge('SM_Lounge_WindowCard', HF, 'LG_WindowCard')
GLASS_VISIBLE = False  # Review 3: the glass reflects the lit room over the card (sky 140 with it, 41 without); hidden
# until pipeline-artist makes a lounge-only low-reflection glass
lounge('SM_Lounge_WindowGlass', HF, 'LG_WindowGlass', visible=GLASS_VISIBLE)
# the horn plays from the two LG_HornSpeaker_* only (the archway's tag doubled LG_HornSpeaker_Out 45 cm away)
arch = lounge('SM_Lounge_Archway', HF, 'LG_Archway_Collision', visible=False)
corr = lounge('SM_Lounge_Corridor', HF, 'LG_Corridor_Collision', visible=False)
for n, l in (('SM_Lounge_Shell_Exterior', 'DK_Lounge_ShellExterior'), ('SM_Lounge_Archway', 'DK_Lounge_Archway'),
             ('SM_Lounge_Corridor', 'DK_Lounge_Corridor')):
    scenery(n, HF, l, DEST, folder='Exterior/Depot')
# 10d. props (world cm, floor z 35)
W = lambda x, y, z=35.0, yaw=0.0: TF((x, y, z), R(yaw=yaw))
TELE = [W(-1250, y, yaw=180) for y in (-70, 260, 590)]
BEN = [W(-880, -140, yaw=180), W(-880, 320, yaw=180)]
VEND = [('SM_Lounge_Vending_Fizz', W(-470, 380, yaw=180)), ('SM_Lounge_Vending_Snax', W(-470, 490, yaw=180)),
        ('SM_Lounge_Vending_Sundae', W(-470, 600, yaw=180))]
BOOTH = W(-955, 790, yaw=-90)
BOARD = W(-1120, 800, yaw=-90)
SPUT = [W(-900, y, 320) for y in (-100, 260, 600)]
for i, t in enumerate(TELE):
    lounge('SM_Lounge_Telescope', t, 'LG_Telescope_%d' % (i + 1))
for i, t in enumerate(BEN):
    lounge('SM_Lounge_Bench', t, 'LG_Bench_%d' % (i + 1))
for n, t in VEND:
    lounge(n, t, 'LG_' + n[3:])
lounge('SM_Lounge_PhotoBooth', BOOTH, 'LG_PhotoBooth')
lounge('SM_Lounge_GibbyBoard', BOARD, 'LG_GibbyBoard')
for i, t in enumerate(SPUT):
    lounge('SM_Lounge_SputnikLamp', t, 'LG_SputnikLamp_%d' % (i + 1))
lounge('SM_Lounge_MoonRock', W(-1330, -260), 'LG_MoonRock')
lounge('SM_Lounge_Poster_ShoreLeave', W(-760, -320, 200, 90), 'LG_Poster')
lounge('SM_Lounge_HornSpeaker', W(-900, -320, 305, 90), 'LG_HornSpeaker_In', (DEPOT, 'ShoreLeaveHornSpeaker'))
lounge('SM_Lounge_HornSpeaker', on('SM_Lounge_Archway', 'HornSpeaker_Out', HF), 'LG_HornSpeaker_Out', (DEPOT, 'ShoreLeaveHornSpeaker'))
# the door's collision is one convex hull over the leaf and frame, which plugs the doorway (no NavMesh into the corridor,
# the crew can't walk in): NoCollision until the mesh gets separate hulls; the shell's walls frame the opening
sd = lounge('SM_Lounge_StaffDoor', W(-515, 840, yaw=-90), 'LG_StaffDoor')
sd.static_mesh_component.set_collision_profile_name('NoCollision')
CR = ('SM_Lounge_SupplyCrate', 'SM_Lounge_SupplyCrate_MoreNapkins', 'SM_Lounge_SupplyCrate_Spoons')
for i, y in enumerate((1010, 1110, 1210)):
    lounge(CR[i], W(-570, y, 35, 90), 'LG_Crate_%d_Low' % (i + 1))
    lounge(CR[(i + 1) % 3], W(-570, y, 85, 90), 'LG_Crate_%d_High' % (i + 1))
lounge('SM_Lounge_MopBucket', W(-455, 885, yaw=180), 'LG_MopBucket')

# 10e. game actors: the post (BaseMesh empty: the kit), the cabin repeater, the archway shutter, the corridor lamps
post = get_or_spawn(unreal.ShoreLeavePost, 'PX_ShoreLeavePost', 'Depot/Lounge', W(-140, -140, yaw=-60))  # moved off the door-to-arch sightline (Review 3)
rep = get_or_spawn(unreal.ShoreLeavePost, 'PX_AboardRepeater', 'Ship/Cabin', W(0, -1625, 300, -90))
rep.set_editor_property('is_repeater', True)
get_or_spawn(unreal.LoungeShutter, 'LG_Shutter', LG, HF)
for i, (sk, fl) in enumerate((('Lamp_1', True), ('Lamp_2', False))):
    lp = get_or_spawn(unreal.LoungeCorridorLamp, 'LG_CorridorLamp_%d' % (i + 1), LG, on('SM_Lounge_Corridor', sk, HF))
    lp.set_editor_property('snap_to_actor', corr)
    lp.set_editor_property('snap_socket', sk)
    lp.set_editor_property('flickers', fl)
    lp.tags = [unreal.Name(DEPOT)]
    LOG.append('   %s at %s flickers %s' % (lp.get_actor_label(), lp.get_actor_location(), fl))

# 10f. attraction points from the props' sockets (location and facing)
AT = unreal.PassengerAttractionType


def point(label, typ, world, cap=1, radius=30.0):
    pt = get_or_spawn(unreal.PassengerAttractionPoint, label, LG + '/Points', world)
    pt.set_editor_property('type', typ)
    pt.set_editor_property('capacity', cap)
    pt.set_editor_property('radius_cm', radius)
    LOG.append('   point %-16s %-10s at (%.0f, %.0f, %.0f) yaw %.0f' % (label, typ, pt.get_actor_location().x, pt.get_actor_location().y,
               pt.get_actor_location().z, pt.get_actor_rotation().yaw))


for i, t in enumerate(TELE):
    point('LG_Pt_Telescope_%d' % (i + 1), AT.TELESCOPE, on('SM_Lounge_Telescope', 'Attract', t))
for i, (n, t) in enumerate(VEND):
    point('LG_Pt_Vending_%d' % (i + 1), AT.VENDING, on(n, 'Attract', t))
# the booth's Attract (on the stool) is off the NavMesh: the opening is 70 cm, the agent 2 x 35 cm. The point stands at
# the opening facing in, on the NavMesh, until the booth or the walk-in is changed
point('LG_Pt_PhotoBooth_1', AT.PHOTO_BOOTH, TF((-955, 690, 35), R(yaw=90)))
point('LG_Pt_PhotoBooth_2', AT.PHOTO_BOOTH, on('SM_Lounge_GibbyBoard', 'Attract', BOARD))
for i, t in enumerate(BEN):
    for j, s in enumerate(('Attract_1', 'Attract_2')):
        point('LG_Pt_Bench_%d%s' % (i + 1, 'ab'[j]), AT.BENCH, on('SM_Lounge_Bench', s, t))
point('LG_Pt_StaffOnly_1', AT.STAFF_ONLY, W(-515, 1400, yaw=90), cap=2, radius=40.0)
point('LG_Pt_StaffOnly_2', AT.STAFF_ONLY, W(-490, 1180, yaw=90), cap=1, radius=30.0)

# 10g. ambient sounds, tight attenuation (the lounge stands 10 m from the hold in flight too: never heard there)


def ambient(label, sound, world, inner, falloff):
    a = eas.spawn_actor_from_class(unreal.AmbientSound, world.translation, world.rotation.rotator())
    finish(a, label, LG, world)
    ac = a.get_component_by_class(unreal.AudioComponent)
    ac.set_sound(unreal.load_asset('/Game/Audio/SFX/' + sound))
    ac.set_editor_property('override_attenuation', True)
    att = ac.get_editor_property('attenuation_overrides')
    att.set_editor_property('attenuation_shape_extents', V(inner, 0, 0))
    att.set_editor_property('falloff_distance', falloff)
    ac.set_editor_property('attenuation_overrides', att)
    a.tags = [unreal.Name(DEPOT)]
    LOG.append('sound %-18s %s inner %d falloff %d' % (label, sound, inner, falloff))


ambient('LG_Snd_Muzak', 'SFX_LoungeMuzak', SPUT[1], 450, 350)
for i, (n, t) in enumerate(VEND):
    ambient('LG_Snd_VendingHum_%d' % (i + 1), 'SFX_VendingHum', TF((t.translation.x, t.translation.y, 130)), 120, 250)

# 10h. lights: warm movable point lights at the sputnik hubs, a soft wash on the walls, none in the corridor (its lamp
# carries its own). Tagged depot: hidden (dark) with the set.
# measured 18 Dec under auto exposure: the levels barely change the picture (it re-exposes); wall-hugging wash lights
# lift the walls over the carpet: walls 227, carpet 163 at 60 / 300 (the carpet can't reach 130 without recolouring)
# Review 3 (18 Dec, glass hidden, washes on the side walls): walls 230, carpet 170, card sky 41-57, planet 198; sputniks
# 60 -> 45 changed nothing measurable (auto exposure), kept at 45 as the review asked
LIGHT = dict(sput=(45.0, 700.0), wash=(300.0, 650.0))


def plight(label, loc, intensity, radius, color=(255, 212, 160)):
    a = eas.spawn_actor_from_class(unreal.PointLight, V(*loc), R())
    finish(a, label, LG + '/Lights', TF(loc))
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_intensity(intensity)
    c.set_attenuation_radius(radius)
    c.set_light_color(unreal.LinearColor(color[0] / 255.0, color[1] / 255.0, color[2] / 255.0, 1.0))
    c.set_cast_shadows(False)
    a.tags = [unreal.Name(DEPOT)]
    return a


for i, t in enumerate(SPUT):
    l = on('SM_Lounge_SputnikLamp', 'Light', t).translation
    plight('LG_Light_Sputnik_%d' % (i + 1), (l.x, l.y, l.z), LIGHT['sput'][0], LIGHT['sput'][1])
# Review 3: the washes hug the ship-end (Y -340) and aft (Y 860) walls, none on the window wall (X -1410). Near-wall
# washes (X -500) were tried: walls fell to 190 against a carpet of 170 from the archway view
WASH = ((-650, -290), (-1050, -290), (-650, 810), (-1050, 810))
for i, (x, y) in enumerate(WASH):
    plight('LG_Light_Wash_%d' % (i + 1), (x, y, 300), LIGHT['wash'][0], LIGHT['wash'][1])

# 10h2. Review 3: the corridor keeps the lounge's exposure (auto exposure lifted its near wall to 230 from inside). A bound
# PostProcessVolume over the corridor, X -610..-420, Y 870..1470, Z 35..280, priority 1, blend radius 80: auto exposure
# min = max = the lounge's settled EV100 (PPV_EV), or exposure compensation PPV_COMP if PPV_EV is None.
# the lounge's settled EV100 mid-room (ShowFlag.VisualizeHDR: 2.7 facing the window, 4.7 the vending row, 5.6 the
# ship-end wall); 4.7 gives near wall 141, far end 41 from inside
PPV_EV = 4.7
PPV_COMP = -1.5
ppv = get_or_spawn(unreal.PostProcessVolume, 'LG_PPV_Corridor', LG + '/Lights', TF((-515, 1170, 157.5), None, (0.95, 3.0, 1.225)))
ppv.set_editor_property('unbound', False)
ppv.set_editor_property('priority', 1.0)
ppv.set_editor_property('blend_radius', 80.0)
ppv.set_editor_property('blend_weight', 1.0)
pps = ppv.get_editor_property('settings')
for k in ('auto_exposure_min_brightness', 'auto_exposure_max_brightness', 'auto_exposure_bias'):
    pps.set_editor_property('override_' + k, False)
if PPV_EV is not None:
    for k in ('auto_exposure_min_brightness', 'auto_exposure_max_brightness'):
        pps.set_editor_property('override_' + k, True)
        pps.set_editor_property(k, float(PPV_EV))
else:
    pps.set_editor_property('override_auto_exposure_bias', True)
    pps.set_editor_property('auto_exposure_bias', float(PPV_COMP))
ppv.set_editor_property('settings', pps)
_o, _e = ppv.get_actor_bounds(False)
LOG.append('LG_PPV_Corridor X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f | EV %s comp %s' % (_o.x - _e.x, _o.x + _e.x, _o.y - _e.y,
           _o.y + _e.y, _o.z - _e.z, _o.z + _e.z, PPV_EV, None if PPV_EV is not None else PPV_COMP))

# 10i. NavMesh: bounds over the berth, the lounge and the corridor; no passengers on the DELIVERIES pad, behind the pump
# or in the F7 arm pockets
nb = get_or_spawn(unreal.NavMeshBoundsVolume, 'PX_NavMeshBounds_Lounge', 'Nav', TF((-500, 540, 150), None, (9.6, 9.8, 1.7)))
MODS = (('LG_NavNull_Deliveries', (0, 300, 100), (200, 100, 80)), ('LG_NavNull_BehindPump', (-330, 575, 100), (80, 35, 80)),
        ('LG_NavNull_ArmPocketL', (-205, -310, 100), (95, 80, 80)), ('LG_NavNull_ArmPocketR', (205, -310, 100), (95, 80, 80)))
# the post's meshes don't affect navigation (APreflightControlBase), so the NavMesh ran through it and passengers stuck
# on it: a null box over its footprint (local X -53..30, Y +-65) plus 30 cm, turned with it; it also closes the gap to
# the port arm
MODS += (('LG_NavNull_Post', None, (72, 95, 80)),)
for l, c, h in MODS:
    if c is None:
        pw = W(-140, -140, yaw=-60)
        ctr = compose(TF((-11.5, 0, 65)), pw).translation
        c = (ctr.x, ctr.y, ctr.z); rot = R(yaw=-60)
    else:
        rot = R()
    m = eas.spawn_actor_from_class(unreal.NavModifierVolume, V(*c), rot)
    finish(m, l, 'Nav', TF(c, rot, (h[0] / 100.0, h[1] / 100.0, h[2] / 100.0)))
    m.set_editor_property('area_class', unreal.NavArea_Null)
    o, e = m.get_actor_bounds(False)
    LOG.append('navnull %-22s X %.0f..%.0f Y %.0f..%.0f' % (l, o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y))
# The 4th gate queue spot (px_build_level.py: X -150, Y 0/90/180/270) sat on the DELIVERIES pad's null box (Y 200..400,
# added in stage 13), so P-04 spawned off the NavMesh and never walked aboard. It stands beside the 3rd instead.
# (A 5th passenger would queue 100 cm behind the last point, on the pad again: rosters are 4.)
move('PX_PassengerSpawn_3', TF((-245, 180, 125), R(yaw=-90)), 'Gate')
# The walk back from the lounge targets each seat's stand point (in the aisle in front of the seat); the NavMesh must
# reach it or the passenger walks a straight line into the lounge walls. The seats' collision (x +-67 from x +-100)
# leaves a 66 cm aisle for the 70 cm agent, so the NavMesh ended at row 1: the seat meshes stay solid but no longer
# cut the NavMesh, and the cabin bounds reach row 3's stand points in the cockpit doorway (Y -2240).
for l, a in acts().items():
    if l.startswith('PX_Seat_'):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_name() == 'SeatMesh':
                c.modify()
                c.set_editor_property('can_ever_affect_navigation', False)
                LOG.append('   %s SeatMesh affects nav %s' % (l, c.get_editor_property('can_ever_affect_navigation')))
cb = acts().get('PX_NavMeshBounds')
if cb and 'PX_Seat_1A' in acts():
    o, e = cb.get_actor_bounds(False)
    sc = cb.get_actor_scale3d()
    cb.set_actor_scale3d(V(sc.x, sc.y * 1490.0 / e.y, sc.z))          # refit: the cabin to bulkhead B (Y -2450)
    cb.set_actor_location(V(o.x, -960, o.z), False, False)
    o, e = cb.get_actor_bounds(False)
    LOG.append('PX_NavMeshBounds (cabin to row 3) Y %.0f..%.0f' % (o.y - e.y, o.y + e.y))
# Row 3 sits against bulkhead B, so its stand points (Y -2240) are in the cockpit, past the cockpit doorway. The doorway
# (X -55..+45, about 100 cm) is eroded off the NavMesh by the 35 cm agent (cabin nav ends at Y -2160, cockpit nav starts
# at Y -2250), so a row-3 passenger who stood up could not path out to shore leave (stuck, re-pathing every 8 s). A
# two-way nav link through the doorway joins the two islands.
# Refit (plan 19.9 call 3): the stand points are in the aisle now, so the link is not needed; KEEP_COCKPIT_NAVLINK puts it
# back at the new doorway (-5, -2400) if a test shows something forward still needs it.
KEEP_COCKPIT_NAVLINK = False
if not KEEP_COCKPIT_NAVLINK and 'PX_NavLink_CockpitDoor' in acts():
    eas.destroy_actor(acts()['PX_NavLink_CockpitDoor'])
    LOG.append('deleted PX_NavLink_CockpitDoor (refit: row 3 stands in the aisle)')
if KEEP_COCKPIT_NAVLINK and 'PX_Seat_3A' in acts():
    lk = get_or_spawn(unreal.NavLinkProxy, 'PX_NavLink_CockpitDoor', 'Nav', TF((-5, -2200 - NOSE_DX, 35)))
    nl = unreal.NavigationLink()
    nl.set_editor_property('left', V(0, 65, 0))
    nl.set_editor_property('right', V(0, -65, 0))
    nl.set_editor_property('direction', unreal.NavLinkDirection.BOTH_WAYS)
    lk.set_editor_property('point_links', [nl])
    pl = lk.get_editor_property('point_links')[0]
    LOG.append('PX_NavLink_CockpitDoor (-5,-2200): %s <-> %s %s' % (pl.get_editor_property('left'), pl.get_editor_property('right'), pl.get_editor_property('direction')))
o, e = nb.get_actor_bounds(False)
LOG.append('PX_NavMeshBounds_Lounge X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f' % (o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z))

# ---- 11. Stage 11, the rear door blowout and the rescue (Docs/PassengerExtras_Plan.md section 4, Docs/Art/
# Brief_Stage11_Blowout.md, Art/FirstPlayable/README.md "Blowout"), 18 Dec. Both ship levels.
# 11a. SEAL WARNING lamps: the Door style above the rear door (housing pivot HF (15, 0, 262), facing the hold: yaw -90; the
# actor builds the housing and puts the face on its Face socket), and a Tile style on each CYCLE panel at the panel's own
# mesh transform (the bracket's Tile socket carries the tile, 27.9 cm over the panel pivot). The hiss plays at the door's
# doorway centre (UInFlightEventComponent), so no hiss actors.
sw = get_or_spawn(unreal.SealWarningLamp, 'BO_SealWarn_Door', 'Blowout', TF((0, -415, 297), R(yaw=-90)))
sw.set_editor_property('style', unreal.SealWarningLampStyle.DOOR)
sw.set_actor_transform(sw.get_actor_transform(), False, False)
for lbl, panel in (('BO_SealWarn_TileHold', 'EVA_CyclePanel_Hold'), ('BO_SealWarn_TileRoom', 'EVA_CyclePanel_Room')):
    pa = acts().get(panel)
    if pa is None:
        LOG.append('MISSING %s: %s not placed' % (panel, lbl))
        continue
    bm = [c for c in pa.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'BaseMesh'][0].get_world_transform()
    tl = get_or_spawn(unreal.SealWarningLamp, lbl, 'Blowout', TF((bm.translation.x, bm.translation.y, bm.translation.z), bm.rotation.rotator()))
    tl.set_editor_property('style', unreal.SealWarningLampStyle.TILE)
    tl.set_actor_transform(tl.get_actor_transform(), False, False)
for lbl in ('BO_SealWarn_Door', 'BO_SealWarn_TileHold', 'BO_SealWarn_TileRoom'):
    a = acts().get(lbl)
    if a:
        fm = [c for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'FaceMesh'][0]
        hm = [c for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'HousingMesh'][0]
        ft = fm.get_world_transform()
        LOG.append('%s housing %s face %s at (%.1f, %.1f, %.1f) fwd %s' % (lbl, hm.static_mesh.get_name() if hm.static_mesh else None,
                   fm.static_mesh.get_name() if fm.static_mesh else None, ft.translation.x, ft.translation.y, ft.translation.z,
                   ML.get_forward_vector(ft.rotation.rotator())))
# 11b. The LIFE RING station: reel centre world (200, -632, 130), +X out of the starboard wall (yaw 180). Its Board
# component should land near world (191, -700, 243), pitch -17 (the class default offset); logged to check.
rr = get_or_spawn(unreal.LifeRingReel, 'BO_LifeRingReel', 'Blowout', TF((200, -632, 130), R(yaw=180)))
rr.set_actor_transform(rr.get_actor_transform(), False, False)
for c in rr.get_components_by_class(unreal.StaticMeshComponent):
    if c.get_name() == 'Board':
        bt = c.get_world_transform(); br = bt.rotation.rotator()
        LOG.append('BO_LifeRingReel Board at (%.1f, %.1f, %.1f) pitch %.1f yaw %.1f roll %.1f, mesh %s' % (
            bt.translation.x, bt.translation.y, bt.translation.z, br.pitch, br.yaw, br.roll, c.static_mesh.get_name() if c.static_mesh else None))
# 11c. 24 grab handles, world Z 175 (HF Z 140): pivot = the plate's back centre on the wall, +X out of the wall. Port wall
# -X (yaw 0), starboard +X (yaw 180); the rear door pair faces the hold (yaw -90), bulkhead A's hold pair aft (yaw 90)
# and its cabin pair forward (yaw -90). Each is traced back to its wall and the gap logged (pivot to wall, cm).
# Moved from the brief's table after measuring the placed kit (the brief predates the tool board and suit colour board):
#  RearDoor_P  X -112 -> -146 (34 cm): the inside door button's cap and Use box fill X -134..-110 and the latch lever is
#              at X -178..-158, so the handle goes between them (7 cm clear of each mesh; the brief's -130 still hit the
#              button). RearDoor_S X 112 -> 109 (3 cm): the engine bay panel starts at X 115.
#  Rib400_P    (-188, -800) -> the tool board's aft side face (-176, -748.5), facing aft (53 cm): EVA_ToolBoard fills the
#              port wall Y -853..-749, Z 105..203, and the portholes either side of it leave no wall at Z 175.
#  Bay1100_P   (-200, -1570) -> bulkhead A's hold face at (-170, -1600), facing aft (42 cm, the brief's own fallback):
#              the suit colour board fills Y -1589..-1537, Z 148..188.
#  BhdACabin_S (70, -1625, 175) -> (88, -1625, 125) under the CYCLE twin (50 cm): the twin's back plate starts at X 71.5
#              (not 76) and the inner door surround ends at X 65, 6.5 cm for a 10 cm handle. The leaf (open 100 deg,
#              X 50..78, Y -1642..-1741) clears it.
#  CabinAft_P  Y -1650 -> -1634 (16 cm): the suit locker starts at Y -1643.7 (the handle was inside it).
#  CabinAft_S  Y -1650 -> -1634 (16 cm): the Gibby Fizz dispenser starts at Y -1642.4.
#  Bay1100_P   (on bulkhead A) X -160, not -170: the Hold zone wall panel reaches X -170.3 down to Z 184.6.
#  Rib1400_P   Y -1800 -> -1806 (refit): the suit locker moved 5 cm forward (HF 1330) and reaches Y -1800.4; the handle
#              sits just forward of the rib face, 0.6 cm clear of the locker, and Z 175 -> 160 to clear the DZ_CabinPort
#              wall panel (from Y -1810, down to Z 184.6).
#  BhdBCabin_P X -180 -> -165 (refit): the repair board (X -199..-174) reaches Y -2390 and the handle stands 10.6 cm off
#              bulkhead B, so it goes inboard of the board's edge (3.8 cm clear), still outboard of PF_Check_SeatBelts (X -115).
#  BhdACabin_P Z 175 -> 190 (15 cm): reel 2's body and lever reach X -72 / -65.4 up to Z 165; the door surround ends
#              at X -65, so the handle sits just over the reel. Z 190 -> 197 (round 2): the ReelDial body's tilted
#              dial plate overlapped it by 5.4 cm.
HANDLES = [('RearDoor_P', -146, -415, -90), ('RearDoor_S', 109, -415, -90),
           ('Rib200_P', -188, -600, 0), ('Rib200_S', 188, -600, 180),
           ('Rib400_P', -176, -748.5, 90), ('Bay300_S', 200, -785, 180),
           ('Rib600_P', -188, -1000, 0), ('Bay700_S', 200, -1015, 180),
           ('Rib800_P', -188, -1200, 0), ('Rib800_S', 188, -1200, 180),
           ('Rib1000_P', -188, -1400, 0), ('Rib1000_S', 188, -1400, 180),
           ('Bay1100_P', -160, -1600, 90), ('Bay1100_S', 200, -1570, 180),
           ('BhdAHold_P', -70, -1600, 90), ('BhdAHold_S', 70, -1600, 90),
           ('BhdACabin_P', -70, -1625, -90, 197), ('BhdACabin_S', 88, -1625, -90, 125),
           ('CabinAft_P', -200, -1634, 0), ('CabinAft_S', 200, -1634, 180),
           ('Rib1400_P', -188, -1806, 0, 160), ('Rib1400_S', 188, -1800, 180),
           ('Rib1600_P', -188, -2000, 0), ('Rib1600_S', 188, -2000, 180),
           # refit (plan 19.7): the new rib 1800 and bulkhead B's cabin face, port (outboard of PF_Check_SeatBelts)
           ('Rib1800_P', -188, -2200, 0), ('Rib1800_S', 188, -2200, 180), ('BhdBCabin_P', -165, -2400, 90)]
world = unreal.EditorLevelLibrary.get_editor_world()
SKIPO = ('SL_', 'EVA_ShipExt', 'LG_', 'PX_NavMesh', 'BO_Handle_', 'Nav', 'PPV', 'Sky', 'Light', 'Fog', 'PF_Starfield', 'AR_Depot_Starfield', 'EVA_Rail_')
others = [(a.get_actor_label(), c) for a in eas.get_all_level_actors() if not a.get_actor_label().startswith(SKIPO)
          for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh and c.is_visible()]
for hd in HANDLES:
    name, x, y, yaw = hd[:4]
    z = hd[4] if len(hd) > 4 else 175
    h = get_or_spawn(unreal.GrabHandle, 'BO_Handle_' + name, 'Blowout/Handles', TF((x, y, z), R(yaw=yaw)))
    h.set_actor_transform(h.get_actor_transform(), False, False)
    f = h.get_actor_forward_vector()
    st = V(x + f.x * 30, y + f.y * 30, z)
    en = V(x - f.x * 40, y - f.y * 40, z)
    hit = unreal.SystemLibrary.line_trace_single(world, st, en, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [h],
                                                unreal.DrawDebugTrace.NONE, True)
    if hit:
        t = hit.to_tuple()
        d = (t[4].x - x) * f.x + (t[4].y - y) * f.y
        hn = t[9].get_actor_label() if t[9] else '?'
        LOG.append('BO_Handle_%-12s (%5.0f, %6.0f) yaw %4.0f: wall %+.1f cm along +X (%s)' % (name, x, y, yaw, d, hn))
    else:
        LOG.append('BO_Handle_%-12s (%5.0f, %6.0f) yaw %4.0f: NO WALL within 40 cm' % (name, x, y, yaw))
    hm = [c for c in h.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'Mesh'][0]
    ho, he, _ = unreal.SystemLibrary.get_component_bounds(hm)
    for lbl, c in others:
        o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
        ov = [min(ho.x + he.x, o.x + e.x) - max(ho.x - he.x, o.x - e.x), min(ho.y + he.y, o.y + e.y) - max(ho.y - he.y, o.y - e.y),
              min(ho.z + he.z, o.z + e.z) - max(ho.z - he.z, o.z - e.z)]
        if min(ov) > 0.5:
            LOG.append('    BOX OVERLAP %s with %s.%s (%s) by %.1f/%.1f/%.1f cm' % (name, lbl, c.get_name(), c.static_mesh.get_name(), ov[0], ov[1], ov[2]))

# ---- 12. Cabin refit C3 (Docs/ShipLayout_Plan.md 19.2 and 19.5, Art/FirstPlayable/README.md "Cabin refit C1"): the
# cockpit jump seats on bulkhead B's cockpit face (yaw -90, facing the nose), the toilet cubicle in the service bay's
# starboard forward corner (shell + loo share the pivot; the aft leaf on DoorHinge, the fore leaf on its Leaf2, the
# VACANT slider on the leaf's Slider) and the galley fascia over the Gibby Fizz. Both levels.
for lbl, x in (('JS_JumpSeat_Port', -120), ('JS_JumpSeat_Stbd', 120)):
    js = get_or_spawn(unreal.CrewJumpSeat, lbl, 'Ship/Cockpit', TF((x, -2415, 35), R(yaw=-90)))
    js.set_actor_transform(js.get_actor_transform(), False, False)
# Stage 8 (Docs/PassengerExtras_Plan.md section 5): the loose SM_Cabin_WC_* meshes became one AToiletCubicle (shell, loo,
# both leaves and the slider are its components; the stowaway's toilet hiding spot). Same pivot and yaw. The old SL_WC_*
# meshes go with the SL_ sweep at the top. WC_Y: 4 cm aft of the C3 spot (-2305): the open cockpit door leaf (X 53..157,
# front face Y -2396.9) ran 2.6 cm into the shell's inboard wall and forward end (Y -2399.5) there; now 0.9 cm clear.
WC_Y = -2301
WC = TF((110, WC_Y, 35), R(yaw=-90))
wc = get_or_spawn(unreal.ToiletCubicle, 'PX_WC_Cubicle', 'Ship/Cabin/WC', WC)
wc.set_editor_property('door_open_yaw_deg', WC_DOOR_YAW)
wc.set_actor_transform(WC, False, False)
# Stage 8: the purser's hook board (Brief_Stage8_Stowaway.md section 2): bulkhead B's cabin face, starboard of the cockpit
# door, hung on drop rods so the open door leaf slides behind it. Pivot = the board's back face, bottom centre; +X aft.
get_or_spawn(unreal.PursersHookBoard, 'PX_PursersHookBoard', 'Ship/Cabin', TF((85, -2390, 125), R(yaw=90)))
place_mesh('SM_Cabin_GalleyFascia', TF((108, -2302, 262), R(yaw=180)), 'SL_GalleyFascia', 'Ship/Cabin')
# Stage 9 (Docs/PassengerExtras_Plan.md section 6, Docs/Art/Brief_Stage9_Lever.md section 2): the Express Disembarkation
# lever panel above the CYCLE twin on bulkhead A's cabin face, on its ExpressLever socket = world (110, -1625, 273), yaw -90
# (+X into the cabin). It snaps to the socket again at play start ([EVA] ... ExpressLever (moved X cm), X about 0).
get_or_spawn(unreal.ExpressDisembarkationLever, 'EVA_ExpressLever', 'Airlock', on('SM_Ship_BulkheadA', 'ExpressLever', bA))
# Stage 9: the hook board shows its own book halo and hides the ON ORDER card, so a separately placed card mesh goes.
for l, a in list(acts().items()):
    if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh is not None and \
            a.static_mesh_component.static_mesh.get_name() == 'SM_Cabin_PurserHooks_OnOrder':
        eas.destroy_actor(a)
        LOG.append('deleted %s (SM_Cabin_PurserHooks_OnOrder card)' % l)

for l in LOG:
    out(l)
out('layout_place done: %d actors in the level' % len(acts()))
