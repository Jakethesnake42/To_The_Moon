#!/bin/bash
# F2 test 4 (+ AUTO after fast flight): in Cruise, AUTO off, full throttle, idle, full again, then AUTO on from ~200 m/s.
# Samples crates/cart 40 s. f2_throttle.sh <tag>
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-thr0}
M=$(mark); echo "MARK $M"
$B "@py|$P; d.stop(); d.teleport('server',-150,-1250,90); d.teleport('client',150,-600,-90)"; sleep 1.5
$B "@py|$P; d.look_at('server','CART'); d.look_at('client','CART')"; sleep 0.3
$B "@py|$P; f2.sample(${SAMPLE:-36},0.5,'$TAG')"; sleep 0.5
$B "server|NavAuto off"; sleep 0.3
$B "server|NavInput 0 0 0 1"; sleep 3; $B "server|NavStatus"; sleep 3; $B "server|NavStatus"
$B "server|NavInput 0 0 0 0"; sleep 3; $B "server|NavStatus"; sleep 5; $B "server|NavStatus"
A0=$(mark)
$B "server|NavInput 0 0 0 1"; sleep 7; $B "server|NavStatus"
$B "server|NavInput off"; sleep 0.2
A1=$(mark)
$B "server|NavAuto on"; sleep 1; $B "server|NavStatus"; sleep 3; $B "server|NavStatus"; sleep 4; $B "server|NavStatus"
waitlog $M "SUMMARY $TAG" 40; sleep 0.3
since $M "\[Nav\]\|Ship\] Felt\|KickAll\|cruise sway\|Nav Flight\|  Felt\|Error for" | grep -v "Bridge\]" | cut -c1-30,52-300
echo "after AUTO on: $(tail -n +$A1 $LOG | grep -a -c 'Felt motion on') 'Felt motion on' lines"
summ $TAG
