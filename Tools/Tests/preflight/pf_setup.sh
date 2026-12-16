#!/bin/bash
# Pre-flight test setup on Lvl_CargoRun: MissionStart Cargo, C-01..C-03 into the hold, Ready -> Pre-flight Checks,
# then crates beside tie-downs L1 / R2 / L3 and both players in the hold. Usage: pf_setup.sh [noplace]
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
B=$S/bridge_send.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/preflight'); import importlib, pf_driver as p; importlib.reload(p); import cargo_driver as d; d.install()" "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold C-01" "server|CargoToHold C-02" "server|CargoToHold C-03"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1
if [ "$1" != "noplace" ]; then
$B "@py|import pf_driver as p; p.place('C-01',-145,-650); p.place('C-02',145,-950,90); p.place('C-03',-145,-1250,90)"; sleep 0.5
fi
$B "@py|import cargo_driver as d; d.teleport('server',0,-800,-90); d.teleport('client',0,-1000,-90)"; sleep 2
