#!/bin/bash
# F2 fuel-out test on Lvl_PassengerRun (load the map first, PIE running): new passenger mission, launch, Cruise; host in
# the pilot seat (the client, real Use on FD_PilotSeat); AUTO on|off; NavFuel 0, watch the coast (NavStatus on both machines every 3 s, crates/bags sampled for
# "the hold stays asleep"), screenshots of the pilot HUD; then NavFuel 50 ("Fuel back").
# Usage: f2_fuelout.sh on|off [tag] [lag_ms loss_pct]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
AUTO=${1:-on}; TAG=${2:-fuel_$AUTO}
M=$(mark); echo "MARK $M"
loadf2
$S/net_lag.sh 0 0
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "@py|$P; d.teleport('server',80,-800,0); d.teleport('client',-60,-460,-90)"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1
sleep 3
if [ -n "$3" ]; then $S/net_lag.sh $3 ${4:-0}; fi
$B "@py|$P; d.stop(); d.teleport('server',60,-1150,90); d.teleport('client',60,-1380,-90)"; sleep 1.5
py "p.use('client','FD_PilotSeat')"; sleep 2.5
if [ "$AUTO" = "off" ]; then $B "server|NavAuto off"; sleep 1; fi
$B "server|NavStatus" "client|NavStatus"; sleep 0.5
$B "@py|$P; f2.sample(40,1.0,'$TAG')"; sleep 1
F0=$(mark)
$B "server|NavFuel 0"; sleep 2
$B "server|NavStatus" "client|NavStatus"; sleep 1
cap2 ${TAG}_dry
for i in 1 2 3 4 5 6 7 8 9; do sleep 3; $B "server|NavStatus"; done
$B "client|NavStatus"; sleep 0.5
cap2 ${TAG}_coast
F1=$(mark)
$B "server|NavFuel 50"; sleep 2; $B "server|NavStatus" "client|NavStatus"; sleep 1
cap2 ${TAG}_back
sleep 3; $B "server|NavStatus"
waitlog $M "SUMMARY $TAG" 40; sleep 0.3
py "d.key('client','SpaceBar',hold=0.2)"; sleep 1; $B "server|NavAuto on"
since $M "pilot seat\|OUT OF FUEL\|Fuel back\|Felt motion\|Nav Flight\|Nav Cruise\|KickAll\|Loose body\|NavFuel\|fuel " | grep -v "Bridge\]\|Cmd:" | cut -c1-30,52-330
echo "after NavFuel 0: $(tail -n +$F0 $LOG | head -n $((F1-F0)) | grep -a -c 'Felt motion on') 'Felt motion on' lines, $(tail -n +$F0 $LOG | head -n $((F1-F0)) | grep -a -c '\[Nav\] OUT OF FUEL at') 'OUT OF FUEL at' lines"
summ $TAG
echo "CORR $(corr $M)"
