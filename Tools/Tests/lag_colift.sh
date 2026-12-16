#!/bin/bash
# Two-player co-lift of the Heavy: lag_colift.sh TAG <grab_z>; logs TILT and holders.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; Z=$2
$S/bridge_send.sh "server|MissionStart Cargo" "@py|import cargo_driver as d; d.teleport('client',120,280,180); d.teleport('server',-300,-100,0)"; sleep 4
$S/bridge_send.sh "@py|import cargo_driver as d; [d.crates(d.pc(w))['C-04'].get_editor_property('Grabbable').set_editor_property('grab_points',[unreal.Vector(-75,0,$Z),unreal.Vector(75,0,$Z)],unreal.PropertyAccessChangeNotifyMode.NEVER) for w in ('server','client')]; out('GP %s' % d.crates(d.pc('server'))['C-04'].get_editor_property('Grabbable').get_editor_property('grab_points'))"; sleep 0.5
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-04@1'); d.key('client','LeftMouseButton')"; sleep 0.8
$S/bridge_send.sh "@py|import cargo_driver as d; d.to_handle('server','C-04',0,45); d.look_at('server','C-04@0'); d.key('server','LeftMouseButton')"; sleep 1.0
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_tilt.py'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out})"
$S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',120,-250,timeout=4); d.walk('server',-30,-120,look='C-04@0',timeout=4)"; sleep 2
$S/cap_pie.sh ${PFX:-cargo}_05_colift_z${Z}_$TAG >/dev/null; sleep 3.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.dump('$TAG z$Z')"; sleep 0.4
echo "== $TAG test9 co-lift with grab z $Z"
$S/log_since.sh $n | grep -a "TILT\|Grab\]\|walk ARR\|walk TIME\|CORRECTIONS\|  C-04\|world of" | sed -E "s/^.{40}//"
