#!/bin/bash
# NavRock names after 802175e (dead-on nose hits): small 0 0 must name NOSE (the cone), small 0 3.5 the Antenna. Pods and
# a flank for comparison. Manual Cruise, field off, host aft of the cockpit.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
py "d.teleport('server',60,-1720,-90)"; sleep 0.5
for r in "nose 0 0" "antenna 0 3.5" "antenna32 0 3.2" "podP -3.1 -1.8" "podS 3.1 -1.8" "cabinP -2.6 0.2"; do
  set -- $r; echo "ROCK $1 $(mark)"; $B "server|NavRock small $2 $3 2.5"; waitlog $(mark) "HIT:\|passed\|miss" 8; sleep 2
done
since $M "NavRock:\|HIT:\|Near miss\|passed\|ROCK " | grep -v Bridge | cut -c30-300
echo "CORR $(corr $M)"
