#!/bin/bash
# Stage 12 Cruise checks (run right after s12_b_launch.sh; Cruise is 120 s):
#  c1 host flips the sign switch off, client flips it on and off again (both see switch + sign)
#  c2 P-01 (belted) Stretch want; nobody comes for 30 s: call lamp + ding, neighbours -2 per 20 s
#  c3 P-03 unbelted and Furious: marches to the cockpit point; client calms (3 s): walks back
#  c4 P-02 unbelted, ShipClunk -80 throws it: Calm want; host calms 2 s
#  c5 client unbuckles P-01 (Stretch served +15), they stand and stretch
# Usage: s12_c_cruise.sh [tag]
cd $(dirname $0); source s12_lib.sh
T=${1:-c}
M=$(mark); echo "MARK $M"
$B "server|MissionStatus"; sleep 0.5
echo "--- c1 switch"
py "p.go('server','PX_SeatBeltSwitch',60)"; sleep 1.2
py "p.use('server','PX_SeatBeltSwitch')"; sleep 1.2
py "s12.switch('c1 host off')"; sleep 0.3
py "p.go('client','PX_SeatBeltSwitch',60)"; sleep 1.2
py "p.use('client','PX_SeatBeltSwitch')"; sleep 1.2
py "s12.switch('c1 client on')"; sleep 0.3
py "p.use('client','PX_SeatBeltSwitch')"; sleep 1.2
py "s12.switch('c1 client off')"; sleep 0.3
echo "--- c2 stretch, c3 furious"
$B "server|PaxWant P-01 Stretch"; sleep 0.5
$B "server|PaxUnbelt P-03"; sleep 0.4
$B "server|PaxMood P-03 5"; sleep 0.5
py "d.teleport('client',0,-850,-90); d.teleport('server',-60,-1380,90)"; sleep 1
py "px.track(('P-03',), 9, 0.5, 'march $T')"; sleep 9.5
py "s12.mood('c3 at cockpit',('P-03',))"; sleep 0.5
py "px.face('client','P-03',100,(0,1))"; sleep 1.3
py "s12.use_pax('client','P-03',3.4)"; sleep 4.5
py "s12.mood('c3 calmed',('P-03',)); px.track(('P-03',), 6, 0.5, 'back $T')"; sleep 6.5
echo "--- c4 tumble + calm"
$B "server|PaxUnbelt P-02"; sleep 0.4
$B "server|ShipClunk -80"; sleep 4
py "s12.mood('c4 after clunk',('P-02',))"; sleep 0.3
$B "server|PaxStatus"; sleep 0.5
py "px.face('server','P-02',100)"; sleep 1.3
py "s12.use_pax('server','P-02',2.4)"; sleep 3.2
py "s12.mood('c4 calmed',('P-02',))"; sleep 0.5
echo "--- c2 lamp (30 s after the want)"
sleep 3
py "s12.lamps('c2 lamp'); s12.mood('c2',('P-01',))"; sleep 0.5
$B "server|au.Debug.ListWaves"; $B "client|au.Debug.ListWaves"; sleep 1
echo "--- c5 client unbuckles P-01"
py "d.teleport('client',0,-1150,0)"; sleep 1.2
py "p.use('client','PX_Seat_1A',1.3)"; sleep 2.5
py "s12.lamps('c5 after unbuckle'); s12.mood('c5',('P-01',))"; sleep 0.5
$B "server|PaxStatus"; sleep 1
tail -n +$M $LOG | grep -a "LogPassengers\|S12\|^  \|^ \(server\|client\)\|Use begin\|Use complete\|Use stop\|refus\|LogMission: Phase\|Seat belt\|TRACK\|Total:\|Error" | grep -v "Bridge\]\|\[Drive\]" | cut -c1-230
