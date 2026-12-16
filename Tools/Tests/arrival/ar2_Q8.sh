#!/bin/bash
# Stage 4 retest Q8: quick clean full run. Boarding (debug load + Ready), PreflightAllDone (all strapped), host turns
# the launch key, Cruise 45 s by itself, docking, host opens the door, crates onto the pad (CargoToZone All),
# the client holds the sign button (1 s), Refuel. Then grep the run for errors and warnings.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-120}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
M0=$(wc -l < $LOG)
$A/ar_setup.sh
$B "server|PreflightAllDone"; sleep 2
$B "server|CheckSign All" "server|ManifestStatus"; sleep 1
$B "@py|$P; d.teleport('client',0,-900,90); p.go('server','PF_LaunchKey')"; sleep 1.2
M=$(wc -l < $LOG)
$B "@py|$P; p.use('server','PF_LaunchKey',1.4)"
waitlog $M "Phase 4/9: Cruise" 40
sleep 2; $A/ar_cap.sh ar2_Q8_cruise >/dev/null
waitlog $M "Phase 6/9: Arrival" 70
$B "@py|$P; ar.track_dock(14.0, 0.1)"; sleep 0.3
$B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorLatch',1.8)"; sleep 2.6
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 1.2
waitlog $M "Server\] Exterior: Depot" 20; sleep 0.6
$A/ar_cap.sh ar2_Q8_depot >/dev/null
waitlog $M "Phase 7/9: Cargo Unload" 15; sleep 1
$B "server|CargoToZone All"; sleep 3
$B "server|DeliveryStatus"; sleep 0.5
$B "@py|$P; p.go('client','AR_SignButton'); d.teleport('server',150,150,90)"; sleep 1.5
$B "@py|$P; p.use('client','AR_SignButton',1.5)"; sleep 0.9
$A/ar_cap.sh ar2_Q8_client_signs >/dev/null
waitlog $M "Phase 8/9: Refuel" 10; sleep 1
$B "server|DeliveryReceipt" "client|DeliveryReceipt" "server|MissionStatus" "client|MissionStatus"; sleep 1
$A/ar_cap.sh ar2_Q8_refuel >/dev/null
echo "Q8 from $M0 (launch $M)"
