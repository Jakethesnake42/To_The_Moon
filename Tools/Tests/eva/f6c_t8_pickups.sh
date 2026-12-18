#!/bin/bash
# F6c retest (PIE 2P, Lvl_PassengerRun, lag 100/2 unless LAG=0): four tug pickups in a row in Cruise of a passenger run
# (client, host, client, host: EvaOut, EvaUnclip, EvaBeacon 1, wait for the pickup). Each must land on its own clear
# spot within about 2 m of PF_CrewQuarters, never on a seat or through a wall ("crew quarters spot N cm from the point").
# The ones already picked up stay where they landed. Shots f6c_q*.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "server|NavField template"; sleep 0.5; $B "server|MissionStart Passenger"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
[ "${LAG:-1}" = "1" ] && { $NL 100 2; sleep 1; }
n=0
for W in client server client server; do n=$((n+1))
  echo "PICK$n $W $(mark)"; py "d.teleport('$W',-60,-1000,90)"; sleep 1; $B "$W|EvaOut"; sleep 2.5; $B "$W|EvaUnclip"; sleep 1; $B "$W|EvaBeacon 1"
  sleep 12.5; py "import f6c; f6c.quarters_check('$W','pick$n')"; sleep 0.3
done
capl f6c_q1_four_pickups
[ "${LAG:-1}" = "1" ] && $NL 0 0
since $M "crew quarters\|QUARTERS\|Tug called\|spot\|PICK" | grep -v "Bridge\]" | cut -c30-300
