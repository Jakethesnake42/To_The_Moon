#!/bin/bash
# Art retest setup: Passenger mission into Cruise with the sign off, P-03/P-04 Stretch wants (lamps light 30 s later),
# P-02 Upset wanting a drink, P-01 Happy. Waits until a call lamp rings. Usage: s12r_cruise_setup.sh
cd $(dirname $0); source s12_lib.sh
M=$(mark)
loads12; $B "@py|import importlib, s12r; importlib.reload(s12r)"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"
for i in $(seq 1 60); do tail -n +$M $LOG | grep -aq "Phase 5/10: Cruise" && break; sleep 0.5; done
$B "server|SeatBeltSign off"; sleep 0.5
$B "server|PaxWant P-03 Stretch" "server|PaxWant P-04 Stretch"; sleep 0.5
$B "server|PaxMood P-02 30"; $B "server|PaxWant P-02 Drink"; $B "server|PaxMood P-01 88"; sleep 0.5
for i in $(seq 1 80); do tail -n +$M $LOG | grep -aq "presses the call button" && break; sleep 0.5; done
sleep 1
tail -n +$M $LOG | grep -a "call button\|Phase 5" | cut -c1-160
