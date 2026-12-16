# Test only (in memory, never saved): add P-05 (seat 3A) and P-06 (seat 3B) to DA_Mission_Passenger's roster (the
# game mode's Passenger template; the class CDO is only the fallback) so a
# Passenger run spawns six; set sys.argv[1] = 'off' to restore the four. Used for the six-looks check.
import sys
cdo = unreal.load_asset('/Game/Passengers/DA_Mission_Passenger')
t = cdo.get_editor_property('passenger_tuning')
r = list(t.get_editor_property('roster'))
r = [e for e in r if str(e.get_editor_property('passenger_id')) not in ('P-05', 'P-06')]
if not (len(sys.argv) > 1 and sys.argv[1] == 'off'):
    for pid, name, short, seat in (('P-05', 'Mrs. Gladys Okafor', 'Okafor', '3A'), ('P-06', 'Mr. Hank Pemberton', 'Pemberton', '3B')):
        e = unreal.PassengerRosterEntry()
        e.set_editor_property('passenger_id', pid); e.set_editor_property('display_name', name)
        e.set_editor_property('short_name', short); e.set_editor_property('assigned_seat', seat)
        r.append(e)
t.set_editor_property('roster', r)
cdo.set_editor_property('passenger_tuning', t)
out('roster now %s' % [str(e.get_editor_property('passenger_id')) + ':' + str(e.get_editor_property('assigned_seat')) for e in cdo.get_editor_property('passenger_tuning').get_editor_property('roster')])
