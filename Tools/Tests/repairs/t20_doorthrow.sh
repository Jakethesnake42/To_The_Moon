#!/bin/bash
# F5 test 20: in Cruise with the cargo door popped, the host (inside the hold at y -500) throws the FWD extinguisher
# out of the doorway: "went out of the cargo door", one "Lost overboard" fee. Then MissionStart resets the tools.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60; sleep 2
$B "server|DoorPop"; sleep 2
py "d.teleport('server', 60, -520, 90)"; sleep 1; $B "server|RepairGive Extinguisher"; sleep 0.8
py "f5.log('host at %s' % f5._fmt(d.pawn('server').get_actor_location()))"; sleep 0.2
py "f5.grab('server')"; sleep 0.3
py "e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()][0]; f5.log('throw %s from %s' % (e.get_name(), f5._fmt(e.get_actor_location()))); e.kick(unreal.Vector(0, 900, 150))"; sleep 2
py "e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()][0]; f5.log('can now at %s lost %s' % (f5._fmt(e.get_actor_location()), e.is_lost()))"; sleep 4
py "d.teleport('server', 45, -1478, -100)"; sleep 1
since $M "out of the cargo door\|Fee recorded\|\[F5\]\|Lost overboard\|lost (" | grep -v "Bridge\]" | cut -c30-230
$B "server|MissionStart Cargo"; sleep 2.5
since $M "out of the cargo door\|Fee recorded\|Lost overboard\|hook" | grep -v "Bridge\]" | tail -12 | cut -c30-200
