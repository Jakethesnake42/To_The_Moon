#!/bin/bash
# Solo Heavy drag test: lag_drag.sh TAG straight|scurve [N]; logs DRAG2, slips and corrections per run.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; KIND=$2; N=${3:-5}
RUN="exec(compile(open(p).read(), p, 'exec'), g)"
for i in $(seq 1 $N); do
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
if [ $KIND = straight ]; then
 SETUP="c['C-04'].set_actor_location_and_rotation(unreal.Vector(0,250,35),unreal.Rotator(0,0,90),False,True); d.teleport('client',0,80,90)"; WP="[(0,-1100)]"; DUR=6.0
else
 SETUP="c['C-04'].set_actor_location_and_rotation(unreal.Vector(-330,280,35),unreal.Rotator(0,0,0),False,True); d.teleport('client',-160,280,180)"; WP="[(-60,200),(150,60),(300,-60),(150,-200),(-100,-250),(-300,-150)]"; DUR=7.0
fi
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-01'].set_actor_location(unreal.Vector(-420,-330,40),False,True); c['C-02'].set_actor_location(unreal.Vector(420,330,40),False,True); c['C-03'].set_actor_location(unreal.Vector(-420,380,40),False,True); $SETUP; d.teleport('server',420,-330,180)"; sleep 2.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-04@%d' % d.near_handle('client','C-04')); d.key('client','LeftMouseButton')"; sleep 1.2
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_drag.py'; g={'unreal': unreal, 'out': out, 'DUR':$DUR, 'TAG':'$TAG $KIND $i'}; $RUN"
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_path.py'; g={'unreal': unreal, 'out': out, 'WP':$WP}; $RUN"; sleep 2.5
[ $i = 1 ] && $S/cap_pie.sh ${PFX:-cargo}_01_drag_${KIND}_$TAG >/dev/null
sleep $(python -c "print($DUR-1.5)")
echo "== $TAG $KIND $i: $(tail -n +$n Saved/Logs/ToTheMoon.log | grep -a 'slipped\|released' | grep -o 'slipped[^B]*\|released[^B]*' | tr '\n' ' ') $($S/cor_summary.sh $n)"
tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "DRAG2\|PATH done" | grep -o "DRAG2.*| trace\|PATH done.*" | sed 's/| trace//'
done
