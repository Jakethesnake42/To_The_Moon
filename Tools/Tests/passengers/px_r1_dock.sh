#!/bin/bash
# Retest 1 (docking clunk), run during Cruise: everyone seated and belted except P-01 (1A, unbelted); waits for Arrival,
# tracks server vs client through the brake and the clunk. Usage: px_r1_dock.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-dock}
M=$(mark); echo "MARK $M"
loadpx
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|PaxBelt All"; sleep 0.4; $B "server|PaxUnbelt P-01"; sleep 0.5
py "d.teleport('server',60,-1420,100); d.set_view('server',-25,100); d.teleport('client',-60,-860,-80); d.set_view('client',-20,-80)"
for i in $(seq 1 120); do since $M "Phase .*Arrival" | grep -q . && break; sleep 0.5; done
since $M "Phase .*Arrival"
py "px.looks('arrival start $T')"
py "px.track(('P-01','P-02','P-03','P-04'), 30, 0.25, 'dock $T')"
sleep 31
py "px.state('after dock $T')"; sleep 1
since $M "\[Pax\]\|LogPassengers.*\(thrown\|knocked\)\|TRACK\|  P-0.:\|LogMission: Phase\|lunk\|LOOKS\| sign lamp\| belts " | sed 's/ meshrot.*//' | cut -c1-260
echo "CORR $(corr $M)"
