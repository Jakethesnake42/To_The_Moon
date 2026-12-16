#!/bin/bash
# Retest 1 (sideways clunk, both directions): P-01 in 1A and P-02 in 1B unbelted, ShipClunk <speed> (sign = side).
# One of the two is thrown toward its hull wall. Usage: px_r1_clunk.sh <SidewaysCmS> [tag]
cd $(dirname $0); source px_lib.sh
SP=${1:-80}; T=${2:-clunk}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard P-01"; sleep 0.4; $B "server|PaxAboard P-02"; sleep 1.5
$B "server|PaxSeat P-01"; sleep 0.4; $B "server|PaxSeat P-02"; sleep 0.4
$B "server|PaxUnbelt P-01"; sleep 0.4; $B "server|PaxUnbelt P-02"; sleep 0.4
py "d.teleport('server',0,-1450,90); d.set_view('server',-20,90); d.teleport('client',0,-750,-90); d.set_view('client',-15,-90)"; sleep 1.5
py "px.track(('P-01','P-02'), 8, 0.1, 'clunk $SP $T')"
$B "server|ShipClunk $SP"; sleep 8.5
py "px.state('after clunk $SP $T')"; sleep 0.8
since $M "\[Pax\]\|TRACK\|  P-0.:\|P-0[12] at\|Kick\|lunk" | grep -v "Bridge\]" | sed 's/ meshrot.*//' | cut -c1-240
