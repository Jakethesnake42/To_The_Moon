#!/bin/bash
# Rail hand-off (802175e rail-end fix): AUTO Cruise; client EvaOut, grab the door arch, look at the nose (yaw -90) and
# hold W 26 s: arch -> flank -> toward the cone ring, no let-go. Track 1 Hz (MON CL); any let-go prints its [EVA] reason.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise
loadlt
M=$(mark); echo "MARK $M"
py "f6.mon(34,1.0,'CL')"
$B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',30)"; sleep 1.0
py "d.set_view('client',-10,-90)"; sleep 0.3; py "d.key('client','W',26.0)"; sleep 9; capl t13c_flank; sleep 9; capl t13c_flank_fwd; sleep 8.5; capl t13c_end
$B "client|EvaStatus"; sleep 2
since $M "EVA\]\|MON CL client server\|let go\|Let go\|thrown\|lane wall\|ThePower.*outside YES" | grep -v "Bridge\|MON CL |" | cut -c30-260 | head -80
echo "CORR $(corr $M)"
