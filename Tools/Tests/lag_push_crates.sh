#!/bin/bash
# Client walks each loose crate (args after TAG: crates to push, default all four) toward the bulkhead: lag_push_crates.sh TAG; server/client gap and corrections.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1
FP="p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_fpos.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out, 'TAG':"
push() { # crate sx sy tx ty
 $S/bridge_send.sh "server|MissionStart Cargo" "@py|import cargo_driver as d; d.teleport('client',$2,$3,0); d.teleport('server',350,-300,180)"; sleep 3.5
 $S/bridge_send.sh "@py|import math,cargo_driver as d; d.set_view('client',0,math.degrees(math.atan2($5-($3),$4-($2))))"; sleep 0.4
 n=$(wc -l < Saved/Logs/ToTheMoon.log)
 $S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_pushtrace.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out, 'DUR':4.0, 'KEY':'$1'})"
 $S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_zmax.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out, 'DUR':4.0, 'TAG':'$TAG push $1'})"
 $S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',$4,$5,timeout=3.0); d._movers['client']['look']=None"; sleep 1.2
 $S/cap_pie.sh ${PFX:-cargo}_05_push_$1_$TAG >/dev/null; sleep 1.6
 $S/bridge_send.sh "@py|$FP'$TAG push $1 +0s'})"; sleep 1
 $S/bridge_send.sh "@py|$FP'$TAG push $1 +1s'})"; sleep 0.4
 echo "-- $TAG push $1"; tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "client walk ARR\|client walk TIME" | sed -E "s/^.{40}//"
 tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "FPOS" | grep -v "py ok" | grep -o "FPOS.*" | grep -o "[^|]*$1 srv[^|]*\|FPOS [^C]*" | tr '\n' ' '; echo
 tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -o "ZMAX.*" | tail -1
 echo " ZJUMP $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -o 'ZJUMP.*' | tail -1) | HARD SNAPS $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -c 'HARD SNAP')"
 $S/cor_summary.sh $n
}
LIST=${2:-C-01 C-02 C-03 C-04}
for c in $LIST; do case $c in
 C-01) push C-01 -300 300 -300 -250;; C-02) push C-02 -100 300 -100 -300;;
 C-03) push C-03 120 300 120 -300;; C-04) push C-04 -400 280 400 280;; esac; done
