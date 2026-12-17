#!/bin/bash
# F4 round 3: cargo field run on AUTO, NavFieldGod OFF (real damage), seed <seed>, client seated. Mid-core: client
# MissionHUD off and glass hidden for rock readings (rkh_ng_*), shatter capture if a small rock breaks; then the normal
# unload, refuel, depart, payout; captures the results card (results_card) and prints the payout and repair bill lines.
cd $(dirname $0); export SHROUND=round3; source f4r2_lib.sh
bash f4r2_launch.sh ${1:-42}
M=$(mark)
$B "server|NavFieldGod off" "client|MissionHUD"
waitlog $M "\[PA\] GIBBY" 60; sleep 9
$B "@py|import f4r2; f4r2.glass('client', False)"; sleep 0.4
for k in 1 2 3; do cap rkh_ng_$k; done
$B "@py|import f4r2; f4r2.glass('client', True)"; cap rkh_g_1
$B "client|MissionHUD"
waitlog $M "\-> passed" 60
waitlog $M "Arrival distance reached" 120
waitlog $M "Phase.*Unload" 60; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase 9/9: Payout" 30; sleep 2.5; cap results_card
$B "server|PayoutStatus"; sleep 2
since $M "HIT:\|Glancing\|Near miss\|Fee recorded\|LogPayout\|hazard pay\|Repair bill\|Late\|late fee\|Payout:\|NET PROFIT" | cut -c30-260
