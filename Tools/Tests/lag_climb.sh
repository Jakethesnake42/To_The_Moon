#!/bin/bash
# Crate floor rules: walk into a tipped (leaning) crate and a jammed one (must not climb), then jump onto flat Small/Fragile tops (must stand): lag_climb.sh TAG.
T=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1
RUN="exec(compile(open(p).read(), p, 'exec'), g)"
ZM="p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_zmax.py'; g={'unreal': unreal, 'out': out, 'DUR':DURV, 'TAG':'TAGV'}; $RUN"
ZNOW="import cargo_driver as d; a=d.pawn('client').get_actor_location(); b=d.server_pawn('client').get_actor_location(); d.log('ZNOW %s client (%.0f,%.0f,%.0f) server (%.0f,%.0f,%.0f)' % ('TAGV',a.x,a.y,a.z,b.x,b.y,b.z))"
# 1. tipped: Heavy C-04 resting with its +X end up on Small C-01 (about pitch 18, roll -25); walk into its low end
$T/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$T/bridge_send.sh "@py|import cargo_driver as d; c=d.crates(d.pc('server')); c['C-01'].set_actor_location(unreal.Vector(120,0,35),False,True); c['C-04'].set_actor_location_and_rotation(unreal.Vector(40,0,70),unreal.Rotator(0,18,0),False,True); d.teleport('client',-330,0,0); d.teleport('server',420,-330,180)"; sleep 3
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$T/bridge_send.sh "@py|import cargo_driver as d; r=d.crates(d.pc('server'))['C-04'].get_actor_rotation(); l=d.crates(d.pc('server'))['C-04'].get_actor_location(); d.log('TIPPED before C-04 at (%.0f,%.0f,%.0f) pitch %.0f roll %.0f' % (l.x,l.y,l.z,r.pitch,r.roll))"
ZT=${ZM/DURV/4.0}; $T/bridge_send.sh "@py|${ZT/TAGV/$TAG tipped}"
$T/bridge_send.sh "@py|import cargo_driver as d; d.set_view('client',-15,0); d.walk('client',200,0,timeout=3); d._movers['client']['look']=None"; sleep 1.6
$T/cap_pie.sh ${PFX:-cargo}_01_tipped_$TAG >/dev/null; sleep 2.6
$T/bridge_send.sh "@py|${ZNOW/TAGV/$TAG tipped end}" "@py|import cargo_driver as d; r=d.crates(d.pc('server'))['C-04'].get_actor_rotation(); l=d.crates(d.pc('server'))['C-04'].get_actor_location(); d.log('TIPPED after C-04 at (%.0f,%.0f,%.0f) pitch %.0f roll %.0f' % (l.x,l.y,l.z,r.pitch,r.roll))"; sleep 0.5
L=$(tail -n +$n Saved/Logs/ToTheMoon.log)
echo "== $TAG tipped: $(echo "$L" | grep -a 'Drive\]' | grep -a -o 'TIPPED.*\|ZMAX.*\|ZNOW.*' | tr '\n' ' ') | $($T/cor_summary.sh $n)"
# 2. jump onto flat Small, then Fragile (jump timed at y=JY, default 175, so the apex is over the crate)
for J in "C-01 -300 Small" "C-03 120 Fragile"; do set -- $J
$T/bridge_send.sh "server|MissionStart Cargo"; sleep 1.5
$T/bridge_send.sh "@py|import cargo_driver as d; d.teleport('client',$2,330,270); d.teleport('server',420,-330,180)"; sleep 2
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$T/bridge_send.sh "@py|p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/s_jumpat.py'; g={'unreal': unreal, 'out': out, 'X':$2, 'Y0':330, 'JY':${JY:-175}, 'TY':40}; $RUN"; sleep 3.2
$T/bridge_send.sh "@py|${ZNOW/TAGV/$TAG jump $1 +2.5s}"; sleep 0.3
[ $1 = C-01 ] && $T/cap_pie.sh ${PFX:-cargo}_01_jump_onto_$1_$TAG >/dev/null
sleep 1.5; $T/bridge_send.sh "@py|${ZNOW/TAGV/$TAG jump $1 +4.5s}"; sleep 0.5
L=$(tail -n +$n Saved/Logs/ToTheMoon.log)
echo "== $TAG jump onto $1 $3: $(echo "$L" | grep -a 'Drive\]' | grep -a -o 'JUMPAT.*\|ZNOW.*\|client walk [A-Z]* at[^,]*' | tr '\n' ' ') | $($T/cor_summary.sh $n)"
done
