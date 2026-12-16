#!/bin/bash
# Retest 4c: the client leads P-01 from the gate into the cabin aisle, then turns back through it (walks back to the door).
# Pass: the walk back arrives at normal speed (no "stuck", no hold-up). Usage: px_r4c_turnback.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-turnback}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.2
$B "server|PaxToGate P-01"; sleep 1
py "d.teleport('server',150,-1480,90)"
py "px.face('client','P-01',110,(1,0))"; sleep 1.2
py "px.aim('client','P-01',25)"; sleep 0.5
py "d.key('client','LeftMouseButton')"; sleep 1.0
py "px.track(('P-01',), 12, 0.25, 'lead in'); d._lookers.pop('client',None); d.walk('client',-70,150,look='forward')"; sleep 3.2
py "d.walk('client',-40,-250,look='forward')"; sleep 3.2
py "d.walk('client',0,-470,look='forward')"; sleep 2.5
py "d.walk('client',0,-1000,look='forward')"; sleep 3.5
py "px.state('before turn $T')"; sleep 0.5
MT=$(mark)
py "px.track(('P-01',), 6, 0.1, 'turn $T'); d.walk('client',0,-480,look='forward')"; sleep 6.5
py "px.state('after turn $T')"; sleep 0.5
$B "server|PaxStatus"; sleep 1
since $M "takes\|lets go\|let go\|client walk\|stuck\|TRACK\|  P-01\|P-01 at\|crew BP\|Error for\|trusted\|PaxStatus:   P-01" | sed 's/ meshrot.*//' | cut -c1-240
echo "CORR $(corr $MT)"
