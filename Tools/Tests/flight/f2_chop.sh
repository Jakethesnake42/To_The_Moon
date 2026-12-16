#!/bin/bash
# F2 test 4b: cruise-to-idle throttle chop (AUTO off, lever 50% -> 0) must not kick; then a hard left bank with NavStatus
# polled every ~0.2 s so the bank angle at the "(bank)" kick can be read off the log. In Cruise (cargo) after f2_setup_cargo.sh.
# f2_chop.sh <tag>
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-chop}
M=$(mark); echo "MARK $M"
$B "@py|$P; d.stop(); d.teleport('server',-150,-1250,90); d.teleport('client',150,-600,-90)"; sleep 1.5
$B "@py|$P; f2.sample(24,0.5,'$TAG')"; sleep 0.5
$B "server|NavAuto off"; sleep 0.3
$B "server|NavInput 0 0 0 0.5"; sleep 3; $B "server|NavStatus"
C0=$(mark)
$B "server|NavInput 0 0 0 0"; sleep 2; $B "server|NavStatus"; sleep 3; $B "server|NavStatus"
C1=$(mark)
$B "server|NavInput 0 0 0 0.5"; sleep 2
B0=$(mark)
$B "server|NavInput 0 -1 -1 0.5"
for i in $(seq 1 18); do sleep 0.2; $B "server|NavStatus"; done
$B "server|NavInput off"; sleep 2
$B "server|NavAuto on"
waitlog $M "SUMMARY $TAG" 40; sleep 0.3
echo "== chop window (50% -> idle):"; tail -n +$C0 $LOG | head -n $((C1-C0)) | grep -a "hard manoeuvre\|KickAll\|Felt:\|Nav Flight" | cut -c1-30,52-260
echo "== bank window:"; tail -n +$B0 $LOG | grep -a "hard manoeuvre\|KickAll\|Felt:\|wall bump" | grep -v "Bridge" | cut -c1-30,52-230 | head -40
summ $TAG
