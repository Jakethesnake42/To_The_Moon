#!/bin/bash
# Stage 4 U1c + U2: strapped launch, all four unstrapped in Cruise (docking creep per type), MissionNext into the
# approach, then the unload: host opens the door, client carries C-01 to the pad, host carries C-03 (Fragile) and sets
# it down looking at the floor, C-02 / C-04 by CargoToZone, client signs (1 s), receipt, Refuel, crates gone.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-120}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
$A/ar_setup.sh
$B "server|PreflightAllDone"; sleep 2
$B "server|CheckSign All"; sleep 1
M=$(wc -l < $LOG)
$B "server|LaunchNow"
waitlog $M "Phase 4/9: Cruise" 30; sleep 1
for pair in "server PF_TieDown_L1" "client PF_TieDown_R2" "server PF_TieDown_L3" "client PF_TieDown_R1"; do
  set -- $pair
  $B "@py|$P; p.go('$1','$2')"; sleep 1.2
  $B "@py|$P; p.use('$1','$2',1.4)"; sleep 2.2
done
$B "@py|$P; d.teleport('server',-150,-1450,90); d.teleport('client',150,-1450,90)"; sleep 1
$B "server|ManifestStatus" "server|CrateStatus"; sleep 0.5
M2=$(wc -l < $LOG)
$B "server|MissionNext"
waitlog $M2 "Phase 6/9: Arrival" 10
$B "@py|$P; ar.track_dock(13.5, 0.1, tag='dock_all_loose')"
waitlog $M2 "Phase 7/9: Cargo Unload" 20; sleep 1.5
$B "server|CrateStatus"; sleep 0.3
# open the hold
$B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorLatch',1.8)"; sleep 2.6
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.5
# client carries C-01 (Small) to the pad, sets it down looking at the floor
$B "@py|$P; ar.approach('client','C-01')"; sleep 0.5
$B "@py|$P; d.look_at('client','C-01',keep=True)"; sleep 0.5
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 0.8
$B "@py|$P; d._lookers.pop('client',None); ar.route('client',[(0,-650),(0,-480),(0,-300),(-100,180)], then=\"set_down('client')\")"
sleep 1
# host carries C-03 (Fragile) the same way
$B "@py|$P; ar.approach('server','C-03')"; sleep 0.5
$B "@py|$P; d.look_at('server','C-03',keep=True)"; sleep 0.5
$B "@py|$P; d.key('server','LeftMouseButton')"; sleep 0.8
$B "@py|$P; d._lookers.pop('server',None); ar.route('server',[(0,-800),(0,-480),(0,-300),(100,180)], then=\"set_down('server')\")"
for i in $(seq 1 30); do tail -n +$M2 $LOG | grep -q "client route done" && break; sleep 0.5; done; sleep 0.5
$B "@py|$P; ar.sample(('C-01',),2.0,'C-01 set down'); d.key('client','LeftMouseButton')"
for i in $(seq 1 30); do tail -n +$M2 $LOG | grep -q "server route done" && break; sleep 0.5; done; sleep 0.5
$B "@py|$P; ar.sample(('C-03',),2.0,'C-03 set down'); d.key('server','LeftMouseButton')"; sleep 2.5
$B "server|DeliveryStatus" "client|DeliveryStatus"; sleep 0.5
$B "@py|$P; d.teleport('server',-250,-200,60); d.set_view('server',-15,60); d.teleport('client',200,-250,100); d.set_view('client',-15,100)"; sleep 1.2
$A/ar_cap.sh ar1_U2_two_on_pad >/dev/null
$B "server|CargoToZone C-02"; sleep 1; $B "server|CargoToZone C-04"; sleep 2.5
$B "server|DeliveryStatus" "client|DeliveryStatus" "server|CrateStatus"; sleep 0.5
$A/ar_cap.sh ar1_U2_all_on_pad >/dev/null
M3=$(wc -l < $LOG)
$B "@py|$P; p.go('client','AR_SignButton')"; sleep 0.8
$B "@py|$P; p.use('client','AR_SignButton',1.3)"; sleep 2.5
$B "server|DeliveryReceipt" "client|DeliveryReceipt" "server|MissionStatus" "client|MissionStatus"; sleep 1
$B "@py|$P; ar.cond('after sign')"; sleep 0.5
$B "@py|$P; d.teleport('server',-250,-200,60); d.set_view('server',-15,60)"; sleep 1
$A/ar_cap.sh ar1_U2_receipt_refuel >/dev/null
echo "U2 from $M (cruise $M2, sign $M3)"
