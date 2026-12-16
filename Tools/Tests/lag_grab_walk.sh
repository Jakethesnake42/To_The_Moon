#!/bin/bash
# Grab Small while walking x10, then doorway pin + strafe x3: lag_grab_walk.sh TAG.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1
n0=$(wc -l < Saved/Logs/ToTheMoon.log); ok=0
for i in 1 2 3 4 5 6 7 8 9 10; do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.3
$S/bridge_send.sh "@py|import cargo_driver as d; d.teleport('client',-420,-80,0); d.teleport('server',300,-300,180)"; sleep 1.8
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',-120,-80,look='C-01')"; sleep 0.35
$S/bridge_send.sh "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 1.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',200,-80,timeout=2)"; sleep 1.6
g=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a -c "grabbed BP_Crate_Small"); ok=$((ok+g))
done
echo "$TAG grab Small while walking x10: grabbed $ok/10 | $($S/cor_summary.sh $n0)"
tail -n +$n0 Saved/Logs/ToTheMoon.log | grep -a "limited to" | grep -o "moved [0-9]* cm/s" | sort -t' ' -k2 -n | tail -1
# doorway pin + strafe hard, x3
n0=$(wc -l < Saved/Logs/ToTheMoon.log)
for i in 1 2 3; do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.3
$S/bridge_send.sh "@py|import cargo_driver as d; d.teleport('client',-100,-60,90); d.teleport('server',-300,-200,0)"; sleep 2
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-02'); d.key('client','LeftMouseButton')"; sleep 1.2
$S/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',0,270); d.walk('client',0,-330,timeout=4)"; sleep 2.6
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|import cargo_driver as d; d._movers.clear(); d.set_view('client',0,270); d.walk('client',430,-330,timeout=2); d._movers['client']['look']=None"; sleep 0.5
[ $i = 1 ] && $S/cap_pie.sh ${PFX:-cargo}_05_doorway_strafe_$TAG >/dev/null
sleep 2
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server'))['C-02']; v=c.get_actor_location(); r=c.get_actor_rotation(); out('POP C-02 at (%.0f,%.0f,%.0f) rot %.0f/%.0f/%.0f' % (v.x,v.y,v.z,r.pitch,r.yaw,r.roll))"; sleep 0.5
p=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "\] POP" | grep -o "POP.*"); s=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "slipped\|dropped" | grep -o "slipped[^B]*\|dropped" | tr '\n' ' ')
mx=$(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "limited to" | grep -o "moved [0-9]*" | sort -k2 -n | tail -1)
echo "$TAG doorway strafe $i: $s | $p | max relative $mx | $($S/cor_summary.sh $n)"
done
echo "doorway total: $($S/cor_summary.sh $n0)"
