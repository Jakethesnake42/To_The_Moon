#!/bin/bash
# F5 test 23 (B1 retest): field off. In Cruise (+${LATE:-15} s) the Nose holes and is taped, and the host seats a plate on
# CabinStarboard as it holes and lets go (stuck, unwelded). Both must survive the docking brake: the bill reads
# "Nose and windshield: open hole (taped over)" and the plate is still stuck at the clamps.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60; sleep ${LATE:-15}
$B "server|ShipDamage Nose Holed"; sleep 0.2; $B "server|RepairJob Nose tape"; sleep 0.5
py "f5.go('server', 'CabinStarboard', 95)"; sleep 1.2
$B "server|RepairGive Plate"; sleep 0.8; py "f5.aim('server', 'CabinStarboard')"; sleep 0.8
$B "server|ShipDamage CabinStarboard Holed"; sleep 1.5
py "f5.grab('server')"; sleep 1.2
py "d.teleport('server', 0, -900, -90)"; sleep 0.5
rs
waitlog $M "Docking brake finished" 120; sleep 0.3
echo "--- after the docking brake:"; rs
waitlog $M "Repair bill frozen" 90; sleep 1
cap5 b1_bill_hud >/dev/null
waitlog $M "Phase.*Unload" 60; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase 9/9: Payout" 30; sleep 2.5; cap5 b1_results_card >/dev/null
since $M "Fee recorded\|Run summary\|tape peeled\|taped by\|bill frozen\|pops off\|popped off\|plate .*stuck\|seated\|Docking brake\|CLUNK" | grep -v "Bridge\]" | cut -c30-260
