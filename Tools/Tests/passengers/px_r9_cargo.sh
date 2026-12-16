#!/bin/bash
# Retest 9: Lvl_CargoRun quick regression (load it and start 2-player PIE first): cargo mission through payout with
# debug commands; door and launch key sounds on both machines (au.Debug.ListWaves). Usage: px_r9_cargo.sh
cd $(dirname $0); source px_lib.sh
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|ManifestStatus"; sleep 0.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 0.25
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 1.5
$B "server|PreflightAllDone"; sleep 0.25
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 1.5
$B "server|LaunchNow"; sleep 0.25
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 3
$B "server|DockNow"; sleep 3
$B "server|CargoToZone All"; sleep 2
$B "server|SignDelivery"; sleep 2
$B "server|MissionJump Payout"; sleep 3
$B "client|PayoutStatus"; sleep 1.5
since $M "LogMission: Phase\|New manifest\|Display: .*C-0\|ListWaves\|SFX_\|Total:\|Payout: pay\|Crates (\|  C-0\|Contract pay\|Fee recorded\|Error\|Warning: .*Lost" | grep -v "Bridge\]" | cut -c1-220
