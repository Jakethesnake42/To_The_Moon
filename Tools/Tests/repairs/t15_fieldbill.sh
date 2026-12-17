#!/bin/bash
# F5 test 15: field run on AUTO (seed 42, NavFieldGod off) with repairs and the clamps bill.
# Boarding: host carries a plate onto CabinStarboard as it holes, lets go, welds it solo (20 s); Nose holed + taped;
# the wrench left on the dock. Cruise: client pilots on AUTO; door popped and the FWD extinguisher thrown out of it;
# late in Cruise CabinPort holed (open) and an EngineBay fire. At the clamps: bill lines, jobs refused, leaks stop.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; export SHROUND=../F5_dummy; source f4r2_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
loadf2; loadf4; loadf5
$B "server|NavFieldGod off" "server|NavField on seed ${SEED:-42}" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
# wrench left on the dock
py "d.teleport('server', 0, 150, 90)"; sleep 1; $B "server|RepairGive Wrench"; sleep 0.8; py "f5.grab('server')"; sleep 1
# weld CabinStarboard (host): carry, hole, let go, weld alone
py "d.teleport('client', -60, -1380, -90); f5.go('server', 'CabinStarboard', 95)"; sleep 1.2
$B "server|RepairGive Plate"; sleep 0.8; py "f5.aim('server', 'CabinStarboard')"; sleep 0.8
$B "server|ShipDamage CabinStarboard Holed"; sleep 1.5
py "f5.grab('server')"; sleep 1.2; $B "server|RepairGive Welder"; sleep 0.8
py "f5.aim('server', 'CabinStarboard')"; sleep 0.4; py "f5.hold_e('server', 21)"; sleep 22
# Nose taped (players away from it)
$B "server|ShipDamage Nose Holed"; sleep 0.2; $B "server|RepairJob Nose tape"; sleep 1
$B "server|RepairGive Extinguisher"; sleep 0.5
# launch
py "d.teleport('server', 45, -1478, -100)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
since $M "Lift-off tool\|left on the dock\|Fee recorded" | cut -c30-220
# throw the FWD extinguisher out of the popped door
$B "server|DoorPop"; sleep 1
py "d.teleport('server', 0, -260, 90)"; sleep 1; $B "server|RepairGive Extinguisher"; sleep 0.8
py "f5.grab('server')"; sleep 0.3
py "e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()][0]; e.kick(unreal.Vector(0, 700, 150)); f5.log('threw %s' % e.get_name())"; sleep 3
py "d.teleport('server', 45, -1478, -100)"; sleep 1
sleep ${LATE:-18}
$B "server|ShipDamage CabinPort Holed"; sleep 0.3; $B "server|ShipDamage EngineBay Holed"; sleep 0.2; $B "server|ShipDamage EngineBay Fire"
waitlog $M "Arrival distance reached" 120
waitlog $M "Phase.*Unload" 90; sleep 1
$B "server|LeakStatus"; $B "server|RepairStatus server"; sleep 1
py "f5.go('server', 'CabinPort', 100)"; sleep 1; $B "server|RepairGive Tape"; sleep 0.5; py "f5.aim('server','CabinPort')"; sleep 0.3; py "f5.hold_e('server', 3.5)"; sleep 4
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase 9/9: Payout" 30; sleep 2.5; cap5 results_card
$B "server|PayoutStatus"; sleep 2
since $M "Fee recorded\|LogPayout\|Repair bill\|bill\|Payout:\|NET PROFIT\|\[Leak\]\|clamps\|Clamps\|lost\|Lost\|out of the cargo door\|refused\|welded (Weld)\|HIT:\|threw" | grep -v "Bridge\]" | cut -c30-260
