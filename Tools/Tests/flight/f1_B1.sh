#!/bin/bash
# F1 test B part 1 (on the pad): hands-full refusal, client sits, host refused at the occupied seat, AUTO off refused
# on the pad (NavAuto and the AUTO button). Leaves the client seated, mission in Boarding with cargo aboard.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
P="$P, ar"
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 3
# host picks up C-02 and tries the (empty) pilot seat
$B "@py|$P; ar.approach('server','C-02',110)"; sleep 1.0; $B "@py|$P; d.look_at('server','C-02',keep=True)"; sleep 0.5
$B "@py|$P; d.key('server','LeftMouseButton')"; sleep 0.8; $B "@py|$P; d._lookers.pop('server',None)"
$B "@py|$P; d.teleport('server',60,-1380,-90)"; sleep 0.8; py "p.use('server','FD_PilotSeat')"; sleep 1.5
$B "@py|$P; d.key('server','LeftMouseButton')"; sleep 1.0          # drop the crate
# client sits, host refused at the occupied seat
py "d.teleport('client',-60,-1380,-90)"; sleep 0.8; py "p.use('client','FD_PilotSeat')"; sleep 1.5
py "d.teleport('server',60,-1380,-90)"; sleep 0.8; py "p.use('server','FD_PilotSeat')"; sleep 1.5
# AUTO off on the pad: console command and the button
$B "client|NavAuto off"; sleep 1; py "p.use('client','FD_AutoButton')"; sleep 1.5
py "f1.navline('B1')"; sleep 1
since $M "\[Deck\]\|\[Ship\]\|\[Nav\]\|NavAuto\|NAV B1\|refused\|Grab" | grep -v "LogPython: \[Bridge\]" | cut -c30-250
