#!/bin/bash
# Heavy into the door: lag_door.sh TAG snag|pass [N]; snag = edge-on into the frame, reports slip-after-stall time.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; MODE=$2; N=${3:-3}
RUN="exec(compile(open(p).read(), p, 'exec'), g)"
for i in $(seq 1 $N); do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
if [ $MODE = snag ]; then SETUP="c['C-04'].set_actor_location_and_rotation(unreal.Vector(-60,-120,35),unreal.Rotator(0,0,0),False,True); d.teleport('client',-60,-230,90)"
else SETUP="c['C-04'].set_actor_location_and_rotation(unreal.Vector(-5,-60,35),unreal.Rotator(0,0,90),False,True); d.teleport('client',-5,-250,90)"; fi
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-01'].set_actor_location(unreal.Vector(-420,330,40),False,True); c['C-02'].set_actor_location(unreal.Vector(420,330,40),False,True); c['C-03'].set_actor_location(unreal.Vector(-420,180,40),False,True); $SETUP; d.teleport('server',420,-330,180)"; sleep 2.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-04@%d' % d.near_handle('client','C-04')); d.key('client','LeftMouseButton')"; sleep 1.2
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_drag.py'; g={'unreal': unreal, 'out': out, 'DUR':5.0, 'TAG':'$TAG $MODE $i'}; $RUN"
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_stall.py'; g={'unreal': unreal, 'out': out, 'DUR':5.0, 'TAG':'$TAG $MODE $i'}; $RUN"
$S/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',-10,270); d.walk('client',-60 if '$MODE'=='snag' else -5,-1100,timeout=5); d._movers['client']['look']=None"
sleep 1.8; [ $i = 1 ] && $S/cap_pie.sh ${PFX:-cargo}_02_door_${MODE}_$TAG >/dev/null
sleep 3.6
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server'))['C-04']; v=c.get_actor_location(); r=c.get_actor_rotation(); out('POP C-04 at (%.0f,%.0f,%.0f) rot p%.1f y%.0f r%.1f' % (v.x,v.y,v.z,r.pitch,r.yaw,r.roll))"; sleep 0.6
L=$(tail -n +$n Saved/Logs/ToTheMoon.log)
ts() { echo "$L" | grep -a "$1" | head -1 | sed -E 's/^\[([0-9.]+-)([0-9]+)\.([0-9]+)\.([0-9]+):([0-9]+)\].*/\2 \3 \4 \5/' | awk '{print $1*3600+$2*60+$3+$4/1000}'; }
a=$(ts "STALL"); b=$(ts "slipped")
dt=$( [ -n "$a" ] && [ -n "$b" ] && awk "BEGIN{printf \"%.2f\", $b-$a}" )
echo "== $TAG $MODE $i: $(echo "$L" | grep -a -o 'slipped (snagged)\|released:[^B]*' | head -2 | tr '\n' ' ') | slip-after-stall ${dt:-n/a} s | $(echo "$L" | grep -a -o 'STALL.*' | head -1) | $(echo "$L" | grep -a 'Bridge\] POP' | grep -a -o 'POP.*') | $($S/cor_summary.sh $n)"
echo "$L" | grep -a -o "DRAG2.*| trace" | sed 's/| trace//; s/frames.*| dist/| dist/'
done
