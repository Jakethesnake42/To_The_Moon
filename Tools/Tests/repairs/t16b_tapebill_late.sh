#!/bin/bash
# F5 test 16b: field off, no door throw.
# the Nose holes and is taped right after the docking brake (before the clamps): the bill reads "hole (taped over)".
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
waitlog $M "Docking brake finished" 120; sleep 0.2
$B "server|ShipDamage Nose Holed"; sleep 0.2; $B "server|RepairJob Nose tape"
true
waitlog $M "Repair bill frozen" 90; sleep 1
cap5 tapebill_late_hud
waitlog $M "Phase.*Unload" 60; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase 9/9: Payout" 30; sleep 2.5; cap5 results_card_taped
since $M "Fee recorded\|Run summary\|out of the cargo door\|\[F5\]\|tape peeled\|taped by\|bill frozen" | grep -v "Bridge\]" | cut -c30-260
