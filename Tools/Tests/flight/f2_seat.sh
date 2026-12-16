#!/bin/bash
# F2 roll + pilot seat (coordinator fix 3) and throttle lever reset (test 5). Run in Cruise (cargo or passenger).
# a) host seated before NavRoll 6, stands up (Space) mid-roll; b) NavRoll 6, client sits mid-roll and stays past the end,
# c) client seated: AUTO off, lever 0.5, then MissionStart (abort): lever must read 0.00 in Parked on both.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-seat0}
M=$(mark); echo "MARK $M"
$B "server|NavPilot off"; sleep 0.3
$B "@py|$P; d.stop(); d.teleport('client',60,-1150,90); d.teleport('server',60,-1380,-90)"; sleep 1
py "p.use('server','FD_PilotSeat')"; sleep 2
$B "@py|$P; f2.sample(30,0.25,'$TAG',grav=True)"; sleep 0.3
A=$(mark)
$B "server|NavRoll 6 right"; sleep 3.3
py "d.key('server','SpaceBar',hold=0.2)"; sleep 5
B1=$(mark)
$B "server|NavRoll 6 right"; sleep 2.3
py "p.use('client','FD_PilotSeat')"; sleep 6.5
C=$(mark)
py "f1.parts('seated_client')"; sleep 0.3
$B "server|NavAuto off"; sleep 0.5
$B "client|NavInput 0 0 0 0.5"; sleep 0.5; $B "client|NavInput off"; sleep 2
py "f1.navline('before_abort')"; py "f1.parts('before_abort')"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2.5
py "f1.navline('after_abort')"; py "f1.parts('after_abort')"; sleep 0.5
since $M "Scripted roll\|roll gravity\|refused\|\[Deck\]\|pilot seat\|seat\|Seat\|NAV \|PARTS\|Error for\|Warning\|takes\|leaves\|AUTO" | grep -v "Bridge\]\|SMP" | cut -c30-320
echo "CORR $(corr $M)"
