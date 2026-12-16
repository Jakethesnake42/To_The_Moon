#!/bin/bash
# Jump onto the Small crate C-01 N times with the jump at y=JY (default 175: near-edge landing): lag_jump_small.sh TAG [JY] [N]; logs pawn Z, crate roll on both sides, corrections, hard snaps.
T=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; JY=${2:-175}; N=${3:-3}
for i in $(seq 1 $N); do
$T/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$T/bridge_send.sh "@py|import cargo_driver as d; d.teleport('client',-300,330,270); d.teleport('server',420,-330,180)"; sleep 2
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$T/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_jsmall.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out, 'TAG':'$TAG $i'})" "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_jumpat.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out, 'X':-300, 'Y0':330, 'JY':$JY, 'TY':40})"
sleep 1.6; [ $i = 1 ] && $T/cap_pie.sh ${PFX:-cargo}_02_jump_small_jy${JY}_$TAG >/dev/null; sleep 3
echo "== $TAG JY$JY $i: $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a 'Drive\]' | grep -a -o 'JUMPAT.*\|JSMALL.*' | tr '\n' ' ') | HARD SNAPS $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -c 'HARD SNAP') | $($T/cor_summary.sh $n)"
done
