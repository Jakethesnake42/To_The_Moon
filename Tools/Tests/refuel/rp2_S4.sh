#!/bin/bash
# Retest S4: crates strapped in the hold (PreflightAllDone), then MissionStart, CargoToHold All, Ready: expect 4/4 aboard.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$B "server|MissionStart Cargo"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 2
$B "server|ManifestStatus"; sleep 0.5
mark S4_restart
$B "server|MissionStart Cargo"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|ManifestStatus"; sleep 0.5
mark S4_END
