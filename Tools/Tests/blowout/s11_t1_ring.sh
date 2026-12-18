#!/bin/bash
# Stage 11 test 1 (Docs/PassengerExtras_Plan.md section 4 tests): a fresh passenger run in Cruise (manual, throttle 0),
# the host (server) holds BO_Handle_Rib200_S by the LIFE RING station, the client stands in the hold (Y -1000);
# EventBlowout (AUTO cruise: floaters drift a steady 30 cm/s; MANUAL=1 flies manual at throttle 0, where they accelerate away). The client goes out; the host grabs the ring, throws it from the doorway at the client, then cranks the
# reel. Shots s11_t1_* in Saved/Shots/Stage11. WHO_OUT=server swaps the roles (the client rescues the host).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
O=${WHO_OUT:-client}; R=$([ "$O" = client ] && echo server || echo client)
[ "${SKIPGO:-0}" = "1" ] || { [ "${MANUAL:-0}" = "1" ] && bmanual || bcruise; }
M=$(mark); echo "MARK $M"
py "d.teleport('$O',0,-1000,90); s11.at('$R','BO_Handle_Rib200_S',55)"; sleep 1.5
py "s11.hold('$R','BO_Handle_Rib200_S',7)"; sleep 1
$B "server|EventBlowout"; sleep 1.5; cap11 s11_t1_warning; sleep 1.8; py "s11.mon(30,0.5,'T1',True)"; sleep 1.0; cap11 s11_t1_sliding; sleep 4
# the ring: off its hook (Grab aimed at it), to the doorway, aim at the floater, throw (RMB held THROW s)
py "d.teleport('$R',150,-720,90)"; sleep 1.2; py "s11.aim_ring('$R')"; sleep 0.4; py "d.key('$R','LeftMouseButton',0.15)"; sleep 1.2
py "d.teleport('$R',0,-470,90)"; sleep 1.2; cap11 s11_t1_floater_from_door
py "c=d.server_pawn('$O').get_actor_location(); d.look_at('$R',(c.x,c.y,c.z+40))"; sleep 0.4
echo "THROW $(mark)"; py "d.key('$R','RightMouseButton',${THROW:-1.0})"; sleep 1.2; cap11 s11_t1_throw; sleep ${FLY:-3}
$B "server|OutsideStatus"; sleep 1
# reel in: hold E on the crank
py "s11.at('$R','BO_LifeRingReel',60)"; sleep 1.2; echo "REEL $(mark)"; py "s11.hold('$R','BO_LifeRingReel',${REEL:-14},'Crank')"; sleep 5; cap11 s11_t1_reeling; sleep $(( ${REEL:-14} - 3 ))
$B "server|OutsideStatus"; sleep 1; $B "server|PayoutStatus"; sleep 1
blog $M | grep -v "ST T1\|RING T1" | head -70
echo "RING TRACK:"; since $M "RING T1" | cut -c50-250 | awk 'NR%4==1' | head -20
