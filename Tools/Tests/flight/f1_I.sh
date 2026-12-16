#!/bin/bash
# F1 test I: DockNow in Cruise, then a new launch and MissionStart in Cruise; the exterior and nav state must snap.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
M=$(mark); echo "MARK $M"
tail -n +$M $LOG | grep -a -q "Phase 4/9" || true
$B "server|DockNow"; sleep 4; py "f1.navline('I dock'); f1.station('I dock')"; sleep 1
./f1_cap.sh I_docknow >/dev/null
M2=$(mark)
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; waitlog $M2 "Cruise leg" 60; sleep 3
$B "server|MissionStart Cargo"; sleep 3; py "f1.navline('I restart'); f1.station('I restart')"; sleep 1
./f1_cap.sh I_restart >/dev/null
since $M "Exterior\|\[Nav\] .*->\|Mission start\|DockNow\|Docking\|NAV I\|STATION I\|\[Deck\]\|Phase" | grep -o "\].*" | cut -c1-230
echo "CORR $(corr $M)"
