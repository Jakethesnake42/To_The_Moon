#!/bin/bash
# Retest 8a: in Pre-flight, a passenger stands between the client and the SEAT BELTS check button, and one between the
# host and the launch key; both Use presses must reach the control (signed / key turned). Usage: px_r8_useblock.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-useblock}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PaxToGate P-03"; sleep 0.4; $B "server|PaxToGate P-04"; sleep 0.5
py "px.place('P-03',-115,-1250,125,0); px.place('P-04',-52,-1392,125,90); d.teleport('client',-25,-1250,180); d.teleport('server',-52,-1300,-90)"; sleep 1.5
py "px.state('blockers $T')"; sleep 0.3
py "p.use('client','PF_Check_SeatBelts',1.2)"; sleep 2.5
py "p.probe('client'); p.release_aim('client')"; sleep 0.3
py "p.use('server','PF_LaunchKey',0.6)"; sleep 2
py "p.probe('server'); p.release_aim('server')"; sleep 0.5
py "px.state('after use $T')"; sleep 0.3
$B "server|ChecklistStatus"; sleep 1
since $M "Use \|PROBE\|signed\|Sign\|LaunchKey\|key\|P-03 at\|P-04 at\|ChecklistStatus\|LogMission: Phase" | sed 's/ meshrot.*//' | grep -v "Bridge\]" | cut -c1-240
