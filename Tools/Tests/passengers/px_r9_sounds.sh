#!/bin/bash
# Retest 9 sounds on Lvl_CargoRun: host presses the inside door button (slide), then after all checks signed turns the
# launch key (key turn); au.Debug.ListWaves on both machines right after each. Usage: px_r9_sounds.sh
cd $(dirname $0); source px_lib.sh
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Cargo"; sleep 1.5
py "p.go('server','PF_DoorButton_Inside'); d.teleport('client',0,-800,-90)"; sleep 1.2
py "p.use('server','PF_DoorButton_Inside',0.2)"; sleep 0.6
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 2.5
py "p.release_aim('server')"
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.2; $B "server|PreflightAllDone"; sleep 1.2; $B "server|CheckSign All"; sleep 1.2
py "p.go('server','PF_LaunchKey',110)"; sleep 1.2
py "p.use('server','PF_LaunchKey',2.0)"; sleep 2.5
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 1.5
since $M "Use \|door\|Door\|key\|ListWaves\|SFX_\|Total:\|LogMission: Phase\|signed" | grep -v "Bridge\]\|Drive\]" | cut -c1-200
