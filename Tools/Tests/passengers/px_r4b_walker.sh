#!/bin/bash
# Retest 4b: in Boarding, P-04 (released last) stands idle in the aisle at (0,-1000) (PaxToGate, then moved); P-02 (seat 1B) is released
# from the gate and must get past. Usage: px_r4b_walker.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-walker}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.2
$B "server|PaxToGate P-04"; sleep 0.8
py "d.teleport('server',150,-1480,90); d.teleport('client',250,-200,-90); px.place('P-04',0,-1000,125,90)"; sleep 1
$B "server|PaxStatus"; sleep 0.5
$B "server|PaxRelease P-02"
py "px.track(('P-04','P-02'), 24, 0.25, 'walker $T')"; sleep 25
$B "server|PaxStatus"; sleep 1
since $M "steps aside\|stuck\|TRACK\|  P-0.:\|PaxStatus:   P-04\|PaxStatus:   P-02\|Vandersnoot.*seat\|sits" | cut -c1-240
