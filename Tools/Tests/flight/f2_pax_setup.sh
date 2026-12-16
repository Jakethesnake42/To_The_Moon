#!/bin/bash
# F2 passenger setup on Lvl_PassengerRun (load the map first): MissionStart Passenger, all aboard and seated, bags in the
# rack, everything done (belts on), launch, wait for Cruise. Then P-01 unbelted (seated), P-02 belted (seated), P-03 and
# P-04 standing in the aisle, seat-belt sign off, the host drops two Gibby Fizz cups on the floor.
# Usage: f2_pax_setup.sh [lag_ms loss_pct]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2, px"
M=$(mark); echo "MARK $M"
loadf2; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers'); import importlib, px; importlib.reload(px)"; sleep 0.5
$S/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_cleanticks.py 10 | grep CLEAN
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "@py|$P; d.teleport('server',80,-800,0); d.teleport('client',-60,-460,-90)"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1
sleep 1
$B "server|SeatBeltSign off"; sleep 0.3
$B "server|PaxUnbelt P-01"; sleep 0.4
$B "server|PaxStand P-03"; sleep 0.4; $B "server|PaxStand P-04"; sleep 1.5
py "px.place('P-03',0,-1000,125,-90); px.place('P-04',0,-700,125,90)"; sleep 0.5
for i in 1 2; do
  py "d.teleport('server',80,-800,0)"; sleep 1.0
  py "p.use('server','PX_GibbyFizz')"; sleep 1.3
  py "d.key('server','LeftMouseButton')"; sleep 1.0
done
py "d.teleport('server',-60,-560,-90); d.teleport('client',60,-560,-90)"; sleep 1
if [ -n "$1" ]; then $S/net_lag.sh $1 ${2:-0}; fi
py "px.state('pax setup')"; sleep 0.5
since $M "Cruise leg\|unbelt\|Unbelt\|stand\|Stand\|cup\|Cup\|PaxStand\|PaxUnbelt" | grep -v Bridge | cut -c30-220 | head -20
