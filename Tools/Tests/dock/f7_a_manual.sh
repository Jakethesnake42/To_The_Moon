#!/bin/bash
# F7 run A (2P PIE, Lvl_CargoRun): the host flies the approach by hand (AUTO off at Docking, throttle 0), the client mans
# the station with Use during the cruise and backs in cleanly with the keys (f7.fly). Shots: the operator's view mid
# back-in, the cockpit DOCKING STN lamp, the cockpit monitor on AUTO (DOCK), the gate from the cockpit. Then unload,
# sign, refuel, depart, payout: the DOCKING results row and NET. FINISH=0 stops after the latch.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "f7.man('client')"; sleep 3; ds client
toarrive $M 120; echo "ARRIVE $(mark)"
[ "${AUTOAPP:-0}" = "0" ] && { $B "server|NavAuto off" "server|NavInput 0 0 0 0"; }
py "f7.track(200, 2.0, ('server',), 'A')"
py "d.teleport('server', -58, -2620, -90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 2   # cabin refit: the cockpit is 200 further forward
waitlog $M "gate at 80 m off it" 20
# the gate from the cockpit: wait until the gate is about 300 m out
for i in $(seq 1 200); do tail -n +$M $LOG | grep -a "F7T. A server phase APPROACH" | tail -1 | grep -aq "gate [0-2][0-9][0-9]$\|gate [0-9][0-9]$" && break; sleep 0.25; done
capl f7_a_gate_cockpit
waitlog $M "Phase Turnaround -> BackIn" 60
py "f7.fly('client', far=${FAR:-1.0}, near=${NEAR:-0.4})"
sleep 8; capl f7_a_backin_1
sleep 6; py "d.set_view('server', -35, -90)"; sleep 1; capl f7_a_backin_lamp
waitlog $M "LATCHED" 120; echo "LATCHED $(mark)"
waitlog $M "Phase 7/9: Cargo Unload" 15
dlog $M | grep -av "F7T. A " | head -80
[ "${FINISH:-1}" = "0" ] && exit 0
sleep 1; py "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 2
capl f7_a_results
py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/payout'); import rc; rc.state('results')"; sleep 0.5
since $M "Fee recorded\|LogPayout\|NET\|Rating\|Docking\|DOCKING\|\[RC\]" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -50
