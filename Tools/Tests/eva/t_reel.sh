#!/bin/bash
# F6a reel (client outside on reel 1 = EVA_Reel_1 / EvaTetherReel_2): puff out to the line end, self-reel (R),
# host cranks to about 5 m, LOCK, hard turn (stops at 5 m), unlock, then client braced on the rail while the host cranks
# (LINE JAMMED). Screenshots reel_*. Usage: t_reel.sh [tag]   (needs SKIPGO=1 to reuse a running cruise)
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
T=${1:-reel}
[ "${SKIPGO:-0}" = "1" ] || goout
M=$(mark); echo "MARK $M"
py "f6.mon(90,1.0,'$T')"
py "d.teleport('server',-90,-613,180); d.set_view('server',-5,180)"
py "d.set_view('client',0,180)"; sleep 0.3
for i in 1 2 3; do py "d.key('client','SpaceBar',0.12)"; sleep 0.5; done
sleep 9; $B "client|EvaStatus"; cap6 ${T}_lineend; sleep 1
echo "SELF $(mark)"; py "d.key('client','R',5.0)"; sleep 2.5; cap6 ${T}_selfreel; sleep 3; $B "client|EvaStatus"; sleep 1
echo "CRANK $(mark)"; py "f6.use('server','EVA_Reel_1',12.0,'Crank')"; sleep 4; cap6 ${T}_crank; sleep 4; $B "client|EvaStatus"; sleep 5; $B "client|EvaStatus"; sleep 1
echo "LOCK $(mark)"; py "f6.use('server','EVA_Reel_1',0.3,'Lever')"; sleep 1.5; $B "client|EvaStatus" "server|EvaStatus server"
$B "server|NavInput 0 -1 -1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 3; $B "client|EvaStatus"; cap6 ${T}_locked; sleep 3
$B "server|NavInput 0 1 1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 2; $B "client|EvaStatus"
py "f6.use('server','EVA_Reel_1',0.3,'Lever')"; sleep 1.5
echo "JAM $(mark)"; $B "client|EvaIn"; sleep 1; $B "client|EvaOut"; sleep 1.2
py "d.key('client','LeftMouseButton',14); d.key('client','LeftControl',14)"; sleep 1.5
py "f6.use('server','EVA_Reel_1',8.0,'Crank')"; sleep 4; cap6 ${T}_jammed; sleep 5; $B "client|EvaStatus"; sleep 1
since $M "EVA\]\|ThePower-2388\|JAM\|Jam\|LOCK\|Lock\|EvaStatus: .*reel\|Use \(begin\|complete\)\|^SELF\|^CRANK\|^LOCK\|^JAM\|thrown\|shaken\|past the end\|Error for" | grep -v "Bridge" | cut -c30-250 | head -80
echo "CORR $(corr $M)"
