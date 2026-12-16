#!/bin/bash
# Full boarding regression: manifest, late/forfeit fees, Ready hold, MissionNext, restart: boarding_regression.sh TAG.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; cd /c/Users/Mulli/Projects/To_the_Moon; TAG=$1
n=$(wc -l < Saved/Logs/ToTheMoon.log)
$S/bridge_send.sh "server|MissionStart Cargo" "@py|import cargo_driver as d; d.teleport('client',130,-610,90); d.teleport('server',-200,-200,0)"; sleep 3
$S/bridge_send.sh "server|CargoToHold C-01"; sleep 1.5; $S/bridge_send.sh "client|CargoToHold C-02"; sleep 1.5; $S/bridge_send.sh "server|CargoToHold C-03"; sleep 2
$S/bridge_send.sh "server|ManifestStatus"; sleep 0.5
$S/bridge_send.sh "server|CargoToDock C-01"; sleep 2; $S/bridge_send.sh "server|ManifestStatus"; sleep 0.5
$S/bridge_send.sh "server|CargoToHold C-01"; sleep 2; $S/bridge_send.sh "server|ManifestStatus"; sleep 0.5
$S/bridge_send.sh "server|MissionExpire"; sleep 1
$S/bridge_send.sh "@py|import cargo_driver as d; d.look_at('client','button',keep=True)"; sleep 0.8
$S/bridge_send.sh "@py|import cargo_driver as d; d.key('client','E',hold=1.2)"; sleep 2.5
$S/cap_pie.sh ${PFX:-cargo}_05_boarding_after_ready_$TAG >/dev/null
$S/bridge_send.sh "server|CargoToHold C-04"; sleep 2; $S/bridge_send.sh "server|ManifestStatus"; sleep 0.5
$S/bridge_send.sh "server|MissionStatus" "client|MissionStatus"; sleep 1
$S/bridge_send.sh "server|MissionNext"; sleep 2
$S/bridge_send.sh "server|MissionStart Cargo"; sleep 3; $S/bridge_send.sh "server|ManifestStatus" "server|MissionStatus"; sleep 1
echo "== $TAG test12a manifest regression"
tail -n +$n Saved/Logs/ToTheMoon.log | grep -a "LogCargo:\|LogMission\|C04 \|Use on" | grep -v "Display: \[Client\|py ok" | sed -E 's/^\[[^]]*\]\[ *[0-9]+\]//' | cut -c1-200
