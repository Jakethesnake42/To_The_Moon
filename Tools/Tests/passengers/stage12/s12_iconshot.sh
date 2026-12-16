#!/bin/bash
# Passengers seated with faces and want bubbles, client looking at row 2 from the aisle: s12_iconshot.sh <prefix>
cd $(dirname $0); source s12_lib.sh
loads12
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|PaxMood P-01 90"; $B "server|PaxMood P-03 10"; $B "server|PaxMood P-04 30"; sleep 0.3
$B "server|PaxWant P-02 Drink"; $B "server|PaxWant P-04 Calm"; sleep 0.5
py "d.teleport('client',0,-800,-90); d.teleport('server',-150,-1330,45)"; sleep 1.5
py "d.look_at('client',(0,-1100,175)); d.look_at('server',(0,-1100,175))"; sleep 1.5
../px_cap.sh ${1:-s12_icons}
