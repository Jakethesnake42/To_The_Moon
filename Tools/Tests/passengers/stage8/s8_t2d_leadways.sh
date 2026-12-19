#!/bin/bash
# Stage 8 retest 3: lead a follower through the open inner door, one way.
# Usage: WHO=stow|P-04 DIR=in|out [SPEED=0.6] [TAG=x] bash s8_t2d_leadways.sh
#   DIR=in : from the hold (0,-1150) to the cabin (0,-2050); DIR=out : from the cabin (0,-2050) to the hold (0,-1000).
# The stowaway is tired with StowawayTire (spawn one first) and moved there on the server; P-04 is unbelted, stood up
# and moved there. The client takes its hand (real LMB), walks the waypoints at SPEED, waits, then lets go (real LMB).
# s8.leadwatch logs the follower every 0.25 s (LW<TAG>). The host stands out of the way at (170,-1300).
# Pass: no "Leading -> None" before the let-go, no "is stuck (led by", follower ends in the far room.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
WHO=${WHO:-stow}; DIR=${DIR:-in}; SPEED=${SPEED:-0.6}; TAG=${TAG:-}
if [ "$DIR" = in ]; then SY=-1150; LY=-1065; WPS="-1450 -1800 -2050"; else SY=-2050; LY=-2135; WPS="-1800 -1450 -1000"; fi
M=$(mark); echo "MARK $M"
py "d._lookers.clear(); d.teleport('server', 170, -1300, 90)"; sleep 0.5
if [ "$WHO" = stow ]; then
  $B "server|StowawayTire"; sleep 0.8
  for i in $(seq 1 12); do P2=$(mark); py "s8.place_tired(0, $SY)"; sleep 0.5; tail -n +$P2 $LOG | grep -aq "PLACE OK" && break; [ $i = 6 ] && $B "server|StowawayTire"; sleep 0.5; done
  PAXARG=None
else
  $B "server|PaxUnbelt $WHO" "server|PaxStand $WHO"; sleep 1.5
  py "a=s8.ids('server')['$WHO']; a.set_actor_location(unreal.Vector(0,$SY,125), False, True)"; sleep 0.8
  PAXARG="'$WHO'"
fi
py "d.teleport('client', 0, $LY, $( [ $DIR = in ] && echo 90 || echo -90 ))"; sleep 1
aim() { if [ "$WHO" = stow ]; then py "s8.aim_stow('client', 10, True)"; else py "a=s8.ids('client')['$WHO']; l=a.get_actor_location(); d.look_at('client', (l.x,l.y,l.z+10), True)"; fi; }
# grab: re-aim and press again until the server says it took the hand (lag: the client's copy can be late)
for g in 1 2 3 4; do
  [ "$WHO" != stow ] && { $B "server|SeatBeltSign Off" "server|PaxStand $WHO"; sleep 0.3; py "a=s8.ids('server')['$WHO']; a.set_actor_location(unreal.Vector(0,$SY,125), False, True)"; }
  sleep ${AIMWAIT:-1.2}; aim; sleep 0.8
  G=$(mark); py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1.2
  tail -n +$G $LOG | grep -aq "takes .*'s hand\|takes .* hand" && { echo "GRAB ok on try $g"; break; }
  tail -n +$G $LOG | grep -a "Can't reach\|refused" | cut -c40-160
done
py "s8.leadwatch(18, 0.25, 'LW$TAG', $PAXARG)"
for y in $WPS; do py "d.walk('client', 0, $y, look='forward', speed=$SPEED)"; sleep $(python -c "print(round(3.6/$SPEED,1))"); done
sleep 2.5
py "f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1
py "a=(s8.ids('server')['$WHO'] if '$WHO'!='stow' else s8._stow('server')); d.log('[S8] LEADEND$TAG follower at %s' % s8._f(a.get_actor_location()))"; sleep 0.5
tail -n +$M $LOG | grep -a "LEADEND$TAG\|is stuck\|carry mode\|stalled at\|no flee target\|PLACE" | grep -av "Bridge\]" | cut -c40-260
echo "--- LW samples (every 4th)"
tail -n +$M $LOG | grep -a "\[S8\] LW$TAG " | awk 'NR%4==1' | cut -c50-220
