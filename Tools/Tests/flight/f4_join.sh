#!/bin/bash
# F4 late join mid-field on AUTO (client reconnects in the field core) + a small NavRock shatter with a Niagara tick dump.
cd $(dirname $0); source f4_lib.sh
T=${1:-J1}; SEED=${2:-42}
TICKS=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3_ticks.sh
M=$(mark); echo "MARK $M"
$B "server|NavFieldGod off" "server|NavField on seed $SEED"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',0,-1440,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
py "d.teleport('server',0,-1440,-90); d.set_view('server', -3.0, -90.0)"
waitlog $M "\[PA\] GIBBY" 60; sleep 9
py "f4.state('${T}_before')"; $B "server|NavFieldStatus server"; sleep 0.5
J=$(mark); echo "JOIN_MARK $J"
$B "client|reconnect"; sleep 9
py "f4.state('${T}_after'); f4.rocks('${T}_join')"; $B "client|NavFieldStatus"; sleep 1
cap4 ${T}_afterjoin
M2=$(mark); $B "server|NavRock small 0 0 2"; waitlog $M2 "debug #2.. on\|HIT: small debug" 8; bash $TICKS RockShatter; cap4 ${T}_shatter
waitlog $M "\-> passed" 90
since $J "Field\] Client\|Client generated\|Client: rocks\|Drawing\|STATE ${T}\|ROCKS ${T}\|Generated:\|State \|Field core\|Field entry\|HIT\|Login\|Join\|klaxon" | cut -c30-300
