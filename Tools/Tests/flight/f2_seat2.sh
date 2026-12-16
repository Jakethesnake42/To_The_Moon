#!/bin/bash
# F2 roll + pilot seat, part 2 (coordinator fix 3). In Cruise. b) client sits mid-roll, stays past the end, stands after;
# c) client (seated) stands mid-roll; d) host sits mid-roll and stays past the end, stands after. Samples 32 s.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-seat2}
M=$(mark); echo "MARK $M"
$B "server|NavPilot off" "client|NavPilot off"; sleep 0.3
$B "@py|$P; d.stop(); d.teleport('client',-60,-1380,-90); d.teleport('server',60,-1100,-90)"; sleep 1
$B "@py|$P; f2.sample(34,0.25,'$TAG',grav=True)"; sleep 0.3
echo "b) client sits mid-roll"; $B "server|NavRoll 6 right"; sleep 2.0
$B "@py|$P; d.teleport('client',-60,-1380,-90)"; sleep 0.5; py "p.use('client','FD_PilotSeat')"; sleep 6
py "d.key('client','SpaceBar',hold=0.2)"; sleep 1.5
echo "c) client sits, stands mid-roll"; $B "@py|$P; d.teleport('client',-60,-1380,-90)"; sleep 0.8; py "p.use('client','FD_PilotSeat')"; sleep 1.5
$B "server|NavRoll 6 right"; sleep 2.6; py "d.key('client','SpaceBar',hold=0.2)"; sleep 5
echo "d) host sits mid-roll"; $B "server|NavRoll 6 right"; sleep 2.0
$B "@py|$P; d.teleport('server',60,-1380,-90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 6
py "d.key('server','SpaceBar',hold=0.2)"; sleep 1.5
since $M "Scripted roll #\|roll gravity\|refused\|\[Deck\]\|Use begin\|Use complete\|refus\|Error for\|Warning\|takes\|leaves" | grep -v "Bridge\]\|SMP" | cut -c1-30,52-300
echo "CORR $(corr $M)"
