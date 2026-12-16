#!/bin/bash
# Retest 1 (launch): P-01 in 1A and P-02 in 1B unbelted, P-03 standing against the port hull wall, P-04 standing next to
# the rack; bags in the rack; Ready, all checks done, LaunchNow. Tracks server vs client for 22 s. Usage: px_r1_launch.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-r1}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|PaxUnbelt P-01"; sleep 0.4; $B "server|PaxUnbelt P-02"; sleep 0.4
$B "server|PaxStand P-03"; sleep 0.4; $B "server|PaxStand P-04"; sleep 1.5
py "px.place('P-03',-163,-800,125,-90); px.place('P-04',100,-740,125,-90); d.teleport('server',-120,-1450,70); d.set_view('server',-15,70); d.teleport('client',-60,-460,-90); d.set_view('client',-12,-90)"
sleep 1.5
py "px.state('before launch $T')"; sleep 0.5
$B "server|LaunchNow"
py "px.track(('P-01','P-02','P-03','P-04'), 22, 0.25, 'launch $T')"
sleep 23
py "px.state('after launch $T')"; sleep 1
$B "server|PaxStatus"; sleep 1
since $M "\[Pax\]\|LogPassengers.*\(thrown\|landed\|throw\|slide\|teleport\|free floor\|Falling\|tumble\)\|TRACK\|  P-0\|LogMission: Phase\|Error\|PaxStatus" | sed 's/ meshrot.*//' | cut -c1-260
echo "CORR $(corr $M)"
