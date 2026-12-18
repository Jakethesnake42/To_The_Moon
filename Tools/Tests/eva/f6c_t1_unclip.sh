#!/bin/bash
# F6c test 1 (PIE 2P, Lvl_CargoRun): unclip by real Use, the adrift HUD, the pilot line and lamp, the 150 report once,
# then back on the hull (rail grab: ON HULL, beacon stops; let go: beacon restarts), then clip on again at the D-ring.
# No tow. Host in the pilot seat. LAG=1 runs it at Net PktLag=100 PktLoss=2. Shots f6c_u*_{server,client1,both}.png.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b
T=${LAG:+_lag}
M=$(mark); echo "MARK $M"
$B "server|ttm.Eva.PerfLog 1" "client|ttm.Eva.PerfLog 1"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
[ -n "$LAG" ] && { /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 100 2; sleep 1; }
py "d.teleport('server',-58,-2400,-90); d.teleport('client',-60,-1000,90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; sleep 2.0
$B "client|EvaOut"; sleep 3.0
# float 1 m off the port cabin job, clipped
py "f6b.stand('client','CabinPort',150,0,0)"; sleep 1.0
$B "server|EvaAdriftStatus"; sleep 0.3
echo "UNCLIP $(mark)"
py "pw=d.pawn('client'); r=d.pc('client').get_control_rotation(); d.set_view('client',-55,r.yaw)"; sleep 0.5
py "d.key('client','E',1.9)"; sleep 0.9; capl f6c_u1_unclipping$T
sleep 1.6; capl f6c_u2_adrift_client$T
$B "server|EvaAdriftStatus" "client|EvaAdriftStatus"; sleep 0.3
py "d.look_at('server',(20,-2602,140), keep=True)"; sleep 0.6; capl f6c_u3_lamp_pilot$T; sleep 0.3; capl f6c_u3b_lamp_pilot$T
py "d.set_view('server',-5,-90)"; sleep 0.5; capl f6c_u4_pilot_line$T; sleep 0.35; capl f6c_u4b_pilot_line$T
sleep 3
$B "server|EvaAdriftStatus"; sleep 0.3
# back on the hull: float 61 cm off the door-arch rail and Grab (it is unclipped, so first fly there)
echo "RAIL $(mark)"
py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-700,-300,-250),keep=True)"; sleep 0.8
py "d.key('client','LeftMouseButton',3.0)"; sleep 1.2
$B "server|EvaAdriftStatus" "client|EvaAdriftStatus"; sleep 0.3; capl f6c_u5_onhull$T
sleep 2.5; $B "server|EvaAdriftStatus"; sleep 1.0
$B "server|EvaAdriftStatus"; sleep 0.3
# clip on again at the D-ring (real Use, 1 s)
echo "CLIP $(mark)"
py "import usetrace as u; u.put_still('client',-88,-330,40); d.look_at('client',(-88,-430,170),keep=True)"; sleep 0.8
py "p.use('client','EVA_DRing_1',1.4)"; sleep 2.2
$B "server|EvaAdriftStatus" "client|EvaAdriftStatus"; sleep 0.3; capl f6c_u6_clipped_again$T
$B "server|MissionStatus"; sleep 0.5
$B "client|EvaIn"; sleep 2.5
[ -n "$LAG" ] && /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0
tail -n +$M $LOG | grep -a "\[EVA\]\|Adrift\|ADRIFT\|Fee recorded\|Use begin\|Use complete\|refused\|unclip\|Unclip\|PERF\|Phase" | grep -av "Bridge\]\|Drive\]\|\[Move\]" | cut -c1-30,40-300
