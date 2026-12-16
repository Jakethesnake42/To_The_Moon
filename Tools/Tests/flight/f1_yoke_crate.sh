#!/bin/bash
# F1 change 5: a crate resting against the yoke column (YokeBlocker) must not move while the yoke swings in flight.
# Host seated as pilot; launch; in Cruise put C-01 beside the column, fly W/S/A/D with NavInput, log its position.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60 || exit 1; sleep 1
$B "server|NavAuto off"; sleep 0.5
py "p.place('C-01', 55, -1478, 0, 37)"; sleep 1.5; py "p.kick('C-01', -80, 0)"; sleep 2.5
py "c=p.crate(d.pc('server'),'C-01'); d.log('YC settled %s' % c.get_actor_location())"
for inp in "1 0 0" "-1 0 0" "0 0.5 1" "0 -0.5 -1" "1 0 1" "-1 0 -1"; do
  $B "server|NavInput $inp"; sleep 1.2
  py "c=p.crate(d.pc('server'),'C-01'); c2=p.crate(d.pc('client'),'C-01'); d.log('YC input [$inp] server %s client %s' % (c.get_actor_location(), c2.get_actor_location()))"
done
$B "server|NavInput off"; sleep 0.5; $B "server|NavAuto on"
$B "client|show Collision"; py "d.teleport('client',100,-1430,-150); d.look_at('client',(0,-1495,80))"; sleep 1.5; ./f1_cap.sh yoke_collision >/dev/null; $B "client|show Collision"
since $M "YC \|placed\|Lane wall\|KickAll" | grep -o "\].*" | sed 's/<Struct .Vector. (0x[0-9A-F]*) //g' | cut -c1-260
