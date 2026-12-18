#!/bin/bash
# Jake's playtest bug (18 Dec): see-through gaps in the flight deck dashboard (SM_FlightDeck_Console / SM_Ship_CockpitShell).
# Usage: shot_dash.sh <tag> (before / after). One AUTO Cruise into Docking (Jake saw it docked: the depot shows blue
# through the gaps; SKIPGO=1 if already docked). Views, host left / client right:
#   jd_behind_<tag>   both stand behind the seats, Jake's view (dash_gaps.png)
#   jd_seat_<tag>     host in the pilot seat, client in the copilot seat, looking at the gauges
#   jd_post_<tag>     seated, looking under the centre post
#   jd_sill_<tag>     seated, looking at the outer sill corner
#   jd_floor_<tag>    seated, looking down at the floor edge by the seat
# Writes Saved/Shots/ShipLayout/tests/jd_<view>_<tag>_{server,client1,both}.png.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
T=${1:-before}
if [ "${SKIPGO:-0}" != "1" ]; then M0=$(mark); lcruise >/dev/null; waitlog $M0 "Docked at the depot" 90 >/dev/null; sleep 3; fi
loadf6b
M=$(mark); echo "MARK $M"
view() { py "d.look_at('server',($2),keep=True); d.look_at('client',($3),keep=True)"; sleep 1.0; capl jd_$1_$T; }
py "import usetrace as u; u.put_still('server',-15,-2405,125); u.put_still('client',15,-2405,125)"; sleep 1.5
view behind "0,-2640,105" "0,-2640,105"
# sit down: Use on each seat
py "import usetrace as u; u.put_still('server',-58,-2445,125); u.put_still('client',58,-2445,125)"; sleep 0.8
py "d.look_at('server',(-58,-2502,70),keep=True); d.look_at('client',(58,-2502,70),keep=True)"; sleep 0.6
py "d.key('server','E',0.3); d.key('client','E',0.3)"; sleep 2.0
since $M "[Ss]eat\|[Pp]ilot" | grep -v "Bridge\]\|Drive\]" | cut -c30-200 | tail -6
view seat "-58,-2800,140" "58,-2800,140"
view post "-10,-2600,75" "10,-2600,75"
view sill "-170,-2640,150" "170,-2640,150"
view floor "-115,-2520,35" "115,-2520,35"
py "d._lookers.clear()"
