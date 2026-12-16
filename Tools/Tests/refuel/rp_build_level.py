# Stage 5 level additions on Lvl_CargoRun (editor-operator): the depot pump corner. Re-runnable (finds actors by label).
# Pump at the far-left corner of the depot berth, front facing the ship (-Y), ~9.5 m in a straight line from the port.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = ues.get_editor_world()
assert w.get_path_name().split('.')[0] == '/Game/Maps/Test/Lvl_CargoRun', w.get_path_name()
L = []
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r): return unreal.Rotator(roll=r, pitch=p, yaw=y)
OUT_Y = unreal.MathLibrary.make_rot_from_xz(V(0, 0, 1), V(0, 1, 0))
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
deck = acts['AR_Berth_Deck']
o, e = deck.get_actor_bounds(False)
DECK_Z = o.z + e.z
L.append('deck top z %.1f' % DECK_Z)

def place(label, bp_path, loc, rot):
    a = acts.get(label)
    cls = unreal.load_asset(bp_path).generated_class()
    if a is None:
        a = eas.spawn_actor_from_class(cls, loc, rot)
        a.set_actor_label(label)
        L.append('spawned ' + label)
    a.set_actor_location_and_rotation(loc, rot, False, False)
    tags = [str(t) for t in a.tags]
    if 'ShipExterior_Depot' not in tags:
        a.tags = list(a.tags) + [unreal.Name('ShipExterior_Depot')]
    a.set_folder_path('Depot')
    return a

ST = unreal.Transform(V(-310, 540, DECK_Z), R(0, 180, 0), V(1, 1, 1))
st = place('RP_PumpStation', '/Game/Refuel/BP_FuelPumpStation', ST.translation, ST.rotation.rotator())
def on_pump(lx, ly, lz):
    t = unreal.Transform(V(lx, ly, lz), OUT_Y, V(1, 1, 1)).multiply(ST)
    return t.translation, t.rotation.rotator()
hl, hr = on_pump(12, 32, 80)
handle = place('RP_PumpHandle', '/Game/Refuel/BP_FuelPumpHandle', hl, hr)
cl, cr = on_pump(38, 31, 86)
clip = place('RP_PumpClip', '/Game/Refuel/BP_FuelPumpClip', cl, cr)
hol = st.get_editor_property('HolsterSocket').get_world_transform()
noz = place('RP_DepotNozzle', '/Game/Refuel/BP_DepotNozzle', hol.translation, hol.rotation.rotator())
noz.tags = list(noz.tags) + ([unreal.Name('DepotNozzle')] if 'DepotNozzle' not in [str(t) for t in noz.tags] else [])
port = acts['PF_FuelPort']
st.set_editor_property('DepotNozzle', noz)
st.set_editor_property('FuelPort', port)
reel = st.get_editor_property('HoseReel').get_world_location()
sock = port.get_editor_property('NozzleSocket').get_world_location()
L.append('station %s yaw %.0f | handle %s | clip %s | nozzle %s %s' % (st.get_actor_location(), st.get_actor_rotation().yaw, handle.get_actor_location(), clip.get_actor_location(), noz.get_actor_location(), noz.get_actor_rotation()))
L.append('reel %s socket %s straight %.0f cm' % (reel, sock, (reel - sock).length()))
L.append('station nozzle %s port %s' % (st.get_editor_property('DepotNozzle').get_actor_label(), st.get_editor_property('FuelPort').get_actor_label()))
les.save_current_level()
L.append('saved level')
out('RP LEVEL\n' + '\n'.join(L))
