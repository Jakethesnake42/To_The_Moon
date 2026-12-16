#!/bin/bash
# MissionStart during a two-player co-lift x5: lag_colift_restart.sh TAG; snap check and corrections.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1
for i in 1 2 3 4 5; do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-03'].set_actor_location(unreal.Vector(400,-300,40),False,True); d.teleport('client',120,280,180); d.teleport('server',-300,-100,0)"; sleep 2.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-04@1'); d.key('client','LeftMouseButton')"; sleep 0.8
$S/bridge_send.sh "@py|import cargo_driver as d; d.to_handle('server','C-04',0,45); d.look_at('server','C-04@0'); d.key('server','LeftMouseButton')"; sleep 1.2
$S/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',-10,270); d.walk('client',120,-250,timeout=4); d._movers['client']['look']=None; d.walk('server',-30,-150,look='C-04@0',timeout=4)"; sleep 1.0
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 0.25
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('client'))['C-04'].get_actor_location(); s=d.crates(d.pc('server'))['C-04'].get_actor_location(); out('SNAP +0.25s cli C-04 (%.0f,%.0f,%.0f) srv (%.0f,%.0f,%.0f) clientZ %.2f' % (c.x,c.y,c.z,s.x,s.y,s.z,d.pawn('client').get_actor_location().z))"; sleep 1.8
$S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',300,-300,timeout=3)"; sleep 2.5
r=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "SNAP" | grep -v "py ok" | grep -o "SNAP.*")
w=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "client walk ARR\|client walk TIME" | tail -1 | grep -o "after.*cm/s,")
zj=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "Error for" | grep -o "Z=[-0-9.]*" | sort -t= -k2 -g | sed -n '1p;$p' | tr '\n' ' ')
echo "$TAG restart $i: $r | unloaded walk $w | $($S/cor_summary.sh $n) | corr Z range $zj"
done
