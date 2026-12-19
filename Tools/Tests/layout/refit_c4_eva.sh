#!/bin/bash
# Cabin refit C4: the 32 m line and the reels (Docs/ShipLayout_Plan.md 19.8). Manual passenger Cruise (lmanual), the
# client outside on reel 1. 1) the client put at the nose JobPoint (usetrace.nose_spot2: the copilot pane / windshield
# job), CABLE lines on both machines (wrapped length and hull crossings); 2) the client put past the nose (Y -3700):
# the line holds them at its end (reel reads 3,200); 3) the host at each reel's operator spot (1.5 m out, eye 165)
# looking at the dial: shots r_reel1_dial / r_reel2_dial; 4) the host cranks reel 1 for 4 s (r_reel1_crank).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
[ "${SKIPGO:-0}" = "1" ] || RUN=Passenger lmanual >/dev/null
loadlt; py "import importlib, usetrace as u; importlib.reload(u)"
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5
py "d.teleport('server',0,-700,90)"; sleep 0.5
echo "== nose JobPoint"; py "import usetrace as u; s = u.nose_spot2(); u.put_still('client', s.x, s.y, s.z); d.look_at('client',(0.0,-420.0,170.0))"; sleep 3
py "lt.cable('server','client','WN'); lt.cable('client','client','WN')"; $B "client|EvaStatus"; sleep 1
py "d._lookers.clear(); d.teleport('server',-60,-2640); d.look_at('server',(0,-3000,200),keep=True)"; sleep 1.5; capr r_eva_nose
echo "== past the nose"; py "import usetrace as u; u.put_still('client',-300,-3700,250)"; sleep 4
py "lt.cable('server','client','PAST'); lt.cable('client','client','PAST')"; $B "client|EvaStatus"; sleep 1
REELSPOT="import unreal; r=f6.act('server','EVA_Reel_NN'); l=r.get_actor_location(); f=r.get_actor_forward_vector(); s=l+f*150 if abs((l+f*150).y+1300)<abs((l-f*150).y+1300) else l-f*150; d._lookers.clear(); d.teleport('server', s.x, s.y); d.look_at('server',(l.x,l.y,l.z),keep=True); f6.log('REELSPOT NN reel (%.0f,%.0f,%.0f) spot (%.0f,%.0f)' % (l.x,l.y,l.z,s.x,s.y))"
for n in 1 2; do py "${REELSPOT//NN/$n}"; sleep 1.8; capr r_reel${n}_dial; done
echo "== crank reel 1"; py "d._lookers.clear()"; sleep 0.3; py "f6.use('server','EVA_Reel_1',4.0,'Crank')"; sleep 2; capr r_reel1_crank; sleep 3
$B "client|EvaStatus"; sleep 1
tail -n +$M $LOG | grep -a "CABLE\|NOSESPOT\|REELSPOT\|EvaStatus: \|tether [0-9]\|line end\|Use begin.*Reel\|Use complete.*Reel\|\[EVA\].*[Rr]eel\|blocked\|Blocked" | grep -av "Bridge\]" | cut -c40-400 | head -40
