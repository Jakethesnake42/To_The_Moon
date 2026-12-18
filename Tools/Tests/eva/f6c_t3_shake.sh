#!/bin/bash
# F6c test 3 (PIE 2P, Lvl_CargoRun): asteroid shake-offs. PART=1 (default): client clipped, holding the door-arch rail
# (61 cm off it), unbraced: ttm.Eva.TestRockHit 2 -> thrown off, swings out on the line (positions on both machines);
# TestRockHit 6 -> nothing; braced (Left Ctrl) + TestRockHit 2 -> stays on; unclipped + TestRockHit 2 heavy -> thrown
# off, cause Event. PART=2: host and client both on rails (door arch, port and starboard), unbraced: TestNearMiss ->
# both thrown off; A2: the clipped swing-out on the port flank rail (Grab let go after the hit); then the client clipped on the windshield-top rail and a real NavRock medium on the nose.
# LAG=1: Net PktLag=100 PktLoss=2. Shots f6c_s*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; sleep 0.3
T=${LAG:+_lag}; F="import f6c, f6b, usetrace as u"
M=$(mark); echo "MARK $M"
$B "server|ttm.Eva.PerfLog 1" "client|ttm.Eva.PerfLog 1"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
[ -n "$LAG" ] && { $NL 100 2; sleep 1; }
onrail() { py "$F; u.put_still('$1',$2,-460,0); d.look_at('$1',($3,-300,-250),keep=True)"; sleep 0.7; py "d.key('$1','LeftMouseButton',${4:-6})"; sleep 1.0; }
if [ "${PART:-1}" = "1" ]; then
py "d.teleport('server',20,-2470,-90); d.teleport('client',-60,-1000,90)"; sleep 1.0
$B "client|EvaOut"; sleep 3.0
echo "A $(mark)"; onrail client -260 -700 6
py "$F; f6c.track('client',4.5,0.25,'A')"; $B "server|ttm.Eva.TestRockHit 2"; sleep 0.6; capl f6c_s1_shaken_clipped$T; sleep 4.5
echo "B $(mark)"; onrail client -260 -700 4
$B "server|ttm.Eva.TestRockHit 6"; sleep 1.5; py "$F; f6c.where('client','B 6m')"; sleep 2
echo "C $(mark)"; onrail client -260 -700 5
py "d.key('client','LeftControl',4)"; sleep 0.8; $B "server|ttm.Eva.TestRockHit 2"; sleep 1.2; py "$F; f6c.where('client','C braced')"; $B "server|EvaStatus server"; sleep 3
echo "D $(mark)"; $B "client|EvaUnclip"; sleep 0.8; onrail client -260 -700 4
py "$F; f6c.track('client',3,0.5,'D')"; $B "server|ttm.Eva.TestRockHit 2 heavy"; sleep 1.0; $B "server|EvaAdriftStatus"; sleep 2.5
py "f6c.lamp_text('server'); f6c.lamp_text('client')" 
py "d.teleport('client',-60,-1000,90)"; sleep 1.0; $B "client|EvaIn"; sleep 1.5
else
py "d.teleport('server',60,-1000,90); d.teleport('client',-60,-1000,90)"; sleep 1.0
$B "client|EvaOut"; sleep 2.0; $B "server|EvaOut"; sleep 3.0
echo "E $(mark)"; onrail client -260 -700 5; onrail server 260 700 4
py "$F; f6c.track('client',3,0.5,'E'); f6c.track('server',3,0.5,'Eh')"; $B "server|ttm.Eva.TestNearMiss"; sleep 0.6; capl f6c_s2_nearmiss$T; sleep 3
$B "server|EvaIn"; sleep 1.5
# A2: the swing-out, clipped, on the port flank rail mid-hold (clear of the hull below); Grab released 0.6 s after the hit
echo "A2 $(mark)"; py "$F; u.put_still('client',-262,-1000,301); d.look_at('client',(-700,-1000,301),keep=True)"; sleep 0.7
py "d.key('client','LeftMouseButton',1.6)"; sleep 1.0
py "$F; f6c.track('client',6,0.5,'A2')"; $B "server|ttm.Eva.TestRockHit 2"; sleep 1.2; capl f6c_s1b_swing$T; sleep 5
echo "F $(mark)"; py "$F; u.put_still('client',0,-2650,160); d.look_at('client',(0,-2588,225),keep=True)"; sleep 0.8; py "d.key('client','LeftMouseButton',9)"; sleep 1.2
$B "server|EvaStatus server"; sleep 0.3
py "$F; f6c.track('client',8,0.5,'F')"; $B "server|NavRock medium 0 0 4"; sleep 4.3; capl f6c_s3_navrock$T; sleep 4
py "d.teleport('client',-60,-1000,90)"; sleep 1.0; $B "client|EvaIn"; sleep 1.5
fi
[ -n "$LAG" ] && $NL 0 0
tail -n +$M $LOG | grep -a "\[EVA\].*\(shake\|Shake\|shaken\|thrown\|Rock\|rock\|ADRIFT\|Event\|grip\|Grip\|rail\)\|\[F6C\]\|AdriftStatus:  \|braced\|Asteroid\|\[Field\].*\(hit\|Hit\|near\)\|Fee recorded\|^[A-F] " | grep -av "Bridge\]\|Drive\]\|\[Move\]" | cut -c1-30,40-300
