#!/bin/bash
# F4 soak on AUTO: random seeds, a cargo run with the leg's own field plus NavFieldNow after each field passes.
# Usage: f4_soak.sh <tag> [Cargo|Passenger]
cd $(dirname $0); source f4_lib.sh
T=${1:-S1}; RUN=${2:-Cargo}
M=$(mark); echo "MARK $M"
$B "server|NavField on seed random"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 1.5
py "d.teleport('server',60,-1380,-90)"; sleep 1
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
for k in 1 2 3 4; do
  M2=$(mark)
  waitlog $M2 "\-> passed\|Arrival distance reached" 120
  tail -n +$M2 $LOG | grep -a -q "Arrival distance reached" && break
  $B "server|NavFieldNow"; sleep 1
done
$B "server|NavFieldStatus server"; sleep 1
since $M "Wake (reached\|Wake\b\|Field behind\|HIT:\|Glancing\|Near miss\|Session:\|NavFieldNow\|Arrival distance" | cut -c30-300
