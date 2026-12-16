#!/bin/bash
# Stage 12 checks in Boarding (fresh MissionStart Passenger, all four seated, not belted):
#  a1 host pours and serves P-03 (no want): +3; a second cup to P-03: no gain (cap)
#  a2 serve hold cancelled by dropping the cup (client, P-04, drop at 0.25 s of 0.5 s)
#  a3 calm hold cancelled by the passenger being picked up (P-04 standing with a Calm want; host grabs at 0.8 s of 2 s)
#  a4 cups thrown out of the door onto the dock are cleared after ~5 s; the dispenser keeps pouring
# Usage: s12_a_boarding.sh [tag]
cd $(dirname $0); source s12_lib.sh
T=${1:-a}
M=$(mark); echo "MARK $M"
loads12
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
sleep 1
echo "--- a1 host unasked drinks"
py "d.teleport('server',80,-800,0); d.teleport('client',80,-700,0)"; sleep 1.2
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
py "px.face('server','P-03',100)"; sleep 1.2
py "s12.use_pax('server','P-03',0.8)"; sleep 1.8
py "d.teleport('server',80,-800,0)"; sleep 1.0
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
py "px.face('server','P-03',100)"; sleep 1.2
py "s12.use_pax('server','P-03',0.8)"; sleep 1.8
echo "--- a2 serve cancelled by a drop"
py "d.teleport('client',80,-800,0)"; sleep 1.2
py "p.use('client','PX_GibbyFizz')"; sleep 1.2
py "px.face('client','P-04',100)"; sleep 1.2
py "s12.use_pax('client','P-04',0.8)"; sleep 0.5; py "d.key('client','LeftMouseButton')"; sleep 1.5
py "s12.cups('a2 after drop')"; sleep 0.5
echo "--- a3 calm cancelled by a pick-up"
$B "server|PaxStand P-04"; sleep 1.5
py "px.place('P-04',0,-900,125,90)"; sleep 1.0
$B "server|PaxWant P-04 Calm"; sleep 0.5
py "d.key('client','LeftMouseButton')"; sleep 0.3
py "px.face('client','P-04',110,(0,1))"; sleep 0.3
py "px.face('server','P-04',110,(0,-1))"; sleep 1.2
py "s12.use_pax('client','P-04',2.5)"; sleep 1.05
py "px.aim('server','P-04',20)"; sleep 0.3; py "d.key('server','LeftMouseButton')"; sleep 2.5
py "s12.mood('a3',('P-04',))"; sleep 0.5
py "d.key('server','LeftMouseButton')"; sleep 1.5
echo "--- a4 cups out of the door"
py "d.teleport('server',0,-500,90)"; sleep 0.3
for i in 1 2 3; do
  py "d.teleport('server',80,-800,0)"; sleep 1.0
  py "p.use('server','PX_GibbyFizz')"; sleep 1.0
  py "d.teleport('server',0,-480,90); d.set_view('server',10,90)"; sleep 1.0
  py "d.key('server','RightMouseButton')"; sleep 1.0
done
py "s12.cups('a4 thrown')"; sleep 7
py "s12.cups('a4 +7s')"; sleep 0.5
py "d.teleport('server',80,-800,0)"; sleep 1.0
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
py "s12.cups('a4 pour after')"; sleep 0.5
$B "server|PaxStatus"; sleep 1
tail -n +$M $LOG | grep -a "LogPassengers\|S12\|Use begin\|Use complete\|Use.*cancel\|Use.*refus\|released\|handed\|^ \|cleared\|Error\|Warning: \[Crate\]" | grep -v "Bridge\]\|LogAudio" | cut -c1-230
