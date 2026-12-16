# Stage 7d: build Lvl_PassengerRun (copied from Lvl_CargoRun). Re-runnable: actors with a PX_ label are moved, not duplicated.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert 'PassengerRun' in w.get_name(), w.get_name()
w = None
L = []
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r=0): return unreal.Rotator(roll=r, pitch=p, yaw=y)
M = '/Game/Art/FirstPlayable/Meshes/'
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
DOCK = 'ShipExterior_Dock'

# ---- remove cargo-only actors
for lab in ['Crate_C-01_Small', 'Crate_C-02_Standard', 'Crate_C-03_Fragile', 'Crate_C-04_Heavy', 'PF_TieDown_L1', 'PF_TieDown_L2', 'PF_TieDown_L3', 'PF_TieDown_R1', 'PF_TieDown_R2', 'PF_TieDown_R3', 'HoldVolume']:
    if lab in acts:
        eas.destroy_actor(acts.pop(lab)); L.append('removed ' + lab)

def place(label, cls, loc, rot=R(0, 0), folder='Cabin', tags=()):
    a = acts.get(label)
    if a is None:
        if isinstance(cls, str): cls = unreal.load_asset(cls).generated_class()
        a = eas.spawn_actor_from_class(cls, loc, rot)
        a.set_actor_label(label); acts[label] = a; L.append('placed ' + label)
    a.set_actor_location_and_rotation(loc, rot, False, False)
    a.set_folder_path(folder)
    a.tags = [unreal.Name(t) for t in tags]
    return a

def place_mesh(label, meshname, loc, rot=R(0, 0), folder='Cabin', tags=(), coll=None):
    a = place(label, unreal.StaticMeshActor, loc, rot, folder, tags)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(M + meshname))
    if coll: c.set_collision_profile_name(coll)
    return a

# ---- the SEAT BELTS check button (was the STRAPS button), cart moved aside for the rack
if 'PF_Check_Straps' in acts:
    a = acts.pop('PF_Check_Straps'); a.set_actor_label('PF_Check_SeatBelts'); acts['PF_Check_SeatBelts'] = a
a = acts['PF_Check_SeatBelts']
a.set_actor_location_and_rotation(V(-199, -1250, 150), R(-90, 0, 0), False, False)
a.set_editor_property('Item', unreal.PreflightItem.SEAT_BELTS)
a.set_folder_path('Cabin')
acts['PF_HoldCart'].set_actor_location(V(-130, -560, 36), False, False)

# ---- cabin: three rows of two, aisle down the middle (1.34 m between the seats' collision), passengers face the nose (-Y).
# StandOffset: in the aisle (30 cm off the centre line) and 90 cm toward the nose. A passenger walking to it from the door
# stops about 95 cm short (acceptance 60 + capsule radius), which must land within the 120 cm sit radius of the seat.
for row, y in ((1, -1150), (2, -1050), (3, -950)):
    for side, x, stand in (('A', -100, V(90, 70, 0)), ('B', 100, V(90, -70, 0))):
        sid = '%d%s' % (row, side)
        s = place('PX_Seat_' + sid, '/Game/Passengers/BP_PassengerSeat', V(x, y, 35), R(0, -90))
        s.set_editor_property('SeatId', sid); s.set_editor_property('StandOffset', stand)
place('PX_SeatBeltSign', '/Game/Passengers/BP_SeatBeltSign', V(0, -1580, 300), R(0, 0))
place_mesh('PX_LuggageRack_Floor', 'SM_Cabin_LuggageRack_Floor', V(100, -600, 35), R(0, 90))
place_mesh('PX_LuggageRack_Frame', 'SM_Cabin_LuggageRack_Frame', V(100, -600, 35), R(0, 90))
hv = place('PX_LuggageRack_Hold', unreal.HoldVolume, V(100, -600, 136), R(0, 0))
hv.get_editor_property('HoldBox').set_editor_property('box_extent', V(72, 98, 100))
d = place('PX_Dawdle_Porthole', unreal.PassengerDawdlePoint, V(-150, -800, 125)); d.set_editor_property('Label', 'the porthole'); d.set_editor_property('RadiusCm', 50.0)
d = place('PX_Dawdle_CockpitDoor', unreal.PassengerDawdlePoint, V(60, -1530, 125)); d.set_editor_property('Label', 'the cockpit door'); d.set_editor_property('RadiusCm', 50.0)

# ---- gate on the home dock (props hide with the dock)
place('PX_DepartureBoard', '/Game/Passengers/BP_DepartureBoard', V(150, 60, 35), R(0, 0), 'Gate', [DOCK])
place_mesh('PX_BagDropMat', 'SM_Gate_BagDropMat', V(150, 200, 35), R(0, 0), 'Gate', [DOCK])
place_mesh('PX_GateSign', 'SM_Gate_Sign', V(-370, -40, 35), R(0, 0), 'Gate', [DOCK])
place_mesh('PX_GibbyPoster', 'SM_Gate_GibbyPoster', V(-400, 230, 35), R(0, -90), 'Gate', [DOCK])
d = place('PX_Dawdle_Poster', unreal.PassengerDawdlePoint, V(-310, 230, 125), R(0, 0), 'Gate'); d.set_editor_property('Label', 'the Gibby poster'); d.set_editor_property('RadiusCm', 60.0)
paxc = unreal.load_asset('/Game/Passengers/BP_PassengerCharacter').generated_class()
for i in range(4):
    p = place('PX_PassengerSpawn_%d' % i, unreal.PassengerSpawnPoint, V(-150, 0 + 90 * i, 125), R(0, -90), 'Gate')
    p.set_editor_property('QueueIndex', i); p.set_editor_property('PassengerClass', paxc)

# ---- bags on the BAG DROP mat
roster = {'P-01': 'PLOOM', 'P-02': 'VANDERSNOOT', 'P-03': 'KOWALSKI', 'P-04': 'FITCH'}
for bid, owner, kind, x, yaw in (('L-01', 'P-01', 'CarryOn', 45, 0), ('L-02', 'P-02', 'Suitcase', 115, 0), ('L-03', 'P-03', 'Suitcase', 190, 0), ('L-04', 'P-04', 'Trunk', 258, 90)):
    b = place('Bag_%s_%s' % (bid, kind), '/Game/Cargo/BP_Bag_' + kind, V(x, 200, 38), R(0, yaw), 'Gate')
    ci = b.get_component_by_class(unreal.CargoItemComponent)
    ci.set_editor_property('ManifestId', bid); ci.set_editor_property('OwnerPassengerId', owner)
    tt = [c for c in b.get_components_by_class(unreal.TextRenderComponent)][0]
    tt.set_editor_property('text', '%s<br>%s' % (bid, roster[owner]))

# ---- navigation bounds over the dock, the ship and the depot berth (default brush is a 200 cm cube)
nb = place('PX_NavMeshBounds', unreal.NavMeshBoundsVolume, V(0, -550, 150), R(0, 0), 'Nav')
nb.set_actor_scale3d(V(5.3, 10.8, 1.6))
o, e = nb.get_actor_bounds(False)
L.append('nav bounds ctr %s ext %s' % (o, e))
for lab in sorted(acts):
    if lab.startswith('PX_') or lab.startswith('Bag_'):
        a = acts[lab]; L.append('  %s %s %s %s' % (lab, a.get_actor_location(), a.get_actor_rotation().yaw, a.get_folder_path()))
out('PX LEVEL\n' + '\n'.join(L))
