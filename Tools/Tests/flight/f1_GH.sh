#!/bin/bash
# F1 tests G and H: the client sits, launch, AUTO off in Cruise, then the client drops and rejoins (client|reconnect):
# the seat must free on the server (G), the host sits, and the rejoined client must see the host seated, AUTO off and
# the same sky (H).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2; $B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
py "d.teleport('client',-60,-1380,-90)"; sleep 1; py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60 || exit 1; sleep 1
py "p.use('client','FD_AutoButton')"; sleep 2
$B "client|reconnect"; sleep 3
py "d.teleport('server',60,-1380,-90)"; sleep 1; py "p.use('server','FD_PilotSeat')"; sleep 2
for i in $(seq 1 20); do sleep 1; tail -n +$M $LOG | grep -a -q "Join succeeded\|Welcomed by server" && break; done
sleep 6
loadf1; py "f1.navline('H'); f1.station('H')"; $B "client|NavStatus"; sleep 1
py "d.teleport('client',0,-1330,-90); d.set_view('client',5,-90); d.set_view('server',5,-90)"; sleep 2
./f1_cap.sh H_latejoin >/dev/null
since $M "\[Deck\]\|leaves\|disconnect\|Disconnect\|AUTO\|NAV H\|STATION H\|Exterior\]\|Join succeeded\|Welcomed\|takes the pilot\|NavStatus: Nav" | grep -o "\].*" | cut -c1-260
echo "CORR $(corr $M)"
