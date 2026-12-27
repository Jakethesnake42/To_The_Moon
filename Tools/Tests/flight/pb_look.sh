#!/bin/bash
# Pillbox P1 look test (editor-operator): the CLIENT is seated (run after `cord client`). A slow 360 (4 x 90 deg, 1.2 s
# each, through the 0/360 wrap at the nose), pitch to +85 and to -30 (want -5), then two hard flicks (170 deg in one frame).
# pb.watch logs per machine the top bubble rate and the steps over 10 deg in a frame (the watchers should turn at
# 120 deg/s, smooth); Pillbox status after each part. Tag: $1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/pb_lib.sh
T=${1:-look}; G=${2:-client}
M=$(mark)
r2py "d._lookers.clear(); d.set_view('$G', 10, -90)"; sleep 1.5
pbwatch ${T}_sweep 7
for y in 0 90 180 270 -120; do r2py "d.turn('$G', $y, 1.2, 10)"; sleep 1.3; done
sleep 1; $B "server|Pillbox status"; sleep 0.5
r2py "d.set_view('$G', 85, -90)"; sleep 1.5; $B "server|Pillbox status"; sleep 0.5
r2py "d.set_view('$G', -30, -90)"; sleep 1.5; $B "server|Pillbox status"; sleep 0.5
pbwatch ${T}_flick 5
r2py "d.set_view('$G', 10, 80)"; sleep 2.2; r2py "d.set_view('$G', 10, -100)"; sleep 2.5
$B "server|Pillbox status"; sleep 1
tail -n +$M $LOG | grep -a "\[PB\] W \|Pillbox\] Status" | cut -c40-330
