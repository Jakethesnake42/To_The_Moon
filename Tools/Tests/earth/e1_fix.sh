#!/bin/bash
# Earth launch E1 fix checks (b6e503f, 9b49c2f), 2P PIE on Lvl_CargoRun already running:
# X1 the Door check armed (door unlatched and open, signed) and LaunchNow: the door shuts by itself at once, pops 8 s
#    into Cruise, no "Cargo door open in flight" fee. X2 LaunchNow in Boarding (refused), then the normal way to Launch
#    (launch key): the taxi runs.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
Q="import pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]\|Cmd:" | cut -c12-24,30-330; }
echo "== X1 door armed + LaunchNow"
M=$(mark)
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
q "p.go('client','PF_DoorLatch')" 0.8
q "p.use('client','PF_DoorLatch',1.8)" 2.6
q "p.use('client','PF_DoorButton_Inside',0.2)" 3
$B "server|CheckSign All"; sleep 1
N=$(mark); $B "server|LaunchNow"; sleep 3
waitlog $N "Phase.*Cruise" 30 >/dev/null; C=$(mark)
waitlog $C "popped open" 15 >/dev/null; sleep 1
$B "server|MissionStatus"; sleep 1.5
since $M "door\|Door\|DOOR\|Phase \|Fee recorded\|Fee: \|Ground skipped\|Takeoff\|refused\|Refused" | head -40
echo "== X2 LaunchNow in Boarding, then the key"
M=$(mark)
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|LaunchNow"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark); q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 8
$B "server|ttm.Taxi status" "server|LaunchStatus"; sleep 1.5
since $M "LaunchNow\|Phase \|Taxi\|Ground skipped\|Takeoff\|refused\|Refused\|Launch sequence:\|skip" | head -30
echo "DONE $(mark)"
