#!/bin/bash
# Stage 17 V4 check 4: a body after a blowout. 2P PIE on Lvl_PassengerRun, a passenger run in Cruise (after v2go Passenger).
# EventBlowout with the client in the hold: the client is blown out; the host throws the life ring, the client catches it,
# then dies on the ring (Kill); the host cranks the ring reel. Expect: rescued, no crew rescue bonus for the body.
# Uses the s11 helpers (blowout/s11.py). Shots v4_04_* in Saved/Shots/Vitals3.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v3_lib.sh
S11="import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout'); import s11"
q() { py "$S11; $1"; sleep ${2:-0.5}; }
M=$(mark); echo "MARK $M"
$B "server|VitalsGod off"
q "d.teleport('client',0,-1000,90); s11.at('server','BO_Handle_Rib200_S',55)" 1.5
q "s11.hold('server','BO_Handle_Rib200_S',7)" 1
$B "server|EventBlowout"; sleep 3.3; sleep 5
q "d.teleport('server',150,-720,90)" 1.2; q "s11.aim_ring('server')" 0.4; py "d.key('server','LeftMouseButton',0.15)"; sleep 1.2
q "d.teleport('server',0,-470,90)" 1.2
q "c=d.server_pawn('client').get_actor_location(); d.look_at('server',(c.x,c.y,c.z+40))" 0.4
echo "THROW $(mark)"; py "d.key('server','RightMouseButton',${THROW:-1.0})"; sleep ${FLY:-4}
tail -n +$M $LOG | grep -a "\[Ring\].*catch\|caught\|Caught\|on the ring\|holds the ring" | grep -av Bridge | cut -c12-24,40-200 | head -3
T=${TAG:-l0}
v3py "v3.sample_bodies('ring_bodies_$T', 26, 'client')"
K=$(mark); $B "server|Kill $C"; sleep 2
q "s11.at('server','BO_LifeRingReel',60)" 1.2; echo "REEL $(mark)"; q "s11.hold('server','BO_LifeRingReel',${REEL:-16},'Crank')" 6
burst ring_$T 6 600 "Client 1" >/dev/null 2>&1; mv /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals/burst/ring_${T}_* $V3S/ 2>/dev/null
sleep $(( ${REEL:-16} - 4 ))
cap3 v4_04_body_reeled_$T >/dev/null
tail -n +$M $LOG | grep -a "BURST\|ejected\|OUTSIDE\|Outside\] \|Rescued\|rescued\|escue bonus\|DIED\|\[Ring\]\|Inside\|Tug\|\[Pull\]" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-220 | head -30
sleep 4; python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/body_stats.py /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3/data/ring_bodies_$T.csv
