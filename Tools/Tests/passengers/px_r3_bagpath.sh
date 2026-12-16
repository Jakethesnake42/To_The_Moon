#!/bin/bash
# Retest 3: a trunk in the aisle and a suitcase in the doorway path; P-03 released from the gate walks to 2A.
# Pass: never stands on a bag (z stays ~125 near the bags). Usage: px_r3_bagpath.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-bag}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
py "d.teleport('server',150,-1450,90); d.teleport('client',250,-200,-90); px.bag_place('L-04',0,-850,50); px.bag_place('L-02',-20,-480,50)"; sleep 1.5
$B "server|PaxRelease P-03"
py "px.track(('P-03',), 30, 0.1, 'bagpath $T')"; sleep 31
py "px.state('after bag $T')"; sleep 0.5
py "px.bagtrack(0.3, 0.05, 'bags $T')"; sleep 1
$B "server|PaxStatus"; sleep 1
since $M "TRACK\|  P-03\|stuck\|re-path\|gives up\|dawdl\|LogPassengers.*Kowalski\|BAGTRACK\|  L-0\|bag L" | sed 's/ meshrot.*//' | cut -c1-260
