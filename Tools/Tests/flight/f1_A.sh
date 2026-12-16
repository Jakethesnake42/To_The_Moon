#!/bin/bash
# F1 test A: AUTO regression. MissionStart, checks done, LaunchNow, Cruise leg on AUTO, arrival, docking, then (cargo)
# unload, sign, refuel, depart to Payout. Usage: f1_A.sh Cargo|Passenger [tag]
cd $(dirname $0); source f1_lib.sh
RUN=${1:-Cargo}; T=${2:-A}
M=$(mark); echo "MARK $M"
loadf1
$B "server|MissionStart $RUN"; sleep 1.5
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
waitlog $M "Arrival distance reached" 200
$B "server|NavStatus" "client|NavStatus"
waitlog $M "Phase.*Unload" 60
sleep 1
if [ "$RUN" = "Cargo" ]; then
  $B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
  $B "server|MissionStatus"; sleep 1
  $B "server|NozzleToPort"; sleep 2; $B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
  $B "server|PayoutStatus" "server|MissionStatus"; sleep 1
fi
since $M "LogMission.*Phase\|\[Nav\]\|\[Exterior\]\|\[Deck\]\|Payout\|Error\|Warning: \[" | grep -v "Phases:" 
echo "CORR $(corr $M)"
