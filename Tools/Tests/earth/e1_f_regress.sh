#!/bin/bash
# Earth launch E1 check F (2P PIE on Lvl_CargoRun already running): a clean cargo run as shore/s13_cargo.sh, but the
# engines are started with the launch key (off-block, the full AUTO taxi, the line-up, the shake) instead of LaunchNow.
# Expect NET about 2,850 with the taxi included.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
py "d._lookers.clear(); d.teleport('server', 0, -2300, -90)"; sleep 0.6
py "d.teleport('server', -95, -2700, -90)"; sleep 0.8
py "import pf_driver as p; p.aim('server','PF_LaunchKey')"; sleep 1.2
py "import pf_driver as p; p.use('server','PF_LaunchKey',4.0)"
waitlog $M "Off-block\|off-block" 15 >/dev/null
waitlog $M "Taxi -> Ascent\|Taxi done" 120 >/dev/null
waitlog $M "Cruise leg\|Phase.*Cruise" 60 >/dev/null
waitlog $M "Arrival distance reached" 200 >/dev/null
waitlog $M "Phase.*Unload" 60 >/dev/null
sleep 2
py "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 1.5
since $M "Phase\|Taxi done\|Taxi ->\|NET\|Fee recorded\|Rating\|Payout\|payout" | grep -av "Bridge" | cut -c30-260 | head -40
echo "DONE $(mark)"
