#!/bin/bash
# F2 test 6: scripted full roll. f2_roll.sh <tag> [stop_after_s]. In Cruise. Players in the hold, NavRoll 8 right, sample 16 s
# (gravity per player), screenshots at ~2.5 s and ~4.3 s into the roll; with stop_after_s, NavRoll stop after that long.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-roll0}; STOP=$2
M=$(mark); echo "MARK $M"
$B "@py|$P; d.stop(); d.teleport('server',-60,-620,-90); d.teleport('client',60,-1150,90)"; sleep 1.5
$B "@py|$P; d.look_at('server','C-01'); d.look_at('client','C-01')"; sleep 0.5
$B "@py|$P; f2.sample(16,0.25,'$TAG',grav=True)"; sleep 0.5
$B "server|NavRoll 8 right"
if [ -n "$STOP" ]; then
  sleep $STOP; $B "server|NavRoll stop"; sleep 0.3; cap2 ${TAG}_stopped; sleep 2; cap2 ${TAG}_after
else
  sleep 2.6; cap2 ${TAG}_wall
  sleep 0.6; $B "@py|$P; f2.mouse_look('client', 1.5, 0.6)"   # mouse-look input while rolled (client)
  sleep 0.4; cap2 ${TAG}_mid
  sleep 5; cap2 ${TAG}_end
fi
waitlog $M "SUMMARY $TAG" 30
sleep 0.5
since $M "roll\|Roll\|gravity\|refused\|SUMMARY\|  C-\|  CART\|  player\|  frame\|  cup\|Error for\|tunnel\|Warning\|Error:" | grep -v "Bridge\]\|SMP" | cut -c30-330
echo "CORR $(corr $M)"
