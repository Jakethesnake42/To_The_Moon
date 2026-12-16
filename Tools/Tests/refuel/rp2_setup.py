# Stage 5/6 retest setup: Heavy dent threshold 450; BP_FuelPort dial back to the code default (5,0,-38), size 8;
# report DepotSeatPoint / seat rotation; station spout tip back to (55,0,8) on the BP and the placed instance.
import unreal
eal = unreal.EditorAssetLibrary
out = []
def V(x, y, z): return unreal.Vector(x, y, z)
h = unreal.load_asset('/Game/Cargo/Types/DA_CrateType_Heavy')
h.set_editor_property('HardImpactThresholdCmS', 450.0); eal.save_loaded_asset(h, False)
out.append('Heavy threshold %s' % h.get_editor_property('HardImpactThresholdCmS'))
bp = unreal.load_asset('/Game/Preflight/BP_FuelPort'); c = unreal.get_default_object(bp.generated_class())
dr = c.get_editor_property('DialReadout'); dr.set_editor_property('relative_location', V(5, 0, -38)); dr.set_editor_property('world_size', 8.0)
sp = c.get_editor_property('DepotSeatPoint')
out.append('port seat %s rot %s | seatrot %s | dial %s | socket %s' % (sp.get_editor_property('relative_location'), sp.get_editor_property('relative_rotation'),
    c.get_editor_property('DepotNozzleSeatRotation'), dr.get_editor_property('relative_location'), c.get_editor_property('NozzleSocket').get_editor_property('relative_location')))
unreal.BlueprintEditorLibrary.compile_blueprint(bp); eal.save_loaded_asset(bp, False)
sb = unreal.load_asset('/Game/Refuel/BP_FuelPumpStation'); sc = unreal.get_default_object(sb.generated_class())
sc.set_editor_property('NozzleSpoutTipLocal', V(55, 0, 8))
unreal.BlueprintEditorLibrary.compile_blueprint(sb); eal.save_loaded_asset(sb, False)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    lab = a.get_actor_label()
    if lab == 'RP_PumpStation':
        a.set_editor_property('NozzleSpoutTipLocal', V(55, 0, 8)); out.append('station tip %s' % a.get_editor_property('NozzleSpoutTipLocal'))
    if lab == 'PF_FuelPort':
        s = a.get_editor_property('DepotSeatPoint')
        out.append('PF_FuelPort at %s rot %s | seat world %s fwd %s | dial world %s' % (a.get_actor_location(), a.get_actor_rotation(), s.get_world_location(), s.get_forward_vector(), a.get_editor_property('DialReadout').get_world_location()))
les.save_current_level()
unreal.log('RP2SETUP ' + ' || '.join(str(x) for x in out))
