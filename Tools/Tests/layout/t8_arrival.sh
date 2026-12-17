#!/bin/bash
# Arrival with the client outside (AUTO cruise): client EvaOut, puffs away; at docking the reel-in hauls them in and
# sets them down in the hold by the door. Then a late join in flight lands at crew quarters (cabin).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
loadlt
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart Cargo"; sleep 1.5
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 1
py "d.teleport('server',60,-1720,-90); d.teleport('client',-60,-560,90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
echo "JOIN $(mark)"; $B "client|reconnect"; sleep 10; py "f6.st('after join')"; sleep 1; capl t8_latejoin
echo "OUT $(mark)"; $B "client|EvaOut"; sleep 1.5; py "f6.put_pawn('client',100,600,250)"; sleep 1
py "d.set_view('client',0,90)"; for i in 1 2; do py "d.key('client','SpaceBar',0.15)"; sleep 0.6; done
$B "client|EvaStatus"; sleep 1
waitlog $M "Arrival: reeling in" 120; py "d.teleport('server',60,-900,90); d.set_view('server',-5,90)"; sleep 2; capl t8_reelin
waitlog $M "reeled back inside\|Hauled in" 40; sleep 1.5; py "f6.st('after reel-in')"; sleep 0.5; capl t8_setdown
$B "server|EvaStatus"; sleep 1
since $M "joins after lift-off\|crew quarters\|EVA\]\|F6\]\|ThePower.*outside" | grep -v "Bridge\|Reel Eva\|EVA: 11" | cut -c30-260 | head -40
echo "CORR $(corr $M)"
