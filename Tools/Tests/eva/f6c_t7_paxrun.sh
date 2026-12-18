#!/bin/bash
# F6c test 7 (PIE 2P, Lvl_PassengerRun): passenger run with P-04 left at the gate (the card's pip goes hollow red,
# "didn't fly"), and two tug pickups in Cruise (client, then host) to see where the crew-quarters pickup puts each
# (Lvl_PassengerRun's PF_CrewQuarters has seats 3A/3B at +-80 cm along its local Y). Shots f6c_p*.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
for X in P-01 P-02 P-03; do $B "server|PaxAboard $X"; sleep 1; done; sleep 1
for X in P-01 P-02 P-03; do $B "server|PaxSeat $X"; sleep 1; done
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
echo "TUG1 $(mark)"; py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaOut"; sleep 2.5; $B "client|EvaUnclip"; sleep 1; $B "client|EvaBeacon 3"
sleep 4; echo "TUG2 $(mark)"; py "d.teleport('server',60,-1000,90)"; sleep 1; $B "server|EvaOut"; sleep 2.5; $B "server|EvaUnclip"; sleep 1; $B "server|EvaBeacon 3"
sleep 15; py "import f6c; f6c.where('client','pickup1'); f6c.where('server','pickup2')"; capl f6c_p1_two_pickups
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 4
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
waitlog $M "Arrival distance reached" 200
waitlog $M "Phase.*\(Unload\|Disembark\|Attraction\)" 60
sleep 1; $B "server|PaxRelease All"; sleep 3
$B "server|PayoutStatus"; sleep 2
since $M "Phase\|Fee recorded\|Run summary\|NET\|Tug\|pickup\|back in the crew" | grep -v "Bridge\]" | cut -c30-260 | head -50
