#!/bin/bash
# Stage 3d T2: clean run. Everything done and signed, host turns the key, 12 s shake, auto advance, stars on both screens.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"; TAG=${1:-clean}
$S/preflight/pf_setup.sh
$B "server|PreflightAllDone"; sleep 2
$B "server|CheckSign All"; sleep 1
$B "server|ChecklistStatus"; sleep 0.5
$B "@py|$P; d.teleport('client',0,-900,90); p.go('server','PF_LaunchKey')"; sleep 1.2
$B "@py|$P; d.set_view('client',-5,90)"; sleep 0.2
$B "@py|$P; p.track(16,1.0,tag='$TAG launch'); p.use('server','PF_LaunchKey',1.4)"; sleep 5
$B "server|LaunchStatus" "server|MissionStatus"; sleep 0.3
$S/cap_pie.sh pf2_T2_launch_${TAG} >/dev/null; sleep 10
$B "server|LaunchStatus" "server|MissionStatus" "server|ChecklistStatus" "client|LaunchStatus"; sleep 0.5
$B "@py|$P; d.teleport('server',0,-700,90); d.set_view('server',0,90); d.teleport('client',-150,-450,-90); d.set_view('client',5,0)"; sleep 1.5
$S/cap_pie.sh pf2_T2_cruise_${TAG} >/dev/null
