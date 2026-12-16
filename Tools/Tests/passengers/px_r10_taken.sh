#!/bin/bash
# Retest 10b: P-01 stands and dawdles at the cockpit door; P-02 is seated in 1A meanwhile. Pass: P-01 steps to the 1A stand
# point and logs "someone is in my seat (1A)!", no stuck loop. Usage: px_r10_taken.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-taken}
M=$(mark); echo "MARK $M"
loadpx
$B "server|Log LogPassengers Verbose"; sleep 0.3
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard P-01"; sleep 0.6; $B "server|PaxAboard P-02"; sleep 1.0
py "d.teleport('server',150,-1450,90); d.teleport('client',250,-200,-90)"; sleep 1
$B "server|PaxStand P-01" "server|PaxDawdle P-01"; sleep 1
$B "server|PaxSeat P-02 1A"; sleep 0.5
py "px.track(('P-01','P-02'), 32, 0.5, 'taken $T')"; sleep 33
$B "server|PaxStatus"; sleep 1
since $M "LogPassengers.*\(Ploom\|Vandersnoot\)\|TRACK\|  P-0[12]\|PaxDawdle\|PaxSeat\|PaxStatus:   P-0[12]" | sed 's/ meshrot.*//' | cut -c1-240
echo "CORR $(corr $M)"
