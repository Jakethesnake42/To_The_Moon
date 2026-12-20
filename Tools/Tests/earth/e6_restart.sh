#!/bin/bash
# Earth launch E6 recheck (e0e9b1b): a jump back after the gate restarts the mission through MissionStart. 2P PIE running,
# lag set, the level for RUN loaded. RUN=Passenger|Cargo, TO=Boarding|PreflightChecks. To Cruise by LaunchNow, MissionJump
# $TO, then at 4 s and 30 s: e6t.state, the roster, MissionStatus (fees), ChecklistStatus, PaxStatus, door shots.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
RUN=${RUN:-Passenger}; TO=${TO:-Boarding}; T=$(echo "${RUN}_${TO}" | tr 'A-Z' 'a-z')
roster() { q "[e6t.log('ROSTER %s %s: %d %s' % ('$1', w, len(l), sorted(l))) for w in ('server','client') for l in [[a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.PassengerCharacter) if not a.get_editor_property('hidden')]]]" 0.8; }
status() { $B "server|MissionStatus" >/dev/null; $B "server|ChecklistStatus" >/dev/null; [ "$RUN" = "Passenger" ] && $B "server|PaxStatus" >/dev/null; sleep 1.5; }
M=$(mark); echo "MARK $M RUN $RUN TO $TO"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 3
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
[ "$RUN" = "Passenger" ] && { $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; }
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
# a fee to clear: the gyro off after signing (the rough ride bills when Launch is left)
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6; q "d.teleport('server', -120, -2720, -90)" 0.8
q "p.aim('server','PF_GyroToggle')" 1.0; q "p.use('server','PF_GyroToggle')" 1.5
L=$(mark); $B "server|LaunchNow"; waitlog $L "Phase [0-9]*/[0-9]*: Cruise" 150 >/dev/null; sleep 4
B0=$(mark); [ "$RUN" = "Passenger" ] && roster cruise; status
J=$(mark); echo "JUMP $J"; $B "server|MissionJump $TO"; sleep 4
q "e6t.state('after jump')" 0.5
q "d.teleport('server', 0, -2300, 90); d.teleport('client', 0, -2300, 90)" 0.8
q "d.teleport('server', 0, -900, 90)" 1; q "d.look_at('server', (0, -300, 140), keep=True)" 1.5
q "d.teleport('client', -40, -2640, -90); d.look_at('client', (0, -6000, 100), keep=True)" 1.5
cap4 e6R_${T}_4s
sleep 26; S=$(mark); [ "$RUN" = "Passenger" ] && roster after30s; status; cap4 e6R_${T}_30s
echo "== before the jump"; tail -n +$B0 $LOG | head -n $((J-B0)) | grep -a "Display: \[Server.*\(Phase\|Fees\)\|PaxStatus: \(Passengers\|Cabin\)\|E6T\] ROSTER\|Checklist [0-9]" | cut -c40-300 | head -8
echo "== jump"; tail -n +$J $LOG | head -n $((S-J)) | grep -a "MissionJump\|restarting\|MissionStart\|Jumped back\|-> Parked\|Phase [0-9]\|New passenger manifest\|Boarding open\|manifest\|Manifest\|Exterior:\|door\|Door\|E6T\] STATE\|Error" | grep -av "Bridge\]\|Display:" | cut -c12-24,30-300 | head -40
echo "== 30 s after"; tail -n +$S $LOG | grep -a "Display: \[Server\|PaxStatus: \(Passengers\|Cabin\)\|E6T\] ROSTER\|  Fee:\|Bags" | grep -av "Bridge\]\|PaxStatus:   P-" | cut -c40-330 | head -20
echo "DONE $(mark)"
