#!/bin/bash
# Retest 4 (nudges), after a launch that left passengers standing (px_r1_flight.sh's launch, or any): run in Cruise.
#  a) P-03 stands idle in the aisle at (0,-1000); the client walks into it down the aisle (3 passes).
#  b) P-01 sits in 3B (wrong seat) and stands: walks to 1A past P-03 standing at (0,-1000).
#  c) the client leads P-02 down the aisle, turns back through it and walks back.
# Needs idle standing passengers (not seated): run px_r1_launch.sh first (Cruise, all four standing).
# Usage: px_r4_nudge.sh [tag] [ab|a|b|c]
cd $(dirname $0); source px_lib.sh
T=${1:-nudge}; PART=${2:-ab}
M=$(mark); echo "MARK $M"
loadpx
py "d.teleport('server',150,-1480,90); px.place('P-03',0,-1000,125,90); px.place('P-04',160,-700,125,-90); px.place('P-02',-150,-760,125,-90); px.place('P-01',-160,-1400,125,90)"; sleep 1.5
py "px.state('nudge a start $T')"; sleep 0.3
if [[ "$PART" == *a* ]]; then
echo "--- a) crew walks into P-03"
py "d.teleport('client',0,-700,-90)"; sleep 1.5
MA=$(mark)
for i in 1 2 3; do
  py "d.walk('client',0,-1300,look='forward')"; sleep 3.5
  py "d.walk('client',0,-700,look='forward')"; sleep 3.5
  py "px.place('P-03',0,-1000,125,90)"; sleep 1.2
done
since $MA "steps aside\|nowhere\|trusted\|Error for" | cut -c1-220
echo "a) CORR $(corr $MA)"
fi
if [[ "$PART" == *b* ]]; then
echo "--- b) walker P-01 behind standing P-03"
py "d.teleport('client',150,-450,-90)"; sleep 0.5
MB=$(mark)
$B "server|PaxSeat P-01 3B"; sleep 0.6; $B "server|PaxStand P-01"; sleep 0.3
py "px.place('P-03',0,-1060,125,90); px.track(('P-01','P-03'), 14, 0.25, 'walker $T')"; sleep 15
$B "server|PaxStatus"; sleep 1
since $MB "steps aside\|nowhere\|stuck\|TRACK\|  P-0.:\|PaxStatus:   P-01\|PaxStatus:   P-03" | cut -c1-240
fi
if [ "$PART" = "c" ]; then
echo "--- c) leader turns back through led P-02"
py "px.place('P-03',-160,-1300,125,90)"; sleep 0.5
MC=$(mark)
py "px.face('client','P-02',110,(0,-1))"; sleep 1.2
py "px.aim('client','P-02',25)"; sleep 0.5
py "d.key('client','LeftMouseButton')"; sleep 1.0
py "px.state('lead c $T')"; sleep 0.3
py "d._lookers.pop('client',None); d.walk('client',-10,-500,look='forward')"; sleep 3
py "px.track(('P-02',), 8, 0.1, 'turnback $T'); d.walk('client',0,-1200,look='forward')"; sleep 5
py "px.state('turned back $T')"; sleep 0.5
py "d.key('client','LeftMouseButton')"; sleep 3
since $MC "steps aside\|stuck\|TRACK\|  P-02\|crew BP\|client walk\|Error for\|trusted\|LogPassengers.*Vandersnoot" | sed 's/ meshrot.*//' | cut -c1-240
echo "c) CORR $(corr $MC)"
fi
