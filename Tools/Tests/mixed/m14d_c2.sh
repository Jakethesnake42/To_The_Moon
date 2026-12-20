#!/bin/bash
# Stage 14d check C part 2 (2P PIE, Lvl_PassengerRun, Mixed with the canoe): strap pose. The canoe lies across the hold
# beside tie-down R2: Use on R2 must refuse with "Lay it along the hold to strap it."; laid along the hold it straps.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
q "d.teleport('client', -150, -1500, 90)" 1   # out of the canoe's spot
for POSE in ${POSES:-across:0 along:90}; do
  N=${POSE%%:*}; YAW=${POSE##*:}
  S=$(mark); q "m14d.place('Canoe', 0, -1185, 36, $YAW)" 3
  q "d._lookers.clear(); d.teleport('server', 150, -1020, -135); import pf_driver as p; p.use('server', 'PF_TieDown_R2', hold=2.2)" 3.2
  cap14 m14d_C_canoe_strap_$N
  echo "== $N (yaw $YAW)"; since $S "Lay it along\|strapped at\|secured at\|No crate\|settle\|already strapped\|PLACE" | cut -c1-200
done
q "m14d.ov('strap')" 1; tail -n 20 $LOG | grep -a "OV strap Canoe" | cut -c40-200 | sed -E 's/ tag \[.*//'
echo "DONE $(mark)"
