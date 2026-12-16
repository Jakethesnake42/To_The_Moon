# Stage 7d: dump what the passenger setup needs (crate BPs, sockets, mesh sizes, game mode, sounds).
L = []
eal = unreal.EditorAssetLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
def comps(bp):
    r = []
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if o: r.append('%s(%s)' % (o.get_name(), o.get_class().get_name()))
    return r
for p in ['/Game/Cargo/BP_Crate_Small', '/Game/Preflight/BP_CheckButton', '/Game/Preflight/BP_HoldDoor', '/Game/Preflight/BP_LaunchKey']:
    if not eal.does_asset_exist(p):
        L.append('missing ' + p); continue
    bp = unreal.load_asset(p); L.append('%s parent %s comps %s' % (p, bp.generated_class().get_super_class().get_name() if hasattr(bp.generated_class(),'get_super_class') else '?', comps(bp)))
    c = unreal.get_default_object(bp.generated_class())
    for prop in ['CrateMesh', 'MassKg', 'Item', 'SlideSound', 'BangSound', 'LatchSound', 'KeyTurnSound']:
        try: L.append('   %s = %s' % (prop, c.get_editor_property(prop)))
        except Exception as e: pass
for d in ['/Game/Cargo', '/Game/Audio/SFX', '/Game/Characters', '/Game/Mission', '/Game/Blueprints', '/Game/FirstPerson']:
    if eal.does_directory_exist(d):
        L.append('DIR %s: %s' % (d, [x.split('.')[-1] for x in eal.list_assets(d, True, False)][:80]))
# crate type example
t = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_Small')
if t:
    for prop in ['DisplayName', 'DeclaredValue', 'ForfeitFee', 'DeliveryPay', 'bTwoPersonLift', 'bIsLuggage', 'HardImpactThresholdCmS', 'DamagedMaterial', 'DamageSound']:
        L.append('  type.%s = %s' % (prop, t.get_editor_property(prop)))
M = '/Game/Art/FirstPlayable/Meshes/'
for n in ['SM_Cabin_Seat', 'SM_Cabin_Seat_BeltOpen', 'SM_Bag_CarryOn', 'SM_Bag_Suitcase', 'SM_Bag_Trunk', 'SM_Gate_DepartureBoard', 'SM_Gate_BagDropMat', 'SM_Gate_Sign', 'SM_Gate_GibbyPoster', 'SM_Cabin_LuggageRack_Floor', 'SM_Cabin_LuggageRack_Frame', 'SM_Cabin_SeatBeltSign', 'SM_Cabin_SeatBeltSign_FaceOn', 'SM_Pax_Hat_Pillbox']:
    sm = unreal.load_asset(M + n)
    b = sm.get_bounding_box()
    socks = ['%s@%s/%s' % (s.socket_name, s.relative_location, s.relative_rotation) for s in sm.get_sockets_by_tag('')]
    L.append('%s min %s max %s socks %s' % (n, b.min, b.max, socks))
# game mode
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ws = w.get_world_settings()
L.append('world %s gamemode override %s' % (w.get_name(), ws.get_editor_property('default_game_mode')))
gm = unreal.GameMapsSettings.get_global_default_game_mode() if hasattr(unreal.GameMapsSettings, 'get_global_default_game_mode') else None
L.append('global gm %s' % gm)
for x in ar.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine', 'Blueprint'), True):
    s = str(x.package_name)
    if 'GameMode' in s or 'Mannequin' in s or 'Manny' in s: L.append('BP ' + s)
for x in ar.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine', 'SkeletalMesh'), True):
    L.append('SKM ' + str(x.package_name))
for x in ar.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine', 'AnimBlueprint'), True):
    L.append('ABP ' + str(x.package_name))
for x in ar.get_assets_by_class(unreal.TopLevelAssetPath('/Script/ToTheMoon', 'MissionTemplate'), True):
    L.append('TEMPLATE ' + str(x.package_name))
w = None
open('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/px_inspect.txt', 'w').write('\n'.join(L))
out('inspect lines %d' % len(L))
