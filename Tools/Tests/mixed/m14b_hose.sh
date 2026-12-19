#!/bin/bash
# Stage 14b round, physics-netcode hose check e (2P PIE, either level): the drawn depot hose (BP_FuelPumpStation
# HoseCable_0) on both machines: holstered at the depot (a short loop), the client carrying the nozzle to the ship's fuel
# port (hangs from the reel, then lies along the deck), dropped on the berth (no segment below z ~30, middle at z 35-45).
# m14probe.hosez logs every segment's z, the lowest, visible, and the largest server-client gap. RUN=Cargo|Mixed|Passenger.
# LAG=1: Net PktLag 100 / PktLoss 2. Shots m14b_hose_<TAG>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14b
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
T=${TAG:-x}; RUN=${RUN:-Cargo}
M=$(mark); echo "MARK $M TAG $T RUN $RUN LAG ${LAG:-0}"
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
pr() { local m=$(mark); $B "@py|$PQ; $1" >/dev/null; sleep ${2:-2}; tail -n +$m $LOG | grep -a "\[M14\]" | cut -c48-400; }
if [ "${LAG:-0}" = "1" ]; then bash $S/net_lag.sh 100 2; else bash $S/net_lag.sh 0 0; fi
$B "server|EventBlowoutRoll off" "server|NavField off"; $B "server|MissionStart $RUN"; sleep 2
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; $B "server|NavFuel 100"; D=$(mark); $B "server|DockNow"; waitlog $D "Exterior: Depot" 40 >/dev/null; sleep 3
$B "server|MissionJump Refuel"; sleep 3
$B "@py|import cargo_driver as d; d._lookers.clear(); d.teleport('server', -20, 180, 140); d.teleport('client', 0, 520, 200)"; sleep 1
$B "@py|import cargo_driver as d; d.look_at('server', (-290, 470, 90), True); d.look_at('client', (-290, 470, 90), True)"; sleep 2
pr "m14probe.hosez('$T holstered')"; cap14 m14b_hose_${T}_holstered
# the client takes the nozzle and walks it to the ship's fuel port (-184,-400,185)
$B "@py|import cargo_driver as d; d._lookers.clear(); d.teleport('client', -280, 360, 90)"; sleep 1.2
$B "@py|import cargo_driver as d; d.look_at('client', 'DEPOT_NOZZLE', keep=True)"; sleep 1; $B "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 1.2
$B "@py|import cargo_driver as d; d._lookers.pop('client', None)"
tail -n +$M $LOG | grep -a "\[Grab\].*DepotNozzle" | cut -c30-200 | tail -1
$B "@py|import cargo_driver as d; d.walk('client', -200, -250, look=None, speed=0.8, timeout=8.0, backwards=True)"; sleep 9
pr "m14probe.state('$T carried', ['DEPOT']); m14probe.hosez('$T carried to port')"
$B "@py|import cargo_driver as d; d.teleport('server', 40, -150, 150); d.look_at('server', (-200, 150, 60), True)"; sleep 1.5; cap14 m14b_hose_${T}_carried
# drop it on the berth by the pump
$B "@py|import cargo_driver as d; d._lookers.clear(); d.walk('client', -220, 300, look=None, speed=0.8, timeout=8.0)"; sleep 9
$B "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 0.3
$B "@py|$PQ; m14probe.sleepwatch(('DEPOT',), 5.0, '$T hosedrop')"; sleep 6
tail -n +$M $LOG | grep -a "SLEEPWATCH $T hosedrop D" | cut -c48-200
pr "m14probe.state('$T dropped', ['DEPOT']); m14probe.hosez('$T dropped')"
$B "@py|import cargo_driver as d; d._lookers.clear(); d.teleport('server', -20, 180, 140); d.teleport('client', 0, 520, 200)"; sleep 1
$B "@py|import cargo_driver as d; d.look_at('server', (-260, 380, 50), True); d.look_at('client', (-260, 380, 50), True)"; sleep 2
cap14 m14b_hose_${T}_dropped; $B "@py|import cargo_driver as d; d._lookers.clear()"
echo "DONE $(mark)"
