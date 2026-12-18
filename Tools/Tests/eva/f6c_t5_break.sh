#!/bin/bash
# F6c test 5 (PIE 2P, Lvl_CargoRun): break it. The client leaves (console "disconnect") while adrift, while towed by the
# host, and while the tug is called for them; after each it rejoins with "open 127.0.0.1:17777". Expect on the server:
# no fee for the gone player's tug, the tow ends ("left"), no errors. Then the late join: the host goes adrift, the
# client rejoins and must see it (EvaAdriftStatus on the client, wrist/pilot line/lamp). Last: the host looks at the
# client up close with a Use prompt check (no "Use" on a crewmate). Shots f6c_b*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; sleep 0.3
F="import f6c, f6b, usetrace as u"
M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
rejoin() { $B "client|open 127.0.0.1:17777"; sleep 9; loadf6b; py "f6b.log('REJOIN pcs %s' % sorted(d.pcs()))"; }
outpair() { py "d.teleport('server',60,-1000,90); d.teleport('client',-60,-1000,90)"; sleep 1.0
  $B "client|EvaOut"; sleep 2.0; [ "$1" = both ] && { $B "server|EvaOut"; sleep 2.5; }; }
echo "DC1 adrift $(mark)"; outpair; $B "client|EvaUnclip"; sleep 1.5; $B "client|disconnect"; sleep 3
$B "server|EvaAdriftStatus" "server|EvaStatus server"; sleep 0.5; rejoin
echo "DC2 towed $(mark)"; outpair both; $B "client|EvaUnclip"; sleep 1.0
py "$F; u.put_still('server',-60,-250,420); u.put_still('client',-60,-130,420)"; sleep 0.5; py "import f6c; f6c.aim_grab('server','client')"; sleep 1.0
$B "client|disconnect"; sleep 3; $B "server|EvaAdriftStatus" "server|EvaStatus server"; sleep 0.5
py "d.teleport('server',60,-1000,90)"; sleep 1; $B "server|EvaIn"; sleep 1; rejoin
echo "DC3 tug $(mark)"; outpair; $B "client|EvaUnclip"; sleep 1.0; $B "client|EvaBeacon 3"; sleep 4.5; $B "client|disconnect"; sleep 12
$B "server|EvaAdriftStatus" "server|MissionStatus"; sleep 0.5; rejoin
echo "LATE $(mark)"; py "d.teleport('server',60,-1000,90)"; sleep 1; $B "server|EvaOut"; sleep 2.5; $B "server|EvaUnclip"; sleep 1.0
$B "client|disconnect"; sleep 3; rejoin; sleep 2
$B "client|EvaAdriftStatus"; sleep 0.5; py "d.teleport('client',20,-2470,-90)"; sleep 1.0
py "d.look_at('client',(20,-2602,150),keep=True)"; sleep 0.6; capl f6c_b1_latejoin_sees_adrift
py "d._lookers.pop('client', None)"; py "d.teleport('server',60,-1000,90)"; sleep 1; $B "server|EvaIn"; sleep 1
echo "USE $(mark)"; py "d.teleport('server',0,-1000,90); d.teleport('client',0,-880,-90)"; sleep 1.0
py "import f6c; f6c.aim('server','client')"; sleep 0.5; capl f6c_b2_look_at_crewmate; py "d.key('server','E',0.6)"
sleep 1
tail -n +$M $LOG | grep -a "^DC\|EVA\] Tow\|ADRIFT\|Adrift\|adrift\|Tug\|tug\|Fee recorded\|AdriftStatus:  \|REJOIN\|Logout\|left\|EndPlay\|Error\|error\|Ensure\|Use begin\|Use refused\|Use:" | grep -av "Bridge\]\|Drive\]\|\[Move\]\|LogEOS\|Perf (" | cut -c1-30,40-300
