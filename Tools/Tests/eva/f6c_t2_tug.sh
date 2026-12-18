#!/bin/bash
# F6c test 2 (PIE 2P, Lvl_CargoRun): the tug, then far drift. lmanual. Host stands in the cockpit by the CREW OUTSIDE
# lamp. Client EvaOut, floats 1.5 m off the port cabin job, EvaUnclip, then EvaBeacon 3: the tug is called (honk, PA
# radio line and notice on both machines), 10 s later the client is back in the crew quarters, suited and walking, the
# reel free, a 100 crew tow on the ledger under Airlock and recovery. Then far drift: the client goes out again, unclips,
# is put 64 m off the nearest rail moving outward at 200 cm/s: the tug is called at once (past 60 m) and the outward
# speed dies past 65 m. LAG=1: Net PktLag=100 PktLoss=2. Shots f6c_g*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; sleep 0.3
T=${LAG:+_lag}; F="import f6c, f6b"
M=$(mark); echo "MARK $M"
$B "server|ttm.Eva.PerfLog 1" "client|ttm.Eva.PerfLog 1"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
[ -n "$LAG" ] && { $NL 100 2; sleep 1; }
py "d.teleport('server',20,-2470,-90); d.teleport('client',-60,-1000,90)"; sleep 1.0
$B "client|EvaOut"; sleep 3.0
py "$F; f6b.stand('client','CabinPort',150,0,0)"; sleep 1.0
echo "UNCLIP $(mark)"; $B "client|EvaUnclip"; sleep 1.5
py "d.look_at('server',(20,-2602,150), keep=True)"; sleep 0.8; capl f6c_g1_lamp_adrift$T
echo "TUG $(mark)"; $B "client|EvaBeacon 3"   # the requester's own pawn; sleep 3.6
capl f6c_g2_tug_called$T; sleep 1.5
$B "server|EvaAdriftStatus" "client|EvaAdriftStatus"; sleep 0.3
py "d.look_at('server',(20,-2602,150), keep=True)"; sleep 0.5; capl f6c_g3_lamp_tug$T
sleep 6.5
echo "PICKUP $(mark)"; sleep 1.0
py "$F; f6c.where('client','after pickup')"; capl f6c_g4_back_in_quarters$T
$B "server|EvaAdriftStatus" "server|EvaStatus server"; sleep 0.5
$B "server|MissionStatus"; sleep 0.5
# far drift (SKIPFAR=1 skips it)
if [ "${SKIPFAR:-0}" != "1" ]; then
echo "FAR $(mark)"
py "d.teleport('client',-60,-1000,90)"; sleep 1.0
$B "client|EvaOut"; sleep 3.0; $B "client|EvaUnclip"; sleep 1.0
py "import usetrace as u; u.put_still('client',-6600,-1300,200)"; sleep 0.6
py "$F; f6c.where('client','far start'); f6c.push('client',-200,0,0); f6c.track('client',9,0.5,'FAR')"; sleep 9.5
$B "server|EvaAdriftStatus"; sleep 4
py "$F; f6c.where('client','far end')"
$B "client|EvaIn"; sleep 1.5
fi
[ -n "$LAG" ] && $NL 0 0
tail -n +$M $LOG | grep -a "\[EVA\].*\(Tug\|tug\|ADRIFT\|adrift\|Adrift\|unclip\|safe\|clipped\|Inside\)\|AdriftStatus:  \|Fee recorded\|PA\]\|Radio\|radio\|\[F6C\]\|Notice\|notice\|Reel\|reel" | grep -av "Bridge\]\|Drive\]\|\[Move\]" | cut -c1-30,40-300
