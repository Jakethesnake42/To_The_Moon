# Mixed runs 14b: DA_Mission_Mixed loses its Shore Leave phase (shore leave runs inside the Turnaround) and gets the
# shore clock (ShoreClockSeconds 300, ShoreClockLateFee 200). Prints the result and saves the asset.
import unreal

path = '/Game/Passengers/DA_Mission_Mixed'
da = unreal.load_asset(path)
phases = list(da.get_editor_property('Phases'))
before = [str(e.get_editor_property('Phase')) for e in phases]
out('BEFORE %d: %s' % (len(phases), before))
keep = [e for e in phases if 'SHORE' not in str(e.get_editor_property('Phase')).upper()]
if len(keep) != len(phases):
    da.set_editor_property('Phases', keep)
da.set_editor_property('ShoreClockSeconds', 300.0)
da.set_editor_property('ShoreClockLateFee', 200)
for i, e in enumerate(da.get_editor_property('Phases')):
    out('  Phases[%d] %-28s timer %s late %s auto %s' % (i, e.get_editor_property('Phase'), e.get_editor_property('TimerSeconds'),
                                                     e.get_editor_property('LateFee'), e.get_editor_property('AutoAdvanceSeconds')))
out('  ShoreClockSeconds %s  ShoreClockLateFee %s  RunType %s  x%s  %s' % (
    da.get_editor_property('ShoreClockSeconds'), da.get_editor_property('ShoreClockLateFee'), da.get_editor_property('RunType'),
    da.get_editor_property('ContractPayMultiplier'), da.get_editor_property('ContractName')))
out('SAVED %s' % unreal.EditorAssetLibrary.save_loaded_asset(da, False))
