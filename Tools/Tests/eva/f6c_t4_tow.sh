#!/bin/bash
# F6c test 4 (PIE 2P, Lvl_CargoRun): towing an adrift crewmate. lmanual. RES=server (default: host rescues the client)
# or RES=client (roles swapped). Both EvaOut; the towed one EvaUnclips. Both floated behind the rear door (outside),
# the rescuer 1.2 m from the towed one, looking at them: Grab tap -> "Tow: ... takes ...'s hand". The towed one puffs
# (Jump, weak x0.35). The rescuer self-reels (R) into the hold: the towed one crosses the hatch plane -> back inside,
# "no tow" (no 100 fee). Then RMB tap (gentle let go) and RMB hold (throw). Pair positions on both machines every
# 0.25 s (smoothness / rubber-banding). LAG=1: Net PktLag=100 PktLoss=2. Shots f6c_w*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; sleep 0.3
R=${RES:-server}; [ "$R" = server ] && W=client || W=server
T=${LAG:+_lag}_$R; F="import f6c, f6b, usetrace as u"
M=$(mark); echo "MARK $M rescuer $R towed $W"
$B "server|ttm.Eva.PerfLog 1" "client|ttm.Eva.PerfLog 1"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
[ "${SKIPGO:-0}" = "1" ] || lmanual >/dev/null
[ -n "$LAG" ] && { $NL 100 2; sleep 1; }
grabpair() {  # $1 = rescuer y; float both behind and above the door (clear of AR_Berth_Deck, the depot deck behind the
  # ship at z 35, which is solid in Cruise), rescuer aims at the towed one and taps Grab
  py "$F; u.put_still('$R',-60,${1:--250},420); u.put_still('$W',-60,$((${1:--250}+120)),420)"; sleep 0.5
  py "import f6c; f6c.aim_grab('$R','$W')"; sleep 0.8
}
py "d.teleport('server',60,-1000,90); d.teleport('client',-60,-1000,90)"; sleep 1.0
$B "client|EvaOut"; sleep 2.0; $B "server|EvaOut"; sleep 3.0
$B "$W|EvaUnclip"; sleep 1.0
echo "GRAB $(mark)"; grabpair -250
$B "server|EvaAdriftStatus"; sleep 0.3
py "$F; f6c.pair('held')"; capl f6c_w1_tow_held$T
py "import f6c; f6c.aim('$W','$R')"; sleep 0.3; capl f6c_w1b_towed_looks_back$T
echo "PUFF $(mark)"; py "$F; f6c.pair('before puff'); d.set_view('$W',0,0); d.key('$W','SpaceBar',0.1)"; sleep 0.25; py "$F; f6c.pair('after puff')"; sleep 1.0
echo "REEL $(mark)"; py "$F; f6c.ptrack(14,0.25,'REEL')"; py "d.set_view('$R',0,-90); d.key('$R','R',13)"; sleep 4; capl f6c_w2_tow_reel$T; sleep 10
# the reel stops the rescuer just inside the hatch with the towed one 1.2 m behind, outside: walk in to bring them across
echo "WALKIN $(mark)"; py "$F; f6c.ptrack(6,0.5,'WALKIN'); d.walk('$R',20,-900,look='forward')"; sleep 6.5
$B "server|EvaAdriftStatus"; sleep 0.5
# props are refused while towing: at the antenna dish holding the towed one, Grab on the dish is the tow's press
echo "DISH $(mark)"; $B "$W|EvaOut"; sleep 2.5; $B "$R|EvaOut"; sleep 2.5; $B "$W|EvaUnclip"; sleep 1.0
py "$F; f6b.stand('$R','Antenna',110,0,0); f6c.put_behind('$R','$W',120)"; sleep 0.6; py "import f6c; f6c.aim_grab('$R','$W')"; sleep 0.8
py "$F; e = f6b.at_job('Antenna',0,0,0); d.look_at('$R',(e.x,e.y,e.z),keep=True)"; sleep 0.6; capl f6c_w3_dish_towing$T
py "d.key('$R','LeftMouseButton',0.15)"; sleep 1.0; py "d._lookers.pop('$R', None)"; $B "server|EvaStatus server"; sleep 0.5
# RMB tap then RMB hold-throw, out behind the door again (the towed one unclipped again if they clipped on)
echo "TAP $(mark)"; $B "$W|EvaOut"; sleep 2.5; $B "$R|EvaOut"; sleep 2.5; $B "$W|EvaUnclip"; sleep 1.0
grabpair -250; py "$F; f6c.ptrack(2.5,0.25,'TAP')"; py "d.key('$R','RightMouseButton',0.12)"; sleep 2.6
echo "THROW $(mark)"; grabpair -250; py "d.set_view('$R',0,90)"; sleep 0.3; py "$F; f6c.ptrack(3,0.25,'THROW')"; py "d.key('$R','RightMouseButton',1.2)"; sleep 3.2
$B "server|EvaAdriftStatus"; sleep 0.3
py "d.teleport('server',60,-1000,90); d.teleport('client',-60,-1000,90)"; sleep 1.0; $B "client|EvaIn" "server|EvaIn"; sleep 1.5
$B "server|MissionStatus"; sleep 0.5
[ -n "$LAG" ] && $NL 0 0
tail -n +$M $LOG | grep -a "\[EVA\] Tow\|Grab\|grab\|ADRIFT\|safe\|puff\|Puff\|\[F6C\]\|AdriftStatus:  \|Fee recorded\|Fees\|refused\|^[A-Z]* [0-9]" | grep -av "Bridge\]\|Drive\]\|\[Move\]" | cut -c1-30,40-400
