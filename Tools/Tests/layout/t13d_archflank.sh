#!/bin/bash
# Rail hand-off, the path that let go before (arch end at (-264,-352,18)): AUTO Cruise; client EvaOut, grab the arch top,
# look port (yaw 180, pitch -35) W 6 s down the arch, then look at the nose (yaw -90, pitch -10) W 20 s: arch -> flank ->
# toward the cone ring, no let-go. WALK lines every 0.5 s (server position, hull crossings).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise
loadlt
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',32)"; sleep 1.0
py "import usetrace as u; u.walker_track('client', 29.0, 0.5, 'RAIL')"
py "d.set_view('client',-35,180)"; sleep 0.3; py "d.key('client','W',6.0)"; sleep 6.5; capl t13d_arch_end
py "d.set_view('client',-10,-90)"; sleep 0.3; py "d.key('client','W',20.0)"; sleep 10; capl t13d_flank; sleep 10.5; capl t13d_flank_end
$B "client|EvaStatus"; sleep 2
since $M "EVA\]\|WALK\|ThePower.*outside YES" | grep -v "Bridge" | cut -c30-260 | head -90
echo "CORR $(corr $M)"
