#!/bin/bash
# Stage 4 U9 at Net PktLag=200 / PktLoss=2 on both machines: the client holds C-02 through the docking (jitter of the
# held crate on its own screen + server/client gaps), depot switch on both, a dent stamped on both, both players hold
# the sign button (one receipt), the client's 3 s hold completes. Then lag back to 0.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-60}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
$B "@py|import importlib, ar; importlib.reload(ar)"; sleep 0.5
M0=$(wc -l < $LOG)
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1
$B "server|PreflightAllDone"; sleep 1.5
$B "server|MissionJump Cruise"; sleep 1.5
$S/net_lag.sh 200 2; sleep 1
# client unstraps C-02 and picks it up; C-01 unstrapped by the host and left loose
$B "@py|$P; p.go('server','PF_TieDown_L1'); p.go('client','PF_TieDown_R2')"; sleep 1.5
$B "@py|$P; p.use('server','PF_TieDown_L1',1.5)"; sleep 0.4
$B "@py|$P; p.use('client','PF_TieDown_R2',1.6)"; sleep 3
$B "@py|$P; ar.approach('client','C-02',115)"; sleep 1.2
$B "@py|$P; d.look_at('client','C-02',keep=True)"; sleep 0.8
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 1.5
$B "@py|$P; d._lookers.pop('client',None); d.set_view('client',-10,-90)"; sleep 1
M=$(wc -l < $LOG); $B "server|MissionNext"
waitlog $M "Phase 6/9: Arrival" 10
$B "@py|$P; ar.held_jitter('client','C-02',13.0,'lag200 docking'); ar.track_dock(13.0, 0.1, ids=('C-01','C-02'), tag='lag200_dock')"
waitlog $M "Server\] Exterior: Depot" 15; sleep 0.25
$A/ar_cap.sh ar1_U9_lag200_depot_switch >/dev/null
waitlog $M "Phase 7/9: Cargo Unload" 10; sleep 1.5
$B "server|CrateDamage C-03"; sleep 1.5
$B "server|CrateStatus" "client|CrateStatus" "@py|$P; ar.cond('lag200 after CrateDamage')"; sleep 1
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 1
$B "server|CargoToZone C-01" ; sleep 1; $B "server|CargoToZone C-02"; sleep 1; $B "server|CargoToZone C-03"; sleep 2
# both players hold the sign button: 1 undelivered (C-04 still strapped) -> 3 s; same moment
$B "@py|$P; p.go('server','AR_SignButton'); d.teleport('client',320,180,90)"; sleep 1.5
$B "@py|$P; d.look_at('client',(320,300,146),keep=True); p.aim('server','AR_SignButton')"; sleep 1
M3=$(wc -l < $LOG)
$B "@py|$P; d.key('server','E',3.6); d.key('client','E',3.6)"; sleep 1.5
$A/ar_cap.sh ar1_U9_lag200_both_hold_sign >/dev/null; sleep 3.5
$B "server|DeliveryReceipt" "client|DeliveryReceipt" "server|MissionStatus"; sleep 1.5
$A/ar_cap.sh ar1_U9_lag200_receipt >/dev/null
$S/net_lag.sh 0 0; sleep 1
echo "U9 from $M0 (dock $M, sign $M3)"
