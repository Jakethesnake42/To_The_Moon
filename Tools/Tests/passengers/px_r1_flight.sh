#!/bin/bash
# Retest 1 + 6, one mission: sign lamp per phase (Boarding, Pre-flight, Launch, Cruise, Arrival); launch throws (P-01 1A
# and P-02 1B unbelted, P-03 standing at the port hull wall, P-04 standing by the rack); then in Cruise everyone belted
# but P-01 (1A) and MissionNext into the docking (brake + clunk). Usage: px_r1_flight.sh [tag]
cd $(dirname $0); source px_lib.sh
T=${1:-flight}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
py "px.looks('Boarding $T')"; sleep 0.3
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
py "px.looks('Preflight $T')"; sleep 0.3
$B "server|PreflightAllDone"; sleep 1.5
$B "server|PaxUnbelt P-01"; sleep 0.4; $B "server|PaxUnbelt P-02"; sleep 0.4
$B "server|PaxStand P-03"; sleep 0.4; $B "server|PaxStand P-04"; sleep 1.5
py "px.place('P-03',-163,-800,125,-90); px.place('P-04',100,-740,125,-90); d.teleport('server',-120,-1450,70); d.set_view('server',-15,70); d.teleport('client',-60,-460,-90); d.set_view('client',-12,-90)"
sleep 1.5
$B "server|LaunchNow"
py "px.track(('P-01','P-02','P-03','P-04'), 20, 0.25, 'launch $T')"
sleep 3; py "px.looks('Launch $T')"
sleep 18
py "px.state('after launch $T')"; sleep 0.5
for i in $(seq 1 30); do since $M "Phase 5/10: Cruise" | grep -q . && break; sleep 0.5; done
py "px.looks('Cruise $T')"; sleep 0.5
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|PaxBelt All"; sleep 0.4; $B "server|PaxUnbelt P-01"; sleep 0.5
py "d.teleport('server',60,-1420,100); d.set_view('server',-25,100); d.teleport('client',-60,-860,-80); d.set_view('client',-20,-80)"; sleep 1
$B "server|MissionNext"
for i in $(seq 1 30); do since $M "Phase 7/10: Arrival" | grep -q . && break; sleep 0.5; done
py "px.track(('P-01','P-02','P-03','P-04'), 20, 0.25, 'dock $T')"
sleep 2; py "px.looks('Arrival $T')"
sleep 19
py "px.state('after dock $T')"; sleep 1
$B "server|PaxStatus"; sleep 1
since $M "\[Pax\]\|LogPassengers.*\(thrown\|knocked\)\|TRACK\|  P-0.:\|LogMission: Phase\|Docking\|LOOKS\| sign lamp\| belts \|PaxStatus" | sed 's/ meshrot.*//' | cut -c1-260
echo "CORR $(corr $M)"
