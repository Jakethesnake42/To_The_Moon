#!/bin/bash
# F1 test B part 2: launch with the client seated; AUTO refused in launch; in Cruise the client turns AUTO off.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
M=$(mark); echo "MARK $M"
$B "server|CargoToHold C-02"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; sleep 2
py "p.use('client','FD_AutoButton')"; sleep 1.5
$B "client|NavAuto off"; sleep 1
waitlog $M "Cruise leg" 60; sleep 1
py "f1.navline('B2cruise'); p.use('client','FD_AutoButton')"; sleep 1.5
py "f1.navline('B2off')"; sleep 1
since $M "\[Deck\]\|\[Ship\]\|\[Nav\]\|NavAuto\|NAV B2\|refused\|\[Exterior\]\|Phase" | grep -v "LogPython: \[Bridge\]" | cut -c30-260
