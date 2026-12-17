#!/bin/bash
# F5 test 16: field off. Cruise: door popped, an extinguisher thrown out of the cargo door (lost overboard, one fee);
# 10 s before arrival the Nose holes and is taped: the clamps bill reads "hole (taped over)".
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
$B "server|DoorPop"; sleep 1.5
py "d.teleport('server', 0, -230, 90)"; sleep 1; $B "server|RepairGive Extinguisher"; sleep 0.8
py "f5.grab('server')"; sleep 0.4
py "e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()][0]; e.kick(unreal.Vector(0, 1100, 120)); f5.log('threw %s from %s' % (e.get_name(), f5._fmt(e.get_actor_location())))"; sleep 1.5
py "e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()][0]; f5.log('can now at %s lost %s' % (f5._fmt(e.get_actor_location()), e.is_lost()))"; sleep 1
py "d.teleport('server', 45, -1478, -100)"; sleep 1
sleep ${LATE:-24}
$B "server|ShipDamage Nose Holed"; sleep 0.2; $B "server|RepairJob Nose tape"
waitlog $M "Arrival distance reached" 120
waitlog $M "Repair bill frozen" 90; sleep 1
cap5 tapebill_hud
waitlog $M "Phase.*Unload" 60; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase 9/9: Payout" 30; sleep 2.5; cap5 results_card_tape
since $M "Fee recorded\|Run summary\|out of the cargo door\|\[F5\]\|tape peeled\|taped by\|bill frozen" | grep -v "Bridge\]" | cut -c30-260
