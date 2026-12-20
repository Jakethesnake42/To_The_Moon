#!/bin/bash
# Stage 14d check E with another item (ITEM=Clock by default): a quick Mixed flight (everything to the hold, all checks
# done, launch), then m14d_e.sh from Cruise for the results label.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
ITEM=${ITEM:-Clock}
M=$(mark)
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize $ITEM"; sleep 1.5
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
$B "server|CargoToHold All"; sleep 2
$B "@py|import cargo_driver as d; d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)"; sleep 1
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null && echo CRUISE || echo "NO CRUISE"
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14d_e.sh
