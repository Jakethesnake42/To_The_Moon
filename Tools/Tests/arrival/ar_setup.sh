#!/bin/bash
# Stage 4 test setup on Lvl_CargoRun: MissionStart Cargo, all four crates into the hold, Ready -> Pre-flight Checks,
# C-01..C-03 beside tie-downs L1 / R2 / L3 (strappable), C-04 (Heavy) loose mid-hold, both players in the hold.
# Usage: ar_setup.sh [noplace]
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
B=$S/bridge_send.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/preflight'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); import importlib, pf_driver as p; importlib.reload(p); import cargo_driver as d; d.install(); import ar; importlib.reload(ar)" "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1
if [ "$1" != "noplace" ]; then
$B "@py|import pf_driver as p; p.place('C-01',-145,-650); p.place('C-02',145,-950,90); p.place('C-03',-145,-1250,90); p.place('C-04',20,-800,90)"; sleep 0.5
fi
$B "@py|import cargo_driver as d; d.teleport('server',0,-700,-90); d.teleport('client',0,-1050,90)"; sleep 2
