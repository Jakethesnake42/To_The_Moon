#!/bin/bash
# F6c test 6 (PIE 2P, Lvl_CargoRun): a clean cargo run (as repairs/t14_regress.sh) with one adrift + tug in Cruise:
# the client goes out, unclips (150 spacewalk report) and calls the tug with EvaBeacon 3 (100 crew tow, back in the crew
# quarters); then unload, sign, refuel, depart, payout. Expect the results card's "Airlock and recovery" lines
# (report 150 + tug 100) and NET 2,850 - 250 = 2,600. Shots f6c_r* (the results card on both screens).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
echo "ADRIFT $(mark)"; py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaOut"; sleep 2.5; $B "client|EvaUnclip"; sleep 1.5
$B "client|EvaBeacon 3"; sleep 14.5; $B "client|EvaSuit off"; sleep 1; py "d.teleport('client',-60,-1300,-90)"; sleep 1
waitlog $M "Arrival distance reached" 200
waitlog $M "Phase.*Unload" 60
sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 2
capl f6c_r1_results
py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/payout'); import rc; rc.state('results')"; sleep 0.5
since $M "Cruise leg\|Arrival distance\|Fee recorded\|LogPayout\|Payout\|NET\|Rating\|Tug\|ADRIFT\|\[RC\]" | grep -v "Bridge\]" | cut -c30-260 | head -60
