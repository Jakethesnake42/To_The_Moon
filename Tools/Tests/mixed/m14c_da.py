# Mixed runs 14c: DA_Mission_Mixed, Passenger Tuning, Roster[1] (P-02 Vandersnoot) gets Freight Id C-03. Prints the
# roster's ids and freight ids and the Passengers|Freight tuning fields, then saves the asset.
import unreal

path = '/Game/Passengers/DA_Mission_Mixed'
da = unreal.load_asset(path)
pt = da.get_editor_property('PassengerTuning')
roster = list(pt.get_editor_property('Roster'))
e = roster[1]
out('ROSTER[1] before: %s %s freight=%s' % (e.get_editor_property('PassengerId'), e.get_editor_property('ShortName'), e.get_editor_property('FreightId')))
e.set_editor_property('FreightId', 'C-03')
roster[1] = e
pt.set_editor_property('Roster', roster)
da.set_editor_property('PassengerTuning', pt)
pt = da.get_editor_property('PassengerTuning')
for i, r in enumerate(pt.get_editor_property('Roster')):
    out('  Roster[%d] %s %s seat %s freight=%s' % (i, r.get_editor_property('PassengerId'), r.get_editor_property('ShortName'), r.get_editor_property('AssignedSeat'), r.get_editor_property('FreightId')))
for p in ('FreightWorryDelta', 'FreightWorryTickSeconds', 'FreightWorryCapPerTrip', 'FreightIntactDelta', 'FreightBadReceiptMood',
          'FreightCheckRollChance', 'FreightRollMinSeconds', 'FreightRollMaxSeconds', 'FreightIgnoreSeconds', 'FreightCooldownSeconds', 'FreightSlideCm'):
    out('  %-24s %s' % (p, pt.get_editor_property(p)))
out('SAVED %s' % unreal.EditorAssetLibrary.save_loaded_asset(da, False))
