#!/bin/bash
# Carry the Standard and brush Fragile C-03: lag_brush.sh TAG headon|side|diag|shove|reset; convergence (CONV).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1; V=$2
RUN="exec(compile(open(p).read(), p, 'exec'), g)"
C01="unreal.Vector(-420,330,40)"; PITCH=-10
case $V in
 headon)  CL="-260,40,0";   C02="-150,40";   DEST="70,40";   YAW=0;;
 side)    CL="-260,-15,0";  C02="-150,-15";  DEST="330,-15"; YAW=0;;
 diag)    CL="-120,-180,45"; C02="-45,-105"; DEST="160,100"; YAW=45;;
 shove)   CL="120,-230,90"; C02="120,-120";  DEST="120,-5";  YAW=90; C01="unreal.Vector(120,128,40)"; PITCH=-30;;
 reset)   CL="-260,40,0";   C02="-150,40";   DEST="70,40";   YAW=0;;
esac
IFS=, read cx cy cyaw <<< "$CL"
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$S/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-01'].set_actor_location($C01,False,True); c['C-04'].set_actor_location(unreal.Vector(-330,300,35),False,True); c['C-02'].set_actor_location(unreal.Vector($C02,50),False,True); d.teleport('client',$cx,$cy,$cyaw); d.teleport('server',420,-330,180)"; sleep 2.5
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','C-02'); d.key('client','LeftMouseButton')"; sleep 1.2
$S/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',$PITCH,$YAW)"; sleep 0.8
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_conv.py'; g={'unreal': unreal, 'out': out, 'DUR':(9.0 if '$V'=='reset' else 6.5), 'KEYS':['C-01','C-03'], 'TAG':'$TAG $V'}; $RUN"
$S/bridge_send.sh "@py|import cargo_driver as d; d.walk('client',$DEST,timeout=2.5); d._movers['client']['look']=None"
sleep 1.4; $S/cap_pie.sh ${PFX:-cargo}_04_brush_${V}_$TAG >/dev/null
if [ $V = reset ]; then sleep 1.2; $S/bridge_send.sh "server|MissionStart Cargo"; sleep 7; else sleep 5.5; fi
L=$(tail -n +$n Saved/Logs/ToTheMoon.log)
echo "== $TAG $V: $(echo "$L" | grep -a -o '[A-Za-z]*_C_0 client copy was [^;]*snapped' | sed 's/BP_Crate_//' | tr '\n' ' ') | $($S/cor_summary.sh $n)"
echo "$L" | grep -a -o "CONV .*"
$S/bridge_send.sh "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 0.5
