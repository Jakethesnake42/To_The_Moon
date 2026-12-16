#!/bin/bash
# Screenshot a sideways-thrown passenger on the aisle floor: launch (all seated, belted), Cruise, P-01 unbelted in 1A,
# ShipClunk 80 (throws her toward the port hull; re-aimed at the aisle); she stays standing (complaining) in Cruise.
# Usage: px_r10_shot.sh <prefix>
cd $(dirname $0); source px_lib.sh
PFX=${1:-r10_sideways}
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; sleep 14
$B "server|PaxUnbelt P-01"; sleep 0.5
py "d.teleport('server',60,-1480,100); d.set_view('server',-20,100); d.teleport('client',-20,-850,-90); d.set_view('client',-15,-90)"; sleep 1.5
py "px.track(('P-01',), 6, 0.1, 'shot')"
$B "server|ShipClunk 80"; sleep 2.5
./px_cap.sh $PFX
py "px.state('shot $PFX')"; sleep 0.6
since $M "\[Pax\].*P-01\|TRACK\|  P-01\|LogMission: Phase\|Ploom" | grep -v "Bridge\]" | sed 's/ meshrot.*//' | cut -c1-240
