#!/bin/bash
# Retest 2: the client carries (KEY=RightMouseButton) or leads (KEY=LeftMouseButton) P-01 into the cabin doorway, then
# drops out (client|reconnect). Usage: px_r2_disconnect.sh <RightMouseButton|LeftMouseButton> [tag]
cd $(dirname $0); source px_lib.sh
KEY=${1:-RightMouseButton}; T=${2:-carry}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
if [ "$KEY" = "LeftMouseButton" ]; then
  $B "server|PaxToGate P-01"; sleep 1.5   # leading: from the gate (a passenger standing by its own seat sits down at once)
else
  $B "server|PaxAboard P-01"; sleep 2; $B "server|PaxSeat P-01"; sleep 0.5; $B "server|PaxStand P-01"; sleep 1.5
fi
py "d.teleport('server',150,-1450,90); d.set_view('server',-10,90)"
py "px.face('client','P-01',110,(1,0))"; sleep 1.2
py "px.aim('client','P-01',25)"; sleep 0.5
py "d.key('client','$KEY')"; sleep 1.2
py "px.state('picked $T')"; sleep 0.3
if [ "$KEY" = "LeftMouseButton" ]; then
  py "d._lookers.pop('client',None); d.walk('client',-70,150,look='forward')"; sleep 3.2
  py "d.walk('client',-40,-250,look='forward')"; sleep 3.2
else
  py "d._lookers.pop('client',None); d.walk('client',0,-900,look='forward')"; sleep 3
fi
py "d.walk('client',0,-425,look='forward')"; sleep 4.5
py "px.state('in doorway $T')"; sleep 0.5
$B "server|PaxStatus"; sleep 0.5
py "px.track(('P-01',), 3, 0.1, 'drop $T')"; sleep 0.2
$B "client|reconnect"; sleep 0.6
py "px.state('after drop $T')"; sleep 3.4
$B "server|PaxStatus"; sleep 1.5
py "px.state('settled $T')"; sleep 0.5
since $M "TRACK\|  P-01:\|carrier\|leader\|put down\|let go\|PaxStatus.*P-01\|PaxStatus: \|P-01 at\|Error\|no clear\|boxed\|\[Pax\]" | sed 's/ meshrot.*//' | cut -c1-260
