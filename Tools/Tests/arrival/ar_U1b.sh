#!/bin/bash
# Stage 4 U1b + U5 (launch dents): launch with all four crates loose (LaunchNow, no straps) and count dents, then in
# Cruise put the crates back mid-hold (server resets, no dent), MissionNext into the approach and track the docking
# creep of every type, the clunk and the camera.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
waitlog() { local n=$1 pat=$2 t=${3:-120}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
$A/ar_setup.sh
$B "@py|$P; d.teleport('server',0,-1350,90); d.teleport('client',100,-1350,90)"; sleep 1
M=$(wc -l < $LOG)
$B "@py|$P; ar.track_dock(13.5, 0.1, tag='launch_loose')" "server|LaunchNow"
waitlog $M "Phase 4/9: Cruise" 30; sleep 2
$B "server|CrateStatus" "client|CrateStatus" "server|ManifestStatus"; sleep 0.5
$A/ar_cap.sh ar1_U5_after_loose_launch >/dev/null
$B "@py|import pf_driver as p; p.place('C-01',-120,-700); p.place('C-02',120,-700,90); p.place('C-03',-120,-950,90); p.place('C-04',100,-1000,90)"; sleep 2
$B "@py|$P; d.teleport('server',-150,-1350,90); d.teleport('client',150,-1350,90)"; sleep 1
$B "server|CrateStatus"; sleep 0.5
M2=$(wc -l < $LOG)
$B "server|MissionNext"
waitlog $M2 "Phase 6/9: Arrival" 10
$B "@py|$P; ar.track_dock(13.5, 0.1, tag='dock_loose')"
waitlog $M2 "Phase 7/9: Cargo Unload" 20; sleep 2
$B "server|CrateStatus" "client|CrateStatus"; sleep 0.5
$A/ar_cap.sh ar1_U1b_after_docking_loose >/dev/null
echo "U1b from $M (cruise reset at $M2)"
