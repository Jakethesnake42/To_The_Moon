# Stage 7d assets (editor-operator). Re-runnable: existing assets are updated, not recreated.
# /Game/Passengers: BP_PassengerCharacter, BP_PassengerSeat, BP_DepartureBoard, BP_SeatBeltSign, DA_Mission_Passenger
# /Game/Cargo: DA_CrateType_Bag_{CarryOn,Suitcase,Trunk}, BP_Bag_{CarryOn,Suitcase,Trunk} (duplicates of BP_Crate_Small)
# Sound slots on BP_HoldDoor / BP_LaunchKey. Game mode Mission Templates gets the passenger template.
HAT_LOC = unreal.Vector(12.0, -1.3, -0.3)   # from px_hat.py: level on the head in the idle pose, 12 cm above the head bone
HAT_ROT = unreal.Rotator(roll=-91.0, pitch=-4.2, yaw=76.7)
BOARD_HEADER_Z = 298.0
BOARD_ROWS_Z = 262.0
BOARD_HEADER_COL = unreal.Color(r=32, g=36, b=44, a=255)    # Ink on the Row1 cards
BOARD_ROWS_COL = unreal.Color(r=224, g=86, b=16, a=255)     # deep Shuttle Orange: reads on the Ink face and the cards
L = []
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
P = '/Game/Passengers'
M = '/Game/Art/FirstPlayable/Meshes/'
SFX = '/Game/Audio/SFX/'
def mesh(n): return unreal.load_asset(M + n)
def sfx(n): return unreal.load_asset(SFX + n)
def V(x, y, z): return unreal.Vector(x, y, z)
def R(p, y, r): return unreal.Rotator(roll=r, pitch=p, yaw=y)
INK = unreal.Color(r=32, g=36, b=44, a=255)
if not eal.does_directory_exist(P): eal.make_directory(P)

def get_or_create(path, name, factory, acls):
    full = path + '/' + name
    if eal.does_asset_exist(full):
        return unreal.load_asset(full)
    a = at.create_asset(name, path, acls, factory)
    L.append('created ' + full)
    return a

def bp_of(name, parent, path=P):
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', parent)
    bp = get_or_create(path, name, f, unreal.Blueprint)
    return bp, unreal.get_default_object(bp.generated_class())

def finish(bp, check):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    L.append('%s: %s' % (bp.get_name(), check(cdo)))
    eal.save_loaded_asset(bp, False)

def find_comp(bp, name):
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if o and (o.get_name() == name or o.get_name() == name + '_GEN_VARIABLE'):
            return o
    return None

def add_comp(bp, cls, name, parent_name=None):
    o = find_comp(bp, name)
    if o: return o
    handles = sds.k2_gather_subobject_data_for_blueprint(bp)
    parent = handles[0]
    if parent_name:
        for h in handles:
            x = SDL.get_object(SDL.get_data(h))
            if x and x.get_name() == parent_name: parent = h
    p = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=cls, blueprint_context=bp)
    nh, fail = sds.add_new_subobject(p)
    if fail: L.append('add %s failed: %s' % (name, fail))
    sds.rename_subobject(nh, name)
    return SDL.get_object(SDL.get_data(nh))

def mname(c, comp):
    m = c.get_editor_property(comp).get_editor_property('static_mesh')
    return m.get_name() if m else None

# ---------------- passenger character ----------------
bp, c = bp_of('BP_PassengerCharacter', unreal.PassengerCharacter)
m = c.get_editor_property('Mesh')
m.set_editor_property('skeletal_mesh_asset', unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'))
m.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_BLUEPRINT)
m.set_editor_property('anim_class', unreal.load_asset('/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed').generated_class())
mi = unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Pax_Regolith')
for i in range(m.get_num_materials()):
    m.set_material(i, mi)
c.set_editor_property('HatMeshes', [mesh('SM_Pax_Hat_Pillbox'), mesh('SM_Pax_Hat_Fedora'), mesh('SM_Pax_Hat_SunHat'), mesh('SM_Pax_Hat_Bowler')])
c.set_editor_property('LandSound', sfx('SFX_BraceThunk'))
hat = c.get_editor_property('HatMesh')
hat.set_editor_property('relative_location', HAT_LOC)
hat.set_editor_property('relative_rotation', HAT_ROT)
finish(bp, lambda d: 'skm %s anim %s mats %d hats %d land %s hat %s %s' % (
    d.get_editor_property('Mesh').get_editor_property('skeletal_mesh_asset').get_name(),
    d.get_editor_property('Mesh').get_editor_property('anim_class').get_name() if d.get_editor_property('Mesh').get_editor_property('anim_class') else None,
    d.get_editor_property('Mesh').get_num_materials(), len(d.get_editor_property('HatMeshes')),
    d.get_editor_property('LandSound').get_name() if d.get_editor_property('LandSound') else None,
    d.get_editor_property('HatMesh').get_editor_property('relative_location'), d.get_editor_property('HatMesh').get_editor_property('relative_rotation')))
pax_class = bp.generated_class()

# ---------------- seat ----------------
bp, c = bp_of('BP_PassengerSeat', unreal.PassengerSeat)
sm = c.get_editor_property('SeatMesh'); sm.set_editor_property('static_mesh', mesh('SM_Cabin_Seat'))
c.get_editor_property('SitPoint').set_editor_property('relative_location', V(-3, 0, 92))
lab = c.get_editor_property('SeatLabel')
lab.set_editor_property('relative_location', V(-41.9, 0, 104.5))
lab.set_editor_property('relative_rotation', R(-12, 180, 0))
lab.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
lab.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
lab.set_editor_property('world_size', 6.0)
lab.set_editor_property('text_render_color', INK)
c.set_editor_property('BuckleSound', sfx('SFX_PumpClipClick'))
c.set_editor_property('UnbuckleSound', sfx('SFX_ButtonPress'))
uz = c.get_editor_property('UseZone'); uz.set_editor_property('box_extent', V(34, 32, 45)); uz.set_editor_property('relative_location', V(-8, 0, 60))
finish(bp, lambda d: 'mesh %s sit %s label %s stand %s' % (mname(d, 'SeatMesh'), d.get_editor_property('SitPoint').get_editor_property('relative_location'),
    d.get_editor_property('SeatLabel').get_editor_property('relative_location'), d.get_editor_property('StandOffset')))

# ---------------- departure board (mesh face is +Y in Unreal: the kit is mirrored) ----------------
bp, c = bp_of('BP_DepartureBoard', unreal.DepartureBoard)
c.get_editor_property('BoardMesh').set_editor_property('static_mesh', mesh('SM_Gate_DepartureBoard'))
for comp, z, size, col in (('HeaderText', BOARD_HEADER_Z, 15.0, BOARD_HEADER_COL), ('RowsText', BOARD_ROWS_Z, 11.5, BOARD_ROWS_COL)):
    t = c.get_editor_property(comp)
    t.set_editor_property('relative_location', V(0, 21.5, z)); t.set_editor_property('relative_rotation', R(0, 90, 0))
    t.set_editor_property('world_size', size); t.set_editor_property('text_render_color', col)
c.set_editor_property('BoardingChimeSound', sfx('SFX_PAChime'))
finish(bp, lambda d: 'mesh %s chime %s' % (mname(d, 'BoardMesh'), d.get_editor_property('BoardingChimeSound').get_name()))

# ---------------- seat belt sign (face +Y in Unreal) ----------------
bp, c = bp_of('BP_SeatBeltSign', unreal.SeatBeltSign)
c.get_editor_property('HousingMesh').set_editor_property('static_mesh', mesh('SM_Cabin_SeatBeltSign'))
lamp = c.get_editor_property('LampMesh'); lamp.set_editor_property('static_mesh', mesh('SM_Cabin_SeatBeltSign_FaceOn'))
lamp.set_editor_property('relative_location', V(0, 0.4, 0))
off = add_comp(bp, unreal.StaticMeshComponent, 'FaceOffMesh')
off.set_editor_property('static_mesh', mesh('SM_Cabin_SeatBeltSign_FaceOff'))
off.set_collision_profile_name('NoCollision')
off.set_editor_property('can_ever_affect_navigation', False)
st = c.get_editor_property('SignText'); st.set_editor_property('visible', False)
c.set_editor_property('LightOnSound', sfx('SFX_PAChime'))
finish(bp, lambda d: 'housing %s lamp %s' % (mname(d, 'HousingMesh'), mname(d, 'LampMesh')))

# ---------------- bag crate types + bag Blueprints ----------------
types = {}
for n, disp, forfeit, declared, mass, meshn in (('CarryOn', 'Carry-on', 300, 350, 6.0, 'SM_Bag_CarryOn'), ('Suitcase', 'Suitcase', 350, 400, 14.0, 'SM_Bag_Suitcase'), ('Trunk', 'Trunk', 400, 450, 25.0, 'SM_Bag_Trunk')):
    tp = '/Game/Cargo/Types/DA_CrateType_Bag_' + n
    if eal.does_asset_exist(tp):
        t = unreal.load_asset(tp)
    else:
        t = eal.duplicate_asset('/Game/Cargo/Types/DA_CrateType_Small', tp); L.append('created ' + tp)
    t.set_editor_property('DisplayName', disp); t.set_editor_property('ForfeitFee', forfeit); t.set_editor_property('DeclaredValue', declared)
    t.set_editor_property('DeliveryPay', 0); t.set_editor_property('bIsLuggage', True); t.set_editor_property('bTwoPersonLift', False)
    t.set_editor_property('DamagedMaterial', None)
    eal.save_loaded_asset(t, False)
    L.append('%s: %s forfeit %d declared %d pay %d luggage %s' % (t.get_name(), t.get_editor_property('DisplayName'), t.get_editor_property('ForfeitFee'), t.get_editor_property('DeclaredValue'), t.get_editor_property('DeliveryPay'), t.get_editor_property('bIsLuggage')))
    bpp = '/Game/Cargo/BP_Bag_' + n
    if not eal.does_asset_exist(bpp):
        eal.duplicate_asset('/Game/Cargo/BP_Crate_Small', bpp); L.append('created ' + bpp)
    bp = unreal.load_asset(bpp); c = unreal.get_default_object(bp.generated_class())
    smesh = mesh(meshn)
    c.get_editor_property('CrateMesh').set_editor_property('static_mesh', smesh)
    c.set_editor_property('MassKg', mass)
    ci = find_comp(bp, 'CargoItem'); ci.set_editor_property('CrateType', t)
    b = smesh.get_bounding_box()
    g = c.get_editor_property('Grabbable')
    g.set_editor_property('GrabPoints', [V((b.min.x + b.max.x) / 2, (b.min.y + b.max.y) / 2, b.max.z * 0.6)])
    tag = add_comp(bp, unreal.TextRenderComponent, 'TagText')
    so = smesh.find_socket('Tag')
    tag.set_editor_property('relative_location', so.relative_location + V(0, 0, 0.3))
    tag.set_editor_property('relative_rotation', so.relative_rotation)
    tag.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
    tag.set_editor_property('vertical_alignment', unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    tag.set_editor_property('world_size', 2.5); tag.set_editor_property('text_render_color', INK)
    tag.set_editor_property('text', 'L-00<br>OWNER')
    tag.set_collision_profile_name('NoCollision')
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    d = unreal.get_default_object(bp.generated_class())
    L.append('%s: mesh %s mass %s type %s grab %s' % (bp.get_name(), mname(d, 'CrateMesh'), d.get_editor_property('MassKg'), find_comp(bp, 'CargoItem').get_editor_property('CrateType').get_name(), d.get_editor_property('Grabbable').get_editor_property('GrabPoints')))
    eal.save_loaded_asset(bp, False)

# ---------------- sound slots on the door and key Blueprints (both levels) ----------------
bp = unreal.load_asset('/Game/Preflight/BP_HoldDoor'); c = unreal.get_default_object(bp.generated_class())
c.set_editor_property('SlideSound', sfx('SFX_HoldDoorSlide')); c.set_editor_property('BangSound', sfx('SFX_HoldDoorBang')); c.set_editor_property('LatchSound', sfx('SFX_HoldDoorLatch'))
finish(bp, lambda d: 'slide %s bang %s latch %s' % (d.get_editor_property('SlideSound').get_name(), d.get_editor_property('BangSound').get_name(), d.get_editor_property('LatchSound').get_name()))
bp = unreal.load_asset('/Game/Preflight/BP_LaunchKey'); c = unreal.get_default_object(bp.generated_class())
c.set_editor_property('KeyTurnSound', sfx('SFX_KeyTurn'))
finish(bp, lambda d: 'key %s' % d.get_editor_property('KeyTurnSound').get_name())

# ---------------- mission template ----------------
tp = P + '/DA_Mission_Passenger'
if eal.does_asset_exist(tp):
    t = unreal.load_asset(tp)
else:
    f = unreal.DataAssetFactory(); f.set_editor_property('data_asset_class', unreal.MissionTemplate)
    t = at.create_asset('DA_Mission_Passenger', P, unreal.MissionTemplate, f); L.append('created ' + tp)
t.set_editor_property('RunType', unreal.MissionRunType.PASSENGER)
t.set_editor_property('ContractName', 'Depot Shuttle 001')
pt = t.get_editor_property('PassengerTuning'); pt.set_editor_property('PassengerClass', pax_class); t.set_editor_property('PassengerTuning', pt)
eal.save_loaded_asset(t, False)
pt = t.get_editor_property('PassengerTuning')
L.append('template %s run %s contract %s phases %d roster %d class %s fare %s' % (t.get_name(), t.get_editor_property('RunType'), t.get_editor_property('ContractName'), len(t.get_editor_property('Phases')), len(pt.get_editor_property('Roster')), pt.get_editor_property('PassengerClass').get_name(), pt.get_editor_property('Fare')))
gmbp = unreal.load_asset('/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode'); gm = unreal.get_default_object(gmbp.generated_class())
lst = list(gm.get_editor_property('MissionTemplates'))
if t not in lst:
    lst.append(t); gm.set_editor_property('MissionTemplates', lst)
    unreal.BlueprintEditorLibrary.compile_blueprint(gmbp); eal.save_loaded_asset(gmbp, False)
L.append('game mode templates %s' % [x.get_name() for x in unreal.get_default_object(gmbp.generated_class()).get_editor_property('MissionTemplates') if x])
out('PX ASSETS\n' + '\n'.join(L))
