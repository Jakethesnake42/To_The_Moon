#!/bin/bash
# Stage 14d check B part 2 (2P PIE, Lvl_PassengerRun, Mixed with the clock forced: Oversize Clock first): the clock stands
# upright in the hold beside tie-down L1, the rest of the freight strapped; LaunchNow. STRAP=1 straps it first (Use on
# PF_TieDown_L1, held). Logs the tilt both machines see, the topple and dent lines, the mesh both sides show, the COM line.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
TAG=${TAG:-loose}; X=${X:--130}; Y=${Y:--650}
M=$(mark)
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize Clock"; sleep 1.5   # the clock, whatever was forced before
$B "server|CargoToHold C-01" ; sleep 1; $B "server|CargoToHold C-03"; sleep 1; $B "server|CargoToHold C-04"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold O-01"; sleep 1.5
q "m14d.place('Clock', $X, $Y, 36, 0)" 2.5
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -1900, -90)" 1
if [ "${STRAP:-0}" = 1 ]; then
  S=$(mark); q "import pf_driver as p; p.go('server', 'PF_TieDown_L1'); p.use('server', 'PF_TieDown_L1', hold=2.2)" 3.5
  since $S "strap\|Strap\|tie-down\|Lay it\|settle\|secured" | head -4
  q "d.teleport('server', 60, -2100, -90)" 1
fi
since $M "Oversize luggage this run\|PLACE"
$B "server|ReadyToLaunch"; sleep 2; $B "server|CheckSign All"; sleep 1
L=$(mark); q "m14d.watch('Clock', 9, '$TAG', 0.5)" 0.1; $B "server|LaunchNow"; sleep 9.5
since $L "Cmd: LaunchNow\|W $TAG\|WATCH $TAG done\|OversizeClock.*toppled\|OversizeClock.*HARD IMPACT\|Clock.*dent\|grandfather clock.*\(damag\|dent\)" | cut -c1-230
q "m14d.ov('$TAG')" 1; since $L "OV $TAG Clock" | sed -E 's/ tag \[.*//'
q "d._lookers.clear(); c=m14d.item('server','Clock').get_actor_location(); d.teleport('server', c.x+40, c.y-200, 90); d.teleport('client', c.x+120, c.y-170, 120); d.look_at('server', (c.x, c.y, c.z+20), True); d.look_at('client', (c.x, c.y, c.z+20), True)" 1.5
cap14 m14d_B_clock_$TAG${SFX:-}
$B "server|CrateStatus"; sleep 1; since $L "O-01" | grep -av "LaunchNow\|W $TAG" | tail -3 | cut -c1-260
echo "COM: $(grep -a 'OversizeClock.*centre of mass' $LOG | tail -1 | cut -c40-300)"
echo "DONE $(mark)"
