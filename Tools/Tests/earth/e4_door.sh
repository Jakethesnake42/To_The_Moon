#!/bin/bash
# Earth launch E4 run 5 (2P PIE on Lvl_PassengerRun already running, lag set): a Mixed run on AUTO (crates loose, not
# strapped), passengers seated and belted. The door is unlatched before launch (it shuts by itself at off-block), then
# the host opens it with the inside button during the taxi. Check: "Cargo door open on the takeoff roll" at the roll,
# loose things "Lost on the runway: X", then "Lost in the climb: X", then after Ascent "Lost overboard".
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE4; source mixed/m14_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e1t, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField template"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server',60,-1380,-90)" 0.8
q "d.stop('server'); p.go('server','PF_DoorLatch')" 1.2
q "p.use('server','PF_DoorLatch',1.9)" 2.8
q "d.stop('server'); d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 4
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 60, -1380, -90)" 0.8
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.2
q "p.use('server','PF_DoorButton_Inside',0.2)" 4
q "d.stop('server'); d.teleport('server', 60, -1900, 90); d.set_view('server', -8, 90)" 0.8
cap14 e4_D_taxi_dooropen
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
sleep 6; cap14 e4_D_roll_dooropen
waitlog $R "LIFT-OFF" 40 >/dev/null; sleep 3
cap14 e4_D_climb_dooropen
waitlog $R "Takeoff done" 40 >/dev/null
waitlog $R "overboard\|Ascent ->\|-> Cruise" 40 >/dev/null; sleep 8
$B "server|MissionStatus"; sleep 1
echo "== log"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|Roll consequences\|CARGO DOOR\|Door\|door\|Lost\|lost\|overboard\|Fee recorded\|Phase\|PA\]" | grep -av "Bridge\]\|DoorLamp\|Exterior:" | cut -c12-24,30-260 | head -70
echo "DONE $(mark)"
