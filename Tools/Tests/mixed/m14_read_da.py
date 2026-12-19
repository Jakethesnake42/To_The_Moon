# Mixed runs 14a: print a mission template asset's top-level values and its phase list.
# Set DA (asset path) in the caller line, default the passenger asset.
import unreal

path = globals().get('DA', '/Game/Passengers/DA_Mission_Passenger')
da = unreal.load_asset(path)
out('ASSET %s (%s)' % (path, da.get_class().get_name() if da else None))
if da:
    for p in ('RunType', 'ContractName', 'ContractPayMultiplier', 'StowawayCount', 'StowawayChance', 'BlowoutChance',
              'SoloTimerMultiplier', 'DestinationName'):
        out('  %-22s %s' % (p, da.get_editor_property(p)))
    for i, e in enumerate(da.get_editor_property('Phases')):
        out('  Phases[%d] %-28s timer %s late %s auto %s' % (i, e.get_editor_property('Phase'), e.get_editor_property('TimerSeconds'),
                                                         e.get_editor_property('LateFee'), e.get_editor_property('AutoAdvanceSeconds')))
    pt = da.get_editor_property('PassengerTuning')
    try:
        out('  PassengerClass %s' % pt.get_editor_property('PassengerClass'))
    except Exception as ex:
        out('  PassengerTuning: %s' % ex)
    gm = unreal.load_asset('/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode')
    if gm:
        cdo = unreal.get_default_object(gm.generated_class())
        out('  GameMode MissionTemplates: %s' % [t.get_path_name() if t else None for t in cdo.get_editor_property('MissionTemplates')])
