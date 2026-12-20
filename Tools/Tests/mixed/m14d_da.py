# Mixed runs 14d: DA_Mission_Mixed, Phases[Boarding].TimerSeconds = 250 and Roster P-03 (Kowalski) Freight Id O-01
# (P-02 keeps C-03). Prints the result and saves the asset.
import unreal
path = '/Game/Passengers/DA_Mission_Mixed'
da = unreal.load_asset(path)
phases = list(da.get_editor_property('Phases'))
for i, p in enumerate(phases):
    if p.get_editor_property('Phase') == unreal.MissionPhase.BOARDING:
        out('Phases[%d] Boarding timer before %s' % (i, p.get_editor_property('TimerSeconds')))
        p.set_editor_property('TimerSeconds', 250.0)
        phases[i] = p
da.set_editor_property('Phases', phases)
pt = da.get_editor_property('PassengerTuning')
roster = list(pt.get_editor_property('Roster'))
for i, r in enumerate(roster):
    if str(r.get_editor_property('PassengerId')) == 'P-03':
        r.set_editor_property('FreightId', 'O-01')
        roster[i] = r
pt.set_editor_property('Roster', roster)
da.set_editor_property('PassengerTuning', pt)
for p in da.get_editor_property('Phases'):
    if p.get_editor_property('Phase') == unreal.MissionPhase.BOARDING:
        out('Boarding timer now %s late fee %s' % (p.get_editor_property('TimerSeconds'), p.get_editor_property('LateFee')))
for i, r in enumerate(da.get_editor_property('PassengerTuning').get_editor_property('Roster')):
    out('  Roster[%d] %s %s freight=%s' % (i, r.get_editor_property('PassengerId'), r.get_editor_property('ShortName'), r.get_editor_property('FreightId')))
out('SAVED %s' % unreal.EditorAssetLibrary.save_loaded_asset(da, False))
