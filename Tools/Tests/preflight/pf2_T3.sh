#!/bin/bash
# Stage 3d T3: gyro off at lift-off -> rough ride (intensity 2, 16 s) and fee 250.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; P="import pf_driver as p, cargo_driver as d"
$S/preflight/pf_setup.sh
$B "server|PreflightAllDone"; sleep 2
$B "@py|$P; p.go('server','PF_GyroToggle')"; sleep 0.8
$B "@py|$P; p.use('server','PF_GyroToggle',0.2)"; sleep 1.5
$B "server|ChecklistStatus"; sleep 0.3
$B "@py|$P; d.stop(); d.teleport('client',0,-900,90); d.set_view('client',-5,90)"; sleep 0.5
$B "server|LaunchNow"; sleep 6
$B "server|LaunchStatus"; $S/cap_pie.sh pf2_T3_roughride >/dev/null; sleep 12
$B "server|LaunchStatus" "server|MissionStatus"; sleep 0.5
