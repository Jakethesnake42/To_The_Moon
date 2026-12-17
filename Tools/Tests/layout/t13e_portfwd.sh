#!/bin/bash
# Rail hand-off at the arch-top corner: AUTO Cruise; client EvaOut, grab the arch top, look port-forward (yaw $YAW,
# pitch -10) and hold W 22 s: along the arch top to the port corner (-185,-378,292), onto the flank rail, forward toward
# the cone ring. WALK lines every 0.5 s.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise
loadlt
M=$(mark); echo "MARK $M"
$B "client|EvaIn"; sleep 1; $B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',26)"; sleep 1.0
py "import usetrace as u; u.walker_track('client', 24.0, 0.5, 'RAIL')"
py "d.set_view('client',-10,${YAW:--120})"; sleep 0.3; py "d.key('client','W',22.0)"; sleep 8; capl t13e_flank; sleep 14.5; capl t13e_end
$B "client|EvaStatus"; sleep 2
since $M "EVA\]\|WALK\|ThePower.*outside YES" | grep -v "Bridge" | cut -c30-260 | head -90
echo "CORR $(corr $M)"
