#!/bin/bash
# Stage 9 test 7 (refusals; the gauge and the open hold are in s9_t6_triple.sh / the refill check): a real 2.4 s pull by
# the host from 1.2 m back (1) docked, right after MissionStart Passenger, and (2) during a blowout's warning in Cruise
# (EventBlowout, everyone belted, the host already at the lever pulls 0.5 s into the 3 s warning). Prints each refusal line.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
pull() { py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
  local r=$(mark); py "f5.press('server','E',2.4,0.25)"; sleep 3; echo "PULL $1:"; tail -n +$r $LOG | grep -a "Use begin.*Express\|refused\|Express Disembarkation lever by" | grep -av Bridge | cut -c40-220; }
M=$(mark)
$B "server|MissionStart Passenger"; sleep 2
pull docked
bcruise >/dev/null
# pre-placed at the lever: the warning lasts 3 s
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
W=$(mark); $B "server|EventBlowout"; waitlog $W "\[Blowout\] Warning" 6 >/dev/null; sleep 0.5
r=$(mark); py "f5.press('server','E',2.4,0.0)"; sleep 3; echo "PULL blowout_warning:"; tail -n +$r $LOG | grep -a "Use begin.*Express\|refused\|Express Disembarkation lever by" | grep -av Bridge | cut -c40-220
sleep 8; tail -n +$W $LOG | grep -a "\[Blowout\]" | grep -av Bridge | cut -c40-200 | head -6
