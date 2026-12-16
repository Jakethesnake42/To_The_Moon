#!/bin/bash
# Retest 10a (bug A, stuck short of 1A): MissionStart, P-01 aboard, PaxDawdle P-01, she dawdles then walks to 1A.
# Pass: "sat in 1A (own seat)" ~1 s after the walk ends, no "is stuck ... re-pathing" loop. Usage: px_r10_seat1a.sh [tag] [secs]
cd $(dirname $0); source px_lib.sh
T=${1:-seat1a}; SECS=${2:-45}
M=$(mark); echo "MARK $M"
loadpx
$B "server|Log LogPassengers Verbose"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard P-01"; sleep 1.0
py "d.teleport('server',150,-1450,90); d.teleport('client',250,-200,-90)"; sleep 1
$B "server|PaxStand P-01" "server|PaxDawdle P-01"
py "px.track(('P-01',), $SECS, 0.5, 'seat1a $T')"; sleep $((SECS+1))
$B "server|PaxStatus"; sleep 1
since $M "LogPassengers.*Ploom\|TRACK\|  P-01\|PaxDawdle\|PaxStatus:   P-01" | sed 's/ meshrot.*//' | cut -c1-240
echo "CORR $(corr $M)"
