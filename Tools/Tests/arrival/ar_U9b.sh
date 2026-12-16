#!/bin/bash
# Stage 4 U9b: the client holds C-02 through the docking at Net PktLag=200 / PktLoss=2 (unstrap and grab at 0 ms first).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-60}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
M0=$(wc -l < $LOG)
$A/ar_setup.sh
$B "server|PreflightAllDone"; sleep 1.5
$B "server|MissionJump Cruise"; sleep 1.5
$B "@py|$P; p.go('server','PF_TieDown_L1')"; sleep 1.2
$B "@py|$P; p.use('server','PF_TieDown_L1',1.5)"; sleep 2.2
$B "@py|$P; p.go('client','PF_TieDown_R2')"; sleep 1.2
$B "@py|$P; p.use('client','PF_TieDown_R2',1.5)"; sleep 2.2
$B "@py|$P; d.teleport('server',-150,-1450,90); ar.approach('client','C-02',115)"; sleep 1.0
$B "@py|$P; d.look_at('client','C-02',keep=True)"; sleep 0.6
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 1.2
$B "@py|$P; d._lookers.pop('client',None); d.set_view('client',-10,-90)"; sleep 0.5
$B "server|ManifestStatus"; sleep 0.3
$S/net_lag.sh 200 2; sleep 2
M=$(wc -l < $LOG); $B "server|MissionNext"
waitlog $M "Phase 6/9: Arrival" 10
$B "@py|$P; ar.held_jitter('client','C-02',13.0,'lag200 docking held'); ar.track_dock(13.0, 0.1, ids=('C-01','C-02'), tag='lag200_dock_held')"
sleep 4; $A/ar_cap.sh ar1_U9_lag200_held_crate_brake >/dev/null
waitlog $M "Phase 7/9: Cargo Unload" 15; sleep 1.5
$S/net_lag.sh 0 0; sleep 1
echo "U9b from $M0 (dock $M)"
