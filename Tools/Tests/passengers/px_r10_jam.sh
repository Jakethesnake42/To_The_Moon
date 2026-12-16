#!/bin/bash
# Retest 10c (luggage jam): bags across the aisle between the row-3 seats; P-01 released from the gate walks to 1A and jams.
# Pass: stuck lines back off (~2, 6, 14 s, then every 8 s), "Someone's luggage is in the aisle!" once; after the bags are
# cleared she walks on and sits in 1A. Usage: px_r10_jam.sh [tag] [jam_secs]
cd $(dirname $0); source px_lib.sh
T=${1:-jam}; JAM=${2:-45}
M=$(mark); echo "MARK $M"
loadpx
$B "server|Log LogPassengers Verbose"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 1.5
py "d.teleport('server',150,-1450,90); d.teleport('client',250,-200,-90); px.bag_place('L-04',0,-950,50); px.bag_place('L-01',-55,-950,50); px.bag_place('L-02',55,-950,50)"; sleep 1
$B "server|PaxRelease P-01"
py "px.track(('P-01',), $((JAM+20)), 0.5, 'jam $T')"; sleep $JAM
py "px.state('jam before clear $T'); px.bag_place('L-04',300,300,60); px.bag_place('L-01',380,300,60); px.bag_place('L-02',460,300,60)"; sleep 20
$B "server|PaxStatus"; sleep 1
since $M "LogPassengers.*Ploom\|TRACK\|  P-01\|PaxRelease\|bag L\|PaxStatus:   P-01" | sed 's/ meshrot.*//' | cut -c1-240
echo "CORR $(corr $M)"
