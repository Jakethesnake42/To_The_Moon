#!/bin/bash
# F6b test 10 (one AUTO Cruise): the remote client grabs a tool hanging on its lanyard through a job point's Use box.
# CabinPort Dented (its Use box is on for the Hit step). The client floats CLOSE cm off the dent, takes the mallet, lets
# go (it hangs on its cord against the hull, inside the box), then grabs it back with the view on its own copy. "AIM"
# lists what the ray meets first (the UseBox, if the ray crosses it); the server should log "[Grab] ... grabbed".
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage CabinPort Dented"; sleep 0.6
py "f6b.stand('server','CabinPort',250,60,-150); f6b.look('server','CabinPort')"
# let go in open space 2 m out (next to the hull a Grab press goes to the rail grip), then drift in under 1 m a step so
# the mallet trails on its cord instead of being put back on the belt
py "f6b.stand('client','CabinPort',200,0,0)"; sleep 0.6; $B "client|RepairGive Mallet"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; sleep 1.5; $B "server|EvaStatus"; sleep 0.4
py "f6b.stand('client','CabinPort',150,0,0)"; sleep 0.8; py "f6b.stand('client','CabinPort',110,0,0)"; sleep 0.8
py "f6b.stand('client','CabinPort',${CLOSE:-75},0,0)"; sleep 1.0
# into the box (20 cm off the hull, 25 below the job point): the ray from the eye crosses the box face first
py "f6b.put_tool('Mallet', f6b.at_job('CabinPort', 20, -25, 0))"; sleep 1.0
py "f6b.log('BOX mallet ' + f6b.tool_line('Mallet'))"
echo "GRAB $(mark)"; py "f6b.follow_tool('Mallet')"; sleep 0.5
for i in 1 2 3; do py "f6b.aim_report('client'); d.key('client','LeftMouseButton',0.2)"; sleep 1.0
  py "f6b.log('BOX regrab try ' + f6b.tool_line('Mallet'))"; sleep 0.4; since $M "BOX regrab try.*held True" | grep -q . && break; done
py "d.look_at('client',(0,0,0)); f6b.log('done')"
since $M "AIM\|Grab\]\|BOX\|refused" | grep -v "Bridge\]" | cut -c30-260
