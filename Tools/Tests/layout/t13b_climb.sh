#!/bin/bash
# Rail climb on AUTO (no lane bumps; also AUTO no-shake): client EvaOut, grab the door arch top, look port (yaw 180,
# pitch -35) W 5 s along the arch to the flank junction, then look at the nose W 16 s along the port flank. Track 1 Hz.
# Then braced hard turn after NavAuto off (T4).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise
loadlt
M=$(mark); echo "MARK $M"
py "f6.mon(40,1.0,'CL')"
$B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',30)"; sleep 1.0
py "d.set_view('client',-35,180)"; sleep 0.3; py "d.key('client','W',5.0)"; sleep 5.5; capl t13_arch_corner
py "d.set_view('client',-10,-90)"; sleep 0.3; py "d.key('client','W',16.0)"; sleep 8; capl t13_flank; sleep 8.5; capl t13_flank_end
$B "client|EvaStatus"; sleep 3
echo "T4 braced $(mark)"; py "d.key('client','LeftMouseButton',0.1)"; sleep 1.5; $B "client|EvaIn"; sleep 1; $B "client|EvaOut"; sleep 1.2
py "d.key('client','LeftMouseButton',14); d.key('client','LeftControl',12)"; sleep 1.5
$B "server|NavAuto off"; $B "server|NavInput 0 -1 -1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 1; $B "client|EvaStatus"; sleep 2
since $M "EVA\]\|MON CL client server\|thrown\|shaken\|Felt motion: hard\|lane wall\|ThePower.*outside YES\|^T4" | grep -v "Bridge\|MON CL |" | cut -c30-230 | head -80
echo "CORR $(corr $M)"
