#!/bin/bash
# F4 late fee: the client pilot flies the field leg by hand at ~40 m/s (AUTO off). Expect one late fee of 150.
# Also: NavJunk tray, a small NavRock shatter (+ Niagara tick dump), stat unit in the field core.
cd $(dirname $0); source f4_lib.sh
T=${1:-C3}; THR=${2:-0.17}
M=$(mark); echo "MARK $M"
$B "server|NavFieldGod off" "server|NavField on seed 42"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',0,-1440,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
py "d.teleport('server',0,-1440,-90); d.set_view('server', -3.0, -90.0); d.set_view('client', -4.0, -90.0)"
$B "client|NavAuto off"; sleep 0.5; $B "server|NavInput 0 0 0 $THR"; sleep 6
$B "client|NavStatus"; sleep 1
waitlog $M "\[PA\] GIBBY" 120; sleep 6
$B "server|NavJunk tray"; sleep 1.0; cap4 ${T}_junk
py "f4.watch(25, '${T}_core')"
M2=$(mark); $B "server|NavRock small 0 0 3"; sleep 2.9; bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3_ticks.sh; cap4 ${T}_shatter
sleep 5; $B "server|NavStatus server"; waitlog $M "Late arrival fee\|Arrival distance reached" 400
waitlog $M "Arrival distance reached" 300
$B "server|NavInput off" "client|NavAuto on"
waitlog $M "Phase.*Unload" 90; sleep 1
$B "server|CargoToZone All"; sleep 1.5; $B "server|SignDelivery"; sleep 2
$B "server|RefuelFill 100"; sleep 2; $B "server|Depart"; sleep 6
$B "server|PayoutStatus"; sleep 2
since $M "Late arrival\|Fee recorded\|Run summary built\|Field behind\|HIT:\|Junk\|NavStatus\|holding yoke\|Arrival distance\|hazard\|AUTO o" | cut -c30-300
