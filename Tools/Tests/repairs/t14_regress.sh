#!/bin/bash
# F5 copy of flight/f4_regress.sh with BOTH players teleported aboard (the client was left on the dock otherwise: 200 ground-crew fee). F4 regression: field off (template), clean cargo/passenger run with both players aboard, client in the pilot seat.
# Usage: f4_regress.sh Cargo|Passenger. Prints Cruise length, payout lines.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
RUN=${1:-Cargo}
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
waitlog $M "Arrival distance reached" 200
waitlog $M "Phase.*Unload" 60
sleep 1
if [ "$RUN" = "Cargo" ]; then
  $B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
  $B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
fi
$B "server|PayoutStatus"; sleep 1.5
since $M "Cruise leg\|Arrival distance\|Fee recorded\|LogPayout\|Payout\|NET\|Rating\|hazard\|Late arrival\|\[Field\]" | head -40
