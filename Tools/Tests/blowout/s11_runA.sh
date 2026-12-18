#!/bin/bash
# Stage 11 run A (tests 1 and 2, money): a fresh passenger run in AUTO Cruise. P-01 unbelted and standing in the hold
# (X 60, Y -900), the client in the hold (Y -1000), the host on BO_Handle_Rib200_S; EventBlowout: both go out. The host
# throws the ring flat at P-01 and reels her in (passenger rescue: bonus 125 + report 150); the client puffs back in
# through the door himself (crew self-rescue: bonus 50 + report 150). Shots s11_A_* in Saved/Shots/Stage11.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-01"; sleep 0.5; $B "server|PaxStand P-01"; sleep 2.0; py "px.place('P-01',60,-900,125,90)"; sleep 0.5
py "d.teleport('client',-40,-1000,90); s11.at('server','BO_Handle_Rib200_S',55)"; sleep 1.2
py "s11.hold('server','BO_Handle_Rib200_S',7)"; sleep 1
$B "server|EventBlowout"; sleep 1.0; cap11 s11_A_warning; sleep 2.2; py "s11.mon(60,0.5,'A',True)"; sleep 0.9; cap11 s11_A_burst; sleep 1.5
# the client turns to face the ship and puffs back (SpaceBar = a puff along the view), aimed at the doorway's middle
py "d.look_at('client',(0,-520,150))"; sleep 0.3
for i in 1 2; do py "d.key('client','SpaceBar',0.12)"; sleep 0.8; done
# the ring: off the hook, to the doorway, flat at P-01
py "d.teleport('server',150,-720,90)"; sleep 1.2; py "s11.aim_ring('server')"; sleep 0.4; py "d.key('server','LeftMouseButton',0.15)"; sleep 1.2
py "d.teleport('server',0,-470,90)"; sleep 1.2; cap11 s11_A_floaters_from_door
py "c=px.pos('server','P-01'); d.look_at('server',(c.x,c.y+40,c.z+10))"; sleep 0.3
echo "THROW $(mark)"; py "d.key('server','RightMouseButton',${THROW:-0.5})"; sleep 1.0; cap11 s11_A_throw; sleep ${FLY:-4}
$B "server|OutsideStatus"; sleep 0.6
py "s11.at('server','BO_LifeRingReel',60)"; sleep 1.2; echo "REEL $(mark)"; py "s11.hold('server','BO_LifeRingReel',${REEL:-14},'Crank')"; sleep 5; cap11 s11_A_reeling; sleep $(( ${REEL:-14} - 3 ))
$B "server|OutsideStatus"; sleep 1
blog $M | grep -v "ST A\|RING A\|OutsideStatus: \(Mrs\|Mr\.\|Bev\|Dr\.\|Roll\)" | head -80
