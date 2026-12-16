#!/bin/bash
# Retest 7: three bags in the rack, L-01 left on the cabin floor (front of the cabin), Ready: no lost-luggage line,
# HUD "Bags 3/4 in rack (1 loose aboard)". Usage: px_r7_loosebag.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-loose}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
py "px.bag_place('L-01',-60,-1350,50); d.teleport('server',60,-1480,100); d.set_view('server',-30,100); d.teleport('client',-20,-800,-90); d.set_view('client',-15,-90)"; sleep 2.5
$B "server|PaxStatus"; sleep 0.5; $B "server|ManifestStatus"; sleep 0.5
$B "server|ReadyToLaunch"; sleep 2
$B "server|PaxStatus"; sleep 0.5; $B "client|ManifestStatus"; sleep 1
./px_cap.sh r7_loose_bag >/dev/null 2>&1
since $M "lost\|Lost\|luggage\|Bags\|L-01\|loose\|forfeit\|LogMission: Phase\|ManifestStatus" | cut -c1-260
