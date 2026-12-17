#!/bin/bash
# Round 2 Niagara check (fixes 6, 7, 11): live hiss, both fires, engine bay wisp; which emitters tick; fire positions.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|ShipDamage CabinPort Holed" "server|ShipDamage CabinStarboard Fire" "server|ShipDamage EngineBay Holed" "server|ShipDamage EngineBay Fire"; sleep 3
py "f3t.fxloc('NS_Fire_Small'); f3t.fxloc('NS_Hiss'); f3t.fxloc('NS_SmokeWisp')"; sleep 0.5
bash $S/fx/f3_ticks.sh "Flame|Smoke|Streak|Swirl|Wisp"
since $M "\[F3\] FX" | cut -c40-260
