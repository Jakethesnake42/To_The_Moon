#!/bin/bash
# Stage 5 setup: drivers, MissionStart Cargo, a clean unload (CargoToHold All, jump to Cargo Unload, CargoToZone All,
# SignDelivery) so the ledger is empty on entering Refuel, then the host opens the cargo door from outside.
# Usage: rp_setup.sh [jump]   (jump = MissionJump Refuel instead: receipt skipped, forfeits on the ledger)
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/preflight'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel'); import importlib, pf_driver as p; importlib.reload(p); import cargo_driver as d; d.install(); import ar; importlib.reload(ar); import rp; importlib.reload(rp)" "server|MissionStart Cargo"; sleep 2
if [ "$1" == "jump" ]; then
  $B "server|MissionJump Refuel"; sleep 2.5
else
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|MissionJump CargoUnload"; sleep 2
  $B "server|CargoToZone All"; sleep 2.5
  $B "server|SignDelivery"; sleep 2
fi
$B "@py|import pf_driver as p; p.go('server','AR_DoorButton_Outside_Depot')"; sleep 1.2
# the door is already open after CargoToZone (no button press)
$B "server|MissionStatus" "server|RefuelStatus"; sleep 0.5
