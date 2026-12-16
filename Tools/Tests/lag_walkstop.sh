#!/bin/bash
# Walk/stop/walk while dragging the Heavy: lag_walkstop.sh TAG [N]; checks easing and ramming (WS).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; N=${2:-2}
RUN="exec(compile(open(p).read(), p, 'exec'), g)"
for i in $(seq 1 $N); do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-01'].set_actor_location(unreal.Vector(-420,330,40),False,True); c['C-02'].set_actor_location(unreal.Vector(420,330,40),False,True); c['C-03'].set_actor_location(unreal.Vector(-420,180,40),False,True); c['C-04'].set_actor_location_and_rotation(unreal.Vector(0,250,35),unreal.Rotator(0,0,90),False,True); d.teleport('client',0,80,90); d.teleport('server',420,-330,180)"; sleep 2.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-04@%d' % d.near_handle('client','C-04')); d.key('client','LeftMouseButton')"; sleep 1.2
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_walkstop.py'; g={'unreal': unreal, 'out': out, 'DUR':10.0, 'TAG':'$TAG $i'}; $RUN"
for y in -120 -330 -650 -1000; do
$S/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',-10,270); d.walk('client',0,$y,timeout=4); d._movers['client']['look']=None"
sleep 2.3
done
[ $i = 1 ] && $S/cap_pie.sh ${PFX:-cargo}_03_walkstop_$TAG >/dev/null
sleep 1.5
echo "== $TAG walk/stop $i: $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -o 'slipped (snagged)\|released:[^B]*' | head -2 | tr '\n' ' ') | $($S/cor_summary.sh $n)"
tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -o "WS .*"
done
