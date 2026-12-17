"""F3 visual check: places the damage-zone kit (wall states, board + lenses, hull dial, engine bay + junction box,
every FX system) as scratch actors labelled F3X_* in the open level. Run through bridge_runpy.sh in a SCRATCH copy of
Lvl_PassengerRun (f3_scratch.py), never in a level you will save. Idempotent: deletes F3X_* first.
Transforms from Art/FirstPlayable/README.md "Placement and test"."""
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
M = '/Game/Art/FirstPlayable/Meshes/'
FX = '/Game/Art/FirstPlayable/FX/'
RTS = unreal.RelativeTransformSpace.RTS_WORLD


def actors():
    return unreal.EditorLevelLibrary.get_all_level_actors()


def by_label(lab):
    for a in actors():
        if a.get_actor_label() == lab:
            return a
    return None


for a in actors():
    if a.get_actor_label().startswith('F3X_'):
        eas.destroy_actor(a)


def sm(label, mesh, t, hidden=False):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, t.translation, t.rotation.rotator())
    a.set_actor_label(label)
    c = a.static_mesh_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_static_mesh(unreal.load_asset(M + mesh))
    c.set_collision_profile_name('NoCollision')
    a.set_actor_enable_collision(False)
    a.set_actor_scale3d(t.scale3d)
    a.set_actor_hidden_in_game(hidden)
    return a


def fx(label, system, t, hidden=False):
    a = eas.spawn_actor_from_class(unreal.NiagaraActor, t.translation, t.rotation.rotator())
    a.set_actor_label(label)
    nc = a.get_component_by_class(unreal.NiagaraComponent)
    nc.set_asset(unreal.load_asset(FX + system))
    a.set_actor_scale3d(t.scale3d)
    a.set_actor_hidden_in_game(hidden)
    return a, nc


def sock(actor, name):
    return actor.static_mesh_component.get_socket_transform(name, RTS)


def offset(t, x=0.0, y=0.0, z=0.0, rot=None):
    """t moved by (x, y, z) in its own frame, optionally composed with a local rotation."""
    loc = unreal.MathLibrary.transform_location(t, unreal.Vector(x, y, z))
    r = t.rotation.rotator()
    if rot is not None:
        r = unreal.MathLibrary.compose_rotators(rot, r)
    return unreal.Transform(loc, r, unreal.Vector(1, 1, 1))


# Wall states at the CabinPort bay, all siblings at one transform; only Intact shown at start.
WALL = unreal.Transform(unreal.Vector(-200, -1100, 35), unreal.Rotator(roll=0, pitch=0, yaw=90), unreal.Vector(1, 1, 1))
states = ['Intact', 'Dented', 'Holed', 'Patched', 'Riveted', 'Taped']
walls = {s: sm('F3X_Wall_' + s, 'SM_Zone_WallPanel_' + s, WALL, hidden=(s != 'Intact')) for s in states}
hole = sock(walls['Holed'], 'Hole')
fwd = unreal.MathLibrary.get_forward_vector(hole.rotation.rotator())
if fwd.x < 0:   # the plate must face into the ship (+X from the port wall)
    for s in states:
        walls[s].set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=-90), False)
    hole = sock(walls['Holed'], 'Hole')
    fwd = unreal.MathLibrary.get_forward_vector(hole.rotation.rotator())
vent = sm('F3X_DadoVent', 'SM_Zone_DadoVent', walls['Intact'].get_actor_transform())
lab = sock(walls['Intact'], 'Label')
t = eas.spawn_actor_from_class(unreal.TextRenderActor, lab.translation, lab.rotation.rotator())
t.set_actor_label('F3X_Label')
tc = t.text_render
tc.set_text('CABIN PORT')
tc.set_world_size(4.0)
tc.set_text_render_color(unreal.Color(r=32, g=36, b=44, a=255))
tc.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_LEFT)
fx('F3X_Hiss', 'NS_Hiss', hole, hidden=True)
fire_t = offset(sock(vent, 'Fire'), x=20.0)
fx('F3X_Fire', 'NS_Fire_Small', fire_t, hidden=True)

# Engine bay on the aft bulkhead (README: (+150, -415, 35), panel on the ship side), broken state.
EB = unreal.Transform(unreal.Vector(150, -415, 35), unreal.Rotator(roll=0, pitch=0, yaw=90), unreal.Vector(1, 1, 1))
eb = sm('F3X_EB_Panel', 'SM_Zone_EngineBayPanel', EB)
jb = sm('F3X_JB_Body', 'SM_Zone_JunctionBox_Body', sock(eb, 'JunctionBox'))
sm('F3X_JB_Door', 'SM_Zone_JunctionBox_Door', offset(sock(jb, 'Door'), rot=unreal.Rotator(roll=0, pitch=0, yaw=70)))
sm('F3X_JB_Fuse', 'SM_Zone_JunctionBox_Fuse', offset(sock(jb, 'Fuse'), z=4.0, rot=unreal.Rotator(roll=0, pitch=20, yaw=0)))
_, spk = fx('F3X_Sparks', 'NS_Sparks', sock(jb, 'Sparks'))
spk.set_variable_float('User.Rate', 1.0)
fx('F3X_Wisp', 'NS_SmokeWisp', sock(jb, 'Smoke'))
_, hb = fx('F3X_HitBurst', 'NS_HitBurst', offset(sock(eb, 'ScorchBox'), x=5.0))
hb.set_auto_activate(False)

# Hull board on the nose bulkhead, busy board (README render 13): one lens actor per zone; Off lenses for the blink.
nb = by_label('FD_NoseBulkhead')
board = sm('F3X_Board', 'SM_HullBoard', sock(nb, 'HullBoard'))
BUSY = {'Nose': 'Ok', 'CabinPort': 'Hole', 'CabinStarboard': 'Dent', 'Hold': 'Patch', 'EngineBay': 'Fire',
        'ThrusterPort': 'Ok', 'ThrusterStarboard': 'Dent', 'Antenna': 'Ok'}
for z, st in BUSY.items():
    st_t = sock(board, 'Zone_' + z)
    sm('F3X_Lens_%s_%s' % (z, st), 'SM_HullBoard_Lens_' + st, st_t)
    if st in ('Hole', 'Fire'):
        sm('F3X_Lens_%s_Off' % z, 'SM_HullBoard_Lens_Off', st_t, hidden=True)

# Hull dial at the console's hull slot (blank plate hidden), needle at half.
con = by_label('FD_Console')
cm = con.get_component_by_class(unreal.StaticMeshComponent)
for c in con.get_components_by_class(unreal.StaticMeshComponent):
    if c.get_name() == 'ConsoleMesh':
        cm = c
    if c.get_name() == 'HullSlotPlate':
        c.set_visibility(False)
        c.set_hidden_in_game(True)
dial = sm('F3X_Dial', 'SM_FlightDeck_DialFace_Hull', cm.get_socket_transform('Slot_HullDial', RTS))
sm('F3X_DialNeedle', 'SM_FlightDeck_DialNeedle', offset(sock(dial, 'Needle'), rot=unreal.Rotator(roll=0, pitch=0, yaw=-135 + 270 * 0.5)))

out('F3X placed: %d actors; wall yaw %.0f; Hole at %s fwd (%.2f, %.2f, %.2f)' % (
    len([a for a in actors() if a.get_actor_label().startswith('F3X_')]), walls['Intact'].get_actor_rotation().yaw,
    hole.translation, fwd.x, fwd.y, fwd.z))
out('Board at %s; lens CabinPort at %s' % (board.get_actor_location(), sock(board, 'Zone_CabinPort').translation))
