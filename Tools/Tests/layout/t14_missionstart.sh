#!/bin/bash
# MissionStart with a player outside: the client goes out in Cruise (AUTO), then the host restarts the mission. The client
# must land on the hold floor clear of the cart (PF_HoldCart ~(-130,-560)), both suits back in the locker (2 of 2 free).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
loadlt
[ "${SKIPGO:-0}" = "1" ] || lcruise
M=$(mark); echo "MARK $M"
echo "OUT $(mark)"; $B "client|EvaOut"; sleep 1.5; py "f6.put_pawn('client',100,600,250)"; sleep 1.5
$B "server|EvaSuit on"; sleep 1; $B "server|EvaStatus"; sleep 1; py "f6.st('outside before MissionStart')"
echo "RESTART $(mark)"; $B "server|MissionStart Cargo"; sleep 4
py "f6.st('after MissionStart')"; $B "server|EvaStatus" "client|EvaStatus"; sleep 1.5
py "d.teleport('server',60,-1000,90); d.look_at('server',(-130.0,-560.0,66.0))"; sleep 1.5; capl t14_after_restart
since $M "EVA\]\|LogEVA\|F6\]\|Mission\|suit\|Suit\|cart\|Cart\|set down\|sets down" | grep -v "Bridge\|Reel Eva\|Tuning" | cut -c30-300 | head -60
echo "CORR $(corr $M)"
