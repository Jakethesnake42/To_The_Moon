#!/bin/bash
# Stage 4 U1: clean run to the depot. Everything strapped but C-04 (loose), host turns the key, Cruise runs 45 s by
# itself, docking tracked at 0.1 s (crate creep, tilt, camera offsets), host opens the door during the approach.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-120}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
$A/ar_setup.sh
$B "server|PreflightAllDone"; sleep 2
$B "server|CheckSign All" "server|ManifestStatus"; sleep 1
$B "@py|$P; d.teleport('client',0,-900,90); p.go('server','PF_LaunchKey')"; sleep 1.2
$B "@py|$P; d.set_view('client',-5,90)"; sleep 0.2
M=$(wc -l < $LOG)
$B "@py|$P; p.use('server','PF_LaunchKey',1.4)"
waitlog $M "Phase 4/9: Cruise" 40
sleep 3
$B "@py|$P; d.teleport('server',-120,-560,90); d.set_view('server',0,90)"; sleep 1.5
$A/ar_cap.sh ar1_U1_cruise_countdown >/dev/null
$B "server|ArrivalStatus" "client|ArrivalStatus"; sleep 0.5
# loose crates for the docking: unstrap C-01 (L1, host) and C-04 (R1, client) during Cruise
$B "@py|$P; p.go('server','PF_TieDown_L1'); p.go('client','PF_TieDown_R1')"; sleep 1
$B "@py|$P; p.use('server','PF_TieDown_L1',1.4); p.use('client','PF_TieDown_R1',1.4)"; sleep 2.5
$B "@py|$P; d.teleport('client',0,-1000,90); d.set_view('client',-5,90); d.teleport('server',-120,-560,90)"; sleep 1
$B "server|ManifestStatus"
waitlog $M "Phase 6/9: Arrival" 70
$B "@py|$P; ar.track_dock(14.5, 0.1)"
sleep 0.3
$B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorLatch',1.8)"; sleep 2.6
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 1.2
$B "@py|$P; d.teleport('server',60,-600,90); d.set_view('server',-5,90)"; sleep 1
$A/ar_cap.sh ar1_U1_docking_brake >/dev/null
$B "server|ArrivalStatus" "client|ArrivalStatus"
waitlog $M "Server\] Exterior: Depot" 20; sleep 0.6
$A/ar_cap.sh ar1_U1_depot_T9 >/dev/null
waitlog $M "Phase 7/9: Cargo Unload" 10; sleep 1
$B "server|MissionStatus" "server|DeliveryStatus" "client|DeliveryStatus" "server|CrateStatus" "server|ArrivalStatus"; sleep 0.5
$A/ar_cap.sh ar1_U1_cargo_unload >/dev/null
echo "U1 done from line $M"
