#!/bin/bash
# Retest 10d (dawdle give-up): P-01 penned in the aisle at (0,-1000) by bags in front and behind, PaxDawdle P-01.
# Pass: stuck on the way to the dawdle point twice -> "gives up on dawdling (stuck); heading to the seat", then backed-off
# stuck lines; bags cleared -> walks to 1A and sits. Usage: px_r10_dawdlegiveup.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-giveup}
M=$(mark); echo "MARK $M"
loadpx
$B "server|Log LogPassengers Verbose"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 1.2
$B "server|PaxToGate P-01"; sleep 0.8
py "d.teleport('server',150,-1480,90); d.teleport('client',250,-200,-90); px.bag_place('L-04',0,-1085,50); px.bag_place('L-01',-50,-1085,50); px.bag_place('L-02',-30,-915,50); px.bag_place('L-03',30,-915,50); px.place('P-01',0,-1000,125,-90)"; sleep 1.2
$B "server|PaxDawdle P-01"
py "px.track(('P-01',), 40, 0.5, 'giveup $T')"; sleep 26
py "px.state('penned $T'); px.bag_place('L-04',300,300,60); px.bag_place('L-01',380,300,60); px.bag_place('L-02',460,300,60); px.bag_place('L-03',540,300,60)"; sleep 15
$B "server|PaxStatus"; sleep 1
since $M "LogPassengers.*Ploom\|TRACK\|  P-01\|PaxDawdle\|PaxToGate\|PaxStatus:   P-01" | sed 's/ meshrot.*//' | cut -c1-240
echo "CORR $(corr $M)"
