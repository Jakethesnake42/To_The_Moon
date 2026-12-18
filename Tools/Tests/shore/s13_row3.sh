#!/bin/bash
# Stage 13: row 3 at shore leave (PIE 2P, Lvl_PassengerRun). Swaps the seat ids on the server (1A<->3A, 1B<->3B) so
# Ploom and Vandersnoot sit in row 3, then: seated -> Shore Leave (they stand up in the cockpit doorway and must walk
# out), horn with all Back (they must sit in row 3), "All aboard!" -> Refuel.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
$B "server|log LogPassengers Verbose"
py "seats={str(a.get_editor_property('seat_id')): a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.PassengerSeat)}; sw={'1A':'3A','3A':'1A','1B':'3B','3B':'1B'}; [seats[k].set_editor_property('seat_id', unreal.Name(v)) for k,v in sw.items()]; s13.log('SEATSWAP %s' % sorted((str(a.get_actor_label()), str(a.get_editor_property('seat_id'))) for a in seats.values()))"
M0=$(mark); $B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|MissionJump ShoreLeave"; py "s13.paxtrack(30,2.0,'R3O')"; sleep 34
echo "--- walk out"; tail -n +$M0 $LOG | grep -a "SEATSWAP\|sets off\|off the NavMesh\|stuck\|no way\|PT R3O" | grep -av Bridge | cut -c30-230 | head -30
$B "server|PaxAshore All"; sleep 2
M1=$(mark); $B "server|PaxBehaviour All Back"; sleep 0.3; $B "server|ShoreHorn"; sleep 0.5; py "s13.paxtrack(30,2.5,'R3B')"
waitlog $M1 "All aboard!" 60 >/dev/null; sleep 14; py "s13.paxpos('server','r3end')"; sleep 1
echo "--- walk back"; tail -n +$M1 $LOG | grep -a "sat in\|off the NavMesh\|stuck\|All aboard\|Phase 9\|PT R3B\|PAXPOS r3end" | grep -av Bridge | cut -c30-230 | head -30
