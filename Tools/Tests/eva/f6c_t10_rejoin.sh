#!/bin/bash
# F6c retest (PIE 2P, Lvl_CargoRun, lag 100/2 unless LAG=0): the spacewalk report survives a rejoin. The client goes
# adrift (150 billed), disconnects, rejoins (open 127.0.0.1:17777) and unclips again: no second 150, "[EVA] ... adrift
# again: spacewalk report already filed this mission (<key>)". EvaAdriftStatus shows the key ([id:...]). Then a new
# MissionStart clears it: the next unclip bills 150 again.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5; lmanual >/dev/null
[ "${LAG:-1}" = "1" ] && { $NL 100 2; sleep 1; }
unclip() { py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaOut"; sleep 2.5; $B "client|EvaUnclip"; sleep 1.5; $B "server|EvaAdriftStatus"; sleep 0.5; }
echo "FIRST $(mark)"; unclip
$B "client|disconnect"; sleep 3; $B "client|open 127.0.0.1:17777"; sleep 10; loadf6b; py "f6b.log('REJOIN pcs %s' % sorted(d.pcs()))"
[ "${LAG:-1}" = "1" ] && { $NL 100 2; sleep 1; }
echo "AGAIN $(mark)"; unclip; $B "client|EvaAdriftStatus"; sleep 0.5
py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaIn"; sleep 1; $B "server|MissionStatus"; sleep 0.5
echo "NEWMISSION $(mark)"; lmanual >/dev/null; $B "server|EvaAdriftStatus"; sleep 0.5; unclip
py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaIn"; sleep 1
[ "${LAG:-1}" = "1" ] && $NL 0 0
tail -n +$M $LOG | grep -a "^[A-Z]* [0-9]\|Fee recorded: 150\|already filed\|AdriftStatus:  \|REJOIN\|Mission start\|left the game\|Fees: " | grep -av "Bridge\]\|Drive\]" | cut -c1-30,40-300
