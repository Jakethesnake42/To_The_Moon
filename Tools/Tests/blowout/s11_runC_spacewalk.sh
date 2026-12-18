#!/bin/bash
# Stage 11 tests 6 and 9 plus "belt everyone, nobody moves": a fresh passenger run in AUTO Cruise, every passenger
# belted, the host on BO_Handle_Rib200_S, the client (suited) clipped on at D-ring 1; EventBlowout: nobody goes. Then
# PaxEject P-01 Lever; the client walks out of the blown door, floats to P-01 (puffs), grabs her (LMB) and self-reels in
# (R held): rescued with no bonus (cause Lever). Shots s11_C_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on"; sleep 1.2; py "d.teleport('client',-60,-520,90)"; sleep 1.2; py "s11.hold('client','EVA_DRing_1',1.3)"; sleep 2.2
py "d._lookers.clear(); s11.at('server','BO_Handle_Rib200_S',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib200_S',8)"; sleep 1
$B "server|EventBlowout"; sleep 4.0; cap11 s11_C_belted_burst; sleep 4
$B "server|PaxEject P-01 Lever"; sleep 1.0; py "d._lookers.clear(); s11.mon(60,0.5,'C')"
py "d.walk('client',-20,-330,look='forward',timeout=4)"; sleep 2.0
# float toward P-01: look at her and puff until close, then grab
for i in 1 2 3 4 5 6 7 8; do
  py "c=px.pos('server','P-01'); d.look_at('client',(c.x,c.y,c.z+20))"; sleep 0.2
  D=$(python -c "print(1)"); py "s11.log('GAP %.0f' % (d.server_pawn('client').get_actor_location() - px.pos('server','P-01')).length())"; sleep 0.4
  G=$(tail -50 $LOG | grep -a "\[S11\] GAP" | tail -1 | grep -o "GAP [0-9]*" | awk '{print $2}')
  echo "gap $G"; [ -n "$G" ] && [ "$G" -lt 230 ] && break
  py "d.key('client','SpaceBar',0.12)"; sleep 1.5
done
cap11 s11_C_reach; py "c=px.pos('client','P-01'); d.look_at('client',(c.x,c.y,c.z+10))"; sleep 0.3; py "d.key('client','LeftMouseButton',0.15)"; sleep 1.5
echo "REEL $(mark)"; py "d.key('client','R',${REEL:-20})"; sleep 6; cap11 s11_C_selfreel; sleep $(( ${REEL:-20} - 5 ))
$B "server|OutsideStatus"; sleep 1
blog $M | grep -v "ST C\|OutsideStatus: \(Mr\.\|Bev\|Dr\.\|Roll\|ThePower-6184\)" | head -60
